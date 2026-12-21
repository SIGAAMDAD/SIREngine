/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://www.mozilla.org/MPL/2.0/.
===========================================================================
*/

#include "SIREditorWorkspaceManager.h"

#include <string.h>

namespace
{
constexpr uint8_t WORKSPACE_MAGIC[8] = { 'S', 'I', 'R', 'W', 'S', 'P', '1', 0 };
constexpr uint32_t WORKSPACE_SCHEMA = 1;
constexpr uint32_t WORKSPACE_HEADER_BYTES = 22;
constexpr char TEMP_SUFFIX[] = ".sir-tmp";

void writeU16( uint8_t *p, uint16_t v ) noexcept
{
	p[0] = static_cast<uint8_t>( v );
	p[1] = static_cast<uint8_t>( v >> 8 );
}

void writeU32( uint8_t *p, uint32_t v ) noexcept
{
	for ( uint32_t i = 0; i < 4; ++i ) {
		p[i] = static_cast<uint8_t>( v >> ( i * 8 ) );
	}
}

uint16_t readU16( const uint8_t *p ) noexcept
{
	return static_cast<uint16_t>( p[0] | ( static_cast<uint16_t>( p[1] ) << 8 ) );
}

uint32_t readU32( const uint8_t *p ) noexcept
{
	return static_cast<uint32_t>( p[0] ) | ( static_cast<uint32_t>( p[1] ) << 8 ) | ( static_cast<uint32_t>( p[2] ) << 16 ) |
		   ( static_cast<uint32_t>( p[3] ) << 24 );
}

uint32_t checksum( const uint8_t *p, uint32_t nBytes ) noexcept
{
	uint32_t h = UINT32_C( 2166136261 );
	for ( uint32_t i = 0; i < nBytes; ++i ) {
		h = ( h ^ p[i] ) * UINT32_C( 16777619 );
	}
	return h;
}

uint32_t checksumContinue( uint32_t h, const uint8_t *p, uint32_t nBytes ) noexcept
{
	for ( uint32_t i = 0; i < nBytes; ++i ) {
		h = ( h ^ p[i] ) * UINT32_C( 16777619 );
	}
	return h;
}
}

SIREditorWorkspaceManager::SIREditorWorkspaceManager( void ) noexcept
	: m_pVFS( nullptr ),
	  m_pPresets( nullptr ),
	  m_nPresetCapacity( 0 ),
	  m_nPresetCount( 0 ),
	  m_pLayoutScratch( nullptr ),
	  m_nLayoutScratchCapacity( 0 ),
	  m_pIoBuffer( nullptr ),
	  m_nIoBufferCapacity( 0 ),
	  m_pAdapterContext( nullptr ),
	  m_pfnCaptureLayout( nullptr ),
	  m_pfnApplyLayout( nullptr ),
	  m_pfnResetLayout( nullptr ),
	  m_pfnMaximizePanel( nullptr ),
	  m_szActiveId{},
	  m_szMaximizedPanelId{},
	  m_bInitialized( false )
{
}

SIREditorWorkspaceManager::~SIREditorWorkspaceManager( void ) noexcept
{
	shutdown();
}

