// Bradley Christensen - 2022-2026
#include "Engine/Renderer/Shader.h"
#include "Game/Framework/EngineBuildPreferences.h"
#include "Engine/Core/XmlUtils.h"
#include "Engine/Core/ErrorUtils.h"
#include "Engine/Core/StringUtils.h"



//----------------------------------------------------------------------------------------------------------------------
Shader::Shader(ShaderConfig const& config) : m_config(config)
{
	
}



//----------------------------------------------------------------------------------------------------------------------
ShaderConfig ShaderConfig::MakeFromXML(char const* xmlFilePath)
{
	ShaderConfig result;

	XmlDocument doc;
	XmlError succeeded = doc.LoadFile(xmlFilePath);
	ASSERT_OR_DIE(succeeded == tinyxml2::XML_SUCCESS, StringUtils::StringF("Failed to load ShaderConfig XML file %s", xmlFilePath));
	XmlElement* element = doc.RootElement();
	ASSERT_OR_DIE(element, StringUtils::StringF("ShaderConfig XML file %s has no root element", xmlFilePath));
	result.m_name = XmlUtils::ParseXmlAttribute(*element, "name", Name::Invalid);
	result.m_sourceFilePath = XmlUtils::ParseXmlAttribute(*element, "source", "");
	#if defined(RENDERER_WEBGL)
		// The web build reads the GLSL ES twin of each HLSL shader, next to it (see WebGLShader)
		size_t const extensionIndex = result.m_sourceFilePath.rfind(".hlsl");
		if (extensionIndex != std::string::npos)
		{
			result.m_sourceFilePath.replace(extensionIndex, 5, ".glsl");
		}
	#endif
	// Missing attributes keep the defaults (VertexMain/PixelMain) instead of becoming empty entry point names
	result.m_pixelEntry = XmlUtils::ParseXmlAttribute(*element, "pixel", result.m_pixelEntry);
	result.m_vertexEntry = XmlUtils::ParseXmlAttribute(*element, "vertex", result.m_vertexEntry);

	XmlElement const* inputLayoutElement = element->FirstChildElement("InputLayout");
	if (inputLayoutElement)
	{
		constexpr uint32_t maxInputSlots = 20;
		int numBytesInInputLayoutSlot[maxInputSlots] = { 0 };
		XmlElement const* attributeElement = inputLayoutElement->FirstChildElement("InputLayoutAttribute");
		while (attributeElement)
		{
			InputLayoutAttribute attribute;
			std::string inputLayoutSemanticString = XmlUtils::ParseXmlAttribute(*attributeElement, "semantic", "");
			attribute.m_semantic = inputLayoutSemanticString;
			attribute.m_semanticIndex = (uint32_t) XmlUtils::ParseXmlAttribute(*attributeElement, "semanticIndex", 0);
			std::string formatString = XmlUtils::ParseXmlAttribute(*attributeElement, "format", "");
			attribute.m_format = InputLayout::GetInputLayoutAttributeFormatFromString(formatString);
			attribute.m_inputSlot = (uint32_t) XmlUtils::ParseXmlAttribute(*attributeElement, "inputSlot", 0);
			ASSERT_OR_DIE(attribute.m_inputSlot < maxInputSlots, StringUtils::StringF("ShaderConfig XML file %s: inputSlot %u is out of range", xmlFilePath, attribute.m_inputSlot));
			attribute.m_alignedByteOffset = numBytesInInputLayoutSlot[attribute.m_inputSlot];
			numBytesInInputLayoutSlot[attribute.m_inputSlot] += InputLayout::GetNumBytesForFormat(attribute.m_format);
			attribute.m_isPerInstance = XmlUtils::ParseXmlAttribute(*attributeElement, "isPerInstance", false);

			result.m_inputLayout.m_attributes.push_back(attribute);
			attributeElement = attributeElement->NextSiblingElement("InputLayoutAttribute");
		}
	}

	return result;
}
