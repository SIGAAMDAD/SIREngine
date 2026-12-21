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

#include <Core/SIMD/SIRSIMDInline.h>
#include <Core/SIMD/Backends/SIRSIMDBackends.h>
#include <Core/Base/SIRCRCKernels.h>
#include <Core/Base/SIRBitOps.h>
#include <limits>
#include <Core/SIMD/Backends/Scalar/SIRSIMDScalar.h>
#include <Core/SIMD/Backends/Scalar/SIRSIMDScalarOps.h>

bool SIRSIMDScalar::equals( const void *pLeft, const void *pRight, uint32_t nBytes ) noexcept
{
	return nBytes == 0 || memcmp( pLeft, pRight, nBytes ) == 0;
}

bool SIRSIMDScalar::equalsAsciiInsensitive( const uint8_t *pLeft, const uint8_t *pRight, uint32_t nBytes ) noexcept
{
	return sirSIMDScalarOpsEqualsAsciiInsensitive( pLeft, pRight, nBytes );
}

uint32_t SIRSIMDScalar::findByte( const uint8_t *pData, uint32_t nBytes, uint8_t nNeedle ) noexcept
{
	for ( uint32_t i = 0; i < nBytes; ++i ) {
		if ( pData[i] == nNeedle ) {
			return i;
		}
	}
	return UINT32_MAX;
}

uint32_t SIRSIMDScalar::matchMask( const uint8_t *pData, uint32_t nValid, uint8_t nNeedle ) noexcept
{
	uint32_t nMask = 0;
	for ( uint32_t iByte = 0; iByte < nValid; ++iByte ) {
		nMask |= ( uint32_t )( pData[iByte] == nNeedle ) << iByte;
	}
	return nMask;
}

uint32_t SIRSIMDScalar::findU32( const uint32_t *pData, uint32_t nCount, uint32_t nNeedle ) noexcept
{
	return sirSIMDScalarOpsFindU32( pData, nCount, nNeedle );
}

uint64_t SIRSIMDScalar::countBits( const uint64_t *pData, uint32_t nWords ) noexcept
{
	return sirSIMDScalarOpsCountBits( pData, nWords );
}

float SIRSIMDScalar::sumFloat( const float *pData, uint32_t nCount ) noexcept
{
	return sirSIMDScalarOpsSumFloat( pData, nCount );
}

uint32_t SIRSIMDScalar::crc32( const uint8_t *pData, uint32_t nBytes, uint32_t nSeed ) noexcept
{
	return SIRCRCDetail::crc32Slice8( nSeed, pData, nBytes, SIRCRCDetail::CRC32_CASTAGNOLI_TABLE );
}

uint32_t SIRSIMDScalar::asciiPrefix( const uint8_t *pData, uint32_t nBytes ) noexcept
{
	return sirSIMDScalarOpsAsciiPrefix( pData, nBytes );
}

uint32_t SIRSIMDScalar::findLastByte( const uint8_t *pData, uint32_t nBytes, uint8_t nNeedle ) noexcept
{
	return sirSIMDScalarOpsFindLastByte( pData, nBytes, nNeedle );
}

uint32_t SIRSIMDScalar::findNotByte( const uint8_t *pData, uint32_t nBytes, uint8_t nNeedle ) noexcept
{
	return sirSIMDScalarOpsFindNotByte( pData, nBytes, nNeedle );
}

uint32_t SIRSIMDScalar::findEitherByte( const uint8_t *pData, uint32_t nBytes, uint8_t nFirst, uint8_t nSecond ) noexcept
{
	return sirSIMDScalarOpsFindEitherByte( pData, nBytes, nFirst, nSecond );
}

uint32_t SIRSIMDScalar::eitherMask( const uint8_t *pData, uint32_t nValid, uint8_t nFirst, uint8_t nSecond ) noexcept
{
	return sirSIMDScalarOpsEitherMask( pData, nValid, nFirst, nSecond );
}

uint32_t SIRSIMDScalar::highMask( const uint8_t *pData, uint32_t nValid ) noexcept
{
	return sirSIMDScalarOpsHighMask( pData, nValid );
}

