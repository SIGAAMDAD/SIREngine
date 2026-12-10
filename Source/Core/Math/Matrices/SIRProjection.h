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

#ifndef __SIR_PROJECTION_H__
#define __SIR_PROJECTION_H__

#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif
#include <Core/Math/Matrices/SIRMatrixMath.h>

enum class SIRHandedness : uint8_t { Right,Left };
enum class SIRClipDepth : uint8_t { NegativeOneToOne,ZeroToOne };
struct SIRProjectionOptions { SIRHandedness handedness=SIRHandedness::Right;SIRClipDepth depth=SIRClipDepth::ZeroToOne;bool bReverse=false;bool bInfinite=false; };
struct SIRProjectionVolume { float left,right,bottom,top,nearZ,farZ; };
struct SIRViewport { float x,y,width,height,minDepth,maxDepth;bool bYDown; };
SIR_FORCEINLINE bool sirLookTo(const SIRVec3& eye,const SIRVec3& dir,const SIRVec3& up,SIRHandedness h,SIRMatrix4x4& out) noexcept { SIRVec3 z,x;if(!sirTryNormalize(h==SIRHandedness::Right?-dir:dir,z)||!sirTryNormalize(sirCross(up,z),x)) { return false; } const SIRVec3 y=sirCross(z,x);out=SIRMatrix4x4(x.x,x.y,x.z,-sirDot(x,eye),y.x,y.y,y.z,-sirDot(y,eye),z.x,z.y,z.z,-sirDot(z,eye),0,0,0,1).transposed();return true; }
SIR_FORCEINLINE bool sirLookAt(const SIRVec3& eye,const SIRVec3& at,const SIRVec3& up,SIRHandedness h,SIRMatrix4x4& out) noexcept { return sirLookTo(eye,at-eye,up,h,out); }
SIR_FORCEINLINE void sirDepthEndpoints(const SIRProjectionOptions& o,float& zn,float& zf) noexcept { zn=o.depth==SIRClipDepth::ZeroToOne?0:-1;zf=1;if(o.bReverse) { const float t=zn;zn=zf;zf=t; } }
SIR_FORCEINLINE bool sirFrustumProjection(const SIRProjectionVolume& v,const SIRProjectionOptions& o,SIRMatrix4x4& out) noexcept { const float n=v.nearZ,f=v.farZ,w=v.right-v.left,h=v.top-v.bottom;if(!(n>0)||!(w>0)||!(h>0)) { return false; } if(!o.bInfinite&&!(f>n)) { return false; } float zn,zf;sirDepthEndpoints(o,zn,zf);const float s=o.handedness==SIRHandedness::Left?1:-1;const float a=o.bInfinite?zf:(zf*f-zn*n)/(f-n);const float b=o.bInfinite?(zn-zf)*n:(zn-zf)*n*f/(f-n);const SIRMatrix4x4 m(2*n/w,0,-s*(v.right+v.left)/w,0,0,2*n/h,-s*(v.top+v.bottom)/h,0,0,0,s*a,b,0,0,s,0);if(!sirIsFinite(m)) { return false; } out=m.transposed();return true; }
struct SIRPerspectiveParameters { float fovY,aspect,nearZ,farZ; };
SIR_FORCEINLINE bool sirPerspectiveFov(const SIRPerspectiveParameters& p,const SIRProjectionOptions& o,SIRMatrix4x4& out) noexcept { if(!(p.fovY>0)||!(p.fovY<SIR_PI)||!(p.aspect>0)) { return false; } const float t=p.nearZ*std::tan(p.fovY*0.5f);const float r=t*p.aspect;return sirFrustumProjection({-r,r,-t,t,p.nearZ,p.farZ},o,out); }
SIR_FORCEINLINE bool sirPerspective(const SIRProjectionVolume& v,const SIRProjectionOptions& o,SIRMatrix4x4& out) noexcept { return sirFrustumProjection(v,o,out); }
SIR_FORCEINLINE bool sirOrthographic(const SIRProjectionVolume& v,const SIRProjectionOptions& o,SIRMatrix4x4& out) noexcept { const float w=v.right-v.left,h=v.top-v.bottom,d=v.farZ-v.nearZ;if(!(w>0)||!(h>0)||!(d>0)) { return false; } if(o.bInfinite) { return false; } float zn,zf;sirDepthEndpoints(o,zn,zf);const float s=o.handedness==SIRHandedness::Left?1:-1;const SIRMatrix4x4 m(2/w,0,0,-(v.right+v.left)/w,0,2/h,0,-(v.top+v.bottom)/h,0,0,s*(zf-zn)/d,zn-v.nearZ*(zf-zn)/d,0,0,0,1);if(!sirIsFinite(m)) { return false; }out=m.transposed();return true; }
SIR_FORCEINLINE bool sirProject(const SIRMatrix4x4& m,const SIRVec3& p,const SIRViewport& vp,SIRClipDepth depth,SIRVec3& out) noexcept { SIRVec3 q;if(!(vp.width>0)||!(vp.height>0)||!(vp.maxDepth>vp.minDepth)) { return false; }if(!sirTryProjectPoint(m,p,q)) { return false; }out=SIRVec3(vp.x+(q.x+1)*0.5f*vp.width,vp.y+(1+(vp.bYDown?-q.y:q.y))*0.5f*vp.height,vp.minDepth+(depth==SIRClipDepth::ZeroToOne?q.z:(q.z+1)*0.5f)*(vp.maxDepth-vp.minDepth));return true; }
SIR_FORCEINLINE bool sirUnproject(const SIRMatrix4x4& m,const SIRVec3& p,const SIRViewport& vp,SIRClipDepth depth,SIRVec3& out) noexcept { if(!(vp.width>0)||!(vp.height>0)||!(vp.maxDepth>vp.minDepth)) { return false; } SIRMatrix4x4 inv;if(!sirTryInverse(m,inv)) { return false; }const float z=(p.z-vp.minDepth)/(vp.maxDepth-vp.minDepth);return sirTryProjectPoint(inv,SIRVec3(2*(p.x-vp.x)/vp.width-1,(vp.bYDown?-1:1)*(2*(p.y-vp.y)/vp.height-1),depth==SIRClipDepth::ZeroToOne?z:2*z-1),out); }

#endif
