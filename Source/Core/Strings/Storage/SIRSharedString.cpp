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

#include <Core/Strings/Storage/SIRSharedString.h>
#include <Core/Algorithms/SIRStringOps.h>
#include <Core/Memory/Storage/SIRRawStorage.h>
#include <Core/Platform/Shared/Threading/SIRSync.h>

struct SIRSharedStringHeader
{
	SIRStringExternalStorage storage;
};

struct SIRSharedStringSlabSlot
{
	SIRSharedStringHeader header;
	uint32_t nSlabOffset{};
};

struct SIRSharedStringSlabHeader
{
	SIRSharedStringSlabHeader( void ) noexcept = default;
	SIRSharedStringSlabHeader( const SIRSharedStringSlabHeader& ) = delete;
	SIRSharedStringSlabHeader( SIRSharedStringSlabHeader&& ) = delete;
	SIRSharedStringSlabHeader& operator=( const SIRSharedStringSlabHeader& ) = delete;
	SIRSharedStringSlabHeader& operator=( SIRSharedStringSlabHeader&& ) = delete;
	~SIRSharedStringSlabHeader( void ) = default;

	const SIRContainerAllocator *pAllocator{};
	uint32_t nSlotBytes{};
	uint32_t nPayloadCapacity{};
	uint32_t iFree{};
	uint32_t nLive{};
	bool bRetired : 1;
	SIRSpinLock lock;
};

SIRSharedStringSlab::~SIRSharedStringSlab() noexcept
{
	reset();
}

bool SIRSharedStringSlab::tryInitialize( const SIRContainerAllocator *pAllocator, uint32_t nPayloadCapacity ) noexcept
{
	if ( m_pSlab != nullptr ) {
		return false;
	}
	if ( nPayloadCapacity >= SLAB_BYTES - sizeof( SIRSharedStringSlabSlot ) ) {
		return false;
	}
	static constexpr uint32_t ALIGNMENT = alignof( SIRSharedStringSlabHeader ) > 8 ? alignof( SIRSharedStringSlabHeader ) : 8;
	const uint32_t nFirst = static_cast<uint32_t>( ( sizeof( SIRSharedStringSlabHeader ) + ALIGNMENT - 1 ) & ~( static_cast<size_t>( ALIGNMENT ) - 1 ) );
	const uint32_t nSlot = ( nPayloadCapacity + static_cast<uint32_t>( sizeof( SIRSharedStringSlabSlot ) ) + ALIGNMENT ) & ~( ALIGNMENT - 1 );
	if ( nSlot > SLAB_BYTES - nFirst ) {
		return false;
	}
	void *pMemory = nullptr;
	const bool eResult = SIRRawStorage::tryAllocate( pAllocator, SLAB_BYTES, ALIGNMENT, &pMemory );
	if ( !eResult ) {
		return eResult;
	}
	m_pSlab = new ( pMemory ) SIRSharedStringSlabHeader;
	m_pSlab->pAllocator = pAllocator;
	m_pSlab->nSlotBytes = nSlot;
	m_pSlab->nPayloadCapacity = nPayloadCapacity;
	m_pSlab->iFree = nFirst;
	m_pSlab->bRetired = false;
	char *pBytes = static_cast<char *>( pMemory );
	for ( uint32_t i = nFirst; i <= SLAB_BYTES - nSlot; i += nSlot ) {
		const uint32_t iNext = i + nSlot <= SLAB_BYTES - nSlot ? i + nSlot : 0;
		memcpy( pBytes + i, &iNext, sizeof( iNext ) );
	}
	return true;
}

uint32_t SIRSharedStringSlab::getPayloadCapacity( void ) const noexcept
{
	return m_pSlab == nullptr ? 0 : m_pSlab->nPayloadCapacity;
}

bool SIRSharedStringSlab::allocate( SIRStringView view, SIRSharedStringHeader *& pHeader ) noexcept
{
	if ( m_pSlab == nullptr ) {
		return false;
	}
	if ( view.getSize() > m_pSlab->nPayloadCapacity ) {
		return false;
	}
	m_pSlab->lock.lock();
	const uint32_t iSlot = m_pSlab->iFree;
	if ( iSlot == 0 ) {
		m_pSlab->lock.unlock();
		return false;
	}
	char *pSlot = reinterpret_cast<char *>( m_pSlab ) + iSlot;
	memcpy( &m_pSlab->iFree, pSlot, sizeof( uint32_t ) );
	++m_pSlab->nLive;
	m_pSlab->lock.unlock();
	SIRSharedStringSlabSlot *pEntry = new ( pSlot ) SIRSharedStringSlabSlot{};
	pEntry->nSlabOffset = iSlot;
	pHeader = &pEntry->header;
	char *pText = reinterpret_cast<char *>( pEntry + 1 );
	pHeader->storage = { pText, m_pSlab->pAllocator, &SIRSharedStringSlab::releaseStorage };
	memcpy( pText, view.getData(), view.getSize() );
	pText[view.getSize()] = 0;
	return true;
}

