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

#include <Streaming/Pack/SIRPackMountService.h>

#include <string.h>

struct SIRPackMountService::SIRMountRecord
{
	SIRPack *pPackage;
	SIRVFSMountHandle handle;
	uint32_t nLeases;
	bool bMounted;
};

SIRPackSourceLease::SIRPackSourceLease( void ) noexcept
	: m_pOwner( nullptr ),
	  m_pPack( nullptr ),
	  m_Lease{},
	  m_NameSpace{},
	  m_Source{},
	  m_bHasChunk( false )
{
}

SIRPackSourceLease::~SIRPackSourceLease( void ) noexcept
{
	reset();
}

SIRPackSourceLease::SIRPackSourceLease( SIRPackSourceLease&& other ) noexcept
	: m_pOwner( other.m_pOwner ),
	  m_pPack( other.m_pPack ),
	  m_Lease( other.m_Lease ),
	  m_Source( other.m_Source ),
	  m_bHasChunk( other.m_bHasChunk )
{
	other.m_pOwner = nullptr;
	other.m_pPack = nullptr;
	other.m_Lease = {};
	other.m_NameSpace = {};
	other.m_bHasChunk = false;
}

SIRPackSourceLease& SIRPackSourceLease::operator=( SIRPackSourceLease&& other ) noexcept
{
	if ( this != &other ) {
		reset();
		m_pOwner = other.m_pOwner;
		m_pPack = other.m_pPack;
		m_Lease = other.m_Lease;
		m_NameSpace = other.m_NameSpace;
		m_Source = other.m_Source;
		m_bHasChunk = other.m_bHasChunk;
		other.m_pOwner = nullptr;
		other.m_pPack = nullptr;
		other.m_Lease = {};
		other.m_NameSpace = {};
		other.m_bHasChunk = false;
	}
	return *this;
}

bool SIRPackSourceLease::isValid( void ) const noexcept
{
	return m_pOwner != nullptr && m_pPack != nullptr && m_Lease.nToken != 0;
}

bool SIRPackSourceLease::hasChunk( void ) const noexcept
{
	return isValid() && m_bHasChunk;
}

const SIRPack *SIRPackSourceLease::getPack( void ) const noexcept
{
	return isValid() ? m_pPack : nullptr;
}

const SIRPackChunkSource& SIRPackSourceLease::getSource( void ) const noexcept
{
	return m_Source;
}

void SIRPackSourceLease::reset( void ) noexcept
{
	if ( m_pOwner != nullptr )
		m_pOwner->releaseLease( *this );
	m_pOwner = nullptr;
	m_pPack = nullptr;
	m_Lease = {};
	m_Source = {};
	m_NameSpace = {};
	m_bHasChunk = false;
}

SIRPackMountService::SIRPackMountService( void ) noexcept
	: m_pVfs( nullptr ),
	  m_pCodecRegistry( nullptr ),
	  m_pRecords( nullptr ),
	  m_nCapacity( 0 ),
	  m_bInitialized( false )
{
}

SIRPackMountService::~SIRPackMountService( void ) noexcept
{
	shutdown();
}

uint64_t SIRPackMountService::requiredBytes( uint32_t nPackageCapacity ) noexcept
{
	return static_cast<uint64_t>( nPackageCapacity ) * sizeof( SIRMountRecord );
}

SIRPackRuntimeResult SIRPackMountService::initialize( const SIRPackMountConfig& config ) noexcept
{
	if ( m_bInitialized )
		return SIRPackRuntimeResult::Busy;
	if ( config.pVfs == nullptr || config.pPackageStorage == nullptr || config.pCodecRegistry == nullptr || config.pRecordStorage == nullptr ||
		 config.nPackageCapacity == 0 || config.nRecordStorageBytes < requiredBytes( config.nPackageCapacity ) )
		return SIRPackRuntimeResult::InvalidArgument;
	m_pVfs = config.pVfs;
	m_pCodecRegistry = config.pCodecRegistry;
	m_pRecords = static_cast<SIRMountRecord *>( config.pRecordStorage );
	for ( uint32_t i = 0; i < config.nPackageCapacity; ++i )
		m_pRecords[i] = {};
	m_nCapacity = config.nPackageCapacity;
	m_bInitialized = true;
	return SIRPackRuntimeResult::Ok;
}

