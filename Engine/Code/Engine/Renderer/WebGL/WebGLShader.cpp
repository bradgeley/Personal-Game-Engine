// Bradley Christensen - 2022-2026
#include "Game/Framework/EngineBuildPreferences.h"

#if defined(RENDERER_WEBGL)

#include "WebGLShader.h"
#include "WebGLInternal.h"
#include "Engine/Core/ErrorUtils.h"
#include "Engine/Core/StringUtils.h"
#include "Engine/Renderer/InputLayout.h"
#include <cstdlib>
#include <vector>



//----------------------------------------------------------------------------------------------------------------------
// Finds the register number at the end of a name, after the given suffix letter: "CameraConstants_b2" -> 2
//
static int GetRegisterFromName(std::string const& name, char registerLetter)
{
	size_t underscoreIndex = name.rfind('_');
	if (underscoreIndex == std::string::npos || underscoreIndex + 2 > name.size() || name[underscoreIndex + 1] != registerLetter)
	{
		return -1;
	}

	std::string digits = name.substr(underscoreIndex + 2);
	size_t bracketIndex = digits.find('['); // Sampler arrays report "name[0]"
	if (bracketIndex != std::string::npos)
	{
		digits = digits.substr(0, bracketIndex);
	}
	if (digits.empty())
	{
		return -1;
	}
	for (char digit : digits)
	{
		if (digit < '0' || digit > '9')
		{
			return -1;
		}
	}
	return atoi(digits.c_str());
}



//----------------------------------------------------------------------------------------------------------------------
WebGLShader::WebGLShader(ShaderConfig const& config) : Shader(config)
{
}



//----------------------------------------------------------------------------------------------------------------------
bool WebGLShader::IsValid()
{
	return m_program != 0 || m_needsCompile;
}



//----------------------------------------------------------------------------------------------------------------------
void WebGLShader::ReleaseResources()
{
	if (m_program != 0 && IsOnWebGLThread())
	{
		glDeleteProgram((GLuint) m_program);
	}
	m_program = 0;
}



//----------------------------------------------------------------------------------------------------------------------
bool WebGLShader::FullCompileFromSource(std::string const& sourceCode)
{
	ReleaseResources();

	m_sourceCode = sourceCode;
	m_needsCompile = true;

	if (IsOnWebGLThread())
	{
		CompileAndLink();
	}
	return true;
}



//----------------------------------------------------------------------------------------------------------------------
uint32_t WebGLShader::GetOrCompileProgram()
{
	if (m_needsCompile && IsOnWebGLThread())
	{
		CompileAndLink();
	}
	return m_program;
}



//----------------------------------------------------------------------------------------------------------------------
void WebGLShader::CompileAndLink()
{
	m_needsCompile = false;

	GLuint vertexShader = (GLuint) CompileStage(GL_VERTEX_SHADER, "VERTEX_SHADER");
	GLuint fragmentShader = (GLuint) CompileStage(GL_FRAGMENT_SHADER, "FRAGMENT_SHADER");

	GLuint program = glCreateProgram();
	glAttachShader(program, vertexShader);
	glAttachShader(program, fragmentShader);

	// Attribute i of the input layout is location i, found by its semantic name
	std::vector<InputLayoutAttribute> const& attributes = m_config.m_inputLayout.m_attributes;
	for (int attributeIndex = 0; attributeIndex < (int) attributes.size(); ++attributeIndex)
	{
		InputLayoutAttribute const& attribute = attributes[attributeIndex];
		std::string attributeName = attribute.m_semantic.ToString();
		if (attribute.m_semanticIndex != 0)
		{
			attributeName += StringUtils::StringF("%u", attribute.m_semanticIndex);
		}
		glBindAttribLocation(program, (GLuint) attributeIndex, attributeName.c_str());
	}

	glLinkProgram(program);

	GLint linkStatus = GL_FALSE;
	glGetProgramiv(program, GL_LINK_STATUS, &linkStatus);
	if (linkStatus != GL_TRUE)
	{
		GLint logLength = 0;
		glGetProgramiv(program, GL_INFO_LOG_LENGTH, &logLength);
		std::string log((size_t) (logLength > 1 ? logLength : 1), '\0');
		glGetProgramInfoLog(program, logLength, nullptr, log.data());
		ERROR_AND_DIE(StringUtils::StringF("Failed to link shader %s:\n%s", m_config.m_name.ToCStr(), log.c_str()));
	}

	glDetachShader(program, vertexShader);
	glDetachShader(program, fragmentShader);
	glDeleteShader(vertexShader);
	glDeleteShader(fragmentShader);

	m_program = program;
	BindBlocksAndSamplers();
}



