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

#ifndef __SIR_PACKED_STREAM_H__
#define __SIR_PACKED_STREAM_H__
#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif
#include <Core/Math/Packing/SIRPackedVec.h>
#include <Core/SIMD/SIRSIMD.h>

template<typename Format,size_t... I> constexpr bool isUniformFloat16Format(std::index_sequence<I...>) noexcept
{
 constexpr SIRPackedEncoding KIND=Format::template Field<0>::Kind;
 return (KIND==SIRPackedEncoding::Float16 || KIND==SIRPackedEncoding::BFloat16) && ((Format::template Field<I>::Kind==KIND && Format::template Field<I>::Width==16)&&...);
}
// The scalar route remains the reference for arbitrary custom formats and
// components wider than FP32. Buffers must not overlap; all fields are LE.
template<typename Format,typename V> SIRPackStatus packStreamSIMD(SIRPackedVec<Format>* pOut,size_t nCapacity,const V* pIn,size_t nCount) noexcept
{
 using Traits=SIRVectorTraits<V>;
 static_assert(Traits::Dimensions==Format::Dimensions,"packing dimension mismatch");
 if constexpr (!isUniformFloat16Format<Format>(std::make_index_sequence<Format::Dimensions>{}) || !std::is_same<typename Traits::ComponentType,float>::value) {
  return packStream(pOut,nCapacity,pIn,nCount);
 } else {
  const SIRPackStatus eStatus=checkPackedStream(pOut,nCapacity,pIn,nCount);
  if (eStatus!=SIRPackStatus::Ok || nCount==0) { return eStatus; }
  constexpr uint32_t N=uint32_t(Format::Dimensions), BATCH=16;
  constexpr SIRSIMD16BitFloat KIND=Format::template Field<0>::Kind==SIRPackedEncoding::Float16?SIRSIMD16BitFloat::Float16:SIRSIMD16BitFloat::BFloat16;
  const SIRSIMDEncode16Kernel pKernel=SIRSIMD::getMathKernels().numeric.encode16;
  for (size_t i=0;i<nCount;) {
   const uint32_t nBatch=nCount-i<BATCH?uint32_t(nCount-i):BATCH;
   float szInput[BATCH*N]; uint16_t szOutput[BATCH*N];
   for (uint32_t j=0;j<nBatch;++j) { for (uint32_t k=0;k<N;++k) { szInput[j*N+k]=Traits::get(pIn[i+j],k); } }
   pKernel(KIND,szOutput,szInput,nBatch*N);
   for (uint32_t j=0;j<nBatch;++j) { for (uint32_t k=0;k<N;++k) { const uint16_t nValue=szOutput[j*N+k]; pOut[i+j].szBytes[2*k]=uint8_t(nValue); pOut[i+j].szBytes[2*k+1]=uint8_t(nValue>>8); } }
   i+=nBatch;
  }
  return SIRPackStatus::Ok;
 }
}
template<typename Out,typename Format> SIRPackStatus unpackStreamSIMD(Out* pOut,size_t nCapacity,const SIRPackedVec<Format>* pIn,size_t nCount) noexcept
{
 using Traits=SIRVectorTraits<Out>;
 static_assert(Traits::Dimensions==Format::Dimensions && !SIRMathIsView<Out>::value,"owning destination with matching dimensions required");
 if constexpr (!isUniformFloat16Format<Format>(std::make_index_sequence<Format::Dimensions>{}) || !std::is_same<typename Traits::ComponentType,float>::value) {
  return unpackStream(pOut,nCapacity,pIn,nCount);
 } else {
  const SIRPackStatus eStatus=checkPackedStream(pOut,nCapacity,pIn,nCount);
  if (eStatus!=SIRPackStatus::Ok || nCount==0) { return eStatus; }
  constexpr uint32_t N=uint32_t(Format::Dimensions), BATCH=16;
  constexpr SIRSIMD16BitFloat KIND=Format::template Field<0>::Kind==SIRPackedEncoding::Float16?SIRSIMD16BitFloat::Float16:SIRSIMD16BitFloat::BFloat16;
  const SIRSIMDDecode16Kernel pKernel=SIRSIMD::getMathKernels().numeric.decode16;
  for (size_t i=0;i<nCount;) {
   const uint32_t nBatch=nCount-i<BATCH?uint32_t(nCount-i):BATCH;
   uint16_t szInput[BATCH*N]; float szOutput[BATCH*N];
   for (uint32_t j=0;j<nBatch;++j) { for (uint32_t k=0;k<N;++k) { szInput[j*N+k]=uint16_t(pIn[i+j].szBytes[2*k])|(uint16_t(pIn[i+j].szBytes[2*k+1])<<8); } }
   pKernel(KIND,szOutput,szInput,nBatch*N);
   for (uint32_t j=0;j<nBatch;++j) { for (uint32_t k=0;k<N;++k) { Traits::set(pOut[i+j],k,szOutput[j*N+k]); } }
   i+=nBatch;
  }
  return SIRPackStatus::Ok;
 }
}
#endif
