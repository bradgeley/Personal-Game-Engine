// Bradley Christensen - 2022-2026
#include "CTime.h"
#include "HitPayload.h"
#include "GameCommon.h"
#include "Engine/Core/BinaryArchive.h"
#include "Engine/Core/StringUtils.h"



//----------------------------------------------------------------------------------------------------------------------
bool CTime::IsSlowed() const
{
	if (GetIsSlowImmuneThisFrame())
	{
		return false;
	}
	return m_remainingSlowDuration > 0.f || GetIsSlowedThisFrame();
}



//----------------------------------------------------------------------------------------------------------------------
bool CTime::IsHasted() const
{
	return m_remainingHasteDuration > 0.f || GetIsHastedThisFrame();
}



//----------------------------------------------------------------------------------------------------------------------
float CTime::GetEntityTimeDilation() const
{
	float timeDilation = 1.f;
	if (IsHasted())
	{
		timeDilation *= StaticGameSettings::s_hasteStatusTimeDilation;
	}
	if (IsSlowed())
	{
		timeDilation *= StaticGameSettings::s_slowStatusTimeDilation;
	}
	return timeDilation;
}



//----------------------------------------------------------------------------------------------------------------------
void CTime::TakePayload(HitPayload const& payload)
{
	float slowTaken = payload.m_slowDuration * (1.f - m_slowResistance);
	m_remainingSlowDuration += slowTaken;
	m_remainingHasteDuration += payload.m_hasteDuration;
}



//----------------------------------------------------------------------------------------------------------------------
bool CTime::GetIsSlowedThisFrame() const
{
	return (static_cast<uint8_t>(m_timeFlags) & static_cast<uint8_t>(TimeFlags::SlowedThisFrame)) != 0;
}



//----------------------------------------------------------------------------------------------------------------------
bool CTime::GetIsHastedThisFrame() const
{
	return (static_cast<uint8_t>(m_timeFlags) & static_cast<uint8_t>(TimeFlags::HastedThisFrame)) != 0;
}



//----------------------------------------------------------------------------------------------------------------------
bool CTime::GetIsSlowImmuneThisFrame() const
{
	return (static_cast<uint8_t>(m_timeFlags) & static_cast<uint8_t>(TimeFlags::SlowImmuneThisFrame)) != 0;
}



//----------------------------------------------------------------------------------------------------------------------
void CTime::SetIsSlowedThisFrame(bool isSlowed)
{
	if (isSlowed)
	{
		m_timeFlags = static_cast<TimeFlags>(static_cast<uint8_t>(m_timeFlags) | static_cast<uint8_t>(TimeFlags::SlowedThisFrame));
	}
	else
	{
		m_timeFlags = static_cast<TimeFlags>(static_cast<uint8_t>(m_timeFlags) & ~static_cast<uint8_t>(TimeFlags::SlowedThisFrame));
	}
}



//----------------------------------------------------------------------------------------------------------------------
void CTime::SetIsHastedThisFrame(bool isHasted)
{
	if (isHasted)
	{
		m_timeFlags = static_cast<TimeFlags>(static_cast<uint8_t>(m_timeFlags) | static_cast<uint8_t>(TimeFlags::HastedThisFrame));
	}
	else
	{
		m_timeFlags = static_cast<TimeFlags>(static_cast<uint8_t>(m_timeFlags) & ~static_cast<uint8_t>(TimeFlags::HastedThisFrame));
	}
}



//----------------------------------------------------------------------------------------------------------------------
void CTime::SetIsSlowImmuneThisFrame(bool isSlowImmune)
{
	if (isSlowImmune)
	{
		m_timeFlags = static_cast<TimeFlags>(static_cast<uint8_t>(m_timeFlags) | static_cast<uint8_t>(TimeFlags::SlowImmuneThisFrame));
	}
	else
	{
		m_timeFlags = static_cast<TimeFlags>(static_cast<uint8_t>(m_timeFlags) & ~static_cast<uint8_t>(TimeFlags::SlowImmuneThisFrame));
	}
}



//----------------------------------------------------------------------------------------------------------------------
void CTime::AppendDebugString(std::string& out_string) const
{
	if (IsSlowed())
	{
		out_string += StringUtils::StringF("Slow: %.1f\n", m_remainingSlowDuration);
	}
	if (GetIsSlowImmuneThisFrame())
	{
		out_string += "Slow Immune\n";
	}
	if (IsHasted())
	{
		out_string += StringUtils::StringF("Haste: %.1f\n", m_remainingHasteDuration);
	}
}



//----------------------------------------------------------------------------------------------------------------------
void CTime::Serialize(BinaryArchive& archive)
{
    archive.Serialize(m_clock); // On its own so the rest can be written together, which is faster
    archive.Serialize(m_timeFlags, m_remainingSlowDuration, m_remainingHasteDuration, m_slowResistance);
}
