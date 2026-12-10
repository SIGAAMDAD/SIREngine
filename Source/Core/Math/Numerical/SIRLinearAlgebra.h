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

#ifndef __SIR_LINEAR_ALGEBRA_H__
#define __SIR_LINEAR_ALGEBRA_H__
#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif
#include <Core/Math/Matrices/SIRMatrixBase.h>
#include <Core/Math/SIRMathTraits.h>
#include <cmath>
#include <limits>

template<typename T,uint32_t N> struct SIRLUFactor
{
 SIRMatrixBase<void,N,N,T> factors;
 uint32_t szPermutation[N];
 int nParity=1;
};

template<typename T,uint32_t N> bool factorLU(const SIRMatrixBase<void,N,N,T>& rA,SIRLUFactor<T,N>& rOut) noexcept
{
 static_assert(std::is_floating_point<T>::value,"floating matrix required");
 SIRLUFactor<T,N> result{};
 result.factors=rA;
 for (uint32_t i=0;i<N;++i) { result.szPermutation[i]=i; }
 for (uint32_t k=0;k<N;++k) {
  uint32_t iPivot=k;
  T fMax=0;
  for (uint32_t i=k;i<N;++i) {
   const T fValue=std::fabs(result.factors[i][k]);
   if (!std::isfinite(fValue)) { return false; }
   if (fValue>fMax) { fMax=fValue; iPivot=i; }
  }
  if (fMax==0) { return false; }
  if (iPivot!=k) {
   for (uint32_t j=0;j<N;++j) { const T fTemp=result.factors[k][j]; result.factors[k][j]=result.factors[iPivot][j]; result.factors[iPivot][j]=fTemp; }
   const uint32_t iTemp=result.szPermutation[k]; result.szPermutation[k]=result.szPermutation[iPivot]; result.szPermutation[iPivot]=iTemp; result.nParity=-result.nParity;
  }
  for (uint32_t i=k+1;i<N;++i) {
   result.factors[i][k]/=result.factors[k][k];
   for (uint32_t j=k+1;j<N;++j) { result.factors[i][j]-=result.factors[i][k]*result.factors[k][j]; }
  }
 }
 for (uint32_t i=0;i<N;++i) { for (uint32_t j=0;j<N;++j) { if (!std::isfinite(result.factors[i][j])) { return false; } } }
 rOut=result; return true;
}

template<typename T,uint32_t N> bool solveLU(const SIRLUFactor<T,N>& rFactor,const SIRVecBase<T,size_t(N)>& rB,SIRVecBase<T,size_t(N)>& rOut) noexcept
{
 SIRVecBase<T,N> result{};
 for (uint32_t i=0;i<N;++i) {
  if (rFactor.szPermutation[i]>=N) { return false; }
  T fValue=rB[rFactor.szPermutation[i]];
  for (uint32_t j=0;j<i;++j) { fValue-=rFactor.factors[i][j]*result[j]; }
  result[i]=fValue;
 }
 for (uint32_t i=N;i-- >0;) {
  T fValue=result[i];
  for (uint32_t j=i+1;j<N;++j) { fValue-=rFactor.factors[i][j]*result[j]; }
  if (rFactor.factors[i][i]==0) { return false; }
  result[i]=fValue/rFactor.factors[i][i];
  if (!std::isfinite(result[i])) { return false; }
 }
 rOut=result; return true;
}

template<typename T,uint32_t R,uint32_t C> struct SIRQRFactor
{
 SIRMatrixBase<void,R,C,T> q;
 SIRMatrixBase<void,C,C,T> r;
};

template<typename T,uint32_t R,uint32_t C> bool factorQR(const SIRMatrixBase<void,R,C,T>& rA,SIRQRFactor<T,R,C>& rOut) noexcept
{
 static_assert(R>=C && std::is_floating_point<T>::value,"thin QR requires a tall floating matrix");
 SIRQRFactor<T,R,C> result{};
 for (uint32_t k=0;k<C;++k) {
  SIRVecBase<T,R> column{};
  T fOriginal=0;
  for (uint32_t i=0;i<R;++i) { column[i]=rA[i][k]; fOriginal=std::hypot(fOriginal,column[i]); }
  if (!std::isfinite(fOriginal)) { return false; }
  for (uint32_t pass=0;pass<2;++pass) {
   for (uint32_t j=0;j<k;++j) {
    T fDot=0;
    for (uint32_t i=0;i<R;++i) { fDot+=result.q[i][j]*column[i]; }
    result.r[j][k]+=fDot;
    for (uint32_t i=0;i<R;++i) { column[i]-=fDot*result.q[i][j]; }
   }
  }
  T fNorm=0;
  for (uint32_t i=0;i<R;++i) { fNorm=std::hypot(fNorm,column[i]); }
  if (!std::isfinite(fNorm) || fNorm<=std::numeric_limits<T>::epsilon()*T(R)*fOriginal) { return false; }
  result.r[k][k]=fNorm;
  for (uint32_t i=0;i<R;++i) { result.q[i][k]=column[i]/fNorm; }
 }
 rOut=result; return true;
}

