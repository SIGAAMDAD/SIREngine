/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://www.mozilla.org/MPL/2.0/.
===========================================================================
*/

#include "SIREditorAssetAuditService.h"

#include <string.h>

namespace
{
bool validProviderState( SIREditorAssetAuditProviderState state ) noexcept
{
	return state == SIREditorAssetAuditProviderState::Unavailable || state == SIREditorAssetAuditProviderState::Partial ||
		   state == SIREditorAssetAuditProviderState::Complete;
}
}

SIREditorAssetAuditService::SIREditorAssetAuditService( void ) noexcept
	: m_pRows( nullptr ),
	  m_pScratchRows( nullptr ),
	  m_nRowCapacity( 0 ),
	  m_View{},
	  m_eResult( SIREditorAssetAuditResult::NotInitialized ),
	  m_bInitialized( false )
{
}

SIREditorAssetAuditService::~SIREditorAssetAuditService( void ) noexcept
{
	shutdown();
}

SIREditorAssetAuditResult SIREditorAssetAuditService::initialize( const SIREditorAssetAuditDesc& desc ) noexcept
{
	if ( m_bInitialized ) {
		return SIREditorAssetAuditResult::InvalidArgument;
	}
	if ( desc.pRows == nullptr || desc.pScratchRows == nullptr || desc.nRowCapacity == 0 || desc.pRows == desc.pScratchRows ) {
		return SIREditorAssetAuditResult::InvalidArgument;
	}
	m_pRows = desc.pRows;
	m_pScratchRows = desc.pScratchRows;
	m_nRowCapacity = desc.nRowCapacity;
	m_View = { m_pRows,
		0,
		SIREditorAssetAuditProviderState::Unavailable,
		SIREditorAssetAuditProviderState::Unavailable,
		SIREditorAssetAuditProviderState::Unavailable,
		SIREditorAssetAuditProviderState::Unavailable,
		SIREditorAssetAuditProviderState::Unavailable,
		0 };
	m_eResult = SIREditorAssetAuditResult::Ok;
	m_bInitialized = true;
	return SIREditorAssetAuditResult::Ok;
}

void SIREditorAssetAuditService::shutdown( void ) noexcept
{
	m_pRows = m_pScratchRows = nullptr;
	m_nRowCapacity = 0;
	m_View = {};
	m_eResult = SIREditorAssetAuditResult::NotInitialized;
	m_bInitialized = false;
}

int32_t SIREditorAssetAuditService::findRow( SIRAssetGUID guid, uint32_t nCount ) const noexcept
{
	for ( uint32_t i = 0; i < nCount; ++i ) {
		if ( m_pScratchRows[i].Asset == guid ) {
			return static_cast<int32_t>( i );
		}
	}
	return -1;
}

bool SIREditorAssetAuditService::validBrowserSize( const SIREditorBrowserEntry *pEntry, const SIRVFSPath& expected ) noexcept
{
	return pEntry != nullptr && pEntry->Kind == SIREditorBrowserEntryKind::File && expected.isValid() && pEntry->Path == expected;
}

