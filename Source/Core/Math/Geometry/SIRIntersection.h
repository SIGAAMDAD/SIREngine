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

#ifndef __SIR_INTERSECTION_H__
#define __SIR_INTERSECTION_H__

#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif
#include <Core/Math/SIRFrustum.h>
#include <Core/Math/Geometry/SIRAABB.h>
#include <Core/Math/Geometry/SIROBB.h>
#include <Core/Math/Geometry/SIRSphere.h>
#include <Core/Math/Geometry/SIRRay.h>
#include <Core/Math/Geometry/SIRSegment.h>
#include <Core/Math/Geometry/SIRTriangle.h>
#include <Core/Math/Geometry/SIRPlane.h>

enum class SIRContainment : uint8_t { Disjoint,Intersects,Contains };
enum class SIRPlaneSide : uint8_t { Back,Intersecting,Front };
SIR_FORCEINLINE bool sirIsValid(const SIRAABB& b) noexcept { return sirAll(sirIsFinite(b.min),3)&&sirAll(sirIsFinite(b.max),3)&&sirAll(sirLessEqual(b.min,b.max),3); }
SIR_FORCEINLINE bool sirIsValid(const SIRSphere& s) noexcept { return sirAll(sirIsFinite(s.center),3)&&std::isfinite(s.radius)&&s.radius>=0; }
SIR_FORCEINLINE bool sirIsValid(const SIRRay& r) noexcept { return sirAll(sirIsFinite(r.origin),3)&&sirAll(sirIsFinite(r.direction),3)&&sirAny(sirNotEqual(r.direction,SIRVec3{})); }
SIR_FORCEINLINE bool sirIsValid(const SIROBB& b) noexcept { return sirAll(sirIsFinite(b.center),3)&&sirAll(sirIsFinite(b.extents),3)&&sirAll(sirGreaterEqual(b.extents,SIRVec3{}),3)&&std::fabs(sirLengthSquared(b.orientation)-1)<=1e-5f; }
SIR_FORCEINLINE SIRAABB sirUnion(const SIRAABB& a,const SIRAABB& b) noexcept { return {sirMin(a.min,b.min),sirMax(a.max,b.max)}; }
SIR_FORCEINLINE SIRAABB sirBounds(const SIRTriangle& t) noexcept { return {sirMin(t.a,sirMin(t.b,t.c)),sirMax(t.a,sirMax(t.b,t.c))}; }
SIR_FORCEINLINE SIRAABB sirBounds(const SIRSphere& s) noexcept { return {s.center-s.radius,s.center+s.radius}; }
SIR_FORCEINLINE SIRVec3 sirCenter(const SIRAABB& a) noexcept { SIRVec3 c;for(uint32_t i=0;i<3;++i) { c[i]=float((double(a.min[i])+a.max[i])*0.5); }return c; }
SIR_FORCEINLINE SIRVec3 sirExtents(const SIRAABB& a) noexcept { SIRVec3 e;for(uint32_t i=0;i<3;++i) { e[i]=float((double(a.max[i])-a.min[i])*0.5); }return e; }
SIR_FORCEINLINE double sirSurfaceArea(const SIRAABB& b) noexcept { const double x=double(b.max.x)-b.min.x,y=double(b.max.y)-b.min.y,z=double(b.max.z)-b.min.z;return 2*(x*y+y*z+z*x); }
SIR_FORCEINLINE bool sirContains(const SIRAABB& a,const SIRVec3& p) noexcept { return (a.min.x<=p.x)&(a.min.y<=p.y)&(a.min.z<=p.z)&(p.x<=a.max.x)&(p.y<=a.max.y)&(p.z<=a.max.z); }
SIR_FORCEINLINE bool sirContains(const SIRAABB& a,const SIRAABB& b) noexcept { return sirContains(a,b.min)&&sirContains(a,b.max); }
SIR_FORCEINLINE bool sirIntersects(const SIRAABB& a,const SIRAABB& b) noexcept
{
	return (a.min.x<=b.max.x)&(a.min.y<=b.max.y)&(a.min.z<=b.max.z)&(a.max.x>=b.min.x)&(a.max.y>=b.min.y)&(a.max.z>=b.min.z);
}
SIR_FORCEINLINE SIRVec3 sirClosestPoint(const SIRAABB& a,const SIRVec3& p) noexcept { return sirClamp(p,a.min,a.max); }
SIR_FORCEINLINE double sirDistanceSquaredDouble(const SIRVec3& a,const SIRVec3& b) noexcept { double s=0;for(uint32_t i=0;i<3;++i) { const double d=double(a[i])-b[i];s+=d*d; }return s; }
SIR_FORCEINLINE bool sirContains(const SIRSphere& s,const SIRVec3& p) noexcept { return sirDistanceSquaredDouble(s.center,p)<=double(s.radius)*s.radius; }
SIR_FORCEINLINE bool sirIntersects(const SIRSphere& a,const SIRSphere& b) noexcept { const double r=double(a.radius)+b.radius;return sirDistanceSquaredDouble(a.center,b.center)<=r*r; }
SIR_FORCEINLINE bool sirIntersects(const SIRSphere& a,const SIRAABB& b) noexcept { return sirDistanceSquaredDouble(a.center,sirClosestPoint(b,a.center))<=double(a.radius)*a.radius; }
SIR_FORCEINLINE bool sirIntersects(const SIRAABB& a,const SIRSphere& b) noexcept { return sirIntersects(b,a); }
SIR_FORCEINLINE bool sirContains(const SIROBB& b,const SIRVec3& p) noexcept { return sirAll(sirLessEqual(sirAbs(sirInverseRotate(b.orientation,p-b.center)),b.extents),3); }
SIR_FORCEINLINE SIRVec3 sirClosestPoint(const SIROBB& b,const SIRVec3& p) noexcept { return b.center+sirRotate(b.orientation,sirClamp(sirInverseRotate(b.orientation,p-b.center),-b.extents,b.extents)); }
SIR_FORCEINLINE bool sirIntersects(const SIROBB& b,const SIRSphere& s) noexcept { return sirDistanceSquaredDouble(s.center,sirClosestPoint(b,s.center))<=double(s.radius)*s.radius; }
SIR_FORCEINLINE bool sirIntersects(const SIRSphere& s,const SIROBB& b) noexcept { return sirIntersects(b,s); }
SIR_FORCEINLINE SIRVec3 sirClosestPoint(const SIRSphere& s,const SIRVec3& p) noexcept { const SIRVec3 d=p-s.center;return sirContains(s,p)?p:s.center+sirNormalize(d)*s.radius; }
SIR_FORCEINLINE SIRVec3 sirClosestPoint(const SIRSegment& s,const SIRVec3& p) noexcept { const SIRVec3 d=s.b-s.a;const float l=sirDot(d,d);return l==0?s.a:s.a+d*sirSaturate(sirDot(p-s.a,d)/l); }
SIR_FORCEINLINE bool sirBarycentricCoordinates(const SIRTriangle& t,const SIRVec3& p,SIRVec3& out) noexcept { const SIRVec3 a=t.b-t.a,b=t.c-t.a,c=p-t.a;const double aa=sirDot(a,a),bb=sirDot(b,b),ab=sirDot(a,b),ac=sirDot(a,c),bc=sirDot(b,c),d=aa*bb-ab*ab;if(!(d>0)) { return false; }const float v=float((bb*ac-ab*bc)/d),w=float((aa*bc-ab*ac)/d);out=SIRVec3(1-v-w,v,w);return true; }
SIR_FORCEINLINE SIRVec3 sirClosestPoint(const SIRTriangle& t,const SIRVec3& p) noexcept { const SIRVec3 n=sirNormalize(sirCross(t.b-t.a,t.c-t.a));const SIRVec3 q=p-n*sirDot(n,p-t.a);SIRVec3 weights;if(sirBarycentricCoordinates(t,q,weights)&&sirAll(sirGreaterEqual(weights,SIRVec3{}),3)) { return q; }const SIRVec3 a=sirClosestPoint(SIRSegment{t.a,t.b},p),b=sirClosestPoint(SIRSegment{t.b,t.c},p),c=sirClosestPoint(SIRSegment{t.c,t.a},p);const double da=sirDistanceSquaredDouble(a,p),db=sirDistanceSquaredDouble(b,p),dc=sirDistanceSquaredDouble(c,p);return da<=db&&da<=dc?a:db<=dc?b:c; }
SIR_FORCEINLINE bool sirIntersects(const SIRSphere& s,const SIRTriangle& t) noexcept { return sirDistanceSquaredDouble(s.center,sirClosestPoint(t,s.center))<=double(s.radius)*s.radius; }
SIR_FORCEINLINE bool sirIntersects(const SIRTriangle& t,const SIRSphere& s) noexcept { return sirIntersects(s,t); }
SIR_FORCEINLINE float sirSignedDistance(const SIRPlane& p,const SIRVec3& v) noexcept { return sirDot(p.normal,v)+p.d; }
SIR_FORCEINLINE bool sirTryPlane(const SIRVec3& point,const SIRVec3& normal,SIRPlane& out) noexcept { SIRVec3 n;if(!sirTryNormalize(normal,n)) { return false; }const float d=-sirDot(n,point);if(!std::isfinite(d)) { return false; }out={n,d};return true; }
SIR_FORCEINLINE bool sirTryPlane(const SIRTriangle& t,SIRPlane& out) noexcept { return sirTryPlane(t.a,sirCross(t.b-t.a,t.c-t.a),out); }
SIR_FORCEINLINE bool sirTryNormalize(const SIRPlane& p,SIRPlane& out) noexcept { const float l=sirLength(p.normal);if(!(l>0)||!std::isfinite(l)) { return false; }out={p.normal/l,p.d/l};return true; }
SIR_FORCEINLINE SIRVec3 sirClosestPoint(const SIRPlane& p,const SIRVec3& v) noexcept { return v-p.normal*sirSignedDistance(p,v); }
SIR_FORCEINLINE SIRPlaneSide sirClassify(float s,float r) noexcept { return s>r?SIRPlaneSide::Front:s<-r?SIRPlaneSide::Back:SIRPlaneSide::Intersecting; }
SIR_FORCEINLINE SIRPlaneSide sirClassify(const SIRPlane& p,const SIRSphere& b) noexcept { return sirClassify(sirSignedDistance(p,b.center),b.radius); }
SIR_FORCEINLINE SIRPlaneSide sirClassify(const SIRPlane& p,const SIRAABB& b) noexcept { return sirClassify(sirSignedDistance(p,sirCenter(b)),sirDot(sirAbs(p.normal),sirExtents(b))); }
SIR_FORCEINLINE SIRPlaneSide sirClassify(const SIRPlane& p,const SIROBB& b) noexcept { return sirClassify(sirSignedDistance(p,b.center),sirDot(sirAbs(sirInverseRotate(b.orientation,p.normal)),b.extents)); }
SIR_FORCEINLINE SIRPlaneSide sirClassify(const SIRPlane& p,const SIRTriangle& t) noexcept { const float a=sirSignedDistance(p,t.a),b=sirSignedDistance(p,t.b),c=sirSignedDistance(p,t.c);return a>0&&b>0&&c>0?SIRPlaneSide::Front:a<0&&b<0&&c<0?SIRPlaneSide::Back:SIRPlaneSide::Intersecting; }
SIR_FORCEINLINE bool sirTryTransformPlane(const SIRMatrix4x4& m,const SIRPlane& p,SIRPlane& out) noexcept { SIRMatrix4x4 inv;if(!sirTryInverse(m,inv)) { return false; }const SIRVec4 q=inv.multiplyColumn(SIRVec4(p.normal.x,p.normal.y,p.normal.z,p.d));return sirTryNormalize(SIRPlane{SIRVec3(q.x,q.y,q.z),q.w},out); }
SIR_FORCEINLINE bool sirIntersectRay(const SIRRay& ray,const SIRAABB& b,SIRRayInterval& interval) noexcept { double lo=interval.tMin,hi=interval.tMax;if(!sirIsValid(ray)||lo<0||!(hi>=lo)) { return false; }for(uint32_t i=0;i<3;++i) { const double d=ray.direction[i],o=ray.origin[i];if(d==0) { if(o<b.min[i]||o>b.max[i]) { return false; }continue; }double a=(double(b.min[i])-o)/d,c=(double(b.max[i])-o)/d;if(a>c) { const double t=a;a=c;c=t; }lo=std::fmax(lo,a);hi=std::fmin(hi,c);if(lo>hi) { return false; } }interval={float(lo),float(hi)};return true; }
SIR_FORCEINLINE bool sirIntersectRay(const SIRRay& r,const SIROBB& b,SIRRayInterval& interval) noexcept { return sirIntersectRay(SIRRay{sirInverseRotate(b.orientation,r.origin-b.center),sirInverseRotate(b.orientation,r.direction)},SIRAABB{-b.extents,b.extents},interval); }
SIR_FORCEINLINE bool sirIntersectRay(const SIRRay& ray,const SIRSphere& s,SIRRayInterval& interval) noexcept { if(!sirIsValid(ray)||!sirIsValid(s)) { return false; }double a=0,b=0,c=-double(s.radius)*s.radius;for(uint32_t i=0;i<3;++i) { const double o=double(ray.origin[i])-s.center[i],d=ray.direction[i];a+=d*d;b+=o*d;c+=o*o; }const double disc=b*b-a*c;if(disc<0) { return false; }const double l=std::sqrt(disc),lo=std::fmax(interval.tMin,(-b-l)/a),hi=std::fmin(interval.tMax,(-b+l)/a);if(lo>hi) { return false; }interval={float(lo),float(hi)};return true; }
SIR_FORCEINLINE bool sirIntersectRay(const SIRRay& r,const SIRPlane& p,SIRRayInterval& interval) noexcept { if(!sirIsValid(r)) { return false; }const double d=sirDot(p.normal,r.direction),s=sirSignedDistance(p,r.origin);if(d==0) { return s==0; }const double t=-s/d;if(t<interval.tMin||t>interval.tMax) { return false; }interval={float(t),float(t)};return true; }
SIR_FORCEINLINE bool sirIntersectRay(const SIRRay& r,const SIRTriangle& t,SIRRayInterval& interval) noexcept { const SIRVec3 a=t.b-t.a,b=t.c-t.a,h=sirCross(r.direction,b);const double det=sirDot(a,h);if(det==0) { return false; }const SIRVec3 s=r.origin-t.a;const double u=sirDot(s,h)/det;if(u<0||u>1) { return false; }const SIRVec3 q=sirCross(s,a);const double v=sirDot(r.direction,q)/det;if(v<0||u+v>1) { return false; }const double x=sirDot(b,q)/det;if(x<interval.tMin||x>interval.tMax) { return false; }interval={float(x),float(x)};return true; }
SIR_FORCEINLINE bool sirContains(const SIRFrustum& f,const SIRVec3& p) noexcept { for(uint32_t i=0;i<6;++i) { if(!(f.nPlaneMask&(1u<<i))) { continue; }const float* a=f.szPlanes[i];if(double(a[0])*p.x+double(a[1])*p.y+double(a[2])*p.z+a[3]<0) { return false; } }return true; }
SIR_FORCEINLINE bool sirCullCandidate(const SIRFrustum& f,const SIRAABB& b) noexcept { for(uint32_t i=0;i<6;++i) { if(!(f.nPlaneMask&(1u<<i))) { continue; }const float* p=f.szPlanes[i];double s=p[3];for(uint32_t j=0;j<3;++j) { s+=double(p[j])*(p[j]>=0?b.max[j]:b.min[j]); }if(s<0) { return false; } }return true; }
SIR_FORCEINLINE bool sirCullCandidate(const SIRFrustum& f,const SIRSphere& b) noexcept { for(uint32_t i=0;i<6;++i) { if(!(f.nPlaneMask&(1u<<i))) { continue; }const float* p=f.szPlanes[i];if(double(p[0])*b.center.x+double(p[1])*b.center.y+double(p[2])*b.center.z+p[3]<-b.radius) { return false; } }return true; }
SIR_FORCEINLINE bool sirIntersectRay(const SIRRay& r,const SIRFrustum& f,SIRRayInterval& interval) noexcept { if(!sirIsValid(r)) { return false; }double lo=interval.tMin,hi=interval.tMax;for(uint32_t i=0;i<6;++i) { if(!(f.nPlaneMask&(1u<<i))) { continue; }const float* p=f.szPlanes[i];double s=p[3],d=0;for(uint32_t j=0;j<3;++j) { s+=double(p[j])*r.origin[j];d+=double(p[j])*r.direction[j]; }if(d==0) { if(s<0) { return false; }continue; }if(d>0) { lo=std::fmax(lo,-s/d); }else { hi=std::fmin(hi,-s/d); }if(lo>hi) { return false; } }interval={float(lo),float(hi)};return true; }
template<typename B> bool sirIntersects(const SIRSegment& s,const B& b) noexcept { if(s.a==s.b) { return false; }SIRRayInterval t{0,1};return sirIntersectRay(SIRRay{s.a,s.b-s.a},b,t); }
SIR_FORCEINLINE bool sirSeparates(const SIRVec3& axis,const SIRVec3* a,uint32_t na,const SIRVec3* b,uint32_t nb) noexcept { if(sirLengthSquared(axis)==0) { return false; }double amin=sirDot(axis,a[0]),amax=amin,bmin=sirDot(axis,b[0]),bmax=bmin;for(uint32_t i=1;i<na;++i) { const double x=sirDot(axis,a[i]);amin=std::fmin(amin,x);amax=std::fmax(amax,x); }for(uint32_t i=1;i<nb;++i) { const double x=sirDot(axis,b[i]);bmin=std::fmin(bmin,x);bmax=std::fmax(bmax,x); }return amax<bmin||bmax<amin; }
SIR_FORCEINLINE void sirCorners(const SIROBB& b,SIRVec3* p) noexcept { for(uint32_t i=0;i<8;++i) { p[i]=b.center+sirRotate(b.orientation,SIRVec3((i&1)?b.extents.x:-b.extents.x,(i&2)?b.extents.y:-b.extents.y,(i&4)?b.extents.z:-b.extents.z)); } }
SIR_FORCEINLINE SIROBB sirAsOBB(const SIRAABB& b) noexcept { return {sirCenter(b),sirExtents(b),SIRQuaternion{}}; }
SIR_FORCEINLINE bool sirIntersects(const SIROBB& a,const SIROBB& b) noexcept { SIRVec3 ca[8],cb[8],aa[3],bb[3];sirCorners(a,ca);sirCorners(b,cb);for(uint32_t i=0;i<3;++i) { SIRVec3 axis;axis[i]=1;aa[i]=sirRotate(a.orientation,axis);bb[i]=sirRotate(b.orientation,axis);if(sirSeparates(aa[i],ca,8,cb,8)||sirSeparates(bb[i],ca,8,cb,8)) { return false; } }for(uint32_t i=0;i<3;++i) { for(uint32_t j=0;j<3;++j) { if(sirSeparates(sirCross(aa[i],bb[j]),ca,8,cb,8)) { return false; } } }return true; }
SIR_FORCEINLINE bool sirIntersects(const SIRAABB& a,const SIROBB& b) noexcept { return sirIntersects(sirAsOBB(a),b); }
SIR_FORCEINLINE bool sirIntersects(const SIROBB& a,const SIRAABB& b) noexcept { return sirIntersects(b,a); }
SIR_FORCEINLINE bool sirIntersects(const SIROBB& b,const SIRTriangle& t) noexcept { SIRVec3 c[8],v[3]={t.a,t.b,t.c},e[3]={t.b-t.a,t.c-t.b,t.a-t.c};sirCorners(b,c);if(sirSeparates(sirCross(e[0],e[1]),c,8,v,3)) { return false; }for(uint32_t i=0;i<3;++i) { SIRVec3 axis;axis[i]=1;axis=sirRotate(b.orientation,axis);if(sirSeparates(axis,c,8,v,3)) { return false; }for(uint32_t j=0;j<3;++j) { if(sirSeparates(sirCross(axis,e[j]),c,8,v,3)) { return false; } } }return true; }
SIR_FORCEINLINE bool sirIntersects(const SIRAABB& b,const SIRTriangle& t) noexcept { return sirIntersects(sirAsOBB(b),t); }
SIR_FORCEINLINE bool sirIntersects(const SIRTriangle& t,const SIRAABB& b) noexcept { return sirIntersects(b,t); }
SIR_FORCEINLINE bool sirIntersects(const SIRTriangle& t,const SIROBB& b) noexcept { return sirIntersects(b,t); }
SIR_FORCEINLINE bool sirIntersects(const SIRTriangle& a,const SIRTriangle& b) noexcept { const SIRVec3 av[3]={a.a,a.b,a.c},bv[3]={b.a,b.b,b.c},ae[3]={a.b-a.a,a.c-a.b,a.a-a.c},be[3]={b.b-b.a,b.c-b.b,b.a-b.c};const SIRVec3 an=sirCross(ae[0],ae[1]),bn=sirCross(be[0],be[1]);if(sirSeparates(an,av,3,bv,3)||sirSeparates(bn,av,3,bv,3)) { return false; }for(uint32_t i=0;i<3;++i) { if(sirSeparates(sirCross(an,ae[i]),av,3,bv,3)||sirSeparates(sirCross(bn,be[i]),av,3,bv,3)) { return false; }for(uint32_t j=0;j<3;++j) { if(sirSeparates(sirCross(ae[i],be[j]),av,3,bv,3)) { return false; } } }return sirIntersects(sirBounds(a),sirBounds(b)); }
SIR_FORCEINLINE bool sirIntersects(const SIRFrustum& f,const SIRTriangle& t) noexcept { SIRVec3 a[12],b[12];a[0]=t.a;a[1]=t.b;a[2]=t.c;uint32_t n=3;for(uint32_t i=0;i<6;++i) { if(!(f.nPlaneMask&(1u<<i))) { continue; }uint32_t k=0;const float* p=f.szPlanes[i];const SIRPlane plane{SIRVec3(p[0],p[1],p[2]),p[3]};for(uint32_t j=0;j<n;++j) { const SIRVec3& x=a[j];const SIRVec3& y=a[(j+1)%n];const float dx=sirSignedDistance(plane,x),dy=sirSignedDistance(plane,y);if(dx>=0) { b[k++]=x; }if((dx<0)!=(dy<0)) { b[k++]=x+(y-x)*(dx/(dx-dy)); } }if(k==0) { return false; }n=k;for(uint32_t j=0;j<n;++j) { a[j]=b[j]; } }return true; }
SIR_FORCEINLINE bool sirIntersects(const SIRTriangle& t,const SIRFrustum& f) noexcept { return sirIntersects(f,t); }
// Halfspace feasibility by testing intersections of three supporting planes.
// For bounded boxes, a nonempty intersection has a vertex; unbounded frusta
// are handled by a separate nearest-point feasibility search below.
SIR_FORCEINLINE bool sirPlaneTriple(const SIRPlane& a,const SIRPlane& b,const SIRPlane& c,SIRVec3& out) noexcept { const SIRVec3 u=sirCross(b.normal,c.normal),v=sirCross(c.normal,a.normal),w=sirCross(a.normal,b.normal);const float d=sirDot(a.normal,u);if(d==0) { return false; }out=(u*(-a.d)+v*(-b.d)+w*(-c.d))/d;return sirAll(sirIsFinite(out),3); }
SIR_FORCEINLINE bool sirHalfspaceContains(const SIRPlane* p,uint32_t n,const SIRVec3& x) noexcept { for(uint32_t i=0;i<n;++i) { const double d=double(p[i].normal.x)*x.x+double(p[i].normal.y)*x.y+double(p[i].normal.z)*x.z+p[i].d;if(d<-1e-6*(1+std::fabs(p[i].d)+std::fabs(x.x)+std::fabs(x.y)+std::fabs(x.z))) { return false; } }return true; }
SIR_FORCEINLINE uint32_t sirFrustumPlanes(const SIRFrustum& f,SIRPlane* p) noexcept { uint32_t n=0;for(uint32_t i=0;i<6;++i) { if(f.nPlaneMask&(1u<<i)) { p[n++]={SIRVec3(f.szPlanes[i][0],f.szPlanes[i][1],f.szPlanes[i][2]),f.szPlanes[i][3]}; } }return n; }
SIR_FORCEINLINE double sirDistanceToHalfspaces(const SIRPlane* p,uint32_t n,const SIRVec3& x) noexcept { if(sirHalfspaceContains(p,n,x)) { return 0; }double best=std::numeric_limits<double>::infinity();for(uint32_t i=0;i<n;++i) { const SIRVec3 q=sirClosestPoint(p[i],x);if(sirHalfspaceContains(p,n,q)) { best=std::fmin(best,sirDistanceSquaredDouble(q,x)); }for(uint32_t j=i+1;j<n;++j) { const float d=sirDot(p[i].normal,p[j].normal),den=1-d*d;if(den>0) { const float a=sirSignedDistance(p[i],x),b=sirSignedDistance(p[j],x);const SIRVec3 y=x-p[i].normal*((a-d*b)/den)-p[j].normal*((b-d*a)/den);if(sirHalfspaceContains(p,n,y)) { best=std::fmin(best,sirDistanceSquaredDouble(y,x)); } }for(uint32_t k=j+1;k<n;++k) { SIRVec3 y;if(sirPlaneTriple(p[i],p[j],p[k],y)&&sirHalfspaceContains(p,n,y)) { best=std::fmin(best,sirDistanceSquaredDouble(y,x)); } } } }return best; }
SIR_FORCEINLINE bool sirIntersects(const SIRFrustum& f,const SIRSphere& s) noexcept { SIRPlane p[6];const uint32_t n=sirFrustumPlanes(f,p);return sirDistanceToHalfspaces(p,n,s.center)<=double(s.radius)*s.radius; }
SIR_FORCEINLINE bool sirIntersects(const SIRSphere& s,const SIRFrustum& f) noexcept { return sirIntersects(f,s); }
SIR_FORCEINLINE bool sirIntersects(const SIRFrustum& f,const SIROBB& b) noexcept { SIRPlane p[12];uint32_t n=sirFrustumPlanes(f,p);for(uint32_t i=0;i<3;++i) { SIRVec3 axis;axis[i]=1;axis=sirRotate(b.orientation,axis);p[n++]={axis,b.extents[i]-sirDot(axis,b.center)};p[n++]={-axis,b.extents[i]+sirDot(axis,b.center)}; }return std::isfinite(sirDistanceToHalfspaces(p,n,b.center)); }
SIR_FORCEINLINE bool sirIntersects(const SIRFrustum& f,const SIRAABB& b) noexcept { return sirIntersects(f,sirAsOBB(b)); }
SIR_FORCEINLINE bool sirIntersects(const SIRAABB& b,const SIRFrustum& f) noexcept { return sirIntersects(f,b); }
SIR_FORCEINLINE bool sirIntersects(const SIROBB& b,const SIRFrustum& f) noexcept { return sirIntersects(f,b); }
SIR_FORCEINLINE bool sirIntersects(const SIRFrustum& a,const SIRFrustum& b) noexcept { SIRPlane p[12];uint32_t n=sirFrustumPlanes(a,p);n+=sirFrustumPlanes(b,p+n);return std::isfinite(sirDistanceToHalfspaces(p,n,SIRVec3{})); }
SIR_FORCEINLINE bool sirTryTransformBounds(const SIRMatrix4x4& m,const SIRAABB& b,SIRAABB& out) noexcept { if(m.m[0][3]!=0||m.m[1][3]!=0||m.m[2][3]!=0||m.m[3][3]!=1) { return false; }SIRAABB o;for(uint32_t i=0;i<3;++i) { double lo=m.m[3][i],hi=lo;for(uint32_t j=0;j<3;++j) { const double x=double(m.m[j][i])*b.min[j],y=double(m.m[j][i])*b.max[j];lo+=std::fmin(x,y);hi+=std::fmax(x,y); }o.min[i]=float(lo);o.max[i]=float(hi);if(double(o.min[i])>lo) { o.min[i]=std::nextafter(o.min[i],-std::numeric_limits<float>::infinity()); }if(double(o.max[i])<hi) { o.max[i]=std::nextafter(o.max[i],std::numeric_limits<float>::infinity()); } }if(!sirIsValid(o)) { return false; }out=o;return true; }

#endif
