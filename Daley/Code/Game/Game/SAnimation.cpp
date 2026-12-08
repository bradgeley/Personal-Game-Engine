// Bradley Christensen - 2022-2026
#include "SAnimation.h"
#include "CAnimation.h"
#include "CRender.h"
#include "SCAssetManager.h"
#include "Engine/Assets/AssetManager.h"
#include "Engine/Assets/GridSpriteSheet.h"
#include "Engine/Core/StringUtils.h"
#include "Engine/ECS/AdminSystem.h"
#include "Engine/ECS/SystemContext.h"
#include <thread>



//----------------------------------------------------------------------------------------------------------------------
void SAnimation::Startup()
{
	AddReadDependencies<CRender>();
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
void SAnimation::Run(SystemContext const& context) const
{
    // Read Dependencies
	auto& renderStorage = context.GetArrayStorageConst<CRender>();
    SCAssetManager const& scAssetManager = context.GetSingletonConst<SCAssetManager>();
    AssetManager const& assetManager = *scAssetManager.GetAssetManager();

    // Write Dependencies
	auto& animStorage = context.GetArrayStorage<CAnimation>();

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

        GridSpriteSheet const* spriteSheet = assetManager.Get<GridSpriteSheet>(anim.m_gridSpriteSheet);
        if (!spriteSheet)
        {
            anim.m_animInstance = SpriteAnimation(); // invalidate stale data
			continue; // Wait until the sprite sheet is loaded before proceeding
        }

        if (anim.m_animInstance.IsValid())
        {
            // Early out for still sprites (trees, towers, projectiles): a single frame that is the only anim in its group can't
            // change unless a different group is requested, so there's nothing to pick or update
            SpriteAnimationDef const& currentDef = anim.m_animInstance.GetDef();
            if (currentDef.GetType() == SpriteAnimationType::SingleFrame && currentDef.IsOnlyAnimInGroup() && currentDef.GetAnimGroupName() == anim.m_pendingAnimRequest.m_animGroupName)
            {
                continue;
            }
        }

        SpriteAnimationGroup const* animGroup = spriteSheet->GetAnimationGroup(anim.m_pendingAnimRequest.m_animGroupName);
        ASSERT_OR_DIE(animGroup != nullptr, StringUtils::StringF("SAnimation::Run - Sprite sheet does not have a %s animation.", anim.m_pendingAnimRequest.m_animGroupName.ToCStr()));

        Vec2 prevDir = anim.m_animInstance.IsValid() ? anim.m_animInstance.GetDef().GetDirection() : Vec2::ZeroVector;
        SpriteAnimationDef const*  bestAnim = animGroup->GetBestAnimForDir(anim.m_pendingAnimRequest.m_direction, prevDir);
        ASSERT_OR_DIE(bestAnim != nullptr, StringUtils::StringF("SAnimation::Run - No animation found for dir in %s animation group.", anim.m_pendingAnimRequest.m_animGroupName.ToCStr()));

        if (anim.m_animInstance.IsValid())
        {
            Name currentGroup = anim.m_animInstance.GetDef().GetAnimGroupName();
            bool shouldRestart = (bestAnim->GetAnimGroupName() != currentGroup);
            anim.m_animInstance.ChangeDef(*bestAnim, shouldRestart);
        }
        else
        {
            anim.m_animInstance = bestAnim->MakeAnimInstance(0, 1);
        }

        if (anim.m_animInstance.IsValid())
        {
			anim.m_animInstance.SetSpeedMultiplier(anim.m_pendingAnimRequest.m_animSpeedMultiplier);
            anim.m_animInstance.Update(context.m_deltaSeconds);
		}
	}
}
