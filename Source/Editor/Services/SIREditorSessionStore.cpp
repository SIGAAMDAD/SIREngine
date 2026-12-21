/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://www.mozilla.org/MPL/2.0/.
===========================================================================
*/

#include "SIREditorSessionStore.h"

#include <string.h>

namespace
{
constexpr uint8_t SESSION_MAGIC[8] = { 'S', 'I', 'R', 'S', 'E', 'S', '1', 0 };
constexpr uint32_t SESSION_SCHEMA = 1;
constexpr uint32_t SESSION_HEADER_BYTES = 52;
constexpr uint32_t BINDING_WIRE_BYTES = SIR_EDITOR_SESSION_COMMAND_BYTES + 6;
constexpr uint32_t PANEL_WIRE_BYTES = 2 * SIR_EDITOR_STABLE_ID_BYTES + 2;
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

void writeU64( uint8_t *p, uint64_t v ) noexcept
{
	for ( uint32_t i = 0; i < 8; ++i ) {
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

uint64_t readU64( const uint8_t *p ) noexcept
{
	uint64_t v = 0;
	for ( uint32_t i = 0; i < 8; ++i ) {
		v |= static_cast<uint64_t>( p[i] ) << ( i * 8 );
	}
	return v;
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

bool validText( const char *p, uint32_t nCapacity, bool bAllowEmpty ) noexcept
{
	if ( p == nullptr || nCapacity == 0 ) {
		return false;
	}
	uint32_t n = 0;
	for ( ; n < nCapacity && p[n] != '\0'; ++n ) {
		const unsigned char c = static_cast<unsigned char>( p[n] );
		if ( c < 0x20 || c >= 0x7f || c == '\\' ) {
			return false;
		}
	}
	if ( n == nCapacity || ( !bAllowEmpty && n == 0 ) ) {
		return false;
	}
	for ( uint32_t i = n + 1; i < nCapacity; ++i ) {
		if ( p[i] != '\0' ) {
			return false;
		}
	}
	return true;
}

bool putText( uint8_t *pBytes, uint32_t nCapacity, const char *pText, uint32_t nTextCapacity ) noexcept
{
	if ( !validText( pText, nTextCapacity, true ) ) {
		return false;
	}
	memset( pBytes, 0, nCapacity );
	uint32_t n = 0;
	while ( n < nTextCapacity && pText[n] != '\0' ) {
		++n;
	}
	if ( n >= nCapacity ) {
		return false;
	}
	memcpy( pBytes, pText, n );
	return true;
}

bool getText( char *pText, uint32_t nCapacity, const uint8_t *pBytes, uint32_t nWireCapacity, bool bAllowEmpty ) noexcept
{
	uint32_t n = 0;
	for ( ; n < nWireCapacity && pBytes[n] != 0; ++n ) {
		const unsigned char c = pBytes[n];
		if ( c < 0x20 || c >= 0x7f || c == '\\' ) {
			return false;
		}
	}
	if ( n == nWireCapacity || n >= nCapacity || ( !bAllowEmpty && n == 0 ) ) {
		return false;
	}
	for ( uint32_t i = n + 1; i < nWireCapacity; ++i ) {
		if ( pBytes[i] != 0 ) {
			return false;
		}
	}
	memset( pText, 0, nCapacity );
	memcpy( pText, pBytes, n );
	return true;
}

bool validArray( const void *p, uint32_t nCapacity ) noexcept
{
	return nCapacity == 0 || p != nullptr;
}
}

SIREditorSessionStore::SIREditorSessionStore( void ) noexcept
	: m_pVFS( nullptr ),
	  m_Path(),
	  m_nProjectFingerprint( 0 ),
	  m_pReadBuffer( nullptr ),
	  m_nReadBufferCapacity( 0 ),
	  m_pWriteBuffer( nullptr ),
	  m_nWriteBufferCapacity( 0 ),
	  m_pBindingScratch( nullptr ),
	  m_nBindingScratchCapacity( 0 ),
	  m_pWorkspaceScratch( nullptr ),
	  m_nWorkspaceScratchCapacity( 0 ),
	  m_pOpenDocumentScratch( nullptr ),
	  m_nOpenDocumentScratchCapacity( 0 ),
	  m_pSelectionScratch( nullptr ),
	  m_nSelectionScratchCapacity( 0 ),
	  m_pPanelScratch( nullptr ),
	  m_nPanelScratchCapacity( 0 ),
	  m_pRecentScratch( nullptr ),
	  m_nRecentScratchCapacity( 0 ),
	  m_pRecoveryReferenceScratch( nullptr ),
	  m_nRecoveryReferenceScratchCapacity( 0 ),
	  m_bInitialized( false ),
	  m_bDirty( false )
{
}

SIREditorSessionStore::~SIREditorSessionStore( void ) noexcept
{
	shutdown();
}

SIREditorPersistenceResult SIREditorSessionStore::initialize( const SIREditorSessionStoreDesc& d ) noexcept
{
	if ( m_bInitialized ) {
		return SIREditorPersistenceResult::InvalidState;
	}
	if ( d.pVFS == nullptr || !d.path.isValid() || d.nProjectFingerprint == 0 || d.pReadBuffer == nullptr || d.nReadBufferCapacity < SESSION_HEADER_BYTES ||
		 d.pWriteBuffer == nullptr || d.nWriteBufferCapacity < SESSION_HEADER_BYTES || !validArray( d.pBindingScratch, d.nBindingScratchCapacity ) ||
		 !validArray( d.pWorkspaceScratch, d.nWorkspaceScratchCapacity ) || !validArray( d.pOpenDocumentScratch, d.nOpenDocumentScratchCapacity ) ||
		 !validArray( d.pSelectionScratch, d.nSelectionScratchCapacity ) || !validArray( d.pPanelScratch, d.nPanelScratchCapacity ) ||
		 !validArray( d.pRecentScratch, d.nRecentScratchCapacity ) || !validArray( d.pRecoveryReferenceScratch, d.nRecoveryReferenceScratchCapacity ) ) {
		return SIREditorPersistenceResult::InvalidArgument;
	}
	m_pVFS = d.pVFS;
	m_Path = d.path;
	m_nProjectFingerprint = d.nProjectFingerprint;
	m_pReadBuffer = d.pReadBuffer;
	m_nReadBufferCapacity = d.nReadBufferCapacity;
	m_pWriteBuffer = d.pWriteBuffer;
	m_nWriteBufferCapacity = d.nWriteBufferCapacity;
	m_pBindingScratch = d.pBindingScratch;
	m_nBindingScratchCapacity = d.nBindingScratchCapacity;
	m_pWorkspaceScratch = d.pWorkspaceScratch;
	m_nWorkspaceScratchCapacity = d.nWorkspaceScratchCapacity;
	m_pOpenDocumentScratch = d.pOpenDocumentScratch;
	m_nOpenDocumentScratchCapacity = d.nOpenDocumentScratchCapacity;
	m_pSelectionScratch = d.pSelectionScratch;
	m_nSelectionScratchCapacity = d.nSelectionScratchCapacity;
	m_pPanelScratch = d.pPanelScratch;
	m_nPanelScratchCapacity = d.nPanelScratchCapacity;
	m_pRecentScratch = d.pRecentScratch;
	m_nRecentScratchCapacity = d.nRecentScratchCapacity;
	m_pRecoveryReferenceScratch = d.pRecoveryReferenceScratch;
	m_nRecoveryReferenceScratchCapacity = d.nRecoveryReferenceScratchCapacity;
	m_bDirty = false;
	m_bInitialized = true;
	return SIREditorPersistenceResult::Ok;
}

void SIREditorSessionStore::shutdown( void ) noexcept
{
	m_pVFS = nullptr;
	m_Path.clear();
	m_nProjectFingerprint = 0;
	m_pReadBuffer = m_pWriteBuffer = nullptr;
	m_nReadBufferCapacity = m_nWriteBufferCapacity = 0;
	m_pBindingScratch = nullptr;
	m_nBindingScratchCapacity = 0;
	m_pWorkspaceScratch = nullptr;
	m_nWorkspaceScratchCapacity = 0;
	m_pOpenDocumentScratch = nullptr;
	m_nOpenDocumentScratchCapacity = 0;
	m_pSelectionScratch = nullptr;
	m_nSelectionScratchCapacity = 0;
	m_pPanelScratch = nullptr;
	m_nPanelScratchCapacity = 0;
	m_pRecentScratch = nullptr;
	m_nRecentScratchCapacity = 0;
	m_pRecoveryReferenceScratch = nullptr;
	m_nRecoveryReferenceScratchCapacity = 0;
	m_bInitialized = false;
	m_bDirty = false;
}

SIREditorPersistenceResult SIREditorSessionStore::readCurrentFile( uint32_t *pBytes ) noexcept
{
	if ( pBytes == nullptr ) {
		return SIREditorPersistenceResult::InvalidArgument;
	}
	*pBytes = 0;
	SIRVFSFileInfo info{};
	const SIRFileResult eQuery = m_pVFS->query( m_Path, &info );
	if ( eQuery == SIRFileResult::FileNotFound ) {
		return SIREditorPersistenceResult::NotFound;
	}
	if ( eQuery != SIRFileResult::FileOk || !info.bRegularFile ) {
		return SIREditorPersistenceResult::IoError;
	}
	if ( info.nSizeBytes > m_nReadBufferCapacity ) {
		return SIREditorPersistenceResult::CapacityExceeded;
	}
	SIRVFSFile *pFile = nullptr;
	if ( m_pVFS->open( m_Path, static_cast<uint32_t>( SIRVFSAccess::VfsAccessRead ), &pFile ) != SIRFileResult::FileOk || pFile == nullptr ) {
		return SIREditorPersistenceResult::IoError;
	}
	uint64_t nRead = 0;
	const SIRFileResult eRead = pFile->read( m_pReadBuffer, info.nSizeBytes, &nRead );
	const SIRVFSResult eClose = m_pVFS->close( &pFile );
	if ( eRead != SIRFileResult::FileOk || nRead != info.nSizeBytes || eClose != SIRVFSResult::VfsOk ) {
		return SIREditorPersistenceResult::IoError;
	}
	*pBytes = static_cast<uint32_t>( nRead );
	return SIREditorPersistenceResult::Ok;
}

SIREditorPersistenceResult SIREditorSessionStore::decode( const uint8_t *p, uint32_t nBytes, bool bApply, SIREditorSessionSettings *settings ) noexcept
{
	if ( p == nullptr || nBytes < SESSION_HEADER_BYTES ) {
		return SIREditorPersistenceResult::CorruptData;
	}
	if ( memcmp( p, SESSION_MAGIC, sizeof( SESSION_MAGIC ) ) != 0 ) {
		return SIREditorPersistenceResult::CorruptData;
	}
	if ( readU32( p + 8 ) != SESSION_SCHEMA ) {
		return SIREditorPersistenceResult::ForeignSchema;
	}
	if ( readU64( p + 12 ) != m_nProjectFingerprint ) {
		return SIREditorPersistenceResult::ForeignProject;
	}
	const uint32_t counts[7] = {
		readU32( p + 20 ), readU32( p + 24 ), readU32( p + 28 ), readU32( p + 32 ), readU32( p + 36 ), readU32( p + 40 ), readU32( p + 44 ) };
	const uint64_t keyCount = static_cast<uint64_t>( counts[1] ) + counts[2] + counts[3] + counts[5] + counts[6];
	const uint64_t payloadBytes = static_cast<uint64_t>( counts[0] ) * BINDING_WIRE_BYTES + keyCount * SIR_EDITOR_SESSION_KEY_BYTES +
								  static_cast<uint64_t>( counts[4] ) * PANEL_WIRE_BYTES;
	if ( payloadBytes + SESSION_HEADER_BYTES != nBytes ||
		 checksumContinue( checksum( p, 48 ), p + SESSION_HEADER_BYTES, nBytes - SESSION_HEADER_BYTES ) != readU32( p + 48 ) ) {
		return SIREditorPersistenceResult::CorruptData;
	}
	const uint32_t caps[7] = { m_nBindingScratchCapacity,
		m_nWorkspaceScratchCapacity,
		m_nOpenDocumentScratchCapacity,
		m_nSelectionScratchCapacity,
		m_nPanelScratchCapacity,
		m_nRecentScratchCapacity,
		m_nRecoveryReferenceScratchCapacity };
	if ( !validArray( m_pBindingScratch, counts[0] ) || !validArray( m_pWorkspaceScratch, counts[1] ) || !validArray( m_pOpenDocumentScratch, counts[2] ) ||
		 !validArray( m_pSelectionScratch, counts[3] ) || !validArray( m_pPanelScratch, counts[4] ) || !validArray( m_pRecentScratch, counts[5] ) ||
		 !validArray( m_pRecoveryReferenceScratch, counts[6] ) ) {
		return SIREditorPersistenceResult::InvalidState;
	}
	for ( uint32_t i = 0; i < 7; ++i ) {
		if ( counts[i] > caps[i] ) {
			return SIREditorPersistenceResult::CapacityExceeded;
		}
	}
	uint32_t pos = SESSION_HEADER_BYTES;
	for ( uint32_t i = 0; i < counts[0]; ++i, pos += BINDING_WIRE_BYTES ) {
		SIREditorSessionCommandBinding item{};
		if ( !getText( item.szCommandKey, sizeof( item.szCommandKey ), p + pos, SIR_EDITOR_SESSION_COMMAND_BYTES, false ) || p[pos + 68] > 4 ||
			 p[pos + 69] > 1 ) {
			return SIREditorPersistenceResult::CorruptData;
		}
		item.nKey = readU16( p + pos + 64 );
		item.nModifiers = readU16( p + pos + 66 );
		item.nScope = p[pos + 68];
		item.bRepeatable = p[pos + 69] != 0;
		if ( item.nKey == 0 ) {
			return SIREditorPersistenceResult::CorruptData;
		}
		m_pBindingScratch[i] = item;
	}
	SIREditorSessionStableKey *prePanelArrays[3] = { m_pWorkspaceScratch, m_pOpenDocumentScratch, m_pSelectionScratch };
	const uint32_t prePanelCounts[3] = { counts[1], counts[2], counts[3] };
	for ( uint32_t group = 0; group < 3; ++group ) {
		for ( uint32_t i = 0; i < prePanelCounts[group]; ++i, pos += SIR_EDITOR_SESSION_KEY_BYTES ) {
			SIREditorSessionStableKey item{};
			if ( !getText( item.szKey, sizeof( item.szKey ), p + pos, SIR_EDITOR_SESSION_KEY_BYTES, false ) ) {
				return SIREditorPersistenceResult::CorruptData;
			}
			prePanelArrays[group][i] = item;
		}
	}
	for ( uint32_t i = 0; i < counts[4]; ++i, pos += PANEL_WIRE_BYTES ) {
		SIREditorSessionPanelPresentation item{};
		if ( !getText( item.szPanelId, sizeof( item.szPanelId ), p + pos, SIR_EDITOR_STABLE_ID_BYTES, false ) ||
			 !getText( item.szSelectedTabId, sizeof( item.szSelectedTabId ), p + pos + SIR_EDITOR_STABLE_ID_BYTES, SIR_EDITOR_STABLE_ID_BYTES, true ) ||
			 p[pos + 2 * SIR_EDITOR_STABLE_ID_BYTES] > 1 || p[pos + 2 * SIR_EDITOR_STABLE_ID_BYTES + 1] > 1 ) {
			return SIREditorPersistenceResult::CorruptData;
		}
		item.bOpen = p[pos + 2 * SIR_EDITOR_STABLE_ID_BYTES] != 0;
		item.bCollapsed = p[pos + 2 * SIR_EDITOR_STABLE_ID_BYTES + 1] != 0;
		m_pPanelScratch[i] = item;
	}
	// Read the post-panel groups.
	SIREditorSessionStableKey *tailArrays[2] = { m_pRecentScratch, m_pRecoveryReferenceScratch };
	const uint32_t tailCounts[2] = { counts[5], counts[6] };
	for ( uint32_t g = 0; g < 2; ++g ) {
		for ( uint32_t i = 0; i < tailCounts[g]; ++i, pos += SIR_EDITOR_SESSION_KEY_BYTES ) {
			SIREditorSessionStableKey item{};
			if ( !getText( item.szKey, sizeof( item.szKey ), p + pos, SIR_EDITOR_SESSION_KEY_BYTES, false ) ) {
				return SIREditorPersistenceResult::CorruptData;
			}
			tailArrays[g][i] = item;
		}
	}
	if ( !bApply ) {
		return SIREditorPersistenceResult::Ok;
	}
	if ( settings == nullptr ) {
		return SIREditorPersistenceResult::InvalidArgument;
	}
	if ( settings->nProjectFingerprint != m_nProjectFingerprint ) {
		return SIREditorPersistenceResult::ForeignProject;
	}
	if ( counts[0] > settings->nBindingCapacity || counts[1] > settings->nWorkspaceCapacity || counts[2] > settings->nOpenDocumentCapacity ||
		 counts[3] > settings->nSelectionCapacity || counts[4] > settings->nPanelCapacity || counts[5] > settings->nRecentCapacity ||
		 counts[6] > settings->nRecoveryReferenceCapacity || !validArray( settings->pBindings, counts[0] ) || !validArray( settings->pWorkspaces, counts[1] ) ||
		 !validArray( settings->pOpenDocuments, counts[2] ) || !validArray( settings->pSelection, counts[3] ) || !validArray( settings->pPanels, counts[4] ) ||
		 !validArray( settings->pRecent, counts[5] ) || !validArray( settings->pRecoveryReferences, counts[6] ) ) {
		return SIREditorPersistenceResult::CapacityExceeded;
	}
	if ( counts[0] ) {
		memmove( settings->pBindings, m_pBindingScratch, counts[0] * sizeof( *settings->pBindings ) );
	}
	if ( counts[1] ) {
		memmove( settings->pWorkspaces, m_pWorkspaceScratch, counts[1] * sizeof( *settings->pWorkspaces ) );
	}
	if ( counts[2] ) {
		memmove( settings->pOpenDocuments, m_pOpenDocumentScratch, counts[2] * sizeof( *settings->pOpenDocuments ) );
	}
	if ( counts[3] ) {
		memmove( settings->pSelection, m_pSelectionScratch, counts[3] * sizeof( *settings->pSelection ) );
	}
	if ( counts[4] ) {
		memmove( settings->pPanels, m_pPanelScratch, counts[4] * sizeof( *settings->pPanels ) );
	}
	if ( counts[5] ) {
		memmove( settings->pRecent, m_pRecentScratch, counts[5] * sizeof( *settings->pRecent ) );
	}
	if ( counts[6] ) {
		memmove( settings->pRecoveryReferences, m_pRecoveryReferenceScratch, counts[6] * sizeof( *settings->pRecoveryReferences ) );
	}
	settings->nBindingCount = counts[0];
	settings->nWorkspaceCount = counts[1];
	settings->nOpenDocumentCount = counts[2];
	settings->nSelectionCount = counts[3];
	settings->nPanelCount = counts[4];
	settings->nRecentCount = counts[5];
	settings->nRecoveryReferenceCount = counts[6];
	return SIREditorPersistenceResult::Ok;
}

SIREditorPersistenceResult SIREditorSessionStore::encode( const SIREditorSessionSettings& s, uint32_t *pBytes ) noexcept
{
	if ( pBytes == nullptr ) {
		return SIREditorPersistenceResult::InvalidArgument;
	}
	if ( s.nProjectFingerprint != m_nProjectFingerprint ) {
		return SIREditorPersistenceResult::ForeignProject;
	}
	if ( s.nBindingCount > s.nBindingCapacity || s.nWorkspaceCount > s.nWorkspaceCapacity || s.nOpenDocumentCount > s.nOpenDocumentCapacity ||
		 s.nSelectionCount > s.nSelectionCapacity || s.nPanelCount > s.nPanelCapacity || s.nRecentCount > s.nRecentCapacity ||
		 s.nRecoveryReferenceCount > s.nRecoveryReferenceCapacity || !validArray( s.pBindings, s.nBindingCount ) ||
		 !validArray( s.pWorkspaces, s.nWorkspaceCount ) || !validArray( s.pOpenDocuments, s.nOpenDocumentCount ) ||
		 !validArray( s.pSelection, s.nSelectionCount ) || !validArray( s.pPanels, s.nPanelCount ) || !validArray( s.pRecent, s.nRecentCount ) ||
		 !validArray( s.pRecoveryReferences, s.nRecoveryReferenceCount ) ) {
		return SIREditorPersistenceResult::InvalidArgument;
	}
	const uint64_t keyCount =
		static_cast<uint64_t>( s.nWorkspaceCount ) + s.nOpenDocumentCount + s.nSelectionCount + s.nRecentCount + s.nRecoveryReferenceCount;
	const uint64_t payload64 = static_cast<uint64_t>( s.nBindingCount ) * BINDING_WIRE_BYTES + keyCount * SIR_EDITOR_SESSION_KEY_BYTES +
							   static_cast<uint64_t>( s.nPanelCount ) * PANEL_WIRE_BYTES;
	if ( payload64 + SESSION_HEADER_BYTES > m_nWriteBufferCapacity || payload64 + SESSION_HEADER_BYTES > UINT32_MAX ) {
		return SIREditorPersistenceResult::CapacityExceeded;
	}
	const uint32_t total = static_cast<uint32_t>( payload64 + SESSION_HEADER_BYTES );
	memset( m_pWriteBuffer, 0, total );
	memcpy( m_pWriteBuffer, SESSION_MAGIC, sizeof( SESSION_MAGIC ) );
	writeU32( m_pWriteBuffer + 8, SESSION_SCHEMA );
	writeU64( m_pWriteBuffer + 12, s.nProjectFingerprint );
	const uint32_t counts[7] = {
		s.nBindingCount, s.nWorkspaceCount, s.nOpenDocumentCount, s.nSelectionCount, s.nPanelCount, s.nRecentCount, s.nRecoveryReferenceCount };
	for ( uint32_t i = 0; i < 7; ++i ) {
		writeU32( m_pWriteBuffer + 20 + i * 4, counts[i] );
	}
	uint32_t pos = SESSION_HEADER_BYTES;
	for ( uint32_t i = 0; i < s.nBindingCount; ++i, pos += BINDING_WIRE_BYTES ) {
		const SIREditorSessionCommandBinding& item = s.pBindings[i];
		if ( !validText( item.szCommandKey, sizeof( item.szCommandKey ), false ) || item.nKey == 0 || item.nScope > 4 ) {
			return SIREditorPersistenceResult::InvalidArgument;
		}
		putText( m_pWriteBuffer + pos, SIR_EDITOR_SESSION_COMMAND_BYTES, item.szCommandKey, sizeof( item.szCommandKey ) );
		writeU16( m_pWriteBuffer + pos + 64, item.nKey );
		writeU16( m_pWriteBuffer + pos + 66, item.nModifiers );
		m_pWriteBuffer[pos + 68] = item.nScope;
		m_pWriteBuffer[pos + 69] = item.bRepeatable ? 1 : 0;
	}
	const SIREditorSessionStableKey *keyArrays[5] = { s.pWorkspaces, s.pOpenDocuments, s.pSelection, s.pRecent, s.pRecoveryReferences };
	const uint32_t keyCounts[5] = { s.nWorkspaceCount, s.nOpenDocumentCount, s.nSelectionCount, s.nRecentCount, s.nRecoveryReferenceCount };
	for ( uint32_t i = 0; i < 3; ++i ) {
		for ( uint32_t j = 0; j < keyCounts[i]; ++j, pos += SIR_EDITOR_SESSION_KEY_BYTES ) {
			if ( !validText( keyArrays[i][j].szKey, sizeof( keyArrays[i][j].szKey ), false ) ||
				 !putText( m_pWriteBuffer + pos, SIR_EDITOR_SESSION_KEY_BYTES, keyArrays[i][j].szKey, sizeof( keyArrays[i][j].szKey ) ) ) {
				return SIREditorPersistenceResult::InvalidArgument;
			}
		}
	}
	for ( uint32_t i = 0; i < s.nPanelCount; ++i, pos += PANEL_WIRE_BYTES ) {
		const SIREditorSessionPanelPresentation& item = s.pPanels[i];
		if ( !validText( item.szPanelId, sizeof( item.szPanelId ), false ) || !validText( item.szSelectedTabId, sizeof( item.szSelectedTabId ), true ) ||
			 !putText( m_pWriteBuffer + pos, SIR_EDITOR_STABLE_ID_BYTES, item.szPanelId, sizeof( item.szPanelId ) ) ||
			 !putText( m_pWriteBuffer + pos + SIR_EDITOR_STABLE_ID_BYTES, SIR_EDITOR_STABLE_ID_BYTES, item.szSelectedTabId, sizeof( item.szSelectedTabId ) ) ) {
			return SIREditorPersistenceResult::InvalidArgument;
		}
		m_pWriteBuffer[pos + 2 * SIR_EDITOR_STABLE_ID_BYTES] = item.bOpen ? 1 : 0;
		m_pWriteBuffer[pos + 2 * SIR_EDITOR_STABLE_ID_BYTES + 1] = item.bCollapsed ? 1 : 0;
	}
	for ( uint32_t i = 3; i < 5; ++i ) {
		for ( uint32_t j = 0; j < keyCounts[i]; ++j, pos += SIR_EDITOR_SESSION_KEY_BYTES ) {
			if ( !validText( keyArrays[i][j].szKey, sizeof( keyArrays[i][j].szKey ), false ) ||
				 !putText( m_pWriteBuffer + pos, SIR_EDITOR_SESSION_KEY_BYTES, keyArrays[i][j].szKey, sizeof( keyArrays[i][j].szKey ) ) ) {
				return SIREditorPersistenceResult::InvalidArgument;
			}
		}
	}
	writeU32( m_pWriteBuffer + 48, checksumContinue( checksum( m_pWriteBuffer, 48 ), m_pWriteBuffer + SESSION_HEADER_BYTES, total - SESSION_HEADER_BYTES ) );
	*pBytes = total;
	return SIREditorPersistenceResult::Ok;
}

SIREditorPersistenceResult SIREditorSessionStore::makeTemporaryPath( SIRVFSPath& temporary ) const noexcept
{
	const SIRStringView view = m_Path.getView();
	constexpr uint32_t suffixBytes = static_cast<uint32_t>( sizeof( TEMP_SUFFIX ) - 1 );
	if ( !m_Path.isValid() || m_Path.isRoot() || view.getSize() + suffixBytes >= SIR_VFS_MAX_PATH_BYTES ) {
		return SIREditorPersistenceResult::InvalidArgument;
	}
	char text[SIR_VFS_MAX_PATH_BYTES]{};
	memcpy( text, view.getData(), view.getSize() );
	memcpy( text + view.getSize(), TEMP_SUFFIX, suffixBytes + 1 );
	return temporary.tryAssign( SIRStringView( text, view.getSize() + suffixBytes ) ) == SIRVFSPathResult::VfsPathOk
			   ? SIREditorPersistenceResult::Ok
			   : SIREditorPersistenceResult::InvalidArgument;
}

SIREditorPersistenceResult SIREditorSessionStore::load( SIREditorSessionSettings& settings ) noexcept
{
	if ( !m_bInitialized ) {
		return SIREditorPersistenceResult::InvalidState;
	}
	uint32_t nBytes = 0;
	const SIREditorPersistenceResult eRead = readCurrentFile( &nBytes );
	if ( eRead != SIREditorPersistenceResult::Ok ) {
		return eRead;
	}
	const SIREditorPersistenceResult eDecode = decode( m_pReadBuffer, nBytes, true, &settings );
	if ( eDecode == SIREditorPersistenceResult::Ok ) {
		m_bDirty = false;
	}
	return eDecode;
}

SIREditorPersistenceResult SIREditorSessionStore::encodeToBuffer( const SIREditorSessionSettings& settings, uint32_t *pBytes ) noexcept
{
	if ( !m_bInitialized ) {
		return SIREditorPersistenceResult::InvalidState;
	}
	return encode( settings, pBytes );
}

SIREditorPersistenceResult SIREditorSessionStore::decodeFromBuffer( const uint8_t *pBytes, uint32_t nBytes, SIREditorSessionSettings& settings ) noexcept
{
	if ( !m_bInitialized ) {
		return SIREditorPersistenceResult::InvalidState;
	}
	return decode( pBytes, nBytes, true, &settings );
}

SIREditorPersistenceResult SIREditorSessionStore::save( const SIREditorSessionSettings& settings ) noexcept
{
	if ( !m_bInitialized ) {
		return SIREditorPersistenceResult::InvalidState;
	}
	uint32_t nWriteBytes = 0;
	const SIREditorPersistenceResult eEncode = encode( settings, &nWriteBytes );
	if ( eEncode != SIREditorPersistenceResult::Ok ) {
		return eEncode;
	}
	uint32_t nExpectedBytes = 0;
	const SIREditorPersistenceResult eRead = readCurrentFile( &nExpectedBytes );
	SIRSpan<const uint8_t> expected{};
	if ( eRead == SIREditorPersistenceResult::Ok ) {
		const SIREditorPersistenceResult eValidate = decode( m_pReadBuffer, nExpectedBytes, false, nullptr );
		if ( eValidate != SIREditorPersistenceResult::Ok ) {
			return eValidate;
		}
		expected = SIRSpan<const uint8_t>( m_pReadBuffer, nExpectedBytes );
	} else if ( eRead != SIREditorPersistenceResult::NotFound ) {
		return eRead;
	}
	SIRVFSPath temporary;
	if ( makeTemporaryPath( temporary ) != SIREditorPersistenceResult::Ok ) {
		return SIREditorPersistenceResult::InvalidArgument;
	}
	const SIRVFSAtomicWriteRequest request{ m_Path, temporary, SIRSpan<const uint8_t>( m_pWriteBuffer, nWriteBytes ), expected };
	const SIRVFSResult eWrite = m_pVFS->writeAtomically( request );
	if ( eWrite == SIRVFSResult::VfsOk ) {
		m_bDirty = false;
		return SIREditorPersistenceResult::Ok;
	}
	if ( eWrite == SIRVFSResult::VfsCommittedNotDurable ) {
		m_bDirty = false;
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

void SIREditorSessionStore::markDirty( void ) noexcept
{
	if ( m_bInitialized ) {
		m_bDirty = true;
	}
}

bool SIREditorSessionStore::isDirty( void ) const noexcept
{
	return m_bInitialized && m_bDirty;
}

bool SIREditorSessionStore::isInitialized( void ) const noexcept
{
	return m_bInitialized;
}
