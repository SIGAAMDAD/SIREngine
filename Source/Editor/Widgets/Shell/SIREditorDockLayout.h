/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til
===========================================================================
*/
#ifndef __SIR_EDITOR_DOCK_LAYOUT_H__
#define __SIR_EDITOR_DOCK_LAYOUT_H__
#include <Core/SIRPCH.h>
// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif
// clang-format on
#include <UI/SIRControlTree.h>

enum SIREditorDockResult : uint32_t
{
	EditorDockOk = 0,
	EditorDockNotInitialized,
	EditorDockInvalidArgument,
	EditorDockCapacityExceeded,
	EditorDockTooSmall,
	EditorDockNotFound
};

enum SIREditorDockSplitKind : uint32_t
{
	EditorDockSplitHorizontal = 0,
	EditorDockSplitVertical
};

enum SIREditorDockNodeKind : uint32_t
{
	EditorDockNodeUnused = 0,
	EditorDockNodePanel,
	EditorDockNodeSplit
};

struct SIREditorDockNode
{
	SIRUIRect bounds;
	uint32_t nPanelId;
	uint32_t nFirstChild;
	uint32_t nSecondChild;
	uint16_t nRatioPermille;
	uint8_t eKind;
	uint8_t eSplit;
};

class SIREditorDockLayout final
{
public:
	SIREditorDockLayout( void ) noexcept;
	SIREditorDockLayout( const SIREditorDockLayout& ) = delete;
	SIREditorDockLayout( SIREditorDockLayout&& ) = delete;
	SIREditorDockResult initialize( SIREditorDockNode *pNodes, uint32_t *pStack, uint32_t nCapacity ) noexcept;
	void shutdown( void ) noexcept;
	SIREditorDockResult createPanel( uint32_t nPanelId, uint32_t *pOutNode ) noexcept;
	SIREditorDockResult split( uint32_t nNode, SIREditorDockSplitKind eSplit, uint16_t nRatioPermille, uint32_t nNewPanelId ) noexcept;
	SIREditorDockResult layout( SIRUIRect bounds, uint32_t nMinimumPanelSize ) noexcept;
	SIREditorDockResult getPanelBounds( uint32_t nPanelId, SIRUIRect *pOutBounds ) const noexcept;
	uint32_t getNodeCount( void ) const noexcept;
	uint32_t getRoot( void ) const noexcept;

private:
	bool hasPanel( uint32_t nPanelId ) const noexcept;
	uint32_t findFreeNode( void ) const noexcept;
	SIREditorDockNode *m_pNodes;
	uint32_t *m_pStack;
	uint32_t m_nCapacity;
	uint32_t m_nNodeCount;
	uint32_t m_nRoot;
	bool m_bInitialized;
};
#endif
