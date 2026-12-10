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

#ifndef __SIR_INTERPOLATION_H__
#define __SIR_INTERPOLATION_H__

#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif
#include <Core/Math/Vectors/SIRVectorMath.h>

template<typename T,typename W> constexpr T sirLerp(const T& a,const T& b,const W& t) noexcept { return a+(b-a)*t; }
template<typename T,typename W> constexpr T sirBarycentric(const T& a,const T& b,const T& c,const W& u,const W& v) noexcept { return a+(b-a)*u+(c-a)*v; }
template<typename T,typename W> constexpr T sirHermite(const T& a,const T& ta,const T& b,const T& tb,const W& t) noexcept { const W t2=t*t;const W t3=t2*t;return a*(t3*2-t2*3+1)+ta*(t3-t2*2+t)+b*(t2*3-t3*2)+tb*(t3-t2); }
template<typename T,typename W> constexpr T sirCatmullRom(const T& a,const T& b,const T& c,const T& d,const W& t) noexcept { return sirHermite(b,(c-a)*0.5f,c,(d-b)*0.5f,t); }

#endif
