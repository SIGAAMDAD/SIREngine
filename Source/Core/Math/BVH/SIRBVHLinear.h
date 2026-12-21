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

#ifndef __SIR_BVH_LINEAR_H__
#define __SIR_BVH_LINEAR_H__
#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif
#include <Core/Math/BVH/SIRBVHCursor.h>

// Optional derived preorder cache. It intentionally duplicates bounds; use
// only when reduced per-query scratch outweighs this persistent storage.
// A record references the source page for leaf IDs and category filtering.
struct SIRBVHLinearRecord
{
 SIRAABB bounds;
 uint32_t iPage,iEscape;
 uint16_t iRef;
 uint8_t nCategoryMask;
};
struct SIRBVHLinearView
{
 SIRBVHPagedView source;
 SIRMathRange<const SIRBVHLinearRecord> records;
};
SIR_FORCEINLINE SIRBVHStatus getBVHLinearRequirements(const SIRBVHPagedView& rView,uint32_t& rCount) noexcept
{
 rCount=0;
 if (!sirBVHRangeValid(rView.pages,rView.pages.nCount)) { return SIRBVHStatus::InvalidInput; }
 if (rView.iRootPage==UINT32_MAX) { return rView.pages.nCount?SIRBVHStatus::InvalidTree:SIRBVHStatus::Success; }
 if (rView.iRootPage>=rView.pages.nCount) { return SIRBVHStatus::InvalidTree; }
 uint64_t nCount=0;
 for (uint32_t i=0;i<rView.pages.nCount;++i) {
  const SIRBVHPageView page=rView.pages.pData[i]; SIRBVHPageHeader h{};
  if (!page.pBytes) { return SIRBVHStatus::Incomplete; }
  if (!readBVHPageHeader(page,h)) { return SIRBVHStatus::InvalidTree; }
  nCount+=uint64_t(h.nNodes)+h.nPrimitives;
 }
 if (nCount>UINT32_MAX) { return SIRBVHStatus::Overflow; }
 rCount=uint32_t(nCount); return SIRBVHStatus::Success;
}
struct SIRBVHLinearBuildState
{
 SIRBVHPagedView source;
 SIRMathRange<SIRBVHLinearRecord> storage;
 uint32_t nWritten;
};
// Construction recursion is bounded by the page ABI's 64-level tree limit.
// Callers must validate the source topology before building this optional cache.
SIR_FORCEINLINE SIRBVHStatus emitBVHLinearRecord(SIRBVHLinearBuildState& rState,SIRBVHPageStackEntry entry,const SIRAABB* pBounds,uint8_t nMask) noexcept
{
 SIRBVHPageHeader h{}; SIRBVHPageView page{};
 const SIRBVHStatus eStatus=bvhCursorResolve(rState.source,entry,h,page);
 if (eStatus!=SIRBVHStatus::Success) { return eStatus; }
 if (rState.nWritten>=rState.storage.nCount) { return SIRBVHStatus::InsufficientStorage; }
 const uint32_t iRecord=rState.nWritten++;
 SIRBVHLinearRecord& record=rState.storage.pData[iRecord];
 record={pBounds?*pBounds:bvhGridBounds(h),entry.iPage,0,entry.iRef,nMask};
 const uint32_t type=bvhRefType(entry.iRef);
 if (type==0) {
  if (entry.nDepth>=64) { return SIRBVHStatus::DepthLimit; }
  for (uint32_t i=0;i<h.nWidth;++i) {
   SIRAABB bounds{}; uint16_t ref;
   if (!decodeBVHChild(page.pBytes,h,bvhRefIndex(entry.iRef),i,bounds,ref)) { return SIRBVHStatus::InvalidTree; }
   if (ref==SIR_BVH_Q_INVALID) { continue; }
   if (bvhRefType(ref)==0 && ref<=entry.iRef) { return SIRBVHStatus::InvalidTree; }
   const SIRBVHStatus eChild=emitBVHLinearRecord(rState,{entry.iPage,ref,uint8_t(entry.nDepth+1),0x3f},&bounds,bvhChildMask(page.pBytes,h,bvhRefIndex(entry.iRef),i));
   if (eChild!=SIRBVHStatus::Success) { return eChild; }
  }
 } else if (type!=2) { return SIRBVHStatus::InvalidTree; }
 record.iEscape=rState.nWritten; return SIRBVHStatus::Success;
}
SIR_FORCEINLINE SIRBVHStatus buildBVHLinear(const SIRBVHPagedView& rView,SIRMathRange<SIRBVHLinearRecord> storage,SIRBVHLinearView& rOut) noexcept
{
 rOut={}; uint32_t nCapacity=0;
 const SIRBVHStatus eStatus=getBVHLinearRequirements(rView,nCapacity);
 if (eStatus!=SIRBVHStatus::Success) { return eStatus; }
 if (!sirBVHRangeValid(storage,nCapacity)) { return SIRBVHStatus::InsufficientStorage; }
 if (!nCapacity) { rOut={rView,{nullptr,0}}; return SIRBVHStatus::Success; }
 SIRBVHPageHeader header{};
 if (!readBVHPageHeader(rView.pages.pData[rView.iRootPage],header)) { return SIRBVHStatus::InvalidTree; }
 SIRBVHLinearBuildState state{rView,storage,0};
 const SIRBVHStatus eBuild=emitBVHLinearRecord(state,{rView.iRootPage,SIR_BVH_Q_INVALID,0,0x3f},nullptr,header.nRootMask);
 if (eBuild!=SIRBVHStatus::Success) { return eBuild; }
 rOut={rView,{storage.pData,state.nWritten}}; return SIRBVHStatus::Success;
}
SIR_FORCEINLINE SIRBVHStatus getBVHLinearScratch(const SIRBVHLinearView& rView,SIRBVHPackRequirements& rOut) noexcept
{
 rOut={}; rOut.nScratchBytes=size_t((uint64_t(rView.source.pages.nCount)+7)/8); rOut.nScratchAlignment=1; return SIRBVHStatus::Success;
}
// Unordered range query with no traversal stack. The optional scratch is
// a bitset solely for deduplicating missing page IDs.
template<typename Q> SIRBVHPagedQueryResult queryBVHLinear(const SIRBVHLinearView& rView,const Q& rQuery,const SIRBVHQueryOptions& rOptions,SIRBVHQueryOutput output) noexcept
{
 SIRBVHPagedQueryResult result{SIRBVHStatus::Success,0,0,0,0};
 if (!bvhQueryValid(rQuery) || !sirBVHRangeValid(rView.records,rView.records.nCount) || !sirBVHRangeValid(rView.source.pages,rView.source.pages.nCount)) { result.eStatus=SIRBVHStatus::InvalidInput; return result; }
 if (!sirBVHRangeValid(output.ids,output.ids.nCount) || !sirBVHRangeValid(output.scratch.missingPages,output.scratch.missingPages.nCount)) { result.eStatus=SIRBVHStatus::InvalidInput; return result; }
 SIRBVHPackRequirements req{}; getBVHLinearScratch(rView,req);
 if (req.nScratchBytes && (!output.scratch.traversal.pData || output.scratch.traversal.nBytes<req.nScratchBytes)) { result.eStatus=SIRBVHStatus::InsufficientScratch; return result; }
 uint8_t* pSeen=static_cast<uint8_t*>(output.scratch.traversal.pData);
 if (req.nScratchBytes) { memset(pSeen,0,req.nScratchBytes); }
 SIRBVHIDCollector collector{output.ids};
 for (uint32_t i=0;i<rView.records.nCount;) {
  const SIRBVHLinearRecord& record=rView.records.pData[i];
  if (record.iEscape<=i || record.iEscape>rView.records.nCount || record.iPage>=rView.source.pages.nCount) { result.eStatus=SIRBVHStatus::InvalidTree; return result; }
  if (!(record.nCategoryMask&rOptions.nCategoryMask) || !bvhMatch(rQuery,record.bounds)) { i=record.iEscape; continue; }
  const SIRBVHPageView page=rView.source.pages.pData[record.iPage];
  if (!page.pBytes) { bvhRecordMissing(pSeen,record.iPage,result,output.scratch.missingPages); i=record.iEscape; continue; }
  if (bvhRefType(record.iRef)==0) { ++i; continue; }
  SIRBVHPageHeader h{};
  if (!readBVHPageHeader(page,h) || !bvhLocalRefValid(h,record.iRef) || bvhRefType(record.iRef)!=2) { result.eStatus=SIRBVHStatus::InvalidTree; return result; }
  for (uint32_t j=0;j<bvhLeafCount(record.iRef);++j) {
   const uint32_t ordinal=bvhLeafStart(record.iRef)+j;
   if (!(bvhLeafMask(page.pBytes,h,ordinal)&rOptions.nCategoryMask)) { continue; }
   uint32_t id;
   if (!bvhPrimitiveID(page.pBytes,h,ordinal,id)) { result.eStatus=SIRBVHStatus::InvalidTree; return result; }
   if (!collector(id,result)) { result.eStatus=SIRBVHStatus::Overflow; return result; }
  }
  ++i;
 }
 if (result.nMissingRequired) { result.eStatus=SIRBVHStatus::Incomplete; }
 else if (result.nRequired>result.nWritten) { result.eStatus=SIRBVHStatus::OutputTooSmall; }
 return result;
}
#endif
