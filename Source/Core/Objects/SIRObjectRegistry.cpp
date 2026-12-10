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

#include <Core/Objects/SIRObjectRegistry.h>

#include <cmath>
#include <string.h>

SIRObjectResult SIRObjectRegistry::initialize(
	SIRObjectTypeDescriptor *pTypes,
	uint32_t nTypeCapacity,
	SIRObjectPropertyDescriptor *pProperties,
	uint32_t nPropertyCapacity
) noexcept
{
	if ( m_pTypes != nullptr || pTypes == nullptr || pProperties == nullptr || nTypeCapacity == 0 || nPropertyCapacity == 0 ) {
		return SIRObjectResult::ObjectInvalidArgument;
	}
	if ( nTypeCapacity > UINT32_MAX / sizeof( *pTypes ) || nPropertyCapacity > UINT32_MAX / sizeof( *pProperties ) ) {
		return SIRObjectResult::ObjectInvalidArgument;
	}
	m_pTypes = pTypes;
	m_pProperties = pProperties;
	m_nTypeCapacity = nTypeCapacity;
	m_nPropertyCapacity = nPropertyCapacity;
	m_nTypeCount = 0;
	m_nPropertyCount = 0;
	m_bSealed = false;
	return SIRObjectResult::ObjectOk;
}

void SIRObjectRegistry::shutdown( void ) noexcept
{
	m_pTypes = nullptr;
	m_pProperties = nullptr;
	m_nTypeCapacity = 0;
	m_nPropertyCapacity = 0;
	m_nTypeCount = 0;
	m_nPropertyCount = 0;
	m_bSealed = false;
}

const SIRObjectTypeDescriptor *SIRObjectRegistry::findType( uint32_t nTypeId ) const noexcept
{
	if ( m_pTypes == nullptr || nTypeId == 0 ) {
		return nullptr;
	}
	for ( uint32_t iType = 0; iType < m_nTypeCount; ++iType ) {
		if ( m_pTypes[iType].nTypeId == nTypeId ) {
			return &m_pTypes[iType];
		}
	}
	return nullptr;
}

SIRObjectResult SIRObjectRegistry::registerType( const SIRObjectTypeDescriptor& type ) noexcept
{
	if ( m_pTypes == nullptr ) {
		return SIRObjectResult::ObjectNotInitialized;
	}
	if ( m_bSealed ) {
		return SIRObjectResult::ObjectSealed;
	}
	if ( type.nTypeId == 0 || type.nNameAtom == 0 || type.nTypeId == type.nParentTypeId ) {
		return SIRObjectResult::ObjectInvalidArgument;
	}
	if ( findType( type.nTypeId ) != nullptr ) {
		return SIRObjectResult::ObjectDuplicateId;
	}
	if ( type.nParentTypeId != 0 && findType( type.nParentTypeId ) == nullptr ) {
		return SIRObjectResult::ObjectNotFound;
	}
	if ( m_nTypeCount == m_nTypeCapacity ) {
		return SIRObjectResult::ObjectOutOfCapacity;
	}
	m_pTypes[m_nTypeCount++] = type;
	return SIRObjectResult::ObjectOk;
}

SIRObjectResult SIRObjectRegistry::registerProperty( const SIRObjectPropertyDescriptor& property ) noexcept
{
	if ( m_pProperties == nullptr ) {
		return SIRObjectResult::ObjectNotInitialized;
	}
	if ( m_bSealed ) {
		return SIRObjectResult::ObjectSealed;
	}
	if ( property.nPropertyId == 0 || property.nNameAtom == 0 || property.eKind == SIRPropertyKind::PropertyNone ||
		 property.eKind > SIRPropertyKind::PropertyResourceId ) {
		return SIRObjectResult::ObjectInvalidArgument;
	}
	if ( findType( property.nOwnerTypeId ) == nullptr ) {
		return SIRObjectResult::ObjectNotFound;
	}
	for ( uint32_t iProperty = 0; iProperty < m_nPropertyCount; ++iProperty ) {
		if ( m_pProperties[iProperty].nPropertyId == property.nPropertyId ) {
			return SIRObjectResult::ObjectDuplicateId;
		}
	}
	if ( m_nPropertyCount == m_nPropertyCapacity ) {
		return SIRObjectResult::ObjectOutOfCapacity;
	}
	m_pProperties[m_nPropertyCount++] = property;
	return SIRObjectResult::ObjectOk;
}

const SIRObjectPropertyDescriptor *SIRObjectRegistry::findProperty( uint32_t nTypeId, uint32_t nPropertyId ) const noexcept
{
	const SIRObjectTypeDescriptor *pType = findType( nTypeId );
	while ( pType != nullptr ) {
		for ( uint32_t iProperty = 0; iProperty < m_nPropertyCount; ++iProperty ) {
			const SIRObjectPropertyDescriptor& property = m_pProperties[iProperty];
			if ( property.nOwnerTypeId == pType->nTypeId && property.nPropertyId == nPropertyId ) {
				return &property;
			}
		}
		pType = findType( pType->nParentTypeId );
	}
	return nullptr;
}

const SIRObjectPropertyDescriptor *SIRObjectRegistry::getPropertyDescriptor( uint32_t iProperty ) const noexcept
{
	if ( m_pProperties == nullptr || iProperty >= m_nPropertyCount ) {
		return nullptr;
	}
	return &m_pProperties[iProperty];
}

