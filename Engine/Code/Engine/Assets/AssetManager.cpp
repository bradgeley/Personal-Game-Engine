// Bradley Christensen - 2022-2026
#include "AssetManager.h"
#include "AsyncLoadAssetJob.h"
#include "Image.h"
#include "ShaderAsset.h"
#include "TextureAsset.h"
#include "Engine/Assets/Font.h"
#include "Engine/Assets/GridSpriteSheet.h"
#include "Engine/Core/ErrorUtils.h"
#include "Engine/Core/NamedProperties.h"
#include "Engine/Debug/DevConsoleUtils.h"
#include "Engine/Multithreading/JobSystem.h"
#include <cstdlib>



//----------------------------------------------------------------------------------------------------------------------
// THE Asset Manager
//
AssetManager* g_assetManager = nullptr;



//----------------------------------------------------------------------------------------------------------------------
AssetManager::AssetManager(AssetManagerConfig const& config) : m_config(config)
{
    RegisterLoader<Font>(Font::Load, "Font");
    RegisterLoader<GridSpriteSheet>(GridSpriteSheet::Load, "GridSpriteSheet");
    RegisterLoader<Image>(Image::Load, "Image");
    RegisterLoader<ShaderAsset>(ShaderAsset::Load, "Shader");
    RegisterLoader<TextureAsset>(TextureAsset::Load, "Texture");
}



//----------------------------------------------------------------------------------------------------------------------
AssetManager::~AssetManager()
{
    g_assetManager = nullptr;
}



//----------------------------------------------------------------------------------------------------------------------
void AssetManager::Startup()
{
    DevConsoleUtils::AddDevConsoleCommand("ReloadAsset", &AssetManager::StaticReload, 
                                          "type", DevConsoleArgType::String,
                                          "name", DevConsoleArgType::String);

    DevConsoleUtils::AddDevConsoleCommand("ReloadAllAssets", &AssetManager::StaticReloadAllAssets);

    DevConsoleUtils::AddDevConsoleCommand("ReloadAllAssetsOfType", &AssetManager::StaticReloadAllAssetsOfType,
										  "type", DevConsoleArgType::String);
}



//----------------------------------------------------------------------------------------------------------------------
void AssetManager::BeginFrame()
{
    // Begin frame happens synchronously on the main thread, and we require that all loads be completed on the main thread,
    // because stuff like textures need to create GPU resources when the load is completed
    for (auto it = m_futureAssets.begin(); it != m_futureAssets.end();)
    {
        FutureAsset const& futureAsset = it->second;
        if (g_jobSystem->CompleteJob(futureAsset.m_jobID, false))
        {
            // Async loading job removes the item from future assets when it completes, so we need to restart the iterator from the beginning
            it = m_futureAssets.begin();
        }
        else
        {
            ++it;
        }
	}
}



//----------------------------------------------------------------------------------------------------------------------
void AssetManager::Shutdown()
{
    while (!m_futureAssets.empty())
    {
        TryCancelOrCompleteFuture(m_futureAssets.begin()->first);
	}

    while (m_loadedAssets.size() > 0)
    {
        UnloadAsset(m_loadedAssets.begin()->first);
    }

    DevConsoleUtils::RemoveDevConsoleCommand("ReloadAsset", &AssetManager::StaticReload);
    DevConsoleUtils::RemoveDevConsoleCommand("ReloadAllAssets", &AssetManager::StaticReloadAllAssets);
    DevConsoleUtils::RemoveDevConsoleCommand("ReloadAllAssetsOfType", &AssetManager::StaticReloadAllAssetsOfType);
}



//----------------------------------------------------------------------------------------------------------------------
FutureAsset const* AssetManager::GetFutureAsset(AssetID assetID) const
{
	return IsFuture(assetID) ? &m_futureAssets.at(assetID) : nullptr;
}



