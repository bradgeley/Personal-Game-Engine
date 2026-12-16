// Bradley Christensen - 2022-2026
#include "StringUtils.h"
#include "Engine/Debug/DevConsoleUtils.h"
#include "Engine/Math/IntVec2.h"
#include "Engine/Math/MathUtils.h"
#include <cstdlib>



//----------------------------------------------------------------------------------------------------------------------
constexpr char ASCII_UPPER_TO_LOWER = 'a' - 'A'; // Dest (lower) - Source (upper) = upper -> lower
constexpr char ASCII_LOWER_TO_UPPER = 'A' - 'a'; // Dest (upper) - Source (lower) = lower -> upper




//----------------------------------------------------------------------------------------------------------------------
Strings StringUtils::SplitStringOnAnyDelimiter(std::string const& string, std::string const& delimiters)
{
    if (string == "")
    {
        return {};
    }

    Strings result;

    std::string line = "";
    line.reserve(string.size());

    for (char const& c : string)
    {
        if (DoesStringContain(delimiters, c))
        {
            result.emplace_back(line);
            line.clear();
            continue;
        }
        line += c;
    }

    result.emplace_back(line);

    return result;
}



//----------------------------------------------------------------------------------------------------------------------
Strings StringUtils::SplitStringOnDelimiter(std::string const& string, char delimiter)
{
    if (string == "")
    {
        return {};
    }

    Strings result;

    std::string line = "";
    line.reserve(string.size());
    
    for (char const& c : string)
    {
        if (c == delimiter)
        {
            result.emplace_back(line);
            line.clear();
            continue;
        }
        line += c;
    }

    result.emplace_back(line);
    
    return result;
}



//----------------------------------------------------------------------------------------------------------------------
std::string StringUtils::GetToLower(std::string const& string)
{
    std::string result;
    result.reserve(string.size());
    for (char c : string)
    {
        if (IsUpper(c))
        {
            c += ASCII_UPPER_TO_LOWER;
        }
        result += c;
    }
    return result;
}



//----------------------------------------------------------------------------------------------------------------------
void StringUtils::ToLower(std::string& out_string)
{
    for (char& c : out_string)
    {
        if (IsUpper(c))
        {
            c += ASCII_UPPER_TO_LOWER;
        }
    }
}



//----------------------------------------------------------------------------------------------------------------------
char StringUtils::ToLowerChar(char c)
{
    if (IsUpper(c))
    {
        return static_cast<char>(c + ASCII_UPPER_TO_LOWER);
    }
    return c;
}



//----------------------------------------------------------------------------------------------------------------------
void StringUtils::ToUpper(std::string& out_string)
{
    for (char& c : out_string)
    {
        if (IsLower(c))
        {
            c += ASCII_LOWER_TO_UPPER;
        }
    }
}



//----------------------------------------------------------------------------------------------------------------------
char StringUtils::ToUpperChar(char c)
{
    if (IsLower(c))
    {
        return static_cast<char>(c + ASCII_LOWER_TO_UPPER);
    }
    return c;
}



//----------------------------------------------------------------------------------------------------------------------
// Move characters to the leftmost position possible until there is no whitespace in the string
// - Probably much more efficient than copying the string, filling it with no whitespace chars, then copying back.
void StringUtils::TrimWhitespace(std::string& out_string)
{
    int noWhitespaceIndex = 0;
    for (int i = 0; i < (int) out_string.size(); ++i)
    {
        char& c = out_string[i];
        if (!IsWhitespace(c))
        {
            out_string[noWhitespaceIndex] = c;
            noWhitespaceIndex++;
        }
    }
    out_string.resize(noWhitespaceIndex);
}



//----------------------------------------------------------------------------------------------------------------------
void StringUtils::TrimEdgeWhitespace(std::string& out_string)
{
    TrimLeadingWhitespace(out_string);
    TrimTrailingWhitespace(out_string);
}



//----------------------------------------------------------------------------------------------------------------------
void StringUtils::TrimLeadingWhitespace(std::string& out_string)
{
    size_t i = 0;
    while (i < out_string.size() && IsWhitespace(out_string[i]))
    {
        ++i;
    }
    out_string.erase(0, i);
}



