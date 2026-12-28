#pragma once
// Bradley Christensen - 2022-2026
#include <vector>
#include "IntVec2.h"
#include "MathUtils.h"
#include "Engine/Core/ErrorUtils.h"



//----------------------------------------------------------------------------------------------------------------------
// Debug-only check that coords are inside the grid. Out-of-range coords can still give an in-range index
// (e.g. x = width wraps to the next row), which the vector's own debug check can't catch.
//
#ifndef GRID_ASSERT_VALID_COORDS
#if defined(_DEBUG)
#define GRID_ASSERT_VALID_COORDS(coords) ASSERT_OR_DIE(IsValidCoords(coords), "Grid coords out of bounds")
#else
#define GRID_ASSERT_VALID_COORDS(coords)
#endif
#endif



//----------------------------------------------------------------------------------------------------------------------
// FastGrid
//
// A 2D grid, row-major, using power of 2 optimization. Always 2^Pow2 by 2^Pow2, so index math needs no dimensions.
//
template<typename T, uint8_t Pow2>
class FastGrid
{
public:

	static_assert(Pow2 > 0 && Pow2 <= 8, "Pow2 must be between 1 and 8 inclusive");

    FastGrid() = default;
    FastGrid(FastGrid<T, Pow2> const& copy);
    explicit FastGrid(T const& initialValue);

    void Initialize(IntVec2 const& dimensions, T const& initialValue);
    void Clear();

    void Set(int index, T const& value);
    void Set(IntVec2 const& coords, T const& value);
    void Set(int x, int y, T const& value);
    void SetAll(T const& value);
    void SetEdges(T const& value); // All tiles along the 4 edges

    T Get(int index) const;
    T Get(int x, int y) const;
    T Get(IntVec2 const& coords) const;

    T& GetRef(int index);
    T& GetRef(int x, int y);
    T& GetRef(IntVec2 const& coords);

    T const& GetRef(int index) const;
    T const& GetRef(int x, int y) const;
    T const& GetRef(IntVec2 const& coords) const;

    int GetLastIndex() const;
    int GetSize() const;

    bool IsValidIndex(int index) const;
    bool IsValidCoords(IntVec2 const& coords) const;
    bool IsOnEdge(IntVec2 const& coords) const;
    int GetIndexForCoords(int x, int y) const;
    int GetIndexForCoords(IntVec2 const& coords) const;
    IntVec2 GetCoordsForIndex(int index) const;
    static int GetXForIndex(int index);
    static int GetYForIndex(int index);

    // Index of the neighboring cell. Returns false, and leaves out_neighborIndex alone, if it's off the grid. index must be valid.
    static bool GetIndexNorthOf(int index, int& out_neighborIndex); // +y
    static bool GetIndexSouthOf(int index, int& out_neighborIndex); // -y
    static bool GetIndexEastOf(int index, int& out_neighborIndex);  // +x
    static bool GetIndexWestOf(int index, int& out_neighborIndex);  // -x
    IntVec2 GetDimensions() const;
    int GetWidth() const;
    int GetHeight() const;
    int Size() const;
    int Count() const;

    T* GetRawData();
    T const* GetRawData() const;

    auto begin() { return m_data.begin(); }
    auto begin() const { return m_data.begin(); }
    auto end() { return m_data.end(); }
    auto end() const { return m_data.end(); }

public:

    IntVec2 m_dimensions;
    std::vector<T> m_data;
};



//----------------------------------------------------------------------------------------------------------------------
template <typename T, uint8_t Pow2>
FastGrid<T, Pow2>::FastGrid(FastGrid<T,  Pow2> const& copy) : m_data(copy.m_data), m_dimensions(copy.m_dimensions)
{

}



