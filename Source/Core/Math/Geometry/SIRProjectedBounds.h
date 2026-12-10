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

#ifndef __SIR_PROJECTED_BOUNDS_H__
#define __SIR_PROJECTED_BOUNDS_H__
#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif
#include <Core/Math/Geometry/SIRAABB.h>
#include <Core/Math/Matrices/SIRProjection.h>
#include <limits>

enum class SIRProjectedBoundsStatus : uint8_t { Valid, Uncertain, Invalid };
struct SIRProjectedBounds
{
	SIRVec2 min,max;
	float fMinDepth,fMaxDepth;
};
// NDC output, depth normalized to [0,1]. A crossing of w=0 or the near
// clip plane is intentionally uncertain (the caller must retain visibility).
// Use both clip planes so this is also safe under reverse-Z.
SIR_FORCEINLINE SIRProjectedBoundsStatus projectBounds(const SIRAABB& rBounds,const SIRMatrix4x4& rMatrix,SIRClipDepth eDepth,SIRProjectedBounds& rOut) noexcept
{
	double szMin[3]={INFINITY,INFINITY,INFINITY};
	double szMax[3]={-INFINITY,-INFINITY,-INFINITY};
	for(uint32_t i=0;i<3;++i) {
		if(!std::isfinite(rBounds.min[i]) || !std::isfinite(rBounds.max[i]) || rBounds.min[i]>rBounds.max[i]) { return SIRProjectedBoundsStatus::Invalid; }
	}
	for(uint32_t iCorner=0;iCorner<8;++iCorner) {
		double szInput[4]={double((iCorner&1)?rBounds.max.x:rBounds.min.x),double((iCorner&2)?rBounds.max.y:rBounds.min.y),double((iCorner&4)?rBounds.max.z:rBounds.min.z),1};
		double szClip[4]{};
		double szError[4]{};
		for(uint32_t iCol=0;iCol<4;++iCol) {
			for(uint32_t iRow=0;iRow<4;++iRow) {
				const double fTerm=szInput[iRow]*rMatrix.m[iRow][iCol];
				szClip[iCol]+=fTerm;
				szError[iCol]+=std::fabs(fTerm);
			}
			if(!std::isfinite(szClip[iCol])) { return SIRProjectedBoundsStatus::Invalid; }
			szError[iCol]*=8*std::numeric_limits<float>::epsilon();
		}
		const double fW=szClip[3];
		const double fWLow=fW-szError[3];
		const double fWHigh=fW+szError[3];
		if(fWLow<=0) { return SIRProjectedBoundsStatus::Uncertain; }
		const double fZLow=szClip[2]-szError[2];
		const double fZHigh=szClip[2]+szError[2];
		if(fZHigh>fWLow || fZLow<(eDepth==SIRClipDepth::ZeroToOne?0:-fWLow)) { return SIRProjectedBoundsStatus::Uncertain; }
		for(uint32_t i=0;i<3;++i) {
			const double fLo=szClip[i]-szError[i];
			const double fHi=szClip[i]+szError[i];
			double fMin=fLo/(fLo<0?fWLow:fWHigh);
			double fMax=fHi/(fHi<0?fWHigh:fWLow);
			if(i==2 && eDepth==SIRClipDepth::NegativeOneToOne) { fMin=(fMin+1)*0.5; fMax=(fMax+1)*0.5; }
			szMin[i]=std::fmin(szMin[i],fMin);
			szMax[i]=std::fmax(szMax[i],fMax);
		}
	}
	float szLow[3],szHigh[3];
	for(uint32_t i=0;i<3;++i) {
		if(szMin[i]<-std::numeric_limits<float>::max() || szMax[i]>std::numeric_limits<float>::max()) { return SIRProjectedBoundsStatus::Uncertain; }
		szLow[i]=std::nextafter(float(szMin[i]),-INFINITY);
		szHigh[i]=std::nextafter(float(szMax[i]),INFINITY);
	}
	rOut={SIRVec2(szLow[0],szLow[1]),SIRVec2(szHigh[0],szHigh[1]),szLow[2],szHigh[2]};
	return SIRProjectedBoundsStatus::Valid;
}
#endif
