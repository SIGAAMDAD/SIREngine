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

#ifndef __SIR_DIAGNOSTIC_FILE_IDENTITY_H__
#define __SIR_DIAGNOSTIC_FILE_IDENTITY_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Hashing/SIRHashOps.h>

class SIRDiagnosticFileIdentity final
{
public:
	static constexpr size_t canonicalOffset( const char *pFile, size_t nBytes ) noexcept
	{
		size_t nOffset = 0;
		for ( size_t i = 0; i < nBytes; ++i ) {
			if ( normalize( pFile[i] ) == '/' && isRepositoryPath( pFile + i + 1, nBytes - i - 1 ) ) {
				nOffset = i + 1;
			}
		}
		return nOffset;
	}

	// Ensures require a stable call-site ID even outside repository roots.
	static constexpr uint64_t hashSite( const char *pFile ) noexcept
	{
		size_t nBytes = 0;
		while ( pFile[nBytes] != '\0' ) {
			++nBytes;
		}
		return hashRange( pFile, nBytes, false );
	}

	template <typename View>
	static constexpr View canonical( View file ) noexcept
	{
		return file.substr( static_cast<uint32_t>( canonicalOffset( file.getData(), file.getSize() ) ) );
	}

	template <typename View>
	static constexpr uint64_t hash( View file ) noexcept
	{
		return hashRange( file.getData(), file.getSize(), true );
	}

private:
	static constexpr char normalize( char nChar ) noexcept
	{
		return nChar == '\\' ? '/' : nChar;
	}

	static constexpr bool startsWith( const char *pFile, size_t nBytes, const char *pPrefix ) noexcept
	{
		for ( size_t i = 0; pPrefix[i] != '\0'; ++i ) {
			if ( i >= nBytes || normalize( pFile[i] ) != pPrefix[i] ) {
				return false;
			}
		}
		return true;
	}

	static constexpr bool isRepositoryPath( const char *pFile, size_t nBytes ) noexcept
	{
		return startsWith( pFile, nBytes, "Source/" ) || startsWith( pFile, nBytes, "Tests/" ) || startsWith( pFile, nBytes, "Tools/" );
	}

	static constexpr uint64_t hashRange( const char *pFile, size_t nBytes, bool bStrict ) noexcept
	{
		const size_t nOffset = canonicalOffset( pFile, nBytes );
		if ( nOffset != 0 ) {
			pFile += nOffset;
			nBytes -= nOffset;
		}
		if ( bStrict ) {
			if ( startsWith( pFile, nBytes, "./" ) ) {
				pFile += 2;
				nBytes -= 2;
			}
			if ( !isRepositoryPath( pFile, nBytes ) ) {
				return 0;
			}
		}
		uint64_t nHash = SIRHashOps::FNV64_SEED;
		bool bSegmentStart = true;
		for ( size_t i = 0; i < nBytes; ++i ) {
			const char nChar = normalize( pFile[i] );
			if ( bStrict ) {
				if ( nChar == ':' ) {
					return 0;
				}
				if ( bSegmentStart ) {
					const size_t nRemaining = nBytes - i;
					if ( nChar == '/' || startsWith( pFile + i, nRemaining, "./" ) || startsWith( pFile + i, nRemaining, "../" ) ) {
						return 0;
					}
					if ( nChar == '.' && ( nRemaining == 1 || ( nRemaining == 2 && pFile[i + 1] == '.' ) ) ) {
						return 0;
					}
				}
			}
			bSegmentStart = nChar == '/';
			nHash = SIRHashOps::fnv64Append( nHash, static_cast<uint8_t>( nChar ) );
		}
		return bStrict && bSegmentStart ? 0 : nHash;
	}
};
#endif // __SIR_DIAGNOSTIC_FILE_IDENTITY_H__
