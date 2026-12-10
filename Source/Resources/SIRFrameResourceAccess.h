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

#ifndef __SIR_FRAME_RESOURCE_ACCESS_H__
#define __SIR_FRAME_RESOURCE_ACCESS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on
#include <Resources/SIRResourceGraph.h>
#include <Core/Jobs/SIRTaskGraph.h>
#include <Core/Containers/Views/SIRSpan.h>
#include <new>

enum class SIRFrameAccessMode : uint8_t
{
	Read,
	Write
};

enum class SIRFrameAccessType : uint8_t
{
	Read,
	ReadVersion,
	ReadSnapshot,
	ReadPrevious,
	ReadProduced,
	Write,
	Modify,
	ExclusiveRead,
	ExclusiveWrite,
	ExclusiveReadRange,
	ExclusiveWriteRange
};

// Byte interval relative to a registered external CPU memory region.
struct SIRFrameResourceRange
{
	uint64_t m_offset = 0;
	uint64_t m_size = 0;
};

// Immutable hot resource record. Selector is an explicit version, producer ID,
// or index into the plan's auxiliary payload array, according to the kind.
// Fixed-backed writes use UINT64_MAX and never access an auxiliary record.
struct SIRCompiledFrameResourceAccess
{
	using Mode = SIRFrameAccessMode;
	using Kind = SIRFrameAccessType;

	SIRResourceHandle m_handle{};
	const void *m_pTypeTag = nullptr;
	uint64_t m_nSelector = 0;
	Kind m_eKind = Kind::Read;
	bool m_bRegenerateOutput = false;

	constexpr Mode mode( void ) const noexcept;
	constexpr bool isExclusive( void ) const noexcept;
	constexpr bool isSnapshot( void ) const noexcept;
	constexpr bool isPrevious( void ) const noexcept;
	constexpr bool isRange( void ) const noexcept;
	constexpr uint64_t version( void ) const noexcept;
	constexpr uint32_t producer( void ) const noexcept;
	constexpr bool isModify( void ) const noexcept;
};

constexpr SIRFrameAccessMode SIRCompiledFrameResourceAccess::mode( void ) const noexcept
{
	const bool bWrite = m_eKind == Kind::Write || m_eKind == Kind::Modify;
	const bool bExclusiveWrite = m_eKind == Kind::ExclusiveWrite || m_eKind == Kind::ExclusiveWriteRange;
	return bWrite || bExclusiveWrite ? Mode::Write : Mode::Read;
}

constexpr bool SIRCompiledFrameResourceAccess::isExclusive( void ) const noexcept
{
	return m_eKind >= Kind::ExclusiveRead && m_eKind <= Kind::ExclusiveWriteRange;
}

constexpr bool SIRCompiledFrameResourceAccess::isSnapshot( void ) const noexcept
{
	return m_eKind == Kind::ReadSnapshot || m_eKind == Kind::ReadPrevious;
}

constexpr bool SIRCompiledFrameResourceAccess::isPrevious( void ) const noexcept
{
	return m_eKind == Kind::ReadPrevious;
}

constexpr bool SIRCompiledFrameResourceAccess::isRange( void ) const noexcept
{
	return m_eKind == Kind::ExclusiveReadRange || m_eKind == Kind::ExclusiveWriteRange;
}

constexpr uint64_t SIRCompiledFrameResourceAccess::version( void ) const noexcept
{
	return m_eKind == Kind::ReadVersion || m_eKind == Kind::ReadSnapshot ? m_nSelector : 0;
}

constexpr uint32_t SIRCompiledFrameResourceAccess::producer( void ) const noexcept
{
	return m_eKind == Kind::ReadProduced ? static_cast<uint32_t>( m_nSelector ) : UINT32_MAX;
}

constexpr bool SIRCompiledFrameResourceAccess::isModify( void ) const noexcept
{
	return m_eKind == Kind::Modify;
}

// Registration-time access description. The compiler copies its common fields
// into the contiguous hot array and stores only used factory/external payloads.
struct SIRFrameResourceAccess
{
	using Mode = SIRFrameAccessMode;
	using Range = SIRFrameResourceRange;
	using Kind = SIRFrameAccessType;

	// Optional factory and its caller-owned argument for dynamic representations.
	struct FactoryData
	{
		SIRResourceGraph::Factory m_pFactory;
		void *m_pContext;
	};

	// External CPU memory region, identified by a stable key and a bounded range.
	struct ExclusiveData
	{
		void *m_pData;
		SIRTaskGraphResourceKey m_key;
		Range m_range;
		uint64_t m_nExtent;
	};

	// Storage shared by the two uncommon operations; active member is selected by kind.
	union Payload
	{
		FactoryData m_factory{ nullptr, nullptr };
		ExclusiveData m_exclusive;
	};

