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

#ifndef __SIR_BVHCURSOR_H__
#define __SIR_BVHCURSOR_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include <Core/Math/BVH/SIRBVHQuery.h>

// A resumable traversal stores one pending child mask per level rather than
// one full reference per sibling. The directory must be pinned and validated
// before traversal; malformed forward edges and depth are checked locally.
enum class SIRBVHVisitKind : uint8_t { Internal, Leaf, MissingPage, Done };
struct SIRBVHCursor { void* pState; size_t nBytes; };
struct SIRBVHVisit
{
	SIRBVHVisitKind eKind;
	uint32_t iPage,iNode;
	uint8_t nValidMask,nWidth,nRemainingPlanes,nLeafCount;
	SIRAABB szBounds[8];
	uint32_t szLeafIDs[4];
	uint8_t szCategoryMasks[8];
};
struct SIRBVHCursorFrame
{
	uint32_t iPage;
	uint16_t iNode;
	uint8_t nMask,nDepth;
	uint8_t szPlanes[8];
};
struct SIRBVHCursorState
{
	SIRBVHPagedView view;
	SIRBVHQueryOptions options;
	SIRBVHCursorFrame szFrames[64];
	SIRBVHPageStackEntry pending;
	uint32_t nFrames;
	uint8_t nValidMask;
	SIRBVHVisitKind ePending;
	bool bAwaiting,bRoot,bFailed;
};
static_assert(sizeof(SIRBVHCursorState)<=sizeof(SIRBVHPageStackEntry)*SIR_BVH_QUERY_STACK_CAPACITY,"ordinary query scratch also fits cursor");
inline SIRBVHStatus getBVHCursorScratch(const SIRBVHPagedView&,SIRBVHPackRequirements& rOut) noexcept
{
	rOut={};
	rOut.nScratchBytes=sizeof(SIRBVHCursorState);
	rOut.nScratchAlignment=alignof(SIRBVHCursorState);
	return SIRBVHStatus::Success;
}
inline SIRBVHStatus beginBVHTraversal(const SIRBVHPagedView& rView,const SIRBVHQueryOptions& rOptions,SIRMathScratch scratch,SIRBVHCursor& rOut) noexcept
{
	rOut={};
	if(!sirBVHRangeValid(rView.pages,rView.pages.nCount)) { return SIRBVHStatus::InvalidInput; }
	if(rView.iRootPage==UINT32_MAX) {
		if(rView.pages.nCount) { return SIRBVHStatus::InvalidTree; }
	} else if(rView.iRootPage>=rView.pages.nCount) { return SIRBVHStatus::InvalidTree; }
	if(!scratch.pData || scratch.nBytes<sizeof(SIRBVHCursorState) || uintptr_t(scratch.pData)%alignof(SIRBVHCursorState)) { return SIRBVHStatus::InsufficientScratch; }
	SIRBVHCursorState* pState=::new(scratch.pData) SIRBVHCursorState{};
	pState->view=rView;
	pState->options=rOptions;
	pState->bRoot=rView.iRootPage!=UINT32_MAX;
	rOut={pState,sizeof(SIRBVHCursorState)};
	return SIRBVHStatus::Success;
}
inline SIRBVHStatus bvhCursorPop(SIRBVHCursorState& rState,SIRBVHPageStackEntry& rEntry,SIRAABB& rBounds,bool& rHasBounds,bool& rDone) noexcept
{
	rDone=false;
	rHasBounds=false;
	if(rState.bRoot) {
		rState.bRoot=false;
		rEntry={rState.view.iRootPage,SIR_BVH_Q_INVALID,0,0x3f};
		return SIRBVHStatus::Success;
	}
	while(rState.nFrames) {
		SIRBVHCursorFrame& rFrame=rState.szFrames[rState.nFrames-1];
		if(!rFrame.nMask) { --rState.nFrames; continue; }
		uint32_t iSlot=0;
		while(!(rFrame.nMask&(1u<<iSlot))) { ++iSlot; }
		rFrame.nMask&=uint8_t(~(1u<<iSlot));
		const SIRBVHPageView page=rState.view.pages.pData[rFrame.iPage];
		SIRBVHPageHeader header{};
		if(!readBVHPageHeader(page,header)) { return SIRBVHStatus::InvalidTree; }
		uint16_t iRef;
		if(!decodeBVHChild(page.pBytes,header,rFrame.iNode,iSlot,rBounds,iRef)) { return SIRBVHStatus::InvalidTree; }
		if(iRef==SIR_BVH_Q_INVALID || (bvhRefType(iRef)==0 && iRef<=rFrame.iNode)) { return SIRBVHStatus::InvalidTree; }
		rEntry={rFrame.iPage,iRef,uint8_t(rFrame.nDepth+1),rFrame.szPlanes[iSlot]};
		rHasBounds=true;
		return SIRBVHStatus::Success;
	}
	rDone=true;
	return SIRBVHStatus::Success;
}
inline SIRBVHStatus bvhCursorResolve(const SIRBVHPagedView& rView,SIRBVHPageStackEntry& rEntry,SIRBVHPageHeader& rHeader,SIRBVHPageView& rPage) noexcept
{
	for(;;) {
		if(rEntry.iPage>=rView.pages.nCount || rEntry.nDepth>64) { return SIRBVHStatus::InvalidTree; }
		rPage=rView.pages.pData[rEntry.iPage];
		if(!rPage.pBytes) { return SIRBVHStatus::Incomplete; }
		if(!readBVHPageHeader(rPage,rHeader)) { return SIRBVHStatus::InvalidTree; }
		if(rEntry.iRef==SIR_BVH_Q_INVALID) { rEntry.iRef=rHeader.iRoot; }
		if(!bvhLocalRefValid(rHeader,rEntry.iRef)) { return SIRBVHStatus::InvalidTree; }
		if(bvhRefType(rEntry.iRef)!=1) { return SIRBVHStatus::Success; }
		const uint32_t iTarget=readBVHWord(rPage.pBytes+rHeader.iLinks+4*bvhRefIndex(rEntry.iRef),4);
		if(iTarget<=rEntry.iPage) { return SIRBVHStatus::InvalidTree; }
		rEntry.iPage=iTarget;
		rEntry.iRef=SIR_BVH_Q_INVALID;
	}
}
inline SIRBVHStatus bvhCursorVisitInternal(SIRBVHCursorState& rState,const SIRBVHPageStackEntry& rEntry,const SIRBVHPageHeader& rHeader,const SIRBVHPageView& rPage,SIRBVHVisit& rOut) noexcept
{
	rOut.eKind=SIRBVHVisitKind::Internal;
	rOut.iNode=bvhRefIndex(rEntry.iRef);
	rOut.nWidth=rHeader.nWidth;
	for(uint32_t i=0;i<rHeader.nWidth;++i) {
		uint16_t iRef;
		if(!decodeBVHChild(rPage.pBytes,rHeader,rOut.iNode,i,rOut.szBounds[i],iRef)) { return SIRBVHStatus::InvalidTree; }
		if(iRef==SIR_BVH_Q_INVALID) { continue; }
		if(bvhRefType(iRef)==0 && iRef<=rOut.iNode) { return SIRBVHStatus::InvalidTree; }
		rOut.szCategoryMasks[i]=bvhChildMask(rPage.pBytes,rHeader,rOut.iNode,i);
		if(rOut.szCategoryMasks[i]&rState.options.nCategoryMask) { rOut.nValidMask|=uint8_t(1u<<i); }
	}
	return SIRBVHStatus::Success;
}
inline SIRBVHStatus bvhCursorVisitLeaf(SIRBVHCursorState& rState,const SIRBVHPageStackEntry& rEntry,const SIRBVHPageHeader& rHeader,const SIRBVHPageView& rPage,const SIRAABB& rBounds,SIRBVHVisit& rOut) noexcept
{
	rOut.eKind=SIRBVHVisitKind::Leaf;
	rOut.nWidth=1;
	rOut.szBounds[0]=rBounds;
	for(uint32_t i=0;i<bvhLeafCount(rEntry.iRef);++i) {
		const uint32_t iOrdinal=bvhLeafStart(rEntry.iRef)+i;
		const uint8_t nMask=bvhLeafMask(rPage.pBytes,rHeader,iOrdinal);
		if(!(nMask&rState.options.nCategoryMask)) { continue; }
		if(!bvhPrimitiveID(rPage.pBytes,rHeader,iOrdinal,rOut.szLeafIDs[rOut.nLeafCount])) { return SIRBVHStatus::InvalidTree; }
		rOut.szCategoryMasks[0]|=nMask;
		++rOut.nLeafCount;
	}
	rOut.nValidMask=rOut.nLeafCount?1:0;
	return SIRBVHStatus::Success;
}
inline SIRBVHStatus nextBVHNode(SIRBVHCursor& rCursor,SIRBVHVisit& rOut) noexcept
{
	rOut={};
	rOut.eKind=SIRBVHVisitKind::Done;
	rOut.iNode=UINT32_MAX;
	if(!rCursor.pState || rCursor.nBytes<sizeof(SIRBVHCursorState)) { return SIRBVHStatus::InvalidInput; }
	SIRBVHCursorState& state=*static_cast<SIRBVHCursorState*>(rCursor.pState);
	if(state.bAwaiting || state.bFailed) { return SIRBVHStatus::InvalidInput; }
	for(;;) {
		SIRBVHPageStackEntry entry{};
		SIRAABB bounds{};
		bool bHasBounds,bDone;
		SIRBVHStatus eStatus=bvhCursorPop(state,entry,bounds,bHasBounds,bDone);
		if(eStatus!=SIRBVHStatus::Success) { state.bFailed=true; return eStatus; }
		if(bDone) { return SIRBVHStatus::Success; }
		SIRBVHPageHeader header{};
		SIRBVHPageView page{};
		eStatus=bvhCursorResolve(state.view,entry,header,page);
		rOut.iPage=entry.iPage;
		if(eStatus==SIRBVHStatus::Incomplete) { rOut.eKind=SIRBVHVisitKind::MissingPage; return eStatus; }
		if(eStatus!=SIRBVHStatus::Success) { state.bFailed=true; return eStatus; }
		if(!(header.nRootMask&state.options.nCategoryMask)) { continue; }
		rOut.nRemainingPlanes=entry.nPlanes;
		if(bvhRefType(entry.iRef)==0) { eStatus=bvhCursorVisitInternal(state,entry,header,page,rOut); }
		else { eStatus=bvhCursorVisitLeaf(state,entry,header,page,bHasBounds?bounds:bvhGridBounds(header),rOut); }
		if(eStatus!=SIRBVHStatus::Success) { state.bFailed=true; return eStatus; }
		state.pending=entry;
		state.ePending=rOut.eKind;
		state.nValidMask=rOut.nValidMask;
		state.bAwaiting=true;
		return SIRBVHStatus::Success;
	}
}
inline SIRBVHStatus acceptBVHChildren(SIRBVHCursor& rCursor,uint8_t nCandidateMask,const uint8_t (&szRemainingPlanes)[8]) noexcept
{
	if(!rCursor.pState || rCursor.nBytes<sizeof(SIRBVHCursorState)) { return SIRBVHStatus::InvalidInput; }
	SIRBVHCursorState& state=*static_cast<SIRBVHCursorState*>(rCursor.pState);
	if(!state.bAwaiting || state.bFailed || (nCandidateMask&~state.nValidMask)) { return SIRBVHStatus::InvalidInput; }
	for(uint32_t i=0;i<8;++i) {
		if((nCandidateMask&(1u<<i)) && (szRemainingPlanes[i]&~state.pending.nPlanes)) { return SIRBVHStatus::InvalidInput; }
	}
	if(state.ePending==SIRBVHVisitKind::Internal && nCandidateMask) {
		if(state.nFrames==64 || state.pending.nDepth==64) { state.bFailed=true; return SIRBVHStatus::DepthLimit; }
		SIRBVHCursorFrame& frame=state.szFrames[state.nFrames++];
		frame={state.pending.iPage,state.pending.iRef,nCandidateMask,state.pending.nDepth,{}};
		for(uint32_t i=0;i<8;++i) { frame.szPlanes[i]=szRemainingPlanes[i]; }
	}
	state.bAwaiting=false;
	return SIRBVHStatus::Success;
}

