// Bradley Christensen - 2022-2026
#include "CProjectile.h"
#include "EntityDebugContext.h"
#include "Engine/Core/BinaryArchive.h"
#include "Engine/Core/StringUtils.h"



//----------------------------------------------------------------------------------------------------------------------
CProjectile::CProjectile(void const*)
{

}



//----------------------------------------------------------------------------------------------------------------------
bool CProjectile::NextTarget()
{
	if (m_currentTargetIndex + 1 > m_numChains)
	{
		return false;
	}
	m_currentTargetIndex++;
	return true;
}



//----------------------------------------------------------------------------------------------------------------------
HitPayload CProjectile::GetMainTargetPayload() const
{
	return m_onHitComp.m_payload;
}



//----------------------------------------------------------------------------------------------------------------------
HitPayload CProjectile::GetSplashPayload() const
{
	return m_onHitComp.m_splashOnHit.m_payload;
}



//----------------------------------------------------------------------------------------------------------------------
void CProjectile::AppendDebugString(EntityDebugContext& debugContext) const
{
	for (int i = 0; i < static_cast<int>(m_targets.size()); ++i)
	{
		debugContext.m_debugString += StringUtils::StringF("Target %d: %u\n", i, m_targets[i].GetIndex());
	}
	debugContext.m_debugString += StringUtils::StringF("Proj Speed: %.1f\n", m_projSpeed);

	m_onHitComp.AppendDebugString(debugContext);
}



//----------------------------------------------------------------------------------------------------------------------
void CProjectile::Serialize(BinaryArchive& archive)
{
    archive.Serialize(m_currentTargetIndex, m_numChains, m_targets, m_targetPos, m_accumulatedTime, m_projSpeed, m_onHitComp);
    archive.Serialize(m_flavors);
}
