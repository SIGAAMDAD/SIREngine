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

#ifndef __SIR_SCALARMATH_H__
#define __SIR_SCALARMATH_H__

#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif
#include <cmath>
#include <cstring>
#include <limits>
#include <type_traits>
#include <stdint.h>

constexpr float SIR_PI = 3.14159265358979323846f;
constexpr float SIR_TWO_PI = 2.0f * SIR_PI;
constexpr float SIR_HALF_PI = SIR_PI * 0.5f;
constexpr float SIR_EPSILON = 1.1920928955078125e-7f;
template<typename T> constexpr T sirMin(T a,T b) noexcept { return b<a?b:a; }
template<typename T> constexpr T sirMax(T a,T b) noexcept { return a<b?b:a; }
template<typename T> constexpr T sirClamp(T x,T lo,T hi) noexcept { return sirMin(sirMax(x,lo),hi); }
SIR_FORCEINLINE float sirMin(float a,float b) noexcept { return std::fmin(a,b); }
SIR_FORCEINLINE float sirMax(float a,float b) noexcept { return std::fmax(a,b); }
SIR_FORCEINLINE float sirClamp(float x,float lo,float hi) noexcept { return std::isnan(x)?x:sirMin(sirMax(x,lo),hi); }
SIR_FORCEINLINE float sirSaturate(float x) noexcept { return sirClamp(x,0.0f,1.0f); }
SIR_FORCEINLINE float sirAbs(float x) noexcept { return std::fabs(x); }
SIR_FORCEINLINE float sirRoundEven(float x) noexcept
{
 if (!std::isfinite(x) || x==0.0f || std::fabs(x)>=8388608.0f) { return x; }
 const float f=std::floor(x); const float d=x-f;
 const float r=d<0.5f?f:(d>0.5f?f+1.0f:(std::fmod(f,2.0f)==0.0f?f:f+1.0f));
 return r==0.0f?std::copysign(0.0f,x):r;
}
SIR_FORCEINLINE float sirMod(float x,float y) noexcept { return x-y*std::floor(x/y); }
SIR_FORCEINLINE float sirReciprocal(float x) noexcept { return 1.0f/x; }
SIR_FORCEINLINE float sirInverseSqrt(float x) noexcept { return 1.0f/std::sqrt(x); }
SIR_FORCEINLINE float sirExp10(float x) noexcept { return std::pow(10.0f,x); }
SIR_FORCEINLINE float sirFma(float a,float b,float c) noexcept { return std::fma(a,b,c); }
SIR_FORCEINLINE float sirMultiplyAdd(float a,float b,float c) noexcept { volatile float p=a*b; return p+c; }
SIR_FORCEINLINE float sirNegativeMultiplySubtract(float a,float b,float c) noexcept { return std::fma(-a,b,c); }
constexpr float sirRadians(float x) noexcept { return x*(SIR_PI/180.0f); }
constexpr float sirDegrees(float x) noexcept { return x*(180.0f/SIR_PI); }
SIR_FORCEINLINE float sirWrapAngle(float x) noexcept { return std::remainder(x,SIR_TWO_PI); }
SIR_FORCEINLINE float sirAddAngles(float a,float b) noexcept { return sirWrapAngle(a+b); }
SIR_FORCEINLINE float sirSubtractAngles(float a,float b) noexcept { return sirWrapAngle(a-b); }
SIR_FORCEINLINE bool sirNearEqual(float a,float b,float absTol,float relTol=0) noexcept { return a==b || (std::isfinite(a)&&std::isfinite(b)&&std::fabs(a-b)<=absTol+relTol*std::fmax(std::fabs(a),std::fabs(b))); }
template<typename T,typename U> SIR_FORCEINLINE T sirBitCast(const U& v) noexcept { static_assert(sizeof(T)==sizeof(U),"bit cast size"); static_assert(std::is_trivially_copyable<T>::value && std::is_trivially_copyable<U>::value,"bit cast types"); T out; std::memcpy(&out,&v,sizeof(T)); return out; }
template<typename T> bool sirTryConvert(float x,T& out) noexcept { static_assert(std::is_integral<T>::value,"integer output"); const long double v=std::trunc(static_cast<long double>(x)); if(!std::isfinite(x)||v<static_cast<long double>(std::numeric_limits<T>::lowest())||v>static_cast<long double>(std::numeric_limits<T>::max())) { return false; } out=static_cast<T>(v); return true; }
template<typename T> T sirSaturatingConvert(float x) noexcept { T out{}; if(sirTryConvert(x,out)) { return out; } if(std::isnan(x)) { return T{}; } return x<0?std::numeric_limits<T>::lowest():std::numeric_limits<T>::max(); }
SIR_FORCEINLINE void sirSinCos(float x,float& s,float& c) noexcept { s=std::sin(x);c=std::cos(x); }
SIR_FORCEINLINE float sirFloor(float x) noexcept { return std::floor(x); }
SIR_FORCEINLINE float sirCeil(float x) noexcept { return std::ceil(x); }
SIR_FORCEINLINE float sirTrunc(float x) noexcept { return std::trunc(x); }
SIR_FORCEINLINE float sirRound(float x) noexcept { return std::round(x); }
SIR_FORCEINLINE float sirSqrt(float x) noexcept { return std::sqrt(x); }
SIR_FORCEINLINE float sirExp(float x) noexcept { return std::exp(x); }
SIR_FORCEINLINE float sirExp2(float x) noexcept { return std::exp2(x); }
SIR_FORCEINLINE float sirLog(float x) noexcept { return std::log(x); }
SIR_FORCEINLINE float sirLog2(float x) noexcept { return std::log2(x); }
SIR_FORCEINLINE float sirLog10(float x) noexcept { return std::log10(x); }
SIR_FORCEINLINE float sirSin(float x) noexcept { return std::sin(x); }
SIR_FORCEINLINE float sirCos(float x) noexcept { return std::cos(x); }
SIR_FORCEINLINE float sirTan(float x) noexcept { return std::tan(x); }
SIR_FORCEINLINE float sirAsin(float x) noexcept { return std::asin(x); }
SIR_FORCEINLINE float sirAcos(float x) noexcept { return std::acos(x); }
SIR_FORCEINLINE float sirAtan(float x) noexcept { return std::atan(x); }
SIR_FORCEINLINE float sirSinh(float x) noexcept { return std::sinh(x); }
SIR_FORCEINLINE float sirCosh(float x) noexcept { return std::cosh(x); }
SIR_FORCEINLINE float sirTanh(float x) noexcept { return std::tanh(x); }
SIR_FORCEINLINE float sirRemainder(float a,float b) noexcept { return std::fmod(a,b); }
SIR_FORCEINLINE float sirPow(float a,float b) noexcept { return std::pow(a,b); }
SIR_FORCEINLINE float sirAtan2(float a,float b) noexcept { return std::atan2(a,b); }
SIR_FORCEINLINE bool sirIsNaN(float x) noexcept { return std::isnan(x); }
SIR_FORCEINLINE bool sirIsInf(float x) noexcept { return std::isinf(x); }
SIR_FORCEINLINE bool sirIsFinite(float x) noexcept { return std::isfinite(x); }
SIR_FORCEINLINE float sirSqrtEst(float x) noexcept { return sirSqrt(x); }
SIR_FORCEINLINE float sirReciprocalEst(float x) noexcept { return sirReciprocal(x); }
SIR_FORCEINLINE float sirInverseSqrtEst(float x) noexcept { return sirInverseSqrt(x); }
SIR_FORCEINLINE float sirSinEst(float x) noexcept { return sirSin(x); }
SIR_FORCEINLINE float sirCosEst(float x) noexcept { return sirCos(x); }
SIR_FORCEINLINE float sirTanEst(float x) noexcept { return sirTan(x); }
SIR_FORCEINLINE float sirAsinEst(float x) noexcept { return sirAsin(x); }
SIR_FORCEINLINE float sirAcosEst(float x) noexcept { return sirAcos(x); }
SIR_FORCEINLINE float sirAtanEst(float x) noexcept { return sirAtan(x); }
SIR_FORCEINLINE float sirAtan2Est(float x,float y) noexcept { return sirAtan2(x,y); }
SIR_FORCEINLINE float sirExpEst(float x) noexcept { return sirExp(x); }
SIR_FORCEINLINE float sirLogEst(float x) noexcept { return sirLog(x); }

#endif
