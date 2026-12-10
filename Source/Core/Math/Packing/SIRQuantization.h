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

#ifndef __SIR_QUANTIZATION_H__
#define __SIR_QUANTIZATION_H__

#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif

#include <Core/Math/Packing/SIRPackedVec.h>
// Decode using the same arithmetic as the quantizer. A caller using FP32 or
// GPU arithmetic must additionally verify containment in that arithmetic.
SIR_FORCEINLINE double decodeQuantized(uint32_t nCode,double fOrigin,double fScale) noexcept
{
	return fOrigin+double(nCode)*fScale;
}
SIR_FORCEINLINE SIRPackStatus quantizeBound(double fValue,double fOrigin,double fScale,uint32_t nBits,uint32_t& rOut,bool bUpper) noexcept
{
	if (!std::isfinite(fValue) || !std::isfinite(fOrigin) || !std::isfinite(fScale)) { return SIRPackStatus::InvalidArgument; }
	if (!(fScale>0) || nBits==0 || nBits>32) { return SIRPackStatus::InvalidArgument; }
	const uint32_t nMax=maskBits<uint32_t>(nBits);
	if (fValue<fOrigin || fValue>decodeQuantized(nMax,fOrigin,fScale)) { return SIRPackStatus::OutOfRange; }
	// Binary search the actual decoded values, rather than trusting rounded division.
	uint32_t lo=0;
	uint32_t hi=nMax;
	while (lo<hi) {
		const uint32_t mid=lo+uint32_t((uint64_t(hi)-lo+uint32_t(!bUpper))/2);
		const double fDecoded=decodeQuantized(mid,fOrigin,fScale);
		if (bUpper) {
			if (fDecoded>=fValue) { hi=mid; }
			else { lo=mid+1; }
		} else {
			if (fDecoded<=fValue) { lo=mid; }
			else { hi=mid-1; }
		}
	}
	if (!std::isfinite(decodeQuantized(lo,fOrigin,fScale))) { return SIRPackStatus::OutOfRange; }
	rOut=lo;
	return SIRPackStatus::Ok;
}
SIR_FORCEINLINE SIRPackStatus quantizeLower(double fValue,double fOrigin,double fScale,uint32_t nBits,uint32_t& rOut) noexcept
{
	return quantizeBound(fValue,fOrigin,fScale,nBits,rOut,false);
}
SIR_FORCEINLINE SIRPackStatus quantizeUpper(double fValue,double fOrigin,double fScale,uint32_t nBits,uint32_t& rOut) noexcept
{
	return quantizeBound(fValue,fOrigin,fScale,nBits,rOut,true);
}
SIR_FORCEINLINE SIRPackStatus quantizeNearest(double fValue,double fOrigin,double fScale,uint32_t nBits,uint32_t& rOut) noexcept
{
	uint32_t lo,hi;
	SIRPackStatus eStatus=quantizeLower(fValue,fOrigin,fScale,nBits,lo);
	if (eStatus!=SIRPackStatus::Ok) { return eStatus; }
	eStatus=quantizeUpper(fValue,fOrigin,fScale,nBits,hi);
	if (eStatus!=SIRPackStatus::Ok) { return eStatus; }
	const double a=fValue-decodeQuantized(lo,fOrigin,fScale);
	const double b=decodeQuantized(hi,fOrigin,fScale)-fValue;
	rOut=a<b || (a==b && !(lo&1)) ? lo : hi;
	return SIRPackStatus::Ok;
}
#endif