uint32_t SIRSIMDScalar::countEqualU32( const uint32_t *pData, uint32_t nCount, uint32_t nNeedle ) noexcept
{
	return sirSIMDScalarOpsCountEqualU32( pData, nCount, nNeedle );
}

uint32_t SIRSIMDScalar::findNonzeroU64( const uint64_t *pData, uint32_t nWords ) noexcept
{
	return sirSIMDScalarOpsFindNonzeroU64( pData, nWords );
}

void SIRSIMDScalar::bitwiseWords( uint64_t *pOutput, const uint64_t *pLeft, const uint64_t *pRight, uint32_t nWords, SIRSIMDBitwiseOp eOp ) noexcept
{
	sirSIMDScalarOpsBitwiseWords( pOutput, pLeft, pRight, nWords, eOp );
}

uint64_t SIRSIMDScalar::countIntersection( const uint64_t *pLeft, const uint64_t *pRight, uint32_t nWords ) noexcept
{
	return sirSIMDScalarOpsCountIntersection( pLeft, pRight, nWords );
}

void SIRSIMDScalar::unpackFixedU8( uint8_t *pOutput, const uint8_t *pPacked, uint32_t nValues, uint8_t nBits ) noexcept
{
	sirSIMDScalarOpsUnpackFixedU8( pOutput, pPacked, nValues, nBits );
}

void SIRSIMDScalar::lowerAscii( uint8_t *pOutput, const uint8_t *pInput, uint32_t nBytes ) noexcept
{
	sirSIMDScalarOpsLowerAscii( pOutput, pInput, nBytes );
}

void SIRSIMDScalar::upperAscii( uint8_t *pOutput, const uint8_t *pInput, uint32_t nBytes ) noexcept
{
	sirSIMDScalarOpsUpperAscii( pOutput, pInput, nBytes );
}

size_t SIRSIMDScalar::matchingBytes( const uint8_t *pLeft, const uint8_t *pRight, size_t nCount ) noexcept
{
	size_t i = 0;
	while ( i < nCount && pLeft[i] == pRight[i] ) {
		++i;
	}
	return i;
}

bool SIRSIMDScalar::containsU32( const uint32_t *pData, uint32_t nCount, uint32_t nKey ) noexcept
{
	for ( uint32_t i = 0; i < nCount; ++i ) {
		if ( pData[i] == nKey ) {
			return true;
		}
	}
	return false;
}

uint32_t SIRSIMDScalar::matchU32Mask( const uint32_t *pData, uint32_t nCount, uint32_t nKey ) noexcept
{
	uint32_t nMask = 0;
	for ( uint32_t i = 0; i < nCount; ++i ) {
		nMask |= uint32_t( pData[i] == nKey ) << i;
	}
	return nMask;
}

uint32_t SIRSIMDScalar::lowerBound32( const SIRSIMDKeyRange& rRange, uint32_t nKey ) noexcept
{
	const uint8_t *pBytes = static_cast<const uint8_t *>( rRange.pData );
	uint32_t iFirst = 0, nCount = rRange.nCount;
	const uint32_t nSign = rRange.bSigned ? 0x80000000u : 0u;
	while ( nCount != 0 ) {
		const uint32_t nHalf = nCount / 2;
		uint32_t nValue;
		memcpy( &nValue, pBytes + size_t( iFirst + nHalf ) * rRange.nStride, sizeof( nValue ) );
		if ( ( nValue ^ nSign ) < ( nKey ^ nSign ) ) {
			iFirst += nHalf + 1;
			nCount -= nHalf + 1;
		} else {
			nCount = nHalf;
		}
	}
	return iFirst;
}

uint32_t SIRSIMDScalar::findProjected32( const SIRSIMDKeyRange& rRange, uint32_t nKey ) noexcept
{
	const uint8_t *pBytes = static_cast<const uint8_t *>( rRange.pData );
	for ( uint32_t i = 0; i < rRange.nCount; ++i ) {
		uint32_t nValue;
		memcpy( &nValue, pBytes + size_t( i ) * rRange.nStride, sizeof( nValue ) );
		if ( nValue == nKey ) {
			return i;
		}
	}
	return rRange.nCount;
}

