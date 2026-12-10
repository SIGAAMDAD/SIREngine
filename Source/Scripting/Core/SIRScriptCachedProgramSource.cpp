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

#include <Scripting/Core/SIRScriptCachedProgramSource.h>
#include <string.h>

SIRScriptCachedProgramSource::SIRScriptCachedProgramSource( void ) noexcept
	: m_pCache( nullptr ),
	  m_Allocator{},
	  m_OwnerThread( SIRThread::currentThreadId() ),
	  m_nMaximumResidentBytes( 0 ),
	  m_nResidentBytes( 0 ),
	  m_nPeakResidentBytes( 0 ),
	  m_szEntries{},
	  m_szLeases{},
	  m_bInAllocator( false )
{
}

SIRScriptCachedProgramSource::~SIRScriptCachedProgramSource( void ) noexcept
{
	static_cast<void>( shutdown() );
}

bool SIRScriptCachedProgramSource::isOwnerThread( void ) const noexcept
{
	return SIRThread::isCurrentThread( m_OwnerThread );
}

uint32_t SIRScriptCachedProgramSource::nextGeneration( uint32_t nGeneration ) noexcept
{
	++nGeneration;
	return nGeneration == 0 ? 1 : nGeneration;
}

bool SIRScriptCachedProgramSource::validDescriptor( const SIRScriptCachedArtifact& descriptor ) noexcept
{
	const SIRScriptCodeArtifact& a = descriptor.artifact;
	if ( a.nBackendId == 0 || a.nProgramId == 0 || a.nRevision == 0 || a.nFormatId == 0 || a.nSchemaFingerprint == 0 || a.nTargetId == 0 ||
		 a.nBuildFingerprint == 0 || descriptor.nBytes == 0 || descriptor.nBytes > UINT32_MAX || descriptor.nAlignment == 0 || descriptor.nAlignment > 4096 ||
		 ( descriptor.nAlignment & ( descriptor.nAlignment - 1 ) ) != 0 ) {
		return false;
	}
	uint8_t nDigest = 0;
	for ( uint32_t iByte = 0; iByte < 32; ++iByte ) {
		nDigest |= descriptor.key.szDigest[iByte];
	}
	return nDigest != 0;
}

bool SIRScriptCachedProgramSource::sameDescriptor( const SIRScriptCachedArtifact& a, const SIRScriptCachedArtifact& b ) noexcept
{
	return a.artifact.nBackendId == b.artifact.nBackendId && a.artifact.nProgramId == b.artifact.nProgramId && a.artifact.nRevision == b.artifact.nRevision &&
		   a.artifact.nFormatId == b.artifact.nFormatId && a.artifact.nSchemaFingerprint == b.artifact.nSchemaFingerprint &&
		   a.artifact.nTargetId == b.artifact.nTargetId && a.artifact.nBuildFingerprint == b.artifact.nBuildFingerprint && a.nBytes == b.nBytes &&
		   a.nAlignment == b.nAlignment && memcmp( a.key.szDigest, b.key.szDigest, 32 ) == 0 && memcmp( a.szPayloadDigest, b.szPayloadDigest, 32 ) == 0;
}

SIRScriptResult SIRScriptCachedProgramSource::configure(
	SIRScriptArtifactCache *pCache,
	const SIRScriptPayloadAllocatorAPI& allocator,
	uint64_t nMaximumResidentBytes
) noexcept
{
	if ( !isOwnerThread() || m_bInAllocator ) {
		return SIRScriptResult::ScriptBusy;
	}
	if ( m_pCache != nullptr ) {
		return SIRScriptResult::ScriptWrongState;
	}
	if ( pCache == nullptr || allocator.nABIRevision != SIR_SCRIPT_PAYLOAD_ALLOCATOR_ABI_REVISION || allocator.pAllocate == nullptr ||
		 allocator.pRelease == nullptr || allocator.nMaximumBytes == 0 || allocator.nMaximumAlignment == 0 ||
		 ( allocator.nMaximumAlignment & ( allocator.nMaximumAlignment - 1 ) ) != 0 || nMaximumResidentBytes == 0 ) {
		return SIRScriptResult::ScriptInvalidArgument;
	}
	m_pCache = pCache;
	m_Allocator = allocator;
	m_nMaximumResidentBytes = nMaximumResidentBytes;
	return SIRScriptResult::ScriptOk;
}