SIREditorPersistenceResult SIREditorWorkspaceManager::initialize( const SIREditorWorkspaceManagerDesc& desc ) noexcept
{
	if ( m_bInitialized ) {
		return SIREditorPersistenceResult::InvalidState;
	}
	if ( desc.pVFS == nullptr || desc.pPresets == nullptr || desc.nPresetCapacity == 0 || desc.pLayoutScratch == nullptr || desc.nLayoutScratchCapacity == 0 ||
		 desc.pIoBuffer == nullptr || desc.nIoBufferCapacity < WORKSPACE_HEADER_BYTES + 2 || desc.pfnCaptureLayout == nullptr ||
		 desc.pfnApplyLayout == nullptr ) {
		return SIREditorPersistenceResult::InvalidArgument;
	}
	m_pVFS = desc.pVFS;
	m_pPresets = desc.pPresets;
	m_nPresetCapacity = desc.nPresetCapacity;
	m_pLayoutScratch = desc.pLayoutScratch;
	m_nLayoutScratchCapacity = desc.nLayoutScratchCapacity;
	m_pIoBuffer = desc.pIoBuffer;
	m_nIoBufferCapacity = desc.nIoBufferCapacity;
	m_pAdapterContext = desc.pAdapterContext;
	m_pfnCaptureLayout = desc.pfnCaptureLayout;
	m_pfnApplyLayout = desc.pfnApplyLayout;
	m_pfnResetLayout = desc.pfnResetLayout;
	m_pfnMaximizePanel = desc.pfnMaximizePanel;
	m_nPresetCount = 0;
	m_szActiveId[0] = '\0';
	m_szMaximizedPanelId[0] = '\0';
	for ( uint32_t i = 0; i < m_nPresetCapacity; ++i ) {
		if ( ( m_pPresets[i].pLayoutBytes == nullptr ) != ( m_pPresets[i].nLayoutCapacity == 0 ) ) {
			shutdown();
			return SIREditorPersistenceResult::InvalidArgument;
		}
	}
	for ( uint32_t i = 0; i < m_nPresetCapacity; ++i ) {
		uint8_t *pBytes = m_pPresets[i].pLayoutBytes;
		const uint32_t nCapacity = m_pPresets[i].nLayoutCapacity;
		m_pPresets[i] = {};
		m_pPresets[i].pLayoutBytes = pBytes;
		m_pPresets[i].nLayoutCapacity = nCapacity;
	}
	m_bInitialized = true;
	return SIREditorPersistenceResult::Ok;
}

void SIREditorWorkspaceManager::shutdown( void ) noexcept
{
	m_pVFS = nullptr;
	m_pPresets = nullptr;
	m_nPresetCapacity = m_nPresetCount = 0;
	m_pLayoutScratch = m_pIoBuffer = nullptr;
	m_nLayoutScratchCapacity = m_nIoBufferCapacity = 0;
	m_pAdapterContext = nullptr;
	m_pfnCaptureLayout = nullptr;
	m_pfnApplyLayout = nullptr;
	m_pfnResetLayout = nullptr;
	m_pfnMaximizePanel = nullptr;
	m_szActiveId[0] = m_szMaximizedPanelId[0] = '\0';
	m_bInitialized = false;
}

bool SIREditorWorkspaceManager::validStableId( const char *pszId, uint32_t nMaximum ) noexcept
{
	if ( pszId == nullptr || nMaximum < 2 ) {
		return false;
	}
	uint32_t n = 0;
	for ( ; n < nMaximum && pszId[n] != '\0'; ++n ) {
		const char ch = pszId[n];
		if ( !( ( ch >= 'a' && ch <= 'z' ) || ( ch >= 'A' && ch <= 'Z' ) || ( ch >= '0' && ch <= '9' ) || ch == '_' || ch == '-' || ch == '.' ) ) {
			return false;
		}
	}
	return n > 0 && n < nMaximum;
}

bool SIREditorWorkspaceManager::copyText( char *pDestination, uint32_t nCapacity, const char *pszSource ) noexcept
{
	if ( pDestination == nullptr || pszSource == nullptr || nCapacity == 0 ) {
		return false;
	}
	uint32_t n = 0;
	while ( n < nCapacity && pszSource[n] != '\0' ) {
		pDestination[n] = pszSource[n];
		++n;
	}
	if ( n == 0 || n >= nCapacity ) {
		pDestination[0] = '\0';
		return false;
	}
	pDestination[n] = '\0';
	return true;
}

