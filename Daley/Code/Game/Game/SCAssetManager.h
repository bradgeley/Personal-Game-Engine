// Bradley Christensen - 2022-2025
#pragma once
#include "Engine/Assets/AssetID.h"
#include "Engine/Core/Name.h"
#include <unordered_map>



class AssetManager;



//----------------------------------------------------------------------------------------------------------------------
class SCAssetManager
{
public:

	AssetManager const* GetAssetManager() const			{ return m_assetManager; }
	AssetManager* GetAssetManager()						{ return m_assetManager; }
	void SetAssetManager(AssetManager* assetManager)	{ m_assetManager = assetManager; }

	// Owned by SAnimation: one ref per entity sprite sheet seen this state, so a sheet stays loaded while no entity
	// is using it (e.g. between projectiles) instead of unloading and reloading. Released in SAnimation::Shutdown.
	std::unordered_map<Name, AssetID> m_residentSpriteSheets;

private:

	AssetManager* m_assetManager = nullptr;
};