void SIRSIMDScalar::flipWords( uint64_t *pWords, uint32_t nCount ) noexcept
{
	for ( uint32_t i = 0; i < nCount; ++i ) {
		pWords[i] = ~pWords[i];
	}
}

bool SIRSIMDScalar::anyWordGroup8( const uint64_t *pWords, uint64_t nInvert ) noexcept
{
	for ( uint32_t i = 0; i < 8; ++i ) {
		if ( ( pWords[i] ^ nInvert ) != 0 ) {
			return true;
		}
	}
	return false;
}

uint32_t SIRSIMDScalar::nonzeroMask4( const uint64_t *pWords, uint64_t nInvert ) noexcept
{
	uint32_t nMask = 0;
	for ( uint32_t i = 0; i < 4; ++i ) {
		nMask |= uint32_t( ( pWords[i] ^ nInvert ) != 0 ) << i;
	}
	return nMask;
}

uint32_t SIRSIMDScalar::maskedEqual4( const uint64_t *pWords, uint64_t nMask, uint64_t nKey ) noexcept
{
	uint32_t nResult = 0;
	for ( uint32_t i = 0; i < 4; ++i ) {
		nResult |= uint32_t( ( pWords[i] & nMask ) == nKey ) << i;
	}
	return nResult;
}

uint64_t SIRSIMDScalar::selectPacked4( const uint64_t *pWords, uint64_t nMask, uint64_t nKey, bool& rTerminal ) noexcept
{
	uint64_t nSelected = 0;
	rTerminal = false;
	for ( uint32_t i = 0; i < 4; ++i ) {
		const bool bMatch = ( pWords[i] & nMask ) == nKey;
		rTerminal |= bMatch | ( pWords[i] == 0 );
		nSelected |= pWords[i] & ( uint64_t( 0 ) - uint64_t( bMatch ) );
	}
	return nSelected;
}

uint32_t SIRSIMDScalar::signMask4( const uint64_t *pWords ) noexcept
{
	uint32_t nMask = 0;
	for ( uint32_t i = 0; i < 4; ++i ) {
		nMask |= uint32_t( pWords[i] >> 63 ) << i;
	}
	return nMask;
}

uint32_t SIRSIMDScalar::maskedEqual8( const uint64_t *pWords, uint64_t nMask, uint64_t nKey ) noexcept
{
	uint32_t nResult = 0;
	for ( uint32_t i = 0; i < 8; ++i ) {
		nResult |= uint32_t( ( pWords[i] & nMask ) == nKey ) << i;
	}
	return nResult;
}

uint64_t SIRSIMDScalar::selectPacked8( const uint64_t *pWords, uint64_t nMask, uint64_t nKey, bool& rTerminal ) noexcept
{
	uint64_t nSelected = 0;
	rTerminal = false;
	for ( uint32_t i = 0; i < 8; ++i ) {
		const bool bMatch = ( pWords[i] & nMask ) == nKey;
		rTerminal |= bMatch | ( pWords[i] == 0 );
		nSelected |= pWords[i] & ( uint64_t( 0 ) - uint64_t( bMatch ) );
	}
	return nSelected;
}

uint32_t SIRSIMDScalar::signMask8( const uint64_t *pWords ) noexcept
{
	uint32_t nMask = 0;
	for ( uint32_t i = 0; i < 8; ++i ) {
		nMask |= uint32_t( pWords[i] >> 63 ) << i;
	}
	return nMask;
}

uint64_t SIRSIMDScalar::selectPacked2( const uint64_t *pWords, uint64_t nMask, uint64_t nKey ) noexcept
{
	return ( pWords[0] & ( uint64_t( 0 ) - uint64_t( ( pWords[0] & nMask ) == nKey ) ) ) |
		   ( pWords[1] & ( uint64_t( 0 ) - uint64_t( ( pWords[1] & nMask ) == nKey ) ) );
}

