/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================
*/

#ifndef __SIR_MATHTRAITS_H__
#define __SIR_MATHTRAITS_H__

#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif

#include <Core/Math/Vectors/SIRVecBase.h>
#include <array>
#include <limits>

// Specialize these traits for foreign types; no external headers are required.
template<typename T, typename = void> struct SIRScalarTraits {};
template<typename T> struct SIRScalarTraits<T, std::enable_if_t<std::is_arithmetic<T>::value>>
{
	using ComponentType = T;
	using AccumulatorType = std::conditional_t<std::is_integral<T>::value, long double, T>;
};
template<typename V> struct SIRMathIsView : std::false_type {};
template<typename V, typename = void> struct SIRVectorTraits {};
template<typename V> struct SIRVectorTraits<V, std::void_t<typename V::component_type, std::integral_constant<size_t,V::Dimensions>>>
{
	using ComponentType = typename V::component_type;
	static constexpr size_t Dimensions = V::Dimensions;
	static constexpr ComponentType get(const V& rValue, size_t i) noexcept { return rValue[uint32_t(i)]; }
	static constexpr void set(V& rValue, size_t i, ComponentType value) noexcept { rValue[uint32_t(i)] = value; }
};
template<typename T, size_t N> struct SIRVectorTraits<T[N]>
{
	using ComponentType = std::remove_cv_t<T>;
	static constexpr size_t Dimensions = N;
	static constexpr ComponentType get(const T (&rValue)[N], size_t i) noexcept { return rValue[i]; }
	static constexpr void set(T (&rValue)[N], size_t i, ComponentType value) noexcept { rValue[i] = value; }
};
template<typename T, size_t N> struct SIRVectorTraits<std::array<T,N>>
{
	using ComponentType = T;
	static constexpr size_t Dimensions = N;
	static constexpr T get(const std::array<T,N>& rValue, size_t i) noexcept { return rValue[i]; }
	static constexpr void set(std::array<T,N>& rValue, size_t i, T value) noexcept { rValue[i] = value; }
};
template<typename V> using SIRVectorComponent = typename SIRVectorTraits<V>::ComponentType;
template<typename T, typename = void> struct SIRMatrixTraits {};
template<typename T, typename = void> struct SIRQuaternionTraits {};
enum class SIRVectorSide : uint8_t { Row, Column };

