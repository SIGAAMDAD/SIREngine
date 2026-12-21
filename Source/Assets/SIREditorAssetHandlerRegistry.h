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

#ifndef __SIR_EDITOR_ASSET_HANDLER_REGISTRY_H__
#define __SIR_EDITOR_ASSET_HANDLER_REGISTRY_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIREditorAssetImporter.h"
#include "SIREditorAssetExporter.h"
#include <Core/Memory/Pointers/SIRUniquePtr.h>
#include <Core/Containers/Sequences/SIRVector.h>
#include <type_traits>
#include <new>

class SIREditorAssetHandlerRegistry
{
public:
	struct ImporterFactoryEntry
	{
		SIRUniquePtr<SIREditorAssetImporter> ( *pFactory )( void );
		ImporterFactoryEntry *pNext;
		bool bRegistered;
	};

	struct ExporterFactoryEntry
	{
		SIRUniquePtr<SIREditorAssetExporter> ( *pFactory )( void );
		ExporterFactoryEntry *pNext;
		bool bRegistered;
	};

	static bool registerImporterFactory( ImporterFactoryEntry& rEntry ) noexcept;
	static bool registerExporterFactory( ExporterFactoryEntry& rEntry ) noexcept;
	static void registerBuiltins( void ) noexcept;
	static const ImporterFactoryEntry *getImporterFactories( void ) noexcept;
	static const ExporterFactoryEntry *getExporterFactories( void ) noexcept;

	template <typename TImporter>
	static SIRUniquePtr<SIREditorAssetImporter> createImporter( void ) noexcept
	{
		static_assert( std::is_base_of_v<SIREditorAssetImporter, TImporter>, "Importer must derive from SIREditorAssetImporter" );
		static_assert( std::is_nothrow_default_constructible_v<TImporter>, "Importer must have a noexcept default constructor" );
		return SIRUniquePtr<SIREditorAssetImporter>( new ( std::nothrow ) TImporter() );
	}

	template <typename TExporter>
	static SIRUniquePtr<SIREditorAssetExporter> createExporter( void ) noexcept
	{
		static_assert( std::is_base_of_v<SIREditorAssetExporter, TExporter>, "Exporter must derive from SIREditorAssetExporter" );
		static_assert( std::is_nothrow_default_constructible_v<TExporter>, "Exporter must have a noexcept default constructor" );
		return SIRUniquePtr<SIREditorAssetExporter>( new ( std::nothrow ) TExporter() );
	}

	template <typename TImporter>
	static bool registerImporterClass( void ) noexcept
	{
		static ImporterFactoryEntry entry{ &createImporter<TImporter>, nullptr, false };
		static const bool registered = registerImporterFactory( entry );
		return registered;
	}

	template <typename TExporter>
	static bool registerExporterClass( void ) noexcept
	{
		static ExporterFactoryEntry entry{ &createExporter<TExporter>, nullptr, false };
		static const bool registered = registerExporterFactory( entry );
		return registered;
	}

private:
	static ImporterFactoryEntry *s_pImporterFactoryHead;
	static ExporterFactoryEntry *s_pExporterFactoryHead;
};

#endif // __SIR_EDITOR_ASSET_HANDLER_REGISTRY_H__
