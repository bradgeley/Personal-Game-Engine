// Bradley Christensen - 2022-2026
#include "DevConsoleCommandInfo.h"
#include "Engine/Core/StringUtils.h"
#include <cstdlib>



//----------------------------------------------------------------------------------------------------------------------
DevConsoleCommandInfo::DevConsoleCommandInfo(Name commandName) : m_commandName(commandName)
{

}



//----------------------------------------------------------------------------------------------------------------------
DevConsoleCommandInfo::DevConsoleCommandInfo(Name commandName, Name argName, DevConsoleArgType argType) : m_commandName(commandName)
{
	AddArg(argName, argType); 
}



//----------------------------------------------------------------------------------------------------------------------
std::string DevConsoleCommandInfo::ToString() const
{
	std::string result = StringUtils::StringF("%s ", m_commandName.ToCStr());
	for (int argIndex = 0; argIndex < (int) m_argNames.size(); ++argIndex)
	{
		Name argName = m_argNames[argIndex];
		DevConsoleArgType argType = m_argTypes[argIndex];
		result.append(StringUtils::StringF("%s=%s", argName.ToCStr(), ArgTypeToString(argType).c_str()));

		if (argIndex < (int) m_argNames.size() - 1)
		{
			result.append(", ");
		}
	}
	return result;
}



//----------------------------------------------------------------------------------------------------------------------
void DevConsoleCommandInfo::AddArg(Name argName, DevConsoleArgType argType)
{
	m_argNames.emplace_back(argName);
	m_argTypes.emplace_back(argType);
}



//----------------------------------------------------------------------------------------------------------------------
DevConsoleArgType DevConsoleCommandInfo::GetArgType(Name argName) const
{
	for (int i = 0; i < (int) m_argNames.size(); ++i)
	{
		if (argName == m_argNames[i])
		{
			return m_argTypes[i];
		}
	}
	return DevConsoleArgType::None;
}



//----------------------------------------------------------------------------------------------------------------------
int DevConsoleCommandInfo::GetArgIndex(std::string const& argName) const
{
	for (int i = 0; i < (int) m_argNames.size(); ++i)
	{
		if (m_argNames[i] == argName)
		{
			return i;
		}
	}
	return -1;
}



//----------------------------------------------------------------------------------------------------------------------
static bool IsValidUIntString(std::string const& value)
{
	if (value.empty())
	{
		return false;
	}
	for (char c : value)
	{
		if (c < '0' || c > '9')
		{
			return false;
		}
	}
	return true;
}



//----------------------------------------------------------------------------------------------------------------------
static bool IsValidIntString(std::string const& value)
{
	if (!value.empty() && (value[0] == '-' || value[0] == '+'))
	{
		return IsValidUIntString(value.substr(1));
	}
	return IsValidUIntString(value);
}



//----------------------------------------------------------------------------------------------------------------------
static bool IsValidFloatString(std::string const& value)
{
	if (value.empty())
	{
		return false;
	}
	char* end = nullptr;
	strtof(value.c_str(), &end);
	return end == value.c_str() + value.size();
}



//----------------------------------------------------------------------------------------------------------------------
// Matches what StringUtils::StringToBool accepts
static bool IsValidBoolString(std::string const& value)
{
	std::string lower = StringUtils::GetToLower(value);
	return lower == "true" || lower == "false" || lower == "1" || lower == "0" || lower == "yes" || lower == "no";
}



//----------------------------------------------------------------------------------------------------------------------
// Matches what StringUtils::StringToVec2 accepts: 2 floats separated by a comma
static bool IsValidVec2String(std::string const& value)
{
	size_t commaIndex = value.find(',');
	if (commaIndex == std::string::npos)
	{
		return false;
	}
	return IsValidFloatString(value.substr(0, commaIndex)) && IsValidFloatString(value.substr(commaIndex + 1));
}



//----------------------------------------------------------------------------------------------------------------------
bool DevConsoleCommandInfo::IsValidArgValue(std::string const& value, DevConsoleArgType argType)
{
	switch (argType)
	{
		case DevConsoleArgType::Int:
			return IsValidIntString(value);
		case DevConsoleArgType::UInt:
			return IsValidUIntString(value);
		case DevConsoleArgType::Float:
			return IsValidFloatString(value);
		case DevConsoleArgType::Bool:
			return IsValidBoolString(value);
		case DevConsoleArgType::Vec2:
			return IsValidVec2String(value);
		default:
			break;
	}
	return true;
}



//----------------------------------------------------------------------------------------------------------------------
std::string DevConsoleCommandInfo::ArgTypeToString(DevConsoleArgType argType)
{
	switch (argType)
	{
		case DevConsoleArgType::Int:
			return "Int";
		case DevConsoleArgType::UInt:
			return "UInt";
		case DevConsoleArgType::Float:
			return "Float";
		case DevConsoleArgType::Bool:
			return "Bool";
		case DevConsoleArgType::String:
			return "String";
		case DevConsoleArgType::Name:
			return "Name";
		case DevConsoleArgType::Vec2:
			return "Vec2";
		default:
			break;
	}
	return "";
}
