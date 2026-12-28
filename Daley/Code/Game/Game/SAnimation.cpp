// Bradley Christensen - 2022-2026
#include "SAnimation.h"
#include "CAnimation.h"
#include "CRender.h"
#include "SCAssetManager.h"
#include "SCTime.h"
#include "Engine/Assets/AssetManager.h"
#include "Engine/Assets/GridSpriteSheet.h"
#include "Engine/Core/StringUtils.h"
#include "Engine/ECS/AdminSystem.h"
#include "Engine/ECS/SystemContext.h"
#include <thread>



//----------------------------------------------------------------------------------------------------------------------
// Sprite sheets one Run job has already looked up this frame. There are only a handful of sheets, so a short linear
// search over a fixed array replaces a hash lookup per entity. Each job keeps its own on the stack, so no locking.
//
struct SpriteSheetLookupCache
{
    static constexpr int s_maxSheets = 16;

    GridSpriteSheet const* Get(AssetID sheetID, AssetManager const& assetManager);

    AssetID m_sheetIDs[s_maxSheets];
    GridSpriteSheet const* m_sheets[s_maxSheets] = {};
    int m_numSheets = 0;
};



//----------------------------------------------------------------------------------------------------------------------
GridSpriteSheet const* SpriteSheetLookupCache::Get(AssetID sheetID, AssetManager const& assetManager)
{
    for (int i = 0; i < m_numSheets; ++i)
    {
        if (m_sheetIDs[i] == sheetID)
        {
            return m_sheets[i];
        }
    }

    // First entity using this sheet in this job. A sheet that isn't loaded yet is cached as null too, since it can't
    // finish loading partway through this job
    GridSpriteSheet const* spriteSheet = assetManager.Get<GridSpriteSheet>(sheetID);
    if (m_numSheets < s_maxSheets)
    {
        m_sheetIDs[m_numSheets] = sheetID;
        m_sheets[m_numSheets] = spriteSheet;
        ++m_numSheets;
    }
    return spriteSheet;
}



//----------------------------------------------------------------------------------------------------------------------
void SAnimation::Startup()
{
	AddReadDependencies<CRender, SCTime>();
	AddWriteDependencies<CAnimation, SCAssetManager>();

	int numThreads = std::thread::hardware_concurrency();
    if (numThreads > 1)
    {
		SetSystemSplittingNumJobs(numThreads - 1);
    }
}



//----------------------------------------------------------------------------------------------------------------------
void SAnimation::PreRun(SystemContext const& context) const
{
    // Pull async load calls into PreRun so that Run can be split

	// Write Dependencies
    auto& animStorage = context.GetArrayStorage<CAnimation>();
    SCAssetManager& scAssetManager = context.GetSingleton<SCAssetManager>();
    AssetManager& assetManager = *scAssetManager.GetAssetManager();

    for (auto it = context.Iterate<CAnimation>(); it.IsValid(); ++it)
    {
        // Initialize sprite sheet and animation instance if not already done
        CAnimation& anim = animStorage[it];

        if (anim.m_gridSpriteSheet == AssetID::Invalid && anim.m_spriteSheetName != Name::Invalid)
        {
            // Released when the CAnimation is destroyed or assigned over (must have whole ECS write access, so should be ok)
            anim.m_gridSpriteSheet = assetManager.AsyncLoad<GridSpriteSheet>(anim.m_spriteSheetName);

            // Plus one ref per sheet for the whole state, so it doesn't unload whenever no entity is using it
            if (scAssetManager.m_residentSpriteSheets.find(anim.m_spriteSheetName) == scAssetManager.m_residentSpriteSheets.end())
            {
                scAssetManager.m_residentSpriteSheets[anim.m_spriteSheetName] = assetManager.AsyncLoad<GridSpriteSheet>(anim.m_spriteSheetName);
            }
        }
    }
}



//----------------------------------------------------------------------------------------------------------------------
void SAnimation::Shutdown() const
{
    SCAssetManager& scAssetManager = g_ecs->GetSingleton<SCAssetManager>();
    AssetManager& assetManager = *scAssetManager.GetAssetManager();

    for (auto const& [name, assetID] : scAssetManager.m_residentSpriteSheets)
    {
        assetManager.Release(assetID);
    }
    scAssetManager.m_residentSpriteSheets.clear();
}