//----------------------------------------------------------------------------------------------------------------------
template <typename T, uint8_t Pow2>
FastGrid<T, Pow2>::FastGrid(T const& initialValue) : m_dimensions(MathUtils::Pow(2, Pow2), MathUtils::Pow(2, Pow2))
{
    m_data.resize((size_t) m_dimensions.x * m_dimensions.y);

    for (int i = 0; i < m_dimensions.x * m_dimensions.y; ++i)
    {
        m_data[i] = initialValue;
    }
}



//----------------------------------------------------------------------------------------------------------------------
template <typename T, uint8_t Pow2>
void FastGrid<T, Pow2>::Initialize(IntVec2 const& dimensions, T const& initialValue)
{
    // A FastGrid is always 2^Pow2 by 2^Pow2: the index math shifts and masks by Pow2, and the neighbor helpers assume it
    ASSERT_OR_DIE(dimensions.x == (1 << Pow2) && dimensions.y == (1 << Pow2), "FastGrid::Initialize - dimensions must be 2^Pow2 by 2^Pow2.");
    m_dimensions = dimensions;
    m_data.resize((size_t) dimensions.x * dimensions.y);

    for (int i = 0; i < dimensions.x * dimensions.y; ++i)
    {
        m_data[i] = initialValue;
    }
}



//----------------------------------------------------------------------------------------------------------------------
template <typename T, uint8_t Pow2>
void FastGrid<T, Pow2>::Clear()
{
    m_data.clear();
    m_dimensions = IntVec2::ZeroVector;
}



//----------------------------------------------------------------------------------------------------------------------
template <typename T, uint8_t Pow2>
void FastGrid<T, Pow2>::Set(int index, T const& value)
{
    m_data[index] = value;
}



//----------------------------------------------------------------------------------------------------------------------
template <typename T, uint8_t Pow2>
void FastGrid<T, Pow2>::Set(IntVec2 const& coords, T const& value)
{
    GRID_ASSERT_VALID_COORDS(coords);
    int index = GetIndexForCoords(coords);
    m_data[index] = value;
}



//----------------------------------------------------------------------------------------------------------------------
template <typename T, uint8_t Pow2>
void FastGrid<T, Pow2>::Set(int x, int y, T const& value)
{
    GRID_ASSERT_VALID_COORDS(IntVec2(x, y));
    int index = GetIndexForCoords(x, y);
    m_data[index] = value;
}



//----------------------------------------------------------------------------------------------------------------------
template <typename T, uint8_t Pow2>
void FastGrid<T, Pow2>::SetAll(T const& value)
{
    for (int i = 0; i < (int) m_data.size(); ++i)
    {
        m_data[i] = value;
    }
}



//----------------------------------------------------------------------------------------------------------------------
template <typename T, uint8_t Pow2>
void FastGrid<T, Pow2>::SetEdges(T const& value)
{
    // First row
    for (int x = 0; x < m_dimensions.x; ++x)
    {
        m_data[x] = value;
    }

    // Last row
    int width = GetWidth();
    int lastRowFirstIndex = Size() - width;
    int lastIndex = GetLastIndex();
    for (int x = lastRowFirstIndex; x <= lastIndex; ++x)
    {
        m_data[x] = value;
    }

    // Left Column (excluding first and last item)
    int secondRowFirstIndex = width;
    int secondToLastRowFirstIndex = lastRowFirstIndex - width;
    for (int i = secondRowFirstIndex; i <= secondToLastRowFirstIndex; i += width)
    {
        m_data[i] = value;
    }

    // Right Column (excluding first and last item)
    int secondRowLastIndex = 2 * width - 1;
    int secondToLastRowLastIndex = lastIndex - width;
    for (int i = secondRowLastIndex; i <= secondToLastRowLastIndex; i += width)
    {
        m_data[i] = value;
    }
}



//----------------------------------------------------------------------------------------------------------------------
template <typename T, uint8_t Pow2>
T FastGrid<T, Pow2>::Get(int index) const
{
    return m_data[index];
}



