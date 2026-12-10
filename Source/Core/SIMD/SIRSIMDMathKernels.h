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

#ifndef __SIR_SIMDMATHKERNELS_H__
#define __SIR_SIMDMATHKERNELS_H__

#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif
#include <Core/SIMD/SIRSIMDTypes.h>
#include <Core/SIMD/SIRSIMDNumericKernels.h>

using SIRSIMDFloatUnaryKernel=void(*)(float*,const float*,uint32_t) noexcept;
using SIRSIMDFloatBinaryKernel=void(*)(float*,const float*,const float*,uint32_t) noexcept;
using SIRSIMDFloatTernaryKernel=void(*)(float*,const float*,const float*,const float*,uint32_t) noexcept;
struct SIRSIMDBoundsPacket { const float* pCenterX;const float* pCenterY;const float* pCenterZ;const float* pExtentX;const float* pExtentY;const float* pExtentZ; };
struct SIRBVHPacketMasks { uint32_t nCandidates,nFullyInside; };
struct SIRBVHRayPacketResult { uint32_t nCandidates;float szEntry[8]; };
struct SIRSIMDBoxQuery { float szMin[3],szMax[3]; };
struct SIRSIMDSphereQuery { float szCenter[3],fRadius; };
struct SIRSIMDRayQuery { float szOrigin[3],szDirection[3],fMin,fMax; };
using SIRSIMDFrustumPacketKernel=SIRBVHPacketMasks(*)(const SIRSIMDBoundsPacket&,const float (*)[4],uint32_t,uint32_t,uint32_t) noexcept;
using SIRSIMDBoxPacketKernel=uint32_t(*)(const SIRSIMDBoundsPacket&,const SIRSIMDBoxQuery&,uint32_t,uint32_t) noexcept;
using SIRSIMDSpherePacketKernel=uint32_t(*)(const SIRSIMDBoundsPacket&,const SIRSIMDSphereQuery&,uint32_t,uint32_t) noexcept;
using SIRSIMDRayPacketKernel=SIRBVHRayPacketResult(*)(const SIRSIMDBoundsPacket&,const SIRSIMDRayQuery&,uint32_t,uint32_t) noexcept;
struct SIRSIMDVec3Stream { float* pX;float* pY;float* pZ; };
struct SIRSIMDConstVec3Stream { const float* pX;const float* pY;const float* pZ; };
using SIRSIMDVec3DotKernel=void(*)(float*,const SIRSIMDConstVec3Stream&,const SIRSIMDConstVec3Stream&,uint32_t) noexcept;
using SIRSIMDVec3CrossKernel=void(*)(const SIRSIMDVec3Stream&,const SIRSIMDConstVec3Stream&,const SIRSIMDConstVec3Stream&,uint32_t) noexcept;
using SIRSIMDVec3TransformKernel=void(*)(const SIRSIMDVec3Stream&,const SIRSIMDConstVec3Stream&,const float (*)[4],uint32_t) noexcept;
// Each pointer references nCount contiguous elements. Stream outputs are disjoint
// from each other. Matrix multiplication requires disjoint input/output storage.
struct SIRSIMDVec4Stream { float* szComponents[4]; };
struct SIRSIMDConstVec4Stream { const float* szComponents[4]; };
struct SIRSIMDMatrix4Stream { float* szElements[16]; };
struct SIRSIMDConstMatrix4Stream { const float* szElements[16]; };
using SIRSIMDNormalize3Kernel=void(*)(const SIRSIMDVec3Stream&,const SIRSIMDConstVec3Stream&,uint32_t) noexcept;
using SIRSIMDVec4DotKernel=void(*)(float*,const SIRSIMDConstVec4Stream&,const SIRSIMDConstVec4Stream&,uint32_t) noexcept;
using SIRSIMDQuaternionMultiplyKernel=void(*)(const SIRSIMDVec4Stream&,const SIRSIMDConstVec4Stream&,const SIRSIMDConstVec4Stream&,uint32_t) noexcept;
using SIRSIMDMatrixMultiply4Kernel=void(*)(const SIRSIMDMatrix4Stream&,const SIRSIMDConstMatrix4Stream&,const SIRSIMDConstMatrix4Stream&,uint32_t) noexcept;
// Six rows of eight unsigned coordinates: minX,maxX,minY,maxY,minZ,maxZ.
using SIRSIMDQuantizedBoxKernel=uint32_t(*)(const uint16_t (*)[8],const uint16_t*,const uint16_t*,uint32_t) noexcept;
struct SIRSIMDMathKernelTable
{
 SIRSIMDBackend eBackend;
 SIRSIMDFloatUnaryKernel sqrt;
 SIRSIMDFloatUnaryKernel reciprocal;
 SIRSIMDFloatUnaryKernel inverseSqrt;
 SIRSIMDFloatUnaryKernel abs;
 SIRSIMDFloatUnaryKernel negate;
 SIRSIMDFloatUnaryKernel floor;
 SIRSIMDFloatUnaryKernel ceil;
 SIRSIMDFloatUnaryKernel trunc;
 SIRSIMDFloatUnaryKernel round;
 SIRSIMDFloatUnaryKernel sin;
 SIRSIMDFloatUnaryKernel cos;
 SIRSIMDFloatUnaryKernel tan;
 SIRSIMDFloatUnaryKernel asin;
 SIRSIMDFloatUnaryKernel acos;
 SIRSIMDFloatUnaryKernel atan;
 SIRSIMDFloatUnaryKernel sinh;
 SIRSIMDFloatUnaryKernel cosh;
 SIRSIMDFloatUnaryKernel tanh;
 SIRSIMDFloatUnaryKernel exp;
 SIRSIMDFloatUnaryKernel exp2;
 SIRSIMDFloatUnaryKernel exp10;
 SIRSIMDFloatUnaryKernel log;
 SIRSIMDFloatUnaryKernel log2;
 SIRSIMDFloatUnaryKernel log10;
 SIRSIMDFloatBinaryKernel add;
 SIRSIMDFloatBinaryKernel subtract;
 SIRSIMDFloatBinaryKernel multiply;
 SIRSIMDFloatBinaryKernel divide;
 SIRSIMDFloatBinaryKernel min;
 SIRSIMDFloatBinaryKernel max;
 SIRSIMDFloatBinaryKernel remainder;
 SIRSIMDFloatBinaryKernel mod;
 SIRSIMDFloatBinaryKernel pow;
 SIRSIMDFloatBinaryKernel atan2;
 SIRSIMDFloatTernaryKernel fma;
 SIRSIMDFloatTernaryKernel lerp;
 SIRSIMDFloatTernaryKernel negativeMultiplySubtract;
 SIRSIMDVec3DotKernel dot3;
 SIRSIMDVec3CrossKernel cross3;
 SIRSIMDVec3TransformKernel transform3;
 SIRSIMDFrustumPacketKernel frustum;
 SIRSIMDBoxPacketKernel aabb;
 SIRSIMDSpherePacketKernel sphere;
 SIRSIMDRayPacketKernel ray;
 SIRSIMDNormalize3Kernel normalize3;
 SIRSIMDVec4DotKernel dot4;
 SIRSIMDQuaternionMultiplyKernel quaternionMultiply;
 SIRSIMDMatrixMultiply4Kernel matrixMultiply4;
 SIRSIMDQuantizedBoxKernel quantizedOverlap;
 SIRSIMDNumericKernelTable numeric;
};
const SIRSIMDMathKernelTable& sirGetScalarMathKernels(void) noexcept;
#if defined(__x86_64__) || defined(__i386__) || defined(_M_X64) || defined(_M_IX86)
SIRSIMDNumericKernelTable getSSE2NumericKernels(void) noexcept;
uint32_t quantizedOverlapSSE2(const uint16_t (*)[8],const uint16_t*,const uint16_t*,uint32_t) noexcept;
const SIRSIMDMathKernelTable& sirGetSSE2MathKernels(void) noexcept;
const SIRSIMDMathKernelTable& sirGetSSE41MathKernels(void) noexcept;
const SIRSIMDMathKernelTable& sirGetAVXMathKernels(void) noexcept;
#if defined(SIR_ENABLE_AVX512_MATH) && SIR_ENABLE_AVX512_MATH
const SIRSIMDMathKernelTable& sirGetAVX512MathKernels(void) noexcept;
#endif
#endif
#if defined(__aarch64__) || defined(_M_ARM64)
const SIRSIMDMathKernelTable& sirGetNEONMathKernels(void) noexcept;
#endif

#endif
