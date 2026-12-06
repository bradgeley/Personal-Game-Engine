// Bradley Christensen - 2022-2025
#include "SCamera.h"
#include "SCRenderer.h"
#include "Engine/ECS/SystemContext.h"
#include "SCCamera.h"
#include "SCWindow.h"
#include "CPlayerController.h"
#include "CRender.h"
#include "Engine/Window/Window.h"
#include "Engine/Renderer/Renderer.h"



//----------------------------------------------------------------------------------------------------------------------
void SCamera::Startup()
{
    AddWriteDependencies<SCCamera, SCRenderer>();
    AddReadDependencies<CRender, SCWindow>();
}



//----------------------------------------------------------------------------------------------------------------------
void SCamera::Run(SystemContext const& context) const
{
	SCWindow const& window = context.GetSingletonConst<SCWindow>();
	SCRenderer& scRenderer = context.GetSingleton<SCRenderer>();
	Renderer& renderer = *scRenderer.GetRenderer();

	SCCamera& camera = context.GetSingleton<SCCamera>();
	auto& renderStorage = context.GetArrayStorageConst<CRender>();

    Vec2 cameraDims = Vec2(window.GetWindow()->GetAspect() * camera.m_baseOrthoHeight, camera.m_baseOrthoHeight);
    Vec2 cameraMins = -cameraDims * 0.5f * camera.m_zoomAmount;
    Vec2 cameraMaxs =  cameraDims * 0.5f * camera.m_zoomAmount;
    AABB2 cameraBounds = AABB2(cameraMins, cameraMaxs);
    camera.m_camera.SetOrthoBounds2D(cameraBounds);

    for (auto it = context.Iterate<CRender, CPlayerController>(); it.IsValid();)
    {
		camera.m_attachedEntity = it.GetEntityID();
        break;
	}

	bool attachedEntityExists = context.IsValid(camera.m_attachedEntity);
    if (attachedEntityExists)
    {
        CRender const& render = *renderStorage.Get(camera.m_attachedEntity);
        camera.m_camera.SetPosition2D(render.GetRenderPosition());
	}
    else
    {
		camera.m_attachedEntity = EntityID::Invalid;
    }

    renderer.BeginCameraAndWindow(&camera.m_camera, window.GetWindow());
}
