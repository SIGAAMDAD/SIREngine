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

#ifndef __SIR_GEOMETRYPACKING_H__
#define __SIR_GEOMETRYPACKING_H__
#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif
#include <Core/Math/SIRQuaternion.h>
#include <Core/Math/SIRPackedMath.h>
#include <Core/Math/Packing/SIRQuantization.h>

template<uint32_t Bits> using SIROctahedralFormat=SIRPackedFormat<SIRSNormField<Bits>,SIRSNormField<Bits>>;
using SIROctahedral8=SIRPackedVec<SIROctahedralFormat<8>>;
using SIROctahedral16=SIRPackedVec<SIROctahedralFormat<16>>;
inline float signNotZero(float f) noexcept { return f<0?-1.0f:1.0f; }
inline SIRVec2 encodeOctahedral(const SIRVec3& v) noexcept {
	const double sum=std::fabs(double(v.x))+std::fabs(double(v.y))+std::fabs(double(v.z));
	if(!(sum>0) || !std::isfinite(sum)) { return SIRVec2(0); }
	SIRVec2 p(float(v.x/sum),float(v.y/sum));
	if(v.z<0) { p={ (1-std::fabs(p.y))*signNotZero(p.x),(1-std::fabs(p.x))*signNotZero(p.y) }; }
	return p;
}
inline SIRVec3 decodeOctahedral(const SIRVec2& p) noexcept {
	SIRVec3 v(p.x,p.y,1-std::fabs(p.x)-std::fabs(p.y));
	if(v.z<0) { const float x=v.x; v.x=(1-std::fabs(v.y))*signNotZero(x); v.y=(1-std::fabs(x))*signNotZero(v.y); }
	return normalize(v);
}
template<uint32_t Bits> inline SIRPackedVec<SIROctahedralFormat<Bits>> packOctahedral(const SIRVec3& v) noexcept {
	return pack<SIROctahedralFormat<Bits>>(encodeOctahedral(v));
}
template<uint32_t Bits> inline SIRVec3 unpackOctahedral(const SIRPackedVec<SIROctahedralFormat<Bits>>& p) noexcept {
	return decodeOctahedral(unpack<SIRVec2>(p));
}
// Omit the largest-magnitude quaternion component. Canonicalize its sign,
// encode the other three in [-1/sqrt(2),+1/sqrt(2)] and reconstruct unit length.
template<uint32_t Bits> using SIRSmallestThreeFormat=SIRPackedFormat<SIRPackedField<2,SIRPackedEncoding::UInt>,SIRSNormField<Bits>,SIRSNormField<Bits>,SIRSNormField<Bits>>;
using SIRPackedQuaternion32=SIRPackedVec<SIRSmallestThreeFormat<10>>;
using SIRPackedQuaternion47=SIRPackedVec<SIRSmallestThreeFormat<15>>;
static_assert(sizeof(SIRPackedQuaternion32)==4 && sizeof(SIRPackedQuaternion47)==6);
template<uint32_t Bits> inline SIRPackStatus tryPackQuaternion(const SIRQuaternion& input,SIRPackedVec<SIRSmallestThreeFormat<Bits>>& out) noexcept {
	SIRQuaternion q; if(!tryNormalize(input,q)) { return SIRPackStatus::InvalidArgument; }
	uint32_t largest=0;
	for(uint32_t i=1;i<4;++i) { if(std::fabs(q[i])>std::fabs(q[largest])) { largest=i; } }
	const float scale=signNotZero(q[largest])*1.4142135623730950488f;
	SIRVec3 components(0); uint32_t slot=0;
	for(uint32_t i=0;i<4;++i) { if(i!=largest) { components[slot++]=sirClamp(q[i]*scale,-1.0f,1.0f); } }
	SIRPackedVec<SIRSmallestThreeFormat<Bits>> result{};
	setField<0>(result,largest,SIRPackPolicy::Checked);
	setField<1>(result,components[0],SIRPackPolicy::Saturate);
	setField<2>(result,components[1],SIRPackPolicy::Saturate);
	setField<3>(result,components[2],SIRPackPolicy::Saturate);
	out=result; return SIRPackStatus::Ok;
}
template<uint32_t Bits> inline SIRQuaternion unpackQuaternion(const SIRPackedVec<SIRSmallestThreeFormat<Bits>>& p) noexcept {
	const uint32_t largest=uint32_t(getBits<0>(p));
	const SIRVec4 v=unpack<SIRVec4>(p); SIRQuaternion q(0); uint32_t slot=1; double sum=0;
	for(uint32_t i=0;i<4;++i) { if(i!=largest) { q[i]=v[slot++]*0.7071067811865475244f; sum+=double(q[i])*q[i]; } }
	q[largest]=float(std::sqrt(std::fmax(0.0,1-sum))); return normalize(q);
}
inline uint32_t packRGB9E5(const SIRVec3& v) noexcept { return sirPackRGB9E5(v); }
inline SIRVec3 unpackRGB9E5(uint32_t v) noexcept { return sirUnpackRGB9E5(v); }
#endif
