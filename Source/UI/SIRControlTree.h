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

#ifndef __SIR_CONTROL_TREE_H__
#define __SIR_CONTROL_TREE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

enum class SIRUIResult : uint8_t
{
	UiOk = 0,
	UiInvalidArgument = 1,
	UiNotInitialized = 2,
	UiStaleHandle = 3,
	UiOutOfCapacity = 4,
	UiInvalidLayout = 5
};

enum class SIRUILayout : uint8_t
{
	UiLayoutAbsolute = 0,
	UiLayoutVertical = 1
};

enum class SIRUIInputType : uint8_t
{
	UiInputPointerDown = 1,
	UiInputPointerMove = 2,
	UiInputKeyDown = 3
};

struct SIRUIRect
{
	int32_t iX;
	int32_t iY;
	uint32_t nWidth;
	uint32_t nHeight;
};

struct SIRUIHandle
{
	uint32_t iSlot;
	uint32_t nGeneration;
};

struct SIRUIInput
{
	SIRUIInputType eType;
	int32_t iX;
	int32_t iY;
	uint32_t nKey;
};

struct SIRUIControl
{
	SIRUIRect requested;
	SIRUIRect bounds;
	SIRUIRect clip;
	uint32_t iParent;
	uint32_t iFirstChild;
	uint32_t iLastChild;
	uint32_t iNextSibling;
	uint32_t nGeneration;
	SIRUILayout eLayout;
	bool bLive;
	bool bVisible;
	bool bFocusable;
	bool bClipChildren;
};

// Retained first-party UI tree. Handles never expose Godot Control or SIRNode;
// screen-space rectangles are layout results, not a second math library.
// The caller owns every slot and the DFS scratch array.
class SIRControlTree
{
private:
	SIRUIControl *m_pControls = nullptr;
	uint32_t *m_pStack = nullptr;
	uint32_t m_nCapacity = 0;
	uint32_t m_nCount = 0;
	SIRUIHandle m_Focus{};
	uint64_t m_nLayoutEpoch = 0;
	uint64_t m_nPaintEpoch = 0;

	bool isValid( const SIRUIHandle& handle ) const noexcept;
	static bool contains( const SIRUIRect& bounds, int32_t iX, int32_t iY ) noexcept;
	static SIRUIRect intersection( const SIRUIRect& a, const SIRUIRect& b ) noexcept;

public:
	SIRUIResult initialize( SIRUIControl *pControls, uint32_t *pStack, uint32_t nCapacity ) noexcept;
	void shutdown( void ) noexcept;
	SIRUIResult create(
		const SIRUIHandle *pParent,
		const SIRUIRect& requested,
		SIRUILayout eLayout,
		bool bFocusable,
		bool bClipChildren,
		SIRUIHandle *pOutHandle
	) noexcept;
	SIRUIResult remove( SIRUIHandle handle ) noexcept;
	SIRUIResult setVisible( SIRUIHandle handle, bool bVisible ) noexcept;
	SIRUIResult setRequestedRect( SIRUIHandle handle, const SIRUIRect& requested ) noexcept;
	SIRUIResult layout( const SIRUIRect& viewport ) noexcept;
	SIRUIResult hitTest( int32_t iX, int32_t iY, SIRUIHandle *pOutHandle ) noexcept;
	SIRUIResult dispatch( const SIRUIInput& input, SIRUIHandle *pTarget ) noexcept;
	SIRUIResult getBounds( SIRUIHandle handle, SIRUIRect *pOutBounds ) const noexcept;
	SIRUIHandle getFocus( void ) const noexcept;
	uint64_t getLayoutEpoch( void ) const noexcept;
	uint64_t getPaintEpoch( void ) const noexcept;
	uint32_t getCount( void ) const noexcept;
};

#endif // __SIR_CONTROL_TREE_H__