SIRPackRuntimeResult SIRPackMountService::mount( const SIRPackMountDesc& desc, SIRVFSMountHandle *pHandle ) noexcept
{
	if ( !m_bInitialized || pHandle == nullptr || desc.pPackage == nullptr )
		return SIRPackRuntimeResult::InvalidArgument;
	uint32_t iFree = m_nCapacity;
	for ( uint32_t i = 0; i < m_nCapacity; ++i )
		if ( m_pRecords[i].pPackage == nullptr ) {
			iFree = i;
			break;
		}
	if ( iFree == m_nCapacity )
		return SIRPackRuntimeResult::OutOfCapacity;
	if ( desc.pPackage->open( desc.package ) != SIRPackResult::PackOk )
		return SIRPackRuntimeResult::IoError;
	for ( uint32_t i = 0; i < desc.pPackage->getCatalog().getChunkCount(); ++i ) {
		SIRPackChunk chunk{};
		if ( desc.pPackage->getCatalog().chunkAt( i, &chunk ) != SIRPackResult::PackOk ||
			 ( chunk.eCodec != SIR_PACK_CODEC_NONE && m_pCodecRegistry->find( chunk.eCodec ) == nullptr ) ) {
			desc.pPackage->close();
			return SIRPackRuntimeResult::Forbidden;
		}
	}
	SIRVFSMountDescriptor vfs = desc.vfs;
	vfs.nSourceId = desc.pPackage->getPackageId();
	vfs.nSourceRevision = desc.pPackage->getGeneration();
	vfs.eKind = SIRVFSBackendKind::VfsBackendSirpack;
	if ( m_pVfs->mount( vfs, pHandle ) != SIRVFSResult::VfsOk ) {
		desc.pPackage->close();
		return SIRPackRuntimeResult::Forbidden;
	}
	m_pRecords[iFree] = { desc.pPackage, *pHandle, 0, true };
	return SIRPackRuntimeResult::Ok;
}

SIRPackRuntimeResult SIRPackMountService::unmount( SIRVFSMountHandle handle ) noexcept
{
	if ( !m_bInitialized )
		return SIRPackRuntimeResult::NotReady;
	for ( uint32_t i = 0; i < m_nCapacity; ++i ) {
		SIRMountRecord& record = m_pRecords[i];
		if ( record.pPackage != nullptr && record.handle.nSlot == handle.nSlot && record.handle.nGeneration == handle.nGeneration ) {
			if ( m_pVfs->unmount( handle ) != SIRVFSResult::VfsOk )
				return SIRPackRuntimeResult::StaleSource;
			record.bMounted = false;
			if ( record.nLeases == 0 ) {
				record.pPackage->close();
				record = {};
			}
			return SIRPackRuntimeResult::Ok;
		}
	}
	return SIRPackRuntimeResult::StaleSource;
}

static SIRPackMountService::SIRMountRecord *sirPackFindRecord( SIRPackMountService::SIRMountRecord *pRecords, uint32_t nCapacity, uint64_t nSourceId ) noexcept
{
	for ( uint32_t i = 0; i < nCapacity; ++i ) {
		if ( pRecords[i].pPackage != nullptr && pRecords[i].pPackage->getPackageId() == nSourceId ) {
			return &pRecords[i];
		}
	}
	return nullptr;
}

SIRPackRuntimeResult SIRPackMountService::resolveResource( const SIRPackLookup& lookup, SIRPackResource *pResource, SIRPackSourceLease *pLease ) noexcept
{
	if ( !m_bInitialized || pResource == nullptr || pLease == nullptr ) {
		return SIRPackRuntimeResult::InvalidArgument;
	}

	pLease->reset();
	SIRVFSCandidateList candidates{};
	if ( m_pVfs->acquireCandidates( lookup.nameSpace, static_cast<uint32_t>( SIRVFSAccess::VfsAccessRead ), &candidates ) != SIRVFSResult::VfsOk ) {
		return SIRPackRuntimeResult::NotFound;
	}

	for ( uint32_t i = 0; i < candidates.nCount; ++i ) {
		SIRMountRecord *pRecord = sirPackFindRecord( m_pRecords, m_nCapacity, candidates.szCandidates[i].descriptor.nSourceId );
		SIRPackResource resource{};
		if ( pRecord != nullptr && pRecord->pPackage->findResource( lookup.key, &resource ) == SIRPackResult::PackOk ) {
			for ( uint32_t j = i + 1; j < candidates.nCount; ++j ) {
				m_pVfs->release( candidates.szCandidates[j].lease );
			}
			pRecord->nLeases++;
			pLease->m_pOwner = this;
			pLease->m_pPack = pRecord->pPackage;
			pLease->m_Lease = candidates.szCandidates[i].lease;
			pLease->m_Source.source.mount = { pLease->m_Lease.nSlot, pLease->m_Lease.nGeneration };
			pLease->m_Source.source.nPackageId = pRecord->pPackage->getPackageId();
			pLease->m_Source.source.nPackageGeneration = pRecord->pPackage->getGeneration();
			pLease->m_NameSpace = lookup.nameSpace;
			pLease->m_Source.key = lookup.key;
			*pResource = resource;
			return SIRPackRuntimeResult::Ok;
		}
		m_pVfs->release( candidates.szCandidates[i].lease );
	}
	return SIRPackRuntimeResult::NotFound;
}