SIRSharedStringSlabHeader *SIRSharedStringSlab::ownerOf( const SIRSharedStringHeader *pHeader ) noexcept
{
	// A slot stores its offset from the backing allocation, independent of page alignment.
	const SIRSharedStringSlabSlot *pSlot = reinterpret_cast<const SIRSharedStringSlabSlot *>( pHeader );
	return reinterpret_cast<SIRSharedStringSlabHeader *>( reinterpret_cast<uintptr_t>( pSlot ) - pSlot->nSlabOffset );
}

void SIRSharedStringSlab::destroy( SIRSharedStringSlabHeader *pSlab ) noexcept
{
	const SIRContainerAllocator *pAllocator = pSlab->pAllocator;
	pSlab->~SIRSharedStringSlabHeader();
	SIRRawStorage::deallocate( pAllocator, pSlab, SLAB_BYTES, alignof( SIRSharedStringSlabHeader ) > 8 ? alignof( SIRSharedStringSlabHeader ) : 8 );
}

void SIRSharedStringSlab::release( SIRSharedStringHeader *pHeader ) noexcept
{
	SIRSharedStringSlabHeader *pSlab = ownerOf( pHeader );
	const uint32_t iSlot = static_cast<uint32_t>( reinterpret_cast<uintptr_t>( pHeader ) - reinterpret_cast<uintptr_t>( pSlab ) );
	reinterpret_cast<SIRSharedStringSlabSlot *>( pHeader )->~SIRSharedStringSlabSlot();
	pSlab->lock.lock();
	memcpy( reinterpret_cast<char *>( pSlab ) + iSlot, &pSlab->iFree, sizeof( uint32_t ) );
	pSlab->iFree = iSlot;
	--pSlab->nLive;
	const bool bDestroy = pSlab->bRetired && pSlab->nLive == 0;
	pSlab->lock.unlock();
	if ( bDestroy ) {
		destroy( pSlab );
	}
}

void SIRSharedStringSlab::reset( void ) noexcept
{
	SIRSharedStringSlabHeader *pSlab = m_pSlab;
	m_pSlab = nullptr;
	if ( pSlab == nullptr ) {
		return;
	}
	pSlab->lock.lock();
	pSlab->bRetired = true;
	const bool bDestroy = pSlab->nLive == 0;
	pSlab->lock.unlock();
	if ( bDestroy ) {
		destroy( pSlab );
	}
}

void SIRSharedStringSlab::releaseStorage( SIRStringExternalStorage *pStorage ) noexcept
{
	release( reinterpret_cast<SIRSharedStringHeader *>( pStorage ) );
}

bool SIRSharedString::tryAssign( const SIRContainerAllocator *pAllocator, SIRStringView view ) noexcept
{
	SIRStringPool *pPool = getPool() ? getPool() : SIRStringPool::getProcessPool();
	if ( !pPool || !pPool->acceptsAllocator( pAllocator ) ) {
		return false;
	}
	return SIRString::tryAssign( view );
}

bool SIRSharedString::tryAssign( SIRSharedStringSlab& rSlab, SIRStringView view ) noexcept
{
	if ( !SIRStringOps::isValid( view ) ) {
		return false;
	}
	if ( view.empty() ) {
		clear();
		return true;
	}
	SIRStringPool *pPool = getPool() ? getPool() : SIRStringPool::getProcessPool();
	if ( !pPool || !rSlab.m_pSlab || !pPool->acceptsAllocator( rSlab.m_pSlab->pAllocator ) ) {
		return false;
	}
	if ( tryAssignExisting( view ) ) {
		return true;
	}
	SIRSharedStringHeader *pHeader = nullptr;
	if ( !rSlab.allocate( view, pHeader ) ) {
		return false;
	}
	bool bAdopted = false;
	const bool bResult = tryAssignExternal( pHeader->storage, view.size(), bAdopted );
	if ( !bAdopted ) {
		SIRSharedStringSlab::release( pHeader );
	}
	return bResult;
}

bool SIRSharedString::try_assign_with_fallback( SIRSharedStringSlab& rSlab, SIRStringView view ) noexcept
{
	if ( !rSlab.m_pSlab || !SIRStringOps::isValid( view ) ) {
		return false;
	}
	return tryAssign( rSlab, view ) || tryAssign( rSlab.m_pSlab->pAllocator, view );
}

bool SIRSharedString::tryBindStatic( const SIRStringView& rView ) noexcept
{
	return SIRString::tryAssign( rView );
}

bool SIRSharedString::tryShare( const SIRSharedString& rOther ) noexcept
{
	return SIRString::tryAssign( rOther );
}

void SIRSharedString::reset( void ) noexcept
{
	clear();
}