SIRObjectResult SIRObjectRegistry::validateProperty( uint32_t nTypeId, uint32_t nPropertyId, const SIRPropertyValue& value ) const noexcept
{
	const SIRObjectPropertyDescriptor *pProperty = findProperty( nTypeId, nPropertyId );
	if ( pProperty == nullptr ) {
		return SIRObjectResult::ObjectNotFound;
	}
	if ( value.eKind != pProperty->eKind ) {
		return SIRObjectResult::ObjectTypeMismatch;
	}
	if ( value.eKind == SIRPropertyKind::PropertyBool && value.nPayload > 1 ) {
		return SIRObjectResult::ObjectInvalidArgument;
	}
	if ( ( value.eKind == SIRPropertyKind::PropertyStringAtom || value.eKind == SIRPropertyKind::PropertyResourceId ) && value.nPayload == 0 ) {
		return SIRObjectResult::ObjectInvalidArgument;
	}
	for ( uint32_t iByte = 0; iByte < sizeof( value.szReserved ); ++iByte ) {
		if ( value.szReserved[iByte] != 0 ) {
			return SIRObjectResult::ObjectInvalidArgument;
		}
	}
	if ( value.eKind == SIRPropertyKind::PropertyReal64 ) {
		double fReal = 0;
		memcpy( &fReal, &value.nPayload, sizeof( fReal ) );
		if ( !std::isfinite( fReal ) ) {
			return SIRObjectResult::ObjectInvalidArgument;
		}
	}
	return SIRObjectResult::ObjectOk;
}

SIRObjectResult SIRObjectRegistry::seal( void ) noexcept
{
	if ( m_pTypes == nullptr ) {
		return SIRObjectResult::ObjectNotInitialized;
	}
	m_bSealed = true;
	return SIRObjectResult::ObjectOk;
}

uint32_t SIRObjectRegistry::getTypeCount( void ) const noexcept
{
	return m_nTypeCount;
}

uint32_t SIRObjectRegistry::getPropertyCount( void ) const noexcept
{
	return m_nPropertyCount;
}

SIRObjectResult SIRObjectStore::initialize( SIRObjectSlot *pSlots, uint32_t nCapacity, const SIRObjectRegistry *pTypes ) noexcept
{
	if ( m_pSlots != nullptr || pSlots == nullptr || nCapacity == 0 || pTypes == nullptr ) {
		return SIRObjectResult::ObjectInvalidArgument;
	}
	if ( nCapacity > UINT32_MAX / sizeof( *pSlots ) ) {
		return SIRObjectResult::ObjectInvalidArgument;
	}
	m_pSlots = pSlots;
	m_nCapacity = nCapacity;
	m_nCount = 0;
	m_pTypes = pTypes;
	memset( pSlots, 0, nCapacity * sizeof( *pSlots ) );
	return SIRObjectResult::ObjectOk;
}

void SIRObjectStore::shutdown( void ) noexcept
{
	m_pSlots = nullptr;
	m_pTypes = nullptr;
	m_nCapacity = 0;
	m_nCount = 0;
}

SIRObjectResult SIRObjectStore::create( uint64_t nStableId, uint32_t nTypeId, SIRObjectHandle *pOutHandle ) noexcept
{
	if ( m_pSlots == nullptr ) {
		return SIRObjectResult::ObjectNotInitialized;
	}
	if ( nStableId == 0 || pOutHandle == nullptr || m_pTypes->findType( nTypeId ) == nullptr ) {
		return SIRObjectResult::ObjectInvalidArgument;
	}
	uint32_t iCandidate = UINT32_MAX;
	for ( uint32_t iSlot = 0; iSlot < m_nCapacity; ++iSlot ) {
		if ( m_pSlots[iSlot].nStableId == nStableId ) {
			return SIRObjectResult::ObjectDuplicateId;
		}
		if ( m_pSlots[iSlot].nStableId == 0 && m_pSlots[iSlot].nGeneration != UINT32_MAX && iCandidate == UINT32_MAX ) {
			iCandidate = iSlot;
		}
	}
	if ( iCandidate == UINT32_MAX ) {
		return SIRObjectResult::ObjectOutOfCapacity;
	}
	SIRObjectSlot& slot = m_pSlots[iCandidate];
	++slot.nGeneration;
	slot.nStableId = nStableId;
	slot.nTypeId = nTypeId;
	pOutHandle->nStableId = nStableId;
	pOutHandle->nGeneration = slot.nGeneration;
	pOutHandle->iSlot = iCandidate;
	++m_nCount;
	return SIRObjectResult::ObjectOk;
}

SIRObjectResult SIRObjectStore::resolve( const SIRObjectHandle& handle, SIRObjectSlot *pOutSlot ) const noexcept
{
	if ( m_pSlots == nullptr ) {
		return SIRObjectResult::ObjectNotInitialized;
	}
	if ( handle.nStableId == 0 || handle.iSlot >= m_nCapacity || pOutSlot == nullptr ) {
		return SIRObjectResult::ObjectInvalidArgument;
	}
	const SIRObjectSlot& slot = m_pSlots[handle.iSlot];
	if ( slot.nStableId != handle.nStableId || slot.nGeneration != handle.nGeneration ) {
		return SIRObjectResult::ObjectStaleHandle;
	}
	*pOutSlot = slot;
	return SIRObjectResult::ObjectOk;
}

SIRObjectResult SIRObjectStore::destroy( const SIRObjectHandle& handle ) noexcept
{
	SIRObjectSlot slot{};
	const SIRObjectResult eResult = resolve( handle, &slot );
	if ( eResult != SIRObjectResult::ObjectOk ) {
		return eResult;
	}
	SIRObjectSlot& current = m_pSlots[handle.iSlot];
	current.nStableId = 0;
	current.nTypeId = 0;
	--m_nCount;
	return SIRObjectResult::ObjectOk;
}

uint32_t SIRObjectStore::getCount( void ) const noexcept
{
	return m_nCount;
}
