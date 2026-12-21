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

#ifndef __SIR_STRINGFORMATTER_H__
#define __SIR_STRINGFORMATTER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Strings/Formatting/SIRStringFormatters.h>
#include <Core/Base/SIRSpan.h>

struct SIRStringFormatResult
{
	uint32_t nBytes;
	bool bTruncated;
	bool bFailed;
};

// Format through the public fmt API. Output storage belongs to the caller or
// to a SIRString using its existing allocator domain. No vendor hooks.
class SIRStringFormatter final
{
public:
	// Capacity includes the terminator. On failure a valid buffer is emptied.
	// The source arguments must not overlap the writable output span.
	template <typename Size, typename... Args>
	static SIRStringFormatResult write( SIRSpan<char, Size> output, fmt::format_string<Args...> format, Args&&...args ) noexcept
	{
		if ( output.data() == nullptr || output.empty() ) {
			return { 0, false, true };
		}
		char *pOutput = output.data();
		pOutput[0] = '\0';
		if ( output.size() > UINT32_MAX || isActive() ) {
			return { 0, false, true };
		}
		const size_t nCapacity = static_cast<size_t>( output.size() );
		const SIRFormatScope scope;
#if FMT_USE_EXCEPTIONS
		try {
#endif
			const fmt::format_to_n_result<char *> result = fmt::format_to_n( pOutput, nCapacity - 1, format, std::forward<Args>( args )... );
			*result.out = '\0';
			return { static_cast<uint32_t>( result.out - pOutput ), result.size >= nCapacity, false };
#if FMT_USE_EXCEPTIONS
		} catch ( ... ) {
			pOutput[0] = '\0';
			return { 0, false, true };
		}
#endif
	}

	template <size_t N, typename... Args>
	static SIRStringFormatResult write( char ( &szOutput )[N], fmt::format_string<Args...> format, Args&&...args ) noexcept
	{
		static_assert( N > 0 && N <= UINT32_MAX );
		return write( SIRSpan<char, uint32_t>( szOutput, static_cast<uint32_t>( N ) ), format, std::forward<Args>( args )... );
	}

	// General string formatting: provision a bounded temporary in the output
	// string's allocator domain. Preserve the output on failure; publish a
	// truncated value only with bTruncated set. Arguments may refer to rOutput.
	template <typename... Args>
	static SIRStringFormatResult format( SIRString& rOutput, uint32_t nMaxBytes, fmt::format_string<Args...> format, Args&&...args ) noexcept
	{
		if ( nMaxBytes > SIRString::max_size() || isActive() ) {
			return { 0, false, true };
		}
		char szLocal[256];
		void *pStorage = szLocal;
		const size_t nBytes = static_cast<size_t>( nMaxBytes ) + 1;
		const SIRContainerAllocator *pAllocator = rOutput.getAllocator();
		if ( nBytes > sizeof( szLocal ) && !SIRRawStorage::tryAllocate( pAllocator, nBytes, alignof( char ), &pStorage ) ) {
			return { 0, false, true };
		}
		char *pText = static_cast<char *>( pStorage );
		SIRStringFormatResult result = write( SIRSpan<char, uint32_t>( pText, nMaxBytes + 1 ), format, std::forward<Args>( args )... );
		if ( !result.bFailed && !rOutput.tryAssignBytes( pText, result.nBytes ) ) {
			result = { 0, false, true };
		}
		if ( pStorage != szLocal ) {
			SIRRawStorage::deallocate( pAllocator, pStorage, nBytes, alignof( char ) );
		}
		return result;
	}

	static bool isActive( void ) noexcept
	{
		return s_bActive;
	}

private:
	class SIRFormatScope final
	{
	public:
		SIRFormatScope( void ) noexcept
		{
			s_bActive = true;
		}

		~SIRFormatScope( void ) noexcept
		{
			s_bActive = false;
		}

		SIRFormatScope( const SIRFormatScope& ) = delete;
		SIRFormatScope& operator=( const SIRFormatScope& ) = delete;
		SIRFormatScope( SIRFormatScope&& ) = delete;
		SIRFormatScope& operator=( SIRFormatScope&& ) = delete;
	};

	inline static thread_local bool s_bActive{};
};

#endif // __SIR_STRINGFORMATTER_H__