SIREditorWorkspacePreset *SIREditorWorkspaceManager::findPreset( const char *pszStableId ) noexcept
{
	if ( pszStableId == nullptr ) {
		return nullptr;
	}
	for ( uint32_t i = 0; i < m_nPresetCapacity; ++i ) {
		if ( m_pPresets[i].bOccupied && strcmp( m_pPresets[i].szStableId, pszStableId ) == 0 ) {
			return m_pPresets + i;
		}
	}
	return nullptr;
}

const SIREditorWorkspacePreset *SIREditorWorkspaceManager::findPreset( const char *pszStableId ) const noexcept
{
	if ( pszStableId == nullptr ) {
		return nullptr;
	}
	for ( uint32_t i = 0; i < m_nPresetCapacity; ++i ) {
		if ( m_pPresets[i].bOccupied && strcmp( m_pPresets[i].szStableId, pszStableId ) == 0 ) {
			return m_pPresets + i;
		}
	}
	return nullptr;
}

SIREditorPersistenceResult SIREditorWorkspaceManager::registerPreset( const char *pszStableId, uint8_t *pLayoutBytes, uint32_t nLayoutCapacity ) noexcept
{
	if ( !m_bInitialized ) {
		return SIREditorPersistenceResult::InvalidState;
	}
	if ( !validStableId( pszStableId, SIR_EDITOR_STABLE_ID_BYTES ) || pLayoutBytes == nullptr || nLayoutCapacity == 0 ) {
		return SIREditorPersistenceResult::InvalidArgument;
	}
	if ( findPreset( pszStableId ) != nullptr ) {
		return SIREditorPersistenceResult::Duplicate;
	}
	uint32_t nSlot = m_nPresetCapacity;
	for ( uint32_t i = 0; i < m_nPresetCapacity; ++i ) {
		if ( !m_pPresets[i].bOccupied ) {
			nSlot = i;
			break;
		}
	}
	if ( nSlot == m_nPresetCapacity ) {
		return SIREditorPersistenceResult::CapacityExceeded;
	}
	SIREditorWorkspacePreset preset{};
	if ( !copyText( preset.szStableId, sizeof( preset.szStableId ), pszStableId ) ) {
		return SIREditorPersistenceResult::InvalidArgument;
	}
	preset.pLayoutBytes = pLayoutBytes;
	preset.nLayoutCapacity = nLayoutCapacity;
	preset.bOccupied = true;
	m_pPresets[nSlot] = preset;
	++m_nPresetCount;
	return SIREditorPersistenceResult::Ok;
}

SIREditorPersistenceResult SIREditorWorkspaceManager::capture( const char *pszStableId ) noexcept
{
	if ( !m_bInitialized ) {
		return SIREditorPersistenceResult::InvalidState;
	}
	SIREditorWorkspacePreset *pPreset = findPreset( pszStableId );
	if ( pPreset == nullptr ) {
		return SIREditorPersistenceResult::NotFound;
	}
	uint32_t nWritten = 0;
	if ( !m_pfnCaptureLayout( m_pAdapterContext, m_pLayoutScratch, m_nLayoutScratchCapacity, &nWritten ) ) {
		return SIREditorPersistenceResult::Unsupported;
	}
	if ( nWritten > m_nLayoutScratchCapacity || nWritten > pPreset->nLayoutCapacity ) {
		return SIREditorPersistenceResult::CapacityExceeded;
	}
	memcpy( pPreset->pLayoutBytes, m_pLayoutScratch, nWritten );
	pPreset->nLayoutBytes = nWritten;
	return SIREditorPersistenceResult::Ok;
}

SIREditorPersistenceResult SIREditorWorkspaceManager::restore( const char *pszStableId ) noexcept
{
	if ( !m_bInitialized ) {
		return SIREditorPersistenceResult::InvalidState;
	}
	const SIREditorWorkspacePreset *pPreset = findPreset( pszStableId );
	if ( pPreset == nullptr ) {
		return SIREditorPersistenceResult::NotFound;
	}
	if ( pPreset->nLayoutBytes == 0 || pPreset->nLayoutBytes > pPreset->nLayoutCapacity ) {
		return SIREditorPersistenceResult::InvalidState;
	}
	return m_pfnApplyLayout( m_pAdapterContext, pPreset->pLayoutBytes, pPreset->nLayoutBytes ) ? SIREditorPersistenceResult::Ok
																							   : SIREditorPersistenceResult::ApplyFailed;
}

