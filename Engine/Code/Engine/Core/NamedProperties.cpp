// Bradley Christensen - 2022-2026
#include "Engine/Core/NamedProperties.h"



//----------------------------------------------------------------------------------------------------------------------
NamedProperties::~NamedProperties()
{
    Clear();
}



//----------------------------------------------------------------------------------------------------------------------
NamedProperties::NamedProperties(NamedProperties const& other)
{
    m_properties.reserve(other.m_properties.size());
    for (auto const& [name, prop] : other.m_properties)
    {
        m_properties.emplace(name, prop->Clone());
    }
}



//----------------------------------------------------------------------------------------------------------------------
NamedProperties::NamedProperties(NamedProperties&& other) noexcept : m_properties(std::move(other.m_properties))
{
    other.m_properties.clear();
}



//----------------------------------------------------------------------------------------------------------------------
void NamedProperties::Set(Name name, char const* value)
{
	Set<std::string>(name, std::string(value));
}



//----------------------------------------------------------------------------------------------------------------------
std::string NamedProperties::Get(Name key, const char* defaultValue) const
{
    return Get<std::string>(key, std::string(defaultValue));
}



//----------------------------------------------------------------------------------------------------------------------
void NamedProperties::Clear()
{
    for (auto& prop : m_properties)
    {
        delete prop.second;
    }
    m_properties.clear();
}



//----------------------------------------------------------------------------------------------------------------------
int NamedProperties::Size() const
{
    return (int) m_properties.size();
}



//----------------------------------------------------------------------------------------------------------------------
bool NamedProperties::Contains(Name name) const
{
    return m_properties.find(name) != m_properties.end();
}



//----------------------------------------------------------------------------------------------------------------------
NamedProperties& NamedProperties::operator=(NamedProperties const& other)
{
    if (this != &other)
    {
        NamedProperties temp(other);
        *this = std::move(temp);
    }
    return *this;
}



//----------------------------------------------------------------------------------------------------------------------
NamedProperties& NamedProperties::operator=(NamedProperties&& other) noexcept
{
    if (this != &other)
    {
        Clear();
        m_properties = std::move(other.m_properties);
        other.m_properties.clear();
    }
    return *this;
}
