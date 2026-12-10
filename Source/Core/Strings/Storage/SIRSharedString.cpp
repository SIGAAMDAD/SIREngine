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
#include <Core/Strings/SIRStringOps.h>
#include <Core/Memory/Storage/SIRRawStorage.h>
#include <Core/Platform/Shared/Threading/SIRSync.h>

struct SIRSharedStringHeader
{
	std::atomic<uint32_t> nRefs{ 1 };
	uint32_t nBytes{};
};

struct SIRSharedStringBlock
{
	SIRSharedStringHeader header;
	const SIRContainerAllocator *pAllocator{};
};

struct SIRSharedStringSlabHeader
{
	const SIRContainerAllocator *pAllocator{};
	uint32_t nSlotBytes{};
	uint32_t nPayloadCapacity{};
	uint32_t iFree{};
	uint32_t nLive{};
	bool bRetired : 1;
	SIRSpinLock lock;
};

SIRSharedString::SIRSharedString( SIRSharedString&& other ) noexcept
	: m_nStorage( other.m_nStorage )
{
	other.m_nStorage = 0;
}

SIRSharedString::~SIRSharedString() noexcept
{
	reset();
}

SIRSharedString& SIRSharedString::operator=( SIRSharedString&& other ) noexcept
{
	if ( this != &other ) {
		reset();
		m_nStorage = other.m_nStorage;
		other.m_nStorage = 0;
	}
	return *this;
}

SIRStringView SIRSharedString::getView( void ) const noexcept
{
	if ( isStatic() ) {
		return *reinterpret_cast<const SIRStringView *>( m_nStorage & ~uintptr_t{ 1 } );
	}
	const SIRSharedStringHeader *pHeader = getHeader();
	if ( pHeader == nullptr ) {
		return { "", 0 };
	}
	const char *pBytes = isSlab() ? reinterpret_cast<const char *>( pHeader + 1 ) : reinterpret_cast<const char *>( getBlock() + 1 );
	return { pBytes, pHeader->nBytes };
}

const char *SIRSharedString::cStr( void ) const noexcept
{
	return getView().getData();
}

bool SIRSharedString::tryAssign( const SIRContainerAllocator *pAllocator, SIRStringView view ) noexcept
{
	if ( !SIRStringOps::isValid( view ) ) {
		return false;
	}
	if ( view.getSize() == 0 ) {
		reset();
		return true;
	}
	const SIRStringView current = getView();
	const SIRSharedStringBlock *pCurrent = getBlock();
	if ( pCurrent != nullptr && pCurrent->pAllocator == pAllocator && current.getSize() == view.getSize() ) {
		if ( SIRStringOps::equals( current, view ) ) {
			return true;
		}
	}
	size_t nAllocation = 0;
	if ( !SIRArithmeticOps::checkedAdd( sizeof( SIRSharedStringBlock ) + 1, view.getSize(), &nAllocation ) ) {
		return false;
	}
	void *pMemory = nullptr;
	const bool eResult = SIRRawStorage::tryAllocate( pAllocator, nAllocation, alignof( SIRSharedStringBlock ), &pMemory );
	if ( !eResult ) {
		return eResult;
	}
	SIRSharedStringBlock *pBlock = new ( pMemory ) SIRSharedStringBlock{};
	pBlock->header.nBytes = view.getSize();
	pBlock->pAllocator = pAllocator;
	char *pszData = reinterpret_cast<char *>( pBlock + 1 );
	memcpy( pszData, view.getData(), view.getSize() );
	pszData[view.getSize()] = '\0';
	reset();
	m_nStorage = reinterpret_cast<uintptr_t>( pBlock );
	return true;
}

bool SIRSharedString::tryShare( const SIRSharedString& other ) noexcept
{
	SIRSharedStringHeader *pBlock = other.getHeader();
	if ( other.m_nStorage == m_nStorage ) {
		return true;
	}
	if ( pBlock != nullptr ) {
		// The source handle already pins the immutable block. Refcount increment needs no data ordering.
		uint32_t nRefs = pBlock->nRefs.load( std::memory_order_relaxed );
		do {
			if ( nRefs == UINT32_MAX ) {
				return false;
			}
		} while ( !pBlock->nRefs.compare_exchange_weak( nRefs, nRefs + 1, std::memory_order_relaxed, std::memory_order_relaxed ) );
	}
	reset();
	m_nStorage = other.m_nStorage;
	return true;
}

void SIRSharedString::reset( void ) noexcept
{
	SIRSharedStringHeader *pHeader = getHeader();
	SIRSharedStringBlock *pBlock = getBlock();
	const bool bSlab = isSlab();
	m_nStorage = 0;
	if ( pHeader == nullptr ) {
		return;
	}
	if ( pHeader->nRefs.fetch_sub( 1, std::memory_order_release ) != 1 ) {
		return;
	}
	std::atomic_thread_fence( std::memory_order_acquire );
	if ( bSlab ) {
		SIRSharedStringSlab::release( pHeader );
		return;
	}
	const size_t nAllocation = sizeof( SIRSharedStringBlock ) + static_cast<size_t>( pHeader->nBytes ) + 1;
	const SIRContainerAllocator *pAllocator = pBlock->pAllocator;
	pBlock->~SIRSharedStringBlock();
	SIRRawStorage::deallocate( pAllocator, pBlock, nAllocation, alignof( SIRSharedStringBlock ) );
}