template<typename T,uint32_t R,uint32_t C> bool solveLeastSquares(const SIRMatrixBase<void,R,C,T>& rA,const SIRVecBase<T,size_t(R)>& rB,SIRVecBase<T,size_t(C)>& rOut) noexcept
{
 SIRQRFactor<T,R,C> factor;
 if (!factorQR(rA,factor)) { return false; }
 SIRVecBase<T,C> result{};
 for (uint32_t i=0;i<C;++i) { for (uint32_t j=0;j<R;++j) { result[i]+=factor.q[j][i]*rB[j]; } }
 for (uint32_t i=C;i-- >0;) {
  for (uint32_t j=i+1;j<C;++j) { result[i]-=factor.r[i][j]*result[j]; }
  result[i]/=factor.r[i][i];
  if (!std::isfinite(result[i])) { return false; }
 }
 rOut=result; return true;
}

template<typename T,uint32_t N> bool factorCholesky(const SIRMatrixBase<void,N,N,T>& rA,SIRMatrixBase<void,N,N,T>& rOut) noexcept
{
 static_assert(std::is_floating_point<T>::value,"floating matrix required");
 SIRMatrixBase<void,N,N,T> result{};
 for (uint32_t i=0;i<N;++i) {
  for (uint32_t j=0;j<=i;++j) {
   if (!std::isfinite(rA[i][j]) || rA[i][j]!=rA[j][i]) { return false; }
   T fValue=rA[i][j];
   for (uint32_t k=0;k<j;++k) { fValue-=result[i][k]*result[j][k]; }
   if (i==j) {
    if (!(fValue>0) || !std::isfinite(fValue)) { return false; }
    result[i][j]=std::sqrt(fValue);
   } else { result[i][j]=fValue/result[j][j]; }
   if (!std::isfinite(result[i][j])) { return false; }
  }
 }
 rOut=result; return true;
}

// One-sided Jacobi SVD; input is scaled before forming column dot products.
// Thin U has zero columns at exactly zero singular values. V is square.
// Rank truncation is a separate caller choice for pseudoinverse.
template<typename T,uint32_t R,uint32_t C> struct SIRSVDFactor
{
 SIRMatrixBase<void,R,C,T> u;
 SIRVecBase<T,C> singularValues;
 SIRMatrixBase<void,C,C,T> v;
};

template<typename T,uint32_t R,uint32_t C> bool factorSVD(const SIRMatrixBase<void,R,C,T>& rA,SIRSVDFactor<T,R,C>& rOut) noexcept
{
 static_assert(R>=C && std::is_floating_point<T>::value,"thin SVD requires tall floating matrix");
 T fScale=0;
 for (uint32_t i=0;i<R;++i) { for (uint32_t j=0;j<C;++j) { const T fValue=std::fabs(rA[i][j]); if (!std::isfinite(fValue)) { return false; } if (fValue>fScale) { fScale=fValue; } } }
 SIRSVDFactor<T,R,C> result{};
 result.v=SIRMatrixBase<void,C,C,T>(T(1));
 if (fScale==0) { rOut=result; return true; }
 result.u=rA/fScale;
 const T fTolerance=std::numeric_limits<T>::epsilon()*T(8);
 bool bConverged=false;
 for (uint32_t sweep=0;sweep<64;++sweep) {
  bConverged=true;
  for (uint32_t p=0;p<C;++p) { for (uint32_t q=p+1;q<C;++q) {
   T fA=0,fB=0,fCross=0;
   for (uint32_t i=0;i<R;++i) { const T x=result.u[i][p],y=result.u[i][q]; fA+=x*x; fB+=y*y; fCross+=x*y; }
   if (std::fabs(fCross)<=fTolerance*std::sqrt(fA)*std::sqrt(fB)) { continue; }
   bConverged=false;
   const T fTau=(fB-fA)/(T(2)*fCross);
   const T fT=std::copysign(T(1)/(std::fabs(fTau)+std::hypot(T(1),fTau)),fTau);
   const T fCos=T(1)/std::hypot(T(1),fT),fSin=fT*fCos;
   for (uint32_t i=0;i<R;++i) { const T x=result.u[i][p],y=result.u[i][q]; result.u[i][p]=fCos*x-fSin*y; result.u[i][q]=fSin*x+fCos*y; }
   for (uint32_t i=0;i<C;++i) { const T x=result.v[i][p],y=result.v[i][q]; result.v[i][p]=fCos*x-fSin*y; result.v[i][q]=fSin*x+fCos*y; }
  } }
  if (bConverged) { break; }
 }
 if (!bConverged) { return false; }
 for (uint32_t j=0;j<C;++j) {
  T fNorm=0; for (uint32_t i=0;i<R;++i) { fNorm=std::hypot(fNorm,result.u[i][j]); }
  result.singularValues[j]=fNorm*fScale;
  if (!std::isfinite(result.singularValues[j])) { return false; }
  if (fNorm>0) { for (uint32_t i=0;i<R;++i) { result.u[i][j]/=fNorm; } }
 }
 for (uint32_t p=0;p<C;++p) {
  uint32_t q=p; for (uint32_t j=p+1;j<C;++j) { if (result.singularValues[j]>result.singularValues[q]) { q=j; } }
  if (p==q) { continue; }
  const T fTemp=result.singularValues[p]; result.singularValues[p]=result.singularValues[q]; result.singularValues[q]=fTemp;
  for (uint32_t i=0;i<R;++i) { const T x=result.u[i][p]; result.u[i][p]=result.u[i][q]; result.u[i][q]=x; }
  for (uint32_t i=0;i<C;++i) { const T x=result.v[i][p]; result.v[i][p]=result.v[i][q]; result.v[i][q]=x; }
 }
 rOut=result; return true;
}

