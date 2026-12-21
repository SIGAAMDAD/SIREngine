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

#include <Core/Memory/Allocators/SIRAllocationRouter.h>
#include <Core/Base/SIRArithmeticOps.h>
#include <Core/Memory/Allocators/SIRSizeClassAllocator.h>
#include <Core/Memory/Allocators/SIRReclaimableSizeClassAllocator.h>
#include <Core/Memory/Allocators/SIRFreeListAllocator.h>
#include <Core/Memory/Allocators/SIRTLSFAllocator.h>
#include <Core/Memory/Allocators/SIRBuddyAllocator.h>
#include <Core/Memory/Allocators/SIRFrameAllocator.h>
#include <Core/Memory/SIRMemorySegment.h>

// Every routed backend is owner-thread only. The routing counters are
// snapshots of this owner thread; cross-thread use is rejected.
static thread_local uint8_t s_nRouterThreadMarker = 0;

static uintptr_t routerThreadToken( void )
{
	return reinterpret_cast<uintptr_t>( &s_nRouterThreadMarker );
}

SIRAllocationRouter::SIRAllocationRouter( void )
	: m_Config{},
	  m_nCounts{},
	  m_nOwnerToken( 0 ),
	  m_bInitialized( false )
{
}

bool SIRAllocationRouter::validateBackends( const SIRAllocationRouterConfig& config )
{
	const SIRMemorySegment *pMedium = config.bUseTLSFMedium ? config.pTLSF->m_pSegment : config.pFreeList->m_pSegment;
	const SIRMemorySegment *pLarge = config.pBuddy->m_pSegment;
	if ( pMedium == nullptr || pLarge == nullptr || pMedium == pLarge ) {
		return false;
	}
	if ( pMedium->getManager() != pLarge->getManager() || pMedium->getDomain() != pLarge->getDomain() ) {
		return false;
	}
	const uint32_t nClasses = config.bUseReclaimableSmall ? config.pReclaimableClasses->m_nInitialized : config.pPoolClasses->m_nInitialized;
	if ( nClasses == 0 ) {
		return false;
	}
	for ( uint32_t i = 0; i < nClasses; ++i ) {
		const SIRMemorySegment *pSmall = config.bUseReclaimableSmall ? config.pReclaimableClasses->m_ppSegments[i] : config.pPoolClasses->m_pPools[i].m_pSegment;
		if ( pSmall == nullptr || pSmall == pMedium || pSmall == pLarge ) {
			return false;
		}
		if ( pSmall->getManager() != pMedium->getManager() || pSmall->getDomain() != pMedium->getDomain() ) {
			return false;
		}
	}
	if ( config.pJobs != nullptr ) {
		if ( config.pJobs->m_nSlotCount == 0 ) {
			return false;
		}
		for ( uint32_t i = 0; i < config.pJobs->m_nSlotCount; ++i ) {
			const SIRMemorySegment *pSegment = config.pJobs->m_pSlots[i].Linear.getSegment();
			if ( pSegment == nullptr || pSegment->getManager() != pMedium->getManager() ) {
				return false;
			}
		}
	}
	if ( config.pFrames != nullptr ) {
		if ( config.pFrames->m_nSlotCount == 0 ) {
			return false;
		}
		for ( uint32_t i = 0; i < config.pFrames->m_nSlotCount; ++i ) {
			const SIRMemorySegment *pSegment = config.pFrames->m_pSlots[i].Linear.getSegment();
			if ( pSegment == nullptr || pSegment->getManager() != pMedium->getManager() ) {
				return false;
			}
		}
	}
	return true;
}

bool SIRAllocationRouter::init( const SIRAllocationRouterConfig& config )
{
	if ( m_bInitialized || config.nSmallMaximumBytes == 0 || config.nSmallMaximumBytes > 2048 || config.nLargeMinimumBytes <= config.nSmallMaximumBytes ||
		 config.pBuddy == nullptr || ( config.bUseReclaimableSmall ? config.pReclaimableClasses == nullptr : config.pPoolClasses == nullptr ) ||
		 ( config.bUseTLSFMedium ? config.pTLSF == nullptr : config.pFreeList == nullptr ) ) {
		return false;
	}
	if ( !validateBackends( config ) ) {
		return false;
	}
	m_Config = config;
	m_nOwnerToken = routerThreadToken();
	m_bInitialized = true;
	return true;
}

bool SIRAllocationRouter::setFrameExecution( bool bEnabled ) noexcept
{
	if ( !m_bInitialized || m_nOwnerToken != routerThreadToken() ) {
		return false;
	}
	m_bFrameExecution = bEnabled;
	return true;
}

