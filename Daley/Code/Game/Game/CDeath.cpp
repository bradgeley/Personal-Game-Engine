// Bradley Christensen - 2022-2026
#include "CDeath.h"
#include "Engine/Core/BinaryArchive.h"
#include "Engine/Core/XmlUtils.h"
#include "Engine/Core/ErrorUtils.h"



//----------------------------------------------------------------------------------------------------------------------
CDeath::CDeath(void const* xmlElement)
{
    XmlElement const& elem = *reinterpret_cast<XmlElement const*>(xmlElement);

	m_deathAnimationName	= XmlUtils::ParseXmlAttribute(elem, "deathAnimation", m_deathAnimationName);
	m_corpseDurationSeconds = XmlUtils::ParseXmlAttribute(elem, "corpseDurationSeconds", 1.f);
	m_goldReward			= XmlUtils::ParseXmlAttribute(elem, "baseGoldReward", 0.f);
	m_expReward				= XmlUtils::ParseXmlAttribute(elem, "baseExpReward", 0.f);
	ASSERT_OR_DIE(m_expReward >= 0, "CDeath: baseExpReward must be non-negative");
}



//----------------------------------------------------------------------------------------------------------------------
bool CDeath::GetIsDead() const
{
	return GetDiedThisFrame() || (m_deathFlags & static_cast<uint8_t>(DeathTags::IsDead)) != 0;
}



//----------------------------------------------------------------------------------------------------------------------
bool CDeath::GetDiedThisFrame() const
{
	return (m_deathFlags & static_cast<uint8_t>(DeathTags::DiedThisFrame)) != 0;
}



//----------------------------------------------------------------------------------------------------------------------
void CDeath::SetIsDead(bool isDead)
{
	if (isDead)
	{
		m_deathFlags |= static_cast<uint8_t>(DeathTags::IsDead);
	}
	else
	{
		m_deathFlags &= ~static_cast<uint8_t>(DeathTags::IsDead);
	}
}



//----------------------------------------------------------------------------------------------------------------------
void CDeath::SetDiedThisFrame(bool diedThisFrame)
{
	if (diedThisFrame)
	{
		m_deathFlags |= static_cast<uint8_t>(DeathTags::DiedThisFrame);
	}
	else
	{
		m_deathFlags &= ~static_cast<uint8_t>(DeathTags::DiedThisFrame);
	}
}



//----------------------------------------------------------------------------------------------------------------------
// DiedThisFrame has to be saved: it's set at the end of a frame and pays out gold and experience on the next one
//
void CDeath::Serialize(BinaryArchive& archive)
{
    archive.Serialize(m_deathFlags, m_timeOfDeathSeconds, m_deathAnimationName, m_corpseDurationSeconds, m_goldReward, m_expReward);
}
