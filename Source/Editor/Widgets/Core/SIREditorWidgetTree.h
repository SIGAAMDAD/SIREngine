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

#ifndef __SIR_EDITOR_WIDGET_TREE_H__
#define __SIR_EDITOR_WIDGET_TREE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIREditorLayoutWidget.h"
#include "SIREditorRootWidget.h"
#include "SIREditorWidgetFrame.h"
#include <Editor/Widgets/Dialogs/SIREditorDialog.h>
#include <Editor/Widgets/Panels/SIREditorPanel.h>
#include <Editor/Widgets/Shell/SIREditorDockspaceWidget.h>
#include <Editor/Widgets/Shell/SIREditorMenuBar.h>
#include <Editor/Widgets/Shell/SIREditorStatusBar.h>
#include <Editor/Widgets/Shell/SIREditorToolbar.h>

#include <stddef.h>
#include <stdint.h>
#include <new>
#include <type_traits>
#include <thread>
#include <utility>

enum class SIREditorWidgetTreeResult : uint32_t
{
	Ok = 0,
	InvalidState,
	InvalidArgument,
	CapacityExceeded,
	DuplicateKey,
	InvalidHandle,
	InvalidParent,
	Cycle,
	RootMutation,
	TraversalInProgress,
	WrongThread,
	AllocationFailed
};

typedef void *( *SIREditorWidgetAllocateFn )( void *pContext, size_t nBytes, size_t nAlignment ) noexcept;
typedef void ( *SIREditorWidgetDeallocateFn )( void *pContext, void *pMemory, size_t nBytes, size_t nAlignment ) noexcept;

struct SIREditorWidgetTreeDesc
{
	uint32_t nCapacity;
	uint32_t nMaximumDepth;
	void *pAllocatorContext;
	SIREditorWidgetAllocateFn pfnAllocate;
	SIREditorWidgetDeallocateFn pfnDeallocate;
};

struct SIREditorWidgetSlot
{
	SIREditorWidget *pWidget;
	SIREditorWidgetHandle parent;
	SIREditorWidgetHandle firstChild;
	SIREditorWidgetHandle lastChild;
	SIREditorWidgetHandle nextSibling;
	uint32_t nGeneration;
	bool bRetired;
	void ( *pfnDestroy )( SIREditorWidget *, void *, SIREditorWidgetDeallocateFn ) noexcept;
};

class SIREditorWidgetTree
{
public:
	SIREditorWidgetTree( void ) noexcept;
	SIREditorWidgetTree( const SIREditorWidgetTree& ) = delete;
	SIREditorWidgetTree( SIREditorWidgetTree&& ) = delete;
	~SIREditorWidgetTree( void ) noexcept;

	SIREditorWidgetTreeResult initialize( const SIREditorWidgetTreeDesc& desc ) noexcept;
	void shutdown( void ) noexcept;
	SIREditorWidgetHandle getRoot( void ) const noexcept;
	uint32_t getLiveCount( void ) const noexcept;
	void beginTraversal( void ) noexcept;
	void endTraversal( void ) noexcept;
	void setAnimationStore( SIREditorAnimationStore *pAnimations ) noexcept;
	void drawRoot( SIREditorUIFrame& frame ) noexcept;
	SIREditorWidget *resolve( SIREditorWidgetHandle handle ) noexcept;
	const SIREditorWidget *resolveConst( SIREditorWidgetHandle handle ) const noexcept;
	SIREditorWidgetTreeResult reparent( SIREditorWidgetHandle child, SIREditorWidgetHandle parent ) noexcept;
	SIREditorWidgetTreeResult destroySubtree( SIREditorWidgetHandle node ) noexcept;

	template <typename T, typename... TArgs>
	SIREditorWidgetTreeResult createRoot( uint64_t nKey, SIREditorWidgetHandle& rOut, TArgs&&...args ) noexcept
	{
		static_assert( std::is_base_of<SIREditorWidget, T>::value, "widget type must derive from SIREditorWidget" );
		static_assert( std::is_default_constructible<T>::value || sizeof...( TArgs ) != 0, "widget constructor arguments are required" );
		return createTyped<T>( SIREditorWidgetHandle::invalid(), nKey, true, rOut, std::forward<TArgs>( args )... );
	}