SIRScriptResult SIRScriptCachedProgramSource::registerArtifact( const SIRScriptCachedArtifact& descriptor, SIRScriptCachedEntryHandle *pHandle ) noexcept
{
	if ( !isOwnerThread() || m_bInAllocator ) {
		return SIRScriptResult::ScriptBusy;
	}
	if ( m_pCache == nullptr ) {
		return SIRScriptResult::ScriptWrongState;
	}
	if ( pHandle == nullptr || !validDescriptor( descriptor ) ) {
		return SIRScriptResult::ScriptInvalidArgument;
	}
	if ( descriptor.nBytes > m_Allocator.nMaximumBytes || descriptor.nAlignment > m_Allocator.nMaximumAlignment ||
		 descriptor.nBytes > m_nMaximumResidentBytes ) {
		return SIRScriptResult::ScriptCapacityExceeded;
	}

	int32_t iFree = -1;
	for ( uint32_t iEntry = 0; iEntry < MAX_ENTRIES; ++iEntry ) {
		const SIRScriptCachedSourceEntry& entry = m_szEntries[iEntry];
		if ( !entry.bOccupied && iFree < 0 ) {
			iFree = static_cast<int32_t>( iEntry );
		}
		if ( entry.bOccupied && entry.descriptor.artifact.nBackendId == descriptor.artifact.nBackendId &&
			 entry.descriptor.artifact.nProgramId == descriptor.artifact.nProgramId && entry.descriptor.artifact.nRevision == descriptor.artifact.nRevision ) {
			return sameDescriptor( entry.descriptor, descriptor ) ? SIRScriptResult::ScriptDuplicate : SIRScriptResult::ScriptTypeMismatch;
		}
	}
	if ( iFree < 0 ) {
		return SIRScriptResult::ScriptCapacityExceeded;
	}

	SIRScriptCachedSourceEntry& entry = m_szEntries[iFree];
	entry.descriptor = descriptor;
	entry.nGeneration = nextGeneration( entry.nGeneration );
	entry.nPins = 0;
	entry.allocation = {};
	entry.bOccupied = true;
	*pHandle = { static_cast<uint32_t>( iFree ) + 1, entry.nGeneration };
	return SIRScriptResult::ScriptOk;
}

SIRScriptResult SIRScriptCachedProgramSource::unregisterArtifact( SIRScriptCachedEntryHandle handle ) noexcept
{
	if ( !isOwnerThread() || m_bInAllocator ) {
		return SIRScriptResult::ScriptBusy;
	}
	if ( handle.nSlot == 0 || handle.nSlot > MAX_ENTRIES ) {
		return SIRScriptResult::ScriptInvalidHandle;
	}
	SIRScriptCachedSourceEntry& entry = m_szEntries[handle.nSlot - 1];
	if ( !entry.bOccupied || entry.nGeneration != handle.nGeneration ) {
		return SIRScriptResult::ScriptInvalidHandle;
	}
	if ( entry.nPins != 0 ) {
		return SIRScriptResult::ScriptBusy;
	}
	releaseEntry( handle.nSlot - 1 );
	entry.bOccupied = false;
	entry.nGeneration = nextGeneration( entry.nGeneration );
	entry.descriptor = {};
	return SIRScriptResult::ScriptOk;
}

void SIRScriptCachedProgramSource::releaseEntry( uint32_t iEntry ) noexcept
{
	SIRScriptCachedSourceEntry& entry = m_szEntries[iEntry];
	if ( entry.nPins != 0 || entry.allocation.nToken == 0 ) {
		return;
	}
	const SIRScriptPayloadAllocation allocation = entry.allocation;
	entry.allocation = {};
	m_nResidentBytes -= entry.descriptor.nBytes;
	m_bInAllocator = true;
	m_Allocator.pRelease( m_Allocator.pUser, allocation );
	m_bInAllocator = false;
}