SIREditorAssetAuditResult SIREditorAssetAuditService::audit( const SIREditorAssetAuditSnapshot& snapshot ) noexcept
{
	if ( !m_bInitialized ) {
		return SIREditorAssetAuditResult::NotInitialized;
	}
	if ( !validProviderState( snapshot.eAssetProvider ) || !validProviderState( snapshot.eReferenceProvider ) ||
		 !validProviderState( snapshot.eDiskSizeProvider ) || snapshot.nAssetCount > snapshot.nAssetCapacity ||
		 snapshot.nReferenceCount > snapshot.nReferenceCapacity || ( snapshot.nAssetCount != 0 && snapshot.pAssets == nullptr ) ||
		 ( snapshot.nReferenceCount != 0 && snapshot.pReferences == nullptr ) ||
		 ( snapshot.eAssetProvider == SIREditorAssetAuditProviderState::Unavailable && snapshot.nAssetCount != 0 ) ||
		 ( snapshot.eReferenceProvider == SIREditorAssetAuditProviderState::Unavailable && snapshot.nReferenceCount != 0 ) ) {
		return SIREditorAssetAuditResult::InvalidSnapshot;
	}
	if ( snapshot.nAssetCount > m_nRowCapacity ) {
		return SIREditorAssetAuditResult::CapacityExceeded;
	}
	if ( snapshot.eAssetProvider == SIREditorAssetAuditProviderState::Unavailable ) {
		m_View.nRowCount = 0;
		m_View.AssetProvider = snapshot.eAssetProvider;
		m_View.ReferenceProvider = snapshot.eReferenceProvider;
		m_View.DiskSizeProvider = snapshot.eDiskSizeProvider;
		m_View.CookedSizeProvider = SIREditorAssetAuditProviderState::Unavailable;
		m_View.RuntimeSizeProvider = SIREditorAssetAuditProviderState::Unavailable;
		m_View.MissingTargetReferenceCount = 0;
		m_eResult = SIREditorAssetAuditResult::ProviderUnavailable;
		return m_eResult;
	}
	uint32_t nMissingTargets = 0;
	for ( uint32_t i = 0; i < snapshot.nAssetCount; ++i ) {
		const SIREditorAssetAuditAssetInput& input = snapshot.pAssets[i];
		if ( input.pRegistryAsset == nullptr || input.pRegistryAsset->asset.guid == SIRAssetGUID::Invalid ) {
			return SIREditorAssetAuditResult::InvalidSnapshot;
		}
		for ( uint32_t j = 0; j < i; ++j ) {
			if ( snapshot.pAssets[j].pRegistryAsset->asset.guid == input.pRegistryAsset->asset.guid ) {
				return SIREditorAssetAuditResult::InvalidSnapshot;
			}
		}
		SIREditorAssetAuditRow row{};
		row.Asset = input.pRegistryAsset->asset.guid;
		row.Type = input.pRegistryAsset->asset.eType;
		row.Revision = input.pRegistryAsset->asset.nRevision;
		row.SourcePath = input.pRegistryAsset->sourcePath;
		row.ImportedPath = input.pRegistryAsset->importedPath;
		if ( snapshot.eDiskSizeProvider != SIREditorAssetAuditProviderState::Unavailable ) {
			if ( validBrowserSize( input.pSourceEntry, row.SourcePath ) ) {
				row.SourceDiskBytes = input.pSourceEntry->SizeBytes;
				row.bSourceDiskBytesKnown = true;
			}
			if ( validBrowserSize( input.pImportedEntry, row.ImportedPath ) ) {
				row.ImportedDiskBytes = input.pImportedEntry->SizeBytes;
				row.bImportedDiskBytesKnown = true;
			}
		}
		m_pScratchRows[i] = row;
	}
	SIREditorAssetAuditProviderState eDiskState = snapshot.eDiskSizeProvider;
	if ( eDiskState == SIREditorAssetAuditProviderState::Complete ) {
		for ( uint32_t i = 0; i < snapshot.nAssetCount; ++i ) {
			const SIREditorAssetAuditRow& row = m_pScratchRows[i];
			if ( ( row.SourcePath.isValid() && !row.bSourceDiskBytesKnown ) || ( row.ImportedPath.isValid() && !row.bImportedDiskBytesKnown ) ) {
				eDiskState = SIREditorAssetAuditProviderState::Partial;
				break;
			}
		}
	}
	for ( uint32_t i = 0; i < snapshot.nReferenceCount; ++i ) {
		const SIREditorAssetAuditReference& edge = snapshot.pReferences[i];
		if ( edge.Source == SIRAssetGUID::Invalid || edge.Target == SIRAssetGUID::Invalid ||
			 ( edge.Kind != SIREditorAssetAuditReferenceKind::Reference && edge.Kind != SIREditorAssetAuditReferenceKind::Dependency ) ) {
			return SIREditorAssetAuditResult::InvalidSnapshot;
		}
		const int32_t iSource = findRow( edge.Source, snapshot.nAssetCount );
		const int32_t iTarget = findRow( edge.Target, snapshot.nAssetCount );
		if ( edge.Kind == SIREditorAssetAuditReferenceKind::Dependency ) {
			if ( iSource >= 0 ) {
				++m_pScratchRows[iSource].ForwardDependencies;
			}
			if ( iTarget >= 0 ) {
				++m_pScratchRows[iTarget].ReverseDependencies;
			}
		} else {
			if ( iSource >= 0 ) {
				++m_pScratchRows[iSource].ForwardReferences;
			}
			if ( iTarget >= 0 ) {
				++m_pScratchRows[iTarget].ReverseReferences;
			}
		}
		if ( iTarget < 0 && snapshot.eAssetProvider == SIREditorAssetAuditProviderState::Complete ) {
			++nMissingTargets;
			if ( iSource >= 0 ) {
				++m_pScratchRows[iSource].MissingTargetEdges;
			}
		}
	}
	for ( uint32_t i = 0; i < snapshot.nAssetCount; ++i ) {
		const bool complete =
			snapshot.eAssetProvider == SIREditorAssetAuditProviderState::Complete && snapshot.eReferenceProvider == SIREditorAssetAuditProviderState::Complete;
		m_pScratchRows[i].bUnusedKnown = complete;
		m_pScratchRows[i].bUnused = complete && m_pScratchRows[i].ReverseReferences == 0 && m_pScratchRows[i].ReverseDependencies == 0;
	}
	if ( snapshot.nAssetCount != 0 ) {
		memmove( m_pRows, m_pScratchRows, snapshot.nAssetCount * sizeof( *m_pRows ) );
	}
	m_View.pRows = m_pRows;
	m_View.nRowCount = snapshot.nAssetCount;
	m_View.AssetProvider = snapshot.eAssetProvider;
	m_View.ReferenceProvider = snapshot.eReferenceProvider;
	m_View.DiskSizeProvider = eDiskState;
	m_View.CookedSizeProvider = SIREditorAssetAuditProviderState::Unavailable;
	m_View.RuntimeSizeProvider = SIREditorAssetAuditProviderState::Unavailable;
	m_View.MissingTargetReferenceCount = nMissingTargets;
	m_eResult = snapshot.eAssetProvider == SIREditorAssetAuditProviderState::Complete &&
						snapshot.eReferenceProvider == SIREditorAssetAuditProviderState::Complete && eDiskState == SIREditorAssetAuditProviderState::Complete
					? SIREditorAssetAuditResult::Ok
					: SIREditorAssetAuditResult::Partial;
	return m_eResult;
}

const SIREditorAssetAuditView& SIREditorAssetAuditService::view( void ) const noexcept
{
	return m_View;
}

bool SIREditorAssetAuditService::isInitialized( void ) const noexcept
{
	return m_bInitialized;
}
