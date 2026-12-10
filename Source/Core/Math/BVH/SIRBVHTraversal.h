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

#ifndef __SIR_BVHTRAVERSAL_H__
#define __SIR_BVHTRAVERSAL_H__

#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif
#include <Core/Math/BVH/SIRBVHRefit.h>
#include <Core/SIMD/SIRSIMD.h>

SIR_FORCEINLINE bool sirBVHMatches(const SIRFrustum& q,const SIRAABB& b,float& t) noexcept { t=0;return sirCullCandidate(q,b); }
SIR_FORCEINLINE bool sirBVHMatches(const SIRAABB& q,const SIRAABB& b,float& t) noexcept { t=0;return sirIntersects(q,b); }
SIR_FORCEINLINE bool sirBVHMatches(const SIRSphere& q,const SIRAABB& b,float& t) noexcept { t=0;return sirIntersects(q,b); }
SIR_FORCEINLINE bool sirBVHMatches(const SIRBVHRayQuery& q,const SIRAABB& b,float& t) noexcept { if(!q.pRay) { return false; }SIRRayInterval interval=q.interval;const bool hit=sirIntersectRay(*q.pRay,b,interval);t=interval.tMin;return hit; }
SIR_FORCEINLINE bool sirBVHQueryValid(const SIRFrustum& q) noexcept { if(q.nPlaneMask&~63u) { return false; }for(uint32_t i=0;i<6;++i) { if(!(q.nPlaneMask&(1u<<i))) { continue; }for(uint32_t j=0;j<4;++j) { if(!std::isfinite(q.szPlanes[i][j])) { return false; } } }return true; }
SIR_FORCEINLINE bool sirBVHQueryValid(const SIRAABB& q) noexcept { return sirIsValid(q); }
SIR_FORCEINLINE bool sirBVHQueryValid(const SIRSphere& q) noexcept { return sirIsValid(q); }
SIR_FORCEINLINE bool sirBVHQueryValid(const SIRBVHRayQuery& q) noexcept { return q.pRay&&sirIsValid(*q.pRay)&&q.interval.tMin>=0&&q.interval.tMax>=q.interval.tMin; }
template<typename T> SIRSIMDBoundsPacket sirBVHPacket(const T& node) noexcept { return {node.bounds.szCenterX,node.bounds.szCenterY,node.bounds.szCenterZ,node.bounds.szExtentX,node.bounds.szExtentY,node.bounds.szExtentZ}; }
SIR_FORCEINLINE uint32_t sirBVHQueryPacket(const SIRSIMDMathKernelTable& k,const SIRSIMDBoundsPacket& b,const SIRFrustum& q,uint32_t valid,uint32_t n,float* entries) noexcept { for(uint32_t i=0;i<n;++i) { entries[i]=0; }return k.frustum(b,q.szPlanes,q.nPlaneMask,valid,n).nCandidates; }
SIR_FORCEINLINE uint32_t sirBVHQueryPacket(const SIRSIMDMathKernelTable& k,const SIRSIMDBoundsPacket& b,const SIRAABB& q,uint32_t valid,uint32_t n,float* entries) noexcept { for(uint32_t i=0;i<n;++i) { entries[i]=0; }return k.aabb(b,{{q.min.x,q.min.y,q.min.z},{q.max.x,q.max.y,q.max.z}},valid,n); }
SIR_FORCEINLINE uint32_t sirBVHQueryPacket(const SIRSIMDMathKernelTable& k,const SIRSIMDBoundsPacket& b,const SIRSphere& q,uint32_t valid,uint32_t n,float* entries) noexcept { for(uint32_t i=0;i<n;++i) { entries[i]=0; }return k.sphere(b,{{q.center.x,q.center.y,q.center.z},q.radius},valid,n); }
SIR_FORCEINLINE uint32_t sirBVHQueryPacket(const SIRSIMDMathKernelTable& k,const SIRSIMDBoundsPacket& b,const SIRBVHRayQuery& q,uint32_t valid,uint32_t n,float* entries) noexcept { const SIRRay& r=*q.pRay;const SIRBVHRayPacketResult result=k.ray(b,{{r.origin.x,r.origin.y,r.origin.z},{r.direction.x,r.direction.y,r.direction.z},q.interval.tMin,q.interval.tMax},valid,n);for(uint32_t i=0;i<n;++i) { entries[i]=result.szEntry[i]; }return result.nCandidates; }
template<typename T,typename Q> SIRBVHQueryResult sirQueryBVH(const SIRBVHView<T>& tree,const Q& query,SIRBVHQueryBuffers b) noexcept { SIRBVHQueryResult result{SIRBVHStatus::Success,0,0};if(!sirBVHViewCounts(tree)) { result.eStatus=SIRBVHStatus::InvalidTree;return result; }if(!sirBVHQueryValid(query)||!sirBVHRangeValid(b.output,b.output.nCount)) { result.eStatus=SIRBVHStatus::InvalidInput;return result; }const SIRBVHMetadata& m=*tree.pMetadata;if(m.iRoot==SIR_BVH_INVALID_REF) { return result; }const uint32_t cap=1+(T::WIDTH-1)*m.nDepth;if(!sirBVHRangeValid(b.stack,cap)) { result.eStatus=SIRBVHStatus::InsufficientScratch;return result; }float t;if(!sirBVHMatches(query,sirBVHRootBounds(m),t)) { return result; }const SIRSIMDMathKernelTable& kernels=SIRSIMD::getMathKernels();uint32_t visited=0;uint32_t top=0;b.stack.pData[top++]=m.iRoot;while(top) { const uint32_t ref=b.stack.pData[--top];if(sirBVHIsLeaf(ref)) { const uint32_t i=ref&~SIR_BVH_LEAF_BIT;if(i>=m.nLeaves) { result.eStatus=SIRBVHStatus::InvalidTree;return result; }const SIRBVHLeaf& l=tree.leaves.pData[i];if(l.iFirstPrimitive>m.nPrimitiveIndices||l.nPrimitives>m.nPrimitiveIndices-l.iFirstPrimitive||l.nPrimitives>m.nPrimitiveIndices-result.nRequired) { result.eStatus=SIRBVHStatus::InvalidTree;return result; }for(uint32_t j=0;j<l.nPrimitives;++j) { if(result.nWritten<b.output.nCount) { b.output.pData[result.nWritten++]=tree.primitiveIndices.pData[l.iFirstPrimitive+j]; }++result.nRequired; }continue; }if(ref>=m.nNodes||visited++>=m.nNodes) { result.eStatus=SIRBVHStatus::InvalidTree;return result; }const T& node=tree.nodes.pData[ref];uint32_t refs[T::WIDTH],num=0;float entries[T::WIDTH],packetEntries[T::WIDTH];uint32_t valid=0;for(uint32_t i=0;i<T::WIDTH;++i) { if(node.szChildIndices[i]!=SIR_BVH_INVALID_REF) { valid|=1u<<i; } }const uint32_t mask=sirBVHQueryPacket(kernels,sirBVHPacket(node),query,valid,T::WIDTH,packetEntries);for(uint32_t i=0;i<T::WIDTH;++i) { if(!(mask&(1u<<i))) { continue; }const uint32_t child=node.szChildIndices[i];const float entry=packetEntries[i];uint32_t j=num;while(j&&entries[j-1]>entry) { entries[j]=entries[j-1];refs[j]=refs[j-1];--j; }entries[j]=entry;refs[j]=child;++num; }if(num>cap-top) { result.eStatus=SIRBVHStatus::InvalidTree;return result; }while(num) { b.stack.pData[top++]=refs[--num]; } }if(result.nRequired>result.nWritten) { result.eStatus=SIRBVHStatus::OutputTooSmall; }return result; }

#endif