SIREditorPersistenceResult SIREditorWorkspaceManager::activate( const char *pszStableId ) noexcept
{
	if ( !m_bInitialized ) {
		return SIREditorPersistenceResult::InvalidState;
	}
	SIREditorWorkspacePreset *pNext = findPreset( pszStableId );
	if ( pNext == nullptr ) {
		return SIREditorPersistenceResult::NotFound;
	}
	if ( pNext->nLayoutBytes == 0 ) {
		const SIREditorPersistenceResult eCapture = capture( pszStableId );
		if ( eCapture != SIREditorPersistenceResult::Ok ) {
			return eCapture;
		}
	}
	SIREditorWorkspacePreset *pCurrent = m_szActiveId[0] == '\0' ? nullptr : findPreset( m_szActiveId );
	if ( pCurrent != nullptr ) {
		const SIREditorPersistenceResult eCapture = capture( m_szActiveId );
		if ( eCapture != SIREditorPersistenceResult::Ok ) {
			return eCapture;
		}
	}
	if ( !m_pfnApplyLayout( m_pAdapterContext, pNext->pLayoutBytes, pNext->nLayoutBytes ) ) {
		if ( pCurrent != nullptr && !m_pfnApplyLayout( m_pAdapterContext, pCurrent->pLayoutBytes, pCurrent->nLayoutBytes ) ) {
			return SIREditorPersistenceResult::RollbackFailed;
		}
		return SIREditorPersistenceResult::ApplyFailed;
	}
	return copyText( m_szActiveId, sizeof( m_szActiveId ), pszStableId ) ? SIREditorPersistenceResult::Ok : SIREditorPersistenceResult::InvalidArgument;
}

SIREditorPersistenceResult SIREditorWorkspaceManager::readFile( const SIRVFSPath& path, uint32_t *pBytes ) noexcept
{
	if ( pBytes == nullptr || !path.isValid() ) {
		return SIREditorPersistenceResult::InvalidArgument;
	}
	*pBytes = 0;
	SIRVFSFileInfo info{};
	const SIRFileResult eQuery = m_pVFS->query( path, &info );
	if ( eQuery == SIRFileResult::FileNotFound ) {
		return SIREditorPersistenceResult::NotFound;
	}
	if ( eQuery != SIRFileResult::FileOk || !info.bRegularFile ) {
		return SIREditorPersistenceResult::IoError;
	}
	if ( info.nSizeBytes > m_nIoBufferCapacity ) {
		return SIREditorPersistenceResult::CapacityExceeded;
	}
	SIRVFSFile *pFile = nullptr;
	const SIRFileResult eOpen = m_pVFS->open( path, static_cast<uint32_t>( SIRVFSAccess::VfsAccessRead ), &pFile );
	if ( eOpen != SIRFileResult::FileOk || pFile == nullptr ) {
		return SIREditorPersistenceResult::IoError;
	}
	uint64_t nRead = 0;
	const SIRFileResult eRead = pFile->read( m_pIoBuffer, info.nSizeBytes, &nRead );
	const SIRVFSResult eClose = m_pVFS->close( &pFile );
	if ( eRead != SIRFileResult::FileOk || nRead != info.nSizeBytes || eClose != SIRVFSResult::VfsOk ) {
		return SIREditorPersistenceResult::IoError;
	}
	*pBytes = static_cast<uint32_t>( nRead );
	return SIREditorPersistenceResult::Ok;
}