bool SIRAllocationRouter::alloc( uint32_t nBytes, uint32_t nAlignment, SIRRoutedAllocation *pResult, SIRAllocationLifetime nLifetime, SIRJobScratchToken job )
{
	if ( !m_bInitialized || m_nOwnerToken != routerThreadToken() || pResult == nullptr || nBytes == 0 || !SIR_IS_POWER_OF_TWO( nAlignment ) ||
		 nLifetime > SIRAllocationLifetime::LifetimeFrame ) {
		return false;
	}
	if ( m_bFrameExecution && nLifetime == SIRAllocationLifetime::LifetimeArbitrary ) {
		return false;
	}
	void *pMemory = nullptr;
	SIRRoutingBacking backing = SIRRoutingBacking::RouteNone;
	if ( nLifetime == SIRAllocationLifetime::LifetimeJob && m_Config.pJobs != nullptr ) {
		backing = SIRRoutingBacking::RouteJob;
		pMemory = m_bFrameExecution ? m_Config.pJobs->allocCommitted( job, nBytes, nAlignment ) : m_Config.pJobs->alloc( job, nBytes, nAlignment );
	} else if ( nLifetime == SIRAllocationLifetime::LifetimeFrame && m_Config.pFrames != nullptr ) {
		backing = SIRRoutingBacking::RouteFrame;
		SIRLinearAllocator *pLinear = m_Config.pFrames->getActiveLinear();
		if ( pLinear != nullptr ) {
			pMemory = m_bFrameExecution ? pLinear->allocCommitted( nBytes, nAlignment ) : pLinear->alloc( nBytes, nAlignment );
		}
	} else if ( nLifetime != SIRAllocationLifetime::LifetimeArbitrary ) {
		return false;
	} else if ( nBytes <= m_Config.nSmallMaximumBytes && nAlignment <= 16 ) {
		if ( m_Config.bUseReclaimableSmall ) {
			backing = SIRRoutingBacking::RouteReclaimable;
			pMemory = m_Config.pReclaimableClasses->alloc( nBytes, nAlignment );
		} else {
			backing = SIRRoutingBacking::RoutePool;
			pMemory = m_Config.pPoolClasses->alloc( nBytes );
		}
	} else if ( nBytes < m_Config.nLargeMinimumBytes ) {
		if ( m_Config.bUseTLSFMedium ) {
			backing = SIRRoutingBacking::RouteTlsf;
			pMemory = m_Config.pTLSF->alloc( nBytes, nAlignment );
		} else {
			backing = SIRRoutingBacking::RouteFreeList;
			pMemory = m_Config.pFreeList->alloc( nBytes, nAlignment );
		}
	} else {
		backing = SIRRoutingBacking::RouteBuddy;
		pMemory = m_Config.pBuddy->alloc( nBytes, nAlignment );
	}
	if ( pMemory == nullptr && m_Config.bAllowCapacityBorrowing && nLifetime == SIRAllocationLifetime::LifetimeArbitrary ) {
		if ( backing != SIRRoutingBacking::RouteTlsf && backing != SIRRoutingBacking::RouteFreeList ) {
			if ( m_Config.bUseTLSFMedium ) {
				pMemory = m_Config.pTLSF->alloc( nBytes, nAlignment );
				if ( pMemory != nullptr ) {
					backing = SIRRoutingBacking::RouteTlsf;
				}
			} else {
				pMemory = m_Config.pFreeList->alloc( nBytes, nAlignment );
				if ( pMemory != nullptr ) {
					backing = SIRRoutingBacking::RouteFreeList;
				}
			}
		}
		if ( pMemory == nullptr && backing != SIRRoutingBacking::RouteBuddy ) {
			pMemory = m_Config.pBuddy->alloc( nBytes, nAlignment );
			backing = SIRRoutingBacking::RouteBuddy;
		}
	}
	if ( pMemory == nullptr ) {
		return false;
	}
	*pResult = { pMemory, nBytes, static_cast<uint32_t>( backing ) };
	++m_nCounts[static_cast<size_t>( backing )];
	return true;
}

bool SIRAllocationRouter::free( SIRRoutedAllocation *pAllocation )
{
	if ( !m_bInitialized || m_nOwnerToken != routerThreadToken() || pAllocation == nullptr || pAllocation->pMemory == nullptr ) {
		return false;
	}
	bool bFreed = false;
	switch ( pAllocation->nBacking ) {
	case static_cast<uint32_t>( SIRRoutingBacking::RoutePool ):
		bFreed = !m_Config.bUseReclaimableSmall && m_Config.pPoolClasses->free( pAllocation->pMemory, pAllocation->nBytes );
		break;
	case static_cast<uint32_t>( SIRRoutingBacking::RouteReclaimable ):
		bFreed = m_Config.bUseReclaimableSmall && m_Config.pReclaimableClasses->free( pAllocation->pMemory, pAllocation->nBytes );
		break;
	case static_cast<uint32_t>( SIRRoutingBacking::RouteFreeList ):
		bFreed = !m_Config.bUseTLSFMedium && m_Config.pFreeList->free( pAllocation->pMemory );
		break;
	case static_cast<uint32_t>( SIRRoutingBacking::RouteTlsf ):
		bFreed = m_Config.bUseTLSFMedium && m_Config.pTLSF->free( pAllocation->pMemory );
		break;
	case static_cast<uint32_t>( SIRRoutingBacking::RouteBuddy ):
		bFreed = m_Config.pBuddy->free( pAllocation->pMemory );
		break;
	default:
		// SIRFrame and job objects do not have individual free.
		return false;
	}
	if ( bFreed ) {
		*pAllocation = { nullptr, 0, static_cast<uint32_t>( SIRRoutingBacking::RouteNone ) };
	}
	return bFreed;
}

uint64_t SIRAllocationRouter::getRoutedCount( SIRRoutingBacking backing ) const
{
	return m_bInitialized && m_nOwnerToken == routerThreadToken() && static_cast<uint32_t>( backing ) > static_cast<uint32_t>( SIRRoutingBacking::RouteNone ) &&
				   static_cast<uint32_t>( backing ) <= static_cast<uint32_t>( SIRRoutingBacking::RouteFrame )
			   ? m_nCounts[static_cast<size_t>( backing )]
			   : 0;
}
