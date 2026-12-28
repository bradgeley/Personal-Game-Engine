// Bradley Christensen - 2022-2026
#pragma once
#include <cstdint>



struct IntVec2;
struct Vec2;
struct Vec3;



//----------------------------------------------------------------------------------------------------------------------
// MathUtils
//
// Common math operations
//
namespace MathUtils
{
	//----------------------------------------------------------------------------------------------------------------------
	// Constants
	//
	constexpr float SQRT2F = 1.4142136f;
	constexpr float SQRT2OVER2F = SQRT2F / 2;
	constexpr double SQRT2 = 1.4142135623730951;



	//----------------------------------------------------------------------------------------------------------------------
	// Quadratic Equation
	//
	// Returns the number of real roots that were found and passed back out of the function (through out_root1 and out_root2)
	//
	int QuadraticEquation(float a, float b, float c, float& out_root1, float& out_root2);



	//----------------------------------------------------------------------------------------------------------------------
	// Trig
	//
	float SinDegrees(float degrees);
	float CosDegrees(float degrees);
	float SinRadians(float radians);
	float CosRadians(float radians);
	float DegreesToRadians(float degrees);
	float RadiansToDegrees(float radians);


	//----------------------------------------------------------------------------------------------------------------------
	// Utilities
	//
	double Clamp01(double value);
	float Clamp01F(float value);
	void SplitIndices(int totalIndices, int numSplits, int splitIndex, int& out_startIndex, int& out_endIndex);


	//----------------------------------------------------------------------------------------------------------------------
	// 2D Vector
	//
	float GetLength2D(Vec2 const& vec);
	float GetLengthSquared2D(Vec2 const& vec);
	void  NormalizeVector2D(Vec2& vec);
	float NormalizeVector2D_ReturnLength(Vec2& vec);
	float DotProduct2D(Vec2 const& vecA, Vec2 const& vecB);
	float CrossProduct2D(Vec2 const& vecA, Vec2 const& vecB);
	float GetDistance2D(Vec2 const& vecA, Vec2 const& vecB);
	float GetDistanceSquared2D(Vec2 const& vecA, Vec2 const& vecB);
	float GetAngularDisplacementDegrees(Vec2 const& from, Vec2 const& to);
	float GetAngularDisplacementRadians(Vec2 const& from, Vec2 const& to);
	void RotateVector2D(Vec2& vec, float radians);
	void RotateVector2DTowards(Vec2& vec, Vec2 const& target, float maxRadiansDelta);
	void Interpolate2D(Vec2 const& start, Vec2 const& end, float t, Vec2& out_result);
	void BilinearInterpolate2D(Vec2 const& botLeft, Vec2 const& botRight, Vec2 const& topLeft, Vec2 const& topRight, float tX, float tY, Vec2& out_result);


	//----------------------------------------------------------------------------------------------------------------------
	// 3D Vector
	//
	float GetLength3D(Vec3 const& vec);
	float GetDistance3D(Vec3 const& a, const Vec3& b);
	float GetDistanceSquared3D(Vec3 const& a, const Vec3& b);
	float GetLengthSquared3D(Vec3 const& vec);
	void  NormalizeVector3D(Vec3& vec);


	//----------------------------------------------------------------------------------------------------------------------
	// Lerp
	//
	float Interpolate(float a, float b, float t);
	float InterpolateClamped(float a, float b, float t);
	int   InterpolateInt(int a, int b, float t);
	int   InterpolateIntClamped(int a, int b, float t);
	float SmoothStep3(float valZeroToOne);
	float SmoothStart2(float valZeroToOne);
	float SmoothStart3(float valZeroToOne);
	float BilinearInterpolate(float botLeft, float botRight, float topLeft, float topRight, float tX, float tY);