// Saturating narrowing avoids undefined float-to-integer conversions.
template<typename Out, typename In> constexpr Out scalarCast(In value) noexcept
{
	if constexpr (std::is_integral<Out>::value && std::is_arithmetic<In>::value) {
		if constexpr (std::is_integral<In>::value) {
			if constexpr (std::is_signed<In>::value) {
				if (value < 0) {
					if constexpr (!std::is_signed<Out>::value) { return Out(0); }
					else if (intmax_t(value) < intmax_t(std::numeric_limits<Out>::lowest())) { return std::numeric_limits<Out>::lowest(); }
					return static_cast<Out>(value);
				}
			}
			if (uintmax_t(value) > uintmax_t(std::numeric_limits<Out>::max())) { return std::numeric_limits<Out>::max(); }
		} else {
			if (value != value) { return Out(0); }
			if (value <= static_cast<In>(std::numeric_limits<Out>::lowest())) { return std::numeric_limits<Out>::lowest(); }
			if (value >= static_cast<In>(std::numeric_limits<Out>::max())) { return std::numeric_limits<Out>::max(); }
		}
	}
	return static_cast<Out>(value);
}
template<typename Out,typename In> constexpr Out vectorCast(const In& rInput) noexcept
{
	static_assert(!SIRMathIsView<Out>::value,"owning vector destination required");
	using Src = SIRVectorTraits<In>;
	using Dst = SIRVectorTraits<Out>;
	static_assert(Src::Dimensions == Dst::Dimensions,"vector dimension mismatch");
	Out out{};
	for (size_t i = 0; i < Dst::Dimensions; ++i) {
		Dst::set(out,i,scalarCast<typename Dst::ComponentType>(Src::get(rInput,i)));
	}
	return out;
}
template<typename Out,typename In> constexpr Out resizeVector(const In& rInput, typename SIRVectorTraits<Out>::ComponentType fill = {}) noexcept
{
	static_assert(!SIRMathIsView<Out>::value,"owning vector destination required");
	using Src = SIRVectorTraits<In>;
	using Dst = SIRVectorTraits<Out>;
	Out out{};
	for (size_t i = 0; i < Dst::Dimensions; ++i) {
		Dst::set(out,i,i < Src::Dimensions ? scalarCast<typename Dst::ComponentType>(Src::get(rInput,i)) : fill);
	}
	return out;
}
template<typename A,typename B,typename T = std::common_type_t<SIRVectorComponent<A>,SIRVectorComponent<B>>>
constexpr typename SIRScalarTraits<T>::AccumulatorType dot(const A& rA,const B& rB) noexcept
{
	using TA = SIRVectorTraits<A>;
	using TB = SIRVectorTraits<B>;
	using Acc = typename SIRScalarTraits<T>::AccumulatorType;
	static_assert(TA::Dimensions == TB::Dimensions,"vector dimension mismatch");
	Acc sum{};
	for (size_t i = 0; i < TA::Dimensions; ++i) {
		sum += Acc(TA::get(rA,i))*Acc(TB::get(rB,i));
	}
	return sum;
}
template<typename V,typename T = SIRVectorComponent<V>> constexpr typename SIRScalarTraits<T>::AccumulatorType lengthSquared(const V& rV) noexcept { return ::dot(rV,rV); }
template<typename V,typename T = SIRVectorComponent<V>> SIR_FORCEINLINE typename SIRScalarTraits<T>::AccumulatorType length(const V& rV) noexcept { return std::sqrt(::lengthSquared(rV)); }
template<typename A,typename B,typename T = std::common_type_t<SIRVectorComponent<A>,SIRVectorComponent<B>>>
constexpr typename SIRScalarTraits<T>::AccumulatorType distanceSquared(const A& rA,const B& rB) noexcept
{
	using TA = SIRVectorTraits<A>;
	using TB = SIRVectorTraits<B>;
	using Acc = typename SIRScalarTraits<T>::AccumulatorType;
	static_assert(TA::Dimensions == TB::Dimensions,"vector dimension mismatch");
	Acc sum{};
	for (size_t i = 0; i < TA::Dimensions; ++i) {
		const Acc d = Acc(TA::get(rA,i))-Acc(TB::get(rB,i));
		sum += d*d;
	}
	return sum;
}
template<typename A,typename B,typename T = std::common_type_t<SIRVectorComponent<A>,SIRVectorComponent<B>>>
SIR_FORCEINLINE typename SIRScalarTraits<T>::AccumulatorType distance(const A& rA,const B& rB) noexcept { return std::sqrt(::distanceSquared(rA,rB)); }
template<typename V,typename T = SIRVectorComponent<V>,std::enable_if_t<std::is_floating_point<T>::value,int> = 0>
SIR_FORCEINLINE bool tryNormalize(const V& rV,V& rOut) noexcept
{
	using Traits = SIRVectorTraits<V>;
	T fMax{};
	for (size_t i = 0; i < Traits::Dimensions; ++i) {
		const T fValue = std::fabs(Traits::get(rV,i));
		if (!std::isfinite(fValue)) { return false; }
		if (fValue > fMax) { fMax = fValue; }
	}
	if (fMax == T(0)) { return false; }
	T fSum{};
	for (size_t i = 0; i < Traits::Dimensions; ++i) {
		const T fScaled = Traits::get(rV,i)/fMax;
		fSum += fScaled*fScaled;
	}
	const T fLength = std::sqrt(fSum);
	for (size_t i = 0; i < Traits::Dimensions; ++i) {
		Traits::set(rOut,i,(Traits::get(rV,i)/fMax)/fLength);
	}
	return true;
}
template<typename V,typename T = SIRVectorComponent<V>,std::enable_if_t<std::is_floating_point<T>::value,int> = 0>
SIR_FORCEINLINE V normalize(const V& rV) noexcept
{
	static_assert(!SIRMathIsView<V>::value,"use tryNormalize with initialized output view");
	V out{};
	tryNormalize(rV,out);
	return out;
}
template<size_t... I,typename V> constexpr SIRVecBase<SIRVectorComponent<V>,sizeof...(I)> swizzle(const V& rV) noexcept
{
	using Traits = SIRVectorTraits<V>;
	static_assert(sizeof...(I)>0 && ((I < Traits::Dimensions) && ...),"invalid swizzle");
	return SIRVecBase<SIRVectorComponent<V>,sizeof...(I)>(Traits::get(rV,I)...);
}
template<typename Out,typename In> constexpr void copyVector(Out& rOut,const In& rInput) noexcept
{
	using Src=SIRVectorTraits<In>;
	using Dst=SIRVectorTraits<Out>;
	static_assert(Src::Dimensions==Dst::Dimensions,"vector dimension mismatch");
	for (size_t i=0;i<Dst::Dimensions;++i) { Dst::set(rOut,i,scalarCast<typename Dst::ComponentType>(Src::get(rInput,i))); }
}
using SIRVec2d = SIRVecBase<double,2>;
using SIRVec3d = SIRVecBase<double,3>;
using SIRVec4d = SIRVecBase<double,4>;
using SIRVec6 = SIRVecBase<float,6>;
using SIRVec8 = SIRVecBase<float,8>;
using SIRVec3u16 = SIRVecBase<uint16_t,3>;
using SIRVec3i64 = SIRVecBase<int64_t,3>;
using SIRVec3u64 = SIRVecBase<uint64_t,3>;
using SIRVec3b = SIRVecBase<bool,3>;
static_assert(sizeof(SIRVec3d)==24 && sizeof(SIRVec6)==24 && sizeof(SIRVec3u16)==6,"compact vector ABI");
#endif