//----------------------------------------------------------------------------------------------------------------------
template <typename T, uint8_t Pow2>
T FastGrid<T, Pow2>::Get(int x, int y) const
{
    GRID_ASSERT_VALID_COORDS(IntVec2(x, y));
    int index = GetIndexForCoords(x, y);
    return m_data[index];
}



//----------------------------------------------------------------------------------------------------------------------
template <typename T, uint8_t Pow2>
T FastGrid<T, Pow2>::Get(IntVec2 const& coords) const
{
    GRID_ASSERT_VALID_COORDS(coords);
    int index = GetIndexForCoords(coords);
    return m_data[index];
}



//----------------------------------------------------------------------------------------------------------------------
template <typename T, uint8_t Pow2>
T& FastGrid<T, Pow2>::GetRef(int index)
{
    return m_data[index];
}



//----------------------------------------------------------------------------------------------------------------------
template <typename T, uint8_t Pow2>
T& FastGrid<T, Pow2>::GetRef(int x, int y)
{
    GRID_ASSERT_VALID_COORDS(IntVec2(x, y));
    int index = GetIndexForCoords(x, y);
    return m_data[index];
}



//----------------------------------------------------------------------------------------------------------------------
template <typename T, uint8_t Pow2>
T& FastGrid<T, Pow2>::GetRef(IntVec2 const& coords)
{
    GRID_ASSERT_VALID_COORDS(coords);
    int index = GetIndexForCoords(coords);
    return m_data[index];
}



//----------------------------------------------------------------------------------------------------------------------
template <typename T, uint8_t Pow2>
T const& FastGrid<T, Pow2>::GetRef(int index) const
{
    return m_data[index];
}



//----------------------------------------------------------------------------------------------------------------------
template <typename T, uint8_t Pow2>
T const& FastGrid<T, Pow2>::GetRef(int x, int y) const
{
    GRID_ASSERT_VALID_COORDS(IntVec2(x, y));
    int index = GetIndexForCoords(x, y);
    return m_data[index];
}



//----------------------------------------------------------------------------------------------------------------------
template <typename T, uint8_t Pow2>
T const& FastGrid<T, Pow2>::GetRef(IntVec2 const& coords) const
{
    GRID_ASSERT_VALID_COORDS(coords);
    int index = GetIndexForCoords(coords);
    return m_data[index];
}



//----------------------------------------------------------------------------------------------------------------------
template <typename T, uint8_t Pow2>
int FastGrid<T, Pow2>::GetLastIndex() const
{
    return (int) m_data.size() - 1;
}



//----------------------------------------------------------------------------------------------------------------------
template <typename T, uint8_t Pow2>
int FastGrid<T, Pow2>::GetSize() const
{
    return (int) m_data.size();
}



//----------------------------------------------------------------------------------------------------------------------
template <typename T, uint8_t Pow2>
bool FastGrid<T, Pow2>::IsValidIndex(int index) const
{
    return index >= 0 && index < static_cast<int>(m_data.size());
}



//----------------------------------------------------------------------------------------------------------------------
template <typename T, uint8_t Pow2>
bool FastGrid<T, Pow2>::IsValidCoords(IntVec2 const& coords) const
{
    return coords.x < m_dimensions.x &&
           coords.y < m_dimensions.y &&
           coords.x >= 0 &&
           coords.y >= 0;
}



//----------------------------------------------------------------------------------------------------------------------
template <typename T, uint8_t Pow2>
bool FastGrid<T, Pow2>::IsOnEdge(IntVec2 const& coords) const
{
    return (coords.x == 0) || (coords.y == 0) || (coords.x == GetWidth() - 1) || (coords.y == GetHeight() - 1);
}



//----------------------------------------------------------------------------------------------------------------------
template <typename T, uint8_t Pow2>
int FastGrid<T, Pow2>::GetIndexForCoords(IntVec2 const& coords) const
{
    return (coords.y << Pow2) + coords.x;
}



