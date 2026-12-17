// Bradley Christensen - 2022-2026
#include "SoundEffectDef.h"
#include "Engine/Core/XmlUtils.h"



//----------------------------------------------------------------------------------------------------------------------
SoundEffectDef::SoundEffectDef(void const* xmlElement, std::string const& attributeName)
{
	XmlElement const& elem = *reinterpret_cast<XmlElement const*>(xmlElement);
	std::string const volumeAttributeName = attributeName + "Volume";
	m_filepath = XmlUtils::ParseXmlAttribute(elem, attributeName.c_str(), m_filepath);
	m_volume = XmlUtils::ParseXmlAttribute(elem, volumeAttributeName.c_str(), m_volume);
}