	template <class T>
	static SIRFrameResourceAccess exclusive( T *pState, SIRTaskGraphResourceKey key, Mode eMode ) noexcept;
	static SIRFrameResourceAccess exclusiveRange( SIRSpan<uint8_t> bytes, SIRTaskGraphResourceKey key, Range range, Mode eMode ) noexcept;
	template <class T>
	static SIRFrameResourceAccess read( SIRResourceHandle handle, uint64_t nVersion = 0 ) noexcept;
	template <class T>
	static SIRFrameResourceAccess snapshot( SIRResourceHandle handle, uint64_t nVersion = 0 ) noexcept;
	template <class T>
	static SIRFrameResourceAccess readPrevious( SIRResourceHandle handle ) noexcept;
	template <class T>
	static SIRFrameResourceAccess readProduced( SIRResourceHandle handle, uint32_t iProducer ) noexcept;
	template <class T>
	static SIRFrameResourceAccess writeFixed( SIRResourceHandle handle, bool bModify = false ) noexcept;
	template <class T>
	static SIRFrameResourceAccess write( SIRResourceHandle handle, SIRResourceGraph::Factory pFactory, void *pContext = nullptr, bool bModify = false ) noexcept;

private:
	friend class SIRFrameExecutionPlan;
	SIRCompiledFrameResourceAccess m_access{};
	Payload m_payload{};
};

template <class T>
SIRFrameResourceAccess SIRFrameResourceAccess::exclusive( T *pState, SIRTaskGraphResourceKey key, Mode eMode ) noexcept
{
	SIRFrameResourceAccess access;
	access.m_access.m_eKind = eMode == Mode::Read ? Kind::ExclusiveRead : Kind::ExclusiveWrite;
	access.m_access.m_pTypeTag = SIRResourceGraph::typeTag<T>();
	new ( &access.m_payload.m_exclusive ) ExclusiveData{ pState, key, { 0, sizeof( T ) }, sizeof( T ) };
	return access;
}

SIR_FORCEINLINE SIRFrameResourceAccess SIRFrameResourceAccess::exclusiveRange( SIRSpan<uint8_t> bytes, SIRTaskGraphResourceKey key, Range range, Mode eMode ) noexcept
{
	SIRFrameResourceAccess access = exclusive( bytes.data(), key, eMode );
	access.m_access.m_eKind = eMode == Mode::Read ? Kind::ExclusiveReadRange : Kind::ExclusiveWriteRange;
	access.m_payload.m_exclusive.m_nExtent = bytes.size();
	access.m_payload.m_exclusive.m_range = range;
	return access;
}

template <class T>
SIRFrameResourceAccess SIRFrameResourceAccess::read( SIRResourceHandle handle, uint64_t nVersion ) noexcept
{
	SIRFrameResourceAccess access;
	access.m_access.m_handle = handle;
	access.m_access.m_pTypeTag = SIRResourceGraph::typeTag<T>();
	access.m_access.m_eKind = nVersion ? Kind::ReadVersion : Kind::Read;
	access.m_access.m_nSelector = nVersion;
	return access;
}

template <class T>
SIRFrameResourceAccess SIRFrameResourceAccess::snapshot( SIRResourceHandle handle, uint64_t nVersion ) noexcept
{
	SIRFrameResourceAccess access = read<T>( handle, nVersion );
	access.m_access.m_eKind = Kind::ReadSnapshot;
	return access;
}

template <class T>
SIRFrameResourceAccess SIRFrameResourceAccess::readPrevious( SIRResourceHandle handle ) noexcept
{
	SIRFrameResourceAccess access = read<T>( handle );
	access.m_access.m_eKind = Kind::ReadPrevious;
	return access;
}

template <class T>
SIRFrameResourceAccess SIRFrameResourceAccess::readProduced( SIRResourceHandle handle, uint32_t iProducer ) noexcept
{
	SIRFrameResourceAccess access = read<T>( handle );
	access.m_access.m_eKind = Kind::ReadProduced;
	access.m_access.m_nSelector = iProducer;
	return access;
}

template <class T>
SIRFrameResourceAccess SIRFrameResourceAccess::writeFixed( SIRResourceHandle handle, bool bModify ) noexcept
{
	return write<T>( handle, nullptr, nullptr, bModify );
}

template <class T>
SIRFrameResourceAccess SIRFrameResourceAccess::write( SIRResourceHandle handle, SIRResourceGraph::Factory pFactory, void *pContext, bool bModify ) noexcept
{
	SIRFrameResourceAccess access = read<T>( handle );
	access.m_access.m_eKind = bModify ? Kind::Modify : Kind::Write;
	access.m_access.m_nSelector = UINT64_MAX;
	new ( &access.m_payload.m_factory ) FactoryData{ pFactory, pContext };
	return access;
}

#endif // __SIR_FRAME_RESOURCE_ACCESS_H__