//----------------------------------------------------------------------------------------------------------------------
template <typename T, uint8_t Pow2>
int FastGrid<T, Pow2>::GetIndexForCoords(int x, int y) const
{
    return (y << Pow2) + x;
}



//----------------------------------------------------------------------------------------------------------------------
template <typename T, uint8_t Pow2>
IntVec2 FastGrid<T, Pow2>::GetCoordsForIndex(int index) const
{
    return IntVec2(GetXForIndex(index), GetYForIndex(index));
}



//----------------------------------------------------------------------------------------------------------------------
// Rows are always 2^Pow2 wide, so x is the low Pow2 bits of the index
template <typename T, uint8_t Pow2>
int FastGrid<T, Pow2>::GetXForIndex(int index)
{
    constexpr int xBitMask = (1 << Pow2) - 1;
    return index & xBitMask;
}



//----------------------------------------------------------------------------------------------------------------------
template <typename T, uint8_t Pow2>
int FastGrid<T, Pow2>::GetYForIndex(int index)
{
    return index >> Pow2;
}



//----------------------------------------------------------------------------------------------------------------------
// Rows are 2^Pow2 wide, so north is one row up
template <typename T, uint8_t Pow2>
bool FastGrid<T, Pow2>::GetIndexNorthOf(int index, int& out_neighborIndex)
{
    if (GetYForIndex(index) >= (1 << Pow2) - 1)
    {
        return false;
    }
    out_neighborIndex = index + (1 << Pow2);
    return true;
}



//----------------------------------------------------------------------------------------------------------------------
template <typename T, uint8_t Pow2>
bool FastGrid<T, Pow2>::GetIndexSouthOf(int index, int& out_neighborIndex)
{
    if (index < (1 << Pow2))
    {
        return false;
    }
    out_neighborIndex = index - (1 << Pow2);
    return true;
}



//----------------------------------------------------------------------------------------------------------------------
// +1 off the east edge of a row would land on the start of the next row, so check x instead of the index
template <typename T, uint8_t Pow2>
bool FastGrid<T, Pow2>::GetIndexEastOf(int index, int& out_neighborIndex)
{
    if (GetXForIndex(index) >= (1 << Pow2) - 1)
    {
        return false;
    }
    out_neighborIndex = index + 1;
    return true;
}



//----------------------------------------------------------------------------------------------------------------------
template <typename T, uint8_t Pow2>
bool FastGrid<T, Pow2>::GetIndexWestOf(int index, int& out_neighborIndex)
{
    if (GetXForIndex(index) <= 0)
    {
        return false;
    }
    out_neighborIndex = index - 1;
    return true;
}



//----------------------------------------------------------------------------------------------------------------------
template <typename T, uint8_t Pow2>
IntVec2 FastGrid<T, Pow2>::GetDimensions() const
{
    return m_dimensions;
}



//----------------------------------------------------------------------------------------------------------------------
template <typename T, uint8_t Pow2>
int FastGrid<T, Pow2>::GetWidth() const
{
    return m_dimensions.x;
}



//----------------------------------------------------------------------------------------------------------------------
template <typename T, uint8_t Pow2>
int FastGrid<T, Pow2>::GetHeight() const
{
    return m_dimensions.y;
}



//----------------------------------------------------------------------------------------------------------------------
template <typename T, uint8_t Pow2>
int FastGrid<T, Pow2>::Size() const
{
    return (int) m_data.size();
}



//----------------------------------------------------------------------------------------------------------------------
template <typename T, uint8_t Pow2>
int FastGrid<T, Pow2>::Count() const
{
    return (int) m_data.size();
}



//----------------------------------------------------------------------------------------------------------------------
template <typename T, uint8_t Pow2>
T* FastGrid<T, Pow2>::GetRawData()
{
    return m_data.data();
}



//----------------------------------------------------------------------------------------------------------------------
template <typename T, uint8_t Pow2>
T const* FastGrid<T, Pow2>::GetRawData() const
{
    return m_data.data();
}