//----------------------------------------------------------------------------------------------------------------------
uint32_t WebGLShader::CompileStage(uint32_t stageType, char const* stageDefine)
{
	// The source's own #version line (if any) must go: the header's has to come first
	std::string body = m_sourceCode;
	size_t versionIndex = body.find("#version");
	if (versionIndex != std::string::npos)
	{
		size_t lineEnd = body.find('\n', versionIndex);
		body.erase(versionIndex, (lineEnd == std::string::npos) ? std::string::npos : lineEnd - versionIndex);
	}

	std::string header = StringUtils::StringF(
		"#version 300 es\n"
		"#define %s\n"
		"precision highp float;\n"
		"precision highp int;\n"
		"precision highp sampler2D;\n"
		"#line 1\n", stageDefine);
	std::string fullSource = header + body;

	GLuint shader = glCreateShader((GLenum) stageType);
	char const* sourcePointer = fullSource.c_str();
	glShaderSource(shader, 1, &sourcePointer, nullptr);
	glCompileShader(shader);

	GLint compileStatus = GL_FALSE;
	glGetShaderiv(shader, GL_COMPILE_STATUS, &compileStatus);
	if (compileStatus != GL_TRUE)
	{
		GLint logLength = 0;
		glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &logLength);
		std::string log((size_t) (logLength > 1 ? logLength : 1), '\0');
		glGetShaderInfoLog(shader, logLength, nullptr, log.data());
		ERROR_AND_DIE(StringUtils::StringF("Failed to compile %s for shader %s (%s):\n%s", stageDefine, m_config.m_name.ToCStr(), m_config.m_sourceFilePath.c_str(), log.c_str()));
	}
	return shader;
}



//----------------------------------------------------------------------------------------------------------------------
void WebGLShader::BindBlocksAndSamplers()
{
	GLuint program = (GLuint) m_program;
	char nameBuffer[256];

	GLint numBlocks = 0;
	glGetProgramiv(program, GL_ACTIVE_UNIFORM_BLOCKS, &numBlocks);
	for (GLint blockIndex = 0; blockIndex < numBlocks; ++blockIndex)
	{
		GLsizei nameLength = 0;
		glGetActiveUniformBlockName(program, (GLuint) blockIndex, (GLsizei) sizeof(nameBuffer), &nameLength, nameBuffer);
		std::string blockName(nameBuffer, (size_t) nameLength);
		int bindingPoint = GetRegisterFromName(blockName, 'b');
		ASSERT_OR_DIE(bindingPoint >= 0, StringUtils::StringF("Shader %s: uniform block %s needs a _b<register> suffix.", m_config.m_name.ToCStr(), blockName.c_str()));
		glUniformBlockBinding(program, (GLuint) blockIndex, (GLuint) bindingPoint);
	}

	// Sampler uniforms are set once: which texture unit each one reads
	glUseProgram(program);
	GLint numUniforms = 0;
	glGetProgramiv(program, GL_ACTIVE_UNIFORMS, &numUniforms);
	for (GLint uniformIndex = 0; uniformIndex < numUniforms; ++uniformIndex)
	{
		GLsizei nameLength = 0;
		GLint size = 0;
		GLenum type = 0;
		glGetActiveUniform(program, (GLuint) uniformIndex, (GLsizei) sizeof(nameBuffer), &nameLength, &size, &type, nameBuffer);
		if (type != GL_SAMPLER_2D && type != GL_UNSIGNED_INT_SAMPLER_2D && type != GL_INT_SAMPLER_2D)
		{
			continue;
		}

		std::string uniformName(nameBuffer, (size_t) nameLength);
		int textureUnit = GetRegisterFromName(uniformName, 't');
		ASSERT_OR_DIE(textureUnit >= 0, StringUtils::StringF("Shader %s: sampler %s needs a _t<register> suffix.", m_config.m_name.ToCStr(), uniformName.c_str()));
		GLint location = glGetUniformLocation(program, uniformName.c_str());
		glUniform1i(location, textureUnit);
	}
}

#endif // RENDERER_WEBGL
