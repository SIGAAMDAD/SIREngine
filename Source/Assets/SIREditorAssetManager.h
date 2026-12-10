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
#include <Core/Containers/Associative/Hashed/SIRHashMap.h>
#include <Core/Strings/SIRString.h>
#include <Core/Strings/SIRStringView.h>
#include <memory>

class SIREditorAssetImporter;
class SIREditorAssetExporter;
class SIREditorShaderImporter;
class SIREditorShaderExporter;
class SIREditorMeshImporter;
class SIREditorMeshExporter;
class SIREditorMaterialImporter;
class SIREditorMaterialExporter;
class SIREditorTextureImporter;
class SIREditorTextureExporter;
class SIREditorAnimationImporter;
class SIREditorAnimationExporter;
class SIREditorSkeletonImporter;
class SIREditorSkeletonExporter;
class SIREditorAudioImporter;
class SIREditorAudioExporter;
class SIREditorFontImporter;
class SIREditorFontExporter;
class SIREditorScriptImporter;
class SIREditorScriptExporter;
class SIREditorSceneImporter;
class SIREditorSceneExporter;

struct SIREditorImportDispatchEntry
{
	SIRAssetType eType;
	SIREditorAssetImporter* pImporter;
};

struct SIREditorExportDispatchEntry
{
	SIRAssetType eType;
	SIRString extension;
	SIREditorAssetExporter* pExporter;
};

class SIREditorAssetManager
{
public:
	SIREditorAssetManager( void );
	~SIREditorAssetManager( void );
	SIRAssetResult initialize( void );
	void shutdown( void );

	void registerImporter( SIREditorAssetImporter& rImporter );
	void registerExporter( SIREditorAssetExporter& rExporter );
	SIRAssetResult importAsset( const SIRStringView& rPath, SIRAssetGUID& rGUID );
	SIRAssetResult reimportAsset( SIRAssetGUID guid );
	SIRAssetResult exportAsset( SIRAssetGUID guid, const SIRStringView& rDestination );
	SIRAssetResult moveAsset( SIRAssetGUID guid, const SIRStringView& rDestination );
	SIRAssetResult duplicateAsset( SIRAssetGUID guid, const SIRStringView& rDestination, SIRAssetGUID& rNewGUID );
	SIRAssetResult deleteAsset( SIRAssetGUID guid );
	const SIRAssetRegistry& getRegistry( void ) const noexcept;

private:
	void registerDefaultHandlers( void );
	void buildDispatchMaps( void );

	SIRAssetRegistry m_Registry;
	SIRHashMap<SIRString, SIREditorImportDispatchEntry> m_ImportDispatch;
	SIRHashMap<SIRString, SIREditorExportDispatchEntry> m_ExportDispatch;

	// Owned handler instances
	std::unique_ptr<SIREditorShaderImporter> m_ShaderImporter;
	std::unique_ptr<SIREditorShaderExporter> m_ShaderExporter;
	std::unique_ptr<SIREditorMeshImporter> m_MeshImporter;
	std::unique_ptr<SIREditorMeshExporter> m_MeshExporter;
	std::unique_ptr<SIREditorMaterialImporter> m_MaterialImporter;
	std::unique_ptr<SIREditorMaterialExporter> m_MaterialExporter;
	std::unique_ptr<SIREditorTextureImporter> m_TextureImporter;
	std::unique_ptr<SIREditorTextureExporter> m_TextureExporter;
	std::unique_ptr<SIREditorAnimationImporter> m_AnimationImporter;
	std::unique_ptr<SIREditorAnimationExporter> m_AnimationExporter;
	std::unique_ptr<SIREditorSkeletonImporter> m_SkeletonImporter;
	std::unique_ptr<SIREditorSkeletonExporter> m_SkeletonExporter;
	std::unique_ptr<SIREditorAudioImporter> m_AudioImporter;
	std::unique_ptr<SIREditorAudioExporter> m_AudioExporter;
	std::unique_ptr<SIREditorFontImporter> m_FontImporter;
	std::unique_ptr<SIREditorFontExporter> m_FontExporter;
	std::unique_ptr<SIREditorScriptImporter> m_ScriptImporter;
	std::unique_ptr<SIREditorScriptExporter> m_ScriptExporter;
	std::unique_ptr<SIREditorSceneImporter> m_SceneImporter;
	std::unique_ptr<SIREditorSceneExporter> m_SceneExporter;
};

#endif // __SIR_EDITOR_ASSET_MANAGER_H__
