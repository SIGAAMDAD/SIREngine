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

#include <Core/VFS/Mounts/SIRVFSMountTable.h>
#include <Core/Platform/Shared/Threading/SIRScopedLock.h>

#include <string.h>

SIRVFSMountTable::SIRVFSMountTable( void ) noexcept
	: m_szMounts( nullptr ),
	  m_pLeases( nullptr ),
	  m_nMountCapacity( 0 ),
	  m_nLeaseCapacity( 0 ),
	  m_nRevision( 1 ),
	  m_nSequence( 0 ),
	  m_nNextToken( 1 )
{
}

SIRVFSResult SIRVFSMountTable::initialize( SIRSpan<SIRVFSMountSlot> mounts, SIRSpan<SIRVFSLeaseSlot> leases, bool bEditor ) noexcept
{
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	if ( m_pLeases != nullptr ) {
		return SIRVFSResult::VfsBusy;
	}
	if ( mounts.empty() || !mounts.data() || mounts.size() > UINT32_MAX || leases.empty() || !leases.data() || leases.size() > UINT32_MAX ) {
		return SIRVFSResult::VfsInvalidArgument;
	}
	for ( SIRVFSLeaseSlot& slot : leases ) {
		slot = {};
	}
	for ( SIRVFSMountSlot& rSlot : mounts ) {
		rSlot = {};
	}
	m_szMounts = mounts.data();
	m_nMountCapacity = static_cast<uint32_t>( mounts.size() );
	m_pLeases = leases.data();
	m_nLeaseCapacity = static_cast<uint32_t>( leases.size() );
	m_bEditor = bEditor;
	return SIRVFSResult::VfsOk;
}

SIRVFSMountTable::~SIRVFSMountTable( void ) noexcept
{
}

uint64_t SIRVFSMountTable::getRevision( void ) const noexcept
{
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	return m_nRevision;
}

SIRVFSResult SIRVFSMountTable::mount( const SIRVFSMountDescriptor& descriptor, SIRVFSMountHandle *pHandle ) noexcept
{
	if ( pHandle == nullptr || descriptor.nSourceId == 0 || descriptor.nAllowedOps == 0 ||
		 ( descriptor.nAllowedOps & ~( static_cast<uint32_t>( SIRVFSAccess::VfsAccessRead ) | static_cast<uint32_t>( SIRVFSAccess::VfsAccessWrite ) |
										static_cast<uint32_t>( SIRVFSAccess::VfsAccessEnumerate ) ) ) != 0 ||
		 descriptor.eKind > SIRVFSBackendKind::VfsBackendGenerated ) {
		return SIRVFSResult::VfsInvalidArgument;
	}
	SIRVFSPath path;
	if ( path.tryAssignRoot( descriptor.Name.getView() ) != SIRVFSPathResult::Ok ) {
		return SIRVFSResult::VfsInvalidArgument;
	}
	const SIRStringView name = path.getNamespace();
	const bool bWritable = sirVFSWritableNamespace( name, m_bEditor );
	if ( ( descriptor.nAllowedOps & static_cast<uint32_t>( SIRVFSAccess::VfsAccessWrite ) ) != 0 &&
		 ( !bWritable || descriptor.eKind != SIRVFSBackendKind::VfsBackendDirectory ) ) {
		return SIRVFSResult::VfsForbidden;
	}
	if ( !descriptor.bTrusted && !name.equals( "mods" ) ) {
		return SIRVFSResult::VfsForbidden;
	}
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	if ( m_pLeases == nullptr ) {
		return SIRVFSResult::VfsStopped;
	}
	if ( m_nSequence == UINT64_MAX || m_nRevision == UINT64_MAX ) {
		return SIRVFSResult::VfsNoCapacity;
	}
	for ( uint32_t i = 0; i < m_nMountCapacity; ++i ) {
		SIRVFSMountSlot& slot = m_szMounts[i];
		if ( slot.bActive || slot.bRetired || slot.nGeneration == UINT32_MAX ) {
			continue;
		}
		slot.descriptor = descriptor;
		static_cast<void>( slot.descriptor.Name.tryAssign( name ) );
		slot.nGeneration++;
		slot.nSequence = ++m_nSequence;
		slot.nPins = 0;
		slot.bActive = true;
		++m_nRevision;
		*pHandle = { i + 1, slot.nGeneration };
		return SIRVFSResult::VfsOk;
	}
	return SIRVFSResult::VfsNoCapacity;
}

