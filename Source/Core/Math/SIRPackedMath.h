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

#ifndef __SIR_PACKEDMATH_H__
#define __SIR_PACKEDMATH_H__

#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif
#include <Core/Math/Vectors/SIRVectorMath.h>
#include <Core/Math/Packing/SIRPackedVec.h>

struct SIRHalf { uint16_t bits; };
static_assert(sizeof(SIRHalf)==2,"half layout");
SIR_FORCEINLINE uint32_t sirRoundShiftEven(uint32_t x,uint32_t shift) noexcept { if(shift==0) { return x; } if(shift>=32) { return 0; } const uint32_t base=x>>shift,rem=x&((1u<<shift)-1u),half=1u<<(shift-1u);return base+(rem>half||(rem==half&&(base&1))); }
SIR_FORCEINLINE SIRHalf sirFloatToHalf(float x) noexcept
{
 const uint32_t b=sirBitCast<uint32_t>(x),sign=(b>>16)&0x8000u,m=b&0x7fffffu,exp=(b>>23)&255u;
 if(exp==255) { return {uint16_t(sign|(m?0x7e00u:0x7c00u))}; }
 const int32_t e=int32_t(exp)-127+15;
 if(e>=31) { return {uint16_t(sign|0x7c00u)}; }
 if(e<=0) { if(e<-10) { return {uint16_t(sign)}; } return {uint16_t(sign|sirRoundShiftEven(m|0x800000u,uint32_t(14-e)))}; }
 return {uint16_t(sign+uint32_t(e)*1024u+sirRoundShiftEven(m,13))};
}
SIR_FORCEINLINE float sirHalfToFloat(SIRHalf h) noexcept
{
 const uint32_t b=h.bits,sign=(b&0x8000u)<<16,exp=(b>>10)&31,m=b&1023;
 if(exp==31) { return sirBitCast<float>(sign|(m?0x7fc00000u:0x7f800000u)); }
 if(exp==0) { const float f=std::ldexp(float(m),-24); return sign?-f:f; }
 return sirBitCast<float>(sign|((exp+112)<<23)|(m<<13));
}
SIR_FORCEINLINE void sirPackHalfStream(SIRHalf* out,const float* in,uint32_t count) noexcept { for(uint32_t i=0;i<count;++i) { out[i]=sirFloatToHalf(in[i]); } }
SIR_FORCEINLINE void sirUnpackHalfStream(float* out,const SIRHalf* in,uint32_t count) noexcept { for(uint32_t i=0;i<count;++i) { out[i]=sirHalfToFloat(in[i]); } }
SIR_FORCEINLINE uint32_t sirPackHalf2(const SIRVec2& a) noexcept { return uint32_t(sirFloatToHalf(a.x).bits)|(uint32_t(sirFloatToHalf(a.y).bits)<<16); }
SIR_FORCEINLINE SIRVec2 sirUnpackHalf2(uint32_t x) noexcept { return SIRVec2(sirHalfToFloat({uint16_t(x)}),sirHalfToFloat({uint16_t(x>>16)})); }
SIR_FORCEINLINE uint64_t sirPackHalf4(const SIRVec4& a) noexcept { return uint64_t(sirPackHalf2(SIRVec2(a.x,a.y)))|(uint64_t(sirPackHalf2(SIRVec2(a.z,a.w)))<<32); }
SIR_FORCEINLINE SIRVec4 sirUnpackHalf4(uint64_t x) noexcept { const SIRVec2 a=sirUnpackHalf2(uint32_t(x)),b=sirUnpackHalf2(uint32_t(x>>32));return SIRVec4(a.x,a.y,b.x,b.y); }
// Normalized formats use nearest-even, saturate, and map NaN to zero.
SIR_FORCEINLINE uint32_t sirPackUNorm(float v,uint32_t bits) noexcept { if(!bits || bits>32 || std::isnan(v)) { return 0; } const uint32_t max=maskBits<uint32_t>(bits); return uint32_t(roundPackedEven(double(sirSaturate(v))*double(max))); }
SIR_FORCEINLINE float sirUnpackUNorm(uint32_t v,uint32_t bits) noexcept { if(!bits || bits>32) { return 0; } const uint32_t mask=maskBits<uint32_t>(bits); return float(double(v&mask)/double(mask)); }
SIR_FORCEINLINE uint32_t sirPackSNorm(float v,uint32_t bits) noexcept { if(bits<2 || bits>32 || std::isnan(v)) { return 0; } const uint32_t mask=maskBits<uint32_t>(bits); const int32_t max=int32_t(mask>>1); return uint32_t(int32_t(roundPackedEven(double(sirClamp(v,-1.0f,1.0f))*double(max))))&mask; }
SIR_FORCEINLINE int32_t sirSignExtend(uint32_t v,uint32_t bits) noexcept { return bits<=32?int32_t(signExtend(v,bits)):0; }
SIR_FORCEINLINE float sirUnpackSNorm(uint32_t v,uint32_t bits) noexcept { if(bits<2 || bits>32) { return 0; } return float(std::fmax(-1.0,double(sirSignExtend(v,bits))/double(maskBits<uint32_t>(bits-1)))); }
template<uint32_t Bits,typename V> uint64_t sirPackUNorm(const V& v) noexcept { static_assert(Bits==8||Bits==16,"normalized bits");uint64_t r=0;for(uint32_t i=0;i<v.size() && i<64/Bits;++i) { r|=uint64_t(sirPackUNorm(v[i],Bits))<<(i*Bits); } return r; }
template<uint32_t Bits,typename V> V sirUnpackUNorm(uint64_t v) noexcept { V r;for(uint32_t i=0;i<r.size() && i<64/Bits;++i) { r[i]=sirUnpackUNorm(uint32_t(v>>(i*Bits)),Bits); } return r; }
template<uint32_t Bits,typename V> uint64_t sirPackSNorm(const V& v) noexcept { static_assert(Bits==8||Bits==16,"normalized bits");uint64_t r=0;for(uint32_t i=0;i<v.size() && i<64/Bits;++i) { r|=uint64_t(sirPackSNorm(v[i],Bits))<<(i*Bits); } return r; }
template<uint32_t Bits,typename V> V sirUnpackSNorm(uint64_t v) noexcept { V r;for(uint32_t i=0;i<r.size() && i<64/Bits;++i) { r[i]=sirUnpackSNorm(uint32_t(v>>(i*Bits)),Bits); } return r; }
template<uint32_t Bits,typename V> uint64_t sirPackInteger(const V& v) noexcept { static_assert(Bits==8||Bits==16,"integer bits");uint64_t r=0;for(uint32_t i=0;i<v.size() && i<64/Bits;++i) { const int64_t a=v[i];const int64_t lo=std::is_signed<typename V::component_type>::value?-(int64_t(1)<<(Bits-1)):0;const int64_t hi=std::is_signed<typename V::component_type>::value?(int64_t(1)<<(Bits-1))-1:(int64_t(1)<<Bits)-1;r|=(uint64_t(sirClamp(a,lo,hi))&((1u<<Bits)-1u))<<(i*Bits); } return r; }
template<uint32_t Bits,typename V> V sirUnpackInteger(uint64_t v) noexcept { V r;for(uint32_t i=0;i<r.size() && i<64/Bits;++i) { const uint32_t x=uint32_t(v>>(i*Bits));if constexpr(std::is_signed<typename V::component_type>::value) { r[i]=static_cast<typename V::component_type>(sirSignExtend(x,Bits)); } else { r[i]=static_cast<typename V::component_type>(x&((1u<<Bits)-1)); } }return r; }
SIR_FORCEINLINE uint32_t sirPackUNorm1010102(const SIRVec4& a) noexcept { return sirPackUNorm(a.x,10)|(sirPackUNorm(a.y,10)<<10)|(sirPackUNorm(a.z,10)<<20)|(sirPackUNorm(a.w,2)<<30); }
SIR_FORCEINLINE SIRVec4 sirUnpackUNorm1010102(uint32_t v) noexcept { return SIRVec4(sirUnpackUNorm(v,10),sirUnpackUNorm(v>>10,10),sirUnpackUNorm(v>>20,10),sirUnpackUNorm(v>>30,2)); }
SIR_FORCEINLINE uint32_t sirPackSNorm1010102(const SIRVec4& a) noexcept { return sirPackSNorm(a.x,10)|(sirPackSNorm(a.y,10)<<10)|(sirPackSNorm(a.z,10)<<20)|(sirPackSNorm(a.w,2)<<30); }
SIR_FORCEINLINE SIRVec4 sirUnpackSNorm1010102(uint32_t v) noexcept { return SIRVec4(sirUnpackSNorm(v,10),sirUnpackSNorm(v>>10,10),sirUnpackSNorm(v>>20,10),sirUnpackSNorm(v>>30,2)); }
SIR_FORCEINLINE uint32_t sirPackUInt1010102(const SIRuVec4& a) noexcept { return sirMin(a.x,1023u)|(sirMin(a.y,1023u)<<10)|(sirMin(a.z,1023u)<<20)|(sirMin(a.w,3u)<<30); }
SIR_FORCEINLINE SIRuVec4 sirUnpackUInt1010102(uint32_t v) noexcept { return SIRuVec4(v&1023,(v>>10)&1023,(v>>20)&1023,v>>30); }
// Unsigned floating formats use exponent bias 15, 5 exponent bits, and 6/5 fraction bits.
SIR_FORCEINLINE uint32_t sirPackUFloat(float x,uint32_t frac) noexcept { const uint32_t b=sirBitCast<uint32_t>(x),exp=(b>>23)&255u,m=b&0x7fffffu;if(std::isnan(x)) { return (31u<<frac)|(1u<<(frac-1)); } if(x<=0) { return 0; } if(exp==255) { return 31u<<frac; }const int32_t e=int32_t(exp)-112;if(e>=31) { return 31u<<frac; }if(e<=0) { if(e<-int32_t(frac)) { return 0; }return sirRoundShiftEven(m|0x800000u,uint32_t(24-int32_t(frac)-e)); }return (uint32_t(e)<<frac)+sirRoundShiftEven(m,23-frac); }
SIR_FORCEINLINE float sirUnpackUFloat(uint32_t v,uint32_t frac) noexcept { const uint32_t m=v&((1u<<frac)-1),e=(v>>frac)&31;if(e==31) { return m?std::numeric_limits<float>::quiet_NaN():std::numeric_limits<float>::infinity(); }if(e==0) { return std::ldexp(float(m),-14-int(frac)); }return std::ldexp(float((1u<<frac)|m),int(e)-15-int(frac)); }
SIR_FORCEINLINE uint32_t sirPackR11G11B10(const SIRVec3& a) noexcept { return sirPackUFloat(a.x,6)|(sirPackUFloat(a.y,6)<<11)|(sirPackUFloat(a.z,5)<<22); }
SIR_FORCEINLINE SIRVec3 sirUnpackR11G11B10(uint32_t v) noexcept { return SIRVec3(sirUnpackUFloat(v,6),sirUnpackUFloat(v>>11,6),sirUnpackUFloat(v>>22,5)); }
SIR_FORCEINLINE uint32_t sirPackRGB9E5(const SIRVec3& a) noexcept { float c[3];for(uint32_t i=0;i<3;++i) { c[i]=std::isnan(a[i])?0:sirClamp(a[i],0.0f,65408.0f); }const float m=std::fmax(c[0],std::fmax(c[1],c[2]));if(m==0) { return 0; }int e=0;std::frexp(m,&e);e=sirClamp(e+15,0,31);float scale=std::ldexp(1.0f,24-e);if(sirRoundEven(m*scale)>511&&e<31) { ++e;scale*=0.5f; }return uint32_t(sirRoundEven(c[0]*scale))|(uint32_t(sirRoundEven(c[1]*scale))<<9)|(uint32_t(sirRoundEven(c[2]*scale))<<18)|(uint32_t(e)<<27); }
SIR_FORCEINLINE SIRVec3 sirUnpackRGB9E5(uint32_t v) noexcept { const float s=std::ldexp(1.0f,int(v>>27)-24);return SIRVec3(float(v&511)*s,float((v>>9)&511)*s,float((v>>18)&511)*s); }
SIR_FORCEINLINE uint16_t sirPackRGB565(const SIRVec3& v) noexcept { return uint16_t(sirPackUNorm(v.x,5)|(sirPackUNorm(v.y,6)<<5)|(sirPackUNorm(v.z,5)<<11)); }
SIR_FORCEINLINE SIRVec3 sirUnpackRGB565(uint16_t v) noexcept { return SIRVec3(sirUnpackUNorm(v,5),sirUnpackUNorm(v>>5,6),sirUnpackUNorm(v>>11,5)); }
SIR_FORCEINLINE uint16_t sirPackRGBA4444(const SIRVec4& v) noexcept { return uint16_t(sirPackUNorm(v.x,4)|(sirPackUNorm(v.y,4)<<4)|(sirPackUNorm(v.z,4)<<8)|(sirPackUNorm(v.w,4)<<12)); }
SIR_FORCEINLINE SIRVec4 sirUnpackRGBA4444(uint16_t v) noexcept { return SIRVec4(sirUnpackUNorm(v,4),sirUnpackUNorm(v>>4,4),sirUnpackUNorm(v>>8,4),sirUnpackUNorm(v>>12,4)); }
SIR_FORCEINLINE uint32_t sirPackRGBA8(const SIRVec4& a) noexcept { return uint32_t(sirPackUNorm<8>(a)); }
SIR_FORCEINLINE SIRVec4 sirUnpackRGBA8(uint32_t a) noexcept { return sirUnpackUNorm<8,SIRVec4>(a); }
SIR_FORCEINLINE uint32_t sirPackBGRA8(const SIRVec4& a) noexcept { return sirPackRGBA8(SIRVec4(a.z,a.y,a.x,a.w)); }
SIR_FORCEINLINE SIRVec4 sirUnpackBGRA8(uint32_t a) noexcept { const SIRVec4 v=sirUnpackRGBA8(a);return SIRVec4(v.z,v.y,v.x,v.w); }

#endif
