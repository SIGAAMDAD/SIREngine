/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.
===========================================================================
*/

#ifndef __SIR_EDITOR_SEARCH_SERVICE_H__
#define __SIR_EDITOR_SEARCH_SERVICE_H__
#include <Core/SIRPCH.h>
// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif
// clang-format on
#include "SIREditorServiceTypes.h"

class SIREditorSearchService final
{
public:
	SIREditorSearchService( void ) noexcept;
	SIREditorServiceResult initialize( uint64_t nProjectEpoch, SIREditorSearchHit *pHits, uint32_t nCapacity ) noexcept;
	void shutdown( void ) noexcept;
	// Terms are implicitly ANDed. A leading '-' negates a term, and double quotes preserve spaces.
	// Use ':' for the field default, '=' for exact, '^=' for prefix, and '~=' for contains.
	// Size, dimensions, and modified dates accept '<', '<=', '>', and '>='.
	// On failure, query retains its last valid value. The optional diagnostic reports a byte offset.
	SIREditorServiceResult parse( const char *pszText, SIREditorSearchQuery& query, SIREditorSearchParseError *pError = nullptr ) const noexcept;
	SIREditorServiceResult start(
		const SIREditorSearchQuery& query,
		uint32_t nScope,
		uint32_t nLimit,
		uint64_t nSourceRevision,
		SIREditorSearchRequest& request
	) noexcept;
	SIREditorServiceResult cancel( uint64_t nRequestId ) noexcept;
	SIREditorServiceResult accept( const SIREditorSearchResult& result ) noexcept;
	const SIREditorSearchHit *results( uint32_t *pOutCount, bool *pOutComplete ) const noexcept;
	uint64_t getProviderGeneration( void ) const noexcept;

private:
	uint64_t m_nProjectEpoch;
	uint64_t m_nProviderGeneration;
	uint64_t m_nNextRequestId;
	uint64_t m_nActiveRequestId;
	uint64_t m_nActiveRevision;
	SIREditorSearchHit *m_pHits;
	uint32_t m_nCapacity;
	uint32_t m_nHitCount;
	bool m_bComplete;
};
#endif