uint64_t SIRSIMDScalar::countIntersectionAndNot( const uint64_t *pWords, const uint64_t *pOther, const uint64_t *pExcluded, uint32_t nWords ) noexcept
{
	uint64_t nTotal = 0;
	for ( uint32_t i = 0; i < nWords; ++i ) {
		nTotal += SIRBitOps::nativeCount( pWords[i] & pOther[i] & ~pExcluded[i] );
	}
	return nTotal;
}

uint32_t SIRSIMDScalar::unpackVarint32( uint64_t nPacked ) noexcept
{
	return SIRSIMDInline::unpackVarint32( nPacked );
}

uint64_t SIRSIMDScalar::extractBits( uint64_t nValue, uint64_t nMask ) noexcept
{
	if ( nMask == UINT64_C( 0x3f3f3f3f3f3f3f3f ) ) {
		return SIRSIMDInline::packCodes( nValue );
	}
	uint64_t nResult = 0, nBit = 1;
	while ( nMask != 0 ) {
		const uint64_t nLow = nMask & ( uint64_t( 0 ) - nMask );
		if ( nValue & nLow ) {
			nResult |= nBit;
		}
		nMask &= nMask - 1;
		nBit <<= 1;
	}
	return nResult;
}

uint32_t SIRSIMDScalar::selectSetBit( uint64_t nWord, uint32_t nOrdinal ) noexcept
{
	if ( nOrdinal >= 64 ) {
		return 64;
	}
	for ( ; nOrdinal != 0 && nWord != 0; --nOrdinal ) {
		nWord &= nWord - 1;
	}
	return SIRBitOps::firstBit( nWord );
}

SIRSIMDControlMasks SIRSIMDScalar::compareControl( const uint8_t *pControl, uint32_t nCount, uint8_t nFingerprint ) noexcept
{
	SIRSIMDControlMasks masks{};
	for ( uint32_t i = 0; i < nCount; ++i ) {
		const uint8_t nValue = pControl[i];
		masks.nCandidates |= uint32_t( nValue == nFingerprint ) << i;
		masks.nEmpty |= uint32_t( nValue == 0 ) << i;
		masks.nDeleted |= uint32_t( nValue == 2 ) << i;
	}
	return masks;
}

uint32_t SIRSIMDScalar::compactControlMask( const uint8_t *pControl, uint32_t iStart, uint32_t nCount, uint8_t nState ) noexcept
{
	uint32_t nResult = 0;
	for ( uint32_t i = 0; i < nCount; ++i ) {
		const uint32_t iSlot = iStart + i;
		const uint8_t nValue = ( pControl[iSlot / 2] >> ( ( iSlot & 1u ) * 4 ) ) & 15u;
		nResult |= uint32_t( nValue == nState ) << i;
	}
	return nResult;
}

uint32_t SIRSIMDScalar::compactLiveMask( const uint8_t *pControl, uint32_t iStart, uint32_t nCount ) noexcept
{
	uint32_t nResult = 0;
	for ( uint32_t i = 0; i < nCount; ++i ) {
		const uint32_t iSlot = iStart + i;
		nResult |= uint32_t( ( pControl[iSlot / 2] >> ( ( iSlot & 1u ) * 4 + 3 ) ) & 1u ) << i;
	}
	return nResult;
}

SIRSIMDControlMasks SIRSIMDScalar::compareCompactControl( const uint8_t *pControl, uint32_t nCount, uint8_t nFingerprint ) noexcept
{
	SIRSIMDControlMasks masks{};
	for ( uint32_t i = 0; i < nCount; ++i ) {
		const uint8_t nValue = ( pControl[i / 2] >> ( ( i & 1u ) * 4 ) ) & 15u;
		masks.nCandidates |= uint32_t( nValue == nFingerprint ) << i;
		masks.nEmpty |= uint32_t( nValue == 0 ) << i;
		masks.nDeleted |= uint32_t( nValue == 2 ) << i;
	}
	return masks;
}

void SIRSIMDScalar::shiftBytes( void *pDestination, const void *pSource, size_t nBytes, bool bRight ) noexcept
{
	( void )bRight;
	if ( nBytes != 0 ) {
		memmove( pDestination, pSource, nBytes );
	}
}