SIRScriptResult SIRScriptCachedProgramSource::acquire(
	uint64_t nBackendId,
	uint64_t nProgramId,
	uint64_t nRevision,
	SIRScriptProgramView *pView,
	uint64_t *pToken
) noexcept
{
	if ( !isOwnerThread() || m_bInAllocator ) {
		return SIRScriptResult::ScriptBusy;
	}
	if ( m_pCache == nullptr ) {
		return SIRScriptResult::ScriptWrongState;
	}
	if ( pView == nullptr || pToken == nullptr || nBackendId == 0 || nProgramId == 0 || nRevision == 0 ) {
		return SIRScriptResult::ScriptInvalidArgument;
	}
	int32_t iEntry = -1;
	for ( uint32_t i = 0; i < MAX_ENTRIES; ++i ) {
		const SIRScriptCachedSourceEntry& entry = m_szEntries[i];
		if ( entry.bOccupied && entry.descriptor.artifact.nBackendId == nBackendId && entry.descriptor.artifact.nProgramId == nProgramId &&
			 entry.descriptor.artifact.nRevision == nRevision ) {
			iEntry = static_cast<int32_t>( i );
			break;
		}
	}
	if ( iEntry < 0 ) {
		return SIRScriptResult::ScriptNotFound;
	}
	int32_t iLease = -1;
	for ( uint32_t i = 0; i < MAX_LEASES; ++i ) {
		if ( !m_szLeases[i].bOccupied ) {
			iLease = static_cast<int32_t>( i );
			break;
		}
	}
	if ( iLease < 0 ) {
		return SIRScriptResult::ScriptCapacityExceeded;
	}

	SIRScriptCachedSourceEntry& entry = m_szEntries[iEntry];
	if ( entry.allocation.nToken == 0 ) {
		if ( entry.descriptor.nBytes > m_nMaximumResidentBytes - m_nResidentBytes ) {
			return SIRScriptResult::ScriptCapacityExceeded;
		}
		SIRScriptPayloadAllocation allocation{};
		m_bInAllocator = true;
		const SIRScriptResult eAllocated =
			m_Allocator.pAllocate( m_Allocator.pUser, static_cast<uint32_t>( entry.descriptor.nBytes ), entry.descriptor.nAlignment, &allocation );
		m_bInAllocator = false;
		if ( eAllocated != SIRScriptResult::ScriptOk ) {
			// Allocators must return no owned allocation on failure.
			return eAllocated;
		}
		if ( allocation.pData == nullptr || allocation.nToken == 0 ||
			 ( reinterpret_cast<uintptr_t>( allocation.pData ) & ( entry.descriptor.nAlignment - 1 ) ) != 0 ) {
			if ( allocation.pData != nullptr && allocation.nToken != 0 ) {
				m_bInAllocator = true;
				m_Allocator.pRelease( m_Allocator.pUser, allocation );
				m_bInAllocator = false;
			}
			return SIRScriptResult::ScriptBackendFailure;
		}
		const SIRScriptResult eFetch = m_pCache->fetch( entry.descriptor, allocation.pData, entry.descriptor.nBytes );
		if ( eFetch != SIRScriptResult::ScriptOk ) {
			m_bInAllocator = true;
			m_Allocator.pRelease( m_Allocator.pUser, allocation );
			m_bInAllocator = false;
			return eFetch;
		}
		entry.allocation = allocation;
		m_nResidentBytes += entry.descriptor.nBytes;
		if ( m_nResidentBytes > m_nPeakResidentBytes ) {
			m_nPeakResidentBytes = m_nResidentBytes;
		}
	}

	SIRScriptCachedSourceLease& lease = m_szLeases[iLease];
	lease.nGeneration = nextGeneration( lease.nGeneration );
	lease.iEntry = static_cast<uint32_t>( iEntry );
	lease.bOccupied = true;
	++entry.nPins;
	*pView = { nProgramId, nRevision, entry.descriptor.artifact.nFormatId, entry.allocation.pData, entry.descriptor.nBytes, entry.descriptor.nAlignment };
	*pToken = ( static_cast<uint64_t>( lease.nGeneration ) << 32 ) | static_cast<uint32_t>( iLease + 1 );
	return SIRScriptResult::ScriptOk;
}