	//----------------------------------------------------------------------------------------------------------------------
	// Range Map
	//
	float GetFractionWithinF(float val, float min, float max);
	double GetFractionWithin(double val, double min, double max);
	float RangeMap(float valueInRangeA, float minRangeA, float maxRangeA, float minRangeB, float maxRangeB);
	float RangeMapClamped(float valueInRangeA, float minRangeA, float maxRangeA, float minRangeB, float maxRangeB);


	//----------------------------------------------------------------------------------------------------------------------
	// Simple Functions
	//
	int		WrapInteger(int val, int rangeMin, int rangeMax);
	int		IncrementIntInRange(int val, int rangeMin, int rangeMax, bool wrap = false);
	int		DecrementIntInRange(int val, int rangeMin, int rangeMax, bool wrap = false);
	int		Pow(int base, int exp);
	float	PowF(float base, float exp);
	double	PowD(double base, int exp);
	double	Log(double val);
	float	LogF(float val);
	float	ExpF(float val);
	int		FloorF(float val);
	int64_t	Floor(double val);
	int		CeilingF(float val);
	int		RoundF(float val);
	float	SqrtF(float val);
	int		Abs(int val);
	float	AbsF(float val);
	constexpr float Square(float val) { return val * val; } // To compare with a squared length or distance
	bool	IsNearlyEqual(float val, float comparison, float epsilon = 0.000001f);
	bool	IsNearlyZero(float val, float epsilon = 0.000001f);

	//----------------------------------------------------------------------------------------------------------------------
	// Simple Templated Functions
	//
	template <typename T>
	T Min(T const& a, T const& b);

	template <typename T>
	T Max(T const& a, T const& b);

	template <typename T>
	T Sign(T const& value);

	template <typename T>
	T Abs(T const& value);

	template <typename T>
	void Swap(T& a, T& b);

	template <typename T>
	T Clamp(T const& val, T const& rangeMin, T const& rangeMax);

	template <typename T>
	T ClampMin(T const& val, T const& rangeMin);
}



//----------------------------------------------------------------------------------------------------------------------
template <typename T>
T MathUtils::Min(T const& a, T const& b)
{
	if (a <= b) 
	{
		return a;
	}
	else 
	{
		return b;
	}
}



//----------------------------------------------------------------------------------------------------------------------
template <typename T>
T MathUtils::Max(T const& a, T const& b)
{
	if (a >= b)
	{
		return a;
	}
	else
	{
		return b;
	}
}



//----------------------------------------------------------------------------------------------------------------------
template <typename T>
T MathUtils::Sign(T const& value)
{
	if (value > T(0)) 
	{
		return T(1);
	}
	if (value < T(0))
	{
		return T(-1);
	}
	return T(0);
}



//----------------------------------------------------------------------------------------------------------------------
template <typename T>
T MathUtils::Abs(T const& value)
{
	if (value < T(0))
	{
		return -value;
	}
	else
	{
		return value;
	}
}



//----------------------------------------------------------------------------------------------------------------------
template <typename T>
T MathUtils::Clamp(T const& val, T const& rangeMin, T const& rangeMax)
{
	// Ranges may be given in either order, so clamp to the real min/max. Returning rangeMin/rangeMax here clamped a
	// reversed range to the wrong end (e.g. Clamp(-1, 10, 0) returned 10, breaking RangeMapClamped with a descending output).
	T min = Min(rangeMin, rangeMax);
	T max = Max(rangeMin, rangeMax);
	if (val < min)
	{
		return min;
	}
	if (val > max)
	{
		return max;
	}
	return val;
}



//----------------------------------------------------------------------------------------------------------------------
template <typename T>
T MathUtils::ClampMin(T const& val, T const& rangeMin)
{
	if (val < rangeMin)
	{
		return rangeMin;
	}
	return val;
}



//----------------------------------------------------------------------------------------------------------------------
template <typename T>
void MathUtils::Swap(T& a, T& b)
{
	T intermediate = a;
	a = b;
	b = intermediate;
}