template<typename T,uint32_t R,uint32_t C> bool tryPseudoInverse(const SIRMatrixBase<void,R,C,T>& rA,SIRMatrixBase<void,C,R,T>& rOut,T fRelativeTolerance=std::numeric_limits<T>::epsilon()*T(R>C?R:C)) noexcept
{
 if (!(fRelativeTolerance>=0) || !std::isfinite(fRelativeTolerance)) { return false; }
 if constexpr (R<C) {
  SIRMatrixBase<void,R,C,T> transposedInverse;
  if (!tryPseudoInverse(rA.transposed(),transposedInverse,fRelativeTolerance)) { return false; }
  rOut=transposedInverse.transposed(); return true;
 } else {
  SIRSVDFactor<T,R,C> factor;
  if (!factorSVD(rA,factor)) { return false; }
  SIRMatrixBase<void,C,R,T> result{};
  const T fCutoff=factor.singularValues[0]*fRelativeTolerance;
  for (uint32_t k=0;k<C;++k) {
   if (factor.singularValues[k]<=fCutoff) { continue; }
   for (uint32_t i=0;i<C;++i) { for (uint32_t j=0;j<R;++j) { result[i][j]+=factor.v[i][k]*(factor.u[j][k]/factor.singularValues[k]); } }
  }
  for (uint32_t i=0;i<C;++i) { for (uint32_t j=0;j<R;++j) { if (!std::isfinite(result[i][j])) { return false; } } }
  rOut=result; return true;
 }
}

template<typename T,uint32_t N> bool factorPolar(const SIRMatrixBase<void,N,N,T>& rA,SIRMatrixBase<void,N,N,T>& rRotation,SIRMatrixBase<void,N,N,T>& rStretch) noexcept
{
 SIRSVDFactor<T,N,N> factor;
 if (!factorSVD(rA,factor)) { return false; }
 if (!(factor.singularValues[N-1]>factor.singularValues[0]*std::numeric_limits<T>::epsilon()*T(N))) { return false; }
 SIRMatrixBase<void,N,N,T> diagonal{};
 for (uint32_t i=0;i<N;++i) { diagonal[i][i]=factor.singularValues[i]; }
 rRotation=factor.u*factor.v.transposed();
 rStretch=factor.v*diagonal*factor.v.transposed(); return true;
}

