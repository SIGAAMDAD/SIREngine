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

#include <Core/VFS/SIRVFSPath.h>
#include <Core/Strings/SIRStringOps.h>

#include <string.h>

SIRVFSPathResult SIRVFSPath::tryAssign( SIRStringView path ) noexcept
{
	const char *pszInput = path.getData();
	const uint32_t nInputBytes = path.getSize();
	if ( pszInput == nullptr || nInputBytes == 0 ) {
		return SIRVFSPathResult::VfsPathInvalidArgument;
	}
	// Reject oversized inputs before reading or computing a potentially
	// overflowing buffer length. Output is only changed on success.
	if ( nInputBytes >= SIR_VFS_MAX_PATH_BYTES ) {
		return SIRVFSPathResult::VfsPathTooLong;
	}
	if ( !SIRStringOps::isValidUtf8( path ) ) {
		return SIRVFSPathResult::VfsPathInvalidEncoding;
	}

	for ( uint32_t i = 0; i < nInputBytes; ++i ) {
		const uint8_t nByte = static_cast<uint8_t>( pszInput[i] );
		if ( nByte < 0x20 || nByte == 0x7f ) {
			return SIRVFSPathResult::VfsPathInvalidEncoding;
		}
	}

	uint32_t nNamespaceBytes = 0;
	while ( nNamespaceBytes < nInputBytes && pszInput[nNamespaceBytes] != ':' ) {
		const uint8_t nByte = SIRStringOps::foldAscii( static_cast<uint8_t>( pszInput[nNamespaceBytes] ) );
		if ( !( nByte >= 'a' && nByte <= 'z' ) && !( nNamespaceBytes != 0 && ( ( nByte >= '0' && nByte <= '9' ) || nByte == '_' || nByte == '-' ) ) ) {
			return SIRVFSPathResult::VfsPathInvalidNamespace;
		}
		++nNamespaceBytes;
	}
	if ( nNamespaceBytes < 2 || nNamespaceBytes > SIR_VFS_MAX_NAMESPACE_BYTES || nNamespaceBytes + 1 >= nInputBytes || pszInput[nNamespaceBytes + 1] != '/' ) {
		return SIRVFSPathResult::VfsPathInvalidNamespace;
	}
	SIRVFSPath candidate{};
	for ( uint32_t i = 0; i < nNamespaceBytes; ++i ) {
		candidate.m_szPath[i] = static_cast<char>( SIRStringOps::foldAscii( static_cast<uint8_t>( pszInput[i] ) ) );
	}
	candidate.m_szPath[nNamespaceBytes] = ':';
	candidate.m_szPath[nNamespaceBytes + 1] = '/';
	candidate.m_szPath[nNamespaceBytes + 2] = '/';
	candidate.m_nNamespaceLength = static_cast<uint8_t>( nNamespaceBytes );
	uint32_t nWritten = nNamespaceBytes + 3;
	uint16_t szComponentStart[SIR_VFS_MAX_PATH_BYTES / 2];
	memset( szComponentStart, 0, sizeof( szComponentStart ) );
	uint32_t nComponents = 0;
	uint32_t nInput = nNamespaceBytes + 2;
	while ( nInput < nInputBytes ) {
		while ( nInput < nInputBytes && ( pszInput[nInput] == '/' || pszInput[nInput] == '\\' ) ) {
			++nInput;
		}
		if ( nInput == nInputBytes ) {
			break;
		}
		const uint32_t nStart = nInput;
		while ( nInput < nInputBytes && pszInput[nInput] != '/' && pszInput[nInput] != '\\' ) {
			const char ch = pszInput[nInput];
			if ( ch == ':' || ch == '%' || ch == '<' || ch == '>' || ch == '|' || ch == '"' || ch == '?' || ch == '*' ) {
				return SIRVFSPathResult::VfsPathForbidden;
			}
			++nInput;
		}
		const uint32_t nLength = nInput - nStart;
		if ( nLength == 1 && pszInput[nStart] == '.' ) {
			continue;
		}
		if ( nLength == 2 && pszInput[nStart] == '.' && pszInput[nStart + 1] == '.' ) {
			if ( nComponents == 0 ) {
				return SIRVFSPathResult::VfsPathForbidden;
			}
			nWritten = szComponentStart[--nComponents];
			continue;
		}
		if ( SIRStringOps::isReservedPathComponent( path.substr( nStart, nLength ) ) ) {
			return SIRVFSPathResult::VfsPathInvalidSegment;
		}
		if ( nWritten + ( nComponents != 0 ? 1u : 0u ) + nLength >= SIR_VFS_MAX_PATH_BYTES ) {
			return SIRVFSPathResult::VfsPathTooLong;
		}
		szComponentStart[nComponents++] = static_cast<uint16_t>( nWritten );
		if ( nComponents > 1 ) {
			candidate.m_szPath[nWritten++] = '/';
		}
		memcpy( candidate.m_szPath + nWritten, pszInput + nStart, nLength );
		nWritten += nLength;
	}
	candidate.m_nLength = static_cast<uint16_t>( nWritten );
	candidate.m_szPath[nWritten] = '\0';
	*this = candidate;
	return SIRVFSPathResult::VfsPathOk;
}

SIRVFSPathResult SIRVFSPath::tryAssignRoot( SIRStringView name ) noexcept
{
	if ( !name.getData() || name.getSize() < 2 || name.getSize() > SIR_VFS_MAX_NAMESPACE_BYTES || name.contains( ':' ) ) {
		return SIRVFSPathResult::VfsPathInvalidNamespace;
	}
	char szPath[SIR_VFS_MAX_NAMESPACE_BYTES + 3];
	memcpy( szPath, name.getData(), name.getSize() );
	memcpy( szPath + name.getSize(), "://", 3 );
	return tryAssign( { szPath, name.getSize() + 3 } );
}
