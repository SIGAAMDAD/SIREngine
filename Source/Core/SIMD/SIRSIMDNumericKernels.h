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

#ifndef __SIR_SIMD_NUMERIC_KERNELS_H__
#define __SIR_SIMD_NUMERIC_KERNELS_H__
#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif
// Integer streams contain unsigned bit patterns. Arithmetic wraps modulo the
// lane width; comparisons return all-one or all-zero lane masks. Signed
// operations interpret those patterns as two's-complement without signed UB.
enum class SIRSIMDF64UnaryOperation : uint8_t { Sqrt, Reciprocal, InverseSqrt, Abs, Negate, Floor, Ceil, Trunc, Round, Sin, Cos, Tan, Asin, Acos, Atan, Sinh, Cosh, Tanh, Exp, Exp2, Exp10, Log, Log2, Log10 };
enum class SIRSIMDF64BinaryOperation : uint8_t { Add, Subtract, Multiply, Divide, Min, Max, Remainder, Mod, Pow, Atan2 };
enum class SIRSIMDIntegerOperation : uint8_t { Add, Subtract, Multiply, And, Or, Xor, AndNot, Equal, LessUnsigned, LessSigned, MinUnsigned, MaxUnsigned, MinSigned, MaxSigned, ShiftLeft, ShiftRight, ShiftRightSigned };
enum class SIRSIMD16BitFloat : uint8_t { Float16, BFloat16 };
template<typename T> struct SIRSIMDBinaryStream
{
	T* pOutput;
	const T* pLeft;
	const T* pRight;
	uint32_t nCount;
};
template<typename T> using SIRSIMDIntegerKernel=void(*)(SIRSIMDIntegerOperation,const SIRSIMDBinaryStream<T>&) noexcept;
using SIRSIMDF64UnaryKernel=void(*)(SIRSIMDF64UnaryOperation,double*,const double*,uint32_t) noexcept;
using SIRSIMDF64BinaryKernel=void(*)(SIRSIMDF64BinaryOperation,const SIRSIMDBinaryStream<double>&) noexcept;
using SIRSIMDEncode16Kernel=void(*)(SIRSIMD16BitFloat,uint16_t*,const float*,uint32_t) noexcept;
using SIRSIMDDecode16Kernel=void(*)(SIRSIMD16BitFloat,float*,const uint16_t*,uint32_t) noexcept;
struct SIRSIMDNumericKernelTable
{
	SIRSIMDF64UnaryKernel unary64;
	SIRSIMDF64BinaryKernel binary64;
	SIRSIMDIntegerKernel<uint8_t> integer8;
	SIRSIMDIntegerKernel<uint16_t> integer16;
	SIRSIMDIntegerKernel<uint32_t> integer32;
	SIRSIMDIntegerKernel<uint64_t> integer64;
	SIRSIMDEncode16Kernel encode16;
	SIRSIMDDecode16Kernel decode16;
};
#endif
