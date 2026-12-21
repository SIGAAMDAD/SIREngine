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

#include "SIREditorWidgetTree.h"
#include "SIREditorWidgetServices.h"

#include <new>

SIREditorWidgetTree::SIREditorWidgetTree( void ) noexcept
	: m_pSlots( nullptr ),
	  m_nCapacity( 0 ),
	  m_Root( SIREditorWidgetHandle::invalid() ),
	  m_pAllocatorContext( nullptr ),
	  m_pfnAllocate( nullptr ),
	  m_pfnDeallocate( nullptr ),
	  m_nMaximumDepth( 0 ),
	  m_nLiveCount( 0 ),
	  m_pAnimations( nullptr ),
	  m_OwnerThread(),
	  m_bInitialized( false ),
	  m_bTraversing( false )
{
}

SIREditorWidgetTree::~SIREditorWidgetTree( void ) noexcept
{
	shutdown();
}

SIREditorWidgetTreeResult SIREditorWidgetTree::initialize( const SIREditorWidgetTreeDesc& desc ) noexcept
{
	if ( m_bInitialized ) {
		return SIREditorWidgetTreeResult::InvalidState;
	}
	if ( desc.nCapacity == 0 || desc.nMaximumDepth == 0 || desc.nMaximumDepth > desc.nCapacity || desc.pfnAllocate == nullptr ||
		 desc.pfnDeallocate == nullptr ) {
		return SIREditorWidgetTreeResult::InvalidArgument;
	}
	if ( static_cast<uint64_t>( desc.nCapacity ) * sizeof( SIREditorWidgetSlot ) > static_cast<uint64_t>( SIZE_MAX ) ) {
		return SIREditorWidgetTreeResult::InvalidArgument;
	}
	const size_t nSlotBytes = static_cast<size_t>( desc.nCapacity ) * sizeof( SIREditorWidgetSlot );
	SIREditorWidgetSlot *pSlots = static_cast<SIREditorWidgetSlot *>( desc.pfnAllocate( desc.pAllocatorContext, nSlotBytes, alignof( SIREditorWidgetSlot ) ) );
	if ( pSlots == nullptr ) {
		return SIREditorWidgetTreeResult::AllocationFailed;
	}
	m_pSlots = pSlots;
	m_nCapacity = desc.nCapacity;
	for ( uint32_t iSlot = 0; iSlot < desc.nCapacity; ++iSlot ) {
		SIREditorWidgetSlot *pSlot = m_pSlots + iSlot;
		new ( pSlot ) SIREditorWidgetSlot;
		pSlot->pWidget = nullptr;
		pSlot->parent = SIREditorWidgetHandle::invalid();
		pSlot->firstChild = SIREditorWidgetHandle::invalid();
		pSlot->lastChild = SIREditorWidgetHandle::invalid();
		pSlot->nextSibling = SIREditorWidgetHandle::invalid();
		pSlot->nGeneration = 1;
		pSlot->bRetired = false;
		pSlot->pfnDestroy = nullptr;
	}
	m_pAllocatorContext = desc.pAllocatorContext;
	m_pfnAllocate = desc.pfnAllocate;
	m_pfnDeallocate = desc.pfnDeallocate;
	m_nMaximumDepth = desc.nMaximumDepth;
	m_nLiveCount = 0;
	m_pAnimations = nullptr;
	m_OwnerThread = std::this_thread::get_id();
	m_Root = SIREditorWidgetHandle::invalid();
	m_bTraversing = false;
	m_bInitialized = true;
	return SIREditorWidgetTreeResult::Ok;
}

void SIREditorWidgetTree::shutdown( void ) noexcept
{
	if ( !m_bInitialized ) {
		return;
	}
	m_bTraversing = false;
	if ( isLive( m_Root ) ) {
		destroyPostOrder( m_Root );
	}
	const size_t nSlotBytes = static_cast<size_t>( m_nCapacity ) * sizeof( SIREditorWidgetSlot );
	for ( uint32_t iSlot = 0; iSlot < m_nCapacity; ++iSlot ) {
		m_pSlots[iSlot].~SIREditorWidgetSlot();
	}
	m_pfnDeallocate( m_pAllocatorContext, m_pSlots, nSlotBytes, alignof( SIREditorWidgetSlot ) );
	m_pSlots = nullptr;
	m_nCapacity = 0;
	m_Root = SIREditorWidgetHandle::invalid();
	m_pAllocatorContext = nullptr;
	m_pfnAllocate = nullptr;
	m_pfnDeallocate = nullptr;
	m_nMaximumDepth = 0;
	m_nLiveCount = 0;
	m_pAnimations = nullptr;
	m_OwnerThread = std::thread::id();
	m_bInitialized = false;
}

