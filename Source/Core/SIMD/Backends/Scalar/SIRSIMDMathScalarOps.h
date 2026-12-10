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

#ifndef __SIR_SIMDMATHSCALAROPS_H__
#define __SIR_SIMDMATHSCALAROPS_H__

#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif
#include <Core/SIMD/SIRSIMDMathKernels.h>
#include <cmath>
#include <limits>

SIR_FORCEINLINE double sirSIMDLower(float c,float e) noexcept { return double(c)-e; }
SIR_FORCEINLINE double sirSIMDUpper(float c,float e) noexcept { return double(c)+e; }
SIR_FORCEINLINE SIRBVHPacketMasks sirSIMDFrustumScalar(const SIRSIMDBoundsPacket& b,const float p[6][4],uint32_t planeMask,uint32_t valid,uint32_t n) noexcept { SIRBVHPacketMasks result{valid,valid};for(uint32_t i=0;i<n;++i) { const uint32_t bit=1u<<i;if(!(valid&bit)) { continue; }for(uint32_t j=0;j<6;++j) { if(!(planeMask&(1u<<j))) { continue; }const double s=double(p[j][0])*b.pCenterX[i]+double(p[j][1])*b.pCenterY[i]+double(p[j][2])*b.pCenterZ[i]+p[j][3];const double r=std::fabs(double(p[j][0]))*b.pExtentX[i]+std::fabs(double(p[j][1]))*b.pExtentY[i]+std::fabs(double(p[j][2]))*b.pExtentZ[i];const double margin=1e-14*(std::fabs(double(p[j][0])*b.pCenterX[i])+std::fabs(double(p[j][1])*b.pCenterY[i])+std::fabs(double(p[j][2])*b.pCenterZ[i])+std::fabs(p[j][3])+r);if(s+r<-margin) { result.nCandidates&=~bit;result.nFullyInside&=~bit;break; }if(s-r<margin) { result.nFullyInside&=~bit; } } }return result; }
SIR_FORCEINLINE uint32_t sirSIMDAABBScalar(const SIRSIMDBoundsPacket& b,const SIRSIMDBoxQuery& q,uint32_t valid,uint32_t n) noexcept { uint32_t result=0;const float* c[3]={b.pCenterX,b.pCenterY,b.pCenterZ};const float* e[3]={b.pExtentX,b.pExtentY,b.pExtentZ};for(uint32_t i=0;i<n;++i) { if(!(valid&(1u<<i))) { continue; }bool hit=true;for(uint32_t j=0;j<3;++j) { if(sirSIMDUpper(c[j][i],e[j][i])<q.szMin[j]||sirSIMDLower(c[j][i],e[j][i])>q.szMax[j]) { hit=false;break; } }if(hit) { result|=1u<<i; } }return result; }
SIR_FORCEINLINE uint32_t sirSIMDSphereScalar(const SIRSIMDBoundsPacket& b,const SIRSIMDSphereQuery& q,uint32_t valid,uint32_t n) noexcept { uint32_t result=0;const float* c[3]={b.pCenterX,b.pCenterY,b.pCenterZ};const float* e[3]={b.pExtentX,b.pExtentY,b.pExtentZ};for(uint32_t i=0;i<n;++i) { if(!(valid&(1u<<i))) { continue; }double d2=0;for(uint32_t j=0;j<3;++j) { const double d=std::fmax(0.0,std::fabs(double(q.szCenter[j])-c[j][i])-e[j][i]);d2+=d*d; }if(d2<=double(q.fRadius)*q.fRadius) { result|=1u<<i; } }return result; }
SIR_FORCEINLINE SIRBVHRayPacketResult sirSIMDRayScalar(const SIRSIMDBoundsPacket& b,const SIRSIMDRayQuery& q,uint32_t valid,uint32_t n) noexcept { SIRBVHRayPacketResult result{};const float* c[3]={b.pCenterX,b.pCenterY,b.pCenterZ};const float* e[3]={b.pExtentX,b.pExtentY,b.pExtentZ};for(uint32_t i=0;i<8;++i) { result.szEntry[i]=std::numeric_limits<float>::infinity(); }for(uint32_t i=0;i<n;++i) { if(!(valid&(1u<<i))) { continue; }double lo=q.fMin,hi=q.fMax;bool hit=true;for(uint32_t j=0;j<3;++j) { const double a=sirSIMDLower(c[j][i],e[j][i]),z=sirSIMDUpper(c[j][i],e[j][i]),o=q.szOrigin[j],d=q.szDirection[j];if(d==0) { if(o<a||o>z) { hit=false;break; }continue; }const double t1=(a-o)/d,t2=(z-o)/d;lo=std::fmax(lo,std::fmin(t1,t2));hi=std::fmin(hi,std::fmax(t1,t2));if(lo>hi) { hit=false;break; } }if(hit) { result.nCandidates|=1u<<i;result.szEntry[i]=float(lo); } }return result; }
SIR_FORCEINLINE void sirSIMDDot3Scalar(float* o,const SIRSIMDConstVec3Stream& a,const SIRSIMDConstVec3Stream& b,uint32_t n) noexcept { for(uint32_t i=0;i<n;++i) { o[i]=(a.pX[i]*b.pX[i]+a.pY[i]*b.pY[i])+a.pZ[i]*b.pZ[i]; } }
SIR_FORCEINLINE void sirSIMDCross3Scalar(const SIRSIMDVec3Stream& o,const SIRSIMDConstVec3Stream& a,const SIRSIMDConstVec3Stream& b,uint32_t n) noexcept { for(uint32_t i=0;i<n;++i) { const float x=a.pY[i]*b.pZ[i]-a.pZ[i]*b.pY[i],y=a.pZ[i]*b.pX[i]-a.pX[i]*b.pZ[i],z=a.pX[i]*b.pY[i]-a.pY[i]*b.pX[i];o.pX[i]=x;o.pY[i]=y;o.pZ[i]=z; } }
SIR_FORCEINLINE void sirSIMDTransform3Scalar(const SIRSIMDVec3Stream& o,const SIRSIMDConstVec3Stream& a,const float m[3][4],uint32_t n) noexcept { for(uint32_t i=0;i<n;++i) { const float x=a.pX[i],y=a.pY[i],z=a.pZ[i];o.pX[i]=((x*m[0][0]+y*m[0][1])+z*m[0][2])+m[0][3];o.pY[i]=((x*m[1][0]+y*m[1][1])+z*m[1][2])+m[1][3];o.pZ[i]=((x*m[2][0]+y*m[2][1])+z*m[2][2])+m[2][3]; } }
SIR_FORCEINLINE void sirSIMDScalar_sqrt(float* out,const float* pA,uint32_t n) noexcept { for(uint32_t i=0;i<n;++i) { const float a=pA[i];out[i]=std::sqrt(a); } }
SIR_FORCEINLINE void sirSIMDScalar_reciprocal(float* out,const float* pA,uint32_t n) noexcept { for(uint32_t i=0;i<n;++i) { const float a=pA[i];out[i]=1.0f/a; } }
SIR_FORCEINLINE void sirSIMDScalar_inverseSqrt(float* out,const float* pA,uint32_t n) noexcept { for(uint32_t i=0;i<n;++i) { const float a=pA[i];out[i]=1.0f/std::sqrt(a); } }
SIR_FORCEINLINE void sirSIMDScalar_abs(float* out,const float* pA,uint32_t n) noexcept { for(uint32_t i=0;i<n;++i) { const float a=pA[i];out[i]=std::fabs(a); } }
SIR_FORCEINLINE void sirSIMDScalar_negate(float* out,const float* pA,uint32_t n) noexcept { for(uint32_t i=0;i<n;++i) { const float a=pA[i];out[i]=-a; } }
SIR_FORCEINLINE void sirSIMDScalar_floor(float* out,const float* pA,uint32_t n) noexcept { for(uint32_t i=0;i<n;++i) { const float a=pA[i];out[i]=std::floor(a); } }
SIR_FORCEINLINE void sirSIMDScalar_ceil(float* out,const float* pA,uint32_t n) noexcept { for(uint32_t i=0;i<n;++i) { const float a=pA[i];out[i]=std::ceil(a); } }
SIR_FORCEINLINE void sirSIMDScalar_trunc(float* out,const float* pA,uint32_t n) noexcept { for(uint32_t i=0;i<n;++i) { const float a=pA[i];out[i]=std::trunc(a); } }
SIR_FORCEINLINE void sirSIMDScalar_round(float* out,const float* pA,uint32_t n) noexcept { for(uint32_t i=0;i<n;++i) { const float a=pA[i];out[i]=std::round(a); } }
SIR_FORCEINLINE void sirSIMDScalar_sin(float* out,const float* pA,uint32_t n) noexcept { for(uint32_t i=0;i<n;++i) { const float a=pA[i];out[i]=std::sin(a); } }
SIR_FORCEINLINE void sirSIMDScalar_cos(float* out,const float* pA,uint32_t n) noexcept { for(uint32_t i=0;i<n;++i) { const float a=pA[i];out[i]=std::cos(a); } }
SIR_FORCEINLINE void sirSIMDScalar_tan(float* out,const float* pA,uint32_t n) noexcept { for(uint32_t i=0;i<n;++i) { const float a=pA[i];out[i]=std::tan(a); } }
SIR_FORCEINLINE void sirSIMDScalar_asin(float* out,const float* pA,uint32_t n) noexcept { for(uint32_t i=0;i<n;++i) { const float a=pA[i];out[i]=std::asin(a); } }
SIR_FORCEINLINE void sirSIMDScalar_acos(float* out,const float* pA,uint32_t n) noexcept { for(uint32_t i=0;i<n;++i) { const float a=pA[i];out[i]=std::acos(a); } }
SIR_FORCEINLINE void sirSIMDScalar_atan(float* out,const float* pA,uint32_t n) noexcept { for(uint32_t i=0;i<n;++i) { const float a=pA[i];out[i]=std::atan(a); } }
SIR_FORCEINLINE void sirSIMDScalar_sinh(float* out,const float* pA,uint32_t n) noexcept { for(uint32_t i=0;i<n;++i) { const float a=pA[i];out[i]=std::sinh(a); } }
SIR_FORCEINLINE void sirSIMDScalar_cosh(float* out,const float* pA,uint32_t n) noexcept { for(uint32_t i=0;i<n;++i) { const float a=pA[i];out[i]=std::cosh(a); } }
SIR_FORCEINLINE void sirSIMDScalar_tanh(float* out,const float* pA,uint32_t n) noexcept { for(uint32_t i=0;i<n;++i) { const float a=pA[i];out[i]=std::tanh(a); } }
SIR_FORCEINLINE void sirSIMDScalar_exp(float* out,const float* pA,uint32_t n) noexcept { for(uint32_t i=0;i<n;++i) { const float a=pA[i];out[i]=std::exp(a); } }
SIR_FORCEINLINE void sirSIMDScalar_exp2(float* out,const float* pA,uint32_t n) noexcept { for(uint32_t i=0;i<n;++i) { const float a=pA[i];out[i]=std::exp2(a); } }
SIR_FORCEINLINE void sirSIMDScalar_exp10(float* out,const float* pA,uint32_t n) noexcept { for(uint32_t i=0;i<n;++i) { const float a=pA[i];out[i]=std::pow(10.0f,a); } }
SIR_FORCEINLINE void sirSIMDScalar_log(float* out,const float* pA,uint32_t n) noexcept { for(uint32_t i=0;i<n;++i) { const float a=pA[i];out[i]=std::log(a); } }
SIR_FORCEINLINE void sirSIMDScalar_log2(float* out,const float* pA,uint32_t n) noexcept { for(uint32_t i=0;i<n;++i) { const float a=pA[i];out[i]=std::log2(a); } }
SIR_FORCEINLINE void sirSIMDScalar_log10(float* out,const float* pA,uint32_t n) noexcept { for(uint32_t i=0;i<n;++i) { const float a=pA[i];out[i]=std::log10(a); } }
SIR_FORCEINLINE void sirSIMDScalar_add(float* out,const float* pA,const float* pB,uint32_t n) noexcept { for(uint32_t i=0;i<n;++i) { const float a=pA[i];const float b=pB[i];out[i]=a+b; } }
SIR_FORCEINLINE void sirSIMDScalar_subtract(float* out,const float* pA,const float* pB,uint32_t n) noexcept { for(uint32_t i=0;i<n;++i) { const float a=pA[i];const float b=pB[i];out[i]=a-b; } }
SIR_FORCEINLINE void sirSIMDScalar_multiply(float* out,const float* pA,const float* pB,uint32_t n) noexcept { for(uint32_t i=0;i<n;++i) { const float a=pA[i];const float b=pB[i];out[i]=a*b; } }
SIR_FORCEINLINE void sirSIMDScalar_divide(float* out,const float* pA,const float* pB,uint32_t n) noexcept { for(uint32_t i=0;i<n;++i) { const float a=pA[i];const float b=pB[i];out[i]=a/b; } }
SIR_FORCEINLINE void sirSIMDScalar_min(float* out,const float* pA,const float* pB,uint32_t n) noexcept { for(uint32_t i=0;i<n;++i) { const float a=pA[i];const float b=pB[i];out[i]=std::fmin(a,b); } }
SIR_FORCEINLINE void sirSIMDScalar_max(float* out,const float* pA,const float* pB,uint32_t n) noexcept { for(uint32_t i=0;i<n;++i) { const float a=pA[i];const float b=pB[i];out[i]=std::fmax(a,b); } }
SIR_FORCEINLINE void sirSIMDScalar_remainder(float* out,const float* pA,const float* pB,uint32_t n) noexcept { for(uint32_t i=0;i<n;++i) { const float a=pA[i];const float b=pB[i];out[i]=std::fmod(a,b); } }
SIR_FORCEINLINE void sirSIMDScalar_mod(float* out,const float* pA,const float* pB,uint32_t n) noexcept { for(uint32_t i=0;i<n;++i) { const float a=pA[i];const float b=pB[i];out[i]=a-b*std::floor(a/b); } }
SIR_FORCEINLINE void sirSIMDScalar_pow(float* out,const float* pA,const float* pB,uint32_t n) noexcept { for(uint32_t i=0;i<n;++i) { const float a=pA[i];const float b=pB[i];out[i]=std::pow(a,b); } }
SIR_FORCEINLINE void sirSIMDScalar_atan2(float* out,const float* pA,const float* pB,uint32_t n) noexcept { for(uint32_t i=0;i<n;++i) { const float a=pA[i];const float b=pB[i];out[i]=std::atan2(a,b); } }
SIR_FORCEINLINE void sirSIMDScalar_fma(float* out,const float* pA,const float* pB,const float* pC,uint32_t n) noexcept { for(uint32_t i=0;i<n;++i) { const float a=pA[i];const float b=pB[i];const float c=pC[i];out[i]=std::fma(a,b,c); } }
SIR_FORCEINLINE void sirSIMDScalar_lerp(float* out,const float* pA,const float* pB,const float* pC,uint32_t n) noexcept { for(uint32_t i=0;i<n;++i) { const float a=pA[i];const float b=pB[i];const float c=pC[i];out[i]=a+(b-a)*c; } }
SIR_FORCEINLINE void sirSIMDScalar_negativeMultiplySubtract(float* out,const float* pA,const float* pB,const float* pC,uint32_t n) noexcept { for(uint32_t i=0;i<n;++i) { const float a=pA[i];const float b=pB[i];const float c=pC[i];out[i]=std::fma(-a,b,c); } }