SIREditorPersistenceResult SIREditorWorkspaceManager::makeTemporaryPath( const SIRVFSPath& destination, SIRVFSPath& temporary ) const noexcept
{
	const SIRStringView view = destination.getView();
	const uint32_t nSuffix = static_cast<uint32_t>( sizeof( TEMP_SUFFIX ) - 1 );
	if ( !destination.isValid() || destination.isRoot() || view.getSize() + nSuffix >= SIR_VFS_MAX_PATH_BYTES ) {
		return SIREditorPersistenceResult::InvalidArgument;
	}
	char path[SIR_VFS_MAX_PATH_BYTES]{};
	memcpy( path, view.getData(), view.getSize() );
	memcpy( path + view.getSize(), TEMP_SUFFIX, nSuffix + 1 );
	return temporary.tryAssign( SIRStringView( path, view.getSize() + nSuffix ) ) == SIRVFSPathResult::VfsPathOk ? SIREditorPersistenceResult::Ok
																												 : SIREditorPersistenceResult::InvalidArgument;
}

SIREditorPersistenceResult SIREditorWorkspaceManager::importPreset( const SIRVFSPath& path, char *pszImportedId, uint32_t nIdCapacity ) noexcept
{
	if ( !m_bInitialized ) {
		return SIREditorPersistenceResult::InvalidState;
	}
	if ( pszImportedId == nullptr || nIdCapacity == 0 ) {
		return SIREditorPersistenceResult::InvalidArgument;
	}
	uint32_t nBytes = 0;
	const SIREditorPersistenceResult eRead = readFile( path, &nBytes );
	if ( eRead != SIREditorPersistenceResult::Ok ) {
		return eRead;
	}
	if ( nBytes < WORKSPACE_HEADER_BYTES || memcmp( m_pIoBuffer, WORKSPACE_MAGIC, sizeof( WORKSPACE_MAGIC ) ) != 0 ) {
		return SIREditorPersistenceResult::CorruptData;
	}
	if ( readU32( m_pIoBuffer + 8 ) != WORKSPACE_SCHEMA ) {
		return SIREditorPersistenceResult::ForeignSchema;
	}
	const uint16_t nId = readU16( m_pIoBuffer + 12 );
	const uint32_t nLayoutBytes = readU32( m_pIoBuffer + 14 );
	if ( nId == 0 || nId >= SIR_EDITOR_STABLE_ID_BYTES || nLayoutBytes == 0 || nLayoutBytes > m_nLayoutScratchCapacity ||
		 static_cast<uint64_t>( WORKSPACE_HEADER_BYTES ) + nId + nLayoutBytes != nBytes ||
		 checksumContinue( checksum( m_pIoBuffer, 18 ), m_pIoBuffer + WORKSPACE_HEADER_BYTES, nId + nLayoutBytes ) != readU32( m_pIoBuffer + 18 ) ) {
		return SIREditorPersistenceResult::CorruptData;
	}
	char stableId[SIR_EDITOR_STABLE_ID_BYTES]{};
	memcpy( stableId, m_pIoBuffer + WORKSPACE_HEADER_BYTES, nId );
	stableId[nId] = '\0';
	if ( !validStableId( stableId, sizeof( stableId ) ) || nId + 1 > nIdCapacity ) {
		return SIREditorPersistenceResult::InvalidArgument;
	}
	SIREditorWorkspacePreset *pPreset = findPreset( stableId );
	uint32_t nSlot = m_nPresetCapacity;
	if ( pPreset != nullptr ) {
		nSlot = static_cast<uint32_t>( pPreset - m_pPresets );
	} else {
		for ( uint32_t i = 0; i < m_nPresetCapacity; ++i ) {
			if ( !m_pPresets[i].bOccupied ) {
				nSlot = i;
				break;
			}
		}
	}
	if ( nSlot == m_nPresetCapacity ) {
		return SIREditorPersistenceResult::CapacityExceeded;
	}
	if ( m_pPresets[nSlot].pLayoutBytes == nullptr || nLayoutBytes > m_pPresets[nSlot].nLayoutCapacity ) {
		return SIREditorPersistenceResult::CapacityExceeded;
	}
	memcpy( m_pPresets[nSlot].pLayoutBytes, m_pIoBuffer + WORKSPACE_HEADER_BYTES + nId, nLayoutBytes );
	m_pPresets[nSlot].nLayoutBytes = nLayoutBytes;
	if ( !m_pPresets[nSlot].bOccupied ) {
		copyText( m_pPresets[nSlot].szStableId, sizeof( m_pPresets[nSlot].szStableId ), stableId );
		m_pPresets[nSlot].bOccupied = true;
		++m_nPresetCount;
	}
	memcpy( pszImportedId, stableId, nId + 1 );
	return SIREditorPersistenceResult::Ok;
}

