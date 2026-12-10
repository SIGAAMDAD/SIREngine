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

#ifndef __SIR_MEMORY_OPS_H__
#define __SIR_MEMORY_OPS_H__

#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif

#include <Core/Diagnostics/Assertions/SIRAssertCore.h>
#include <Core/SIMD/SIRSIMD.h>
#include <Core/Algorithms/SIRBitOps.h>
#include <Core/Platform/SIRCompiler.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>

class SIRMemoryOps
{
public:
	static void moveLeft( void *pDestination, const void *pSource, size_t nBytes ) noexcept
	{
		SIRSIMD::getKernels().shiftBytes( pDestination, pSource, nBytes, false );
	}

	static void moveRight( void *pDestination, const void *pSource, size_t nBytes ) noexcept
	{
		SIRSIMD::getKernels().shiftBytes( pDestination, pSource, nBytes, true );
	}

	static void copyBytes( void *pDestination, const void *pSource, size_t nBytes ) noexcept
	{
		memcpy( pDestination, pSource, nBytes );
	}

	static void moveBytes( void *pDestination, const void *pSource, size_t nBytes ) noexcept
	{
		if ( nBytes == 0 || pDestination == pSource ) {
			return;
		}
		if ( nBytes < 16 || nBytes > 4096 ) {
			memmove( pDestination, pSource, nBytes );
			return;
		}
		const bool bRight = reinterpret_cast<uintptr_t>( pDestination ) > reinterpret_cast<uintptr_t>( pSource );
		SIRSIMD::getKernels().shiftBytes( pDestination, pSource, nBytes, bRight );
	}

	static bool equalBytes( const void *pLeft, const void *pRight, size_t nBytes ) noexcept
	{
		if ( nBytes == 0 ) {
			return true;
		}
		if ( nBytes < 16 ) {
			return memcmp( pLeft, pRight, nBytes ) == 0;
		}
		if ( nBytes <= UINT32_MAX ) {
			return SIRSIMD::getKernels().equals( pLeft, pRight, static_cast<uint32_t>( nBytes ) );
		}
		return SIRSIMD::getKernels().matchingBytes( static_cast<const uint8_t *>( pLeft ), static_cast<const uint8_t *>( pRight ), nBytes ) == nBytes;
	}

	static bool rangesOverlap( const void *pStorage, size_t nStorageBytes, const void *pInput, size_t nInputBytes ) noexcept
	{
		if ( nStorageBytes == 0 || nInputBytes == 0 ) {
			return false;
		}
		const uintptr_t nStorage = reinterpret_cast<uintptr_t>( pStorage );
		const uintptr_t nInput = reinterpret_cast<uintptr_t>( pInput );
		return nInput >= nStorage ? nInput - nStorage < nStorageBytes : nStorage - nInput < nInputBytes;
	}

	static constexpr bool isLittleEndian( void ) noexcept
	{
#if defined( _WIN32 ) || ( defined( __BYTE_ORDER__ ) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__ )
		return true;
#else
		return false;
#endif
	}

	static constexpr bool isBigEndian( void ) noexcept
	{
		return !isLittleEndian();
	}

	template <typename T>
	static T byteSwap( T value ) noexcept;

	template <typename T>
	static T readNative( const void *pData ) noexcept;

	template <typename T>
	static T readLittle( const void *pData ) noexcept;

	template <typename T>
	static T readBig( const void *pData ) noexcept;

	template <typename T>
	static void writeNative( void *pData, T value ) noexcept;

	template <typename T>
	static void writeLittle( void *pData, T value ) noexcept;

	template <typename T>
	static void writeBig( void *pData, T value ) noexcept;