SIRPackRuntimeResult SIRPackMountService::resolveChunk( const SIRPackLookup& lookup, uint32_t nChunkId, SIRPackSourceLease *pLease ) noexcept
{
	SIRPackResource resource{};
	SIRPackRuntimeResult result = resolveResource( lookup, &resource, pLease );
	if ( result != SIRPackRuntimeResult::Ok )
		return result;
	SIRPackChunkSource source{};
	if ( pLease->m_pPack->resolveChunk( lookup.key, nChunkId, &source ) != SIRPackResult::PackOk ) {
		pLease->reset();
		return SIRPackRuntimeResult::NotFound;
	}
	source.source.mount = { pLease->m_Lease.nSlot, pLease->m_Lease.nGeneration };
	pLease->m_Source = source;
	pLease->m_bHasChunk = true;
	return SIRPackRuntimeResult::Ok;
}

bool SIRPackMountService::isCurrent( const SIRPackSourceLease& lease ) const noexcept
{
	if ( !lease.isValid() )
		return false;
	SIRVFSCandidateList candidates{};
	if ( m_pVfs->acquireCandidates( lease.m_NameSpace, static_cast<uint32_t>( SIRVFSAccess::VfsAccessRead ), &candidates ) != SIRVFSResult::VfsOk )
		return false;
	bool bCurrent = false;
	for ( uint32_t i = 0; i < candidates.nCount; ++i ) {
		if ( candidates.szCandidates[i].lease.nSlot == lease.m_Lease.nSlot && candidates.szCandidates[i].lease.nGeneration == lease.m_Lease.nGeneration )
			bCurrent = i == 0;
		m_pVfs->release( candidates.szCandidates[i].lease );
	}
	return bCurrent;
}

void SIRPackMountService::releaseLease( SIRPackSourceLease& lease ) noexcept
{
	if ( lease.m_pOwner != this )
		return;
	m_pVfs->release( lease.m_Lease );
	for ( uint32_t i = 0; i < m_nCapacity; ++i )
		if ( m_pRecords[i].pPackage == lease.m_pPack ) {
			SIRMountRecord& record = m_pRecords[i];
			if ( record.nLeases != 0 )
				--record.nLeases;
			if ( !record.bMounted && record.nLeases == 0 ) {
				record.pPackage->close();
				record = {};
			}
			break;
		}
}

uint32_t SIRPackMountService::collectRetired( uint32_t nMaximum ) noexcept
{
	uint32_t nCollected = 0;
	for ( uint32_t i = 0; i < m_nCapacity && nCollected < nMaximum; ++i ) {
		if ( m_pRecords[i].pPackage != nullptr && !m_pRecords[i].bMounted && m_pRecords[i].nLeases == 0 ) {
			m_pRecords[i] = {};
			++nCollected;
		}
	}
	return nCollected;
}

SIRPackRuntimeResult SIRPackMountService::shutdown( void ) noexcept
{
	if ( !m_bInitialized )
		return SIRPackRuntimeResult::Ok;
	for ( uint32_t i = 0; i < m_nCapacity; ++i )
		if ( m_pRecords[i].pPackage != nullptr && ( m_pRecords[i].bMounted || m_pRecords[i].nLeases != 0 ) )
			return SIRPackRuntimeResult::Busy;
	m_pRecords = nullptr;
	m_nCapacity = 0;
	m_pVfs = nullptr;
	m_pCodecRegistry = nullptr;
	m_bInitialized = false;
	return SIRPackRuntimeResult::Ok;
}
