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

#ifndef __SIR_ASSET_TYPES_H__
#define __SIR_ASSET_TYPES_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Strings/SIRString.h>
#include <Core/VFS/SIRVFSPath.h>
#include <Core/Strings/SIRStringView.h>

enum class SIRAssetResult : uint8_t
{
	Success = 0,

	// General
	InvalidArgument,
	InvalidGUID,
	InvalidOrdinal,
	InvalidPath,
	InvalidType,
	InvalidFormat,
	InvalidVersion,
	NotInitialized,
	OutOfMemory,
	OutOfBudget,

	// Asset registry
	NotFound,
	AlreadyExists,
	GUIDCollision,
	TypeMismatch,
	PathCollision,
	RevisionMismatch,

	// Asset dependencies
	MissingDependency,
	CircularDependency,
	IncompatibleDependency,

	// Import and export
	UnsupportedFormat,
	ImporterNotFound,
	ExporterNotFound,
	ImportFailed,
	ExportFailed,
	CompilationFailed,

	// Serialization and storage
	OpenFailed,
	ReadFailed,
	WriteFailed,
	MappingFailed,
	CorruptedData,
	AccessDenied,
	ReadOnly,

	// Asset state
	NotImported,
	NotCooked,
	NotResident,
	Stale,
	Busy,
};

enum class SIRAssetGUID : uint64_t
{
	Invalid = 0
};

enum class SIRAssetOrdinal : uint32_t
{
	Invalid = std::numeric_limits<uint32_t>::max()
};

enum class SIRAssetType : uint16_t
{
	Unknown,
	Shader,
	Material,
	Texture,
	Geometry,
	Animation,
	Skeleton,
	Audio,
	Font,
	Script,
	Scene
};

struct SIRAssetImportInfo
{
	SIRStringView sourcePath;
	SIRStringView destinationPath;
};

struct SIRAssetExportInfo
{
	SIRAssetGUID handle;
};

struct SIRAssetInfo
{
	SIRAssetGUID guid;
	SIRAssetType eType;
	uint64_t nRevision;
};

struct SIREditorAssetInfo
{
	SIRAssetInfo asset;
	SIRVFSPath sourcePath;
	SIRVFSPath importedPath;
};

struct SIRCookedAssetInfo
{
	SIRAssetInfo asset;

	uint32_t nFirstResource;
	uint32_t nResourceCount;
};

#endif // __SIR_ASSET_TYPES_H__