bool SIRSharedString::isStatic( void ) const noexcept
{
	return ( m_nStorage & uintptr_t{ 3 } ) == 1;
}

bool SIRSharedString::isSlab( void ) const noexcept
{
	return ( m_nStorage & uintptr_t{ 3 } ) == 2;
}

SIRSharedStringHeader *SIRSharedString::getHeader( void ) const noexcept
{
	if ( isSlab() ) {
		return reinterpret_cast<SIRSharedStringHeader *>( m_nStorage & ~uintptr_t{ 3 } );
	}
	SIRSharedStringBlock *pBlock = getBlock();
	return pBlock == nullptr ? nullptr : &pBlock->header;
}

SIRSharedStringBlock *SIRSharedString::getBlock( void ) const noexcept
{
	return ( m_nStorage & uintptr_t{ 3 } ) != 0 ? nullptr : reinterpret_cast<SIRSharedStringBlock *>( m_nStorage );
}

bool SIRSharedString::tryBindStatic( const SIRStringView& staticView ) noexcept
{
	// Caller guarantees both the descriptor and the terminated character range are static.
	if ( staticView.getData() == nullptr || staticView.getSize() == UINT32_MAX ) {
		return false;
	}
	if ( staticView.getData()[staticView.getSize()] != '\0' ) {
		return false;
	}
	static_assert( alignof( SIRStringView ) >= 4 && alignof( SIRSharedStringBlock ) >= 4, "Pointer tag needs alignment" );
	const uintptr_t nAddress = reinterpret_cast<uintptr_t>( &staticView );
	reset();
	m_nStorage = nAddress | uintptr_t{ 1 };
	return true;
}

SIRSharedStringSlab::~SIRSharedStringSlab() noexcept
{
	reset();
}

bool SIRSharedStringSlab::tryInitialize( const SIRContainerAllocator *pAllocator, uint32_t nPayloadCapacity ) noexcept
{
	if ( m_pSlab != nullptr ) {
		return false;
	}
	if ( nPayloadCapacity >= SLAB_BYTES - sizeof( SIRSharedStringHeader ) ) {
		return false;
	}
	static constexpr uint32_t ALIGNMENT = 8;
	const uint32_t nFirst = static_cast<uint32_t>( ( sizeof( SIRSharedStringSlabHeader ) + ALIGNMENT - 1 ) & ~( static_cast<size_t>( ALIGNMENT ) - 1 ) );
	const uint32_t nSlot = ( nPayloadCapacity + static_cast<uint32_t>( sizeof( SIRSharedStringHeader ) ) + ALIGNMENT ) & ~( ALIGNMENT - 1 );
	if ( nSlot > SLAB_BYTES - nFirst ) {
		return false;
	}
	void *pMemory = nullptr;
	const bool eResult = SIRRawStorage::tryAllocate( pAllocator, SLAB_BYTES, SLAB_BYTES, &pMemory );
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
	pHeader = new ( pSlot ) SIRSharedStringHeader{};
	pHeader->nBytes = view.getSize();
	char *pText = reinterpret_cast<char *>( pHeader + 1 );
	memcpy( pText, view.getData(), view.getSize() );
	pText[view.getSize()] = 0;
	return true;
}

SIRSharedStringSlabHeader *SIRSharedStringSlab::ownerOf( const SIRSharedStringHeader *pHeader ) noexcept
{
	// Slab alignment and slot addresses are part of this allocator's contract.
	return reinterpret_cast<SIRSharedStringSlabHeader *>( reinterpret_cast<uintptr_t>( pHeader ) & ~( static_cast<uintptr_t>( SLAB_BYTES ) - 1 ) );
}

void SIRSharedStringSlab::destroy( SIRSharedStringSlabHeader *pSlab ) noexcept
{
	const SIRContainerAllocator *pAllocator = pSlab->pAllocator;
	pSlab->~SIRSharedStringSlabHeader();
	SIRRawStorage::deallocate( pAllocator, pSlab, SLAB_BYTES, SLAB_BYTES );
}

void SIRSharedStringSlab::release( SIRSharedStringHeader *pHeader ) noexcept
{
	SIRSharedStringSlabHeader *pSlab = ownerOf( pHeader );
	const uint32_t iSlot = static_cast<uint32_t>( reinterpret_cast<uintptr_t>( pHeader ) - reinterpret_cast<uintptr_t>( pSlab ) );
	pHeader->~SIRSharedStringHeader();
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

bool SIRSharedString::tryAssign( SIRSharedStringSlab& slab, SIRStringView view ) noexcept
{
	if ( !SIRStringOps::isValid( view ) ) {
		return false;
	}
	if ( view.getSize() == 0 ) {
		reset();
		return true;
	}
	if ( isSlab() && SIRSharedStringSlab::ownerOf( getHeader() ) == slab.m_pSlab && SIRStringOps::equals( getView(), view ) ) {
		return true;
	}
	SIRSharedStringHeader *pHeader = nullptr;
	const bool eResult = slab.allocate( view, pHeader );
	if ( !eResult ) {
		return eResult;
	}
	reset();
	m_nStorage = reinterpret_cast<uintptr_t>( pHeader ) | uintptr_t{ 2 };
	return true;
}