void SIRVFSMountTable::retireSlot( uint32_t nIndex ) noexcept
{
	SIRVFSMountSlot& slot = m_szMounts[nIndex];
	if ( slot.nPins == 0 ) {
		slot.bRetired = false;
		slot.descriptor = {};
	}
}

SIRVFSResult SIRVFSMountTable::unmount( SIRVFSMountHandle handle ) noexcept
{
	if ( handle.nSlot == 0 || handle.nSlot > m_nMountCapacity ) {
		return SIRVFSResult::VfsStaleHandle;
	}
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	SIRVFSMountSlot& slot = m_szMounts[handle.nSlot - 1];
	if ( !slot.bActive || slot.nGeneration != handle.nGeneration ) {
		return SIRVFSResult::VfsStaleHandle;
	}
	if ( m_nRevision == UINT64_MAX ) {
		return SIRVFSResult::VfsNoCapacity;
	}
	slot.bActive = false;
	slot.bRetired = true;
	++m_nRevision;
	retireSlot( handle.nSlot - 1 );
	return SIRVFSResult::VfsOk;
}

uint32_t SIRVFSMountTable::findFreeLease( void ) const noexcept
{
	for ( uint32_t i = 0; i < m_nLeaseCapacity; ++i ) {
		if ( !m_pLeases[i].bActive ) {
			return i;
		}
	}
	return m_nLeaseCapacity;
}

SIRVFSResult SIRVFSMountTable::acquireCandidates( const SIRVFSPath& path, uint32_t nOperation, SIRVFSCandidateList *pCandidates ) noexcept
{
	if ( pCandidates == nullptr || !path.isValid() || ( nOperation == 0 || ( nOperation & ~7u ) != 0 ) ) {
		return SIRVFSResult::VfsInvalidArgument;
	}
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	pCandidates->nCount = 0;
	if ( !m_pLeases ) {
		return SIRVFSResult::VfsStopped;
	}
	if ( pCandidates->Order.size() < m_nMountCapacity || pCandidates->szCandidates.size() < m_nMountCapacity || !pCandidates->Order.data() ||
		 !pCandidates->szCandidates.data() ) {
		return SIRVFSResult::VfsNoCapacity;
	}
	uint32_t *szOrder = pCandidates->Order.data();
	uint32_t nMatches = 0;
	for ( uint32_t i = 0; i < m_nMountCapacity; ++i ) {
		const SIRVFSMountSlot& slot = m_szMounts[i];
		if ( !slot.bActive || ( slot.descriptor.nAllowedOps & nOperation ) != nOperation || !slot.descriptor.Name.getView().equals( path.getNamespace() ) ) {
			continue;
		}
		uint32_t j = nMatches;
		while ( j != 0 ) {
			const SIRVFSMountSlot& prior = m_szMounts[szOrder[j - 1]];
			if ( prior.descriptor.iPriority > slot.descriptor.iPriority ||
				 ( prior.descriptor.iPriority == slot.descriptor.iPriority && prior.nSequence < slot.nSequence ) ) {
				break;
			}
			szOrder[j] = szOrder[j - 1];
			--j;
		}
		szOrder[j] = i;
		++nMatches;
	}
	if ( nMatches == 0 ) {
		return SIRVFSResult::VfsNotFound;
	}
	uint32_t nFree = 0;
	for ( uint32_t i = 0; i < m_nLeaseCapacity; ++i ) {
		nFree += !m_pLeases[i].bActive;
	}
	if ( nMatches > nFree || m_nNextToken > UINT64_MAX - nMatches ) {
		return SIRVFSResult::VfsNoCapacity;
	}
	pCandidates->nRevision = m_nRevision;
	pCandidates->nCount = nMatches;
	for ( uint32_t i = 0; i < nMatches; ++i ) {
		const uint32_t nIndex = szOrder[i];
		SIRVFSMountSlot& slot = m_szMounts[nIndex];
		const uint32_t nLease = findFreeLease();
		SIRVFSLeaseSlot& lease = m_pLeases[nLease];
		lease.nToken = m_nNextToken++;
		lease.nMountSlot = nIndex;
		lease.bActive = true;
		++slot.nPins;
		pCandidates->szCandidates[i].descriptor = slot.descriptor;
		pCandidates->szCandidates[i].lease = { nIndex + 1, slot.nGeneration, lease.nToken };
	}
	return SIRVFSResult::VfsOk;
}

SIRVFSResult SIRVFSMountTable::acquireWriteTarget( const SIRVFSPath& path, SIRVFSMountHandle handle, SIRVFSMountCandidate *pCandidate ) noexcept
{
	return acquireMount( path, handle, static_cast<uint32_t>( SIRVFSAccess::VfsAccessWrite ), pCandidate );
}

