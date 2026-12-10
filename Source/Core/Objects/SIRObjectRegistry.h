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

#ifndef __SIR_OBJECT_REGISTRY_H__
#define __SIR_OBJECT_REGISTRY_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

enum class SIRObjectResult : uint8_t
{
	ObjectOk = 0,
	ObjectInvalidArgument = 1,
	ObjectNotInitialized = 2,
	ObjectDuplicateId = 3,
	ObjectNotFound = 4,
	ObjectOutOfCapacity = 5,
	ObjectSealed = 6,
	ObjectTypeMismatch = 7,
	ObjectStaleHandle = 8
};

enum class SIRPropertyKind : uint8_t
{
	PropertyNone = 0,
	PropertyBool = 1,
	PropertyInt64 = 2,
	PropertyUint64 = 3,
	PropertyReal64 = 4,
	PropertyStringAtom = 5,
	PropertyResourceId = 6
};

struct SIRPropertyValue
{
	SIRPropertyKind eKind;
	uint8_t szReserved[7];
	uint64_t nPayload;
};

struct SIRObjectTypeDescriptor
{
	uint32_t nTypeId;
	uint32_t nParentTypeId;
	uint64_t nNameAtom;
};

struct SIRObjectPropertyDescriptor
{
	uint32_t nPropertyId;
	uint32_t nOwnerTypeId;
	uint64_t nNameAtom;
	SIRPropertyKind eKind;
	uint8_t szReserved[7];
};

// The registry owns metadata only through caller-supplied arrays. Names
// reference the engine string atom pool rather than creating a second pool.
class SIRObjectRegistry
{
private:
	SIRObjectTypeDescriptor *m_pTypes = nullptr;
	SIRObjectPropertyDescriptor *m_pProperties = nullptr;
	uint32_t m_nTypeCapacity = 0;
	uint32_t m_nPropertyCapacity = 0;
	uint32_t m_nTypeCount = 0;
	uint32_t m_nPropertyCount = 0;
	bool m_bSealed = false;

public:
	SIRObjectResult initialize(
		SIRObjectTypeDescriptor *pTypes,
		uint32_t nTypeCapacity,
		SIRObjectPropertyDescriptor *pProperties,
		uint32_t nPropertyCapacity
	) noexcept;
	void shutdown( void ) noexcept;
	SIRObjectResult registerType( const SIRObjectTypeDescriptor& type ) noexcept;
	SIRObjectResult registerProperty( const SIRObjectPropertyDescriptor& property ) noexcept;
	SIRObjectResult seal( void ) noexcept;
	const SIRObjectTypeDescriptor *findType( uint32_t nTypeId ) const noexcept;
	const SIRObjectPropertyDescriptor *findProperty( uint32_t nTypeId, uint32_t nPropertyId ) const noexcept;
	const SIRObjectPropertyDescriptor *getPropertyDescriptor( uint32_t iProperty ) const noexcept;
	SIRObjectResult validateProperty( uint32_t nTypeId, uint32_t nPropertyId, const SIRPropertyValue& value ) const noexcept;
	uint32_t getTypeCount( void ) const noexcept;
	uint32_t getPropertyCount( void ) const noexcept;
};

struct SIRObjectSlot
{
	uint64_t nStableId;
	uint32_t nTypeId;
	uint32_t nGeneration;
};

struct SIRObjectHandle
{
	uint64_t nStableId;
	uint32_t iSlot;
	uint32_t nGeneration;
};

// Runtime object lifetime store. Authored scene mutation remains the sole
// responsibility of SIREditorSceneDocument, not this runtime pool.
class SIRObjectStore
{
private:
	SIRObjectSlot *m_pSlots = nullptr;
	const SIRObjectRegistry *m_pTypes = nullptr;
	uint32_t m_nCapacity = 0;
	uint32_t m_nCount = 0;

public:
	SIRObjectResult initialize( SIRObjectSlot *pSlots, uint32_t nCapacity, const SIRObjectRegistry *pTypes ) noexcept;
	void shutdown( void ) noexcept;
	SIRObjectResult create( uint64_t nStableId, uint32_t nTypeId, SIRObjectHandle *pOutHandle ) noexcept;
	SIRObjectResult resolve( const SIRObjectHandle& handle, SIRObjectSlot *pOutSlot ) const noexcept;
	SIRObjectResult destroy( const SIRObjectHandle& handle ) noexcept;
	uint32_t getCount( void ) const noexcept;
};

#endif // __SIR_OBJECT_REGISTRY_H__
