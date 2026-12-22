// Bradley Christensen - 2022-2026
#pragma once
#include "AttributeDisplayInfo.h"
#include "Engine/Core/Name.h"
#include <array>
#include <cstdint>
#include <string>



class BinaryArchive;
struct EntityDebugContext;



//----------------------------------------------------------------------------------------------------------------------
namespace AttributeUtils
{
	std::string FormatAttribute(Name attr, double value); // The way the attribute's displayType says to
}



//----------------------------------------------------------------------------------------------------------------------
// Set of attributes and their values. All attributes are stored locally, up to MaxAttributes.
//
// Use one of the names below instead of picking a size. A new size also has to be added at the end of AttributeSet.cpp.
//
template <int MaxAttributes>
struct AttributeSet
{
	static_assert(MaxAttributes > 0 && MaxAttributes <= UINT8_MAX, "AttributeSet - m_count is a uint8_t");

public:

    AttributeSet() = default;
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

private:

	void Error(const char* message, Name attribute) const;

public:

    uint8_t m_count = 0;
    std::array<Name, MaxAttributes> m_keys = {};
    std::array<double, MaxAttributes> m_values = {};
};



//----------------------------------------------------------------------------------------------------------------------
// Every tower, and every enemy with abilities, has its own set, so they're kept small. The most a tower can have so far is
// 19, with every flavor, topping and modifier that can go on it. There's only one run, so its size matters less.
//
using AbilityAttributes = AttributeSet<24>;
using RunAttributes = AttributeSet<32>;



//----------------------------------------------------------------------------------------------------------------------
template <int MaxAttributes>
template <typename T>
inline T AttributeSet<MaxAttributes>::GetValue(Name attribute, T defaultValue, bool errorIfNotFound) const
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
template <int MaxAttributes>
template <typename T>
inline void AttributeSet<MaxAttributes>::SetValue(Name attribute, T value)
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

	if (m_count >= MaxAttributes)
	{
		Error("AttributeSet::SetValue - exceeded the max for this kind of set, raise it in AttributeSet.h or use fewer attributes.", attribute);
	}

	m_keys[m_count] = attribute;
	m_values[m_count] = static_cast<double>(value);
	m_count++;
}



//----------------------------------------------------------------------------------------------------------------------
template <int MaxAttributes>
template <typename T>
inline T AttributeSet<MaxAttributes>::AddValue(Name attribute, T delta)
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

	if (m_count >= MaxAttributes)
	{
		Error("AttributeSet::AddValue - exceeded the max for this kind of set, raise it in AttributeSet.h or use fewer attributes.", attribute);
	}

	m_keys[m_count] = attribute;
	m_values[m_count] = static_cast<double>(delta);
	m_count++;
	return static_cast<T>(m_values[m_count - 1]);
}