SIREditorWidgetHandle SIREditorWidgetTree::getRoot( void ) const noexcept
{
	return m_Root;
}

uint32_t SIREditorWidgetTree::getLiveCount( void ) const noexcept
{
	return m_nLiveCount;
}

void SIREditorWidgetTree::beginTraversal( void ) noexcept
{
	if ( isOwnerThread() ) {
		m_bTraversing = true;
	}
}

void SIREditorWidgetTree::endTraversal( void ) noexcept
{
	if ( isOwnerThread() ) {
		m_bTraversing = false;
	}
}

void SIREditorWidgetTree::setAnimationStore( SIREditorAnimationStore *pAnimations ) noexcept
{
	if ( m_bInitialized && isOwnerThread() && !m_bTraversing ) {
		m_pAnimations = pAnimations;
	}
}

void SIREditorWidgetTree::drawRoot( SIREditorUIFrame& frame ) noexcept
{
	if ( !m_bInitialized || !isOwnerThread() || m_bTraversing || !isLive( m_Root ) ) {
		return;
	}
	SIREditorWidgetTree *pPreviousTree = frame.pTree;
	SIREditorAnimationStore *pPreviousAnimations = frame.pAnimations;
	frame.pTree = this;
	if ( m_pAnimations != nullptr ) {
		m_pAnimations->beginFrame( frame.deltaSeconds );
		frame.pAnimations = m_pAnimations;
	}
	m_bTraversing = true;
	resolve( m_Root )->draw( frame );
	m_bTraversing = false;
	frame.pTree = pPreviousTree;
	frame.pAnimations = pPreviousAnimations;
}

SIREditorWidget *SIREditorWidgetTree::resolve( SIREditorWidgetHandle handle ) noexcept
{
	if ( !isLive( handle ) ) {
		return nullptr;
	}
	return m_pSlots[handle.nSlot].pWidget;
}

const SIREditorWidget *SIREditorWidgetTree::resolveConst( SIREditorWidgetHandle handle ) const noexcept
{
	if ( !isLive( handle ) ) {
		return nullptr;
	}
	return m_pSlots[handle.nSlot].pWidget;
}

SIREditorWidgetTreeResult SIREditorWidgetTree::reparent( SIREditorWidgetHandle child, SIREditorWidgetHandle parent ) noexcept
{
	if ( !m_bInitialized ) {
		return SIREditorWidgetTreeResult::InvalidState;
	}
	if ( !isOwnerThread() ) {
		return SIREditorWidgetTreeResult::WrongThread;
	}
	if ( m_bTraversing ) {
		return SIREditorWidgetTreeResult::TraversalInProgress;
	}
	if ( !isLive( child ) || !isLive( parent ) ) {
		return SIREditorWidgetTreeResult::InvalidHandle;
	}
	if ( child.nSlot == m_Root.nSlot ) {
		return SIREditorWidgetTreeResult::RootMutation;
	}
	const SIREditorWidget *pNewParent = resolveConst( parent );
	if ( pNewParent == nullptr || !pNewParent->canContainChildren() ) {
		return SIREditorWidgetTreeResult::InvalidParent;
	}
	uint32_t nParentDepth = 1;
	SIREditorWidgetHandle ancestor = parent;
	while ( ancestor.isValid() && ancestor.nSlot != m_Root.nSlot ) {
		if ( ancestor.nSlot == child.nSlot ) {
			return SIREditorWidgetTreeResult::Cycle;
		}
		const SIREditorWidgetSlot *pAncestorSlot = m_pSlots + ancestor.nSlot;
		ancestor = pAncestorSlot->parent;
		++nParentDepth;
	}
	if ( ancestor.nSlot == child.nSlot ) {
		return SIREditorWidgetTreeResult::Cycle;
	}
	const uint32_t nSubtreeHeight = getSubtreeHeight( child );
	if ( nSubtreeHeight == 0 || nParentDepth > m_nMaximumDepth || nSubtreeHeight > m_nMaximumDepth - nParentDepth + 1 ) {
		return SIREditorWidgetTreeResult::InvalidParent;
	}
	const SIREditorWidgetSlot *pChildSlot = m_pSlots + child.nSlot;
	if ( pChildSlot->parent.nSlot == parent.nSlot && pChildSlot->parent.nGeneration == parent.nGeneration ) {
		return SIREditorWidgetTreeResult::Ok;
	}
	unlink( child );
	SIREditorWidgetSlot *pMutableChild = m_pSlots + child.nSlot;
	pMutableChild->parent = parent;
	pMutableChild->nextSibling = SIREditorWidgetHandle::invalid();
	linkAsLastChild( parent, child );
	return SIREditorWidgetTreeResult::Ok;
}

