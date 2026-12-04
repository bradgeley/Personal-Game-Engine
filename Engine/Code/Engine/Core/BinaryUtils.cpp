// Bradley Christensen - 2022-2026
#include "BinaryUtils.h"
#include <cstdint>

#if defined(_WIN32)
#include <intrin.h>
#endif



//----------------------------------------------------------------------------------------------------------------------
int BinaryUtils::FirstSetBit(size_t mask)
{
	if (mask == (size_t) 0)
	{
		return -1;
	}

	bool foundSetBit = false;
	unsigned long firstSetBitIndex = 0;

	#if defined(_WIN64)
		foundSetBit = _BitScanForward64(&firstSetBitIndex, static_cast<unsigned long long>(mask));
	#elif defined(_WIN32)
		foundSetBit = _BitScanForward(&firstSetBitIndex, static_cast<unsigned long>(mask));
	#elif defined(__clang__) || defined(__GNUC__)
		firstSetBitIndex = static_cast<unsigned long>(__builtin_ctzll(static_cast<unsigned long long>(mask))); // mask != 0 checked above
		foundSetBit = true;
	#else
		#error "No known bit scan for this compiler."
	#endif

	if (!foundSetBit)
	{
		return -1;
	}

	return firstSetBitIndex;
}



//----------------------------------------------------------------------------------------------------------------------
int BinaryUtils::FirstSetBit(size_t mask, int firstValidIndex)
{
	if (mask == (size_t) 0)
	{
		return -1;
	}

	if (firstValidIndex >= static_cast<int>(sizeof(size_t) * 8))
	{
		return -1;
	}

	size_t& maskExcludingInvalidLowerBits = mask;

	size_t firstRowMask = SIZE_MAX << firstValidIndex; // zero's out the least significant n (firstValidIndex) bits
	maskExcludingInvalidLowerBits &= firstRowMask; // &= to force zero out the LSB in the mask

	return FirstSetBit(maskExcludingInvalidLowerBits);
}



//----------------------------------------------------------------------------------------------------------------------
int BinaryUtils::FirstUnsetBit(size_t mask)
{
	if (mask == SIZE_MAX)
	{
		return -1;
	}

	bool foundUnsetBit = false;
	unsigned long firstUnsetBitIndex = 0;

	#if defined(_WIN64)
		foundUnsetBit = _BitScanForward64(&firstUnsetBitIndex, static_cast<unsigned long long>(~mask));
	#elif defined(_WIN32)
		foundUnsetBit = _BitScanForward(&firstUnsetBitIndex, static_cast<unsigned long>(~mask));
	#elif defined(__clang__) || defined(__GNUC__)
		firstUnsetBitIndex = static_cast<unsigned long>(__builtin_ctzll(static_cast<unsigned long long>(~mask))); // mask != SIZE_MAX checked above
		foundUnsetBit = true;
	#else
		#error "No known bit scan for this compiler."
	#endif

	if (!foundUnsetBit)
	{
		return -1;
	}

	return firstUnsetBitIndex;
}



//----------------------------------------------------------------------------------------------------------------------
int BinaryUtils::FirstUnsetBit(size_t mask, int firstValidIndex)
{
	if (mask == SIZE_MAX)
	{
		return -1;
	}

	if (firstValidIndex >= static_cast<int>(sizeof(size_t) * 8))
	{
		return -1;
	}

	size_t& maskExcludingInvalidLowerBits = mask;

	size_t firstRowMask = SIZE_MAX << firstValidIndex; // zero's out the least significant n (firstValidIndex) bits
	firstRowMask = ~firstRowMask; // Turn all the LSB into 1's (0 would count as unset)
	maskExcludingInvalidLowerBits |= firstRowMask;

	return FirstUnsetBit(maskExcludingInvalidLowerBits);
}
