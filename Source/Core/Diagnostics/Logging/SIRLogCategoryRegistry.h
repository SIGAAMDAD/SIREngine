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

#ifndef __SIR_LOG_CATEGORY_REGISTRY_H__
#define __SIR_LOG_CATEGORY_REGISTRY_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Diagnostics/Logging/SIRLogCategory.h>
#include <Core/Containers/Detail/SIRConcurrentRingOps.h>
// Static category definitions must outlive this registry. Mutations of the
// registry are lifecycle-only; changing atomic thresholds is concurrent-safe.
struct SIRIniEntry;
class SIRLogCategoryRegistry final
{
public:
	explicit SIRLogCategoryRegistry( const SIRContainerAllocator *pAllocator ) noexcept : m_Categories( pAllocator ) {}
	bool initialize( uint32_t nCapacity ) noexcept;
	void clear() noexcept;
	SIRLogCategoryBase *find( SIRStringView name ) const noexcept;
	bool setSeverity( SIRStringView name, SIRLogSeverity eSeverity ) noexcept;
	void setGlobal( SIRLogSeverity eSeverity ) noexcept;
	void reset() noexcept;
	bool applyIni( SIRSpan<const SIRIniEntry> entries ) noexcept;
	bool applyCommands( SIRStringView commands, bool bBoot = false ) noexcept;
	bool setSeverity( SIRStringView name, SIRStringView value ) noexcept;
	uint32_t getCount() const noexcept { return m_nCount; }
	const SIRLogCategoryBase *get( uint32_t i ) const noexcept { return i < m_nCount ? m_Categories[i] : nullptr; }
private:
	bool applyToken( SIRStringView name, SIRStringView value, bool bBoot ) noexcept;
	SIRConcurrentStorage<SIRLogCategoryBase *> m_Categories;
	uint32_t m_nCount{};
};
#endif // __SIR_LOG_CATEGORY_REGISTRY_H__
