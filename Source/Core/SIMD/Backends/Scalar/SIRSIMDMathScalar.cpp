// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til
#include <Core/SIMD/Backends/Scalar/SIRSIMDMathScalarOps.h>
#include <Core/SIMD/Backends/Scalar/SIRSIMDNumericScalar.h>
static uint32_t quantizedOverlapScalar(const uint16_t b[6][8],const uint16_t* lo,const uint16_t* hi,uint32_t valid) noexcept
{
 for(uint32_t i=0;i<8;++i) {
  if(!(valid&(1u<<i))) { continue; }
  for(uint32_t a=0;a<3;++a) { if(b[2*a][i]>hi[a] || b[2*a+1][i]<lo[a]) { valid&=~(1u<<i); break; } }
 }
 return valid&255u;
}
const SIRSIMDMathKernelTable& sirGetScalarMathKernels(void) noexcept
{
 static const SIRSIMDMathKernelTable s_Table={SIRSIMDBackend::Scalar,
  sirSIMDScalar_sqrt,
  sirSIMDScalar_reciprocal,
  sirSIMDScalar_inverseSqrt,
  sirSIMDScalar_abs,
  sirSIMDScalar_negate,
  sirSIMDScalar_floor,
  sirSIMDScalar_ceil,
  sirSIMDScalar_trunc,
  sirSIMDScalar_round,
  sirSIMDScalar_sin,
  sirSIMDScalar_cos,
  sirSIMDScalar_tan,
  sirSIMDScalar_asin,
  sirSIMDScalar_acos,
  sirSIMDScalar_atan,
  sirSIMDScalar_sinh,
  sirSIMDScalar_cosh,
  sirSIMDScalar_tanh,
  sirSIMDScalar_exp,
  sirSIMDScalar_exp2,
  sirSIMDScalar_exp10,
  sirSIMDScalar_log,
  sirSIMDScalar_log2,
  sirSIMDScalar_log10,
  sirSIMDScalar_add,
  sirSIMDScalar_subtract,
  sirSIMDScalar_multiply,
  sirSIMDScalar_divide,
  sirSIMDScalar_min,
  sirSIMDScalar_max,
  sirSIMDScalar_remainder,
  sirSIMDScalar_mod,
  sirSIMDScalar_pow,
  sirSIMDScalar_atan2,
  sirSIMDScalar_fma,
  sirSIMDScalar_lerp,
  sirSIMDScalar_negativeMultiplySubtract,
  sirSIMDDot3Scalar,
  sirSIMDCross3Scalar,
  sirSIMDTransform3Scalar,
  sirSIMDFrustumScalar,
  sirSIMDAABBScalar,
  sirSIMDSphereScalar,
  sirSIMDRayScalar,
  sirSIMDNormalize3Scalar,
  sirSIMDDot4Scalar,
  sirSIMDQuaternionMultiplyScalar,
  sirSIMDMatrixMultiply4Scalar,
  quantizedOverlapScalar,
  getScalarNumericKernels(),
 };
 return s_Table;
}
