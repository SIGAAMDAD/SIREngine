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

#ifndef __SIR_BVHPAGEBUILDER_H__
#define __SIR_BVHPAGEBUILDER_H__
#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif
#include <Core/Math/BVH/SIRBVHPage.h>
#include <Core/Math/BVH/SIRBVHBuilder.h>
struct SIRBVHPageRecord {
	uint32_t iPage=UINT32_MAX;
	uint16_t iRef=SIR_BVH_Q_INVALID;
	uint8_t nMask=0;
};
struct SIRBVHPagePlanRecord {
	SIRBVHPageHeader header{};
	uint32_t iOffset=0;
	uint32_t iRoot=0;
	uint32_t nLinksWritten=0;
	uint32_t nMinID=UINT32_MAX,nMaxID=0;
};
struct SIRBVHPagePlanState {
	SIRBVHInput input{};
	SIRBVHPackOptions options{};
	SIRBVHBuildState binary{};
	SIRBVHPageRecord* pRecords=nullptr;
	SIRBVHPagePlanRecord* pPages=nullptr;
	uint32_t nPages=0,nBytes=0;
};
inline bool validBVHPackOptions(const SIRBVHPackOptions& o) noexcept {
	if(!bvhPageFormat(o.nWidth,o.nPrecision,0) || o.nIndexMode>2) { return false; }
	if(!o.build.nMaxLeafPrimitives || o.build.nMaxLeafPrimitives>4 || o.build.nMaxDepth>64) { return false; }
	SIRBVHPageHeader h{}; h.nWidth=o.nWidth; h.nPrecision=o.nPrecision; h.nFlags=o.bCategoryMasks?1:0; h.nNodes=1; h.nLinks=o.nWidth;
	return bvhPageLayout(h) && h.nBytes<=o.nPageBytes;
}
inline SIRBVHStatus getBVHPackScratch(uint32_t n,const SIRBVHPackOptions& o,SIRBVHPackRequirements& out) noexcept {
	out={}; if(!validBVHPackOptions(o)) { return SIRBVHStatus::InvalidInput; }
	if(n>0x7fffffffu) { return SIRBVHStatus::Overflow; }
	const uint64_t nRecords=n?uint64_t(n)*2-1:0;
	const uint64_t nScratch=sizeof(SIRBVHPagePlanState)+uint64_t(n)*8+nRecords*(sizeof(SIRBVHBinaryBuildNode)+sizeof(SIRBVHPageRecord)+sizeof(SIRBVHPagePlanRecord))+64;
	if(nScratch>SIZE_MAX) { return SIRBVHStatus::Overflow; }
	out.nScratchBytes=size_t(nScratch); out.nScratchAlignment=alignof(SIRBVHPagePlanState); out.nAlignment=64;
	return SIRBVHStatus::Success;
}
inline uint32_t bvhInputID(const SIRBVHInput& in,uint32_t i) noexcept { return in.ids.nCount?in.ids.pData[i]:i; }
inline uint8_t bvhInputMask(const SIRBVHInput& in,uint32_t i) noexcept { return in.masks.nCount?in.masks.pData[i]:0xff; }
inline bool validBVHInput(const SIRBVHInput& in) noexcept {
	const uint32_t n=in.bounds.nCount;
	if(!sirBVHRangeValid(in.bounds,n)) { return false; }
	if(in.ids.nCount && (in.ids.nCount!=n || !in.ids.pData)) { return false; }
	if(in.masks.nCount && (in.masks.nCount!=n || !in.masks.pData)) { return false; }
	return true;
}
inline uint32_t bvhWideFrontier(const SIRBVHBuildState& s,uint32_t r,uint32_t w,uint32_t (&f)[8]) noexcept {
	const SIRBVHBinaryBuildNode& b=s.nodes[r];
	if(b.left==SIR_BVH_INVALID_REF) { return 0; }
	f[0]=b.left; f[1]=b.right; uint32_t n=2;
	while(n<w) {
		uint32_t best=n; double score=-1;
		for(uint32_t i=0;i<n;++i) {
			const SIRBVHBinaryBuildNode& q=s.nodes[f[i]];
			if(q.left==SIR_BVH_INVALID_REF) { continue; }
			const double v=sirSurfaceArea(q.box)*q.count;
			if(v>score) { best=i; score=v; }
		}
		if(best==n) { break; }
		const SIRBVHBinaryBuildNode& q=s.nodes[f[best]];
		for(uint32_t i=n;i>best+1;--i) { f[i]=f[i-1]; }
		f[best]=q.left; f[best+1]=q.right; ++n;
	}
	return n;
}
inline void bvhBuildMasks(SIRBVHPagePlanState& s) noexcept {
	for(uint32_t i=s.binary.used;i>0;--i) {
		const SIRBVHBinaryBuildNode& b=s.binary.nodes[i-1]; uint8_t m=0;
		if(b.left==SIR_BVH_INVALID_REF) {
			for(uint32_t j=0;j<b.count;++j) { m|=bvhInputMask(s.input,s.binary.ids[b.first+j]); }
		} else { m=s.pRecords[b.left].nMask|s.pRecords[b.right].nMask; }
		s.pRecords[i-1].nMask=s.options.bCategoryMasks?m:0xff;
	}
}
// Add a node or leaf in place of one reserved outgoing link. A page can always
// fall back to a new subtree page rather than extending an unrepresentable grid.
inline bool bvhTryPlace(SIRBVHPagePlanState& s,uint32_t r,uint32_t iPage,bool bRoot) noexcept {
	SIRBVHPagePlanRecord& p=s.pPages[iPage]; SIRBVHPageHeader h=p.header;
	if(!bRoot) { --h.nLinks; }
	uint32_t f[8]; const uint32_t n=bvhWideFrontier(s.binary,r,h.nWidth,f);
	uint32_t lo=p.nMinID,hi=p.nMaxID; uint16_t ref;
	if(n) {
		if(h.nNodes==16384 || h.nLinks+n>16384) { return false; }
		ref=bvhNodeRef(h.nNodes++); h.nLinks=uint16_t(h.nLinks+n);
	} else {
		const SIRBVHBinaryBuildNode& b=s.binary.nodes[r];
		ref=bvhLeafRef(h.nPrimitives,b.count); if(ref==SIR_BVH_Q_INVALID) { return false; }
		for(uint32_t j=0;j<b.count;++j) {
			const uint32_t id=bvhInputID(s.input,s.binary.ids[b.first+j]);
			if(h.nFlags&4) {
				if(h.nPrimitives+j==0) { lo=id; }
				if(uint64_t(lo)+h.nPrimitives+j!=id) { return false; }
			} else { lo=sirMin(lo,id); }
			hi=sirMax(hi,id);
		}
		if((h.nFlags&2) && hi-lo>65535u) { return false; }
		h.nPrimitives=uint16_t(h.nPrimitives+b.count);
	}
	if(!bvhPageLayout(h) || h.nBytes>s.options.nPageBytes) { return false; }
	p.header=h; p.nMinID=lo; p.nMaxID=hi;
	s.pRecords[r].iPage=iPage; s.pRecords[r].iRef=ref;
	return true;
}
inline SIRBVHStatus bvhPlaceSubtree(SIRBVHPagePlanState& s,uint32_t r,uint32_t parent,bool root) noexcept {
	uint32_t page=parent;
	if(root || !bvhTryPlace(s,r,page,false)) {
		page=s.nPages++;
		SIRBVHPagePlanRecord& p=s.pPages[page]; p.iRoot=r;
		p.header.nWidth=s.options.nWidth; p.header.nPrecision=s.options.nPrecision;
		p.header.nFlags=uint8_t((s.options.bCategoryMasks?1:0)|(s.options.nIndexMode==1?2:s.options.nIndexMode==2?4:0));
		p.header.nVersion=1; p.header.nRootMask=s.pRecords[r].nMask;
		if(!initBVHGrid(s.binary.nodes[r].box,p.header)) { return SIRBVHStatus::GridOverflow; }
		if(!bvhTryPlace(s,r,page,true)) { return SIRBVHStatus::InsufficientStorage; }
		p.header.iRoot=s.pRecords[r].iRef;
	}
	uint32_t f[8]; const uint32_t n=bvhWideFrontier(s.binary,r,s.options.nWidth,f);
	for(uint32_t i=0;i<n;++i) {
		const SIRBVHStatus e=bvhPlaceSubtree(s,f[i],page,false);
		if(e!=SIRBVHStatus::Success) { return e; }
	}
	return SIRBVHStatus::Success;
}
inline SIRBVHStatus planBVHPages(const SIRBVHInput& in,const SIRBVHPackOptions& o,SIRMathScratch scratch,SIRBVHBuildPlan& out) noexcept {
	out={}; SIRBVHPackRequirements req{};
	SIRBVHStatus e=getBVHPackScratch(in.bounds.nCount,o,req);
	if(e!=SIRBVHStatus::Success) { return e; }
	if(!validBVHInput(in)) { return SIRBVHStatus::InvalidInput; }
	if(!scratch.pData || scratch.nBytes<req.nScratchBytes || uintptr_t(scratch.pData)%req.nScratchAlignment) { return SIRBVHStatus::InsufficientScratch; }
	SIRBVHPagePlanState& s=*::new(scratch.pData) SIRBVHPagePlanState{}; s.input=in; s.options=o;
	const uint32_t n=in.bounds.nCount;
	if(n) {
		const uint32_t nRecords=n*2-1;
		uint32_t* pIDs=reinterpret_cast<uint32_t*>(&s+1); uint32_t* pTemp=pIDs+n;
		SIRBVHBinaryBuildNode* pNodes=reinterpret_cast<SIRBVHBinaryBuildNode*>(pTemp+n);
		s.pRecords=reinterpret_cast<SIRBVHPageRecord*>(pNodes+nRecords);
		s.pPages=reinterpret_cast<SIRBVHPagePlanRecord*>(s.pRecords+nRecords);
		for(uint32_t i=0;i<n;++i) {
			if(!sirIsValid(in.bounds.pData[i])) { return SIRBVHStatus::InvalidInput; }
			::new(pIDs+i) uint32_t(i); ::new(pTemp+i) uint32_t(0);
		}
		for(uint32_t i=0;i<nRecords;++i) { ::new(pNodes+i) SIRBVHBinaryBuildNode{}; ::new(s.pRecords+i) SIRBVHPageRecord{}; ::new(s.pPages+i) SIRBVHPagePlanRecord{}; }
		s.binary={in.bounds.pData,pIDs,pTemp,pNodes,0,o.build}; uint32_t root;
		if(!sirBVHBuildBinary(s.binary,0,n,0,root)) { return SIRBVHStatus::DepthLimit; }
		bvhBuildMasks(s); e=bvhPlaceSubtree(s,root,0,true); if(e!=SIRBVHStatus::Success) { return e; }
		uint64_t nBytes=0;
		for(uint32_t i=0;i<s.nPages;++i) {
			SIRBVHPagePlanRecord& p=s.pPages[i]; p.iOffset=uint32_t(nBytes);
			p.header.iPrimitiveBase=(p.header.nFlags&6) && p.header.nPrimitives?p.nMinID:0;
			nBytes+=p.header.nBytes; if(nBytes>UINT32_MAX) { return SIRBVHStatus::Overflow; }
		}
		s.nBytes=uint32_t(nBytes);
	}
	req.nBytes=s.nBytes; req.nPages=s.nPages; out={{&s,req.nScratchBytes},req}; return SIRBVHStatus::Success;
}
inline SIRBVHStatus emitBVHPageNode(const SIRBVHPagePlanState& s,uint32_t r,uint8_t* bytes,uint32_t* pLinks) noexcept {
	const SIRBVHPageRecord& record=s.pRecords[r]; const SIRBVHPagePlanRecord& p=s.pPages[record.iPage];
	const SIRBVHPageHeader& h=p.header; uint8_t* page=bytes+p.iOffset;
	const uint32_t w=h.nWidth,n=h.nPrecision/8;
	const SIRBVHBinaryBuildNode& b=s.binary.nodes[r];
	if(bvhRefType(record.iRef)==2) {
		const uint32_t first=bvhLeafStart(record.iRef);
		for(uint32_t j=0;j<b.count;++j) {
			const uint32_t idx=s.binary.ids[b.first+j],id=bvhInputID(s.input,idx);
			if(!(h.nFlags&4)) { const uint32_t nID=(h.nFlags&2)?2:4; writeBVHWord(page+h.iPrimitiveIndices+nID*(first+j),nID,id-h.iPrimitiveBase); }
			if(h.nFlags&1) { page[h.iMasks+h.nNodes*w+first+j]=bvhInputMask(s.input,idx); }
		}
		return SIRBVHStatus::Success;
	}
	uint32_t f[8]; const uint32_t count=bvhWideFrontier(s.binary,r,w,f);
	const uint32_t iNode=bvhRefIndex(record.iRef);
	uint8_t* node=page+h.iNodes+iNode*bvhNodeBytes(h.nWidth,h.nPrecision);
	for(uint32_t j=0;j<w;++j) {
		uint16_t child=SIR_BVH_Q_INVALID;
		if(j<count) {
			const SIRBVHPageRecord& c=s.pRecords[f[j]];
			child=c.iRef;
			if(c.iPage!=record.iPage) {
				uint32_t& link=*pLinks; if(link>=h.nLinks) { return SIRBVHStatus::InvalidTree; }
				child=bvhExternalRef(link); writeBVHWord(page+h.iLinks+4*link++,4,c.iPage);
			}
			const SIRAABB& box=s.binary.nodes[f[j]].box;
			for(uint32_t a=0;a<3;++a) {
				uint32_t lo,hi;
				if(quantizeLower(box.min[a],h.szOrigin[a],h.szScale[a],h.nPrecision,lo)!=SIRPackStatus::Ok || quantizeUpper(box.max[a],h.szOrigin[a],h.szScale[a],h.nPrecision,hi)!=SIRPackStatus::Ok) { return SIRBVHStatus::GridOverflow; }
				writeBVHWord(node+((2*a)*w+j)*n,n,lo); writeBVHWord(node+((2*a+1)*w+j)*n,n,hi);
			}
			if(h.nFlags&1) { page[h.iMasks+iNode*w+j]=c.nMask; }
		}
		writeBVHWord(node+6*w*n+2*j,2,child);
	}
	return SIRBVHStatus::Success;
}
inline SIRBVHStatus emitBVHPages(const SIRBVHBuildPlan& plan,const SIRBVHInput& in,SIRBVHPagedStorage& out) noexcept {
	out.iRootPage=UINT32_MAX; out.nUsedPages=out.nUsedBytes=0;
	if(!plan.plan.pData || plan.plan.nBytes<sizeof(SIRBVHPagePlanState)) { return SIRBVHStatus::InvalidInput; }
	const SIRBVHPagePlanState& s=*static_cast<const SIRBVHPagePlanState*>(plan.plan.pData);
	if(in.bounds.pData!=s.input.bounds.pData || in.bounds.nCount!=s.input.bounds.nCount || in.ids.pData!=s.input.ids.pData || in.ids.nCount!=s.input.ids.nCount || in.masks.pData!=s.input.masks.pData || in.masks.nCount!=s.input.masks.nCount) { return SIRBVHStatus::InvalidInput; }
	if(!sirBVHRangeValid(out.bytes,s.nBytes) || !sirBVHRangeValid(out.pages,s.nPages) || uintptr_t(out.bytes.pData)%64) { return SIRBVHStatus::InsufficientStorage; }
	if(!s.nPages) { return SIRBVHStatus::Success; }
	// Use the unused binary partition workspace for temporary link cursors only
	// when it has room. Instead, emit link indices in deterministic node order
	// by using the output directory's size field as a staging cursor.
	std::memset(out.bytes.pData,0,s.nBytes);
	for(uint32_t i=0;i<s.nPages;++i) { writeBVHPageHeader(out.bytes.pData+s.pPages[i].iOffset,s.pPages[i].header); out.pages.pData[i]={out.bytes.pData+s.pPages[i].iOffset,0}; }
	// Per-page cursors are stored in the zeroed link array's staging directory;
	// node emitter accepts a cursor reference rather than allocating a new array.
	for(uint32_t r=0;r<s.binary.used;++r) {
		const SIRBVHPageRecord& record=s.pRecords[r]; if(record.iPage==UINT32_MAX) { continue; }
		uint32_t cursor=out.pages.pData[record.iPage].nBytes;
		// emit helper uses a cursor for this page (not a whole array).
		const SIRBVHStatus e=emitBVHPageNode(s,r,out.bytes.pData,&cursor);
		if(e!=SIRBVHStatus::Success) { return e; }
		out.pages.pData[record.iPage].nBytes=cursor;
	}
	for(uint32_t i=0;i<s.nPages;++i) {
		if(out.pages.pData[i].nBytes!=s.pPages[i].header.nLinks) { return SIRBVHStatus::InvalidTree; }
		out.pages.pData[i].nBytes=s.pPages[i].header.nBytes;
	}
	out.iRootPage=0; out.nUsedBytes=s.nBytes; out.nUsedPages=s.nPages; return SIRBVHStatus::Success;
}
inline SIRBVHPagedView getBVHPagedView(const SIRBVHPagedStorage& s) noexcept { return {{s.pages.pData,s.nUsedPages},s.iRootPage}; }
#endif
