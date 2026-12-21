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

#include <Core/Platform/Shared/Files/SIRPlatformRootDirectory.h>
#include <Core/Algorithms/SIRStringOps.h>

bool SIRPlatformRootDirectory::validRelative( SIRStringView path ) noexcept
{
	if ( !path.getData() || path.isEmpty() || path.getSize() >= SIR_PLATFORM_ROOTED_MAX_RELATIVE_BYTES || !SIRStringOps::isValidUtf8( path ) ) {
		return false;
	}

	uint32_t nStart = 0;
	for ( uint32_t i = 0; i <= path.getSize(); ++i ) {
		if ( i == path.getSize() || path.at( i ) == '/' ) {
			if ( SIRStringOps::isReservedPathComponent( path.substr( nStart, i - nStart ) ) ) {
				return false;
			}
			nStart = i + 1;
			continue;
		}

		const uint8_t nByte = static_cast<uint8_t>( path.at( i ) );
		if ( nByte < 0x20 || nByte == 0x7f || nByte == '\\' || nByte == ':' || nByte == '%' || nByte == '"' || nByte == '<' || nByte == '>' || nByte == '|' ||
			 nByte == '?' || nByte == '*' ) {
			return false;
		}
	}
	return true;
}

SIRFileResult SIRPlatformRootDirectory::openRead( const char *pszRelativePath, SIRPlatformFile *pFile ) const noexcept
{
	return openFile( SIRStringView::fromCString( pszRelativePath, SIR_PLATFORM_ROOTED_MAX_RELATIVE_BYTES ), SIRFileOpenFlag::FileOpenRead, pFile );
}

static uint32_t sirRootParentBytes( SIRStringView path ) noexcept
{
	uint32_t nIndex = path.getSize();
	while ( nIndex && path.at( nIndex - 1 ) != '/' ) {
		--nIndex;
	}
	return nIndex;
}

SIRFileResult SIRPlatformRootDirectory::openParent( SIRStringView path, SIRPlatformRootDirectory *pParent, SIRStringView *pLeaf ) const noexcept
{
	if ( !validRelative( path ) ) {
		return SIRFileResult::FileInvalidArgument;
	}
	const uint32_t nParentBytes = sirRootParentBytes( path );
	*pLeaf = path.substr( nParentBytes );
	return openDirectory( path.substr( 0, nParentBytes ? nParentBytes - 1 : 0 ), false, pParent );
}

SIRPlatformAtomicResult SIRPlatformRootDirectory::writeAtomically(
	SIRStringView destination,
	SIRStringView temporary,
	SIRSpan<const uint8_t> bytes,
	SIRSpan<const uint8_t> expected
) const noexcept
{
	if ( !bytes.data() || !bytes.size() || ( !expected.data() && expected.size() ) ) {
		return SIRPlatformAtomicResult::AtomicSaveInvalidArgument;
	}
	if ( !validRelative( destination ) || !validRelative( temporary ) || destination.equals( temporary ) ) {
		return SIRPlatformAtomicResult::AtomicSaveInvalidPath;
	}
	const uint32_t nParentBytes = sirRootParentBytes( destination );
	if ( nParentBytes != sirRootParentBytes( temporary ) || !destination.substr( 0, nParentBytes ).equals( temporary.substr( 0, nParentBytes ) ) ) {
		return SIRPlatformAtomicResult::AtomicSaveInvalidPath;
	}
	SIRPlatformRootDirectory parent;
	SIRStringView leaf;
	if ( openParent( destination, &parent, &leaf ) != SIRFileResult::FileOk ) {
		return SIRPlatformAtomicResult::AtomicSaveInvalidPath;
	}
	return SIRPlatformFileSystem::writeAtomicTransaction( { &parent, leaf, temporary.substr( nParentBytes ) }, bytes, expected );
}

SIRPlatformAtomicResult SIRPlatformRootDirectory::publishStaged( SIRStringView source, SIRStringView destination ) const noexcept
{
	if ( !validRelative( source ) || !validRelative( destination ) || source.equals( destination ) ) {
		return SIRPlatformAtomicResult::AtomicSaveInvalidPath;
	}

	const uint32_t nParentBytes = sirRootParentBytes( destination );
	if ( nParentBytes != sirRootParentBytes( source ) || !destination.substr( 0, nParentBytes ).equals( source.substr( 0, nParentBytes ) ) ) {
		return SIRPlatformAtomicResult::AtomicSaveInvalidPath;
	}

	SIRPlatformRootDirectory parent;
	SIRStringView leaf;
	if ( openParent( destination, &parent, &leaf ) != SIRFileResult::FileOk ) {
		return SIRPlatformAtomicResult::AtomicSaveInvalidPath;
	}

	const SIRStringView stagedLeaf = source.substr( nParentBytes );
	SIRPlatformFile staged;

	const SIRFileOpenFlag eFlags = SIRFileOpenFlag::FileOpenRead | SIRFileOpenFlag::FileOpenWrite;
	if ( parent.openFile( stagedLeaf, eFlags, &staged ) != SIRFileResult::FileOk ) {
		return SIRPlatformAtomicResult::AtomicSaveIoError;
	}
	if ( !parent.prepareReplacement( leaf, staged ) || staged.flush() != SIRFileResult::FileOk || staged.close() != SIRFileResult::FileOk ) {
		return SIRPlatformAtomicResult::AtomicSaveIoError;
	}
	if ( parent.rename( stagedLeaf, leaf ) != SIRFileResult::FileOk ) {
		return SIRPlatformAtomicResult::AtomicSaveIoError;
	}

	return parent.syncDirectory() ? SIRPlatformAtomicResult::AtomicSaveOk : SIRPlatformAtomicResult::AtomicSaveCommittedNotDurable;
}