	// Load at most eight accessible bytes, normalizing the word to LE order.
	static uint64_t loadLittleWord( const uint8_t *pBytes, uint32_t nBytes ) noexcept
	{
		SIR_ASSERT( nBytes <= 8 );
		uint64_t nWord = 0;
#if defined( SIR_INTEL_X64_OPTIMIZATIONS ) && SIR_INTEL_X64_OPTIMIZATIONS && defined( __x86_64__ )
		if ( nBytes == 8 ) {
			memcpy( &nWord, pBytes, 8 );
		} else if ( nBytes >= 4 ) {
			uint32_t nHead, nTail;
			memcpy( &nHead, pBytes, 4 );
			memcpy( &nTail, pBytes + nBytes - 4, 4 );
			nWord = uint64_t( nHead ) | ( uint64_t( nTail ) << ( ( nBytes - 4 ) * 8 ) );
		} else if ( nBytes >= 2 ) {
			uint16_t nHead;
			memcpy( &nHead, pBytes, 2 );
			nWord = nHead | ( uint64_t( pBytes[nBytes - 1] ) << ( ( nBytes - 1 ) * 8 ) );
		} else if ( nBytes == 1 ) {
			nWord = pBytes[0];
		}
#else
		if ( nBytes != 0 ) {
			memcpy( &nWord, pBytes, nBytes );
		}
#endif
#if defined( __BYTE_ORDER__ ) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
		nWord = SIRBitOps::bswap64( nWord );
#endif
		return nWord;
	}

private:
	template <typename T>
	static constexpr bool isSupportedType( void ) noexcept;
};

template <typename T>
constexpr bool SIRMemoryOps::isSupportedType( void ) noexcept
{
	return std::is_integral_v<T> && std::is_unsigned_v<T> && !std::is_same_v<T, bool> &&
		   ( sizeof( T ) == 1 || sizeof( T ) == 2 || sizeof( T ) == 4 || sizeof( T ) == 8 );
}

template <typename T>
SIR_FORCEINLINE T SIRMemoryOps::byteSwap( T value ) noexcept
{
	static_assert( isSupportedType<T>(), "Unsupported endian type" );

	if constexpr ( sizeof( T ) == 1 ) {
		return value;
	}
#if defined( __clang__ ) || defined( __GNUC__ )

	else if constexpr ( sizeof( T ) == 2 ) {
		return static_cast<T>( __builtin_bswap16( value ) );
	} else if constexpr ( sizeof( T ) == 4 ) {
		return static_cast<T>( SIRBitOps::bswap32( value ) );
	} else {
		return static_cast<T>( SIRBitOps::bswap64( value ) );
	}

#elif defined( _MSC_VER )

	else if constexpr ( sizeof( T ) == 2 ) {
		return static_cast<T>( _byteswap_ushort( value ) );
	} else if constexpr ( sizeof( T ) == 4 ) {
		return static_cast<T>( SIRBitOps::bswap32( value ) );
	} else {
		return static_cast<T>( SIRBitOps::bswap64( value ) );
	}

#else

	else {
		T result = 0;

		for ( size_t i = 0; i < sizeof( T ); ++i ) {
			result = static_cast<T>( ( result << 8 ) | ( value & 0xff ) );

			value >>= 8;
		}

		return result;
	}

#endif
}

template <typename T>
SIR_FORCEINLINE T SIRMemoryOps::readNative( const void *pData ) noexcept
{
	static_assert( isSupportedType<T>(), "Unsupported endian type" );

	T value;
	memcpy( &value, pData, sizeof( T ) );

	return value;
}

template <typename T>
SIR_FORCEINLINE T SIRMemoryOps::readLittle( const void *pData ) noexcept
{
	T value = readNative<T>( pData );

	if constexpr ( !isLittleEndian() ) {
		return byteSwap( value );
	}

	return value;
}

template <typename T>
SIR_FORCEINLINE T SIRMemoryOps::readBig( const void *pData ) noexcept
{
	T value = readNative<T>( pData );

	if constexpr ( isLittleEndian() ) {
		return byteSwap( value );
	}

	return value;
}

template <typename T>
SIR_FORCEINLINE void SIRMemoryOps::writeNative( void *pData, T value ) noexcept
{
	static_assert( isSupportedType<T>(), "Unsupported endian type" );

	memcpy( pData, &value, sizeof( T ) );
}

template <typename T>
SIR_FORCEINLINE void SIRMemoryOps::writeLittle( void *pData, T value ) noexcept
{
	if constexpr ( !isLittleEndian() ) {
		value = byteSwap( value );
	}

	writeNative( pData, value );
}

template <typename T>
SIR_FORCEINLINE void SIRMemoryOps::writeBig( void *pData, T value ) noexcept
{
	if constexpr ( isLittleEndian() ) {
		value = byteSwap( value );
	}

	writeNative( pData, value );
}

#endif // __SIR_MEMORY_OPS_H__
