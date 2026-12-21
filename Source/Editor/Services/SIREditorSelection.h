/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.
===========================================================================
*/

#ifndef __SIR_EDITOR_SELECTION_H__
#define __SIR_EDITOR_SELECTION_H__
#include <Core/SIRPCH.h>
// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif
// clang-format on
#include "SIREditorServiceTypes.h"

enum class SIREditorSelectionMode : uint32_t
{
	Replace = 0,
	Add,
	Toggle
};

struct SIREditorSelectionSnapshot
{
	SIREditorObjectKey *pKeys;
	uint32_t nCapacity;
	uint32_t nCount;
	uint64_t nRevision;
};

class SIREditorSelection final
{
public:
	SIREditorSelection( void ) noexcept;
	SIREditorServiceResult initialize(
		uint64_t nProjectEpoch,
		SIREditorObjectKey *pKeys,
		SIREditorObjectKey *pScratch,
		uint32_t nCapacity,
		SIREditorSelectionSnapshot *pHistory,
		uint32_t nHistoryCapacity
	) noexcept;
	void shutdown( void ) noexcept;
	SIREditorServiceResult select( const SIREditorObjectKey *pKeys, uint32_t nCount, SIREditorSelectionMode mode, uint64_t nRevision ) noexcept;
	SIREditorServiceResult clear( uint64_t nRevision ) noexcept;
	SIREditorServiceResult navigate( int32_t nDelta ) noexcept;
	const SIREditorObjectKey *view( uint32_t *pOutCount, uint64_t *pOutRevision ) const noexcept;
	uint32_t getCount( void ) const noexcept;

private:
	bool sameKey( const SIREditorObjectKey& left, const SIREditorObjectKey& right ) const noexcept;
	int32_t findKey( const SIREditorObjectKey& key ) const noexcept;
	void saveHistory( uint64_t nRevision ) noexcept;
	SIREditorObjectKey *m_pKeys;
	SIREditorObjectKey *m_pScratch;
	uint64_t m_nProjectEpoch;
	uint32_t m_nCapacity;
	uint32_t m_nCount;
	SIREditorSelectionSnapshot *m_pHistory;
	uint32_t m_nHistoryCapacity;
	uint32_t m_nHistoryCount;
	uint32_t m_nHistoryCursor;
	uint64_t m_nRevision;
};
#endif
