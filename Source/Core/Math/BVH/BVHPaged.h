/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================
*/

#ifndef __SIR_BVH_PAGED_H__
#define __SIR_BVH_PAGED_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Math/BVH/SIRBVHPage.h>

// PagedView is a non-owning, immutable snapshot over paged BVH storage. It
// exposes safe counts, root/empty checks, and descriptor validation without
// changing the underlying layout.
class SIRPagedView final
{
public:
	explicit SIRPagedView( void ) noexcept = default;
	explicit SIRPagedView( const SIRBVHPagedView& rView ) noexcept;
	explicit SIRPagedView( const SIRPagedView& ) noexcept = delete;
	explicit SIRPagedView( SIRPagedView&& ) noexcept = delete;
	~SIRPagedView() noexcept = default;

	SIRPagedView& operator=( const SIRPagedView& ) noexcept = delete;
	SIRPagedView& operator=( SIRPagedView&& ) noexcept = delete;

	[[nodiscard]] bool isEmpty( void ) const noexcept;
	[[nodiscard]] bool hasRoot( void ) const noexcept;
	[[nodiscard]] uint32_t pageCount( void ) const noexcept;
	[[nodiscard]] uint32_t rootPage( void ) const noexcept;
	[[nodiscard]] bool isValid( void ) const noexcept;
	[[nodiscard]] const SIRBVHPagedView& raw( void ) const noexcept;

private:
	SIRBVHPagedView m_View{};
};

// PagedStorage encapsulates caller-owned backing buffers for a paged BVH.
// The tree owns descriptors and state; the backing memory remains caller-owned
// and must outlive the storage.
class SIRPagedStorage final
{
public:
	explicit SIRPagedStorage( void ) noexcept = default;
	explicit SIRPagedStorage( SIRMathRange<uint8_t> bytes,
	                          SIRMathRange<SIRBVHPageView> pages,
	                          uint32_t iRootPage,
	                          uint32_t nUsedBytes,
	                          uint32_t nUsedPages ) noexcept;
	explicit SIRPagedStorage( const SIRPagedStorage& ) noexcept = delete;
	explicit SIRPagedStorage( SIRPagedStorage&& ) noexcept = delete;
	~SIRPagedStorage() noexcept = default;

	SIRPagedStorage& operator=( const SIRPagedStorage& ) noexcept = delete;
	SIRPagedStorage& operator=( SIRPagedStorage&& ) noexcept = delete;

	[[nodiscard]] SIRBVHPagedStorage& raw( void ) noexcept;
	[[nodiscard]] const SIRBVHPagedStorage& raw( void ) const noexcept;

private:
	SIRBVHPagedStorage m_Storage{};
};

SIR_FORCEINLINE SIRPagedView::SIRPagedView( const SIRBVHPagedView& rView ) noexcept
	: m_View( rView )
{
}

[[nodiscard]] SIR_FORCEINLINE bool SIRPagedView::isEmpty( void ) const noexcept
{
	return m_View.pages.pData == nullptr || m_View.pages.nCount == 0;
}

[[nodiscard]] SIR_FORCEINLINE bool SIRPagedView::hasRoot( void ) const noexcept
{
	return m_View.iRootPage != SIR_BVH_PAGE_INVALID;
}

[[nodiscard]] SIR_FORCEINLINE uint32_t SIRPagedView::pageCount( void ) const noexcept
{
	return m_View.pages.nCount;
}

[[nodiscard]] SIR_FORCEINLINE uint32_t SIRPagedView::rootPage( void ) const noexcept
{
	return m_View.iRootPage;
}

[[nodiscard]] SIR_FORCEINLINE bool SIRPagedView::isValid( void ) const noexcept
{
	if ( m_View.pages.pData == nullptr ) {
		return false;
	}
	if ( m_View.iRootPage == SIR_BVH_PAGE_INVALID ) {
		return m_View.pages.nCount == 0;
	}
	return m_View.iRootPage < m_View.pages.nCount;
}

[[nodiscard]] SIR_FORCEINLINE const SIRBVHPagedView& SIRPagedView::raw( void ) const noexcept
{
	return m_View;
}

SIR_FORCEINLINE SIRPagedStorage::SIRPagedStorage( SIRMathRange<uint8_t> bytes,
                                                  SIRMathRange<SIRBVHPageView> pages,
                                                  uint32_t iRootPage,
                                                  uint32_t nUsedBytes,
                                                  uint32_t nUsedPages ) noexcept
	: m_Storage{ bytes, pages, iRootPage, nUsedBytes, nUsedPages }
{
}

[[nodiscard]] SIR_FORCEINLINE SIRBVHPagedStorage& SIRPagedStorage::raw( void ) noexcept
{
	return m_Storage;
}

[[nodiscard]] SIR_FORCEINLINE const SIRBVHPagedStorage& SIRPagedStorage::raw( void ) const noexcept
{
	return m_Storage;
}

#endif // __SIR_BVH_PAGED_H__
