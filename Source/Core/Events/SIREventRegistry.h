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

#ifndef __SIR_EVENTREGISTRY_H__
#define __SIR_EVENTREGISTRY_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Strings/SIRFixedString.h>
// clang-format on

#include <Core/Events/SIREventTypes.h>
#include <Core/Platform/Shared/Threading/SIRScopedLock.h>
#include <Core/Platform/Shared/Threading/SIRSync.h>
#include <stdint.h>
#include <Core/Containers/Sequences/SIRVector.h>
#include <Core/Containers/Associative/Hashed/SIRFlatHashMap.h>
#include <Core/Hashing/SIRTypedHash.h>

struct SIRRegisteredEvent
{
	uint32_t nTypeId;
	uint32_t nPayloadBytes;
	uint32_t nPayloadAlignment;
	uint32_t nGeneration;
	SIRFixedString<47> Name{};
};

struct SIREventRegistrationSlot
{
	SIRRegisteredEvent descriptor;
	uint32_t nNextFree;
	bool bUsed;
};

// Cold registration and discovery. No type-erased callback ownership and no
// unpinned event pointers can escape this registry. Hot paths cache typed signals.
class SIREventRegistry
{
public:
	SIREventRegistry( void ) noexcept;
	SIREventRegistry( const SIREventRegistry& ) = delete;
	SIREventRegistry& operator=( const SIREventRegistry& ) = delete;
	// Allocator must be backed by the registry's dedicated committed arena.
	bool initialize( const SIRContainerAllocator& rAllocator, uint32_t nRegistrationCapacity ) noexcept;
	bool registerEvent( uint32_t nTypeId, SIRStringView name, uint32_t nBytes, uint32_t nAlignment, SIREventHandle& handle ) noexcept;
	bool unregisterEvent( SIREventHandle handle ) noexcept;
	bool findByType( uint32_t nTypeId, SIREventHandle& handle ) const noexcept;
	bool getDescriptor( SIREventHandle handle, SIRRegisteredEvent& descriptor ) const noexcept;
	void clear( void ) noexcept;
	uint32_t count( void ) const noexcept;

private:
	mutable SIRMutex m_Mutex;
	SIRVector<SIREventRegistrationSlot> m_Slots;

	struct NameEqual
	{
		bool operator()( const SIRStringView& rA, const SIRStringView& rB ) const noexcept
		{
			return rA.equals( rB );
		}
	};

	SIRFlatHashMap<uint32_t, uint32_t> m_TypeIndex;
	SIRFlatHashMap<SIRStringView, uint32_t, SIRTypedHash<SIRStringView>, NameEqual> m_NameIndex;
	bool rebuildIndexes( void ) noexcept;
	uint32_t m_nFree = UINT32_MAX;
	uint32_t m_nCount;
};

#endif // __SIR_EVENTREGISTRY_H__
