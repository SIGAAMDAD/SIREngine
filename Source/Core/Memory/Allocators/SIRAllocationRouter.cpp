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
#include <Core/Math/SIRMath.h>
#include <Core/Memory/Allocators/SIRSizeClassAllocator.h>
#include <Core/Memory/Allocators/SIRReclaimableSizeClassAllocator.h>
#include <Core/Memory/Allocators/SIRFreeListAllocator.h>
#include <Core/Memory/Allocators/SIRTLSFAllocator.h>
#include <Core/Memory/Allocators/SIRBuddyAllocator.h>
#include <Core/Memory/Allocators/SIRFrameAllocator.h>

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

bool SIRAllocationRouter::init( const SIRAllocationRouterConfig& config )
{
	if ( m_bInitialized || config.nSmallMaximumBytes == 0 || config.nSmallMaximumBytes > 2048 || config.nLargeMinimumBytes <= config.nSmallMaximumBytes ||
		 config.pBuddy == nullptr || ( config.bUseReclaimableSmall ? config.pReclaimableClasses == nullptr : config.pPoolClasses == nullptr ) ||
		 ( config.bUseTLSFMedium ? config.pTLSF == nullptr : config.pFreeList == nullptr ) ) {
		return false;
	}
	m_Config = config;
	m_nOwnerToken = routerThreadToken();
	m_bInitialized = true;
	return true;
}

bool SIRAllocationRouter::alloc( uint32_t nBytes, uint32_t nAlignment, SIRRoutedAllocation *pResult, SIRAllocationLifetime nLifetime, SIRJobScratchToken job )
{
	if ( !m_bInitialized || m_nOwnerToken != routerThreadToken() || pResult == nullptr || nBytes == 0 || !SIR_IS_POWER_OF_TWO( nAlignment ) ||
		 nLifetime > SIRAllocationLifetime::LifetimeFrame ) {
		return false;
	}
	void *pMemory = nullptr;
	SIRRoutingBacking backing = SIRRoutingBacking::RouteNone;
	if ( nLifetime == SIRAllocationLifetime::LifetimeJob && m_Config.pJobs != nullptr ) {
		backing = SIRRoutingBacking::RouteJob;
		pMemory = m_Config.pJobs->alloc( job, nBytes, nAlignment );
	} else if ( nLifetime == SIRAllocationLifetime::LifetimeFrame && m_Config.pFrames != nullptr ) {
		backing = SIRRoutingBacking::RouteFrame;
		pMemory = m_Config.pFrames->alloc( nBytes, nAlignment );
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