// The page directory and its resident page bytes must remain alive and unchanged
// during traversal. Scratch must remain alive and exclusive to this cursor.
class SIRBVHCursorSession final
{
public:
	explicit SIRBVHCursorSession( void ) noexcept = default;
	explicit SIRBVHCursorSession( const SIRBVHCursorSession& ) = delete;
	explicit SIRBVHCursorSession( SIRBVHCursorSession&& ) = delete;
	~SIRBVHCursorSession() noexcept = default;

	SIRBVHCursorSession& operator=( const SIRBVHCursorSession& ) = delete;
	SIRBVHCursorSession& operator=( SIRBVHCursorSession&& ) = delete;

	[[nodiscard]] static SIRBVHStatus getScratchRequirements( const SIRBVHPagedView& rView, SIRBVHPackRequirements& rOut ) noexcept;
	// Every begin replaces the current traversal. On failure the cursor is unbound.
	[[nodiscard]] SIRBVHStatus begin( const SIRBVHPagedView& rView, const SIRBVHQueryOptions& rOptions, SIRMathScratch scratch ) noexcept;
	[[nodiscard]] SIRBVHStatus next( SIRBVHVisit& rOut ) noexcept;

	// Acknowledge both Internal and Leaf visits before calling next again.
	[[nodiscard]] SIRBVHStatus acceptChildren( uint8_t nCandidateMask, const uint8_t ( &szRemainingPlanes )[8] ) noexcept;

private:
	SIRBVHCursor m_Cursor{};
};

#endif // __SIR_BVHCURSOR_H__