//----------------------------------------------------------------------------------------------------------------------
void StringUtils::TrimTrailingWhitespace(std::string& out_string)
{
    int numTrailingWhitespace = 0;
    for (int i = (int) out_string.size() - 1; i >= 0; --i)
    {
        char& c = out_string[i];
        if (IsWhitespace(c))
        {
            numTrailingWhitespace++;
        }
        else break;
    }
    out_string.erase(out_string.end() - numTrailingWhitespace, out_string.end());
}



//----------------------------------------------------------------------------------------------------------------------
bool StringUtils::IsWhitespace(char c)
{
    return (c == ' ') || (c == '\r') || (c == '\t') || (c == '\n') || (c == '\f') || (c == '\v');
}



//----------------------------------------------------------------------------------------------------------------------
bool StringUtils::IsUpper(char c)
{
    return c >= 'A' && c <= 'Z';
}



//----------------------------------------------------------------------------------------------------------------------
bool StringUtils::IsLower(char c)
{
    return c >= 'a' && c <= 'z';
}



//----------------------------------------------------------------------------------------------------------------------
bool StringUtils::DoesStringContain(std::string const& string, char c)
{
    for (char const& character : string)
    {
        if (character == c)
        {
            return true;
        }
    }
    return false;
}



//----------------------------------------------------------------------------------------------------------------------
int StringUtils::CountStringsByDelimiter(std::string const& string, char delimiter)
{
    int count = 1;
    for (char const& c : string)
    {
        if (c == delimiter)
        {
            count++;
        }
    }
    return count;
}



//----------------------------------------------------------------------------------------------------------------------
int StringUtils::GetLongestStringIndex(Strings const& strings)
{
    int longestIndex = 0;
    int longestLength = 0;
    for (int i = 0; i < (int) strings.size(); ++i)
    {
        if ((int) strings[i].size() > longestLength)
        {
            longestLength = (int) strings[i].size();
            longestIndex = i;
        }
    }
    return longestIndex;
}



//----------------------------------------------------------------------------------------------------------------------
bool StringUtils::StringToBool(std::string const& boolAsString)
{
    std::string lower = GetToLower(boolAsString);
    if (lower == "true" || lower == "1" || lower == "yes")
    {
        return true;
    }
    if (lower == "false" || lower == "0" || lower == "no")
    {
        return false;
    }

	DevConsoleUtils::LogError("StringToBool: Arg {%s} did not contain a valid bool string (true/false, 1/0, yes/no)", boolAsString.c_str());
    return false;
}



//----------------------------------------------------------------------------------------------------------------------
int StringUtils::StringToInt(std::string const& intAsString)
{
    return atoi(intAsString.c_str());
}



//----------------------------------------------------------------------------------------------------------------------
uint32_t StringUtils::StringToUInt(std::string const& uintAsString)
{
	// strtoul instead of atoi, which overflows (undefined behavior) for values above INT_MAX
	return static_cast<uint32_t>(strtoul(uintAsString.c_str(), nullptr, 10));
}



//----------------------------------------------------------------------------------------------------------------------
float StringUtils::StringToFloat(std::string const& floatAsString)
{
    return (float) atof(floatAsString.c_str());
}



//----------------------------------------------------------------------------------------------------------------------
Rgba8 StringUtils::StringToRgba8(std::string const& rgba8AsString)
{
    Rgba8 result;
    Strings asStrings = SplitStringOnDelimiter(rgba8AsString, ',');
    if (asStrings.size() <= 2 || asStrings.size() >= 5)
    {
		DevConsoleUtils::LogError("StringToRgba8: Arg {%s} did not contain 3-4 numbers 0-255 separated by commas e.g. (255,255,255,50)", rgba8AsString.c_str());
    }

    if (asStrings.size() >= 3)
    {
        result.r = (uint8_t) MathUtils::Clamp(StringToInt(asStrings[0]), 0, 255);
        result.g = (uint8_t) MathUtils::Clamp(StringToInt(asStrings[1]), 0, 255);
        result.b = (uint8_t) MathUtils::Clamp(StringToInt(asStrings[2]), 0, 255);
    }
    if (asStrings.size() >= 4)
    {
        result.a = (uint8_t) MathUtils::Clamp(StringToInt(asStrings[3]), 0, 255);
    }
    return result;
}



