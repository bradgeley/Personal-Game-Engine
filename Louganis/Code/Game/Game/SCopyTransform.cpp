// Bradley Christensen - 2022-2025
#include "SCopyTransform.h"
#include "Engine/ECS/SystemContext.h"
#include "CRender.h"
#include "CTransform.h"



//----------------------------------------------------------------------------------------------------------------------
void SCopyTransform::Startup()
{
    AddWriteDependencies<CRender>();
    AddReadDependencies<CTransform>();
}



//----------------------------------------------------------------------------------------------------------------------
void SCopyTransform::Run(SystemContext const& context) const
{
    auto& renderStorage = context.GetArrayStorage<CRender>();
    auto& transStorage = context.GetArrayStorageConst<CTransform>();

    for (auto renderIt = context.Iterate<CRender, CTransform>(); renderIt.IsValid(); ++renderIt)
    {
        CRender& render = *renderStorage.Get(renderIt);
        CTransform const& transform = *transStorage.Get(renderIt);

        render.m_pos = transform.m_pos;
        render.m_orientation = transform.m_orientation;
    }
}



//----------------------------------------------------------------------------------------------------------------------
void SCopyTransform::Shutdown() const
{

}