//----------------------------------------------------------------------------------------------------------------------
bool AssetManager::FindAssetKey(AssetID assetID, AssetKey& out_key) const
{
	// Search loaded assets first
    {
        auto loadedAssetIt = m_loadedAssets.find(assetID);
        if (loadedAssetIt != m_loadedAssets.end())
        {
            out_key = loadedAssetIt->second.m_key;
            return true;
        }
    }

    // Then future assets
    {
        auto futureIt = m_futureAssets.find(assetID);
        if (futureIt != m_futureAssets.end())
        {
            out_key = futureIt->second.m_key;
            return true;
        }
    }

    return false;
}



//----------------------------------------------------------------------------------------------------------------------
bool AssetManager::FindAssetKeyByTypeName(Name name, Name type, AssetKey& out_key) const
{
    // Not an efficient function, only use for specific debugging purposes, like hot reloading a random asset in dev console.
    for (auto pair : m_loaderDebugNames)
    {
        if (pair.second == type)
        {
            std::type_index typeIndex = pair.first;
			out_key = AssetKey(name, typeIndex);
            return true;
		}
    }

    return false;
}



//----------------------------------------------------------------------------------------------------------------------
void AssetManager::Release(AssetID assetID)
{
    if (!IsValid(assetID))
    {
        return;
    }

    ChangeRefCount(assetID, -1);

    if (GetRefCount(assetID) <= 0 && IsFuture(assetID))
    {
        TryCancelOrCompleteFuture(assetID);
        DeleteAssetID(assetID);
    }

    if (!IsLoaded(assetID))
    {
        return;
    }

    if (GetRefCount(assetID) <= 0)
    {
        UnloadAsset(assetID);
    }
}



//----------------------------------------------------------------------------------------------------------------------
bool AssetManager::IsValid(AssetID assetID) const
{
    return assetID != AssetID::Invalid;
}



//----------------------------------------------------------------------------------------------------------------------
bool AssetManager::IsLoaded(AssetID assetID) const
{
    if (!IsValid(assetID))
    {
        return false;
	}
	return m_loadedAssets.find(assetID) != m_loadedAssets.end();
}



//----------------------------------------------------------------------------------------------------------------------
bool AssetManager::IsFuture(AssetID assetID) const
{
    if (!IsValid(assetID))
    {
        return false;
    }
	return m_futureAssets.find(assetID) != m_futureAssets.end();
}



//----------------------------------------------------------------------------------------------------------------------
bool AssetManager::TryCancelAsyncLoad(AssetID assetID)
{
	auto futureIt = m_futureAssets.find(assetID);
    if (futureIt == m_futureAssets.end())
    {
        return false;
	}

	bool cancelled = g_jobSystem->TryCancelLoadingJob(futureIt->second.m_jobID);
    if (cancelled)
    {
        // The job is gone, so nothing will ever complete this future. Remove it and its ID (same as Release does when
        // cancelling), otherwise a later blocking CompleteJob on the dead job ID would wait forever.
        // Any refs callers still hold now point at nothing: Get returns nullptr and Release is a no-op.
        m_futureAssets.erase(futureIt);
        DeleteAssetID(assetID);
    }
    return cancelled;
}



//----------------------------------------------------------------------------------------------------------------------
uint32_t AssetManager::GetRefCount(AssetID assetID) const
{
	auto it = m_refCounts.find(assetID);
    if (it != m_refCounts.end())
    {
        return it->second;
	}
    return 0;
}



//----------------------------------------------------------------------------------------------------------------------
AssetID AssetManager::RequestAssetID()
{
	std::unique_lock<std::mutex> lock(m_assetIdMutex);
    if (m_nextAssetID == AssetID::Invalid)
    {
        ERROR_AND_DIE("AssetManager::RequestAssetID - Asset ID overflowed.");
	}
    return m_nextAssetID++;
}