	template <typename T, typename... TArgs>
	SIREditorWidgetTreeResult create( SIREditorWidgetHandle parent, uint64_t nKey, SIREditorWidgetHandle& rOut, TArgs&&...args ) noexcept
	{
		static_assert( std::is_base_of<SIREditorWidget, T>::value, "widget type must derive from SIREditorWidget" );
		static_assert( std::is_default_constructible<T>::value || sizeof...( TArgs ) != 0, "widget constructor arguments are required" );
		return createTyped<T>( parent, nKey, false, rOut, std::forward<TArgs>( args )... );
	}

private:
	friend class SIREditorContainerWidget;
	friend class SIREditorWidget;

	template <typename T>
	static void destroyTyped( SIREditorWidget *pWidget, void *pAllocatorContext, SIREditorWidgetDeallocateFn pfnDeallocate ) noexcept
	{
		T *pTyped = static_cast<T *>( pWidget );
		pTyped->~T();
		pfnDeallocate( pAllocatorContext, pTyped, sizeof( T ), alignof( T ) );
	}

	template <typename T, typename... TArgs>
	SIREditorWidgetTreeResult createTyped( SIREditorWidgetHandle parent, uint64_t nKey, bool bRoot, SIREditorWidgetHandle& rOut, TArgs&&...args ) noexcept
	{
		const SIREditorWidgetTreeResult eReady = validateCreate( parent, nKey, bRoot );
		if ( eReady != SIREditorWidgetTreeResult::Ok ) {
			return eReady;
		}
		const uint32_t nSlot = findFreeSlot();
		if ( nSlot == UINT32_MAX ) {
			return SIREditorWidgetTreeResult::CapacityExceeded;
		}
		void *pMemory = m_pfnAllocate( m_pAllocatorContext, sizeof( T ), alignof( T ) );
		if ( pMemory == nullptr ) {
			return SIREditorWidgetTreeResult::AllocationFailed;
		}
		T *pWidget = nullptr;
		try {
			pWidget = new ( pMemory ) T( std::forward<TArgs>( args )... );
		} catch ( ... ) {
			m_pfnDeallocate( m_pAllocatorContext, pMemory, sizeof( T ), alignof( T ) );
			return SIREditorWidgetTreeResult::AllocationFailed;
		}
		SIREditorWidgetSlot *pSlot = m_pSlots + nSlot;
		pSlot->pWidget = pWidget;
		pSlot->parent = parent;
		pSlot->firstChild = SIREditorWidgetHandle::invalid();
		pSlot->lastChild = SIREditorWidgetHandle::invalid();
		pSlot->nextSibling = SIREditorWidgetHandle::invalid();
		pWidget->m_Handle = { nSlot, pSlot->nGeneration };
		pWidget->m_pOwnerTree = this;
		pWidget->m_nKey = nKey;
		pSlot->pfnDestroy = destroyTyped<T>;
		if ( bRoot ) {
			m_Root = pWidget->m_Handle;
		} else {
			linkAsLastChild( parent, pWidget->m_Handle );
		}
		++m_nLiveCount;
		rOut = pWidget->m_Handle;
		return SIREditorWidgetTreeResult::Ok;
	}

	SIREditorWidgetTreeResult validateCreate( SIREditorWidgetHandle parent, uint64_t nKey, bool bRoot ) const noexcept;
	uint32_t findFreeSlot( void ) const noexcept;
	bool isLive( SIREditorWidgetHandle handle ) const noexcept;
	bool isOwnerThread( void ) const noexcept;
	bool canMutateWidget( void ) const noexcept;
	void linkAsLastChild( SIREditorWidgetHandle parent, SIREditorWidgetHandle child ) noexcept;
	void unlink( SIREditorWidgetHandle child ) noexcept;
	void destroyPostOrder( SIREditorWidgetHandle node ) noexcept;
	uint32_t getSubtreeHeight( SIREditorWidgetHandle node ) const noexcept;
	void drawChildren( SIREditorWidgetHandle parent, SIREditorUIFrame& frame ) noexcept;

	SIREditorWidgetSlot *m_pSlots;
	uint32_t m_nCapacity;
	SIREditorWidgetHandle m_Root;
	void *m_pAllocatorContext;
	SIREditorWidgetAllocateFn m_pfnAllocate;
	SIREditorWidgetDeallocateFn m_pfnDeallocate;
	uint32_t m_nMaximumDepth;
	uint32_t m_nLiveCount;
	SIREditorAnimationStore *m_pAnimations;
	std::thread::id m_OwnerThread;
	bool m_bInitialized;
	bool m_bTraversing;
};

#endif // __SIR_EDITOR_WIDGET_TREE_H__
