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

#ifndef __SIR_SIMD_NUMERIC_SCALAR_H__
#define __SIR_SIMD_NUMERIC_SCALAR_H__
#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif
#include <Core/SIMD/SIRSIMDNumericKernels.h>
#include <Core/Math/Packing/SIRPackedVec.h>
#include <limits>
#include <cmath>

template<typename T> constexpr T arithmeticShiftRight(T nValue,T nShift) noexcept
{
	constexpr uint32_t WIDTH=sizeof(T)*8;
	constexpr T SIGN_BIT=T(uint64_t(1)<<(WIDTH-1));
	constexpr T MAX_VALUE=std::numeric_limits<T>::max();
	if(!nShift) { return nValue; }
	if(nShift>=WIDTH) { return (nValue&SIGN_BIT)?MAX_VALUE:T(0); }
	const T nHigh=(nValue&SIGN_BIT)?T(uint64_t(MAX_VALUE)<<(WIDTH-nShift)):T(0);
	return T((nValue>>nShift)|nHigh);
}
template<SIRSIMDF64UnaryOperation Op> inline void numericF64UnaryScalarOp(double* pOut,const double* pIn,uint32_t nCount) noexcept
{
	for(uint32_t i=0;i<nCount;++i) {
		const double fValue=pIn[i];
		if constexpr(Op==SIRSIMDF64UnaryOperation::Sqrt) { pOut[i]=std::sqrt(fValue); }
		else if constexpr(Op==SIRSIMDF64UnaryOperation::Reciprocal) { pOut[i]=1.0/fValue; }
		else if constexpr(Op==SIRSIMDF64UnaryOperation::InverseSqrt) { pOut[i]=1.0/std::sqrt(fValue); }
		else if constexpr(Op==SIRSIMDF64UnaryOperation::Abs) { pOut[i]=std::fabs(fValue); }
		else if constexpr(Op==SIRSIMDF64UnaryOperation::Negate) { pOut[i]=-fValue; }
		else if constexpr(Op==SIRSIMDF64UnaryOperation::Floor) { pOut[i]=std::floor(fValue); }
		else if constexpr(Op==SIRSIMDF64UnaryOperation::Ceil) { pOut[i]=std::ceil(fValue); }
		else if constexpr(Op==SIRSIMDF64UnaryOperation::Trunc) { pOut[i]=std::trunc(fValue); }
		else if constexpr(Op==SIRSIMDF64UnaryOperation::Round) { pOut[i]=std::round(fValue); }
		else if constexpr(Op==SIRSIMDF64UnaryOperation::Sin) { pOut[i]=std::sin(fValue); }
		else if constexpr(Op==SIRSIMDF64UnaryOperation::Cos) { pOut[i]=std::cos(fValue); }
		else if constexpr(Op==SIRSIMDF64UnaryOperation::Tan) { pOut[i]=std::tan(fValue); }
		else if constexpr(Op==SIRSIMDF64UnaryOperation::Asin) { pOut[i]=std::asin(fValue); }
		else if constexpr(Op==SIRSIMDF64UnaryOperation::Acos) { pOut[i]=std::acos(fValue); }
		else if constexpr(Op==SIRSIMDF64UnaryOperation::Atan) { pOut[i]=std::atan(fValue); }
		else if constexpr(Op==SIRSIMDF64UnaryOperation::Sinh) { pOut[i]=std::sinh(fValue); }
		else if constexpr(Op==SIRSIMDF64UnaryOperation::Cosh) { pOut[i]=std::cosh(fValue); }
		else if constexpr(Op==SIRSIMDF64UnaryOperation::Tanh) { pOut[i]=std::tanh(fValue); }
		else if constexpr(Op==SIRSIMDF64UnaryOperation::Exp) { pOut[i]=std::exp(fValue); }
		else if constexpr(Op==SIRSIMDF64UnaryOperation::Exp2) { pOut[i]=std::exp2(fValue); }
		else if constexpr(Op==SIRSIMDF64UnaryOperation::Exp10) { pOut[i]=std::pow(10.0,fValue); }
		else if constexpr(Op==SIRSIMDF64UnaryOperation::Log) { pOut[i]=std::log(fValue); }
		else if constexpr(Op==SIRSIMDF64UnaryOperation::Log2) { pOut[i]=std::log2(fValue); }
		else if constexpr(Op==SIRSIMDF64UnaryOperation::Log10) { pOut[i]=std::log10(fValue); }
	}
}
inline void numericF64UnaryScalar(SIRSIMDF64UnaryOperation eOp,double* pOut,const double* pIn,uint32_t nCount) noexcept
{
	switch(eOp) {
	case SIRSIMDF64UnaryOperation::Sqrt: numericF64UnaryScalarOp<SIRSIMDF64UnaryOperation::Sqrt>(pOut,pIn,nCount); break;
	case SIRSIMDF64UnaryOperation::Reciprocal: numericF64UnaryScalarOp<SIRSIMDF64UnaryOperation::Reciprocal>(pOut,pIn,nCount); break;
	case SIRSIMDF64UnaryOperation::InverseSqrt: numericF64UnaryScalarOp<SIRSIMDF64UnaryOperation::InverseSqrt>(pOut,pIn,nCount); break;
	case SIRSIMDF64UnaryOperation::Abs: numericF64UnaryScalarOp<SIRSIMDF64UnaryOperation::Abs>(pOut,pIn,nCount); break;
	case SIRSIMDF64UnaryOperation::Negate: numericF64UnaryScalarOp<SIRSIMDF64UnaryOperation::Negate>(pOut,pIn,nCount); break;
	case SIRSIMDF64UnaryOperation::Floor: numericF64UnaryScalarOp<SIRSIMDF64UnaryOperation::Floor>(pOut,pIn,nCount); break;
	case SIRSIMDF64UnaryOperation::Ceil: numericF64UnaryScalarOp<SIRSIMDF64UnaryOperation::Ceil>(pOut,pIn,nCount); break;
	case SIRSIMDF64UnaryOperation::Trunc: numericF64UnaryScalarOp<SIRSIMDF64UnaryOperation::Trunc>(pOut,pIn,nCount); break;
	case SIRSIMDF64UnaryOperation::Round: numericF64UnaryScalarOp<SIRSIMDF64UnaryOperation::Round>(pOut,pIn,nCount); break;
	case SIRSIMDF64UnaryOperation::Sin: numericF64UnaryScalarOp<SIRSIMDF64UnaryOperation::Sin>(pOut,pIn,nCount); break;
	case SIRSIMDF64UnaryOperation::Cos: numericF64UnaryScalarOp<SIRSIMDF64UnaryOperation::Cos>(pOut,pIn,nCount); break;
	case SIRSIMDF64UnaryOperation::Tan: numericF64UnaryScalarOp<SIRSIMDF64UnaryOperation::Tan>(pOut,pIn,nCount); break;
	case SIRSIMDF64UnaryOperation::Asin: numericF64UnaryScalarOp<SIRSIMDF64UnaryOperation::Asin>(pOut,pIn,nCount); break;
	case SIRSIMDF64UnaryOperation::Acos: numericF64UnaryScalarOp<SIRSIMDF64UnaryOperation::Acos>(pOut,pIn,nCount); break;
	case SIRSIMDF64UnaryOperation::Atan: numericF64UnaryScalarOp<SIRSIMDF64UnaryOperation::Atan>(pOut,pIn,nCount); break;
	case SIRSIMDF64UnaryOperation::Sinh: numericF64UnaryScalarOp<SIRSIMDF64UnaryOperation::Sinh>(pOut,pIn,nCount); break;
	case SIRSIMDF64UnaryOperation::Cosh: numericF64UnaryScalarOp<SIRSIMDF64UnaryOperation::Cosh>(pOut,pIn,nCount); break;
	case SIRSIMDF64UnaryOperation::Tanh: numericF64UnaryScalarOp<SIRSIMDF64UnaryOperation::Tanh>(pOut,pIn,nCount); break;
	case SIRSIMDF64UnaryOperation::Exp: numericF64UnaryScalarOp<SIRSIMDF64UnaryOperation::Exp>(pOut,pIn,nCount); break;
	case SIRSIMDF64UnaryOperation::Exp2: numericF64UnaryScalarOp<SIRSIMDF64UnaryOperation::Exp2>(pOut,pIn,nCount); break;
	case SIRSIMDF64UnaryOperation::Exp10: numericF64UnaryScalarOp<SIRSIMDF64UnaryOperation::Exp10>(pOut,pIn,nCount); break;
	case SIRSIMDF64UnaryOperation::Log: numericF64UnaryScalarOp<SIRSIMDF64UnaryOperation::Log>(pOut,pIn,nCount); break;
	case SIRSIMDF64UnaryOperation::Log2: numericF64UnaryScalarOp<SIRSIMDF64UnaryOperation::Log2>(pOut,pIn,nCount); break;
	case SIRSIMDF64UnaryOperation::Log10: numericF64UnaryScalarOp<SIRSIMDF64UnaryOperation::Log10>(pOut,pIn,nCount); break;
	}
}
template<SIRSIMDF64BinaryOperation Op> inline void numericF64BinaryScalarOp(const SIRSIMDBinaryStream<double>& rStream) noexcept
{
	for(uint32_t i=0;i<rStream.nCount;++i) {
		const double fLeft=rStream.pLeft[i];
		const double fRight=rStream.pRight[i];
		if constexpr(Op==SIRSIMDF64BinaryOperation::Add) { rStream.pOutput[i]=fLeft+fRight; }
		else if constexpr(Op==SIRSIMDF64BinaryOperation::Subtract) { rStream.pOutput[i]=fLeft-fRight; }
		else if constexpr(Op==SIRSIMDF64BinaryOperation::Multiply) { rStream.pOutput[i]=fLeft*fRight; }
		else if constexpr(Op==SIRSIMDF64BinaryOperation::Divide) { rStream.pOutput[i]=fLeft/fRight; }
		else if constexpr(Op==SIRSIMDF64BinaryOperation::Min) { rStream.pOutput[i]=std::fmin(fLeft,fRight); }
		else if constexpr(Op==SIRSIMDF64BinaryOperation::Max) { rStream.pOutput[i]=std::fmax(fLeft,fRight); }
		else if constexpr(Op==SIRSIMDF64BinaryOperation::Remainder) { rStream.pOutput[i]=std::fmod(fLeft,fRight); }
		else if constexpr(Op==SIRSIMDF64BinaryOperation::Mod) { rStream.pOutput[i]=fLeft-fRight*std::floor(fLeft/fRight); }
		else if constexpr(Op==SIRSIMDF64BinaryOperation::Pow) { rStream.pOutput[i]=std::pow(fLeft,fRight); }
		else if constexpr(Op==SIRSIMDF64BinaryOperation::Atan2) { rStream.pOutput[i]=std::atan2(fLeft,fRight); }
	}
}
inline void numericF64BinaryScalar(SIRSIMDF64BinaryOperation eOp,const SIRSIMDBinaryStream<double>& rStream) noexcept
{
	switch(eOp) {
	case SIRSIMDF64BinaryOperation::Add: numericF64BinaryScalarOp<SIRSIMDF64BinaryOperation::Add>(rStream); break;
	case SIRSIMDF64BinaryOperation::Subtract: numericF64BinaryScalarOp<SIRSIMDF64BinaryOperation::Subtract>(rStream); break;
	case SIRSIMDF64BinaryOperation::Multiply: numericF64BinaryScalarOp<SIRSIMDF64BinaryOperation::Multiply>(rStream); break;
	case SIRSIMDF64BinaryOperation::Divide: numericF64BinaryScalarOp<SIRSIMDF64BinaryOperation::Divide>(rStream); break;
	case SIRSIMDF64BinaryOperation::Min: numericF64BinaryScalarOp<SIRSIMDF64BinaryOperation::Min>(rStream); break;
	case SIRSIMDF64BinaryOperation::Max: numericF64BinaryScalarOp<SIRSIMDF64BinaryOperation::Max>(rStream); break;
	case SIRSIMDF64BinaryOperation::Remainder: numericF64BinaryScalarOp<SIRSIMDF64BinaryOperation::Remainder>(rStream); break;
	case SIRSIMDF64BinaryOperation::Mod: numericF64BinaryScalarOp<SIRSIMDF64BinaryOperation::Mod>(rStream); break;
	case SIRSIMDF64BinaryOperation::Pow: numericF64BinaryScalarOp<SIRSIMDF64BinaryOperation::Pow>(rStream); break;
	case SIRSIMDF64BinaryOperation::Atan2: numericF64BinaryScalarOp<SIRSIMDF64BinaryOperation::Atan2>(rStream); break;
	}
}
template<SIRSIMDIntegerOperation Op,typename T> inline void numericIntegerScalarOp(const SIRSIMDBinaryStream<T>& rStream) noexcept
{
	constexpr uint32_t WIDTH=sizeof(T)*8;
	constexpr T SIGN_BIT=T(uint64_t(1)<<(WIDTH-1));
	constexpr T MAX_VALUE=std::numeric_limits<T>::max();
	for(uint32_t i=0;i<rStream.nCount;++i) {
		const T nLeft=rStream.pLeft[i];
		const T nRight=rStream.pRight[i];
		if constexpr(Op==SIRSIMDIntegerOperation::Add) { rStream.pOutput[i]=T(uint64_t(nLeft)+uint64_t(nRight)); }
		else if constexpr(Op==SIRSIMDIntegerOperation::Subtract) { rStream.pOutput[i]=T(uint64_t(nLeft)-uint64_t(nRight)); }
		else if constexpr(Op==SIRSIMDIntegerOperation::Multiply) { rStream.pOutput[i]=T(uint64_t(nLeft)*uint64_t(nRight)); }
		else if constexpr(Op==SIRSIMDIntegerOperation::And) { rStream.pOutput[i]=T(nLeft&nRight); }
		else if constexpr(Op==SIRSIMDIntegerOperation::Or) { rStream.pOutput[i]=T(nLeft|nRight); }
		else if constexpr(Op==SIRSIMDIntegerOperation::Xor) { rStream.pOutput[i]=T(nLeft^nRight); }
		else if constexpr(Op==SIRSIMDIntegerOperation::AndNot) { rStream.pOutput[i]=T(nLeft&~nRight); }
		else if constexpr(Op==SIRSIMDIntegerOperation::Equal) { rStream.pOutput[i]=nLeft==nRight?MAX_VALUE:T(0); }
		else if constexpr(Op==SIRSIMDIntegerOperation::LessUnsigned) { rStream.pOutput[i]=nLeft<nRight?MAX_VALUE:T(0); }
		else if constexpr(Op==SIRSIMDIntegerOperation::LessSigned) { rStream.pOutput[i]=(nLeft^SIGN_BIT)<(nRight^SIGN_BIT)?MAX_VALUE:T(0); }
		else if constexpr(Op==SIRSIMDIntegerOperation::MinUnsigned) { rStream.pOutput[i]=nLeft<nRight?nLeft:nRight; }
		else if constexpr(Op==SIRSIMDIntegerOperation::MaxUnsigned) { rStream.pOutput[i]=nLeft<nRight?nRight:nLeft; }
		else if constexpr(Op==SIRSIMDIntegerOperation::MinSigned) { rStream.pOutput[i]=(nLeft^SIGN_BIT)<(nRight^SIGN_BIT)?nLeft:nRight; }
		else if constexpr(Op==SIRSIMDIntegerOperation::MaxSigned) { rStream.pOutput[i]=(nLeft^SIGN_BIT)<(nRight^SIGN_BIT)?nRight:nLeft; }
		else if constexpr(Op==SIRSIMDIntegerOperation::ShiftLeft) { rStream.pOutput[i]=nRight>=WIDTH?T(0):T(uint64_t(nLeft)<<nRight); }
		else if constexpr(Op==SIRSIMDIntegerOperation::ShiftRight) { rStream.pOutput[i]=nRight>=WIDTH?T(0):T(nLeft>>nRight); }
		else if constexpr(Op==SIRSIMDIntegerOperation::ShiftRightSigned) { rStream.pOutput[i]=arithmeticShiftRight(nLeft,nRight); }
	}
}
template<typename T> inline void numericIntegerScalar(SIRSIMDIntegerOperation eOp,const SIRSIMDBinaryStream<T>& rStream) noexcept
{
	switch(eOp) {
	case SIRSIMDIntegerOperation::Add: numericIntegerScalarOp<SIRSIMDIntegerOperation::Add,T>(rStream); break;
	case SIRSIMDIntegerOperation::Subtract: numericIntegerScalarOp<SIRSIMDIntegerOperation::Subtract,T>(rStream); break;
	case SIRSIMDIntegerOperation::Multiply: numericIntegerScalarOp<SIRSIMDIntegerOperation::Multiply,T>(rStream); break;
	case SIRSIMDIntegerOperation::And: numericIntegerScalarOp<SIRSIMDIntegerOperation::And,T>(rStream); break;
	case SIRSIMDIntegerOperation::Or: numericIntegerScalarOp<SIRSIMDIntegerOperation::Or,T>(rStream); break;
	case SIRSIMDIntegerOperation::Xor: numericIntegerScalarOp<SIRSIMDIntegerOperation::Xor,T>(rStream); break;
	case SIRSIMDIntegerOperation::AndNot: numericIntegerScalarOp<SIRSIMDIntegerOperation::AndNot,T>(rStream); break;
	case SIRSIMDIntegerOperation::Equal: numericIntegerScalarOp<SIRSIMDIntegerOperation::Equal,T>(rStream); break;
	case SIRSIMDIntegerOperation::LessUnsigned: numericIntegerScalarOp<SIRSIMDIntegerOperation::LessUnsigned,T>(rStream); break;
	case SIRSIMDIntegerOperation::LessSigned: numericIntegerScalarOp<SIRSIMDIntegerOperation::LessSigned,T>(rStream); break;
	case SIRSIMDIntegerOperation::MinUnsigned: numericIntegerScalarOp<SIRSIMDIntegerOperation::MinUnsigned,T>(rStream); break;
	case SIRSIMDIntegerOperation::MaxUnsigned: numericIntegerScalarOp<SIRSIMDIntegerOperation::MaxUnsigned,T>(rStream); break;
	case SIRSIMDIntegerOperation::MinSigned: numericIntegerScalarOp<SIRSIMDIntegerOperation::MinSigned,T>(rStream); break;
	case SIRSIMDIntegerOperation::MaxSigned: numericIntegerScalarOp<SIRSIMDIntegerOperation::MaxSigned,T>(rStream); break;
	case SIRSIMDIntegerOperation::ShiftLeft: numericIntegerScalarOp<SIRSIMDIntegerOperation::ShiftLeft,T>(rStream); break;
	case SIRSIMDIntegerOperation::ShiftRight: numericIntegerScalarOp<SIRSIMDIntegerOperation::ShiftRight,T>(rStream); break;
	case SIRSIMDIntegerOperation::ShiftRightSigned: numericIntegerScalarOp<SIRSIMDIntegerOperation::ShiftRightSigned,T>(rStream); break;
	}
}
inline void numericEncode16Scalar(SIRSIMD16BitFloat eFormat,uint16_t* pOut,const float* pIn,uint32_t nCount) noexcept
{
	const uint32_t nExponent=eFormat==SIRSIMD16BitFloat::Float16?5:8;
	const uint32_t nFraction=15-nExponent;
	for(uint32_t i=0;i<nCount;++i) { pOut[i]=uint16_t(encodePackedFloat(pIn[i],nExponent,nFraction,true)); }
}
inline void numericDecode16Scalar(SIRSIMD16BitFloat eFormat,float* pOut,const uint16_t* pIn,uint32_t nCount) noexcept
{
	const uint32_t nExponent=eFormat==SIRSIMD16BitFloat::Float16?5:8;
	const uint32_t nFraction=15-nExponent;
	for(uint32_t i=0;i<nCount;++i) { pOut[i]=float(decodePackedFloat(pIn[i],nExponent,nFraction,true)); }
}
inline SIRSIMDNumericKernelTable getScalarNumericKernels(void) noexcept
{
	return {numericF64UnaryScalar,numericF64BinaryScalar,numericIntegerScalar<uint8_t>,numericIntegerScalar<uint16_t>,numericIntegerScalar<uint32_t>,numericIntegerScalar<uint64_t>,numericEncode16Scalar,numericDecode16Scalar};
}
#endif