void SIRSIMDScalar::compactEight( uint32_t *pOutput, const uint32_t *pInput, uint32_t nMask ) noexcept
{
	uint32_t iOutput = 0;
	for ( uint32_t i = 0; i < 8; ++i ) {
		if ( nMask & ( 1u << i ) ) {
			pOutput[iOutput++] = pInput[i];
		}
	}
}

uint32_t SIRSIMDScalar::validPrefix( const uint64_t *pValues, uint32_t nCount, uint64_t nLimit ) noexcept
{
	uint32_t i = 0;
	while ( i < nCount && pValues[i] <= nLimit ) {
		++i;
	}
	return i;
}

void SIRSIMDScalar::unpackBitRange32( const SIRSIMDPackedRange& rRange, uint32_t *pValues ) noexcept
{
	uint64_t iBit = rRange.iBit;
	for ( uint32_t i = 0; i < rRange.nCount; ++i, iBit += rRange.nBits ) {
		pValues[i] = sirSIMDReadPacked32( rRange.pWords, iBit, rRange.nBits );
	}
}

bool SIRSIMDScalar::containsPacked32( const SIRSIMDPackedRange& rRange, uint32_t nKey ) noexcept
{
	uint64_t iBit = rRange.iBit;
	for ( uint32_t i = 0; i < rRange.nCount; ++i, iBit += rRange.nBits ) {
		if ( sirSIMDReadPacked32( rRange.pWords, iBit, rRange.nBits ) == nKey ) {
			return true;
		}
	}
	return false;
}

uint32_t SIRSIMDScalar::unpackAligned( const uint8_t *pBytes, uint32_t *pValues, uint32_t nCount, uint32_t nBits ) noexcept
{
	if ( nBits == 0 || nBits > 32 ) {
		return 0;
	}
	const uint64_t nMask = ( UINT64_C( 1 ) << nBits ) - 1;
	for ( uint32_t i = 0; i < nCount; ++i ) {
		const uint64_t iBit = uint64_t( i ) * nBits;
		const uint32_t nShift = iBit & 7u;
		const uint32_t nBytes = ( nShift + nBits + 7 ) / 8;
		uint64_t nValue = 0;
		for ( uint32_t j = 0; j < nBytes; ++j ) {
			nValue |= uint64_t( pBytes[iBit / 8 + j] ) << ( j * 8 );
		}
		pValues[i] = uint32_t( ( nValue >> nShift ) & nMask );
	}
	return nCount;
}

uint32_t SIRSIMDScalar::packAligned( const uint32_t *pValues, uint8_t *pBytes, uint32_t nCount, uint32_t nBits ) noexcept
{
	if ( nBits == 0 || nBits > 32 || ( nBits & 3u ) != 0 ) {
		return 0;
	}
	const uint32_t nFull = nBits == 32 ? nCount : nCount & ~3u;
	uint64_t nWord = 0;
	uint32_t nShift = 0;
	size_t iByte = 0;
	for ( uint32_t i = 0; i < nFull; ++i ) {
		nWord |= uint64_t( pValues[i] ) << nShift;
		nShift += nBits;
		while ( nShift >= 8 ) {
			pBytes[iByte++] = uint8_t( nWord );
			nWord >>= 8;
			nShift -= 8;
		}
	}
	return nFull;
}

uint32_t SIRSIMDScalar::packNarrow( const uint64_t *pValues, uint32_t nCount, uint32_t nBits, uint64_t *pWords ) noexcept
{
	if ( nBits != 8 && nBits != 16 && nBits != 32 ) {
		return 0;
	}
	const uint32_t nLanes = 64 / nBits;
	const uint32_t nFull = nCount - nCount % nLanes;
	for ( uint32_t i = 0; i < nFull; i += nLanes ) {
		uint64_t nWord = 0;
		for ( uint32_t j = 0; j < nLanes; ++j ) {
			nWord |= pValues[i + j] << ( j * nBits );
		}
		pWords[i / nLanes] = nWord;
	}
	return nFull;
}