// Symmetric eigendecomposition. Eigenvectors are columns, sorted descending.
// Repeated eigenvalues may have any orthonormal basis of their eigenspace.
template<typename T,uint32_t N> struct SIREigenFactor
{
 SIRVecBase<T,N> values;
 SIRMatrixBase<void,N,N,T> vectors;
};
template<typename T,uint32_t N> bool factorSymmetricEigen(const SIRMatrixBase<void,N,N,T>& rInput,SIREigenFactor<T,N>& rOut) noexcept
{
 static_assert(std::is_floating_point<T>::value,"floating matrix required");
 T fScale=0;
 for (uint32_t i=0;i<N;++i) { for (uint32_t j=0;j<N;++j) {
  if (!std::isfinite(rInput[i][j]) || rInput[i][j]!=rInput[j][i]) { return false; }
  fScale=std::fmax(fScale,std::fabs(rInput[i][j]));
 } }
 SIREigenFactor<T,N> result{};
 result.vectors=SIRMatrixBase<void,N,N,T>(T(1));
 if (fScale==0) { rOut=result; return true; }
 SIRMatrixBase<void,N,N,T> a=rInput/fScale;
 constexpr T TOLERANCE=std::numeric_limits<T>::epsilon()*T(8);
 bool bConverged=false;
 for (uint32_t sweep=0;sweep<64;++sweep) {
  bConverged=true;
  for (uint32_t p=0;p<N;++p) { for (uint32_t q=p+1;q<N;++q) {
   const T fCross=a[p][q];
   if (std::fabs(fCross)<=TOLERANCE) { continue; }
   bConverged=false;
   const T fTau=(a[q][q]-a[p][p])/(T(2)*fCross);
   const T fT=std::copysign(T(1)/(std::fabs(fTau)+std::hypot(T(1),fTau)),fTau);
   const T fCos=T(1)/std::hypot(T(1),fT), fSin=fT*fCos;
   a[p][p]-=fT*fCross; a[q][q]+=fT*fCross; a[p][q]=a[q][p]=0;
   for (uint32_t i=0;i<N;++i) {
    if (i!=p && i!=q) {
     const T x=a[i][p], y=a[i][q];
     a[i][p]=a[p][i]=fCos*x-fSin*y; a[i][q]=a[q][i]=fSin*x+fCos*y;
    }
    const T x=result.vectors[i][p],y=result.vectors[i][q]; result.vectors[i][p]=fCos*x-fSin*y; result.vectors[i][q]=fSin*x+fCos*y;
   }
  } }
  if (bConverged) { break; }
 }
 if (!bConverged) { return false; }
 for (uint32_t i=0;i<N;++i) { result.values[i]=a[i][i]*fScale; if (!std::isfinite(result.values[i])) { return false; } }
 for (uint32_t p=0;p<N;++p) {
  uint32_t q=p; for (uint32_t j=p+1;j<N;++j) { if (result.values[j]>result.values[q]) { q=j; } }
  if (q==p) { continue; }
  const T fTemp=result.values[p]; result.values[p]=result.values[q]; result.values[q]=fTemp;
  for (uint32_t i=0;i<N;++i) { const T x=result.vectors[i][p]; result.vectors[i][p]=result.vectors[i][q]; result.vectors[i][q]=x; }
 }
 rOut=result; return true;
}

template<typename T,size_t N> struct SIRCovarianceAccumulator
{
 uint64_t nCount=0;
 SIRVecBase<T,N> mean;
 SIRMatrixBase<void,uint32_t(N),uint32_t(N),T> sum;
};
template<typename T,size_t N> bool addSample(SIRCovarianceAccumulator<T,N>& rState,const SIRVecBase<T,N>& rValue) noexcept
{
 static_assert(std::is_floating_point<T>::value && N<=UINT32_MAX,"floating vector required");
 if (rState.nCount==UINT64_MAX) { return false; }
 SIRCovarianceAccumulator<T,N> result=rState;
 ++result.nCount;
 const SIRVecBase<T,N> delta=rValue-result.mean;
 result.mean+=delta/T(result.nCount);
 const T fWeight=T(result.nCount-1)/T(result.nCount);
 for (uint32_t i=0;i<N;++i) {
  if (!std::isfinite(result.mean[i])) { return false; }
  for (uint32_t j=i;j<N;++j) {
   result.sum[i][j]+=delta[i]*(delta[j]*fWeight);
   result.sum[j][i]=result.sum[i][j];
   if (!std::isfinite(result.sum[i][j])) { return false; }
  }
 }
 rState=result; return true;
}
template<typename T,size_t N> bool covariance(const SIRCovarianceAccumulator<T,N>& rState,SIRMatrixBase<void,uint32_t(N),uint32_t(N),T>& rOut,bool bSample=true) noexcept
{
 const uint64_t nAdjustment=bSample?1:0;
 if (rState.nCount<=nAdjustment) { return false; }
 rOut=rState.sum/T(rState.nCount-nAdjustment); return true;
}
template<typename T,size_t N> bool principalComponents(const SIRCovarianceAccumulator<T,N>& rState,SIREigenFactor<T,uint32_t(N)>& rOut) noexcept
{
 SIRMatrixBase<void,uint32_t(N),uint32_t(N),T> matrix;
 return covariance(rState,matrix) && factorSymmetricEigen(matrix,rOut);
}
template<typename T,uint32_t N> bool tryInverse(const SIRMatrixBase<void,N,N,T>& rInput,SIRMatrixBase<void,N,N,T>& rOut) noexcept
{
 SIRLUFactor<T,N> factor;
 if (!factorLU(rInput,factor)) { return false; }
 SIRMatrixBase<void,N,N,T> result;
 for (uint32_t j=0;j<N;++j) {
  SIRVecBase<T,N> b{},x{}; b[j]=1;
  if (!solveLU(factor,b,x)) { return false; }
  for (uint32_t i=0;i<N;++i) { result[i][j]=x[i]; }
 }
 rOut=result; return true;
}
#endif