SIRVFSResult SIRVFSMountTable::acquireMount( const SIRVFSPath& path, SIRVFSMountHandle handle, uint32_t nOperation, SIRVFSMountCandidate *pCandidate ) noexcept
{
	if ( pCandidate == nullptr || !path.isValid() || nOperation == 0 || ( nOperation & ~7u ) || handle.nSlot == 0 || handle.nSlot > m_nMountCapacity ) {
		return SIRVFSResult::VfsInvalidArgument;
	}
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	SIRVFSMountSlot& slot = m_szMounts[handle.nSlot - 1];
	if ( !slot.bActive || slot.nGeneration != handle.nGeneration ) {
		return SIRVFSResult::VfsStaleHandle;
	}
	if ( !slot.descriptor.Name.getView().equals( path.getNamespace() ) || ( slot.descriptor.nAllowedOps & nOperation ) != nOperation ) {
		return SIRVFSResult::VfsForbidden;
	}
	if ( m_nNextToken == UINT64_MAX ) {
		return SIRVFSResult::VfsNoCapacity;
	}
	const uint32_t nLease = findFreeLease();
	if ( nLease == m_nLeaseCapacity ) {
		return SIRVFSResult::VfsNoCapacity;
	}
	SIRVFSLeaseSlot& lease = m_pLeases[nLease];
	lease.nToken = m_nNextToken++;
	lease.nMountSlot = handle.nSlot - 1;
	lease.bActive = true;
	++slot.nPins;
	*pCandidate = { slot.descriptor, { handle.nSlot, handle.nGeneration, lease.nToken } };
	return SIRVFSResult::VfsOk;
}

SIRVFSResult SIRVFSMountTable::retain( SIRVFSMountLease lease, SIRVFSMountCandidate *pCandidate ) noexcept
{
	if ( pCandidate == nullptr || lease.nSlot == 0 || lease.nSlot > m_nMountCapacity || lease.nToken == 0 ) {
		return SIRVFSResult::VfsInvalidArgument;
	}
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	SIRVFSMountSlot& slot = m_szMounts[lease.nSlot - 1];
	if ( slot.nGeneration != lease.nGeneration || slot.nPins == 0 ) {
		return SIRVFSResult::VfsStaleHandle;
	}
	bool bFound = false;
	for ( uint32_t i = 0; i < m_nLeaseCapacity; ++i ) {
		const SIRVFSLeaseSlot& ticket = m_pLeases[i];
		if ( ticket.bActive && ticket.nMountSlot == lease.nSlot - 1 && ticket.nToken == lease.nToken ) {
			bFound = true;
			break;
		}
	}
	if ( !bFound ) {
		return SIRVFSResult::VfsStaleHandle;
	}
	if ( m_nNextToken == UINT64_MAX ) {
		return SIRVFSResult::VfsNoCapacity;
	}
	const uint32_t nLease = findFreeLease();
	if ( nLease == m_nLeaseCapacity ) {
		return SIRVFSResult::VfsNoCapacity;
	}
	SIRVFSLeaseSlot& retained = m_pLeases[nLease];
	retained.nToken = m_nNextToken++;
	retained.nMountSlot = lease.nSlot - 1;
	retained.bActive = true;
	++slot.nPins;
	*pCandidate = { slot.descriptor, { lease.nSlot, lease.nGeneration, retained.nToken } };
	return SIRVFSResult::VfsOk;
}

SIRVFSResult SIRVFSMountTable::release( SIRVFSMountLease lease ) noexcept
{
	if ( lease.nSlot == 0 || lease.nSlot > m_nMountCapacity || lease.nToken == 0 ) {
		return SIRVFSResult::VfsStaleHandle;
	}
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	SIRVFSMountSlot& slot = m_szMounts[lease.nSlot - 1];
	if ( slot.nGeneration != lease.nGeneration || slot.nPins == 0 ) {
		return SIRVFSResult::VfsStaleHandle;
	}
	for ( uint32_t i = 0; i < m_nLeaseCapacity; ++i ) {
		SIRVFSLeaseSlot& record = m_pLeases[i];
		if ( record.bActive && record.nToken == lease.nToken && record.nMountSlot == lease.nSlot - 1 ) {
			record.bActive = false;
			--slot.nPins;
			if ( slot.bRetired ) {
				retireSlot( lease.nSlot - 1 );
			}
			return SIRVFSResult::VfsOk;
		}
	}
	return SIRVFSResult::VfsStaleHandle;
}
