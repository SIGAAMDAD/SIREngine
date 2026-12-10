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

#ifndef __SIR_BVH_PAIRS_H__
#define __SIR_BVH_PAIRS_H__
#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif
#include <Core/Math/BVH/SIRBVHCursor.h>

struct SIRBVHQueryPair { uint32_t iA,iB; };
struct SIRBVHPairOutput { SIRMathRange<SIRBVHQueryPair> pairs; SIRBVHQueryScratch scratch; };
struct SIRBVHPairNode
{
	SIRBVHPageStackEntry entry;
	SIRAABB bounds;
	bool bHasBounds;
};
struct SIRBVHPairFrame
{
	SIRBVHPairNode a,b;
	uint8_t nNext,nMode,nWidthA,nWidthB;
};
constexpr uint32_t SIR_BVH_PAIR_DEPTH=129;
inline bool bvhSameView(const SIRBVHPagedView& a,const SIRBVHPagedView& b) noexcept
{
	return a.pages.pData==b.pages.pData && a.pages.nCount==b.pages.nCount && a.iRootPage==b.iRootPage;
}
inline SIRBVHStatus getBVHTraversalScratch(const SIRBVHPagedView& a,const SIRBVHPagedView& b,SIRBVHPackRequirements& rOut) noexcept
{
	rOut={};
	const uint64_t nPages=uint64_t(a.pages.nCount)+(bvhSameView(a,b)?0:b.pages.nCount);
	const uint64_t nBytes=sizeof(SIRBVHPairFrame)*SIR_BVH_PAIR_DEPTH+(nPages+7)/8;
	if(nPages>UINT32_MAX || nBytes>SIZE_MAX) { return SIRBVHStatus::Overflow; }
	rOut.nScratchBytes=size_t(nBytes);
	rOut.nScratchAlignment=alignof(SIRBVHPairFrame);
	return SIRBVHStatus::Success;
}
// Missing page IDs are directory-local for self queries, and concatenated
// directory IDs for distinct trees (B page + A directory count).
inline bool bvhPairRootValid(const SIRBVHPagedView& rView) noexcept
{
	if(!sirBVHRangeValid(rView.pages,rView.pages.nCount)) { return false; }
	return rView.iRootPage==UINT32_MAX?rView.pages.nCount==0:rView.iRootPage<rView.pages.nCount;
}
inline bool bvhPairSameNode(const SIRBVHPairNode& a,const SIRBVHPairNode& b) noexcept
{
	return a.entry.iPage==b.entry.iPage && a.entry.iRef==b.entry.iRef;
}
inline double bvhPairArea(const SIRAABB& rBox) noexcept
{
	const double fX=double(rBox.max.x)-rBox.min.x;
	const double fY=double(rBox.max.y)-rBox.min.y;
	const double fZ=double(rBox.max.z)-rBox.min.z;
	return fX*fY+fX*fZ+fY*fZ;
}
inline SIRBVHStatus bvhPairResolve(const SIRBVHPagedView& rView,SIRBVHPairNode& rNode,SIRBVHPageHeader& rHeader,SIRBVHPageView& rPage) noexcept
{
	const SIRBVHStatus eStatus=bvhCursorResolve(rView,rNode.entry,rHeader,rPage);
	if(eStatus==SIRBVHStatus::Success && !rNode.bHasBounds) {
		rNode.bounds=bvhGridBounds(rHeader);
		rNode.bHasBounds=true;
	}
	return eStatus;
}
inline bool bvhPairChild(const SIRBVHPagedView& rView,const SIRBVHPairNode& rNode,uint32_t iSlot,uint8_t nCategory,SIRBVHPairNode& rChild,bool& rValid) noexcept
{
	rValid=false;
	const SIRBVHPageView page=rView.pages.pData[rNode.entry.iPage];
	SIRBVHPageHeader header{};
	if(!readBVHPageHeader(page,header) || iSlot>=header.nWidth || rNode.entry.nDepth>=64) { return false; }
	const uint32_t iNode=bvhRefIndex(rNode.entry.iRef);
	uint16_t iRef;
	if(!decodeBVHChild(page.pBytes,header,iNode,iSlot,rChild.bounds,iRef)) { return false; }
	if(iRef==SIR_BVH_Q_INVALID) { return true; }
	if(bvhRefType(iRef)==0 && iRef<=iNode) { return false; }
	if(!(bvhChildMask(page.pBytes,header,iNode,iSlot)&nCategory)) { return true; }
	rChild.entry={rNode.entry.iPage,iRef,uint8_t(rNode.entry.nDepth+1),0x3f};
	rChild.bHasBounds=true;
	rValid=true;
	return true;
}
inline SIRBVHStatus bvhEmitLeafPairs(const SIRBVHPairFrame& rFrame,const SIRBVHPageView& a,const SIRBVHPageView& b,const SIRBVHPageHeader& ah,const SIRBVHPageHeader& bh,bool bSelf,uint8_t nCategory,SIRMathRange<SIRBVHQueryPair> output,SIRBVHPagedQueryResult& rOut) noexcept
{
	const bool bDiagonal=bSelf && bvhPairSameNode(rFrame.a,rFrame.b);
	for(uint32_t i=0;i<bvhLeafCount(rFrame.a.entry.iRef);++i) {
		const uint32_t iOrdinalA=bvhLeafStart(rFrame.a.entry.iRef)+i;
		if(!(bvhLeafMask(a.pBytes,ah,iOrdinalA)&nCategory)) { continue; }
		uint32_t iA;
		if(!bvhPrimitiveID(a.pBytes,ah,iOrdinalA,iA)) { return SIRBVHStatus::InvalidTree; }
		for(uint32_t j=bDiagonal?i+1:0;j<bvhLeafCount(rFrame.b.entry.iRef);++j) {
			const uint32_t iOrdinalB=bvhLeafStart(rFrame.b.entry.iRef)+j;
			if(!(bvhLeafMask(b.pBytes,bh,iOrdinalB)&nCategory)) { continue; }
			uint32_t iB;
			if(!bvhPrimitiveID(b.pBytes,bh,iOrdinalB,iB)) { return SIRBVHStatus::InvalidTree; }
			if(bSelf && iA==iB) { continue; }
			if(rOut.nRequired==UINT32_MAX) { return SIRBVHStatus::Overflow; }
			if(rOut.nWritten<output.nCount) {
				output.pData[rOut.nWritten++]=bSelf && iA>iB?SIRBVHQueryPair{iB,iA}:SIRBVHQueryPair{iA,iB};
			}
			++rOut.nRequired;
		}
	}
	return SIRBVHStatus::Success;
}
inline SIRBVHStatus bvhPreparePair(SIRBVHPairFrame& rFrame,const SIRBVHPagedView& a,const SIRBVHPagedView& b,const SIRBVHQueryOptions& rOptions,bool bSelf,uint8_t* pSeen,SIRBVHPairOutput output,SIRBVHPagedQueryResult& rOut) noexcept
{
	if(rFrame.a.bHasBounds && rFrame.b.bHasBounds && !sirIntersects(rFrame.a.bounds,rFrame.b.bounds)) { rFrame.nMode=4; return SIRBVHStatus::Success; }
	SIRBVHPageHeader ah{},bh{};
	SIRBVHPageView ap{},bp{};
	const SIRBVHStatus ea=bvhPairResolve(a,rFrame.a,ah,ap);
	const SIRBVHStatus eb=bvhPairResolve(b,rFrame.b,bh,bp);
	if(ea!=SIRBVHStatus::Success && ea!=SIRBVHStatus::Incomplete) { return ea; }
	if(eb!=SIRBVHStatus::Success && eb!=SIRBVHStatus::Incomplete) { return eb; }
	if(ea==SIRBVHStatus::Incomplete || eb==SIRBVHStatus::Incomplete) {
		if(ea==SIRBVHStatus::Incomplete) { bvhRecordMissing(pSeen,rFrame.a.entry.iPage,rOut,output.scratch.missingPages); }
		if(eb==SIRBVHStatus::Incomplete) { bvhRecordMissing(pSeen,rFrame.b.entry.iPage+(bSelf?0:a.pages.nCount),rOut,output.scratch.missingPages); }
		rFrame.nMode=4;
		return SIRBVHStatus::Success;
	}
	if(!(ah.nRootMask&rOptions.nCategoryMask) || !(bh.nRootMask&rOptions.nCategoryMask) || !sirIntersects(rFrame.a.bounds,rFrame.b.bounds)) { rFrame.nMode=4; return SIRBVHStatus::Success; }
	const bool bInternalA=bvhRefType(rFrame.a.entry.iRef)==0;
	const bool bInternalB=bvhRefType(rFrame.b.entry.iRef)==0;
	if(!bInternalA && !bInternalB) {
		rFrame.nMode=4;
		return bvhEmitLeafPairs(rFrame,ap,bp,ah,bh,bSelf,rOptions.nCategoryMask,output.pairs,rOut);
	}
	rFrame.nWidthA=ah.nWidth;
	rFrame.nWidthB=bh.nWidth;
	if(bSelf && bvhPairSameNode(rFrame.a,rFrame.b)) { rFrame.nMode=3; }
	else if(bInternalA && (!bInternalB || bvhPairArea(rFrame.a.bounds)>=bvhPairArea(rFrame.b.bounds))) { rFrame.nMode=1; }
	else { rFrame.nMode=2; }
	return SIRBVHStatus::Success;
}
inline bool bvhNextPair(SIRBVHPairFrame& rFrame,const SIRBVHPagedView& a,const SIRBVHPagedView& b,uint8_t nCategory,SIRBVHPairFrame& rChild,bool& rDone) noexcept
{
	rDone=false;
	const uint32_t nCount=rFrame.nMode==1?rFrame.nWidthA:rFrame.nMode==2?rFrame.nWidthB:uint32_t(rFrame.nWidthA)*rFrame.nWidthB;
	while(rFrame.nNext<nCount) {
		const uint32_t i=rFrame.nNext++;
		rChild={rFrame.a,rFrame.b,0,0,0,0};
		if(rFrame.nMode==3 && i/rFrame.nWidthB>i%rFrame.nWidthB) { continue; }
		bool bValid=true;
		if(rFrame.nMode!=2) {
			if(!bvhPairChild(a,rFrame.a,rFrame.nMode==3?i/rFrame.nWidthB:i,nCategory,rChild.a,bValid)) { return false; }
			if(!bValid) { continue; }
		}
		if(rFrame.nMode!=1) {
			if(!bvhPairChild(b,rFrame.b,rFrame.nMode==3?i%rFrame.nWidthB:i,nCategory,rChild.b,bValid)) { return false; }
			if(!bValid) { continue; }
		}
		return true;
	}
	rDone=true;
	return true;
}
inline SIRBVHPagedQueryResult queryBVHPairs(const SIRBVHPagedView& a,const SIRBVHPagedView& b,const SIRBVHQueryOptions& rOptions,SIRBVHPairOutput output) noexcept
{
	SIRBVHPagedQueryResult result{SIRBVHStatus::Success,0,0,0,0};
	if(!bvhPairRootValid(a) || !bvhPairRootValid(b) || !sirBVHRangeValid(output.pairs,output.pairs.nCount)) { result.eStatus=SIRBVHStatus::InvalidInput; return result; }
	if(!sirBVHRangeValid(output.scratch.missingPages,output.scratch.missingPages.nCount)) { result.eStatus=SIRBVHStatus::InvalidInput; return result; }
	if(a.iRootPage==UINT32_MAX || b.iRootPage==UINT32_MAX || !rOptions.nCategoryMask) { return result; }
	const bool bSelf=bvhSameView(a,b);
	SIRBVHPackRequirements req{};
	result.eStatus=getBVHTraversalScratch(a,b,req);
	if(result.eStatus!=SIRBVHStatus::Success) { return result; }
	if(!output.scratch.traversal.pData || output.scratch.traversal.nBytes<req.nScratchBytes || uintptr_t(output.scratch.traversal.pData)%req.nScratchAlignment) { result.eStatus=SIRBVHStatus::InsufficientScratch; return result; }
	SIRBVHPairFrame* pFrames=static_cast<SIRBVHPairFrame*>(output.scratch.traversal.pData);
	uint8_t* pSeen=reinterpret_cast<uint8_t*>(pFrames+SIR_BVH_PAIR_DEPTH);
	std::memset(pSeen,0,(uint64_t(a.pages.nCount)+(bSelf?0:b.pages.nCount)+7)/8);
	::new(pFrames) SIRBVHPairFrame{{{a.iRootPage,SIR_BVH_Q_INVALID,0,0x3f},{},false},{{b.iRootPage,SIR_BVH_Q_INVALID,0,0x3f},{},false},0,0,0,0};
	uint32_t nFrames=1;
	while(nFrames) {
		SIRBVHPairFrame& frame=pFrames[nFrames-1];
		if(!frame.nMode) {
			result.eStatus=bvhPreparePair(frame,a,b,rOptions,bSelf,pSeen,output,result);
			if(result.eStatus!=SIRBVHStatus::Success) { return result; }
		}
		if(frame.nMode==4) { --nFrames; continue; }
		SIRBVHPairFrame child{};
		bool bDone;
		if(!bvhNextPair(frame,a,b,rOptions.nCategoryMask,child,bDone)) { result.eStatus=SIRBVHStatus::InvalidTree; return result; }
		if(bDone) { --nFrames; continue; }
		if(nFrames==SIR_BVH_PAIR_DEPTH) { result.eStatus=SIRBVHStatus::DepthLimit; return result; }
		::new(pFrames+nFrames++) SIRBVHPairFrame(child);
	}
	if(result.nMissingRequired) { result.eStatus=SIRBVHStatus::Incomplete; }
	else if(result.nRequired>result.nWritten) { result.eStatus=SIRBVHStatus::OutputTooSmall; }
	return result;
}
#endif
