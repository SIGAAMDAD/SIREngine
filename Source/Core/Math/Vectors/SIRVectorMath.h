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

#ifndef __SIR_VECTORMATH_H__
#define __SIR_VECTORMATH_H__

#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif
#include <Core/Math/SIRScalarMath.h>
#include <Core/Math/Vectors/SIRVec2.h>
#include <Core/Math/Vectors/SIRVec3.h>
#include <Core/Math/Vectors/SIRVec4.h>
#include <Core/Math/Vectors/SIRIntegerVectors.h>

template<typename V> constexpr V sirLoad(const typename V::component_type* p) noexcept { V v; for(uint32_t i=0;i<v.size();++i) { v[i]=p[i]; } return v; }
template<typename V> constexpr void sirStore(typename V::component_type* p,const V& v) noexcept { for(uint32_t i=0;i<v.size();++i) { p[i]=v[i]; } }
template<typename V> constexpr V sirSplat(typename V::component_type x) noexcept { return V(x); }
template<typename V> constexpr V sirPermute(const V& a,const V& b,const uint32_t* indices) noexcept { V v; for(uint32_t i=0;i<v.size();++i) { const uint32_t j=indices[i]; v[i]=j<v.size()?a[j]:b[j-v.size()]; } return v; }
template<uint32_t... I,typename V> constexpr V sirSwizzle(const V& a) noexcept { static_assert(sizeof...(I)==V{}.size(),"swizzle dimension"); static_assert(((I<V{}.size())&&...),"swizzle index"); return V(a[I]...); }
template<typename V> constexpr V sirSelect(const V& a,const V& b,uint32_t mask) noexcept { V v; for(uint32_t i=0;i<v.size();++i) { v[i]=(mask&(1u<<i))?b[i]:a[i]; } return v; }
template<typename V> constexpr V sirRotateLanes(const V& a,uint32_t shift) noexcept { V v; for(uint32_t i=0;i<v.size();++i) { v[i]=a[(i+shift%v.size())%v.size()]; } return v; }
template<typename V> constexpr V sirShiftLanes(const V& a,const V& b,uint32_t shift) noexcept { V v; for(uint32_t i=0;i<v.size();++i) { uint32_t j=i+shift; v[i]=j<v.size()?a[j]:b[j-v.size()]; } return v; }
template<typename V> constexpr V sirMerge(const V& a,const V& b,bool high=false) noexcept { V v; for(uint32_t i=0;i<v.size();++i) { uint32_t j=i/2+(high?v.size()/2:0); v[i]=(i&1)?b[j]:a[j]; } return v; }
constexpr bool sirAll(uint32_t mask,uint32_t lanes) noexcept { return (mask&((1u<<lanes)-1))==((1u<<lanes)-1); }
constexpr bool sirAny(uint32_t mask) noexcept { return mask!=0; }
constexpr bool sirNone(uint32_t mask) noexcept { return mask==0; }
template<typename V> constexpr float sirDot(const V& a,const V& b) noexcept { float x=0;for(uint32_t i=0;i<a.size();++i) { x+=a[i]*b[i]; } return x; }
template<typename V> constexpr float sirLengthSquared(const V& a) noexcept { return sirDot(a,a); }
template<typename V> float sirLength(const V& a) noexcept { double x=0;for(uint32_t i=0;i<a.size();++i) { x+=static_cast<double>(a[i])*a[i]; } return static_cast<float>(std::sqrt(x)); }
template<typename V> float sirReciprocalLength(const V& a) noexcept { return 1.0f/sirLength(a); }
template<typename V> bool sirTryNormalize(const V& a,V& out) noexcept { double x=0;for(uint32_t i=0;i<a.size();++i) { x+=static_cast<double>(a[i])*a[i]; } if(!(x>0)||!std::isfinite(x)) { return false; } V v;for(uint32_t i=0;i<a.size();++i) { v[i]=static_cast<float>(a[i]/std::sqrt(x)); } out=v;return true; }
template<typename V> V sirNormalize(const V& a) noexcept { V v; if(sirTryNormalize(a,v)) { return v; } if(sirLengthSquared(a)==0) { return V{}; } return V(std::numeric_limits<float>::quiet_NaN()); }
template<typename V> V sirNormalizeEst(const V& a) noexcept { return sirNormalize(a); }
template<typename V> float sirDistance(const V& a,const V& b) noexcept { return sirLength(a-b); }
template<typename V> float sirDistanceSquared(const V& a,const V& b) noexcept { return sirLengthSquared(a-b); }
constexpr float sirCross(const SIRVec2& a,const SIRVec2& b) noexcept { return a.x*b.y-a.y*b.x; }
constexpr SIRVec3 sirCross(const SIRVec3& a,const SIRVec3& b) noexcept { return SIRVec3(a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x); }
template<typename V> V sirReflect(const V& i,const V& n) noexcept { return i-n*(2.0f*sirDot(i,n)); }
template<typename V> V sirRefract(const V& i,const V& n,float eta) noexcept { const float d=sirDot(i,n); const float k=1-eta*eta*(1-d*d);return k<0?V{}:i*eta-n*(eta*d+std::sqrt(k)); }
template<typename V> V sirProjectOnto(const V& a,const V& b) noexcept { const float d=sirDot(b,b);return d==0?V{}:b*(sirDot(a,b)/d); }
template<typename V> V sirRejectFrom(const V& a,const V& b) noexcept { return a-sirProjectOnto(a,b); }
constexpr SIRVec2 sirOrthogonal(const SIRVec2& v) noexcept { return SIRVec2(-v.y,v.x); }
SIR_FORCEINLINE SIRVec3 sirOrthogonal(const SIRVec3& v) noexcept { return sirCross(v,std::fabs(v.x)<std::fabs(v.y)?SIRVec3(1,0,0):SIRVec3(0,1,0)); }
SIR_FORCEINLINE SIRVec4 sirOrthogonal(const SIRVec4& v) noexcept { return SIRVec4(-v.y,v.x,-v.w,v.z); }
template<typename V> float sirAngleBetweenUnit(const V& a,const V& b) noexcept { return std::acos(sirClamp(sirDot(a,b),-1.0f,1.0f)); }
template<typename V> float sirAngleBetween(const V& a,const V& b) noexcept { return sirAngleBetweenUnit(sirNormalize(a),sirNormalize(b)); }
template<typename V> V sirClampLength(const V& a,float lo,float hi) noexcept { const float len=sirLength(a);return len==0?a:a*(sirClamp(len,lo,hi)/len); }
template<typename V> typename V::component_type sirSum(const V& a) noexcept { typename V::component_type x{};for(uint32_t i=0;i<a.size();++i) { x+=a[i]; } return x; }
template<typename V> typename V::component_type sirComponentMin(const V& a) noexcept { typename V::component_type x=a[0];for(uint32_t i=1;i<a.size();++i) { x=sirMin(x,a[i]); } return x; }
template<typename V> typename V::component_type sirComponentMax(const V& a) noexcept { typename V::component_type x=a[0];for(uint32_t i=1;i<a.size();++i) { x=sirMax(x,a[i]); } return x; }
SIR_FORCEINLINE SIRVec2 sirFloor(const SIRVec2& a) noexcept { SIRVec2 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirFloor(a[i]); } return v; }
SIR_FORCEINLINE SIRVec2 sirCeil(const SIRVec2& a) noexcept { SIRVec2 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirCeil(a[i]); } return v; }
SIR_FORCEINLINE SIRVec2 sirTrunc(const SIRVec2& a) noexcept { SIRVec2 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirTrunc(a[i]); } return v; }
SIR_FORCEINLINE SIRVec2 sirRound(const SIRVec2& a) noexcept { SIRVec2 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirRound(a[i]); } return v; }
SIR_FORCEINLINE SIRVec2 sirSqrt(const SIRVec2& a) noexcept { SIRVec2 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirSqrt(a[i]); } return v; }
SIR_FORCEINLINE SIRVec2 sirExp(const SIRVec2& a) noexcept { SIRVec2 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirExp(a[i]); } return v; }
SIR_FORCEINLINE SIRVec2 sirExp2(const SIRVec2& a) noexcept { SIRVec2 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirExp2(a[i]); } return v; }
SIR_FORCEINLINE SIRVec2 sirLog(const SIRVec2& a) noexcept { SIRVec2 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirLog(a[i]); } return v; }
SIR_FORCEINLINE SIRVec2 sirLog2(const SIRVec2& a) noexcept { SIRVec2 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirLog2(a[i]); } return v; }
SIR_FORCEINLINE SIRVec2 sirLog10(const SIRVec2& a) noexcept { SIRVec2 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirLog10(a[i]); } return v; }
SIR_FORCEINLINE SIRVec2 sirSin(const SIRVec2& a) noexcept { SIRVec2 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirSin(a[i]); } return v; }
SIR_FORCEINLINE SIRVec2 sirCos(const SIRVec2& a) noexcept { SIRVec2 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirCos(a[i]); } return v; }
SIR_FORCEINLINE SIRVec2 sirTan(const SIRVec2& a) noexcept { SIRVec2 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirTan(a[i]); } return v; }
SIR_FORCEINLINE SIRVec2 sirAsin(const SIRVec2& a) noexcept { SIRVec2 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirAsin(a[i]); } return v; }
SIR_FORCEINLINE SIRVec2 sirAcos(const SIRVec2& a) noexcept { SIRVec2 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirAcos(a[i]); } return v; }
SIR_FORCEINLINE SIRVec2 sirAtan(const SIRVec2& a) noexcept { SIRVec2 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirAtan(a[i]); } return v; }
SIR_FORCEINLINE SIRVec2 sirSinh(const SIRVec2& a) noexcept { SIRVec2 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirSinh(a[i]); } return v; }
SIR_FORCEINLINE SIRVec2 sirCosh(const SIRVec2& a) noexcept { SIRVec2 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirCosh(a[i]); } return v; }
SIR_FORCEINLINE SIRVec2 sirTanh(const SIRVec2& a) noexcept { SIRVec2 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirTanh(a[i]); } return v; }
SIR_FORCEINLINE SIRVec2 sirAbs(const SIRVec2& a) noexcept { SIRVec2 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirAbs(a[i]); } return v; }
SIR_FORCEINLINE SIRVec2 sirSaturate(const SIRVec2& a) noexcept { SIRVec2 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirSaturate(a[i]); } return v; }
SIR_FORCEINLINE SIRVec2 sirRoundEven(const SIRVec2& a) noexcept { SIRVec2 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirRoundEven(a[i]); } return v; }
SIR_FORCEINLINE SIRVec2 sirReciprocal(const SIRVec2& a) noexcept { SIRVec2 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirReciprocal(a[i]); } return v; }
SIR_FORCEINLINE SIRVec2 sirInverseSqrt(const SIRVec2& a) noexcept { SIRVec2 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirInverseSqrt(a[i]); } return v; }
SIR_FORCEINLINE SIRVec2 sirExp10(const SIRVec2& a) noexcept { SIRVec2 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirExp10(a[i]); } return v; }
SIR_FORCEINLINE SIRVec2 sirRadians(const SIRVec2& a) noexcept { SIRVec2 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirRadians(a[i]); } return v; }
SIR_FORCEINLINE SIRVec2 sirDegrees(const SIRVec2& a) noexcept { SIRVec2 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirDegrees(a[i]); } return v; }
SIR_FORCEINLINE SIRVec2 sirWrapAngle(const SIRVec2& a) noexcept { SIRVec2 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirWrapAngle(a[i]); } return v; }
SIR_FORCEINLINE SIRVec2 sirMin(const SIRVec2& a,const SIRVec2& b) noexcept { SIRVec2 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirMin(a[i],b[i]); } return v; }
SIR_FORCEINLINE SIRVec2 sirMax(const SIRVec2& a,const SIRVec2& b) noexcept { SIRVec2 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirMax(a[i],b[i]); } return v; }
SIR_FORCEINLINE SIRVec2 sirMod(const SIRVec2& a,const SIRVec2& b) noexcept { SIRVec2 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirMod(a[i],b[i]); } return v; }
SIR_FORCEINLINE SIRVec2 sirRemainder(const SIRVec2& a,const SIRVec2& b) noexcept { SIRVec2 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirRemainder(a[i],b[i]); } return v; }
SIR_FORCEINLINE SIRVec2 sirPow(const SIRVec2& a,const SIRVec2& b) noexcept { SIRVec2 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirPow(a[i],b[i]); } return v; }
SIR_FORCEINLINE SIRVec2 sirAtan2(const SIRVec2& a,const SIRVec2& b) noexcept { SIRVec2 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirAtan2(a[i],b[i]); } return v; }
SIR_FORCEINLINE SIRVec2 sirClamp(const SIRVec2& a,const SIRVec2& b,const SIRVec2& c) noexcept { SIRVec2 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirClamp(a[i],b[i],c[i]); } return v; }
SIR_FORCEINLINE SIRVec2 sirFma(const SIRVec2& a,const SIRVec2& b,const SIRVec2& c) noexcept { SIRVec2 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirFma(a[i],b[i],c[i]); } return v; }
SIR_FORCEINLINE SIRVec2 sirMultiplyAdd(const SIRVec2& a,const SIRVec2& b,const SIRVec2& c) noexcept { SIRVec2 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirMultiplyAdd(a[i],b[i],c[i]); } return v; }
SIR_FORCEINLINE SIRVec2 sirNegativeMultiplySubtract(const SIRVec2& a,const SIRVec2& b,const SIRVec2& c) noexcept { SIRVec2 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirNegativeMultiplySubtract(a[i],b[i],c[i]); } return v; }
SIR_FORCEINLINE SIRVec3 sirFloor(const SIRVec3& a) noexcept { SIRVec3 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirFloor(a[i]); } return v; }
SIR_FORCEINLINE SIRVec3 sirCeil(const SIRVec3& a) noexcept { SIRVec3 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirCeil(a[i]); } return v; }
SIR_FORCEINLINE SIRVec3 sirTrunc(const SIRVec3& a) noexcept { SIRVec3 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirTrunc(a[i]); } return v; }
SIR_FORCEINLINE SIRVec3 sirRound(const SIRVec3& a) noexcept { SIRVec3 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirRound(a[i]); } return v; }
SIR_FORCEINLINE SIRVec3 sirSqrt(const SIRVec3& a) noexcept { SIRVec3 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirSqrt(a[i]); } return v; }
SIR_FORCEINLINE SIRVec3 sirExp(const SIRVec3& a) noexcept { SIRVec3 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirExp(a[i]); } return v; }
SIR_FORCEINLINE SIRVec3 sirExp2(const SIRVec3& a) noexcept { SIRVec3 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirExp2(a[i]); } return v; }
SIR_FORCEINLINE SIRVec3 sirLog(const SIRVec3& a) noexcept { SIRVec3 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirLog(a[i]); } return v; }
SIR_FORCEINLINE SIRVec3 sirLog2(const SIRVec3& a) noexcept { SIRVec3 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirLog2(a[i]); } return v; }
SIR_FORCEINLINE SIRVec3 sirLog10(const SIRVec3& a) noexcept { SIRVec3 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirLog10(a[i]); } return v; }
SIR_FORCEINLINE SIRVec3 sirSin(const SIRVec3& a) noexcept { SIRVec3 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirSin(a[i]); } return v; }
SIR_FORCEINLINE SIRVec3 sirCos(const SIRVec3& a) noexcept { SIRVec3 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirCos(a[i]); } return v; }
SIR_FORCEINLINE SIRVec3 sirTan(const SIRVec3& a) noexcept { SIRVec3 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirTan(a[i]); } return v; }
SIR_FORCEINLINE SIRVec3 sirAsin(const SIRVec3& a) noexcept { SIRVec3 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirAsin(a[i]); } return v; }
SIR_FORCEINLINE SIRVec3 sirAcos(const SIRVec3& a) noexcept { SIRVec3 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirAcos(a[i]); } return v; }
SIR_FORCEINLINE SIRVec3 sirAtan(const SIRVec3& a) noexcept { SIRVec3 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirAtan(a[i]); } return v; }
SIR_FORCEINLINE SIRVec3 sirSinh(const SIRVec3& a) noexcept { SIRVec3 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirSinh(a[i]); } return v; }
SIR_FORCEINLINE SIRVec3 sirCosh(const SIRVec3& a) noexcept { SIRVec3 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirCosh(a[i]); } return v; }
SIR_FORCEINLINE SIRVec3 sirTanh(const SIRVec3& a) noexcept { SIRVec3 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirTanh(a[i]); } return v; }
SIR_FORCEINLINE SIRVec3 sirAbs(const SIRVec3& a) noexcept { SIRVec3 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirAbs(a[i]); } return v; }
SIR_FORCEINLINE SIRVec3 sirSaturate(const SIRVec3& a) noexcept { SIRVec3 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirSaturate(a[i]); } return v; }
SIR_FORCEINLINE SIRVec3 sirRoundEven(const SIRVec3& a) noexcept { SIRVec3 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirRoundEven(a[i]); } return v; }
SIR_FORCEINLINE SIRVec3 sirReciprocal(const SIRVec3& a) noexcept { SIRVec3 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirReciprocal(a[i]); } return v; }
SIR_FORCEINLINE SIRVec3 sirInverseSqrt(const SIRVec3& a) noexcept { SIRVec3 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirInverseSqrt(a[i]); } return v; }
SIR_FORCEINLINE SIRVec3 sirExp10(const SIRVec3& a) noexcept { SIRVec3 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirExp10(a[i]); } return v; }
SIR_FORCEINLINE SIRVec3 sirRadians(const SIRVec3& a) noexcept { SIRVec3 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirRadians(a[i]); } return v; }
SIR_FORCEINLINE SIRVec3 sirDegrees(const SIRVec3& a) noexcept { SIRVec3 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirDegrees(a[i]); } return v; }
SIR_FORCEINLINE SIRVec3 sirWrapAngle(const SIRVec3& a) noexcept { SIRVec3 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirWrapAngle(a[i]); } return v; }
SIR_FORCEINLINE SIRVec3 sirMin(const SIRVec3& a,const SIRVec3& b) noexcept { SIRVec3 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirMin(a[i],b[i]); } return v; }
SIR_FORCEINLINE SIRVec3 sirMax(const SIRVec3& a,const SIRVec3& b) noexcept { SIRVec3 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirMax(a[i],b[i]); } return v; }
SIR_FORCEINLINE SIRVec3 sirMod(const SIRVec3& a,const SIRVec3& b) noexcept { SIRVec3 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirMod(a[i],b[i]); } return v; }
SIR_FORCEINLINE SIRVec3 sirRemainder(const SIRVec3& a,const SIRVec3& b) noexcept { SIRVec3 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirRemainder(a[i],b[i]); } return v; }
SIR_FORCEINLINE SIRVec3 sirPow(const SIRVec3& a,const SIRVec3& b) noexcept { SIRVec3 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirPow(a[i],b[i]); } return v; }
SIR_FORCEINLINE SIRVec3 sirAtan2(const SIRVec3& a,const SIRVec3& b) noexcept { SIRVec3 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirAtan2(a[i],b[i]); } return v; }
SIR_FORCEINLINE SIRVec3 sirClamp(const SIRVec3& a,const SIRVec3& b,const SIRVec3& c) noexcept { SIRVec3 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirClamp(a[i],b[i],c[i]); } return v; }
SIR_FORCEINLINE SIRVec3 sirFma(const SIRVec3& a,const SIRVec3& b,const SIRVec3& c) noexcept { SIRVec3 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirFma(a[i],b[i],c[i]); } return v; }
SIR_FORCEINLINE SIRVec3 sirMultiplyAdd(const SIRVec3& a,const SIRVec3& b,const SIRVec3& c) noexcept { SIRVec3 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirMultiplyAdd(a[i],b[i],c[i]); } return v; }
SIR_FORCEINLINE SIRVec3 sirNegativeMultiplySubtract(const SIRVec3& a,const SIRVec3& b,const SIRVec3& c) noexcept { SIRVec3 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirNegativeMultiplySubtract(a[i],b[i],c[i]); } return v; }
SIR_FORCEINLINE SIRVec4 sirFloor(const SIRVec4& a) noexcept { SIRVec4 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirFloor(a[i]); } return v; }
SIR_FORCEINLINE SIRVec4 sirCeil(const SIRVec4& a) noexcept { SIRVec4 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirCeil(a[i]); } return v; }
SIR_FORCEINLINE SIRVec4 sirTrunc(const SIRVec4& a) noexcept { SIRVec4 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirTrunc(a[i]); } return v; }
SIR_FORCEINLINE SIRVec4 sirRound(const SIRVec4& a) noexcept { SIRVec4 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirRound(a[i]); } return v; }
SIR_FORCEINLINE SIRVec4 sirSqrt(const SIRVec4& a) noexcept { SIRVec4 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirSqrt(a[i]); } return v; }
SIR_FORCEINLINE SIRVec4 sirExp(const SIRVec4& a) noexcept { SIRVec4 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirExp(a[i]); } return v; }
SIR_FORCEINLINE SIRVec4 sirExp2(const SIRVec4& a) noexcept { SIRVec4 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirExp2(a[i]); } return v; }
SIR_FORCEINLINE SIRVec4 sirLog(const SIRVec4& a) noexcept { SIRVec4 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirLog(a[i]); } return v; }
SIR_FORCEINLINE SIRVec4 sirLog2(const SIRVec4& a) noexcept { SIRVec4 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirLog2(a[i]); } return v; }
SIR_FORCEINLINE SIRVec4 sirLog10(const SIRVec4& a) noexcept { SIRVec4 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirLog10(a[i]); } return v; }
SIR_FORCEINLINE SIRVec4 sirSin(const SIRVec4& a) noexcept { SIRVec4 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirSin(a[i]); } return v; }
SIR_FORCEINLINE SIRVec4 sirCos(const SIRVec4& a) noexcept { SIRVec4 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirCos(a[i]); } return v; }
SIR_FORCEINLINE SIRVec4 sirTan(const SIRVec4& a) noexcept { SIRVec4 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirTan(a[i]); } return v; }
SIR_FORCEINLINE SIRVec4 sirAsin(const SIRVec4& a) noexcept { SIRVec4 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirAsin(a[i]); } return v; }
SIR_FORCEINLINE SIRVec4 sirAcos(const SIRVec4& a) noexcept { SIRVec4 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirAcos(a[i]); } return v; }
SIR_FORCEINLINE SIRVec4 sirAtan(const SIRVec4& a) noexcept { SIRVec4 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirAtan(a[i]); } return v; }
SIR_FORCEINLINE SIRVec4 sirSinh(const SIRVec4& a) noexcept { SIRVec4 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirSinh(a[i]); } return v; }
SIR_FORCEINLINE SIRVec4 sirCosh(const SIRVec4& a) noexcept { SIRVec4 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirCosh(a[i]); } return v; }
SIR_FORCEINLINE SIRVec4 sirTanh(const SIRVec4& a) noexcept { SIRVec4 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirTanh(a[i]); } return v; }
SIR_FORCEINLINE SIRVec4 sirAbs(const SIRVec4& a) noexcept { SIRVec4 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirAbs(a[i]); } return v; }
SIR_FORCEINLINE SIRVec4 sirSaturate(const SIRVec4& a) noexcept { SIRVec4 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirSaturate(a[i]); } return v; }
SIR_FORCEINLINE SIRVec4 sirRoundEven(const SIRVec4& a) noexcept { SIRVec4 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirRoundEven(a[i]); } return v; }
SIR_FORCEINLINE SIRVec4 sirReciprocal(const SIRVec4& a) noexcept { SIRVec4 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirReciprocal(a[i]); } return v; }
SIR_FORCEINLINE SIRVec4 sirInverseSqrt(const SIRVec4& a) noexcept { SIRVec4 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirInverseSqrt(a[i]); } return v; }
SIR_FORCEINLINE SIRVec4 sirExp10(const SIRVec4& a) noexcept { SIRVec4 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirExp10(a[i]); } return v; }
SIR_FORCEINLINE SIRVec4 sirRadians(const SIRVec4& a) noexcept { SIRVec4 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirRadians(a[i]); } return v; }
SIR_FORCEINLINE SIRVec4 sirDegrees(const SIRVec4& a) noexcept { SIRVec4 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirDegrees(a[i]); } return v; }
SIR_FORCEINLINE SIRVec4 sirWrapAngle(const SIRVec4& a) noexcept { SIRVec4 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirWrapAngle(a[i]); } return v; }
SIR_FORCEINLINE SIRVec4 sirMin(const SIRVec4& a,const SIRVec4& b) noexcept { SIRVec4 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirMin(a[i],b[i]); } return v; }
SIR_FORCEINLINE SIRVec4 sirMax(const SIRVec4& a,const SIRVec4& b) noexcept { SIRVec4 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirMax(a[i],b[i]); } return v; }
SIR_FORCEINLINE SIRVec4 sirMod(const SIRVec4& a,const SIRVec4& b) noexcept { SIRVec4 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirMod(a[i],b[i]); } return v; }
SIR_FORCEINLINE SIRVec4 sirRemainder(const SIRVec4& a,const SIRVec4& b) noexcept { SIRVec4 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirRemainder(a[i],b[i]); } return v; }
SIR_FORCEINLINE SIRVec4 sirPow(const SIRVec4& a,const SIRVec4& b) noexcept { SIRVec4 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirPow(a[i],b[i]); } return v; }
SIR_FORCEINLINE SIRVec4 sirAtan2(const SIRVec4& a,const SIRVec4& b) noexcept { SIRVec4 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirAtan2(a[i],b[i]); } return v; }
SIR_FORCEINLINE SIRVec4 sirClamp(const SIRVec4& a,const SIRVec4& b,const SIRVec4& c) noexcept { SIRVec4 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirClamp(a[i],b[i],c[i]); } return v; }
SIR_FORCEINLINE SIRVec4 sirFma(const SIRVec4& a,const SIRVec4& b,const SIRVec4& c) noexcept { SIRVec4 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirFma(a[i],b[i],c[i]); } return v; }
SIR_FORCEINLINE SIRVec4 sirMultiplyAdd(const SIRVec4& a,const SIRVec4& b,const SIRVec4& c) noexcept { SIRVec4 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirMultiplyAdd(a[i],b[i],c[i]); } return v; }
SIR_FORCEINLINE SIRVec4 sirNegativeMultiplySubtract(const SIRVec4& a,const SIRVec4& b,const SIRVec4& c) noexcept { SIRVec4 v;for(uint32_t i=0;i<a.size();++i) { v[i]=sirNegativeMultiplySubtract(a[i],b[i],c[i]); } return v; }
template<typename V> uint32_t sirEqual(const V& a,const V& b) noexcept { uint32_t mask=0;for(uint32_t i=0;i<a.size();++i) { if(a[i]==b[i]) { mask|=1u<<i; } } return mask; }
template<typename V> uint32_t sirNotEqual(const V& a,const V& b) noexcept { uint32_t mask=0;for(uint32_t i=0;i<a.size();++i) { if(a[i]!=b[i]) { mask|=1u<<i; } } return mask; }
template<typename V> uint32_t sirLess(const V& a,const V& b) noexcept { uint32_t mask=0;for(uint32_t i=0;i<a.size();++i) { if(a[i]<b[i]) { mask|=1u<<i; } } return mask; }
template<typename V> uint32_t sirLessEqual(const V& a,const V& b) noexcept { uint32_t mask=0;for(uint32_t i=0;i<a.size();++i) { if(a[i]<=b[i]) { mask|=1u<<i; } } return mask; }
template<typename V> uint32_t sirGreater(const V& a,const V& b) noexcept { uint32_t mask=0;for(uint32_t i=0;i<a.size();++i) { if(a[i]>b[i]) { mask|=1u<<i; } } return mask; }
template<typename V> uint32_t sirGreaterEqual(const V& a,const V& b) noexcept { uint32_t mask=0;for(uint32_t i=0;i<a.size();++i) { if(a[i]>=b[i]) { mask|=1u<<i; } } return mask; }
template<typename V> uint32_t sirIsNaN(const V& a) noexcept { uint32_t mask=0;for(uint32_t i=0;i<a.size();++i) { if(sirIsNaN(a[i])) { mask|=1u<<i; } } return mask; }
template<typename V> uint32_t sirIsInf(const V& a) noexcept { uint32_t mask=0;for(uint32_t i=0;i<a.size();++i) { if(sirIsInf(a[i])) { mask|=1u<<i; } } return mask; }
template<typename V> uint32_t sirIsFinite(const V& a) noexcept { uint32_t mask=0;for(uint32_t i=0;i<a.size();++i) { if(sirIsFinite(a[i])) { mask|=1u<<i; } } return mask; }
template<typename V> uint32_t sirNearEqual(const V& a,const V& b,float absTol,float relTol=0) noexcept { uint32_t mask=0;for(uint32_t i=0;i<a.size();++i) { if(sirNearEqual(a[i],b[i],absTol,relTol)) { mask|=1u<<i; } } return mask; }
template<typename V> uint32_t sirInBounds(const V& a,const V& b) noexcept { uint32_t mask=0;for(uint32_t i=0;i<a.size();++i) { if(a[i]>=-b[i]&&a[i]<=b[i]) { mask|=1u<<i; } } return mask; }

#endif