SIREditorWidgetTreeResult SIREditorWidgetTree::destroySubtree( SIREditorWidgetHandle node ) noexcept
{
	if ( !m_bInitialized ) {
		return SIREditorWidgetTreeResult::InvalidState;
	}
	if ( !isOwnerThread() ) {
		return SIREditorWidgetTreeResult::WrongThread;
	}
	if ( m_bTraversing ) {
		return SIREditorWidgetTreeResult::TraversalInProgress;
	}
	if ( !isLive( node ) ) {
		return SIREditorWidgetTreeResult::InvalidHandle;
	}
	if ( node.nSlot == m_Root.nSlot ) {
		return SIREditorWidgetTreeResult::RootMutation;
	}
	destroyPostOrder( node );
	return SIREditorWidgetTreeResult::Ok;
}

SIREditorWidgetTreeResult SIREditorWidgetTree::validateCreate( SIREditorWidgetHandle parent, uint64_t nKey, bool bRoot ) const noexcept
{
	if ( !m_bInitialized ) {
		return SIREditorWidgetTreeResult::InvalidState;
	}
	if ( !isOwnerThread() ) {
		return SIREditorWidgetTreeResult::WrongThread;
	}
	if ( m_bTraversing ) {
		return SIREditorWidgetTreeResult::TraversalInProgress;
	}
	if ( nKey == 0 ) {
		return SIREditorWidgetTreeResult::InvalidArgument;
	}
	if ( bRoot ) {
		if ( m_Root.isValid() ) {
			return SIREditorWidgetTreeResult::InvalidState;
		}
	} else {
		if ( !isLive( parent ) ) {
			return SIREditorWidgetTreeResult::InvalidParent;
		}
		const SIREditorWidget *pParent = resolveConst( parent );
		if ( pParent == nullptr || !pParent->canContainChildren() ) {
			return SIREditorWidgetTreeResult::InvalidParent;
		}
		uint32_t nDepth = 1;
		SIREditorWidgetHandle ancestor = parent;
		while ( ancestor.isValid() && ancestor.nSlot != m_Root.nSlot ) {
			const SIREditorWidgetSlot *pAncestor = m_pSlots + ancestor.nSlot;
			ancestor = pAncestor->parent;
			++nDepth;
		}
		if ( nDepth >= m_nMaximumDepth ) {
			return SIREditorWidgetTreeResult::CapacityExceeded;
		}
	}
	for ( uint32_t iSlot = 0; iSlot < m_nCapacity; ++iSlot ) {
		const SIREditorWidgetSlot *pSlot = m_pSlots + iSlot;
		if ( pSlot->pWidget != nullptr && pSlot->pWidget->getKey() == nKey ) {
			return SIREditorWidgetTreeResult::DuplicateKey;
		}
	}
	return SIREditorWidgetTreeResult::Ok;
}

uint32_t SIREditorWidgetTree::findFreeSlot( void ) const noexcept
{
	for ( uint32_t iSlot = 0; iSlot < m_nCapacity; ++iSlot ) {
		const SIREditorWidgetSlot *pSlot = m_pSlots + iSlot;
		if ( pSlot->pWidget == nullptr && !pSlot->bRetired ) {
			return iSlot;
		}
	}
	return UINT32_MAX;
}

bool SIREditorWidgetTree::isLive( SIREditorWidgetHandle handle ) const noexcept
{
	if ( !handle.isValid() || handle.nSlot >= m_nCapacity ) {
		return false;
	}
	const SIREditorWidgetSlot *pSlot = m_pSlots + handle.nSlot;
	return pSlot->pWidget != nullptr && pSlot->nGeneration == handle.nGeneration;
}

bool SIREditorWidgetTree::isOwnerThread( void ) const noexcept
{
	return m_OwnerThread == std::this_thread::get_id();
}

bool SIREditorWidgetTree::canMutateWidget( void ) const noexcept
{
	return m_bInitialized && isOwnerThread() && !m_bTraversing;
}