//----------------------------------------------------------------------------------------------------------------------
AssetID AssetManager::GetAssetID(AssetKey const& key) const
{
	auto assetID_it = m_assetIDs.find(key);
    if (assetID_it != m_assetIDs.end())
    {
        return assetID_it->second;
    }
	return AssetID::Invalid;
}



//----------------------------------------------------------------------------------------------------------------------
AssetID AssetManager::LoadSynchronousInternal(AssetKey key)
{
	AssetID assetID = GetAssetID(key);

    if (IsValid(assetID))
    {
        // If the asset ID exists already, this asset is either loaded or future
        if (IsFuture(assetID))
        {
            TryCancelOrCompleteFuture(assetID);
        }

		// At this point, either the asset was just loaded from the future, or it was already loaded
        // If not loaded, we must have just cancelled the future, so fallthrough and load
        if (IsLoaded(assetID))
        {
            return assetID;
        }
	}

    // At this point we know the asset is not loaded or future

	AssetLoaderFunction loader = GetLoaderFunction(key.m_typeIndex);
    if (!loader)
    {
        LogError(key.m_name, AssetManagerError::LoaderNotFound);
		return AssetID::Invalid;
    }

    // ~Actually load the asset~
    Asset* asset = loader(key.m_name);

    if (!asset)
    {
        LogError(key.m_name, AssetManagerError::FailedToLoad);
        if (IsValid(assetID))
        {
            // Don't leave a stale ID behind that is neither loaded nor future
            DeleteAssetID(assetID);
        }
        return AssetID::Invalid;
    }

    // Name must be set before completing, same as the async path, since Complete*Load may use it (e.g. to load dependencies)
    asset->m_name = key.m_name;

    // ~Complete the load~
    bool succeeded = asset->CompleteSyncLoad();
    if (!succeeded)
    {
        asset->ReleaseResources();
        delete asset;
        if (IsValid(assetID))
        {
            // Don't leave a stale ID behind that is neither loaded nor future
            DeleteAssetID(assetID);
        }
		return AssetID::Invalid;
    }

	LogLoaded(key);

    if (!IsValid(assetID))
    {
        // The only cases where assetID could already be valid at this point is if it was a future that we cancelled in order to load now,
        // or if we are reloading the asset
        assetID = RequestAssetID();
        m_assetIDs[key] = assetID;
    }

    asset->m_name = key.m_name;
    asset->m_assetID = assetID;

    LoadedAsset& loaded = m_loadedAssets[assetID];
    loaded.m_asset = asset;
    loaded.m_key = key;

    // Ref count is changed by the caller (LoadSynchronous), so that async/reload fallbacks don't double count
    return assetID;
}



//----------------------------------------------------------------------------------------------------------------------
AssetID AssetManager::AsyncLoadInternal(AssetKey key, int priority /*= 0*/)
{
    AssetID assetID = GetAssetID(key);
    if (IsValid(assetID))
    {
        // Either loaded or future
        return assetID;
    }

    if (!g_jobSystem)
    {
        return LoadSynchronousInternal(key);
    }

	AssetLoaderFunction loader = GetLoaderFunction(key.m_typeIndex);
    if (!loader)
    {
		LogError(key.m_name, AssetManagerError::LoaderNotFound);
		return AssetID::Invalid;
    }

    assetID = RequestAssetID();
    m_assetIDs[key] = assetID;

    AsyncLoadAssetJob* loadJob = new AsyncLoadAssetJob();
    loadJob->m_assetKey = key;
    loadJob->m_assetID = assetID;
    loadJob->m_loaderFunc = loader;
    loadJob->SetPriority(priority);

    JobID jobID = g_jobSystem->PostLoadingJob(loadJob);

    LogAsyncLoadStarted(key);

    FutureAsset futureAsset;
    futureAsset.m_jobID = jobID;
    futureAsset.m_assetID = assetID;
    futureAsset.m_key = key;
    m_futureAssets.emplace(assetID, futureAsset);

    return futureAsset.m_assetID;
}



