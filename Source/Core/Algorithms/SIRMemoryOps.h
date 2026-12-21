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

#ifndef __SIR_MEMORYOPS_H__
#define __SIR_MEMORYOPS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/SIMD/SIRSIMDInline.h>


#include <Core/Base/SIRAssertCore.h>
#include <Core/SIMD/SIRSIMD.h>
#include <Core/Base/SIRByteOps.h>
#include <Core/Platform/SIRCompiler.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>

class SIRMemoryOps
{
public:
	static void moveLeft( void *pDestination, const void *pSource, size_t nBytes ) noexcept
	{
		moveBytes( pDestination, pSource, nBytes );
	}

	static void moveRight( void *pDestination, const void *pSource, size_t nBytes ) noexcept
	{
		moveBytes( pDestination, pSource, nBytes );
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
		if ( nBytes <= 32 || nBytes > 4096 ) {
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
		if ( nBytes <= 64 ) {
			return SIRSIMDInline::equals( static_cast<const char *>( pLeft ), static_cast<const char *>( pRight ), static_cast<uint32_t>( nBytes ) );
		}
		return memcmp( pLeft, pRight, nBytes ) == 0;
	}

	static bool rangesOverlap( const void *pStorage, size_t nStorageBytes, const void *pInput, size_t nInputBytes ) noexcept
	{
		return SIRByteOps::rangesOverlap( pStorage, nStorageBytes, pInput, nInputBytes );
	}

	static constexpr bool isLittleEndian( void ) noexcept
	{
		return SIRByteOps::isLittleEndian();
	}

	static constexpr bool isBigEndian( void ) noexcept
	{
		return SIRByteOps::isBigEndian();
	}

	template <typename T>
	static SIR_FORCEINLINE T byteSwap( T value ) noexcept
	{
		return SIRByteOps::byteSwap<T>( value );
	}

	template <typename T>
	static SIR_FORCEINLINE T readNative( const void *pData ) noexcept
	{
		return SIRByteOps::readNative<T>( pData );
	}

	template <typename T>
	static SIR_FORCEINLINE T readLittle( const void *pData ) noexcept
	{
		return SIRByteOps::readLittle<T>( pData );
	}

	template <typename T>
	static SIR_FORCEINLINE T readBig( const void *pData ) noexcept
	{
		return SIRByteOps::readBig<T>( pData );
	}

	template <typename T>
	static SIR_FORCEINLINE void writeNative( void *pData, T value ) noexcept
	{
		SIRByteOps::writeNative<T>( pData, value );
	}

	template <typename T>
	static SIR_FORCEINLINE void writeLittle( void *pData, T value ) noexcept
	{
		SIRByteOps::writeLittle<T>( pData, value );
	}

	template <typename T>
	static SIR_FORCEINLINE void writeBig( void *pData, T value ) noexcept
	{
		SIRByteOps::writeBig<T>( pData, value );
	}

	static uint64_t loadLittleWord( const uint8_t *pBytes, uint32_t nBytes ) noexcept
	{
		return SIRByteOps::loadLittleWord( pBytes, nBytes );
	}
};

#endif // __SIR_MEMORYOPS_H__