SIR_FORCEINLINE void sirSIMDNormalize3Lane(const SIRSIMDVec3Stream& o,const SIRSIMDConstVec3Stream& a,uint32_t i) noexcept
{
 const float x=a.pX[i],y=a.pY[i],z=a.pZ[i];
 const double d=(double(x)*x+double(y)*y)+double(z)*z;
 if(d==0) { o.pX[i]=o.pY[i]=o.pZ[i]=0;return; }
 if(!std::isfinite(d)) { o.pX[i]=o.pY[i]=o.pZ[i]=std::numeric_limits<float>::quiet_NaN();return; }
 const double length=std::sqrt(d);o.pX[i]=float(x/length);o.pY[i]=float(y/length);o.pZ[i]=float(z/length);
}
SIR_FORCEINLINE void sirSIMDNormalize3Scalar(const SIRSIMDVec3Stream& o,const SIRSIMDConstVec3Stream& a,uint32_t n) noexcept
{
 for(uint32_t i=0;i<n;++i) { sirSIMDNormalize3Lane(o,a,i); }
}
SIR_FORCEINLINE void sirSIMDDot4Lane(float* o,const SIRSIMDConstVec4Stream& a,const SIRSIMDConstVec4Stream& b,uint32_t i) noexcept
{
 o[i]=((a.szComponents[0][i]*b.szComponents[0][i]+a.szComponents[1][i]*b.szComponents[1][i])+a.szComponents[2][i]*b.szComponents[2][i])+a.szComponents[3][i]*b.szComponents[3][i];
}
SIR_FORCEINLINE void sirSIMDDot4Scalar(float* o,const SIRSIMDConstVec4Stream& a,const SIRSIMDConstVec4Stream& b,uint32_t n) noexcept
{
 for(uint32_t i=0;i<n;++i) { sirSIMDDot4Lane(o,a,b,i); }
}
SIR_FORCEINLINE void sirSIMDQuaternionMultiplyLane(const SIRSIMDVec4Stream& o,const SIRSIMDConstVec4Stream& a,const SIRSIMDConstVec4Stream& b,uint32_t i) noexcept
{
 const float ax=a.szComponents[0][i],ay=a.szComponents[1][i],az=a.szComponents[2][i],aw=a.szComponents[3][i];
 const float bx=b.szComponents[0][i],by=b.szComponents[1][i],bz=b.szComponents[2][i],bw=b.szComponents[3][i];
 o.szComponents[0][i]=aw*bx+ax*bw+ay*bz-az*by;
 o.szComponents[1][i]=aw*by-ax*bz+ay*bw+az*bx;
 o.szComponents[2][i]=aw*bz+ax*by-ay*bx+az*bw;
 o.szComponents[3][i]=aw*bw-ax*bx-ay*by-az*bz;
}
SIR_FORCEINLINE void sirSIMDQuaternionMultiplyScalar(const SIRSIMDVec4Stream& o,const SIRSIMDConstVec4Stream& a,const SIRSIMDConstVec4Stream& b,uint32_t n) noexcept
{
 for(uint32_t i=0;i<n;++i) { sirSIMDQuaternionMultiplyLane(o,a,b,i); }
}
SIR_FORCEINLINE void sirSIMDMatrixMultiply4Lane(const SIRSIMDMatrix4Stream& o,const SIRSIMDConstMatrix4Stream& a,const SIRSIMDConstMatrix4Stream& b,uint32_t i) noexcept
{
 for(uint32_t r=0;r<4;++r) { for(uint32_t c=0;c<4;++c) {
  float sum=a.szElements[r*4][i]*b.szElements[c][i];
  for(uint32_t k=1;k<4;++k) { sum+=a.szElements[r*4+k][i]*b.szElements[k*4+c][i]; }
  o.szElements[r*4+c][i]=sum;
 } }
}
SIR_FORCEINLINE void sirSIMDMatrixMultiply4Scalar(const SIRSIMDMatrix4Stream& o,const SIRSIMDConstMatrix4Stream& a,const SIRSIMDConstMatrix4Stream& b,uint32_t n) noexcept
{
 for(uint32_t i=0;i<n;++i) { sirSIMDMatrixMultiply4Lane(o,a,b,i); }
}
#endif
