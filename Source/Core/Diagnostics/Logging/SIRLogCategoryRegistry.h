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
#include <Core/Containers/Detail/SIRConcurrentStorage.h>

// Static category definitions must outlive this registry. Mutations of the
// registry are lifecycle-only; changing atomic thresholds is concurrent-safe.
struct SIRIniEntry;

class SIRLogCategoryRegistry final
{
public:
	explicit SIRLogCategoryRegistry( const SIRContainerAllocator *pAllocator ) noexcept
		: m_Categories( pAllocator )
	{
	}

	bool initialize( uint32_t nCapacity ) noexcept;
	void clear( void ) noexcept;
	SIR_NODISCARD SIRLogCategoryBase *find( SIRStringView name ) const noexcept;
	SIR_NODISCARD bool setSeverity( SIRStringView name, SIRLogSeverity eSeverity ) const noexcept;
	void setGlobal( SIRLogSeverity eSeverity ) noexcept;
	void reset( void ) noexcept;
	SIR_NODISCARD bool applyIni( SIRSpan<const SIRIniEntry> entries ) noexcept;
	SIR_NODISCARD bool applyCommands( SIRStringView commands, bool bBoot = false ) noexcept;
	SIR_NODISCARD bool setSeverity( SIRStringView name, SIRStringView value ) noexcept;

	SIR_NODISCARD constexpr uint32_t getCount( void ) const noexcept;
	SIR_NODISCARD constexpr const SIRLogCategoryBase *get( uint32_t nIndex ) const noexcept;

private:
	bool applyToken( SIRStringView name, SIRStringView value, bool bBoot ) noexcept;

	SIRConcurrentStorage<SIRLogCategoryBase *> m_Categories;
	uint32_t m_nCount{};
};

SIR_FORCEINLINE constexpr uint32_t SIRLogCategoryRegistry::getCount( void ) const noexcept
{
	return m_nCount;
}

SIR_FORCEINLINE constexpr const SIRLogCategoryBase *SIRLogCategoryRegistry::get( uint32_t nIndex ) const noexcept
{
	return nIndex < m_nCount ? m_Categories[nIndex] : nullptr;
}

#endif // __SIR_LOG_CATEGORY_REGISTRY_H__