void SIRScriptCachedProgramSource::release( uint64_t nToken ) noexcept
{
	if ( !isOwnerThread() || m_bInAllocator ) {
		return;
	}
	const uint32_t nSlot = static_cast<uint32_t>( nToken );
	const uint32_t nGeneration = static_cast<uint32_t>( nToken >> 32 );
	if ( nSlot == 0 || nSlot > MAX_LEASES || nGeneration == 0 ) {
		return;
	}
	SIRScriptCachedSourceLease& lease = m_szLeases[nSlot - 1];
	if ( !lease.bOccupied || lease.nGeneration != nGeneration ) {
		return;
	}
	lease.bOccupied = false;
	SIRScriptCachedSourceEntry& entry = m_szEntries[lease.iEntry];
	if ( entry.nPins == 0 ) {
		return;
	}
	--entry.nPins;
	if ( entry.nPins == 0 ) {
		releaseEntry( lease.iEntry );
	}
}

SIRScriptResult SIRScriptCachedProgramSource::acquireThunk(
	void *pUser,
	uint64_t nBackendId,
	uint64_t nProgramId,
	uint64_t nRevision,
	SIRScriptProgramView *pView,
	uint64_t *pToken
) noexcept
{
	if ( pUser == nullptr ) {
		return SIRScriptResult::ScriptInvalidArgument;
	}
	return static_cast<SIRScriptCachedProgramSource *>( pUser )->acquire( nBackendId, nProgramId, nRevision, pView, pToken );
}

void SIRScriptCachedProgramSource::releaseThunk( void *pUser, uint64_t nToken ) noexcept
{
	if ( pUser != nullptr ) {
		static_cast<SIRScriptCachedProgramSource *>( pUser )->release( nToken );
	}
}

SIRScriptProgramSourceAPI SIRScriptCachedProgramSource::makeProgramSourceAPI( void ) noexcept
{
	return { SIR_SCRIPT_PROGRAM_SOURCE_ABI_REVISION, this, acquireThunk, releaseThunk };
}

SIRScriptResult SIRScriptCachedProgramSource::shutdown( void ) noexcept
{
	if ( !isOwnerThread() || m_bInAllocator ) {
		return SIRScriptResult::ScriptBusy;
	}
	for ( uint32_t iLease = 0; iLease < MAX_LEASES; ++iLease ) {
		if ( m_szLeases[iLease].bOccupied ) {
			return SIRScriptResult::ScriptBusy;
		}
	}
	for ( uint32_t iEntry = 0; iEntry < MAX_ENTRIES; ++iEntry ) {
		SIRScriptCachedSourceEntry& entry = m_szEntries[iEntry];
		if ( entry.allocation.nToken != 0 ) {
			releaseEntry( iEntry );
		}
		entry.bOccupied = false;
		entry.descriptor = {};
		entry.nGeneration = nextGeneration( entry.nGeneration );
	}
	m_pCache = nullptr;
	m_Allocator = {};
	m_nMaximumResidentBytes = 0;
	return SIRScriptResult::ScriptOk;
}

SIRScriptCachedSourceStats SIRScriptCachedProgramSource::stats( void ) const noexcept
{
	SIRScriptCachedSourceStats result{};
	if ( !isOwnerThread() || m_bInAllocator ) {
		return result;
	}
	result.nResidentBytes = m_nResidentBytes;
	result.nPeakResidentBytes = m_nPeakResidentBytes;
	for ( uint32_t iEntry = 0; iEntry < MAX_ENTRIES; ++iEntry ) {
		const SIRScriptCachedSourceEntry& entry = m_szEntries[iEntry];
		if ( entry.bOccupied ) {
			++result.nRegisteredArtifacts;
			if ( entry.allocation.nToken != 0 ) {
				++result.nResidentArtifacts;
			}
		}
		result.nActiveLeases += entry.nPins;
	}
	return result;
}