SIREditorPersistenceResult SIREditorWorkspaceManager::exportPreset( const char *pszStableId, const SIRVFSPath& path ) noexcept
{
	if ( !m_bInitialized ) {
		return SIREditorPersistenceResult::InvalidState;
	}
	const SIREditorWorkspacePreset *pPreset = findPreset( pszStableId );
	if ( pPreset == nullptr ) {
		return SIREditorPersistenceResult::NotFound;
	}
	const uint32_t nId = static_cast<uint32_t>( strlen( pPreset->szStableId ) );
	const uint64_t nTotal64 = static_cast<uint64_t>( WORKSPACE_HEADER_BYTES ) + nId + pPreset->nLayoutBytes;
	if ( pPreset->nLayoutBytes == 0 || pPreset->nLayoutBytes > pPreset->nLayoutCapacity || nTotal64 > m_nIoBufferCapacity || nTotal64 > UINT32_MAX ) {
		return SIREditorPersistenceResult::CapacityExceeded;
	}
	const uint32_t nTotal = static_cast<uint32_t>( nTotal64 );
	SIRVFSFileInfo existing{};
	const SIRFileResult eQuery = m_pVFS->query( path, &existing );
	if ( eQuery == SIRFileResult::FileOk ) {
		return SIREditorPersistenceResult::Conflict;
	}
	if ( eQuery != SIRFileResult::FileNotFound ) {
		return SIREditorPersistenceResult::IoError;
	}
	memcpy( m_pIoBuffer, WORKSPACE_MAGIC, sizeof( WORKSPACE_MAGIC ) );
	writeU32( m_pIoBuffer + 8, WORKSPACE_SCHEMA );
	writeU16( m_pIoBuffer + 12, static_cast<uint16_t>( nId ) );
	writeU32( m_pIoBuffer + 14, pPreset->nLayoutBytes );
	memcpy( m_pIoBuffer + WORKSPACE_HEADER_BYTES, pPreset->szStableId, nId );
	memcpy( m_pIoBuffer + WORKSPACE_HEADER_BYTES + nId, pPreset->pLayoutBytes, pPreset->nLayoutBytes );
	writeU32( m_pIoBuffer + 18, checksumContinue( checksum( m_pIoBuffer, 18 ), m_pIoBuffer + WORKSPACE_HEADER_BYTES, nId + pPreset->nLayoutBytes ) );
	SIRVFSPath temporary;
	if ( makeTemporaryPath( path, temporary ) != SIREditorPersistenceResult::Ok ) {
		return SIREditorPersistenceResult::InvalidArgument;
	}
	const SIRVFSAtomicWriteRequest request{ path, temporary, SIRSpan<const uint8_t>( m_pIoBuffer, nTotal ), SIRSpan<const uint8_t>{} };
	const SIRVFSResult eWrite = m_pVFS->writeAtomically( request );
	if ( eWrite == SIRVFSResult::VfsOk ) {
		return SIREditorPersistenceResult::Ok;
	}
	if ( eWrite == SIRVFSResult::VfsCommittedNotDurable ) {
		return SIREditorPersistenceResult::CommittedNotDurable;
	}
	if ( eWrite == SIRVFSResult::VfsBusy ) {
		return SIREditorPersistenceResult::Conflict;
	}
	if ( eWrite == SIRVFSResult::VfsForbidden ) {
		return SIREditorPersistenceResult::Forbidden;
	}
	return SIREditorPersistenceResult::IoError;
}

