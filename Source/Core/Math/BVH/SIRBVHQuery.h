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

#ifndef __SIR_BVHQUERY_H__
#define __SIR_BVHQUERY_H__
#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif
#include <Core/Math/BVH/SIRBVHPageBuilder.h>
#include <Core/Math/BVH/SIRBVHTraversal.h>
struct SIRBVHQueryOptions { uint8_t nCategoryMask=0xff; };
struct SIRBVHQueryScratch { SIRMathScratch traversal; SIRMathRange<uint32_t> missingPages; };
struct SIRBVHPagedQueryResult { SIRBVHStatus eStatus; uint32_t nWritten,nRequired,nMissingWritten,nMissingRequired; };
struct SIRBVHQueryOutput { SIRMathRange<uint32_t> ids; SIRBVHQueryScratch scratch; };
struct SIRBVHNearestQuery { SIRVec3 point; float fMaxDistance; };
struct SIRBVHSweepQuery { SIRAABB bounds; SIRVec3 displacement; };
struct SIRBVHCandidate { uint32_t iPrimitive; float fLowerBound; };
struct SIRBVHRefineResult { bool bHit; float fDistance; };
using SIRBVHRefineKernel=SIRBVHRefineResult(*)(void*,uint32_t,float) noexcept;
struct SIRBVHRefine { void* pContext; SIRBVHRefineKernel pKernel; };
struct SIRBVHClosestResult { SIRBVHStatus eStatus; bool bHit; uint32_t iPrimitive; float fDistance; };
struct SIRBVHPageStackEntry { uint32_t iPage; uint16_t iRef; uint8_t nDepth,nPlanes; float fLowerBound=0; };
constexpr uint32_t SIR_BVH_QUERY_STACK_CAPACITY=1+7*64;
inline SIRBVHStatus getBVHTraversalScratch(const SIRBVHPagedView& view,SIRBVHPackRequirements& out) noexcept {
	out={};
	const uint64_t nBytes=sizeof(SIRBVHPageStackEntry)*SIR_BVH_QUERY_STACK_CAPACITY+(uint64_t(view.pages.nCount)+7)/8;
	if(nBytes>SIZE_MAX) { return SIRBVHStatus::Overflow; }
	out.nScratchBytes=size_t(nBytes); out.nScratchAlignment=alignof(std::max_align_t); return SIRBVHStatus::Success;
}
inline bool bvhQueryValid(const SIRVec3& q) noexcept { return std::isfinite(q.x) && std::isfinite(q.y) && std::isfinite(q.z); }
inline bool bvhQueryValid(const SIRBVHNearestQuery& q) noexcept { return bvhQueryValid(q.point) && q.fMaxDistance>=0 && std::isfinite(q.fMaxDistance); }
inline bool bvhQueryValid(const SIRBVHSweepQuery& q) noexcept { return sirIsValid(q.bounds) && bvhQueryValid(q.displacement); }
template<typename Q> inline bool bvhQueryValid(const Q& q) noexcept { return sirBVHQueryValid(q); }
inline double bvhDistanceSquared(const SIRVec3& p,const SIRAABB& b) noexcept {
	double sum=0;
	for(uint32_t i=0;i<3;++i) { const double d=p[i]<b.min[i]?double(b.min[i])-p[i]:p[i]>b.max[i]?double(p[i])-b.max[i]:0; sum+=d*d; }
	return sum;
}
inline bool bvhMatch(const SIRVec3& q,const SIRAABB& b) noexcept { return bvhDistanceSquared(q,b)==0; }
inline bool bvhMatch(const SIRBVHNearestQuery& q,const SIRAABB& b) noexcept { return bvhDistanceSquared(q.point,b)<=double(q.fMaxDistance)*q.fMaxDistance; }
inline bool bvhMatch(const SIRBVHSweepQuery& q,const SIRAABB& b) noexcept {
	// Conservative broad phase: union of start/end AABB. Exact time of impact is caller refinement.
	SIRAABB swept=q.bounds;
	for(uint32_t i=0;i<3;++i) {
		if(q.displacement[i]<0) { swept.min[i]=sirBVHOutward(double(swept.min[i])+q.displacement[i],false); }
		else { swept.max[i]=sirBVHOutward(double(swept.max[i])+q.displacement[i],true); }
	}
	return sirIntersects(swept,b);
}
template<typename Q> inline bool bvhMatch(const Q& q,const SIRAABB& b) noexcept { float t; return sirBVHMatches(q,b,t); }
inline uint8_t bvhChildMask(const uint8_t* p,const SIRBVHPageHeader& h,uint32_t i,uint32_t slot) noexcept { return (h.nFlags&1)?p[h.iMasks+i*h.nWidth+slot]:0xff; }
inline uint8_t bvhLeafMask(const uint8_t* p,const SIRBVHPageHeader& h,uint32_t i) noexcept { return (h.nFlags&1)?p[h.iMasks+h.nNodes*h.nWidth+i]:0xff; }
// Common packet traversal uses the existing math dispatcher after decoding.
// If a bound cannot be represented by center/extent, scalar tests retain it.
template<typename Q> inline uint32_t bvhPagedPacket(const Q& q,const SIRAABB (&boxes)[8],uint32_t mask,uint32_t width) noexcept {
	uint32_t out=0;
	for(uint32_t i=0;i<width;++i) { if((mask&(1u<<i)) && bvhMatch(q,boxes[i])) { out|=1u<<i; } }
	return out;
}
template<typename Q> inline uint32_t bvhDecodedPacket(const Q& q,const SIRAABB (&boxes)[8],uint32_t mask,uint32_t width) noexcept {
	SIRBVH8Node node{}; uint32_t scalar=0;
	for(uint32_t i=0;i<width;++i) {
		if(!(mask&(1u<<i))) { continue; }
		if(!sirBVHSetChild(node,i,0,boxes[i])) { scalar|=1u<<i; }
	}
	float entries[8]{};
	return sirBVHQueryPacket(SIRSIMD::getMathKernels(),sirBVHPacket(node),q,mask&~scalar,width,entries)|bvhPagedPacket<Q>(q,boxes,scalar,width);
}
inline uint32_t bvhPagedPacket(const SIRFrustum& q,const SIRAABB (&b)[8],uint32_t m,uint32_t w) noexcept { return bvhDecodedPacket(q,b,m,w); }
inline uint32_t bvhPagedPacket(const SIRSphere& q,const SIRAABB (&b)[8],uint32_t m,uint32_t w) noexcept { return bvhDecodedPacket(q,b,m,w); }
inline uint32_t bvhPagedPacket(const SIRBVHRayQuery& q,const SIRAABB (&b)[8],uint32_t m,uint32_t w) noexcept { return bvhDecodedPacket(q,b,m,w); }
// AABB overlap can compare codes without reconstructing each child. Clip query
// to the page grid, conservatively quantize its endpoints, then compare integers.
inline uint32_t bvhIntegerOverlap(const SIRAABB& q,const uint8_t* p,const SIRBVHPageHeader& h,uint32_t node,uint32_t valid) noexcept {
	const SIRAABB grid=bvhGridBounds(h);
	if(!sirIntersects(q,grid)) { return 0; }
	const uint32_t maxCode=maskBits<uint32_t>(h.nPrecision),w=h.nWidth,n=h.nPrecision/8;
	uint32_t lo[3],hi[3];
	for(uint32_t a=0;a<3;++a) {
		lo[a]=0; hi[a]=maxCode;
		const double end=decodeQuantized(maxCode,h.szOrigin[a],h.szScale[a]);
		if(q.min[a]>h.szOrigin[a] && q.min[a]<=end) { if(quantizeLower(q.min[a],h.szOrigin[a],h.szScale[a],h.nPrecision,lo[a])!=SIRPackStatus::Ok) { lo[a]=0; } }
		if(q.max[a]<end && q.max[a]>=h.szOrigin[a]) { if(quantizeUpper(q.max[a],h.szOrigin[a],h.szScale[a],h.nPrecision,hi[a])!=SIRPackStatus::Ok) { hi[a]=maxCode; } }
	}
	p+=h.iNodes+node*bvhNodeBytes(h.nWidth,h.nPrecision);
	uint16_t codes[6][8]{},low[3],high[3];
	for(uint32_t a=0;a<3;++a) { low[a]=uint16_t(lo[a]); high[a]=uint16_t(hi[a]); }
	for(uint32_t a=0;a<6;++a) { for(uint32_t i=0;i<w;++i) { codes[a][i]=uint16_t(readBVHWord(p+(a*w+i)*n,n)); } }
	return SIRSIMD::getMathKernels().quantizedOverlap(codes,low,high,valid);
}
template<typename Q> inline uint32_t bvhPageCandidates(const Q& q,const uint8_t*,const SIRBVHPageHeader& h,uint32_t,const SIRAABB (&boxes)[8],uint32_t mask) noexcept { return bvhPagedPacket(q,boxes,mask,h.nWidth); }
inline uint32_t bvhPageCandidates(const SIRAABB& q,const uint8_t* p,const SIRBVHPageHeader& h,uint32_t node,const SIRAABB (&)[8],uint32_t mask) noexcept { return bvhIntegerOverlap(q,p,h,node,mask); }
// Conservative support-point classification; planes are cleared only when the
// entire outward-decoded child is inside. Double intermediates and a rounding
// guard avoid losing boundary candidates when the plane equation cancels.
inline bool classifyBVHFrustum(const SIRFrustum& rFrustum,const SIRAABB& rBox,uint8_t& nPlanes) noexcept
{
	nPlanes &= uint8_t(rFrustum.nPlaneMask);
	for(uint32_t iPlane=0;iPlane<6;++iPlane) {
		const uint8_t nBit=uint8_t(1u<<iPlane);
		if(!(nPlanes&nBit)) { continue; }
		const float* pPlane=rFrustum.szPlanes[iPlane];
		double fLow=pPlane[3];
		double fHigh=pPlane[3];
		double fMagnitude=std::fabs(double(pPlane[3]));
		for(uint32_t iAxis=0;iAxis<3;++iAxis) {
			const double fA=double(pPlane[iAxis])*rBox.min[iAxis];
			const double fB=double(pPlane[iAxis])*rBox.max[iAxis];
			fLow+=std::fmin(fA,fB);
			fHigh+=std::fmax(fA,fB);
			fMagnitude+=std::fmax(std::fabs(fA),std::fabs(fB));
		}
		const double fGuard=8*std::numeric_limits<double>::epsilon()*fMagnitude;
		if(fHigh < -fGuard) { return false; }
		if(fLow >= fGuard) { nPlanes &= uint8_t(~nBit); }
	}
	return true;
}
template<typename Q> inline uint32_t bvhMaskedCandidates(const Q& rQuery,const uint8_t* pBytes,const SIRBVHPageHeader& rHeader,uint32_t iNode,const SIRAABB (&szBounds)[8],uint32_t nMask,uint8_t nPlanes,uint8_t (&szPlanes)[8]) noexcept
{
	for(uint32_t i=0;i<rHeader.nWidth;++i) { szPlanes[i]=nPlanes; }
	return bvhPageCandidates(rQuery,pBytes,rHeader,iNode,szBounds,nMask);
}
inline uint32_t bvhMaskedCandidates(const SIRFrustum& rQuery,const uint8_t*,const SIRBVHPageHeader& rHeader,uint32_t,const SIRAABB (&szBounds)[8],uint32_t nMask,uint8_t nPlanes,uint8_t (&szPlanes)[8]) noexcept
{
	for(uint32_t i=0;i<rHeader.nWidth;++i) {
		szPlanes[i]=nPlanes;
		if((nMask&(1u<<i)) && !classifyBVHFrustum(rQuery,szBounds[i],szPlanes[i])) { nMask&=~(1u<<i); }
	}
	return nMask;
}
inline bool bvhRecordMissing(uint8_t* seen,uint32_t page,SIRBVHPagedQueryResult& r,SIRMathRange<uint32_t> output) noexcept {
	const uint8_t bit=uint8_t(1u<<(page&7));
	if(seen[page/8]&bit) { return true; }
	seen[page/8]|=bit;
	if(r.nMissingWritten<output.nCount) { output.pData[r.nMissingWritten++]=page; }
	++r.nMissingRequired; return true;
}
template<typename Q> inline float bvhCandidateLowerBound(const Q&,const SIRAABB&) noexcept { return 0; }
inline float bvhCandidateLowerBound(const SIRBVHNearestQuery& rQuery,const SIRAABB& rBox) noexcept
{
	const double fDistance=std::sqrt(bvhDistanceSquared(rQuery.point,rBox));
	return std::fmax(0.0f,sirBVHOutward(fDistance*(1-8*std::numeric_limits<double>::epsilon()),false));
}
inline float bvhCandidateLowerBound(const SIRBVHRayQuery& rQuery,const SIRAABB& rBox) noexcept
{
	double fEntry=std::fmax(0.0,double(rQuery.interval.tMin));
	for(uint32_t i=0;i<3;++i) {
		const double fDirection=rQuery.pRay->direction[i];
		if(fDirection==0) { continue; }
		const double fNear=(double(fDirection>0?rBox.min[i]:rBox.max[i])-rQuery.pRay->origin[i])/fDirection;
		fEntry=std::fmax(fEntry,fNear-std::fabs(fNear)*8*std::numeric_limits<double>::epsilon());
	}
	return std::fmax(0.0f,sirBVHOutward(fEntry,false));
}
struct SIRBVHIDCollector {
	SIRMathRange<uint32_t> ids;
	static constexpr bool bOrdered=false;
	float distanceLimit(void) const noexcept { return INFINITY; }
	bool operator()(uint32_t id,SIRBVHPagedQueryResult& r) noexcept {
		if(r.nRequired==UINT32_MAX) { return false; }
		if(r.nWritten<ids.nCount) { ids.pData[r.nWritten++]=id; }
		++r.nRequired; return true;
	}
};
template<typename Q,typename TCollector> SIRBVHPagedQueryResult traverseBVHPages(const SIRBVHPagedView& view,const Q& query,const SIRBVHQueryOptions& options,SIRBVHQueryScratch scratch,TCollector& collector) noexcept {
	SIRBVHPagedQueryResult r{SIRBVHStatus::Success,0,0,0,0};
	if(!bvhQueryValid(query) || !sirBVHRangeValid(view.pages,view.pages.nCount) || !sirBVHRangeValid(scratch.missingPages,scratch.missingPages.nCount)) { r.eStatus=SIRBVHStatus::InvalidInput; return r; }
	if(view.iRootPage==UINT32_MAX) { if(view.pages.nCount) { r.eStatus=SIRBVHStatus::InvalidTree; } return r; }
	if(view.iRootPage>=view.pages.nCount) { r.eStatus=SIRBVHStatus::InvalidTree; return r; }
	SIRBVHPackRequirements req{}; getBVHTraversalScratch(view,req);
	if(!scratch.traversal.pData || scratch.traversal.nBytes<req.nScratchBytes || uintptr_t(scratch.traversal.pData)%req.nScratchAlignment) { r.eStatus=SIRBVHStatus::InsufficientScratch; return r; }
	SIRBVHPageStackEntry* stack=static_cast<SIRBVHPageStackEntry*>(scratch.traversal.pData);
	for(uint32_t i=0;i<SIR_BVH_QUERY_STACK_CAPACITY;++i) { ::new(stack+i) SIRBVHPageStackEntry{}; }
	uint8_t* seen=reinterpret_cast<uint8_t*>(stack+SIR_BVH_QUERY_STACK_CAPACITY);
	std::memset(seen,0,(uint64_t(view.pages.nCount)+7)/8);
	uint32_t top=1; stack[0]={view.iRootPage,SIR_BVH_Q_INVALID,0,0x3f};
	uint64_t visited=0,limit=0;
	// The reference bound limits corrupted graphs (including duplicate arcs).
	for(uint32_t i=0;i<view.pages.nCount;++i) {
		const SIRBVHPageView v=view.pages.pData[i]; if(!v.pBytes) { ++limit; continue; }
		SIRBVHPageHeader h{}; if(!readBVHPageHeader(v,h)) { r.eStatus=SIRBVHStatus::InvalidTree; return r; }
		limit+=uint64_t(h.nNodes)+h.nLinks+h.nPrimitives+1;
	}
	while(top) {
		SIRBVHPageStackEntry e=stack[--top];
		if(e.fLowerBound>collector.distanceLimit()) { continue; }
		if(++visited>limit || e.iPage>=view.pages.nCount || e.nDepth>64) { r.eStatus=SIRBVHStatus::InvalidTree; return r; }
		const SIRBVHPageView v=view.pages.pData[e.iPage];
		if(!v.pBytes) { bvhRecordMissing(seen,e.iPage,r,scratch.missingPages); continue; }
		SIRBVHPageHeader h{}; if(!readBVHPageHeader(v,h)) { r.eStatus=SIRBVHStatus::InvalidTree; return r; }
		if(e.iRef==SIR_BVH_Q_INVALID) {
			if(!(h.nRootMask&options.nCategoryMask) || !bvhMatch(query,bvhGridBounds(h))) { continue; }
			e.iRef=h.iRoot;
		}
		if(!bvhLocalRefValid(h,e.iRef)) { r.eStatus=SIRBVHStatus::InvalidTree; return r; }
		const uint32_t type=bvhRefType(e.iRef),idx=bvhRefIndex(e.iRef);
		if(type==1) {
			const uint32_t page=readBVHWord(v.pBytes+h.iLinks+4*idx,4);
			if(page<=e.iPage || page>=view.pages.nCount) { r.eStatus=SIRBVHStatus::InvalidTree; return r; }
			stack[top++]={page,SIR_BVH_Q_INVALID,e.nDepth,e.nPlanes,e.fLowerBound}; continue;
		}
		if(type==2) {
			const uint32_t first=bvhLeafStart(e.iRef),count=bvhLeafCount(e.iRef);
			for(uint32_t i=0;i<count;++i) {
				if(!(bvhLeafMask(v.pBytes,h,first+i)&options.nCategoryMask)) { continue; }
				uint32_t id;
				if(!bvhPrimitiveID(v.pBytes,h,first+i,id)) { r.eStatus=SIRBVHStatus::InvalidTree; return r; }
				if(!collector(id,r)) { r.eStatus=SIRBVHStatus::Overflow; return r; }
			}
			continue;
		}
		if(type!=0) { r.eStatus=SIRBVHStatus::InvalidTree; return r; }
		SIRAABB boxes[8]{}; uint16_t refs[8]{}; uint32_t mask=0;
		for(uint32_t i=0;i<h.nWidth;++i) {
			if(!decodeBVHChild(v.pBytes,h,idx,i,boxes[i],refs[i])) { r.eStatus=SIRBVHStatus::InvalidTree; return r; }
			if(refs[i]==SIR_BVH_Q_INVALID) { continue; }
			if(bvhRefType(refs[i])==0 && refs[i]<=idx) { r.eStatus=SIRBVHStatus::InvalidTree; return r; }
			if(bvhChildMask(v.pBytes,h,idx,i)&options.nCategoryMask) { mask|=1u<<i; }
		}
		uint8_t szPlanes[8]{};
		mask=bvhMaskedCandidates(query,v.pBytes,h,idx,boxes,mask,e.nPlanes,szPlanes);
		const uint32_t iStart=top;
		for(uint32_t i=h.nWidth;i>0;--i) {
			if(!(mask&(1u<<(i-1)))) { continue; }
			const float fLower=TCollector::bOrdered?bvhCandidateLowerBound(query,boxes[i-1]):0;
			if(fLower>collector.distanceLimit()) { continue; }
			if(top==SIR_BVH_QUERY_STACK_CAPACITY || e.nDepth==64) { r.eStatus=SIRBVHStatus::InvalidTree; return r; }
			SIRBVHPageStackEntry entry{e.iPage,refs[i-1],uint8_t(e.nDepth+1),szPlanes[i-1],fLower};
			uint32_t iInsert=top++;
			if constexpr(TCollector::bOrdered) {
				while(iInsert>iStart && stack[iInsert-1].fLowerBound<entry.fLowerBound) {
					stack[iInsert]=stack[iInsert-1];
					--iInsert;
				}
			}
			stack[iInsert]=entry;
		}
	}
	if(r.nMissingRequired) { r.eStatus=SIRBVHStatus::Incomplete; }
	else if(r.nRequired>r.nWritten) { r.eStatus=SIRBVHStatus::OutputTooSmall; }
	return r;
}
template<typename Q> SIRBVHPagedQueryResult queryBVH(const SIRBVHPagedView& view,const Q& query,const SIRBVHQueryOptions& options,SIRBVHQueryOutput output) noexcept {
	if(!sirBVHRangeValid(output.ids,output.ids.nCount)) { return {SIRBVHStatus::InvalidInput,0,0,0,0}; }
	SIRBVHIDCollector collector{output.ids}; return traverseBVHPages(view,query,options,output.scratch,collector);
}
struct SIRBVHClosestCollector {
	SIRBVHRefine refine; SIRBVHClosestResult result;
	static constexpr bool bOrdered=true;
	float distanceLimit(void) const noexcept { return result.fDistance; }
	bool operator()(uint32_t id,SIRBVHPagedQueryResult& r) noexcept {
		const SIRBVHRefineResult hit=refine.pKernel(refine.pContext,id,result.fDistance);
		if(hit.bHit && std::isfinite(hit.fDistance) && hit.fDistance>=0 && hit.fDistance<=result.fDistance) {
			if(!result.bHit || hit.fDistance<result.fDistance || id<result.iPrimitive) { result.bHit=true; result.iPrimitive=id; result.fDistance=hit.fDistance; }
		}
		if(r.nRequired==UINT32_MAX) { return false; } ++r.nRequired; ++r.nWritten; return true;
	}
};
inline float bvhQueryLimit(const SIRBVHNearestQuery& q) noexcept { return q.fMaxDistance; }
inline float bvhQueryLimit(const SIRBVHRayQuery& q) noexcept { return q.interval.tMax; }
template<typename Q> SIRBVHClosestResult queryClosestBVH(const SIRBVHPagedView& view,const Q& q,const SIRBVHQueryOptions& o,SIRBVHRefine refine,SIRBVHQueryScratch scratch) noexcept {
	if(!refine.pKernel) { return {SIRBVHStatus::InvalidInput,false,UINT32_MAX,0}; }
	SIRBVHClosestCollector c{refine,{SIRBVHStatus::Success,false,UINT32_MAX,bvhQueryLimit(q)}};
	const SIRBVHPagedQueryResult r=traverseBVHPages(view,q,o,scratch,c); c.result.eStatus=r.eStatus; return c.result;
}
template<typename Q> SIRBVHStatus queryBVHBatch(const SIRBVHPagedView& view,SIRMathRange<const Q> q,const SIRBVHQueryOptions& o,SIRMathRange<SIRBVHQueryOutput> outputs,SIRMathRange<SIRBVHPagedQueryResult> results) noexcept {
	if(!sirBVHRangeValid(q,q.nCount) || outputs.nCount!=q.nCount || results.nCount!=q.nCount) { return SIRBVHStatus::InvalidInput; }
	if(!sirBVHRangeValid(outputs,q.nCount) || !sirBVHRangeValid(results,q.nCount)) { return SIRBVHStatus::InvalidInput; }
	for(uint32_t i=0;i<q.nCount;++i) { results.pData[i]=queryBVH(view,q.pData[i],o,outputs.pData[i]); }
	return SIRBVHStatus::Success;
}
#endif