//----------------------------------------------------------------------------------------------------------------------
AssetID AssetManager::AsyncReloadInternal(AssetID assetID, AssetKey key, int priority /*= 0*/)
{
    ASSERT_OR_DIE(IsValid(assetID) && (GetAssetID(key) == assetID), "AssetManager::AsyncReloadInternal - trying to reload an invalid assetID.");

    if (IsFuture(assetID))
    {
        // Already in the process of being async loaded, no need to restart it? or should we try to cancel and restart?
        return assetID;
    }

    // At this point we know the asset is already loaded
	ASSERT_OR_DIE(IsLoaded(assetID), "AssetManager::AsyncReloadInternal - AssetID was valid, but asset was not future or loaded.");

	UnloadAsset(assetID, true);

    if (!g_jobSystem)
    {
		return LoadSynchronousInternal(key);
    }

	AssetLoaderFunction loader = GetLoaderFunction(key.m_typeIndex);
    if (!loader)
    {
        LogError(key.m_name, AssetManagerError::LoaderNotFound);
		return AssetID::Invalid;
    }

    AsyncLoadAssetJob* loadJob = new AsyncLoadAssetJob();
    loadJob->m_assetKey = key;
    loadJob->m_assetID = assetID;
    loadJob->m_loaderFunc = loader;
    loadJob->SetPriority(priority);

    JobID jobID = g_jobSystem->PostLoadingJob(loadJob);

    LogAsyncLoadStarted(key);

    FutureAsset futureAsset;
    futureAsset.m_jobID = jobID;
    futureAsset.m_assetID = assetID;
	futureAsset.m_key = key;
    m_futureAssets.emplace(assetID, futureAsset);

    return assetID;
}



