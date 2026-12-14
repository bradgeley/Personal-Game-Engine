// Bradley Christensen - 2022-2026
#include "CAnimation.h"
#include "Engine/Assets/AssetManager.h"
#include "Engine/Core/BinaryArchive.h"
#include "Engine/Core/XmlUtils.h"



//----------------------------------------------------------------------------------------------------------------------
static std::string s_defaultAnimName = "idle";



//----------------------------------------------------------------------------------------------------------------------
bool PlayAnimationRequest::GetClearWhenFinished() const
{
	return (m_flags & static_cast<uint8_t>(PlayAnimationFlags::ClearWhenFinished)) != 0;
}



//----------------------------------------------------------------------------------------------------------------------
void PlayAnimationRequest::SetClearWhenFinished(bool clearWhenFinished)
{
	if (clearWhenFinished)
	{
		m_flags |= static_cast<uint8_t>(PlayAnimationFlags::ClearWhenFinished);
	}
	else
	{
		m_flags &= ~static_cast<uint8_t>(PlayAnimationFlags::ClearWhenFinished);
	}
}



//----------------------------------------------------------------------------------------------------------------------
CAnimation::CAnimation(void const* xmlElement)
{
    XmlElement const& elem = *reinterpret_cast<XmlElement const*>(xmlElement);
	m_spriteSheetName = XmlUtils::ParseXmlAttribute(elem, "spriteSheet", Name::Invalid);
    m_defaultAnimationName = XmlUtils::ParseXmlAttribute(elem, "defaultAnim", Name(s_defaultAnimName));
    m_swirlOffset = XmlUtils::ParseXmlAttribute(elem, "swirlOffset", m_swirlOffset);
}



//----------------------------------------------------------------------------------------------------------------------
CAnimation::~CAnimation()
{
    if (g_assetManager && m_gridSpriteSheet != AssetID::Invalid)
    {
        g_assetManager->Release(m_gridSpriteSheet);
        m_gridSpriteSheet = AssetID::Invalid;
    }
}



//----------------------------------------------------------------------------------------------------------------------
CAnimation::CAnimation(CAnimation const& other)
{
    *this = other;
}



//----------------------------------------------------------------------------------------------------------------------
CAnimation& CAnimation::operator=(CAnimation const& other)
{
    if (this == &other)
    {
        return *this;
    }

    if (g_assetManager && m_gridSpriteSheet != AssetID::Invalid)
    {
        g_assetManager->Release(m_gridSpriteSheet);
    }

    m_renderStyle = other.m_renderStyle;
    m_swirlOffset = other.m_swirlOffset;
    m_pendingAnimRequest = other.m_pendingAnimRequest;
    m_spriteSheetName = other.m_spriteSheetName;
    m_defaultAnimationName = other.m_defaultAnimationName;
    m_gridSpriteSheet = AssetID::Invalid; // Not shared, see header
    m_animInstance = other.m_animInstance;
    m_burnInstance = other.m_burnInstance;
    m_hasteInstance = other.m_hasteInstance;
    m_slowInstance = other.m_slowInstance;
    return *this;
}



//----------------------------------------------------------------------------------------------------------------------
bool CAnimation::PlayAnimation(PlayAnimationRequest const& request, bool force /*= false*/)
{
    if (!force && m_pendingAnimRequest.m_priority > request.m_priority)
    {
        return false;
    }

	m_pendingAnimRequest = request;

    return true;
}



//----------------------------------------------------------------------------------------------------------------------
// Only what picks the animation. What's playing isn't saved, SAnimation starts it again. The swirl offset comes from the def.
//
void CAnimation::Serialize(BinaryArchive& archive)
{
    archive.Serialize(m_renderStyle, m_spriteSheetName, m_defaultAnimationName);
}
