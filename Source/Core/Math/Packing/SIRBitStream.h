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

#ifndef __SIR_BITSTREAM_H__
#define __SIR_BITSTREAM_H__

#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif

#include <Core/Math/Packing/SIRBitPacking.h>
enum class SIRPackStatus : uint8_t { Ok, InvalidArgument, OutOfRange, InsufficientCapacity, UnsupportedFormat };
struct SIRBitReader { const uint8_t* pBytes; size_t nBytes; size_t nBitCursor; };
struct SIRBitWriter { uint8_t* pBytes; size_t nBytes; size_t nBitCursor; };
SIR_FORCEINLINE SIRPackStatus checkBitRange(const void* pBytes,size_t nBytes,size_t iCursor,uint32_t nBits) noexcept
{
	if (nBits > 64 || nBytes > SIZE_MAX/8 || (!pBytes && nBytes)) { return SIRPackStatus::InvalidArgument; }
	const size_t nCapacity=nBytes*8;
	if (iCursor > nCapacity) { return SIRPackStatus::InvalidArgument; }
	return nBits > nCapacity-iCursor ? SIRPackStatus::InsufficientCapacity : SIRPackStatus::Ok;
}
SIR_FORCEINLINE SIRPackStatus tryReadBits(SIRBitReader& rReader,uint32_t nBits,uint64_t& rOut) noexcept
{
	const SIRPackStatus eStatus=checkBitRange(rReader.pBytes,rReader.nBytes,rReader.nBitCursor,nBits);
	if (eStatus != SIRPackStatus::Ok) { return eStatus; }
	uint64_t nResult=0;
	for (uint32_t i=0;i<nBits;) {
		const size_t iBit=rReader.nBitCursor+i;
		const uint32_t iShift=uint32_t(iBit&7);
		const uint32_t nChunk=(nBits-i < 8-iShift) ? nBits-i : 8-iShift;
		nResult|=uint64_t((rReader.pBytes[iBit/8]>>iShift)&maskBits<uint8_t>(nChunk))<<i;
		i+=nChunk;
	}
	rReader.nBitCursor+=nBits;
	rOut=nResult;
	return SIRPackStatus::Ok;
}
SIR_FORCEINLINE SIRPackStatus tryWriteBits(SIRBitWriter& rWriter,uint32_t nBits,uint64_t nValue) noexcept
{
	const SIRPackStatus eStatus=checkBitRange(rWriter.pBytes,rWriter.nBytes,rWriter.nBitCursor,nBits);
	if (eStatus != SIRPackStatus::Ok) { return eStatus; }
	if (!nBits) { return SIRPackStatus::Ok; }
	if (nValue > maskBits<uint64_t>(nBits)) { return SIRPackStatus::OutOfRange; }
	for (uint32_t i=0;i<nBits;) {
		const size_t iBit=rWriter.nBitCursor+i;
		const uint32_t iShift=uint32_t(iBit&7);
		const uint32_t nChunk=(nBits-i < 8-iShift) ? nBits-i : 8-iShift;
		const uint8_t nField=uint8_t((nValue>>i)&maskBits<uint8_t>(nChunk));
		tryInsertBits(rWriter.pBytes[iBit/8],nField,iShift,nChunk);
		i+=nChunk;
	}
	rWriter.nBitCursor+=nBits;
	return SIRPackStatus::Ok;
}
#endif
