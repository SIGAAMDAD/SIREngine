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

#include <Core/Memory/Allocators/SIRSizeClassAllocator.h>
#include <Core/Memory/SIRMemoryManager.h>
#include <Core/Memory/SIRMemorySegment.h>
#include <new>

#if defined( _MSC_VER ) && defined( _M_X64 )
#include <intrin.h>
#endif

SIRSizeClassAllocator::SIRSizeClassAllocator( void )
	: m_pPools( nullptr ),
	  m_pControllerSegment( nullptr ),
	  m_nInitialized( 0 ),
	  m_nClassCount( 0 ),
	  m_bFineGrained( false )
{
}

bool SIRSizeClassAllocator::init( SIRMemorySegment *const *ppSegments )
{
	return initInternal( ppSegments, SIR_SIZE_CLASS_COUNT, false );
}

bool SIRSizeClassAllocator::initFine( SIRMemorySegment *const *ppSegments )
{
	return initInternal( ppSegments, SIR_FINE_SIZE_CLASS_COUNT, true );
}

bool SIRSizeClassAllocator::initInternal( SIRMemorySegment *const *ppSegments, uint32_t nClassCount, bool bFineGrained )
{
	if ( m_pPools != nullptr || ppSegments == nullptr || ppSegments[0] == nullptr ) {
		return false;
	}

	SIRMemoryManager *pManager = SIRMemoryManager::getExclusiveSegmentManager( ppSegments, nClassCount );
	if ( !pManager ) {
		return false;
	}

	void *pMemory = pManager->allocateRecyclableMetadata( static_cast<uint64_t>( nClassCount ) * sizeof( SIRPoolAllocator ), ppSegments[0]->getDomain() );
	if ( pMemory == nullptr ) {
		return false;
	}
	m_pPools = static_cast<SIRPoolAllocator *>( pMemory );
	m_pControllerSegment = ppSegments[0];
	m_nClassCount = nClassCount;
	m_bFineGrained = bFineGrained;
	for ( uint32_t i = 0; i < nClassCount; ++i ) {
		new ( m_pPools + i ) SIRPoolAllocator();
	}

	for ( uint32_t i = 0; i < nClassCount; ++i ) {
		const uint32_t nBytes = bFineGrained ? getFineClassBytes( i ) : getClassBytes( i );
		if ( !m_pPools[i].init( ppSegments[i], nBytes, 16 ) ) {
			shutdown();
			return false;
		}
		++m_nInitialized;
	}
	return true;
}

bool SIRSizeClassAllocator::precommitClass( uint32_t nClass, uint32_t nSlots )
{
	return nClass < m_nInitialized && m_pPools[nClass].precommitSlots( nSlots );
}

bool SIRSizeClassAllocator::shutdown( void )
{
	for ( uint32_t i = 0; i < m_nInitialized; ++i ) {
		if ( m_pPools[i].getLiveSlots() != 0 ) {
			return false;
		}
	}
	for ( uint32_t i = 0; i < m_nInitialized; ++i ) {
		if ( !m_pPools[i].shutdown() ) {
			return false;
		}
	}
	for ( uint32_t i = 0; i < m_nClassCount; ++i ) {
		m_pPools[i].~SIRPoolAllocator();
	}
	if ( m_pPools != nullptr && !m_pControllerSegment->getManager()->releaseRecyclableMetadata(
									m_pPools, uint64_t( m_nClassCount ) * sizeof( SIRPoolAllocator ), m_pControllerSegment->getDomain() ) ) {
		return false;
	}
	m_pPools = nullptr;
	m_pControllerSegment = nullptr;
	m_nInitialized = 0;
	m_nClassCount = 0;
	m_bFineGrained = false;
	return true;
}

uint32_t SIRSizeClassAllocator::getActiveClassCount( void ) const
{
	return m_nInitialized;
}
