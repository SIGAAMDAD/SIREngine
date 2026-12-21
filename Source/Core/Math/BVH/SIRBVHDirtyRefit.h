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

#ifndef __SIR_BVH_DIRTY_REFIT_H__
#define __SIR_BVH_DIRTY_REFIT_H__
#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif
#include <Core/Math/BVH/SIRBVHUpdate.h>
class SIRPagedBVH;

// Dynamic-only cache. Its exact bounds and reverse locations belong to the
// exclusive candidate, never the published read view. Static assets omit it.
struct SIRBVHRefitPageState
{
	SIRBVHUpdateBound root;
	uint32_t iNodeBase,iPrimitiveBase,iParentPage;
	uint16_t iParentNode;
	bool bDirty;
};
struct SIRBVHRefitNodeState
{
	SIRBVHUpdateBound bound;
	uint16_t iParent;
	bool bDirty;
};
struct SIRBVHRefitCacheRequirements
{
	uint32_t nPages,nNodes,nPrimitives,nStagingBytes;
};
struct SIRBVHRefitCache
{
	SIRMathRange<SIRBVHRefitPageState> pages;
	SIRMathRange<SIRBVHRefitNodeState> nodes;
	SIRMathRange<uint32_t> ordinalInputs;
	SIRMathRange<SIRBVHPrimitiveLocation> locations;
	SIRMathRange<uint32_t> inputIDs;
	const uint8_t* pBytes=nullptr;
	const SIRBVHPageView* pDirectory=nullptr;
	SIRBVHRefitCacheRequirements used{};
	bool bValid=false;
};
inline SIRBVHStatus getBVHRefitCacheRequirements(const SIRBVHPagedView& rView,SIRBVHRefitCacheRequirements& rOut) noexcept
{
	rOut={};
	SIRBVHUpdateInfo info{};
	const SIRBVHStatus eStatus=bvhUpdateInfo(rView,info);
	if(eStatus!=SIRBVHStatus::Success) { return eStatus; }
	uint64_t nNodes=0;
	for(uint32_t i=0;i<rView.pages.nCount;++i) {
		SIRBVHPageHeader header{};
		if(!readBVHPageHeader(rView.pages.pData[i],header)) { return SIRBVHStatus::InvalidTree; }
		nNodes+=header.nNodes;
	}
	if(nNodes>UINT32_MAX) { return SIRBVHStatus::Overflow; }
	rOut={rView.pages.nCount,uint32_t(nNodes),info.nPrimitives,info.nMaxBytes};
	return SIRBVHStatus::Success;
}
inline bool bvhRefitCacheCapacity(const SIRBVHRefitCache& rCache,const SIRBVHRefitCacheRequirements& rReq) noexcept
{
	return sirBVHRangeValid(rCache.pages,rReq.nPages) && sirBVHRangeValid(rCache.nodes,rReq.nNodes)
		&& sirBVHRangeValid(rCache.ordinalInputs,rReq.nPrimitives) && sirBVHRangeValid(rCache.locations,rReq.nPrimitives)
		&& sirBVHRangeValid(rCache.inputIDs,rReq.nPrimitives);
}
inline uint32_t bvhFindRefitInput(const SIRBVHUpdateID* pIDs,uint32_t nCount,uint32_t iID) noexcept
{
	uint32_t iLow=0,iHigh=nCount;
	while(iLow<iHigh) {
		const uint32_t iMid=iLow+(iHigh-iLow)/2;
		if(pIDs[iMid].id<iID) { iLow=iMid+1; }
		else { iHigh=iMid; }
	}
	return iLow<nCount && pIDs[iLow].id==iID?pIDs[iLow].index:UINT32_MAX;
}
inline bool bvhMapRefitLeaf(SIRBVHRefitCache& rCache,const SIRBVHPageView& rPage,const SIRBVHPageHeader& rHeader,const SIRBVHUpdateID* pIDs,uint32_t iPage,uint16_t iNode,uint8_t iSlot,uint16_t iRef) noexcept
{
	for(uint32_t i=0;i<bvhLeafCount(iRef);++i) {
		const uint32_t iOrdinal=bvhLeafStart(iRef)+i;
		uint32_t iID;
		if(!bvhPrimitiveID(rPage.pBytes,rHeader,iOrdinal,iID)) { return false; }
		const uint32_t iInput=bvhFindRefitInput(pIDs,rCache.used.nPrimitives,iID);
		if(iInput==UINT32_MAX) { return false; }
		rCache.ordinalInputs.pData[rCache.pages.pData[iPage].iPrimitiveBase+iOrdinal]=iInput;
		rCache.locations.pData[iInput]={iPage,iNode,iSlot,0};
	}
	return true;
}
inline SIRBVHUpdateBound bvhCachedRefitBound(const SIRBVHRefitCache& rCache,const SIRBVHInput& rInput,const SIRBVHPageHeader& rHeader,const uint8_t* pBytes,uint32_t iPage,uint16_t iRef) noexcept
{
	const SIRBVHRefitPageState& rPage=rCache.pages.pData[iPage];
	if(bvhRefType(iRef)==0) { return rCache.nodes.pData[rPage.iNodeBase+bvhRefIndex(iRef)].bound; }
	if(bvhRefType(iRef)==1) {
		const uint32_t iTarget=readBVHWord(pBytes+rHeader.iLinks+4*bvhRefIndex(iRef),4);
		return rCache.pages.pData[iTarget].root;
	}
	SIRBVHUpdateBound bound{};
	bool bFirst=true;
	for(uint32_t i=0;i<bvhLeafCount(iRef);++i) {
		const uint32_t iInput=rCache.ordinalInputs.pData[rPage.iPrimitiveBase+bvhLeafStart(iRef)+i];
		const uint8_t nMask=(rHeader.nFlags&1)?bvhInputMask(rInput,iInput):uint8_t(0xff);
		const SIRBVHUpdateBound primitive{rInput.bounds.pData[iInput],nMask,false};
		mergeBVHUpdateBound(bound,primitive,bFirst);
	}
	return bound;
}
inline bool bvhRecomputeCachedNode(SIRBVHRefitCache& rCache,const SIRBVHInput& rInput,const SIRBVHPageHeader& rHeader,const uint8_t* pBytes,uint32_t iPage,uint32_t iNode) noexcept
{
	SIRBVHUpdateBound bound{};
	bool bFirst=true;
	for(uint32_t i=0;i<rHeader.nWidth;++i) {
		SIRAABB box{};
		uint16_t iRef;
		if(!decodeBVHChild(pBytes,rHeader,iNode,i,box,iRef)) { return false; }
		if(iRef==SIR_BVH_Q_INVALID) { continue; }
		const SIRBVHUpdateBound child=bvhCachedRefitBound(rCache,rInput,rHeader,pBytes,iPage,iRef);
		mergeBVHUpdateBound(bound,child,bFirst);
	}
	rCache.nodes.pData[rCache.pages.pData[iPage].iNodeBase+iNode].bound=bound;
	return !bFirst;
}
// Initialize against the authoritative, unchanged input and validated tree.
// All arrays are caller-owned typed storage. Scratch is the full-refit scratch.
inline SIRBVHStatus initializeBVHRefitCache(const SIRBVHPagedStorage& rStorage,const SIRBVHInput& rInput,SIRMathScratch scratch,SIRBVHRefitCache& rCache) noexcept
{
	rCache.bValid=false;
	const SIRBVHPagedView view=getBVHPagedView(rStorage);
	SIRBVHStatus eStatus=getBVHRefitCacheRequirements(view,rCache.used);
	if(eStatus!=SIRBVHStatus::Success) { return eStatus; }
	if(!bvhRefitCacheCapacity(rCache,rCache.used)) { return SIRBVHStatus::InsufficientStorage; }
	eStatus=validateBVHPages(view,rInput,scratch);
	if(eStatus!=SIRBVHStatus::Success) { return eStatus; }
	SIRBVHUpdateID* pIDs=static_cast<SIRBVHUpdateID*>(scratch.pData);
	for(uint32_t i=0;i<rCache.used.nPrimitives;++i) {
		rCache.inputIDs.pData[i]=bvhInputID(rInput,i);
		::new(pIDs+i) SIRBVHUpdateID{rCache.inputIDs.pData[i],i,false};
	}
	if(rCache.used.nPrimitives) { std::sort(pIDs,pIDs+rCache.used.nPrimitives); }
	uint32_t iNodeBase=0,iPrimitiveBase=0;
	for(uint32_t i=0;i<rCache.used.nPages;++i) {
		SIRBVHPageHeader header{};
		if(!readBVHPageHeader(view.pages.pData[i],header)) { return SIRBVHStatus::InvalidTree; }
		rCache.pages.pData[i]={{},iNodeBase,iPrimitiveBase,UINT32_MAX,UINT16_MAX,false};
		for(uint32_t j=0;j<header.nNodes;++j) { rCache.nodes.pData[iNodeBase+j]={{},UINT16_MAX,false}; }
		iNodeBase+=header.nNodes;
		iPrimitiveBase+=header.nPrimitives;
	}
	for(uint32_t i=0;i<rCache.used.nPages;++i) {
		const SIRBVHPageView page=view.pages.pData[i];
		SIRBVHPageHeader header{};
		if(!readBVHPageHeader(page,header)) { return SIRBVHStatus::InvalidTree; }
		if(bvhRefType(header.iRoot)==2) {
			if(!bvhMapRefitLeaf(rCache,page,header,pIDs,i,UINT16_MAX,UINT8_MAX,header.iRoot)) { return SIRBVHStatus::InvalidTree; }
		}
		for(uint32_t j=0;j<header.nNodes;++j) {
			for(uint32_t k=0;k<header.nWidth;++k) {
				SIRAABB box{};
				uint16_t iRef;
				if(!decodeBVHChild(page.pBytes,header,j,k,box,iRef)) { return SIRBVHStatus::InvalidTree; }
				if(iRef==SIR_BVH_Q_INVALID) { continue; }
				if(bvhRefType(iRef)==0) { rCache.nodes.pData[rCache.pages.pData[i].iNodeBase+bvhRefIndex(iRef)].iParent=uint16_t(j); }
				else if(bvhRefType(iRef)==1) {
					const uint32_t iTarget=readBVHWord(page.pBytes+header.iLinks+4*bvhRefIndex(iRef),4);
					rCache.pages.pData[iTarget].iParentPage=i;
					rCache.pages.pData[iTarget].iParentNode=uint16_t(j);
				} else if(!bvhMapRefitLeaf(rCache,page,header,pIDs,i,uint16_t(j),uint8_t(k),iRef)) { return SIRBVHStatus::InvalidTree; }
			}
		}
	}
	for(uint32_t i=rCache.used.nPages;i>0;--i) {
		const SIRBVHPageView page=view.pages.pData[i-1];
		SIRBVHPageHeader header{};
		if(!readBVHPageHeader(page,header)) { return SIRBVHStatus::InvalidTree; }
		for(uint32_t j=header.nNodes;j>0;--j) {
			if(!bvhRecomputeCachedNode(rCache,rInput,header,page.pBytes,i-1,j-1)) { return SIRBVHStatus::InvalidTree; }
		}
		rCache.pages.pData[i-1].root=bvhCachedRefitBound(rCache,rInput,header,page.pBytes,i-1,header.iRoot);
	}
	rCache.pBytes=rStorage.bytes.pData;
	rCache.pDirectory=view.pages.pData;
	rCache.bValid=true;
	return SIRBVHStatus::Success;
}
inline void markBVHRefitAncestors(SIRBVHRefitCache& rCache,uint32_t iPage,uint16_t iNode) noexcept
{
	while(iPage!=UINT32_MAX) {
		SIRBVHRefitPageState& page=rCache.pages.pData[iPage];
		while(iNode!=UINT16_MAX) {
			SIRBVHRefitNodeState& node=rCache.nodes.pData[page.iNodeBase+iNode];
			if(node.bDirty) { return; }
			node.bDirty=true;
			iNode=node.iParent;
		}
		if(page.bDirty) { return; }
		page.bDirty=true;
		iNode=page.iParentNode;
		iPage=page.iParentPage;
	}
}
inline bool bvhEncodeCachedChild(uint8_t* pNode,const SIRBVHPageHeader& rHeader,uint32_t iSlot,const SIRBVHUpdateBound& rBound) noexcept
{
	const uint32_t nBytes=rHeader.nPrecision/8;
	for(uint32_t i=0;i<3;++i) {
		uint32_t nLow,nHigh;
		if(quantizeLower(rBound.box.min[i],rHeader.szOrigin[i],rHeader.szScale[i],rHeader.nPrecision,nLow)!=SIRPackStatus::Ok) { return false; }
		if(quantizeUpper(rBound.box.max[i],rHeader.szOrigin[i],rHeader.szScale[i],rHeader.nPrecision,nHigh)!=SIRPackStatus::Ok) { return false; }
		writeBVHWord(pNode+(2*i*rHeader.nWidth+iSlot)*nBytes,nBytes,nLow);
		writeBVHWord(pNode+((2*i+1)*rHeader.nWidth+iSlot)*nBytes,nBytes,nHigh);
	}
	return true;
}
inline bool bvhEncodeCachedPage(SIRBVHRefitCache& rCache,const SIRBVHInput& rInput,SIRBVHPageHeader header,const uint8_t* pOld,uint8_t* pNew,uint32_t iPage) noexcept
{
	const SIRBVHRefitPageState& page=rCache.pages.pData[iPage];
	const SIRBVHPageHeader oldHeader=header;
	if(!initBVHGrid(page.root.box,header)) { return false; }
	header.nRootMask=page.root.mask;
	const bool bReframe=std::memcmp(oldHeader.szOrigin,header.szOrigin,sizeof(header.szOrigin))!=0 || std::memcmp(oldHeader.szScale,header.szScale,sizeof(header.szScale))!=0;
	writeBVHPageHeader(pNew,header);
	for(uint32_t i=0;i<header.nNodes;++i) {
		if(!bReframe && !rCache.nodes.pData[page.iNodeBase+i].bDirty) { continue; }
		uint8_t* pNode=pNew+header.iNodes+i*bvhNodeBytes(header.nWidth,header.nPrecision);
		for(uint32_t j=0;j<header.nWidth;++j) {
			SIRAABB box{};
			uint16_t iRef;
			if(!decodeBVHChild(pOld,oldHeader,i,j,box,iRef)) { return false; }
			if(iRef==SIR_BVH_Q_INVALID) { continue; }
			const SIRBVHUpdateBound bound=bvhCachedRefitBound(rCache,rInput,header,pOld,iPage,iRef);
			if(!bvhEncodeCachedChild(pNode,header,j,bound)) { return false; }
			if(header.nFlags&1) { pNew[header.iMasks+i*header.nWidth+j]=bound.mask; }
		}
	}
	if(header.nFlags&1) {
		for(uint32_t i=0;i<header.nPrimitives;++i) {
			pNew[header.iMasks+header.nNodes*header.nWidth+i]=bvhInputMask(rInput,rCache.ordinalInputs.pData[page.iPrimitiveBase+i]);
		}
	}
	return true;
}
// The caller promises unchanged membership/order and that the dirty list
// includes every change. Failure invalidates the cache; discard the candidate.
// An empty dirty list is a no-op for this overload (unlike the full fallback).
inline SIRBVHStatus refitBVHPages(const SIRBVHDirtyInput& rDirty,SIRBVHPagedStorage& rCandidate,SIRMathScratch scratch,SIRBVHUpdateOutput& rOut,SIRBVHRefitCache& rCache) noexcept
{
	rOut.nWritten=0;
	rOut.nRequired=0;
	if(!rCache.bValid || rCache.pBytes!=rCandidate.bytes.pData || rCache.pDirectory!=rCandidate.pages.pData) { return SIRBVHStatus::InvalidInput; }
	if(rCandidate.nUsedPages!=rCache.used.nPages || !validBVHInput(rDirty.input) || rDirty.input.bounds.nCount!=rCache.used.nPrimitives) { return SIRBVHStatus::RebuildRequired; }
	if(!sirBVHRangeValid(rDirty.dirtyInputIndices,rDirty.dirtyInputIndices.nCount) || !sirBVHRangeValid(rOut.dirtyPages,rOut.dirtyPages.nCount)) { return SIRBVHStatus::InvalidInput; }
	if(!rDirty.dirtyInputIndices.nCount) { return SIRBVHStatus::Success; }
	if(!scratch.pData || scratch.nBytes<rCache.used.nStagingBytes) { return SIRBVHStatus::InsufficientScratch; }
	for(uint32_t i=0;i<rDirty.dirtyInputIndices.nCount;++i) {
		const uint32_t iInput=rDirty.dirtyInputIndices.pData[i];
		if(iInput>=rCache.used.nPrimitives) { return SIRBVHStatus::InvalidInput; }
		if(!sirIsValid(rDirty.input.bounds.pData[iInput]) || rCache.inputIDs.pData[iInput]!=bvhInputID(rDirty.input,iInput)) { return SIRBVHStatus::RebuildRequired; }
	}
	rCache.bValid=false;
	for(uint32_t i=0;i<rDirty.dirtyInputIndices.nCount;++i) {
		const SIRBVHPrimitiveLocation& location=rCache.locations.pData[rDirty.dirtyInputIndices.pData[i]];
		markBVHRefitAncestors(rCache,location.iPage,location.iNode);
	}
	for(uint32_t i=rCache.used.nPages;i>0;--i) {
		const uint32_t iPage=i-1;
		SIRBVHRefitPageState& page=rCache.pages.pData[iPage];
		if(!page.bDirty) { continue; }
		const SIRBVHPageView v=rCandidate.pages.pData[iPage];
		SIRBVHPageHeader header{};
		if(!readBVHPageHeader(v,header)) { return SIRBVHStatus::InvalidTree; }
		const uintptr_t iBase=uintptr_t(rCandidate.bytes.pData),iAddress=uintptr_t(v.pBytes);
		if(iAddress<iBase || iAddress-iBase>rCandidate.bytes.nCount || v.nBytes>rCandidate.bytes.nCount-(iAddress-iBase)) { return SIRBVHStatus::InvalidInput; }
		for(uint32_t j=header.nNodes;j>0;--j) {
			if(rCache.nodes.pData[page.iNodeBase+j-1].bDirty && !bvhRecomputeCachedNode(rCache,rDirty.input,header,v.pBytes,iPage,j-1)) { return SIRBVHStatus::InvalidTree; }
		}
		page.root=bvhCachedRefitBound(rCache,rDirty.input,header,v.pBytes,iPage,header.iRoot);
		uint8_t* pStaging=static_cast<uint8_t*>(scratch.pData);
		std::memcpy(pStaging,v.pBytes,v.nBytes);
		if(!bvhEncodeCachedPage(rCache,rDirty.input,header,v.pBytes,pStaging,iPage)) { return SIRBVHStatus::RebuildRequired; }
		if(std::memcmp(pStaging,v.pBytes,v.nBytes)!=0) {
			std::memcpy(rCandidate.bytes.pData+(iAddress-iBase),pStaging,v.nBytes);
			if(rOut.nWritten<rOut.dirtyPages.nCount) { rOut.dirtyPages.pData[rOut.nWritten++]=iPage; }
			++rOut.nRequired;
		}
		for(uint32_t j=0;j<header.nNodes;++j) { rCache.nodes.pData[page.iNodeBase+j].bDirty=false; }
		page.bDirty=false;
	}
	if(rOut.nWritten<rOut.nRequired) { return SIRBVHStatus::OutputTooSmall; }
	rCache.bValid=true;
	return SIRBVHStatus::Success;
}

