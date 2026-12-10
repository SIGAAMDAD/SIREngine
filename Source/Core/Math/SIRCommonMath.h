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

#ifndef __SIR_COMMON_MATH_H__
#define __SIR_COMMON_MATH_H__
#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif
#include <Core/Math/SIRMathTraits.h>
#include <Core/Math/SIRIntegerMath.h>
#include <cmath>
#include <limits>

template<typename T,std::enable_if_t<std::is_arithmetic<T>::value,int> =0> constexpr T sign(T x) noexcept { return x>T(0)?T(1):x<T(0)?T(-1):T(0); }
template<typename T,std::enable_if_t<std::is_floating_point<T>::value,int> =0> T fract(T x) noexcept { return x-std::floor(x); }
template<typename T,std::enable_if_t<std::is_arithmetic<T>::value,int> =0> constexpr T step(T edge,T x) noexcept { return x<edge?T(0):T(1); }
template<typename T,std::enable_if_t<std::is_floating_point<T>::value,int> =0> T smoothstep(T a,T b,T x) noexcept
{
 if (!(a<b)) { return std::numeric_limits<T>::quiet_NaN(); }
 const T t=std::fmin(T(1),std::fmax(T(0),(x-a)/(b-a)));
 return t*t*(T(3)-T(2)*t);
}
template<typename T,std::enable_if_t<std::is_floating_point<T>::value,int> =0> T roundEven(T x) noexcept
{
 if (!std::isfinite(x) || x==0 || std::fabs(x)>=std::ldexp(T(1),std::numeric_limits<T>::digits-1)) { return x; }
 const T f=std::floor(x), d=x-f;
 const T result=f+T(d>T(0.5) || (d==T(0.5) && std::fmod(f,T(2))!=0));
 return result==0?std::copysign(T(0),x):result;
}
template<typename T> bool nearEqual(T a,T b,T fAbsolute,T fRelative=T(0)) noexcept
{
 static_assert(std::is_floating_point<T>::value,"floating scalar required");
 return a==b || (std::isfinite(a) && std::isfinite(b) && std::fabs(a-b)<=fAbsolute+fRelative*std::fmax(std::fabs(a),std::fabs(b)));
}
template<typename V> using SIRMathValue= SIRVecBase<SIRVectorComponent<V>,SIRVectorTraits<V>::Dimensions>;
template<typename V> using SIRMathMask= SIRVecBase<bool,SIRVectorTraits<V>::Dimensions>;
template<typename V,typename T=SIRVectorComponent<V>,std::enable_if_t<std::is_floating_point<T>::value,int> =0> SIRMathValue<V> fract(const V& rValue) noexcept
{
 SIRMathValue<V> result;
 for (uint32_t i=0;i<SIRVectorTraits<V>::Dimensions;++i) { const T x=SIRVectorTraits<V>::get(rValue,i); result[i]=::fract(x); }
 return result;
}
template<typename V,typename T=SIRVectorComponent<V>,std::enable_if_t<std::is_floating_point<T>::value,int> =0> SIRMathValue<V> sign(const V& rValue) noexcept
{
 SIRMathValue<V> result;
 for (uint32_t i=0;i<SIRVectorTraits<V>::Dimensions;++i) { const T x=SIRVectorTraits<V>::get(rValue,i); result[i]=::sign(x); }
 return result;
}
template<typename V,typename T=SIRVectorComponent<V>,std::enable_if_t<std::is_floating_point<T>::value,int> =0> SIRMathValue<V> roundEven(const V& rValue) noexcept
{
 SIRMathValue<V> result;
 for (uint32_t i=0;i<SIRVectorTraits<V>::Dimensions;++i) { const T x=SIRVectorTraits<V>::get(rValue,i); result[i]=::roundEven(x); }
 return result;
}
template<typename V,typename T=SIRVectorComponent<V>,std::enable_if_t<std::is_floating_point<T>::value,int> =0> SIRMathValue<V> floor(const V& rValue) noexcept
{
 SIRMathValue<V> result;
 for (uint32_t i=0;i<SIRVectorTraits<V>::Dimensions;++i) { const T x=SIRVectorTraits<V>::get(rValue,i); result[i]=std::floor(x); }
 return result;
}
template<typename V,typename T=SIRVectorComponent<V>,std::enable_if_t<std::is_floating_point<T>::value,int> =0> SIRMathValue<V> ceil(const V& rValue) noexcept
{
 SIRMathValue<V> result;
 for (uint32_t i=0;i<SIRVectorTraits<V>::Dimensions;++i) { const T x=SIRVectorTraits<V>::get(rValue,i); result[i]=std::ceil(x); }
 return result;
}
template<typename V,typename T=SIRVectorComponent<V>,std::enable_if_t<std::is_floating_point<T>::value,int> =0> SIRMathValue<V> trunc(const V& rValue) noexcept
{
 SIRMathValue<V> result;
 for (uint32_t i=0;i<SIRVectorTraits<V>::Dimensions;++i) { const T x=SIRVectorTraits<V>::get(rValue,i); result[i]=std::trunc(x); }
 return result;
}
template<typename V,typename T=SIRVectorComponent<V>,std::enable_if_t<std::is_floating_point<T>::value,int> =0> SIRMathValue<V> round(const V& rValue) noexcept
{
 SIRMathValue<V> result;
 for (uint32_t i=0;i<SIRVectorTraits<V>::Dimensions;++i) { const T x=SIRVectorTraits<V>::get(rValue,i); result[i]=std::round(x); }
 return result;
}
template<typename V,typename T=SIRVectorComponent<V>,std::enable_if_t<std::is_floating_point<T>::value,int> =0> SIRMathValue<V> sqrt(const V& rValue) noexcept
{
 SIRMathValue<V> result;
 for (uint32_t i=0;i<SIRVectorTraits<V>::Dimensions;++i) { const T x=SIRVectorTraits<V>::get(rValue,i); result[i]=std::sqrt(x); }
 return result;
}
template<typename V,typename T=SIRVectorComponent<V>,std::enable_if_t<std::is_floating_point<T>::value,int> =0> SIRMathValue<V> sin(const V& rValue) noexcept
{
 SIRMathValue<V> result;
 for (uint32_t i=0;i<SIRVectorTraits<V>::Dimensions;++i) { const T x=SIRVectorTraits<V>::get(rValue,i); result[i]=std::sin(x); }
 return result;
}
template<typename V,typename T=SIRVectorComponent<V>,std::enable_if_t<std::is_floating_point<T>::value,int> =0> SIRMathValue<V> cos(const V& rValue) noexcept
{
 SIRMathValue<V> result;
 for (uint32_t i=0;i<SIRVectorTraits<V>::Dimensions;++i) { const T x=SIRVectorTraits<V>::get(rValue,i); result[i]=std::cos(x); }
 return result;
}
template<typename V,typename T=SIRVectorComponent<V>,std::enable_if_t<std::is_floating_point<T>::value,int> =0> SIRMathValue<V> tan(const V& rValue) noexcept
{
 SIRMathValue<V> result;
 for (uint32_t i=0;i<SIRVectorTraits<V>::Dimensions;++i) { const T x=SIRVectorTraits<V>::get(rValue,i); result[i]=std::tan(x); }
 return result;
}
template<typename V,typename T=SIRVectorComponent<V>,std::enable_if_t<std::is_floating_point<T>::value,int> =0> SIRMathValue<V> asin(const V& rValue) noexcept
{
 SIRMathValue<V> result;
 for (uint32_t i=0;i<SIRVectorTraits<V>::Dimensions;++i) { const T x=SIRVectorTraits<V>::get(rValue,i); result[i]=std::asin(x); }
 return result;
}
template<typename V,typename T=SIRVectorComponent<V>,std::enable_if_t<std::is_floating_point<T>::value,int> =0> SIRMathValue<V> acos(const V& rValue) noexcept
{
 SIRMathValue<V> result;
 for (uint32_t i=0;i<SIRVectorTraits<V>::Dimensions;++i) { const T x=SIRVectorTraits<V>::get(rValue,i); result[i]=std::acos(x); }
 return result;
}
template<typename V,typename T=SIRVectorComponent<V>,std::enable_if_t<std::is_floating_point<T>::value,int> =0> SIRMathValue<V> atan(const V& rValue) noexcept
{
 SIRMathValue<V> result;
 for (uint32_t i=0;i<SIRVectorTraits<V>::Dimensions;++i) { const T x=SIRVectorTraits<V>::get(rValue,i); result[i]=std::atan(x); }
 return result;
}
template<typename V,typename T=SIRVectorComponent<V>,std::enable_if_t<std::is_floating_point<T>::value,int> =0> SIRMathValue<V> sinh(const V& rValue) noexcept
{
 SIRMathValue<V> result;
 for (uint32_t i=0;i<SIRVectorTraits<V>::Dimensions;++i) { const T x=SIRVectorTraits<V>::get(rValue,i); result[i]=std::sinh(x); }
 return result;
}
template<typename V,typename T=SIRVectorComponent<V>,std::enable_if_t<std::is_floating_point<T>::value,int> =0> SIRMathValue<V> cosh(const V& rValue) noexcept
{
 SIRMathValue<V> result;
 for (uint32_t i=0;i<SIRVectorTraits<V>::Dimensions;++i) { const T x=SIRVectorTraits<V>::get(rValue,i); result[i]=std::cosh(x); }
 return result;
}
template<typename V,typename T=SIRVectorComponent<V>,std::enable_if_t<std::is_floating_point<T>::value,int> =0> SIRMathValue<V> tanh(const V& rValue) noexcept
{
 SIRMathValue<V> result;
 for (uint32_t i=0;i<SIRVectorTraits<V>::Dimensions;++i) { const T x=SIRVectorTraits<V>::get(rValue,i); result[i]=std::tanh(x); }
 return result;
}
template<typename V,typename T=SIRVectorComponent<V>,std::enable_if_t<std::is_floating_point<T>::value,int> =0> SIRMathValue<V> exp(const V& rValue) noexcept
{
 SIRMathValue<V> result;
 for (uint32_t i=0;i<SIRVectorTraits<V>::Dimensions;++i) { const T x=SIRVectorTraits<V>::get(rValue,i); result[i]=std::exp(x); }
 return result;
}
template<typename V,typename T=SIRVectorComponent<V>,std::enable_if_t<std::is_floating_point<T>::value,int> =0> SIRMathValue<V> exp2(const V& rValue) noexcept
{
 SIRMathValue<V> result;
 for (uint32_t i=0;i<SIRVectorTraits<V>::Dimensions;++i) { const T x=SIRVectorTraits<V>::get(rValue,i); result[i]=std::exp2(x); }
 return result;
}
template<typename V,typename T=SIRVectorComponent<V>,std::enable_if_t<std::is_floating_point<T>::value,int> =0> SIRMathValue<V> log(const V& rValue) noexcept
{
 SIRMathValue<V> result;
 for (uint32_t i=0;i<SIRVectorTraits<V>::Dimensions;++i) { const T x=SIRVectorTraits<V>::get(rValue,i); result[i]=std::log(x); }
 return result;
}
template<typename V,typename T=SIRVectorComponent<V>,std::enable_if_t<std::is_floating_point<T>::value,int> =0> SIRMathValue<V> log2(const V& rValue) noexcept
{
 SIRMathValue<V> result;
 for (uint32_t i=0;i<SIRVectorTraits<V>::Dimensions;++i) { const T x=SIRVectorTraits<V>::get(rValue,i); result[i]=std::log2(x); }
 return result;
}
template<typename V,typename T=SIRVectorComponent<V>,std::enable_if_t<std::is_floating_point<T>::value,int> =0> SIRMathValue<V> log10(const V& rValue) noexcept
{
 SIRMathValue<V> result;
 for (uint32_t i=0;i<SIRVectorTraits<V>::Dimensions;++i) { const T x=SIRVectorTraits<V>::get(rValue,i); result[i]=std::log10(x); }
 return result;
}
template<typename V,typename T=SIRVectorComponent<V>,std::enable_if_t<std::is_floating_point<T>::value,int> =0> SIRMathValue<V> reciprocal(const V& rValue) noexcept
{
 SIRMathValue<V> result;
 for (uint32_t i=0;i<SIRVectorTraits<V>::Dimensions;++i) { const T x=SIRVectorTraits<V>::get(rValue,i); result[i]=T(1)/x; }
 return result;
}
template<typename V,typename T=SIRVectorComponent<V>,std::enable_if_t<std::is_floating_point<T>::value,int> =0> SIRMathValue<V> inverseSqrt(const V& rValue) noexcept
{
 SIRMathValue<V> result;
 for (uint32_t i=0;i<SIRVectorTraits<V>::Dimensions;++i) { const T x=SIRVectorTraits<V>::get(rValue,i); result[i]=T(1)/std::sqrt(x); }
 return result;
}
template<typename V,typename T=SIRVectorComponent<V>,std::enable_if_t<std::is_floating_point<T>::value,int> =0> SIRMathMask<V> isFinite(const V& rValue) noexcept
{
 SIRMathMask<V> result;
 for (uint32_t i=0;i<SIRVectorTraits<V>::Dimensions;++i) { result[i]=std::isfinite(SIRVectorTraits<V>::get(rValue,i)); }
 return result;
}
template<typename V,typename T=SIRVectorComponent<V>,std::enable_if_t<std::is_floating_point<T>::value,int> =0> SIRMathMask<V> isNaN(const V& rValue) noexcept
{
 SIRMathMask<V> result;
 for (uint32_t i=0;i<SIRVectorTraits<V>::Dimensions;++i) { result[i]=std::isnan(SIRVectorTraits<V>::get(rValue,i)); }
 return result;
}
template<typename V,typename T=SIRVectorComponent<V>,std::enable_if_t<std::is_floating_point<T>::value,int> =0> SIRMathMask<V> isInf(const V& rValue) noexcept
{
 SIRMathMask<V> result;
 for (uint32_t i=0;i<SIRVectorTraits<V>::Dimensions;++i) { result[i]=std::isinf(SIRVectorTraits<V>::get(rValue,i)); }
 return result;
}
template<typename V,typename T=SIRVectorComponent<V>> SIRMathValue<V> frexp(const V& rValue,SIRVecBase<int,SIRVectorTraits<V>::Dimensions>& rExponents) noexcept
{
 static_assert(std::is_floating_point<T>::value,"floating vector required");
 SIRMathValue<V> result;
 for (uint32_t i=0;i<SIRVectorTraits<V>::Dimensions;++i) { result[i]=std::frexp(SIRVectorTraits<V>::get(rValue,i),&rExponents[i]); }
 return result;
}
template<typename V,typename T=SIRVectorComponent<V>> SIRMathValue<V> ldexp(const V& rValue,const SIRVecBase<int,SIRVectorTraits<V>::Dimensions>& rExponents) noexcept
{
 static_assert(std::is_floating_point<T>::value,"floating vector required");
 SIRMathValue<V> result;
 for (uint32_t i=0;i<SIRVectorTraits<V>::Dimensions;++i) { result[i]=std::ldexp(SIRVectorTraits<V>::get(rValue,i),rExponents[i]); }
 return result;
}
template<typename V,typename T=SIRVectorComponent<V>> SIRMathValue<V> modf(const V& rValue,SIRMathValue<V>& rIntegral) noexcept
{
 static_assert(std::is_floating_point<T>::value,"floating vector required");
 SIRMathValue<V> result;
 for (uint32_t i=0;i<SIRVectorTraits<V>::Dimensions;++i) { result[i]=std::modf(SIRVectorTraits<V>::get(rValue,i),&rIntegral[i]); }
 return result;
}
template<typename A,typename B,typename T=std::common_type_t<SIRVectorComponent<A>,SIRVectorComponent<B>>> SIRVecBase<T,SIRVectorTraits<A>::Dimensions> step(const A& rEdge,const B& rValue) noexcept
{
 static_assert(SIRVectorTraits<A>::Dimensions==SIRVectorTraits<B>::Dimensions,"dimension mismatch");
 SIRVecBase<T,SIRVectorTraits<A>::Dimensions> result;
 for (uint32_t i=0;i<SIRVectorTraits<A>::Dimensions;++i) { result[i]=::step(T(SIRVectorTraits<A>::get(rEdge,i)),T(SIRVectorTraits<B>::get(rValue,i))); }
 return result;
}
template<typename V,typename T=SIRVectorComponent<V>> SIRMathValue<V> smoothstep(T a,T b,const V& rValue) noexcept
{
 SIRMathValue<V> result;
 for (uint32_t i=0;i<SIRVectorTraits<V>::Dimensions;++i) { result[i]=::smoothstep(a,b,SIRVectorTraits<V>::get(rValue,i)); }
 return result;
}
template<typename A,typename B,typename T=std::common_type_t<SIRVectorComponent<A>,SIRVectorComponent<B>>> constexpr SIRVecBase<T,3> cross(const A& a,const B& b) noexcept
{
 static_assert(SIRVectorTraits<A>::Dimensions==3 && SIRVectorTraits<B>::Dimensions==3,"3D cross product required");
 const SIRVecBase<T,3> x=vectorCast<SIRVecBase<T,3>>(a),y=vectorCast<SIRVecBase<T,3>>(b);
 return {wrappingSubtract(wrappingMultiply(x[1],y[2]),wrappingMultiply(x[2],y[1])),wrappingSubtract(wrappingMultiply(x[2],y[0]),wrappingMultiply(x[0],y[2])),wrappingSubtract(wrappingMultiply(x[0],y[1]),wrappingMultiply(x[1],y[0]))};
}
template<typename V> constexpr SIRMathValue<V> faceForward(const V& n,const V& i,const V& reference) noexcept
{
 const SIRMathValue<V> result=vectorCast<SIRMathValue<V>>(n);
 return ::dot(reference,i)<0?result:-result;
}
template<typename V> long double normL1(const V& rValue) noexcept
{
 long double result=0;
 for (uint32_t i=0;i<SIRVectorTraits<V>::Dimensions;++i) { result+=std::fabs(static_cast<long double>(SIRVectorTraits<V>::get(rValue,i))); }
 return result;
}
template<typename V> long double normL2(const V& rValue) noexcept
{
 long double result=0;
 for (uint32_t i=0;i<SIRVectorTraits<V>::Dimensions;++i) { result=std::hypot(result,static_cast<long double>(SIRVectorTraits<V>::get(rValue,i))); }
 return result;
}
template<typename V> long double normLInf(const V& rValue) noexcept
{
 long double result=0;
 for (uint32_t i=0;i<SIRVectorTraits<V>::Dimensions;++i) { result=std::fmax(result,std::fabs(static_cast<long double>(SIRVectorTraits<V>::get(rValue,i)))); }
 return result;
}
template<typename V> constexpr typename SIRScalarTraits<SIRVectorComponent<V>>::AccumulatorType scalarTripleProduct(const V& a,const V& b,const V& c) noexcept
{
 return ::dot(a,::cross(b,c));
}
template<typename U> constexpr U addCarry(U a,U b,U& rCarry) noexcept
{
 static_assert(std::is_unsigned<U>::value && !std::is_same<U,bool>::value,"unsigned word required");
 const U result=wrappingAdd(a,b); rCarry=U(result<a); return result;
}
template<typename U> constexpr U subtractBorrow(U a,U b,U& rBorrow) noexcept
{
 static_assert(std::is_unsigned<U>::value && !std::is_same<U,bool>::value,"unsigned word required");
 rBorrow=U(a<b); return wrappingSubtract(a,b);
}
template<typename U> constexpr U multiplyExtended(U a,U b,U& rHigh) noexcept
{
 static_assert(std::is_unsigned<U>::value && !std::is_same<U,bool>::value && sizeof(U)<=8,"unsigned word required");
 if constexpr (sizeof(U)<8) {
  const uint64_t result=uint64_t(a)*uint64_t(b); rHigh=U(result>>(sizeof(U)*8)); return U(result);
 } else {
  const uint64_t a0=uint32_t(a),a1=uint64_t(a)>>32,b0=uint32_t(b),b1=uint64_t(b)>>32;
  const uint64_t p0=a0*b0,p1=a0*b1,p2=a1*b0,p3=a1*b1;
  const uint64_t middle=(p0>>32)+uint32_t(p1)+uint32_t(p2);
  rHigh=U(p3+(p1>>32)+(p2>>32)+(middle>>32)); return U((middle<<32)|uint32_t(p0));
 }
}
#endif
