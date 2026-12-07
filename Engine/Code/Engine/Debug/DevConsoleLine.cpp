// Bradley Christensen - 2022-2026
#include "DevConsoleLine.h"
#include "Engine/Time/Time.h"



//----------------------------------------------------------------------------------------------------------------------
DevConsoleLine::DevConsoleLine(std::string const& line, Rgba8 const& tint) : m_line(line), m_tint(tint)
{
    Time::GetLocalTimeString(m_timestamp, sizeof(m_timestamp));
}