void SIREditorWidgetTree::linkAsLastChild( SIREditorWidgetHandle parent, SIREditorWidgetHandle child ) noexcept
{
	SIREditorWidgetSlot *pParent = m_pSlots + parent.nSlot;
	SIREditorWidgetSlot *pChild = m_pSlots + child.nSlot;
	if ( pParent->lastChild.isValid() ) {
		SIREditorWidgetSlot *pLast = m_pSlots + pParent->lastChild.nSlot;
		pLast->nextSibling = child;
	} else {
		pParent->firstChild = child;
	}
	pParent->lastChild = child;
	pChild->parent = parent;
}

void SIREditorWidgetTree::drawChildren( SIREditorWidgetHandle parent, SIREditorUIFrame& frame ) noexcept
{
	if ( !isOwnerThread() || !m_bTraversing || !isLive( parent ) ) {
		return;
	}
	SIREditorWidgetHandle child = m_pSlots[parent.nSlot].firstChild;
	while ( child.isValid() ) {
		if ( isLive( child ) ) {
			SIREditorWidgetSlot *pSlot = m_pSlots + child.nSlot;
			SIREditorWidgetHandle nextSibling = pSlot->nextSibling;
			pSlot->pWidget->draw( frame );
			child = nextSibling;
		} else {
			break;
		}
	}
}

void SIREditorWidgetTree::unlink( SIREditorWidgetHandle child ) noexcept
{
	SIREditorWidgetSlot *pChild = m_pSlots + child.nSlot;
	if ( !pChild->parent.isValid() ) {
		return;
	}
	SIREditorWidgetSlot *pParent = m_pSlots + pChild->parent.nSlot;
	SIREditorWidgetHandle previous = SIREditorWidgetHandle::invalid();
	SIREditorWidgetHandle current = pParent->firstChild;
	while ( current.isValid() && current.nSlot != child.nSlot ) {
		previous = current;
		current = ( m_pSlots + current.nSlot )->nextSibling;
	}
	if ( !current.isValid() ) {
		return;
	}
	const SIREditorWidgetHandle next = pChild->nextSibling;
	if ( previous.isValid() ) {
		( m_pSlots + previous.nSlot )->nextSibling = next;
	} else {
		pParent->firstChild = next;
	}
	if ( pParent->lastChild.nSlot == child.nSlot ) {
		pParent->lastChild = previous;
	}
	pChild->parent = SIREditorWidgetHandle::invalid();
	pChild->nextSibling = SIREditorWidgetHandle::invalid();
}

void SIREditorWidgetTree::destroyPostOrder( SIREditorWidgetHandle node ) noexcept
{
	SIREditorWidgetSlot *pSlot = m_pSlots + node.nSlot;
	while ( pSlot->firstChild.isValid() ) {
		destroyPostOrder( pSlot->firstChild );
	}
	unlink( node );
	SIREditorWidget *pWidget = pSlot->pWidget;
	if ( m_pAnimations != nullptr ) {
		m_pAnimations->removeWidget( node );
	}
	void ( *pfnDestroy )( SIREditorWidget *, void *, SIREditorWidgetDeallocateFn ) noexcept = pSlot->pfnDestroy;
	pSlot->pWidget = nullptr;
	pSlot->pfnDestroy = nullptr;
	pSlot->firstChild = SIREditorWidgetHandle::invalid();
	pSlot->lastChild = SIREditorWidgetHandle::invalid();
	pSlot->nextSibling = SIREditorWidgetHandle::invalid();
	pSlot->parent = SIREditorWidgetHandle::invalid();
	if ( pSlot->nGeneration == UINT32_MAX ) {
		pSlot->bRetired = true;
	} else {
		++pSlot->nGeneration;
	}
	--m_nLiveCount;
	pfnDestroy( pWidget, m_pAllocatorContext, m_pfnDeallocate );
	if ( node.nSlot == m_Root.nSlot ) {
		m_Root = SIREditorWidgetHandle::invalid();
	}
}

uint32_t SIREditorWidgetTree::getSubtreeHeight( SIREditorWidgetHandle node ) const noexcept
{
	if ( !isLive( node ) ) {
		return 0;
	}
	const SIREditorWidgetSlot *pSlot = m_pSlots + node.nSlot;
	uint32_t nMaximum = 1;
	SIREditorWidgetHandle child = pSlot->firstChild;
	while ( child.isValid() ) {
		const uint32_t nChildHeight = getSubtreeHeight( child );
		if ( nChildHeight == 0 || nChildHeight == UINT32_MAX ) {
			return 0;
		}
		if ( nChildHeight + 1 > nMaximum ) {
			nMaximum = nChildHeight + 1;
		}
		child = ( m_pSlots + child.nSlot )->nextSibling;
	}
	return nMaximum;
}
