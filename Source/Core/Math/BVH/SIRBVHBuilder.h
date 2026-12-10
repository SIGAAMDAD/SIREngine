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

#ifndef __SIR_BVHBUILDER_H__
#define __SIR_BVHBUILDER_H__

#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif
#include <Core/Math/BVH/SIRBVH.h>
#include <new>

struct SIRBVHBinaryBuildNode { SIRAABB box;uint32_t first,count,left,right; };
struct SIRBVHBuildBin { SIRAABB box;uint32_t count=0; };
struct SIRBVHBuildState { const SIRAABB* bounds;uint32_t* ids;uint32_t* temp;SIRBVHBinaryBuildNode* nodes;uint32_t used=0;SIRBVHOptions options; };
SIR_FORCEINLINE double sirBVHCentroid(const SIRAABB& b,uint32_t axis) noexcept { return (double(b.min[axis])+b.max[axis])*0.5; }
SIR_FORCEINLINE uint32_t sirBVHBin(double c,double lo,double hi) noexcept { return sirMin(uint32_t((c-lo)/(hi-lo)*16),15u); }
SIR_FORCEINLINE void sirBVHBinAdd(SIRBVHBuildBin& bin,const SIRAABB& b,uint32_t n=1) noexcept { bin.box=bin.count?sirUnion(bin.box,b):b;bin.count+=n; }
SIR_FORCEINLINE SIRAABB sirBVHUnionRange(const SIRBVHBuildState& s,uint32_t first,uint32_t count) noexcept { SIRAABB b=s.bounds[s.ids[first]];for(uint32_t i=1;i<count;++i) { b=sirUnion(b,s.bounds[s.ids[first+i]]); }return b; }
struct SIRBVHSplit { uint32_t axis=0,bin=0;double lo=0,hi=0,cost=std::numeric_limits<double>::infinity(); };
SIR_FORCEINLINE SIRBVHSplit sirBVHFindSplit(const SIRBVHBuildState& s,uint32_t first,uint32_t count,const SIRAABB& parent) noexcept
{
 SIRBVHSplit best;const double area=sirSurfaceArea(parent);if(area==0) { return best; }
 for(uint32_t a=0;a<3;++a) { double lo=sirBVHCentroid(s.bounds[s.ids[first]],a),hi=lo;for(uint32_t i=1;i<count;++i) { const double c=sirBVHCentroid(s.bounds[s.ids[first+i]],a);lo=std::fmin(lo,c);hi=std::fmax(hi,c); }if(lo==hi) { continue; }SIRBVHBuildBin bins[16]{};for(uint32_t i=0;i<count;++i) { const SIRAABB& b=s.bounds[s.ids[first+i]];sirBVHBinAdd(bins[sirBVHBin(sirBVHCentroid(b,a),lo,hi)],b); }SIRBVHBuildBin prefix[16]{},suffix[16]{},acc{};for(uint32_t i=0;i<16;++i) { if(bins[i].count) { sirBVHBinAdd(acc,bins[i].box,bins[i].count); }prefix[i]=acc; }acc={};for(uint32_t i=16;i>0;--i) { if(bins[i-1].count) { sirBVHBinAdd(acc,bins[i-1].box,bins[i-1].count); }suffix[i-1]=acc; }for(uint32_t i=0;i<15;++i) { if(!prefix[i].count||!suffix[i+1].count) { continue; }const double cost=1+(sirSurfaceArea(prefix[i].box)*prefix[i].count+sirSurfaceArea(suffix[i+1].box)*suffix[i+1].count)/area;if(cost<best.cost) { best={a,i,lo,hi,cost}; } } }return best;
}
SIR_FORCEINLINE uint32_t sirBVHPartition(SIRBVHBuildState& s,uint32_t first,uint32_t count,const SIRBVHSplit& split) noexcept { if(!std::isfinite(split.cost)) { return count/2; }uint32_t n=0;for(uint32_t i=0;i<count;++i) { const uint32_t id=s.ids[first+i];if(sirBVHBin(sirBVHCentroid(s.bounds[id],split.axis),split.lo,split.hi)<=split.bin) { s.temp[n++]=id; } }uint32_t k=n;for(uint32_t i=0;i<count;++i) { const uint32_t id=s.ids[first+i];if(sirBVHBin(sirBVHCentroid(s.bounds[id],split.axis),split.lo,split.hi)>split.bin) { s.temp[k++]=id; } }for(uint32_t i=0;i<count;++i) { s.ids[first+i]=s.temp[i]; }return n?n==count?count/2:n:count/2; }
// Bounded recursive construction (maxDepth <= 64); no heap allocation.
inline bool sirBVHBuildBinary(SIRBVHBuildState& s,uint32_t first,uint32_t count,uint32_t depth,uint32_t& ref) noexcept { ref=s.used++;SIRBVHBinaryBuildNode& n=s.nodes[ref];n={sirBVHUnionRange(s,first,count),first,count,SIR_BVH_INVALID_REF,SIR_BVH_INVALID_REF};if(count==1) { return true; }const SIRBVHSplit split=sirBVHFindSplit(s,first,count,n.box);if(count<=s.options.nMaxLeafPrimitives&&(split.cost>=count||depth==s.options.nMaxDepth)) { return true; }if(depth==s.options.nMaxDepth) { return false; }const uint32_t mid=sirBVHPartition(s,first,count,split);return sirBVHBuildBinary(s,first,mid,depth+1,n.left)&&sirBVHBuildBinary(s,first+mid,count-mid,depth+1,n.right); }
template<typename T> bool sirBVHFlatten(const SIRBVHBuildState& b,uint32_t idx,SIRBVHStorage<T>& s,SIRBVHMetadata& m,uint32_t depth,uint32_t& out) noexcept { const SIRBVHBinaryBuildNode& n=b.nodes[idx];if(n.left==SIR_BVH_INVALID_REF) { const uint32_t i=m.nLeaves++;s.leaves.pData[i]={n.first,n.count};out=SIR_BVH_LEAF_BIT|i;return true; }out=m.nNodes++;T& node=s.nodes.pData[out];node=T{};for(uint32_t i=0;i<T::WIDTH;++i) { node.szChildIndices[i]=SIR_BVH_INVALID_REF; }m.nDepth=sirMax(m.nDepth,depth+1);uint32_t f[T::WIDTH]={n.left,n.right};uint32_t num=2;while(num<T::WIDTH) { uint32_t best=num;double score=-1;for(uint32_t i=0;i<num;++i) { const SIRBVHBinaryBuildNode& q=b.nodes[f[i]];if(q.left==SIR_BVH_INVALID_REF) { continue; }const double x=sirSurfaceArea(q.box)*q.count;if(x>score) { score=x;best=i; } }if(best==num) { break; }const SIRBVHBinaryBuildNode& q=b.nodes[f[best]];for(uint32_t j=num;j>best+1;--j) { f[j]=f[j-1]; }f[best]=q.left;f[best+1]=q.right;++num; }for(uint32_t i=0;i<num;++i) { uint32_t child;if(!sirBVHFlatten(b,f[i],s,m,depth+1,child)) { return false; }if(!sirBVHSetChild(node,i,child,b.nodes[f[i]].box)) { return false; } }return true; }
template<typename T> SIRBVHStatus sirGetBVHBuildRequirements(uint32_t n,const SIRBVHOptions& o,SIRBVHRequirements& out) noexcept { if(!o.nMaxLeafPrimitives||o.nMaxDepth>64) { return SIRBVHStatus::InvalidInput; }if(n>0x7fffffffu) { return SIRBVHStatus::Overflow; }const uint64_t bytes=uint64_t(n)*2*sizeof(uint32_t)+(n?uint64_t(2)*n-1:0)*sizeof(SIRBVHBinaryBuildNode);if(bytes>SIZE_MAX) { return SIRBVHStatus::Overflow; }out={n?n-1:0,n,n,size_t(bytes),alignof(SIRBVHBinaryBuildNode)};return SIRBVHStatus::Success; }
template<typename T> SIRBVHStatus sirBuildBVH(SIRMathRange<const SIRAABB> bounds,const SIRBVHOptions& options,SIRBVHStorage<T>& storage,SIRMathScratch scratch) noexcept
{
 const uint32_t n=bounds.nCount;SIRBVHRequirements req{};const SIRBVHStatus status=sirGetBVHBuildRequirements<T>(n,options,req);if(status!=SIRBVHStatus::Success) { return status; }if(!storage.pMetadata||!sirBVHRangeValid(bounds,n)) { return SIRBVHStatus::InvalidInput; }if(!sirBVHRangeValid(storage.nodes,req.nNodes)||!sirBVHRangeValid(storage.leaves,n)||!sirBVHRangeValid(storage.primitiveIndices,n)) { return SIRBVHStatus::InsufficientStorage; }SIRBVHMetadata m{};m.iRoot=SIR_BVH_INVALID_REF;if(!n) { *storage.pMetadata=m;return SIRBVHStatus::Success; }if(!scratch.pData||scratch.nBytes<req.nScratchBytes||uintptr_t(scratch.pData)%req.nScratchAlignment) { return SIRBVHStatus::InsufficientScratch; }for(uint32_t i=0;i<n;++i) { if(!sirIsValid(bounds.pData[i])) { return SIRBVHStatus::InvalidInput; } }uint32_t* ids=static_cast<uint32_t*>(scratch.pData);uint32_t* temp=ids+n;SIRBVHBinaryBuildNode* nodes=reinterpret_cast<SIRBVHBinaryBuildNode*>(temp+n);for(uint32_t i=0;i<n;++i) { ::new (ids+i) uint32_t(i);::new (temp+i) uint32_t(0); }for(uint64_t i=0;i<uint64_t(n)*2-1;++i) { ::new (nodes+i) SIRBVHBinaryBuildNode{}; }SIRBVHBuildState b{bounds.pData,ids,temp,nodes,0,options};uint32_t root;if(!sirBVHBuildBinary(b,0,n,0,root)) { return SIRBVHStatus::DepthLimit; }for(uint32_t i=0;i<b.used;++i) { const SIRAABB& box=b.nodes[i].box;for(uint32_t j=0;j<3;++j) { float c,e;if(!sirBVHEncodeAxis(box.min[j],box.max[j],c,e)) { return SIRBVHStatus::Overflow; } } }if(!sirBVHFlatten(b,root,storage,m,0,m.iRoot)) { return SIRBVHStatus::Overflow; }m.nPrimitiveIndices=n;for(uint32_t i=0;i<n;++i) { storage.primitiveIndices.pData[i]=ids[i]; }sirBVHSetRootBounds(m,nodes[root].box);*storage.pMetadata=m;return SIRBVHStatus::Success;
}

#endif
