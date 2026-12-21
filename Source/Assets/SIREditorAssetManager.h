/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v2. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================
*/

#ifndef __SIR_EDITOR_ASSET_MANAGER_H__
#define __SIR_EDITOR_ASSET_MANAGER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRAssetTypes.h"
#include "SIRAssetRegistry.h"
#include "SIREditorAssetHandlerRegistry.h"
#include <Core/Containers/Associative/Hashed/SIRHashMap.h>
#include <Core/Containers/Sequences/SIRVector.h>
#include <Core/Strings/SIRString.h>
#include <Core/Strings/SIRStringView.h>
#include <Core/Memory/Pointers/SIRUniquePtr.h>

struct SIREditorImportDispatchEntry
{
	SIRAssetType eType;
	SIREditorAssetImporter *pImporter;
};

struct SIREditorExportDispatchEntry
{
	SIRAssetType eType;
	SIRString extension;
	SIREditorAssetExporter *pExporter;
};

class SIREditorAssetManager
{
public:
	explicit SIREditorAssetManager( void ) noexcept;
	SIREditorAssetManager( const SIREditorAssetManager& ) = delete;
	SIREditorAssetManager( SIREditorAssetManager&& ) noexcept = delete;
	~SIREditorAssetManager() noexcept;

	SIREditorAssetManager& operator=( const SIREditorAssetManager& ) = delete;
	SIREditorAssetManager& operator=( SIREditorAssetManager&& ) noexcept = delete;

	SIRAssetResult initialize( void ) noexcept;
	void shutdown( void ) noexcept;

	SIRAssetResult registerImporter( SIRUniquePtr<SIREditorAssetImporter> pImporter ) noexcept;
	SIRAssetResult registerExporter( SIRUniquePtr<SIREditorAssetExporter> pExporter ) noexcept;

	template <typename TImporter>
	SIRAssetResult registerImporter( void ) noexcept
	{
		return registerImporter( SIREditorAssetHandlerRegistry::createImporter<TImporter>() );
	}

	template <typename TExporter>
	SIRAssetResult registerExporter( void ) noexcept
	{
		return registerExporter( SIREditorAssetHandlerRegistry::createExporter<TExporter>() );
	}

	SIRAssetResult importAsset( const SIRStringView& rPath, SIRAssetGUID& rGUID );
	SIRAssetResult reimportAsset( SIRAssetGUID guid );
	SIRAssetResult exportAsset( SIRAssetGUID guid, const SIRStringView& rDestination );
	SIRAssetResult moveAsset( SIRAssetGUID guid, const SIRStringView& rDestination );
	SIRAssetResult duplicateAsset( SIRAssetGUID guid, const SIRStringView& rDestination, SIRAssetGUID& rNewGUID );
	SIRAssetResult deleteAsset( SIRAssetGUID guid );
	[[nodiscard]] const SIRAssetRegistry& getRegistry( void ) const noexcept;

private:
	void registerImporterReference( SIREditorAssetImporter& rImporter );
	void registerExporterReference( SIREditorAssetExporter& rExporter );

	SIRAssetRegistry m_Registry;
	SIRHashMap<SIRString, SIREditorImportDispatchEntry> m_ImportDispatch;
	SIRHashMap<SIRString, SIREditorExportDispatchEntry> m_ExportDispatch;
	SIRVector<SIRUniquePtr<SIREditorAssetImporter>> m_Importers;
	SIRVector<SIRUniquePtr<SIREditorAssetExporter>> m_Exporters;
	bool m_bInitialized{ false };
};

#endif // __SIR_EDITOR_ASSET_MANAGER_H__
