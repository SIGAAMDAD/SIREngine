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

#ifndef __SIR_PACKEDFORMAT_H__
#define __SIR_PACKEDFORMAT_H__

#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif

#include <Core/Math/Packing/SIRBitStream.h>
#include <tuple>

enum class SIRPackedEncoding : uint8_t { UInt, SInt, UNorm, SNorm, FixedUnsigned, FixedSigned, Float16, BFloat16, UFloat };
enum class SIRPackPolicy : uint8_t { Checked, Saturate };
template<uint32_t Bits,SIRPackedEncoding Encoding,uint32_t FractionBits=0> struct SIRPackedField
{
	static constexpr uint32_t Width = Bits;
	static constexpr SIRPackedEncoding Kind = Encoding;
	static constexpr uint32_t Fraction = FractionBits;
	static constexpr bool Integer = Encoding==SIRPackedEncoding::UInt || Encoding==SIRPackedEncoding::SInt;
	static constexpr bool Signed = Encoding==SIRPackedEncoding::SInt || Encoding==SIRPackedEncoding::SNorm || Encoding==SIRPackedEncoding::FixedSigned;
	static constexpr bool Fixed = Encoding==SIRPackedEncoding::FixedUnsigned || Encoding==SIRPackedEncoding::FixedSigned;
	static constexpr bool Normal = Encoding==SIRPackedEncoding::UNorm || Encoding==SIRPackedEncoding::SNorm;
	static_assert(Bits>0 && Bits<=64,"invalid field width");
	static_assert(!Normal || Bits<=32,"normalized width exceeds 32");
	static_assert(Encoding!=SIRPackedEncoding::SNorm || Bits>=2,"signed normalized field requires two bits");
	static_assert(!Fixed || (Bits<=32 && (!Signed || Bits>=2)),"fixed field width");
	static_assert(Fixed ? FractionBits<=Bits-uint32_t(Signed) : FractionBits==0,"invalid fraction width");
	static_assert((Encoding!=SIRPackedEncoding::Float16 && Encoding!=SIRPackedEncoding::BFloat16) || Bits==16,"float16 requires sixteen bits");
	static_assert(Encoding!=SIRPackedEncoding::UFloat || Bits==10 || Bits==11,"unsupported unsigned float width");
	static_assert(uint32_t(Encoding)<=uint32_t(SIRPackedEncoding::UFloat),"invalid encoding");
};
template<typename... Fields> struct SIRPackedFormat
{
	static constexpr size_t Dimensions=sizeof...(Fields);
	static constexpr size_t TotalBits=(size_t(Fields::Width)+...+0);
	static constexpr size_t ByteSize=(TotalBits+7)/8;
	static_assert(Dimensions>0 && TotalBits<=128,"format exceeds supported bit width");
	template<size_t I> using Field=typename std::tuple_element<I,std::tuple<Fields...>>::type;
	template<size_t I> static constexpr size_t offset() noexcept
	{
		static_assert(I<Dimensions,"field index");
		constexpr uint32_t szWidths[]={Fields::Width...};
		size_t nOffset=0;
		for (size_t i=0;i<I;++i) { nOffset+=szWidths[i]; }
		return nOffset;
	}
};
template<typename Format> struct SIRPackedVec
{
	uint8_t szBytes[Format::ByteSize]{};
};
template<uint32_t I,typename Format> SIR_FORCEINLINE uint64_t getBits(const SIRPackedVec<Format>& rValue) noexcept
{
	SIRBitReader reader{rValue.szBytes,Format::ByteSize,Format::template offset<I>()};
	uint64_t out{};
	tryReadBits(reader,Format::template Field<I>::Width,out);
	return out;
}
template<uint32_t I,typename Format> SIR_FORCEINLINE SIRPackStatus setBits(SIRPackedVec<Format>& rValue,uint64_t nBits) noexcept
{
	SIRBitWriter writer{rValue.szBytes,Format::ByteSize,Format::template offset<I>()};
	const SIRPackStatus eStatus=tryWriteBits(writer,Format::template Field<I>::Width,nBits);
	if (eStatus==SIRPackStatus::Ok && Format::TotalBits%8!=0) {
		rValue.szBytes[Format::ByteSize-1]&=maskBits<uint8_t>(Format::TotalBits%8);
	}
	return eStatus;
}
#endif
