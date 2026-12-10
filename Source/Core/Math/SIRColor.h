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

#ifndef __SIR_COLOR_H__
#define __SIR_COLOR_H__

#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif
#include <Core/Math/SIRScalarMath.h>

struct SIRColor { float r=0,g=0,b=0,a=1; };
SIR_FORCEINLINE float sirLinearToSRGB(float x) noexcept { return x<=0.0031308f?12.92f*x:1.055f*std::pow(x,1.0f/2.4f)-0.055f; }
SIR_FORCEINLINE float sirSRGBToLinear(float x) noexcept { return x<=0.04045f?x/12.92f:std::pow((x+0.055f)/1.055f,2.4f); }
SIR_FORCEINLINE SIRColor sirLinearToSRGB(const SIRColor& c) noexcept { return {sirLinearToSRGB(c.r),sirLinearToSRGB(c.g),sirLinearToSRGB(c.b),c.a}; }
SIR_FORCEINLINE SIRColor sirSRGBToLinear(const SIRColor& c) noexcept { return {sirSRGBToLinear(c.r),sirSRGBToLinear(c.g),sirSRGBToLinear(c.b),c.a}; }
// Hue in turns [0,1), saturation and value in [0,1] for normalized RGB.
SIR_FORCEINLINE SIRColor sirRGBToHSV(const SIRColor& c) noexcept { const float hi=std::fmax(c.r,std::fmax(c.g,c.b)),lo=std::fmin(c.r,std::fmin(c.g,c.b)),d=hi-lo;float h=0;if(d>0) { h=(hi==c.r?(c.g-c.b)/d:hi==c.g?2+(c.b-c.r)/d:4+(c.r-c.g)/d)/6;h-=std::floor(h); }return {h,hi==0?0:d/hi,hi,c.a}; }
SIR_FORCEINLINE SIRColor sirHSVToRGB(const SIRColor& c) noexcept { if(!std::isfinite(c.r)) { const float n=std::numeric_limits<float>::quiet_NaN();return {n,n,n,c.a}; }const float h=(c.r-std::floor(c.r))*6;const float f=h-std::floor(h),p=c.b*(1-c.g),q=c.b*(1-c.g*f),t=c.b*(1-c.g*(1-f));switch(uint32_t(h)%6) { case 0:return {c.b,t,p,c.a};case 1:return {q,c.b,p,c.a};case 2:return {p,c.b,t,c.a};case 3:return {p,q,c.b,c.a};case 4:return {t,p,c.b,c.a};default:return {c.b,p,q,c.a}; } }
SIR_FORCEINLINE SIRColor sirAdjustSaturation(const SIRColor& c,float s) noexcept { const float y=0.2126f*c.r+0.7152f*c.g+0.0722f*c.b;return {y+(c.r-y)*s,y+(c.g-y)*s,y+(c.b-y)*s,c.a}; }
constexpr SIRColor sirModulate(const SIRColor& a,const SIRColor& b) noexcept { return {a.r*b.r,a.g*b.g,a.b*b.b,a.a*b.a}; }
constexpr SIRColor sirNegative(const SIRColor& c) noexcept { return {1-c.r,1-c.g,1-c.b,c.a}; }

#endif
