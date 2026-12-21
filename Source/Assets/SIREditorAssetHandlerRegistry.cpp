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

#include "SIREditorAssetHandlerRegistry.h"
#include "Importers/SIREditorAnimationImporter.h"
#include "Importers/SIREditorAudioImporter.h"
#include "Importers/SIREditorFontImporter.h"
#include "Importers/SIREditorMaterialImporter.h"
#include "Importers/SIREditorMeshImporter.h"
#include "Importers/SIREditorSceneImporter.h"
#include "Importers/SIREditorScriptImporter.h"
#include "Importers/SIREditorShaderImporter.h"
#include "Importers/SIREditorSkeletonImporter.h"
#include "Importers/SIREditorTextureImporter.h"
#include "Exporters/SIREditorAnimationExporter.h"
#include "Exporters/SIREditorAudioExporter.h"
#include "Exporters/SIREditorFontExporter.h"
#include "Exporters/SIREditorMaterialExporter.h"
#include "Exporters/SIREditorMeshExporter.h"
#include "Exporters/SIREditorSceneExporter.h"
#include "Exporters/SIREditorScriptExporter.h"
#include "Exporters/SIREditorShaderExporter.h"
#include "Exporters/SIREditorSkeletonExporter.h"
#include "Exporters/SIREditorTextureExporter.h"

SIREditorAssetHandlerRegistry::ImporterFactoryEntry *SIREditorAssetHandlerRegistry::s_pImporterFactoryHead = nullptr;
SIREditorAssetHandlerRegistry::ExporterFactoryEntry *SIREditorAssetHandlerRegistry::s_pExporterFactoryHead = nullptr;

bool SIREditorAssetHandlerRegistry::registerImporterFactory( ImporterFactoryEntry& rEntry ) noexcept
{
	if ( rEntry.pFactory == nullptr )
		return false;
	if ( rEntry.bRegistered )
		return true;

	rEntry.pNext = s_pImporterFactoryHead;
	s_pImporterFactoryHead = &rEntry;
	rEntry.bRegistered = true;
	return true;
}

bool SIREditorAssetHandlerRegistry::registerExporterFactory( ExporterFactoryEntry& rEntry ) noexcept
{
	if ( rEntry.pFactory == nullptr )
		return false;
	if ( rEntry.bRegistered )
		return true;

	rEntry.pNext = s_pExporterFactoryHead;
	s_pExporterFactoryHead = &rEntry;
	rEntry.bRegistered = true;
	return true;
}

void SIREditorAssetHandlerRegistry::registerBuiltins( void ) noexcept
{
	registerImporterClass<SIREditorShaderImporter>();
	registerImporterClass<SIREditorMeshImporter>();
	registerImporterClass<SIREditorMaterialImporter>();
	registerImporterClass<SIREditorTextureImporter>();
	registerImporterClass<SIREditorAnimationImporter>();
	registerImporterClass<SIREditorSkeletonImporter>();
	registerImporterClass<SIREditorAudioImporter>();
	registerImporterClass<SIREditorFontImporter>();
	registerImporterClass<SIREditorScriptImporter>();
	registerImporterClass<SIREditorSceneImporter>();

	registerExporterClass<SIREditorAnimationExporter>();
	registerExporterClass<SIREditorAudioExporter>();
	registerExporterClass<SIREditorFontExporter>();
	registerExporterClass<SIREditorMaterialExporter>();
	registerExporterClass<SIREditorMeshExporter>();
	registerExporterClass<SIREditorSceneExporter>();
	registerExporterClass<SIREditorScriptExporter>();
	registerExporterClass<SIREditorShaderExporter>();
	registerExporterClass<SIREditorSkeletonExporter>();
	registerExporterClass<SIREditorTextureExporter>();
}

const SIREditorAssetHandlerRegistry::ImporterFactoryEntry *SIREditorAssetHandlerRegistry::getImporterFactories( void ) noexcept
{
	return s_pImporterFactoryHead;
}

const SIREditorAssetHandlerRegistry::ExporterFactoryEntry *SIREditorAssetHandlerRegistry::getExporterFactories( void ) noexcept
{
	return s_pExporterFactoryHead;
}
