/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://www.mozilla.org/MPL/2.0/.
===========================================================================
*/

#ifndef __SIR_EDITOR_ASSETAUDITSERVICE_H__
#define __SIR_EDITOR_ASSETAUDITSERVICE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Assets/SIRAssetTypes.h>
#include <Editor/ContentBrowser/SIREditorContentBrowserTypes.h>

enum class SIREditorAssetAuditResult : uint8_t
{
	Ok = 0,
	Partial,
	ProviderUnavailable,
	InvalidArgument,
	NotInitialized,
	CapacityExceeded,
	InvalidSnapshot
};

enum class SIREditorAssetAuditProviderState : uint8_t
{
	Unavailable = 0,
	Partial,
	Complete
};

enum class SIREditorAssetAuditReferenceKind : uint8_t
{
	Reference = 0,
	Dependency
};

// Reference records are supplied only by a real asset/reference provider.
// The current asset and resource registries do not expose asset-GUID edges.
struct SIREditorAssetAuditReference
{
	SIRAssetGUID Source;
	SIRAssetGUID Target;
	SIREditorAssetAuditReferenceKind Kind;
};

// A join record over values returned by SIRAssetRegistry and, optionally, the
// VFS-backed browser listing. Browser pointers are read synchronously and never
// retained. Size is copied only when a File entry path exactly matches a path
// from the registry record.
struct SIREditorAssetAuditAssetInput
{
	const SIREditorAssetInfo *pRegistryAsset;
	const SIREditorBrowserEntry *pSourceEntry;
	const SIREditorBrowserEntry *pImportedEntry;
};

struct SIREditorAssetAuditSnapshot
{
	const SIREditorAssetAuditAssetInput *pAssets;
	uint32_t nAssetCount;
	uint32_t nAssetCapacity;
	SIREditorAssetAuditProviderState eAssetProvider;
	const SIREditorAssetAuditReference *pReferences;
	uint32_t nReferenceCount;
	uint32_t nReferenceCapacity;
	SIREditorAssetAuditProviderState eReferenceProvider;
	SIREditorAssetAuditProviderState eDiskSizeProvider;
};

struct SIREditorAssetAuditRow;

struct SIREditorAssetAuditDesc
{
	SIREditorAssetAuditRow *pRows;
	SIREditorAssetAuditRow *pScratchRows;
	uint32_t nRowCapacity;
};

struct SIREditorAssetAuditRow
{
	SIRAssetGUID Asset;
	SIRAssetType Type;
	uint64_t Revision;
	SIRVFSPath SourcePath;
	SIRVFSPath ImportedPath;
	uint64_t SourceDiskBytes;
	uint64_t ImportedDiskBytes;
	uint32_t ForwardReferences;
	uint32_t ReverseReferences;
	uint32_t ForwardDependencies;
	uint32_t ReverseDependencies;
	uint32_t MissingTargetEdges;
	bool bSourceDiskBytesKnown;
	bool bImportedDiskBytesKnown;
	bool bUnusedKnown;
	bool bUnused;
};

struct SIREditorAssetAuditView
{
	const SIREditorAssetAuditRow *pRows;
	uint32_t nRowCount;
	SIREditorAssetAuditProviderState AssetProvider;
	SIREditorAssetAuditProviderState ReferenceProvider;
	SIREditorAssetAuditProviderState DiskSizeProvider;
	SIREditorAssetAuditProviderState CookedSizeProvider;
	SIREditorAssetAuditProviderState RuntimeSizeProvider;
	uint32_t MissingTargetReferenceCount;
};

class SIREditorAssetAuditService final
{
public:
	SIREditorAssetAuditService( void ) noexcept;
	SIREditorAssetAuditService( const SIREditorAssetAuditService& ) = delete;
	SIREditorAssetAuditService( SIREditorAssetAuditService&& ) = delete;
	~SIREditorAssetAuditService( void ) noexcept;

	SIREditorAssetAuditResult initialize( const SIREditorAssetAuditDesc& desc ) noexcept;
	void shutdown( void ) noexcept;
	SIREditorAssetAuditResult audit( const SIREditorAssetAuditSnapshot& snapshot ) noexcept;
	const SIREditorAssetAuditView& view( void ) const noexcept;
	bool isInitialized( void ) const noexcept;

private:
	int32_t findRow( SIRAssetGUID guid, uint32_t nCount ) const noexcept;
	static bool validBrowserSize( const SIREditorBrowserEntry *pEntry, const SIRVFSPath& expected ) noexcept;

	SIREditorAssetAuditRow *m_pRows;
	SIREditorAssetAuditRow *m_pScratchRows;
	uint32_t m_nRowCapacity;
	SIREditorAssetAuditView m_View;
	SIREditorAssetAuditResult m_eResult;
	bool m_bInitialized;
};

#endif // __SIR_EDITOR_ASSETAUDITSERVICE_H__
