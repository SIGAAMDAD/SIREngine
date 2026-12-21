/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.
===========================================================================
*/

#include "Exporters/SIREditorShaderExporter.h"
#include "Assets/SIREditorAssetHandlerRegistry.h"
#include <Core/VFS/SIRVirtualFileSystem.h>
#include <Core/VFS/SIRVFSPath.h>
#include <Core/VFS/SIRVFSFile.h>
#include <Core/Strings/SIRStringOps.h>
#include <Core/Strings/SIRString.h>
#include <Core/Containers/Sequences/SIRVector.h>
#include <cstdint>
#include <limits>

const SIRStringView SIREditorShaderExporter::s_SupportedExtensions[1] = { ".ir" };

SIREditorShaderExporter::SIREditorShaderExporter( void ) noexcept = default;

SIRAssetType SIREditorShaderExporter::getAssetType( void ) const noexcept
{
	return SIRAssetType::Shader;
}

SIRSpan<const SIRStringView> SIREditorShaderExporter::getSupportedExtensions( void ) const noexcept
{
	return SIRSpan<const SIRStringView>( s_SupportedExtensions, 1 );
}

static SIRVFSPath makeVFSPath( const SIRStringView& path )
{
	SIRVFSPath vfsPath;
	SIRVFSPathResult result = vfsPath.tryAssign( path );
	SIR_UNUSED( result );
	return vfsPath;
}

SIRAssetResult SIREditorShaderExporter::exportAsset( const SIREditorAssetInfo& rAsset, const SIRStringView& rDestination )
{
	if ( rAsset.asset.nRevision == 0 || rAsset.importedPath.empty() ) {
		return SIRAssetResult::NotImported;
	}

	SIRVirtualFileSystem *pVFS = SIRVirtualFileSystem::getSingleton();
	if ( pVFS == nullptr ) {
		return SIRAssetResult::NotInitialized;
	}

	SIRVFSPath destination = makeVFSPath( rDestination );
	if ( destination.isRoot() ) {
		return SIRAssetResult::InvalidPath;
	}

	SIRVFSPath sourcePath = makeVFSPath( rAsset.importedPath );
	if ( destination.getView().equals( sourcePath.getView() ) ) {
		return SIRAssetResult::InvalidPath;
	}

	SIRVFSFile *pFile = nullptr;
	if ( pVFS->open( sourcePath, static_cast<uint32_t>( SIRFileOpenFlag::FileOpenRead ), &pFile ) != SIRFileResult::FileOk ) {
		return SIRAssetResult::ReadFailed;
	}

	uint64_t nSize = 0;
	if ( pFile->getSize( &nSize ) != SIRFileResult::FileOk || nSize > static_cast<uint64_t>( std::numeric_limits<size_t>::max() ) ) {
		pVFS->close( &pFile );
		return SIRAssetResult::ReadFailed;
	}

	SIRVector<uint8_t> bytes;
	bytes.resize( static_cast<size_t>( nSize ) );
	uint64_t nRead = 0;
	SIRFileResult eRead = pFile->read( bytes.data(), nSize, &nRead );
	pVFS->close( &pFile );
	if ( ( eRead != SIRFileResult::FileOk && eRead != SIRFileResult::FileEndOfFile ) || nRead != nSize ) {
		return SIRAssetResult::ReadFailed;
	}

	// Create temporary path for atomic write
	SIRString destPathStr( rDestination );
	SIRVFSPath tempPath;
	SIRVFSPathResult tempResult = tempPath.tryAssign( SIRStringOps::format( "{}.sir-tmp", destPathStr ) );
	if ( tempResult != SIRVFSPathResult::VfsPathOk ) {
		return SIRAssetResult::InvalidPath;
	}

	if ( tempPath.getView().equals( sourcePath.getView() ) ) {
		return SIRAssetResult::InvalidPath;
	}

	SIRVFSAtomicWriteRequest request{};
	request.Destination = destination;
	request.Temporary = tempPath;
	request.Bytes = SIRSpan<const uint8_t>( bytes.data(), bytes.size() );
	const SIRVFSResult eWrite = pVFS->writeAtomically( request );
	return eWrite == SIRVFSResult::VfsOk || eWrite == SIRVFSResult::VfsCommittedNotDurable ? SIRAssetResult::Success : SIRAssetResult::WriteFailed;
}
