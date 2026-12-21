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
#include <Core/Algorithms/SIRStringOps.h>

#include <string.h>

SIRVFSPathResult SIRVFSPath::tryAssign( SIRStringView path ) noexcept
{
	const char *pszInput = path.getData();
	const uint32_t nInputBytes = path.getSize();
	if ( pszInput == nullptr || nInputBytes == 0 ) {
		return SIRVFSPathResult::InvalidArgument;
	}
	// Reject oversized inputs before reading or computing a potentially
	// overflowing buffer length. Output is only changed on success.
	if ( nInputBytes >= SIR_VFS_MAX_PATH_BYTES ) {
		return SIRVFSPathResult::TooLong;
	}
	if ( !SIRStringOps::isValidUtf8( path ) ) {
		return SIRVFSPathResult::InvalidEncoding;
	}

	for ( uint32_t i = 0; i < nInputBytes; ++i ) {
		const uint8_t nByte = static_cast<uint8_t>( pszInput[i] );
		if ( nByte < 0x20 || nByte == 0x7f ) {
			return SIRVFSPathResult::InvalidEncoding;
		}
	}

	uint32_t nNamespaceBytes = 0;
	while ( nNamespaceBytes < nInputBytes && pszInput[nNamespaceBytes] != ':' ) {
		const uint8_t nByte = SIRStringOps::foldAscii( static_cast<uint8_t>( pszInput[nNamespaceBytes] ) );
		if ( !( nByte >= 'a' && nByte <= 'z' ) && !( nNamespaceBytes != 0 && ( ( nByte >= '0' && nByte <= '9' ) || nByte == '_' || nByte == '-' ) ) ) {
			return SIRVFSPathResult::InvalidNamespace;
		}
		++nNamespaceBytes;
	}
	if ( nNamespaceBytes < 2 || nNamespaceBytes > SIR_VFS_MAX_NAMESPACE_BYTES || nNamespaceBytes + 1 >= nInputBytes || pszInput[nNamespaceBytes + 1] != '/' ) {
		return SIRVFSPathResult::InvalidNamespace;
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
				return SIRVFSPathResult::Forbidden;
			}
			++nInput;
		}
		const uint32_t nLength = nInput - nStart;
		if ( nLength == 1 && pszInput[nStart] == '.' ) {
			continue;
		}
		if ( nLength == 2 && pszInput[nStart] == '.' && pszInput[nStart + 1] == '.' ) {
			if ( nComponents == 0 ) {
				return SIRVFSPathResult::Forbidden;
			}
			nWritten = szComponentStart[--nComponents];
			continue;
		}
		if ( SIRStringOps::isReservedPathComponent( path.substr( nStart, nLength ) ) ) {
			return SIRVFSPathResult::InvalidSegment;
		}
		if ( nWritten + ( nComponents != 0 ? 1u : 0u ) + nLength >= SIR_VFS_MAX_PATH_BYTES ) {
			return SIRVFSPathResult::TooLong;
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
	return SIRVFSPathResult::Ok;
}

SIRVFSPathResult SIRVFSPath::tryAssignRoot( SIRStringView name ) noexcept
{
	if ( !name.getData() || name.getSize() < 2 || name.getSize() > SIR_VFS_MAX_NAMESPACE_BYTES || name.contains( ':' ) ) {
		return SIRVFSPathResult::InvalidNamespace;
	}
	char szPath[SIR_VFS_MAX_NAMESPACE_BYTES + 3];
	memcpy( szPath, name.getData(), name.getSize() );
	memcpy( szPath + name.getSize(), "://", 3 );
	return tryAssign( { szPath, name.getSize() + 3 } );
}

SIRVFSPathResult SIRVFSPath::tryJoin( SIRStringView relative, SIRVFSPath& rOutput ) const noexcept
{
	if ( !isValid() || relative.empty() || !relative.data() ) {
		return SIRVFSPathResult::InvalidArgument;
	}
	if ( relative[0] == '/' || relative[0] == '\\' ) {
		return SIRVFSPathResult::Forbidden;
	}
	const uint32_t nPrefix = m_nLength + ( isRoot() ? 0u : 1u );
	if ( relative.size() >= SIR_VFS_MAX_PATH_BYTES - nPrefix ) {
		return SIRVFSPathResult::TooLong;
	}
	// A join cannot escape its base directory, even after normalization.
	uint32_t nStart = 0;
	for ( uint32_t i = 0; i <= relative.size(); ++i ) {
		if ( i != relative.size() && relative[i] != '/' && relative[i] != '\\' ) {
			continue;
		}
		if ( relative.substr( nStart, i - nStart ).equals( ".." ) ) {
			return SIRVFSPathResult::Forbidden;
		}
		nStart = i + 1;
	}
	char szPath[SIR_VFS_MAX_PATH_BYTES];
	memcpy( szPath, m_szPath, m_nLength );
	if ( !isRoot() ) {
		szPath[m_nLength] = '/';
	}
	memcpy( szPath + nPrefix, relative.data(), relative.size() );
	return rOutput.tryAssign( { szPath, nPrefix + relative.size() } );
}

SIRVFSPathResult SIRVFSPath::tryAppend( SIRStringView relative ) noexcept
{
	return tryJoin( relative, *this );
}

SIRVFSPathResult SIRVFSPath::getParentPath( SIRVFSPath& rOutput ) const noexcept
{
	if ( !isValid() || isRoot() ) {
		return SIRVFSPathResult::InvalidArgument;
	}
	const uint32_t nRootLength = m_nNamespaceLength + 3;
	uint32_t nEnd = m_nLength;
	while ( nEnd > nRootLength && m_szPath[nEnd - 1] != '/' ) {
		--nEnd;
	}
	return rOutput.tryAssign( getView().substr( 0, nEnd == nRootLength ? nEnd : nEnd - 1 ) );
}
