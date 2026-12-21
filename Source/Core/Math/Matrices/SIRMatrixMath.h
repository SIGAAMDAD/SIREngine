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

#ifndef __SIR_MATRIXMATH_H__
#define __SIR_MATRIXMATH_H__

#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif
#include <Core/Math/SIRQuaternion.h>
#include <Core/Math/Matrices/SIRMatrix2x2.h>
#include <Core/Math/Matrices/SIRMatrix3x3.h>
#include <Core/Math/Matrices/SIRMatrix3x4.h>
#include <Core/Math/Matrices/SIRMatrix4x3.h>
#include <Core/Math/Matrices/SIRMatrix4x4.h>

template<typename M> constexpr uint32_t sirMatrixRows(void) noexcept;
template<typename M> constexpr uint32_t sirMatrixColumns(void) noexcept;
template<> constexpr uint32_t sirMatrixRows<SIRMatrix2x2>(void) noexcept { return 2; }
template<> constexpr uint32_t sirMatrixColumns<SIRMatrix2x2>(void) noexcept { return 2; }
template<> constexpr uint32_t sirMatrixRows<SIRMatrix3x3>(void) noexcept { return 3; }
template<> constexpr uint32_t sirMatrixColumns<SIRMatrix3x3>(void) noexcept { return 3; }
template<> constexpr uint32_t sirMatrixRows<SIRMatrix3x4>(void) noexcept { return 3; }
template<> constexpr uint32_t sirMatrixColumns<SIRMatrix3x4>(void) noexcept { return 4; }
template<> constexpr uint32_t sirMatrixRows<SIRMatrix4x3>(void) noexcept { return 4; }
template<> constexpr uint32_t sirMatrixColumns<SIRMatrix4x3>(void) noexcept { return 3; }
template<> constexpr uint32_t sirMatrixRows<SIRMatrix4x4>(void) noexcept { return 4; }
template<> constexpr uint32_t sirMatrixColumns<SIRMatrix4x4>(void) noexcept { return 4; }
template<typename M> constexpr M sirLoadMatrix(const float* p) noexcept { M m(0);for(uint32_t r=0;r<sirMatrixRows<M>();++r) { for(uint32_t c=0;c<sirMatrixColumns<M>();++c) { m.m[r][c]=p[r*sirMatrixColumns<M>()+c]; } } return m; }
template<typename M> constexpr void sirStoreMatrix(float* p,const M& m) noexcept { for(uint32_t r=0;r<sirMatrixRows<M>();++r) { for(uint32_t c=0;c<sirMatrixColumns<M>();++c) { p[r*sirMatrixColumns<M>()+c]=m.m[r][c]; } } }
template<typename M> bool sirMatrixEqual(const M& a,const M& b,float eps=0,float rel=0) noexcept { for(uint32_t r=0;r<sirMatrixRows<M>();++r) { for(uint32_t c=0;c<sirMatrixColumns<M>();++c) { if(!sirNearEqual(a.m[r][c],b.m[r][c],eps,rel)) { return false; } } } return true; }
template<typename M> bool sirIsIdentity(const M& a) noexcept { return sirMatrixEqual(a,M(1)); }
template<typename M> float sirDeterminant(const M& a) noexcept { return a.determinant(); }
template<typename M> bool sirTryInverse(const M& a,M& out,float eps=1e-6f) noexcept
{
 constexpr uint32_t N=sirMatrixRows<M>();static_assert(N==sirMatrixColumns<M>(),"square matrix");
 double x[N][2*N]{};double scale[N]{};
 for(uint32_t r=0;r<N;++r) { for(uint32_t c=0;c<N;++c) { x[r][c]=a.m[r][c];if(!std::isfinite(x[r][c])) { return false; } scale[r]=std::fmax(scale[r],std::fabs(x[r][c])); } if(scale[r]==0) { return false; } x[r][N+r]=1; }
 for(uint32_t c=0;c<N;++c) { uint32_t pivot=c;for(uint32_t r=c+1;r<N;++r) { if(std::fabs(x[r][c])/scale[r]>std::fabs(x[pivot][c])/scale[pivot]) { pivot=r; } } if(std::fabs(x[pivot][c])<=eps*scale[pivot]) { return false; } if(pivot!=c) { for(uint32_t j=0;j<2*N;++j) { const double t=x[c][j];x[c][j]=x[pivot][j];x[pivot][j]=t; } const double t=scale[c];scale[c]=scale[pivot];scale[pivot]=t; } const double d=x[c][c];for(uint32_t j=0;j<2*N;++j) { x[c][j]/=d; } for(uint32_t r=0;r<N;++r) { if(r==c) { continue; } const double f=x[r][c];for(uint32_t j=0;j<2*N;++j) { x[r][j]-=f*x[c][j]; } } }
 M result(0);for(uint32_t r=0;r<N;++r) { for(uint32_t c=0;c<N;++c) { const float v=float(x[r][c+N]);if(!std::isfinite(v)) { return false; } result.m[r][c]=v; } } out=result;return true;
}
template<typename M> bool sirTryInverseTranspose(const M& a,M& out,float eps=1e-6f) noexcept { M m; if(!sirTryInverse(a,m,eps)) { return false; } out=m.transposed();return true; }
constexpr SIRMatrix2x2 sirTranspose(const SIRMatrix2x2& a) noexcept { SIRMatrix2x2 out(0);for(uint32_t i=0;i<2;++i) { for(uint32_t j=0;j<2;++j) { out.m[j][i]=a.m[i][j]; } } return out; }
SIR_FORCEINLINE bool sirIsFinite(const SIRMatrix2x2& a) noexcept { for(uint32_t i=0;i<2;++i) { for(uint32_t j=0;j<2;++j) { if(!sirIsFinite(a.m[i][j])) { return false; } } } return true; }
SIR_FORCEINLINE bool sirIsNaN(const SIRMatrix2x2& a) noexcept { for(uint32_t i=0;i<2;++i) { for(uint32_t j=0;j<2;++j) { if(sirIsNaN(a.m[i][j])) { return true; } } } return false; }
SIR_FORCEINLINE bool sirIsInf(const SIRMatrix2x2& a) noexcept { for(uint32_t i=0;i<2;++i) { for(uint32_t j=0;j<2;++j) { if(sirIsInf(a.m[i][j])) { return true; } } } return false; }
constexpr SIRVec2 sirMultiply(const SIRMatrix2x2& a,const SIRVec2& b) noexcept { SIRVec2 o;for(uint32_t i=0;i<2;++i) { for(uint32_t j=0;j<2;++j) { o[i]+=a.m[i][j]*b[j]; } } return o; }
constexpr SIRMatrix2x2 sirOuterProduct(const SIRVec2& a,const SIRVec2& b) noexcept { SIRMatrix2x2 o(0);for(uint32_t i=0;i<2;++i) { for(uint32_t j=0;j<2;++j) { o.m[i][j]=a[i]*b[j]; } } return o; }
constexpr SIRMatrix2x2 sirMultiply(const SIRMatrix2x2& a,const SIRMatrix2x2& b) noexcept { SIRMatrix2x2 o(0);for(uint32_t i=0;i<2;++i) { for(uint32_t j=0;j<2;++j) { for(uint32_t k=0;k<2;++k) { o.m[i][j]+=a.m[i][k]*b.m[k][j]; } } } return o; }
constexpr SIRMatrix3x3 sirTranspose(const SIRMatrix3x3& a) noexcept { SIRMatrix3x3 out(0);for(uint32_t i=0;i<3;++i) { for(uint32_t j=0;j<3;++j) { out.m[j][i]=a.m[i][j]; } } return out; }
SIR_FORCEINLINE bool sirIsFinite(const SIRMatrix3x3& a) noexcept { for(uint32_t i=0;i<3;++i) { for(uint32_t j=0;j<3;++j) { if(!sirIsFinite(a.m[i][j])) { return false; } } } return true; }
SIR_FORCEINLINE bool sirIsNaN(const SIRMatrix3x3& a) noexcept { for(uint32_t i=0;i<3;++i) { for(uint32_t j=0;j<3;++j) { if(sirIsNaN(a.m[i][j])) { return true; } } } return false; }
SIR_FORCEINLINE bool sirIsInf(const SIRMatrix3x3& a) noexcept { for(uint32_t i=0;i<3;++i) { for(uint32_t j=0;j<3;++j) { if(sirIsInf(a.m[i][j])) { return true; } } } return false; }
constexpr SIRVec3 sirMultiply(const SIRMatrix3x3& a,const SIRVec3& b) noexcept { SIRVec3 o;for(uint32_t i=0;i<3;++i) { for(uint32_t j=0;j<3;++j) { o[i]+=a.m[i][j]*b[j]; } } return o; }
constexpr SIRMatrix3x3 sirOuterProduct(const SIRVec3& a,const SIRVec3& b) noexcept { SIRMatrix3x3 o(0);for(uint32_t i=0;i<3;++i) { for(uint32_t j=0;j<3;++j) { o.m[i][j]=a[i]*b[j]; } } return o; }
constexpr SIRMatrix3x3 sirMultiply(const SIRMatrix3x3& a,const SIRMatrix3x3& b) noexcept { SIRMatrix3x3 o(0);for(uint32_t i=0;i<3;++i) { for(uint32_t j=0;j<3;++j) { for(uint32_t k=0;k<3;++k) { o.m[i][j]+=a.m[i][k]*b.m[k][j]; } } } return o; }
constexpr SIRMatrix3x4 sirMultiply(const SIRMatrix3x3& a,const SIRMatrix3x4& b) noexcept { SIRMatrix3x4 o(0);for(uint32_t i=0;i<3;++i) { for(uint32_t j=0;j<4;++j) { for(uint32_t k=0;k<3;++k) { o.m[i][j]+=a.m[i][k]*b.m[k][j]; } } } return o; }
constexpr SIRMatrix3x4 operator*(const SIRMatrix3x3& a,const SIRMatrix3x4& b) noexcept { return sirMultiply(a,b); }
constexpr SIRMatrix4x3 sirTranspose(const SIRMatrix3x4& a) noexcept { SIRMatrix4x3 out(0);for(uint32_t i=0;i<3;++i) { for(uint32_t j=0;j<4;++j) { out.m[j][i]=a.m[i][j]; } } return out; }
SIR_FORCEINLINE bool sirIsFinite(const SIRMatrix3x4& a) noexcept { for(uint32_t i=0;i<3;++i) { for(uint32_t j=0;j<4;++j) { if(!sirIsFinite(a.m[i][j])) { return false; } } } return true; }
SIR_FORCEINLINE bool sirIsNaN(const SIRMatrix3x4& a) noexcept { for(uint32_t i=0;i<3;++i) { for(uint32_t j=0;j<4;++j) { if(sirIsNaN(a.m[i][j])) { return true; } } } return false; }
SIR_FORCEINLINE bool sirIsInf(const SIRMatrix3x4& a) noexcept { for(uint32_t i=0;i<3;++i) { for(uint32_t j=0;j<4;++j) { if(sirIsInf(a.m[i][j])) { return true; } } } return false; }
constexpr SIRVec3 sirMultiply(const SIRMatrix3x4& a,const SIRVec4& b) noexcept { SIRVec3 o;for(uint32_t i=0;i<3;++i) { for(uint32_t j=0;j<4;++j) { o[i]+=a.m[i][j]*b[j]; } } return o; }
constexpr SIRMatrix3x4 sirOuterProduct(const SIRVec3& a,const SIRVec4& b) noexcept { SIRMatrix3x4 o(0);for(uint32_t i=0;i<3;++i) { for(uint32_t j=0;j<4;++j) { o.m[i][j]=a[i]*b[j]; } } return o; }
constexpr SIRMatrix3x3 sirMultiply(const SIRMatrix3x4& a,const SIRMatrix4x3& b) noexcept { SIRMatrix3x3 o(0);for(uint32_t i=0;i<3;++i) { for(uint32_t j=0;j<3;++j) { for(uint32_t k=0;k<4;++k) { o.m[i][j]+=a.m[i][k]*b.m[k][j]; } } } return o; }
constexpr SIRMatrix3x3 operator*(const SIRMatrix3x4& a,const SIRMatrix4x3& b) noexcept { return sirMultiply(a,b); }
constexpr SIRMatrix3x4 sirMultiply(const SIRMatrix3x4& a,const SIRMatrix4x4& b) noexcept { SIRMatrix3x4 o(0);for(uint32_t i=0;i<3;++i) { for(uint32_t j=0;j<4;++j) { for(uint32_t k=0;k<4;++k) { o.m[i][j]+=a.m[i][k]*b.m[k][j]; } } } return o; }
constexpr SIRMatrix3x4 operator*(const SIRMatrix3x4& a,const SIRMatrix4x4& b) noexcept { return sirMultiply(a,b); }
constexpr SIRMatrix3x4 sirTranspose(const SIRMatrix4x3& a) noexcept { SIRMatrix3x4 out(0);for(uint32_t i=0;i<4;++i) { for(uint32_t j=0;j<3;++j) { out.m[j][i]=a.m[i][j]; } } return out; }
SIR_FORCEINLINE bool sirIsFinite(const SIRMatrix4x3& a) noexcept { for(uint32_t i=0;i<4;++i) { for(uint32_t j=0;j<3;++j) { if(!sirIsFinite(a.m[i][j])) { return false; } } } return true; }
SIR_FORCEINLINE bool sirIsNaN(const SIRMatrix4x3& a) noexcept { for(uint32_t i=0;i<4;++i) { for(uint32_t j=0;j<3;++j) { if(sirIsNaN(a.m[i][j])) { return true; } } } return false; }
SIR_FORCEINLINE bool sirIsInf(const SIRMatrix4x3& a) noexcept { for(uint32_t i=0;i<4;++i) { for(uint32_t j=0;j<3;++j) { if(sirIsInf(a.m[i][j])) { return true; } } } return false; }
constexpr SIRVec4 sirMultiply(const SIRMatrix4x3& a,const SIRVec3& b) noexcept { SIRVec4 o;for(uint32_t i=0;i<4;++i) { for(uint32_t j=0;j<3;++j) { o[i]+=a.m[i][j]*b[j]; } } return o; }
constexpr SIRMatrix4x3 sirOuterProduct(const SIRVec4& a,const SIRVec3& b) noexcept { SIRMatrix4x3 o(0);for(uint32_t i=0;i<4;++i) { for(uint32_t j=0;j<3;++j) { o.m[i][j]=a[i]*b[j]; } } return o; }
constexpr SIRMatrix4x3 sirMultiply(const SIRMatrix4x3& a,const SIRMatrix3x3& b) noexcept { SIRMatrix4x3 o(0);for(uint32_t i=0;i<4;++i) { for(uint32_t j=0;j<3;++j) { for(uint32_t k=0;k<3;++k) { o.m[i][j]+=a.m[i][k]*b.m[k][j]; } } } return o; }
constexpr SIRMatrix4x3 operator*(const SIRMatrix4x3& a,const SIRMatrix3x3& b) noexcept { return sirMultiply(a,b); }
constexpr SIRMatrix4x4 sirMultiply(const SIRMatrix4x3& a,const SIRMatrix3x4& b) noexcept { SIRMatrix4x4 o(0);for(uint32_t i=0;i<4;++i) { for(uint32_t j=0;j<4;++j) { for(uint32_t k=0;k<3;++k) { o.m[i][j]+=a.m[i][k]*b.m[k][j]; } } } return o; }
constexpr SIRMatrix4x4 operator*(const SIRMatrix4x3& a,const SIRMatrix3x4& b) noexcept { return sirMultiply(a,b); }
constexpr SIRMatrix4x4 sirTranspose(const SIRMatrix4x4& a) noexcept { SIRMatrix4x4 out(0);for(uint32_t i=0;i<4;++i) { for(uint32_t j=0;j<4;++j) { out.m[j][i]=a.m[i][j]; } } return out; }
SIR_FORCEINLINE bool sirIsFinite(const SIRMatrix4x4& a) noexcept { for(uint32_t i=0;i<4;++i) { for(uint32_t j=0;j<4;++j) { if(!sirIsFinite(a.m[i][j])) { return false; } } } return true; }
SIR_FORCEINLINE bool sirIsNaN(const SIRMatrix4x4& a) noexcept { for(uint32_t i=0;i<4;++i) { for(uint32_t j=0;j<4;++j) { if(sirIsNaN(a.m[i][j])) { return true; } } } return false; }
SIR_FORCEINLINE bool sirIsInf(const SIRMatrix4x4& a) noexcept { for(uint32_t i=0;i<4;++i) { for(uint32_t j=0;j<4;++j) { if(sirIsInf(a.m[i][j])) { return true; } } } return false; }
constexpr SIRVec4 sirMultiply(const SIRMatrix4x4& a,const SIRVec4& b) noexcept { SIRVec4 o;for(uint32_t i=0;i<4;++i) { for(uint32_t j=0;j<4;++j) { o[i]+=a.m[i][j]*b[j]; } } return o; }
constexpr SIRMatrix4x4 sirOuterProduct(const SIRVec4& a,const SIRVec4& b) noexcept { SIRMatrix4x4 o(0);for(uint32_t i=0;i<4;++i) { for(uint32_t j=0;j<4;++j) { o.m[i][j]=a[i]*b[j]; } } return o; }
constexpr SIRMatrix4x3 sirMultiply(const SIRMatrix4x4& a,const SIRMatrix4x3& b) noexcept { SIRMatrix4x3 o(0);for(uint32_t i=0;i<4;++i) { for(uint32_t j=0;j<3;++j) { for(uint32_t k=0;k<4;++k) { o.m[i][j]+=a.m[i][k]*b.m[k][j]; } } } return o; }
constexpr SIRMatrix4x3 operator*(const SIRMatrix4x4& a,const SIRMatrix4x3& b) noexcept { return sirMultiply(a,b); }
constexpr SIRMatrix4x4 sirMultiply(const SIRMatrix4x4& a,const SIRMatrix4x4& b) noexcept { SIRMatrix4x4 o(0);for(uint32_t i=0;i<4;++i) { for(uint32_t j=0;j<4;++j) { for(uint32_t k=0;k<4;++k) { o.m[i][j]+=a.m[i][k]*b.m[k][j]; } } } return o; }
SIR_FORCEINLINE SIRMatrix4x4 sirQuaternionToMatrix(const SIRQuaternion& q) noexcept { const float x=q.x,y=q.y,z=q.z,w=q.w;return SIRMatrix4x4(1-2*(y*y+z*z),2*(x*y-z*w),2*(x*z+y*w),0,2*(x*y+z*w),1-2*(x*x+z*z),2*(y*z-x*w),0,2*(x*z-y*w),2*(y*z+x*w),1-2*(x*x+y*y),0,0,0,0,1).transposed(); }
SIR_FORCEINLINE SIRQuaternion sirQuaternionFromMatrix(const SIRMatrix4x4& matrix) noexcept { const SIRMatrix4x4 m=matrix.transposed();SIRQuaternion q;const float t=m.m[0][0]+m.m[1][1]+m.m[2][2]; if(t>0) { const float s=2*std::sqrt(t+1);q=SIRQuaternion((m.m[2][1]-m.m[1][2])/s,(m.m[0][2]-m.m[2][0])/s,(m.m[1][0]-m.m[0][1])/s,s*0.25f); } else { uint32_t i=0;if(m.m[1][1]>m.m[i][i]) { i=1; } if(m.m[2][2]>m.m[i][i]) { i=2; } const uint32_t j=(i+1)%3,k=(i+2)%3;const float s=2*std::sqrt(1+m.m[i][i]-m.m[j][j]-m.m[k][k]);q[i]=s*0.25f;q[j]=(m.m[j][i]+m.m[i][j])/s;q[k]=(m.m[k][i]+m.m[i][k])/s;q.w=(m.m[k][j]-m.m[j][k])/s; } return sirNormalize(q); }
SIR_FORCEINLINE SIRVec3 sirQuaternionToEuler(const SIRQuaternion& q) noexcept { const SIRMatrix4x4 m=sirQuaternionToMatrix(q).transposed();const float y=std::asin(sirClamp(-m.m[2][0],-1.0f,1.0f));if(std::fabs(m.m[2][0])>0.999999f) { return SIRVec3(0,y,std::atan2(-m.m[0][1],m.m[1][1])); } return SIRVec3(std::atan2(m.m[2][1],m.m[2][2]),y,std::atan2(m.m[1][0],m.m[0][0])); }
SIR_FORCEINLINE SIRMatrix4x4 sirComposeTRS(const SIRVec3& p,const SIRQuaternion& q,const SIRVec3& s) noexcept { return SIRMatrix4x4::scaling(s)*sirQuaternionToMatrix(q)*SIRMatrix4x4::translation(p); }
struct SIRQuaternionTransform { SIRVec3 position;SIRQuaternion rotation;SIRVec3 scale{1,1,1}; };
SIR_FORCEINLINE bool sirTryDecomposeTRS(const SIRMatrix4x4& m,SIRQuaternionTransform& out,float eps=1e-5f) noexcept { if(!sirIsFinite(m)) { return false; } if(std::fabs(m.m[0][3])+std::fabs(m.m[1][3])+std::fabs(m.m[2][3])+std::fabs(m.m[3][3]-1)>eps) { return false; } SIRVec3 v[3]={SIRVec3(m.m[0][0],m.m[0][1],m.m[0][2]),SIRVec3(m.m[1][0],m.m[1][1],m.m[1][2]),SIRVec3(m.m[2][0],m.m[2][1],m.m[2][2])};SIRQuaternionTransform o;o.position=SIRVec3(m.m[3][0],m.m[3][1],m.m[3][2]);for(uint32_t i=0;i<3;++i) { o.scale[i]=sirLength(v[i]);if(!(o.scale[i]>0)||!std::isfinite(o.scale[i])) { return false; } v[i]/=o.scale[i]; } if(std::fabs(sirDot(v[0],v[1]))>eps||std::fabs(sirDot(v[0],v[2]))>eps||std::fabs(sirDot(v[1],v[2]))>eps) { return false; } if(sirDot(sirCross(v[0],v[1]),v[2])<0) { v[0]=-v[0];o.scale.x=-o.scale.x; } SIRMatrix4x4 r;for(uint32_t i=0;i<3;++i) { for(uint32_t j=0;j<3;++j) { r.m[i][j]=v[i][j]; } } o.rotation=sirQuaternionFromMatrix(r);out=o;return true; }
SIR_FORCEINLINE SIRVec3 sirTransformPoint(const SIRMatrix4x4& m,const SIRVec3& v) noexcept { return m.transformPoint(v); }
SIR_FORCEINLINE SIRVec3 sirTransformVector(const SIRMatrix4x4& m,const SIRVec3& v) noexcept { return m.transformVector(v); }
SIR_FORCEINLINE SIRVec4 sirTransformHomogeneous(const SIRMatrix4x4& m,const SIRVec4& v) noexcept { return v*m; }
SIR_FORCEINLINE bool sirTryTransformNormal(const SIRMatrix4x4& m,const SIRVec3& v,SIRVec3& out) noexcept { SIRMatrix3x3 linear(0);for(uint32_t i=0;i<3;++i) { for(uint32_t j=0;j<3;++j) { linear.m[i][j]=m.m[i][j]; } } SIRMatrix3x3 inv;if(!sirTryInverseTranspose(linear,inv)) { return false; } return sirTryNormalize(v*inv,out); }
SIR_FORCEINLINE bool sirTryProjectPoint(const SIRMatrix4x4& m,const SIRVec3& v,SIRVec3& out) noexcept { const SIRVec4 h=SIRVec4(v.x,v.y,v.z,1)*m;if(h.w==0||!std::isfinite(h.w)) { return false; } const SIRVec3 p(h.x/h.w,h.y/h.w,h.z/h.w);if(!sirAll(sirIsFinite(p),3)) { return false; } out=p;return true; }
SIR_FORCEINLINE SIRMatrix4x4 sirReflectionMatrix(const SIRVec3& n,float d) noexcept { SIRMatrix4x4 m;for(uint32_t r=0;r<3;++r) { for(uint32_t c=0;c<3;++c) { m.m[r][c]-=2*n[r]*n[c]; } m.m[3][r]=-2*d*n[r]; } return m; }
constexpr SIRMatrix2x2 sirMultiplyTranspose(const SIRMatrix2x2& a,const SIRMatrix2x2& b) noexcept { return sirTranspose(sirMultiply(a,b)); }
constexpr SIRMatrix3x3 sirMultiplyTranspose(const SIRMatrix3x3& a,const SIRMatrix3x3& b) noexcept { return sirTranspose(sirMultiply(a,b)); }
constexpr SIRMatrix4x3 sirMultiplyTranspose(const SIRMatrix3x3& a,const SIRMatrix3x4& b) noexcept { return sirTranspose(sirMultiply(a,b)); }
constexpr SIRMatrix3x3 sirMultiplyTranspose(const SIRMatrix3x4& a,const SIRMatrix4x3& b) noexcept { return sirTranspose(sirMultiply(a,b)); }
constexpr SIRMatrix4x3 sirMultiplyTranspose(const SIRMatrix3x4& a,const SIRMatrix4x4& b) noexcept { return sirTranspose(sirMultiply(a,b)); }
constexpr SIRMatrix3x4 sirMultiplyTranspose(const SIRMatrix4x3& a,const SIRMatrix3x3& b) noexcept { return sirTranspose(sirMultiply(a,b)); }
constexpr SIRMatrix4x4 sirMultiplyTranspose(const SIRMatrix4x3& a,const SIRMatrix3x4& b) noexcept { return sirTranspose(sirMultiply(a,b)); }
constexpr SIRMatrix3x4 sirMultiplyTranspose(const SIRMatrix4x4& a,const SIRMatrix4x3& b) noexcept { return sirTranspose(sirMultiply(a,b)); }
constexpr SIRMatrix4x4 sirMultiplyTranspose(const SIRMatrix4x4& a,const SIRMatrix4x4& b) noexcept { return sirTranspose(sirMultiply(a,b)); }

// Componentwise multiply / divide (all matrix types).
template<typename M> constexpr M sirCompMult(const M& a,const M& b) noexcept { M o(0);for(uint32_t r=0;r<sirMatrixRows<M>();++r) { for(uint32_t c=0;c<sirMatrixColumns<M>();++c) { o.m[r][c]=a.m[r][c]*b.m[r][c]; } } return o; }
template<typename M> constexpr M sirCompDiv(const M& a,const M& b) noexcept { M o(0);for(uint32_t r=0;r<sirMatrixRows<M>();++r) { for(uint32_t c=0;c<sirMatrixColumns<M>();++c) { o.m[r][c]=a.m[r][c]/b.m[r][c]; } } return o; }

#endif