//----------------------------------------------------------------------------------------------------------------------
// For still sprites (trees, towers, projectiles): a single frame that is the only anim in its group can't change unless a
// different group is requested, so there's nothing to pick or update
//
static bool IsPlayingStillSprite(CAnimation const& anim)
{
    if (!anim.m_animInstance.IsValid())
    {
        return false;
    }

    SpriteAnimationDef const& currentDef = anim.m_animInstance.GetDef();
    return currentDef.GetType() == SpriteAnimationType::SingleFrame && currentDef.IsOnlyAnimInGroup() && currentDef.GetAnimGroupName() == anim.m_pendingAnimRequest.m_animGroupName;
}



//----------------------------------------------------------------------------------------------------------------------
void SAnimation::Run(SystemContext const& context) const
{
    // Read Dependencies
	auto& renderStorage = context.GetArrayStorageConst<CRender>();
	SCTime const& time = context.GetSingletonConst<SCTime>();
    SCAssetManager const& scAssetManager = context.GetSingletonConst<SCAssetManager>();
    AssetManager const& assetManager = *scAssetManager.GetAssetManager();

    // Write Dependencies
	auto& animStorage = context.GetArrayStorage<CAnimation>();

    SpriteSheetLookupCache spriteSheetCache;

    for (auto it = context.Iterate<CRender, CAnimation>(); it.IsValid(); ++it)
    {
        CRender const& render = renderStorage[it];
        if (!render.GetIsInCameraView())
        {
            continue;
        }

		// Initialize sprite sheet and animation instance if not already done
        CAnimation& anim = animStorage[it];

        if (anim.m_pendingAnimRequest.m_animGroupName == Name::Invalid)
        {
			PlayAnimationRequest defaultRequest;
			defaultRequest.m_animGroupName = anim.m_defaultAnimationName;
			defaultRequest.m_priority = 0;
			defaultRequest.m_animSpeedMultiplier = 1.f;
			defaultRequest.m_direction = Vec2::MakeFromUnitCircleDegrees(render.m_orientation);
            anim.PlayAnimation(defaultRequest);
		}

        GridSpriteSheet const* spriteSheet = spriteSheetCache.Get(anim.m_gridSpriteSheet, assetManager);
        if (!spriteSheet)
        {
            anim.m_animInstance = SpriteAnimation(); // invalidate stale data
			continue; // Wait until the sprite sheet is loaded before proceeding
        }

        if (IsPlayingStillSprite(anim))
        {
            continue;
        }

        SpriteAnimationGroup const* animGroup = spriteSheet->GetAnimationGroup(anim.m_pendingAnimRequest.m_animGroupName);
        ASSERT_OR_DIE(animGroup != nullptr, StringUtils::StringF("SAnimation::Run - Sprite sheet does not have a %s animation.", anim.m_pendingAnimRequest.m_animGroupName.ToCStr()));

        Vec2 prevDir = anim.m_animInstance.IsValid() ? anim.m_animInstance.GetDef().GetDirection() : Vec2::ZeroVector;
        SpriteAnimationDef const*  bestAnim = animGroup->GetBestAnimForDir(anim.m_pendingAnimRequest.m_direction, prevDir);
        ASSERT_OR_DIE(bestAnim != nullptr, StringUtils::StringF("SAnimation::Run - No animation found for dir in %s animation group.", anim.m_pendingAnimRequest.m_animGroupName.ToCStr()));

        bool didStart = true;
        if (anim.m_animInstance.IsValid())
        {
            Name currentGroup = anim.m_animInstance.GetDef().GetAnimGroupName();
            didStart = (bestAnim->GetAnimGroupName() != currentGroup);
            anim.m_animInstance.ChangeDef(*bestAnim, didStart);
        }
        else
        {
            anim.m_animInstance = bestAnim->MakeAnimInstance(0, 1);
        }

        if (anim.m_animInstance.IsValid())
        {
			anim.m_animInstance.SetSpeedMultiplier(anim.m_pendingAnimRequest.m_animSpeedMultiplier);

            float animDeltaSeconds = context.m_deltaSeconds;
            if (didStart && anim.m_pendingAnimRequest.m_startTimeSeconds >= 0.f)
            {
                // Includes this frame, since the world time has already been updated
                animDeltaSeconds = static_cast<float>(time.m_currentTimeSeconds) - anim.m_pendingAnimRequest.m_startTimeSeconds;
            }
            anim.m_animInstance.Update(animDeltaSeconds);
		}
	}
}
