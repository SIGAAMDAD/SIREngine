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

#ifndef __SIR_BITPACKING_H__
#define __SIR_BITPACKING_H__

#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif

#include <limits>
#include <type_traits>
#include <cstring>

template<typename U> constexpr U maskBits(uint32_t nBits) noexcept
{
	static_assert(std::is_unsigned<U>::value && !std::is_same<U,bool>::value,"unsigned word required");
	constexpr uint32_t WIDTH = std::numeric_limits<U>::digits;
	if (nBits >= WIDTH) { return std::numeric_limits<U>::max(); }
	return U((uint64_t(1)<<nBits)-1);
}
template<typename U> constexpr bool tryExtractBits(U nWord,uint32_t iOffset,uint32_t nBits,U& rOut) noexcept
{
	constexpr uint32_t WIDTH = std::numeric_limits<U>::digits;
	if (iOffset > WIDTH || nBits > WIDTH-iOffset) { return false; }
	rOut = nBits == 0 ? U(0) : U((nWord >> iOffset)&maskBits<U>(nBits));
	return true;
}
template<typename U> constexpr bool tryInsertBits(U& rWord,U nField,uint32_t iOffset,uint32_t nBits) noexcept
{
	constexpr uint32_t WIDTH = std::numeric_limits<U>::digits;
	if (iOffset > WIDTH || nBits > WIDTH-iOffset) { return false; }
	if (nBits == 0) { return true; }
	const U nMask = maskBits<U>(nBits);
	if (nField > nMask) { return false; }
	rWord = U((uint64_t(rWord)&~(uint64_t(nMask)<<iOffset))|(uint64_t(nField)<<iOffset));
	return true;
}
template<typename U> constexpr U extractBits(U nWord,uint32_t iOffset,uint32_t nBits) noexcept
{
	U out{};
	tryExtractBits(nWord,iOffset,nBits,out);
	return out;
}
template<typename U> constexpr U insertBits(U nWord,U nField,uint32_t iOffset,uint32_t nBits) noexcept
{
	tryInsertBits(nWord,nField,iOffset,nBits);
	return nWord;
}
constexpr int64_t signExtend(uint64_t nWord,uint32_t nBits) noexcept
{
	if (nBits == 0 || nBits > 64) { return 0; }
	const uint64_t nMask = maskBits<uint64_t>(nBits);
	const uint64_t nValue = nWord & nMask;
	const uint64_t nSign = uint64_t(1) << (nBits-1);
	if (!(nValue & nSign)) { return int64_t(nValue); }
	return -1-int64_t(nMask ^ nValue);
}
template<typename U> constexpr U rotateLeft(U nValue,uint32_t nShift) noexcept
{
	constexpr uint32_t WIDTH=std::numeric_limits<U>::digits;
	nShift %= WIDTH;
	return nShift ? U((uint64_t(nValue)<<nShift)|(nValue>>(WIDTH-nShift))) : nValue;
}
template<typename U> constexpr U rotateRight(U nValue,uint32_t nShift) noexcept
{
	constexpr uint32_t WIDTH=std::numeric_limits<U>::digits;
	return rotateLeft(nValue,WIDTH-(nShift%WIDTH));
}
template<typename U> constexpr U reverseBits(U nValue) noexcept
{
	U out{};
	for (uint32_t i=0;i<std::numeric_limits<U>::digits;++i) {
		out=U((uint64_t(out)<<1)|(nValue&1));
		nValue=U(nValue>>1);
	}
	return out;
}
template<typename Out,typename In> SIR_FORCEINLINE Out bitCast(const In& rIn) noexcept
{
	static_assert(sizeof(Out)==sizeof(In),"bitCast size");
	static_assert(std::is_trivially_copyable<Out>::value && std::is_trivially_copyable<In>::value,"bitCast types");
	Out out;
	memcpy(&out,&rIn,sizeof(out));
	return out;
}
template<uint32_t N> constexpr uint64_t encodeMorton(const uint32_t (&szValue)[N]) noexcept
{
	static_assert(N==2 || N==3,"Morton dimensions");
	uint64_t out=0;
	for (uint32_t i=0;i<64/N;++i) {
		for (uint32_t j=0;j<N;++j) { out|=uint64_t((szValue[j]>>i)&1u)<<(i*N+j); }
	}
	return out;
}
template<uint32_t N> constexpr void decodeMorton(uint64_t nCode,uint32_t (&szValue)[N]) noexcept
{
	static_assert(N==2 || N==3,"Morton dimensions");
	for (uint32_t j=0;j<N;++j) {
		szValue[j]=0;
		for (uint32_t i=0;i<64/N;++i) { szValue[j]|=uint32_t((nCode>>(i*N+j))&1u)<<i; }
	}
}
#endif
