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

#ifndef __SIR_ASSET_REGISTRY_H__
#define __SIR_ASSET_REGISTRY_H__

#include "Core/VFS/Mounts/SIRVFSMountTable.h"
#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRAssetTypes.h"
#include <Core/Containers/Associative/Hashed/SIRHashMap.h>
#include <Core/Containers/Sequences/SIRVector.h>
#include <Core/VFS/SIRVirtualFileSystem.h>
#include <Core/VFS/SIRVFSPath.h>

class SIRAssetRegistry
{
public:
	SIRAssetResult initialize( void );
	void shutdown( void );

	SIRAssetResult loadCache( void );
	SIRAssetResult saveCache( void );
	SIRAssetResult rebuildCache( void );

	SIRAssetResult registerAsset( const SIRStringView& rPath, SIRAssetType eType, SIRAssetGUID& rGUID );
	SIRAssetResult unregisterAsset( SIRAssetGUID guid );
	SIRAssetResult updateAssetPath( SIRAssetGUID guid, const SIRStringView& rPath );
	SIRAssetResult commitImport( SIRAssetGUID guid, const SIRStringView& rImportedPath, uint64_t nExpectedRevision );

	const SIREditorAssetInfo *findAsset( SIRAssetGUID guid ) const noexcept;
	const SIREditorAssetInfo *findAsset( const SIRStringView& rPath ) const noexcept;

	SIRAssetGUID getGUID( const SIRStringView& rPath ) const noexcept;
	SIRStringView getPath( SIRAssetGUID guid ) const noexcept;
	uint32_t getAssetCount( void ) const noexcept;

private:
	static bool enumerateMetaFile( SIRStringView name, const SIRVFSFileInfo *pInfo, void *pContext );
	SIRAssetGUID generateGUID( void );
	SIRAssetResult loadAsset( SIRVirtualFileSystem *pVFS, SIRVFSFile *pFile, SIREditorAssetInfo *pAssetInfo ) noexcept;

	SIRHashMap<SIRAssetGUID, uint32_t> m_GUIDLookup;
	SIRHashMap<SIRString, uint32_t> m_PathLookup;
	SIRVector<SIREditorAssetInfo> m_Assets;
};

#endif // __SIR_ASSET_REGISTRY_H__