uint32_t SIRSIMDScalar::findBestFit32( const SIRSIMDExtentRange& rRange, uint32_t nMinimum, uint32_t nAlignment ) noexcept
{
	return sirSIMDScalarOpsBestFit32( rRange, nMinimum, nAlignment, UINT32_MAX );
}

bool SIRSIMDScalar::anyMasked32( const SIRSIMDKeyRange& rRange, uint32_t nOffset, uint32_t nMask ) noexcept
{
	return sirSIMDScalarOpsAnyMasked32( rRange, nOffset, nMask );
}

uint64_t SIRSIMDScalar::depositBits( uint64_t nValue, uint64_t nMask ) noexcept
{
	if ( nMask == UINT64_C( 0x3f3f3f3f3f3f3f3f ) ) {
		return SIRSIMDInline::unpackCodes( nValue );
	}
	uint64_t nResult = 0;
	while ( nMask != 0 ) {
		const uint64_t nLow = nMask & ( uint64_t( 0 ) - nMask );
		if ( nValue & 1u ) {
			nResult |= nLow;
		}
		nValue >>= 1;
		nMask &= nMask - 1;
	}
	return nResult;
}

void SIRSIMDScalar::mathBinaryFloat( float *pOutput, const float *pLeft, const float *pRight, uint32_t nCount, SIRSIMDBinaryOp eOp ) noexcept
{
	for ( uint32_t i = 0; i < nCount; ++i ) {
		switch ( eOp ) {
		case SIRSIMDBinaryOp::Add:
			pOutput[i] = pLeft[i] + pRight[i];
			break;
		case SIRSIMDBinaryOp::Subtract:
			pOutput[i] = pLeft[i] - pRight[i];
			break;
		case SIRSIMDBinaryOp::Multiply:
			pOutput[i] = pLeft[i] * pRight[i];
			break;
		case SIRSIMDBinaryOp::Divide:
			pOutput[i] = pLeft[i] / pRight[i];
			break;
		default:
			break;
		}
	}
}

void SIRSIMDScalar::mathScalarFloat( float *pOutput, const float *pInput, float s, uint32_t nCount, SIRSIMDScalarOp eOp ) noexcept
{
	for ( uint32_t i = 0; i < nCount; ++i ) {
		switch ( eOp ) {
		case SIRSIMDScalarOp::Multiply:
			pOutput[i] = pInput[i] * s;
			break;
		case SIRSIMDScalarOp::Divide:
			pOutput[i] = pInput[i] / s;
			break;
		default:
			break;
		}
	}
}

void SIRSIMDScalar::mathUnaryFloat( float *pOutput, const float *pInput, uint32_t nCount, SIRSIMDUnaryOp eOp ) noexcept
{
	for ( uint32_t i = 0; i < nCount; ++i ) {
		switch ( eOp ) {
		case SIRSIMDUnaryOp::Negate:
			pOutput[i] = -pInput[i];
			break;
		default:
			break;
		}
	}
}

void SIRSIMDScalar::mathMultiplyFloat( float *pC, const float *pA, const float *pB, uint32_t nRowsA, uint32_t nInner, uint32_t nColsB ) noexcept
{
	for ( uint32_t r = 0; r < nRowsA; ++r ) {
		for ( uint32_t c = 0; c < nColsB; ++c ) {
			float acc = 0.0f;
			for ( uint32_t k = 0; k < nInner; ++k ) {
				acc += pA[r * nInner + k] * pB[k * nColsB + c];
			}
			pC[r * nColsB + c] = acc;
		}
	}
}

bool SIRSIMDScalar::mathEqualFloat( const float *pLeft, const float *pRight, uint32_t nCount ) noexcept
{
	for ( uint32_t i = 0; i < nCount; ++i ) {
		if ( pLeft[i] != pRight[i] ) {
			return false;
		}
	}
	return true;
}

void SIRSIMDScalar::mathTransposeFloat( float *pOutput, const float *pInput, uint32_t nRows, uint32_t nCols ) noexcept
{
	for ( uint32_t r = 0; r < nRows; ++r ) {
		for ( uint32_t c = 0; c < nCols; ++c ) {
			pOutput[c * nRows + r] = pInput[r * nCols + c];
		}
	}
}
