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

#ifndef __SIR_PACKEDVEC_H__
#define __SIR_PACKEDVEC_H__

#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif

#include <Core/Math/Packing/SIRPackedFormat.h>
#include <Core/Math/SIRMathTraits.h>
#include <utility>

// Independent of the process floating-point rounding mode.
SIR_FORCEINLINE long double roundPackedEven(long double fValue) noexcept
{
	const long double fFloor=std::floor(fValue);
	const long double fFraction=fValue-fFloor;
	return fFloor+(fFraction>0.5L || (fFraction==0.5L && std::fmod(fFloor,2.0L)!=0));
}
// Encode IEEE-like floating formats directly; no intermediate FP32 narrowing.
SIR_FORCEINLINE uint64_t encodePackedFloat(long double fValue,uint32_t nExponentBits,uint32_t nFractionBits,bool bSigned) noexcept
{
	const uint64_t nExponentMax=maskBits<uint64_t>(nExponentBits);
	const uint64_t nInfinity=nExponentMax<<nFractionBits;
	const uint64_t nSign=bSigned && std::signbit(fValue) ? uint64_t(1)<<(nExponentBits+nFractionBits) : 0;
	if (std::isnan(fValue)) { return nSign|nInfinity|(uint64_t(1)<<(nFractionBits-1)); }
	if (!bSigned && fValue<0) { return 0; }
	fValue=std::fabs(fValue);
	if (std::isinf(fValue)) { return nSign|nInfinity; }
	if (fValue==0) { return nSign; }
	const int nBias=int(nExponentMax>>1);
	int nExponent=0;
	const long double fMantissa=std::frexp(fValue,&nExponent);
	const int nEncoded=nExponent-1+nBias;
	if (nEncoded>=int(nExponentMax)) { return nSign|nInfinity; }
	if (nEncoded<=0) {
		const uint64_t nFraction=uint64_t(roundPackedEven(std::ldexp(fValue,nBias-1+int(nFractionBits))));
		return nSign|nFraction;
	}
	const uint64_t nFraction=uint64_t(roundPackedEven(std::ldexp(fMantissa*2-1,int(nFractionBits))));
	return nSign|((uint64_t(nEncoded)<<nFractionBits)+nFraction);
}
SIR_FORCEINLINE long double decodePackedFloat(uint64_t nValue,uint32_t nExponentBits,uint32_t nFractionBits,bool bSigned) noexcept
{
	const uint64_t nExponentMax=maskBits<uint64_t>(nExponentBits);
	const uint64_t nExponent=(nValue>>nFractionBits)&nExponentMax;
	const uint64_t nFraction=nValue&maskBits<uint64_t>(nFractionBits);
	const int nBias=int(nExponentMax>>1);
	long double fValue;
	if (nExponent==nExponentMax) {
		fValue=nFraction ? std::numeric_limits<long double>::quiet_NaN() : std::numeric_limits<long double>::infinity();
	} else if (nExponent==0) {
		fValue=std::ldexp(static_cast<long double>(nFraction),1-nBias-int(nFractionBits));
	} else {
		fValue=std::ldexp(static_cast<long double>((uint64_t(1)<<nFractionBits)|nFraction),int(nExponent)-nBias-int(nFractionBits));
	}
	return bSigned && (nValue>>(nExponentBits+nFractionBits)) ? -fValue : fValue;
}
template<typename Field,typename T> SIR_FORCEINLINE SIRPackStatus encodePackedField(T value,SIRPackPolicy ePolicy,uint64_t& rOut) noexcept
{
	static_assert(std::is_arithmetic<T>::value,"builtin scalar or custom codec required");
	constexpr uint64_t MASK=maskBits<uint64_t>(Field::Width);
	if constexpr (Field::Integer) {
		static_assert(std::is_integral<T>::value,"integer fields require exact integer inputs");
		constexpr uint64_t HI=Field::Signed ? MASK>>1 : MASK;
		constexpr int64_t LO=Field::Signed ? -1-int64_t(MASK>>1) : 0;
		if constexpr (std::is_signed<T>::value) {
			if (value<0) {
				if (int64_t(value)<LO) {
					if (ePolicy==SIRPackPolicy::Checked) { return SIRPackStatus::OutOfRange; }
					rOut=uint64_t(LO)&MASK;
				} else { rOut=uint64_t(value)&MASK; }
				return SIRPackStatus::Ok;
			}
		}
		if (uint64_t(value)>HI) {
			if (ePolicy==SIRPackPolicy::Checked) { return SIRPackStatus::OutOfRange; }
			rOut=HI;
		} else { rOut=uint64_t(value); }
	} else if constexpr (Field::Fixed || Field::Normal) {
		constexpr long double HI=Field::Signed ? static_cast<long double>(MASK>>1) : static_cast<long double>(MASK);
		constexpr long double LO=Field::Signed ? (Field::Normal ? -HI : -HI-1) : 0;
		long double fScaled=static_cast<long double>(value);
		if (std::isnan(fScaled)) {
			if (ePolicy==SIRPackPolicy::Checked) { return SIRPackStatus::OutOfRange; }
			fScaled=0;
		}
		if constexpr (Field::Normal) { fScaled*=HI; }
		else { fScaled=std::ldexp(fScaled,Field::Fraction); }
		if (!std::isfinite(fScaled) || fScaled<LO || fScaled>HI) {
			if (ePolicy==SIRPackPolicy::Checked) { return SIRPackStatus::OutOfRange; }
			fScaled=fScaled<LO ? LO : HI;
		}
		rOut=uint64_t(int64_t(roundPackedEven(fScaled)))&MASK;
	} else {
		constexpr bool SIGNED_FLOAT=Field::Kind!=SIRPackedEncoding::UFloat;
		constexpr uint32_t EXPONENT=Field::Kind==SIRPackedEncoding::BFloat16 ? 8 : 5;
		constexpr uint32_t FRACTION=Field::Width-EXPONENT-uint32_t(SIGNED_FLOAT);
		const long double fValue=static_cast<long double>(value);
		if constexpr (!SIGNED_FLOAT) {
			if (fValue<0 && ePolicy==SIRPackPolicy::Checked) { return SIRPackStatus::OutOfRange; }
		}
		const uint64_t nValue=encodePackedFloat(fValue,EXPONENT,FRACTION,SIGNED_FLOAT);
		if (ePolicy==SIRPackPolicy::Checked && std::isfinite(fValue) && !std::isfinite(decodePackedFloat(nValue,EXPONENT,FRACTION,SIGNED_FLOAT))) {
			return SIRPackStatus::OutOfRange;
		}
		rOut=nValue;
	}
	return SIRPackStatus::Ok;
}
template<typename Field,typename T> SIR_FORCEINLINE T decodePackedField(uint64_t nValue) noexcept
{
	if constexpr (Field::Integer) {
		static_assert(std::is_integral<T>::value || std::is_floating_point<T>::value,"invalid decode type");
		if constexpr (std::is_integral<T>::value) {
			static_assert(!Field::Signed || std::is_signed<T>::value,"signed output required");
			static_assert(std::numeric_limits<T>::digits >= Field::Width-uint32_t(Field::Signed),"destination cannot represent field");
		}
		if constexpr (Field::Signed) { return static_cast<T>(signExtend(nValue,Field::Width)); }
		else { return static_cast<T>(nValue); }
	} else {
		static_assert(std::is_floating_point<T>::value,"floating destination required");
		if constexpr (Field::Normal || Field::Fixed) {
			long double fValue=Field::Signed ? static_cast<long double>(signExtend(nValue,Field::Width)) : static_cast<long double>(nValue);
			if constexpr (Field::Normal) {
				constexpr uint64_t HI=maskBits<uint64_t>(Field::Width-uint32_t(Field::Signed));
				fValue/=static_cast<long double>(HI);
				if constexpr (Field::Signed) { if (fValue<-1) { fValue=-1; } }
			} else { fValue=std::ldexp(fValue,-int(Field::Fraction)); }
			return static_cast<T>(fValue);
		} else {
			constexpr bool SIGNED_FLOAT=Field::Kind!=SIRPackedEncoding::UFloat;
			constexpr uint32_t EXPONENT=Field::Kind==SIRPackedEncoding::BFloat16 ? 8 : 5;
			constexpr uint32_t FRACTION=Field::Width-EXPONENT-uint32_t(SIGNED_FLOAT);
			return static_cast<T>(decodePackedFloat(nValue,EXPONENT,FRACTION,SIGNED_FLOAT));
		}
	}
}
template<uint32_t I,typename Format,typename T> SIR_FORCEINLINE T getField(const SIRPackedVec<Format>& rValue) noexcept
{
	return decodePackedField<typename Format::template Field<I>,T>(getBits<I>(rValue));
}
template<uint32_t I,typename Format,typename T> SIR_FORCEINLINE SIRPackStatus setField(SIRPackedVec<Format>& rValue,T value,SIRPackPolicy ePolicy=SIRPackPolicy::Checked) noexcept
{
	uint64_t nBits=0;
	const SIRPackStatus eStatus=encodePackedField<typename Format::template Field<I>>(value,ePolicy,nBits);
	if (eStatus!=SIRPackStatus::Ok) { return eStatus; }
	return setBits<I>(rValue,nBits);
}
template<typename Format,typename V,size_t... I> SIR_FORCEINLINE SIRPackStatus packFields(const V& rValue,SIRPackedVec<Format>& rOut,SIRPackPolicy ePolicy,std::index_sequence<I...>) noexcept
{
	using Traits=SIRVectorTraits<V>;
	static_assert(Traits::Dimensions==Format::Dimensions,"packing dimension mismatch");
	SIRPackedVec<Format> result{};
	SIRPackStatus eStatus=SIRPackStatus::Ok;
	const bool bSuccess=((eStatus=setField<I>(result,Traits::get(rValue,I),ePolicy),eStatus==SIRPackStatus::Ok)&&...);
	if (bSuccess) { rOut=result; }
	return eStatus;
}
template<typename Format,typename V> SIR_FORCEINLINE SIRPackedVec<Format> pack(const V& rValue) noexcept
{
	SIRPackedVec<Format> out{};
	packFields(rValue,out,SIRPackPolicy::Saturate,std::make_index_sequence<Format::Dimensions>{});
	return out;
}
template<typename Format,typename V> SIR_FORCEINLINE SIRPackStatus tryPack(const V& rValue,SIRPackedVec<Format>& rOut) noexcept
{
	return packFields(rValue,rOut,SIRPackPolicy::Checked,std::make_index_sequence<Format::Dimensions>{});
}
template<typename Out,typename Format,size_t... I> SIR_FORCEINLINE Out unpackFields(const SIRPackedVec<Format>& rValue,std::index_sequence<I...>) noexcept
{
	using Traits=SIRVectorTraits<Out>;
	static_assert(!SIRMathIsView<Out>::value,"owning vector destination required");
	static_assert(Traits::Dimensions==Format::Dimensions,"unpacking dimension mismatch");
	Out out{};
	(Traits::set(out,I,getField<I,Format,typename Traits::ComponentType>(rValue)),...);
	return out;
}
template<typename Out,typename Format> SIR_FORCEINLINE Out unpack(const SIRPackedVec<Format>& rValue) noexcept
{
	return unpackFields<Out>(rValue,std::make_index_sequence<Format::Dimensions>{});
}
template<typename Out,typename In> SIR_FORCEINLINE SIRPackStatus checkPackedStream(Out* pOut,size_t nCapacity,const In* pIn,size_t nCount) noexcept
{
	if (nCount>nCapacity) { return SIRPackStatus::InsufficientCapacity; }
	if (nCount==0) { return SIRPackStatus::Ok; }
	if (!pOut || !pIn || nCount>SIZE_MAX/sizeof(Out)) { return SIRPackStatus::InvalidArgument; }
	if (nCount>SIZE_MAX/sizeof(In)) { return SIRPackStatus::InvalidArgument; }
	const uintptr_t iOut=reinterpret_cast<uintptr_t>(pOut);
	const uintptr_t iIn=reinterpret_cast<uintptr_t>(pIn);
	const bool bOverlap=iOut<=iIn ? iIn-iOut<nCount*sizeof(Out) : iOut-iIn<nCount*sizeof(In);
	return bOverlap ? SIRPackStatus::InvalidArgument : SIRPackStatus::Ok;
}
template<typename Format,typename V> SIR_FORCEINLINE SIRPackStatus packStream(SIRPackedVec<Format>* pOut,size_t nCapacity,const V* pIn,size_t nCount) noexcept
{
	const SIRPackStatus eStatus=checkPackedStream(pOut,nCapacity,pIn,nCount);
	if (eStatus!=SIRPackStatus::Ok) { return eStatus; }
	for (size_t i=0;i<nCount;++i) { pOut[i]=pack<Format>(pIn[i]); }
	return SIRPackStatus::Ok;
}
template<typename Out,typename Format> SIR_FORCEINLINE SIRPackStatus unpackStream(Out* pOut,size_t nCapacity,const SIRPackedVec<Format>* pIn,size_t nCount) noexcept
{
	const SIRPackStatus eStatus=checkPackedStream(pOut,nCapacity,pIn,nCount);
	if (eStatus!=SIRPackStatus::Ok) { return eStatus; }
	for (size_t i=0;i<nCount;++i) { pOut[i]=unpack<Out>(pIn[i]); }
	return SIRPackStatus::Ok;
}
template<uint32_t B> using SIRUNormField=SIRPackedField<B,SIRPackedEncoding::UNorm>;
template<uint32_t B> using SIRSNormField=SIRPackedField<B,SIRPackedEncoding::SNorm>;
using SIRPosition141412=SIRPackedFormat<SIRUNormField<14>,SIRUNormField<14>,SIRUNormField<12>>;
using SIRPackedPosition=SIRPackedVec<SIRPosition141412>;
using SIRRGB332=SIRPackedFormat<SIRUNormField<3>,SIRUNormField<3>,SIRUNormField<2>>;
using SIRRGB565=SIRPackedFormat<SIRUNormField<5>,SIRUNormField<6>,SIRUNormField<5>>;
using SIRRGBA5551=SIRPackedFormat<SIRUNormField<5>,SIRUNormField<5>,SIRUNormField<5>,SIRUNormField<1>>;
using SIRRGBA4444=SIRPackedFormat<SIRUNormField<4>,SIRUNormField<4>,SIRUNormField<4>,SIRUNormField<4>>;
using SIRRGBA8=SIRPackedFormat<SIRUNormField<8>,SIRUNormField<8>,SIRUNormField<8>,SIRUNormField<8>>;
using SIRUNorm8x3=SIRPackedFormat<SIRUNormField<8>,SIRUNormField<8>,SIRUNormField<8>>;
using SIRUNorm16x3=SIRPackedFormat<SIRUNormField<16>,SIRUNormField<16>,SIRUNormField<16>>;
using SIRNormal1010102=SIRPackedFormat<SIRSNormField<10>,SIRSNormField<10>,SIRSNormField<10>,SIRSNormField<2>>;
using SIRFloat16Field=SIRPackedField<16,SIRPackedEncoding::Float16>;
using SIRBFloat16Field=SIRPackedField<16,SIRPackedEncoding::BFloat16>;
using SIRHalf2Format=SIRPackedFormat<SIRFloat16Field,SIRFloat16Field>;
using SIRHalf3Format=SIRPackedFormat<SIRFloat16Field,SIRFloat16Field,SIRFloat16Field>;
using SIRHalf4Format=SIRPackedFormat<SIRFloat16Field,SIRFloat16Field,SIRFloat16Field,SIRFloat16Field>;
using SIRR11G11B10=SIRPackedFormat<SIRPackedField<11,SIRPackedEncoding::UFloat>,SIRPackedField<11,SIRPackedEncoding::UFloat>,SIRPackedField<10,SIRPackedEncoding::UFloat>>;
static_assert(sizeof(SIRPackedPosition)==5 && sizeof(SIRPackedVec<SIRHalf3Format>)==6,"packed vector ABI");
#endif
