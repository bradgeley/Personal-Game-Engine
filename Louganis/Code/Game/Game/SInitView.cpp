// Bradley Christensen - 2022-2025
#include "SInitView.h"
#include "SCRenderer.h"
#include "Engine/ECS/SystemContext.h"
#include "CRender.h"
#include "SCCamera.h"
#include "SCWindow.h"
#include "Engine/Renderer/Renderer.h"
#include "Engine/Window/Window.h"
#include "Engine/Math/GeometryUtils.h"



//----------------------------------------------------------------------------------------------------------------------
void SInitView::Startup()
{
    AddReadDependencies<SCCamera, SCWindow>();
    AddWriteDependencies<CRender, SCRenderer>();
}



//----------------------------------------------------------------------------------------------------------------------
void SInitView::Run(SystemContext const& context) const
{
	SCWindow const& window = context.GetSingletonConst<SCWindow>();
	SCRenderer& scRenderer = context.GetSingleton<SCRenderer>();
	Renderer& renderer = *scRenderer.GetRenderer();

	SCCamera const& camera = context.GetSingletonConst<SCCamera>();
    AABB2 cameraBounds = camera.m_camera.GetTranslatedOrthoBounds2D();

    renderer.BeginCameraAndWindow(&camera.m_camera, window.GetWindow());
    renderer.ClearScreen(Rgba8::LightGray);

	auto& renderStorage = context.GetArrayStorage<CRender>();

    for (auto it = context.Iterate<CRender>(); it.IsValid(); ++it)
    {
        CRender& render = renderStorage[it];

        bool isInView = GeometryUtils::DoesDiscOverlapAABB(render.GetRenderPosition(), render.m_renderRadius, cameraBounds);
        render.SetIsInCameraView(isInView);
    }
}