//----------------------------------------------------------------------------------------------------------------------
Vec2 StringUtils::StringToVec2(std::string const& vec2AsString)
{
    Vec2 result;
    Strings asStrings = SplitStringOnDelimiter(vec2AsString, ',');
    if (asStrings.size() <= 1 || asStrings.size() >= 3)
    {
		DevConsoleUtils::LogError("StringToVec2: Arg {%s} did not contain 2 floats separated by commas e.g. {5.55,-6.876}", vec2AsString.c_str());
    }

    if (asStrings.size() >= 2)
    {
        result.x = StringToFloat(asStrings[0]);
        result.y = StringToFloat(asStrings[1]);
    }
    
    return result;
}



//----------------------------------------------------------------------------------------------------------------------
IntVec2 StringUtils::StringToIntVec2(std::string const& intVec2AsString)
{
    IntVec2 result;
    Strings asStrings = SplitStringOnDelimiter(intVec2AsString, ',');
    if (asStrings.size() <= 1 || asStrings.size() >= 3)
    {
		DevConsoleUtils::LogError("StringToIntVec2: Arg {%s} did not contain 2 ints separated by commas e.g. {5,-6}", intVec2AsString.c_str());
    }

    if (asStrings.size() >= 2)
    {
        result.x = StringToInt(asStrings[0]);
        result.y = StringToInt(asStrings[1]);
    }
    
    return result;
}



//----------------------------------------------------------------------------------------------------------------------
Strings StringUtils::CSVToStrings(std::string const& stringsAsString)
{
    return SplitStringOnDelimiter(stringsAsString, ',');
}



//----------------------------------------------------------------------------------------------------------------------
std::string StringUtils::Rgba8ToString(Rgba8 const& rgba8)
{
    std::string result;
	result += std::to_string(static_cast<int>(rgba8.r));
	result += ",";
	result += std::to_string(static_cast<int>(rgba8.g));
	result += ",";
	result += std::to_string(static_cast<int>(rgba8.b));
    result += ",";
	result += std::to_string(static_cast<int>(rgba8.a));
    return result;
}



//----------------------------------------------------------------------------------------------------------------------
bool StringUtils::DoesStringContainChar(std::string const& string, uint8_t character)
{
    for (char const& c : string)
    {
        if ((uint8_t) c == character)
        {
            return true;
        } 
    }
    return false;
}



//----------------------------------------------------------------------------------------------------------------------
std::size_t StringUtils::CaseInsensitiveStringHash::operator()(std::string_view input) const noexcept
{
    #if INTPTR_MAX == INT64_MAX
        constexpr size_t FNV_offset = 1469598103934665603ULL;
        constexpr size_t FNV_prime = 1099511628211ULL;
    #else
        constexpr size_t FNV_offset = 2166136261U;
        constexpr size_t FNV_prime = 16777619U;
    #endif

    size_t hash = FNV_offset;
    for (unsigned char c : input)
    {
        if (IsUpper(c))
        {
            c = c + ASCII_UPPER_TO_LOWER;
        }
        hash ^= c;
        hash *= FNV_prime;
    }
    return hash;
}



//----------------------------------------------------------------------------------------------------------------------
bool StringUtils::CaseInsensitiveStringEquals::operator()(std::string_view a, std::string_view b) const noexcept
{
    size_t aSize = a.size();
    size_t bSize = b.size();
    if (aSize != bSize)
    {
        return false;
    }

    for (size_t i = 0; i < aSize; ++i)
    {
        unsigned char ca = a[i];
        unsigned char cb = b[i];

		// Do comparison in lower case to avoid case sensitivity

        if (IsUpper(ca))
        {
            ca += ASCII_UPPER_TO_LOWER;
        }
        if (IsUpper(cb))
        {
            cb += ASCII_UPPER_TO_LOWER;
        }

        if (ca != cb)
        {
            return false;
        }
    }
    return true;
}