SIREditorPersistenceResult SIREditorWorkspaceManager::maximize( const char *pszStablePanelId ) noexcept
{
	if ( !m_bInitialized ) {
		return SIREditorPersistenceResult::InvalidState;
	}
	if ( !validStableId( pszStablePanelId, SIR_EDITOR_STABLE_ID_BYTES ) ) {
		return SIREditorPersistenceResult::InvalidArgument;
	}
	if ( m_pfnMaximizePanel == nullptr ) {
		return SIREditorPersistenceResult::Unsupported;
	}
	if ( m_szActiveId[0] != '\0' ) {
		const SIREditorPersistenceResult eCapture = capture( m_szActiveId );
		if ( eCapture != SIREditorPersistenceResult::Ok ) {
			return eCapture;
		}
	}
	if ( !m_pfnMaximizePanel( m_pAdapterContext, pszStablePanelId ) ) {
		return SIREditorPersistenceResult::ApplyFailed;
	}
	return copyText( m_szMaximizedPanelId, sizeof( m_szMaximizedPanelId ), pszStablePanelId ) ? SIREditorPersistenceResult::Ok
																							  : SIREditorPersistenceResult::InvalidArgument;
}

SIREditorPersistenceResult SIREditorWorkspaceManager::restoreMaximized( void ) noexcept
{
	if ( !m_bInitialized ) {
		return SIREditorPersistenceResult::InvalidState;
	}
	if ( m_szMaximizedPanelId[0] == '\0' || m_szActiveId[0] == '\0' ) {
		return SIREditorPersistenceResult::NotFound;
	}
	const SIREditorWorkspacePreset *pPreset = findPreset( m_szActiveId );
	if ( pPreset == nullptr || pPreset->nLayoutBytes == 0 ) {
		return SIREditorPersistenceResult::InvalidState;
	}
	if ( !m_pfnApplyLayout( m_pAdapterContext, pPreset->pLayoutBytes, pPreset->nLayoutBytes ) ) {
		return SIREditorPersistenceResult::ApplyFailed;
	}
	m_szMaximizedPanelId[0] = '\0';
	return SIREditorPersistenceResult::Ok;
}

SIREditorPersistenceResult SIREditorWorkspaceManager::reset( void ) noexcept
{
	if ( !m_bInitialized ) {
		return SIREditorPersistenceResult::InvalidState;
	}
	if ( m_pfnResetLayout == nullptr || !m_pfnResetLayout( m_pAdapterContext ) ) {
		return SIREditorPersistenceResult::Unsupported;
	}
	m_szMaximizedPanelId[0] = '\0';
	if ( m_szActiveId[0] != '\0' ) {
		return capture( m_szActiveId );
	}
	return SIREditorPersistenceResult::Ok;
}

const char *SIREditorWorkspaceManager::getActiveId( void ) const noexcept
{
	return m_bInitialized && m_szActiveId[0] ? m_szActiveId : nullptr;
}

const char *SIREditorWorkspaceManager::getMaximizedPanelId( void ) const noexcept
{
	return m_bInitialized && m_szMaximizedPanelId[0] ? m_szMaximizedPanelId : nullptr;
}

uint32_t SIREditorWorkspaceManager::getPresetCount( void ) const noexcept
{
	return m_bInitialized ? m_nPresetCount : 0;
}

const SIREditorWorkspacePreset *SIREditorWorkspaceManager::getPreset( uint32_t nIndex ) const noexcept
{
	return m_bInitialized && nIndex < m_nPresetCapacity && m_pPresets[nIndex].bOccupied ? m_pPresets + nIndex : nullptr;
}

bool SIREditorWorkspaceManager::isInitialized( void ) const noexcept
{
	return m_bInitialized;
}
