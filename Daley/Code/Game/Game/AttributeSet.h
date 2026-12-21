// Bradley Christensen - 2022-2026
#pragma once
#include "AttributeDisplayInfo.h"
#include "Engine/Core/Name.h"
#include <array>
#include <cstdint>



class BinaryArchive;
struct EntityDebugContext;



//----------------------------------------------------------------------------------------------------------------------
// Set of attributes and their values. All attributes are stored locally, up to a max count 
//
struct AttributeSet
{
public:

    AttributeSet();
    explicit AttributeSet(void const* xmlElement);

	template <typename T>
    T GetValue(Name attribute, T defaultValue = 0, bool errorIfNotFound = false) const;

	template <typename T>
    void SetValue(Name attribute, T value);

	template <typename T>
	T AddValue(Name attribute, T delta);

    void Clear();

    void Serialize(BinaryArchive& archive);

	void AppendDebugString(EntityDebugContext& debugContext) const;

	void operator+=(AttributeSet const& other);
	AttributeSet operator+(AttributeSet const& other) const;
	AttributeSet operator*(double value) const;

    static std::string FormatAttribute(Name attr, double value);

private:

	void Error(const char* message, Name attribute) const;

public:

    static constexpr int s_maxAttributes = 32;

public:

    uint8_t m_count = 0;
    std::array<Name, s_maxAttributes> m_keys = {};
    std::array<double, s_maxAttributes> m_values = {};
};



//----------------------------------------------------------------------------------------------------------------------
template<typename T>
inline T AttributeSet::GetValue(Name attribute, T defaultValue, bool errorIfNotFound) const
{
	static_assert(std::is_arithmetic<T>::value, "AttributeSet::GetValue - T must be an arithmetic type");

	for (int i = 0; i < m_count; ++i)
	{
		if (m_keys[i] == attribute)
		{
			return static_cast<T>(m_values[i]);
		}
	}

	if (errorIfNotFound)
	{
		Error("AttributeSet::GetValue - attribute not found in set", attribute);
	}

	return defaultValue;
}



//----------------------------------------------------------------------------------------------------------------------
template<typename T>
inline void AttributeSet::SetValue(Name attribute, T value)
{
	static_assert(std::is_arithmetic<T>::value, "AttributeSet::SetValue - T must be an arithmetic type");

	for (int i = 0; i < m_count; ++i)
	{
		if (m_keys[i] == attribute)
		{
			m_values[i] = static_cast<double>(value);
			return;
		}
	}

	if (m_count >= s_maxAttributes)
	{
		Error("AttributeSet::SetValue - exceeded s_maxAttributes, raise the cap or reduce the number of attributes on this ability.", attribute);
	}

	m_keys[m_count] = attribute;
	m_values[m_count] = static_cast<double>(value);
	m_count++;
}



//----------------------------------------------------------------------------------------------------------------------
template<typename T>
inline T AttributeSet::AddValue(Name attribute, T delta)
{
	static_assert(std::is_arithmetic<T>::value, "AttributeSet::AddValue - T must be an arithmetic type");

	for (int i = 0; i < m_count; ++i)
	{
		if (m_keys[i] == attribute)
		{
			m_values[i] += static_cast<double>(delta);
			return static_cast<T>(m_values[i]);
		}
	}

	if (m_count >= s_maxAttributes)
	{
		Error("AttributeSet::AddValue - exceeded s_maxAttributes, raise the cap or reduce the number of attributes on this ability.", attribute);
	}

	m_keys[m_count] = attribute;
	m_values[m_count] = static_cast<double>(delta);
	m_count++;
	return static_cast<T>(m_values[m_count - 1]);
}