// A dirty-refit session borrows exclusive typed cache arrays. The arrays must
// outlive the session. Keep the initialized candidate's storage and topology
// unchanged except through this session, and do not refit a published view.
class SIRBVHPagedRefitter final
{
public:
	// Use the five buffer ranges from rBuffers and start with an invalid cache.
	explicit SIRBVHPagedRefitter( const SIRBVHRefitCache& rBuffers ) noexcept;
	explicit SIRBVHPagedRefitter( const SIRBVHPagedRefitter& ) = delete;
	explicit SIRBVHPagedRefitter( SIRBVHPagedRefitter&& ) = delete;
	~SIRBVHPagedRefitter() noexcept = default;

	SIRBVHPagedRefitter& operator=( const SIRBVHPagedRefitter& ) = delete;
	SIRBVHPagedRefitter& operator=( SIRBVHPagedRefitter&& ) = delete;

	[[nodiscard]] bool isValid( void ) const noexcept;
	void invalidate( void ) noexcept;

	[[nodiscard]] static SIRBVHStatus getCacheRequirements( const SIRBVHPagedView& rView, SIRBVHRefitCacheRequirements& rOut ) noexcept;
	[[nodiscard]] static SIRBVHStatus getInitializationScratch( const SIRBVHPagedView& rView, SIRBVHPackRequirements& rOut ) noexcept;

	// Initialize from the authoritative input that produced the candidate.
	[[nodiscard]] SIRBVHStatus initialize( const SIRBVHPagedStorage& rCandidate, const SIRBVHInput& rInput, SIRMathScratch scratch ) noexcept;
	[[nodiscard]] SIRBVHStatus initialize( SIRPagedBVH& rCandidate, const SIRBVHInput& rInput, SIRMathScratch scratch ) noexcept;

	// Supply each changed input index, with membership and order unchanged.
	// If refit fails and invalidates the session, discard the candidate because
	// some pages may already have been written.
	[[nodiscard]] SIRBVHStatus refit(
		const SIRBVHDirtyInput& rDirty,
		SIRBVHPagedStorage& rCandidate,
		SIRMathScratch scratch,
		SIRBVHUpdateOutput& rOut
	) noexcept;
	[[nodiscard]] SIRBVHStatus refit( const SIRBVHDirtyInput& rDirty, SIRPagedBVH& rCandidate, SIRMathScratch scratch, SIRBVHUpdateOutput& rOut ) noexcept;

private:
	SIRBVHRefitCache m_Cache;
};

#endif // __SIR_BVH_DIRTY_REFIT_H__
