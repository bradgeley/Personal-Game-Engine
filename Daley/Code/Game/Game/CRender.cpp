// Bradley Christensen - 2022-2026
#include "CRender.h"
#include "Engine/Core/BinaryArchive.h"
#include "Engine/Core/XmlUtils.h"



//----------------------------------------------------------------------------------------------------------------------
CRender::CRender(void const* xmlElement)
{
    XmlElement const& elem = *reinterpret_cast<XmlElement const*>(xmlElement);
    m_renderRadius = 0.5f * XmlUtils::ParseXmlAttribute(elem, "scale", m_renderRadius);
    m_renderOffset = XmlUtils::ParseXmlAttribute(elem, "offset", m_renderOffset);
	m_baseTint = XmlUtils::ParseXmlAttribute(elem, "tint", m_baseTint);
	m_tint = m_baseTint;

	std::string layerName = XmlUtils::ParseXmlAttribute(elem, "layer", "unit");
	m_renderLayer = RenderDepth::GetRenderLayerByName(layerName.c_str());

	bool rotateSprite = XmlUtils::ParseXmlAttribute(elem, "rotateSprite", false);
	SetRotateSprite(rotateSprite);
}



//----------------------------------------------------------------------------------------------------------------------
void CRender::SetRotateSprite(bool rotate)
{
	if (rotate)
	{
		m_renderFlags |= static_cast<uint8_t>(RenderFlags::RotateSprite);
	}
	else
	{
		m_renderFlags &= ~static_cast<uint8_t>(RenderFlags::RotateSprite);
	}
}



//----------------------------------------------------------------------------------------------------------------------
void CRender::SetIsInCameraView(bool isInView)
{
	if (isInView)
	{
		m_renderFlags |= static_cast<uint8_t>(RenderFlags::IsInCameraView);
	}
	else
	{
		m_renderFlags &= ~static_cast<uint8_t>(RenderFlags::IsInCameraView);
	}
}



//----------------------------------------------------------------------------------------------------------------------
void CRender::SetIsHidden(bool isHidden)
{
	if (isHidden)
	{
		m_renderFlags |= static_cast<uint8_t>(RenderFlags::IsHidden);
	}
	else
	{
		m_renderFlags &= ~static_cast<uint8_t>(RenderFlags::IsHidden);
	}
}



//----------------------------------------------------------------------------------------------------------------------
void CRender::Serialize(BinaryArchive& archive)
{
    archive.Serialize(m_renderLayer);
    archive.Serialize(m_renderFlags, m_pos, m_renderOffset, m_orientation, m_renderRadius);
    archive.Serialize(m_tint, m_outlineTint, m_baseTint, m_baseOutlineTint);
}