//----------------------------------------------------------------------------------------------------------------------
void AssetManager::ChangeRefCount(AssetID assetID, int32_t delta)
{
	int32_t absDelta = std::abs(delta);
    if (absDelta > 999'999)
    {
		ERROR_AND_DIE("AssetManager::ChangeRefCount - Ref count delta is extremely large. Bug?");
    }

    if (delta > 0)
    {
		m_refCounts[assetID] += delta;
    }
    else if (delta < 0)
    {
        auto it = m_refCounts.find(assetID);
        if (it != m_refCounts.end())
        {
			uint32_t& refCount = it->second;

            if (static_cast<uint32_t>(absDelta) >= refCount)
            {
                refCount = 0;
                return;
            }

			int32_t newRefCount = static_cast<int32_t>(refCount) + delta;
            refCount = newRefCount;
        }
    }
}



//----------------------------------------------------------------------------------------------------------------------
bool AssetManager::UnloadAsset(AssetID assetID, bool isReloading /*= false*/)
{
	ASSERT_OR_DIE(!IsFuture(assetID), "AssetManager::UnloadAsset - This should be called after removing the asset from future.");
	ASSERT_OR_DIE(IsLoaded(assetID), "AssetManager::UnloadAsset - This should only be called if the asset is already loaded.");

	AssetKey key = m_loadedAssets.at(assetID).m_key;

    m_loadedAssets.at(assetID).m_asset->ReleaseResources();

    // Delete loaded asset
    delete m_loadedAssets.at(assetID).m_asset;
    m_loadedAssets.erase(assetID);

	LogUnloaded(key);

    // Delete asset ID from table, unless doing a reload in which case we want to keep the asset ID and ref count
    if (!isReloading)
    {
		DeleteAssetID(assetID);
    }

    return true;
}



//----------------------------------------------------------------------------------------------------------------------
bool AssetManager::TryCompleteFuture(AssetID assetID, bool blocking /*= false*/)
{
    bool completed = false;
    auto futureIt = m_futureAssets.find(assetID);
    if (futureIt != m_futureAssets.end())
    {
        completed = g_jobSystem->CompleteJob(futureIt->second.m_jobID, blocking);
    }
    return completed;
}



//----------------------------------------------------------------------------------------------------------------------
bool AssetManager::TryCancelOrCompleteFuture(AssetID assetID)
{
    bool completed = false;
    auto futureIt = m_futureAssets.find(assetID);
    if (futureIt != m_futureAssets.end())
    {
        bool cancelled = g_jobSystem->TryCancelLoadingJob(futureIt->second.m_jobID);
        if (!cancelled)
        {
            completed = g_jobSystem->CompleteJob(futureIt->second.m_jobID, true);
        }

        // CompleteJob should remove from future Assets, but we need to manually do it if it was cancelled
        if (cancelled)
        {
            m_futureAssets.erase(futureIt);
        }
    }
    return completed;
}



//----------------------------------------------------------------------------------------------------------------------
void AssetManager::DeleteAssetID(AssetID assetID)
{
    for (auto idIt = m_assetIDs.begin(); idIt != m_assetIDs.end(); ++idIt)
    {
        if (idIt->second == assetID)
        {
            m_assetIDs.erase(idIt);
            break;
        }
    }

    // Delete ref count entry
    m_refCounts.erase(assetID);
}



//----------------------------------------------------------------------------------------------------------------------
AssetLoaderFunction AssetManager::GetLoaderFunction(std::type_index typeIndex) const
{
	auto loaderFuncIt = m_loaderFuncs.find(typeIndex);
    if (loaderFuncIt != m_loaderFuncs.end())
    {
        return loaderFuncIt->second;
	}
    return nullptr;
}



//----------------------------------------------------------------------------------------------------------------------
void AssetManager::LogAsyncLoadStarted([[maybe_unused]] AssetKey key) const
{
    #if defined(DEBUG_ASSET_MANAGER)
        auto debugNameIt = m_loaderDebugNames.find(key.m_typeIndex);
        const char* debugNameStr = (debugNameIt != m_loaderDebugNames.end()) ? debugNameIt->second.ToCStr() : "Unknown Asset Type";
        DevConsoleUtils::Log(Rgba8::Goldenrod, "Started Async %s load: %s", debugNameStr, key.m_name.ToCStr());
    #endif // defined(DEBUG_ASSET_MANAGER)
}



//----------------------------------------------------------------------------------------------------------------------
void AssetManager::LogAsyncLoadCompleted([[maybe_unused]] AssetKey key) const
{
    #if defined(DEBUG_ASSET_MANAGER)
        auto debugNameIt = m_loaderDebugNames.find(key.m_typeIndex);
        const char* debugNameStr = (debugNameIt != m_loaderDebugNames.end()) ? debugNameIt->second.ToCStr() : "Unknown Asset Type";
        DevConsoleUtils::Log(Rgba8::PastelGreen, "Completed Async %s Load: %s", debugNameStr, key.m_name.ToCStr());
    #endif // defined(DEBUG_ASSET_MANAGER)
}



//----------------------------------------------------------------------------------------------------------------------
void AssetManager::LogLoaded([[maybe_unused]] AssetKey key) const
{
    #if defined(DEBUG_ASSET_MANAGER)
        auto debugNameIt = m_loaderDebugNames.find(key.m_typeIndex);
        const char* debugNameStr = (debugNameIt != m_loaderDebugNames.end()) ? debugNameIt->second.ToCStr() : "Unknown Asset Type";
        DevConsoleUtils::Log(Rgba8::LightOceanBlue, "Loaded %s: '%s' successfully.", debugNameStr, key.m_name.ToCStr());
	#endif // defined(DEBUG_ASSET_MANAGER)
}



//----------------------------------------------------------------------------------------------------------------------
void AssetManager::LogUnloaded([[maybe_unused]] AssetKey key) const
{
	#if defined(DEBUG_ASSET_MANAGER)
        auto debugNameIt = m_loaderDebugNames.find(key.m_typeIndex);
        const char* debugNameStr = (debugNameIt != m_loaderDebugNames.end()) ? debugNameIt->second.ToCStr() : "Unknown Asset Type";
        DevConsoleUtils::Log(Rgba8::DarkOceanBlue, "Unloaded %s: '%s' successfully.", debugNameStr, key.m_name.ToCStr());
	#endif // defined(DEBUG_ASSET_MANAGER)
}



//----------------------------------------------------------------------------------------------------------------------
void AssetManager::LogError(Name assetName, AssetManagerError errorType)
{
    switch (errorType)
    {
        case AssetManagerError::FailedToLoad:
            DevConsoleUtils::LogError("Asset '%s' failed to load.", assetName.ToCStr());
			break;
        case AssetManagerError::LoaderNotFound:
            DevConsoleUtils::LogError("Asset loader for '%s' not found.", assetName.ToCStr());
            break;
        case AssetManagerError::None:
            // Fallthrough
        default:
            DevConsoleUtils::LogError("Asset '%s' encountered an unknown error.", assetName.ToCStr());
			break;
    }
}



//----------------------------------------------------------------------------------------------------------------------
bool AssetManager::StaticReload(NamedProperties& params)
{
    Name assetName = params.Get<std::string>("name", "");
	Name assetTypeName = params.Get<std::string>("type", "");

    if (g_assetManager)
    {
        AssetKey assetKey;
        if (g_assetManager->FindAssetKeyByTypeName(assetName, assetTypeName, assetKey))
        {
            assetKey.m_name = assetName;
			AssetID assetID = g_assetManager->GetAssetID(assetKey);
            if (!g_assetManager->IsValid(assetID))
            {
                DevConsoleUtils::LogError("Cannot reload %s '%s', it is not loaded.", assetTypeName.ToCStr(), assetName.ToCStr());
                return false;
            }

			g_assetManager->AsyncReloadInternal(assetID, assetKey, 0);
            return true;
        }
    }
    return false;
}



//----------------------------------------------------------------------------------------------------------------------
bool AssetManager::StaticReloadAllAssets(NamedProperties&)
{
    if (!g_assetManager)
    {
        return false;
    }

    if (g_assetManager->m_futureAssets.size() > 0)
    {
        DevConsoleUtils::LogError("Cannot reload all assets while there are still %i assets in the process of being async loaded.", static_cast<int>(g_assetManager->m_futureAssets.size()));
        return false;
	}

    auto copy = g_assetManager->m_assetIDs;

    for (std::pair<AssetKey, AssetID> const& assetPair : copy)
	{
		AssetID assetID = assetPair.second;
        AssetKey assetKey = assetPair.first;

        if (g_assetManager->FindAssetKey(assetID, assetKey))
        {
            g_assetManager->AsyncReloadInternal(assetID, assetKey, 0);
        }
	}

    return false;
}



//----------------------------------------------------------------------------------------------------------------------
bool AssetManager::StaticReloadAllAssetsOfType(NamedProperties& params)
{
    Name assetTypeName = params.Get<std::string>("type", "");

    if (!g_assetManager)
    {
        return false;
    }

    std::type_index typeIndexToReload = std::type_index(typeid(void));
    for (auto& debugNamePair : g_assetManager->m_loaderDebugNames)
    {
        if (debugNamePair.second == assetTypeName)
        {
            typeIndexToReload = debugNamePair.first;
            break;
        }
    }

    auto copy = g_assetManager->m_assetIDs;
    for (std::pair<AssetKey, AssetID> const& assetPair : copy)
    {
		AssetID assetID = assetPair.second;
		AssetKey assetKey = assetPair.first;
        if (assetKey.m_typeIndex == typeIndexToReload)
        {
            g_assetManager->AsyncReloadInternal(assetID, assetKey, 0);
        }
    }

    return false;
}
