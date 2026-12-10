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

#include <Core/Events/SIREventRegistry.h>
#include <string.h>

SIREventRegistry::SIREventRegistry( void ) noexcept
	: m_Slots( nullptr ),
	  m_TypeIndex( nullptr ),
	  m_NameIndex( nullptr ),
	  m_nCount( 0 )
{
}

bool SIREventRegistry::initialize( const SIRContainerAllocator& rAllocator, uint32_t nRegistrationCapacity ) noexcept
{
	SIRScopedLock<SIRMutex> lock( m_Mutex );
	if ( !m_Slots.empty() || nRegistrationCapacity == 0 || nRegistrationCapacity == UINT32_MAX ) {
		return false;
	}
	SIRVector<SIREventRegistrationSlot> slots( &rAllocator );
	if ( !m_TypeIndex.bind_allocator( rAllocator ) || !m_NameIndex.bind_allocator( rAllocator ) ) {
		return false;
	}
	if ( slots.reserve( nRegistrationCapacity ) != true || slots.resize( nRegistrationCapacity ) != true ||
		 m_TypeIndex.reserve( nRegistrationCapacity ) != true || m_NameIndex.reserve( nRegistrationCapacity ) != true ) {
		static_cast<void>( m_TypeIndex.shrink_to_fit() );
		static_cast<void>( m_NameIndex.shrink_to_fit() );
		return false;
	}
	for ( uint32_t i = 0; i < nRegistrationCapacity; ++i ) {
		slots[i] = {};
		slots[i].descriptor.nGeneration = 1;
		slots[i].nNextFree = i + 1 < nRegistrationCapacity ? i + 1 : UINT32_MAX;
	}
	m_Slots = static_cast<SIRVector<SIREventRegistrationSlot>&&>( slots );
	m_nFree = 0;
	return true;
}

bool SIREventRegistry::rebuildIndexes( void ) noexcept
{
	m_TypeIndex.clear();
	m_NameIndex.clear();
	for ( uint32_t i = 0; i < m_Slots.size(); ++i ) {
		const SIREventRegistrationSlot& rSlot = m_Slots[i];
		if ( !rSlot.bUsed ) {
			continue;
		}
		if ( m_TypeIndex.try_insert_or_assign_prepared( rSlot.descriptor.nTypeId, i ) != true ||
			 m_NameIndex.try_insert_or_assign_prepared( rSlot.descriptor.Name.getView(), i ) != true ) {
			return false;
		}
	}
	return true;
}

bool SIREventRegistry::registerEvent( uint32_t nTypeId, SIRStringView name, uint32_t nBytes, uint32_t nAlignment, SIREventHandle& handle ) noexcept
{
	handle = {};
	if ( nTypeId == 0 || name.getData() == nullptr || nBytes == 0 || nAlignment == 0 || ( nAlignment & ( nAlignment - 1 ) ) != 0 ) {
		return false;
	}
	const uint32_t nLength = name.getSize();
	if ( nLength == 0 || nLength > 47 || name.contains( '\0' ) ) {
		return false;
	}
	SIRScopedLock<SIRMutex> lock( m_Mutex );
	if ( m_nFree == UINT32_MAX || m_TypeIndex.find( nTypeId ) != nullptr ) {
		return false;
	}
	if ( m_NameIndex.find( name ) != nullptr ) {
		return false;
	}
	const uint32_t nFree = m_nFree;
	SIREventRegistrationSlot& slot = m_Slots[nFree];
	static_cast<void>( slot.descriptor.Name.tryAssign( name ) );
	const SIRStringView storedName = slot.descriptor.Name.getView();
	if ( m_TypeIndex.try_insert_or_assign_prepared( nTypeId, nFree ) != true || m_NameIndex.try_insert_or_assign_prepared( storedName, nFree ) != true ) {
		// Reclaim tombstones without allocating replacement tables.
		if ( !rebuildIndexes() || m_TypeIndex.try_insert_or_assign_prepared( nTypeId, nFree ) != true ||
			 m_NameIndex.try_insert_or_assign_prepared( storedName, nFree ) != true ) {
			m_TypeIndex.erase( nTypeId );
			m_NameIndex.erase( storedName );
			return false;
		}
	}
	m_nFree = slot.nNextFree;
	slot.descriptor.nTypeId = nTypeId;
	slot.descriptor.nPayloadBytes = nBytes;
	slot.descriptor.nPayloadAlignment = nAlignment;
	slot.bUsed = true;
	handle = { nFree + 1, slot.descriptor.nGeneration };
	++m_nCount;
	return true;
}

bool SIREventRegistry::unregisterEvent( SIREventHandle handle ) noexcept
{
	if ( handle.nSlot == 0 || handle.nSlot > m_Slots.size() ) {
		return false;
	}
	SIRScopedLock<SIRMutex> lock( m_Mutex );
	SIREventRegistrationSlot& slot = m_Slots[handle.nSlot - 1];
	if ( !slot.bUsed || slot.descriptor.nGeneration != handle.nGeneration ) {
		return false;
	}
	m_TypeIndex.erase( slot.descriptor.nTypeId );
	m_NameIndex.erase( slot.descriptor.Name.getView() );
	slot.bUsed = false;
	slot.nNextFree = m_nFree;
	m_nFree = handle.nSlot - 1;
	if ( ++slot.descriptor.nGeneration == 0 ) {
		++slot.descriptor.nGeneration;
	}
	--m_nCount;
	return true;
}

bool SIREventRegistry::findByType( uint32_t nTypeId, SIREventHandle& handle ) const noexcept
{
	handle = {};
	SIRScopedLock<SIRMutex> lock( m_Mutex );
	const uint32_t *pIndex = m_TypeIndex.find( nTypeId );
	if ( pIndex == nullptr ) {
		return false;
	}
	handle = { *pIndex + 1, m_Slots[*pIndex].descriptor.nGeneration };
	return true;
}

bool SIREventRegistry::getDescriptor( SIREventHandle handle, SIRRegisteredEvent& descriptor ) const noexcept
{
	if ( handle.nSlot == 0 || handle.nSlot > m_Slots.size() ) {
		return false;
	}
	SIRScopedLock<SIRMutex> lock( m_Mutex );
	const SIREventRegistrationSlot& slot = m_Slots[handle.nSlot - 1];
	if ( !slot.bUsed || slot.descriptor.nGeneration != handle.nGeneration ) {
		return false;
	}
	descriptor = slot.descriptor;
	return true;
}

void SIREventRegistry::clear( void ) noexcept
{
	SIRScopedLock<SIRMutex> lock( m_Mutex );
	for ( uint32_t i = 0; i < m_Slots.size(); ++i ) {
		m_Slots[i].bUsed = false;
		if ( ++m_Slots[i].descriptor.nGeneration == 0 ) {
			++m_Slots[i].descriptor.nGeneration;
		}
	}
	m_TypeIndex.clear();
	m_NameIndex.clear();
	m_nFree = m_Slots.empty() ? UINT32_MAX : 0;
	for ( uint32_t i = 0; i < m_Slots.size(); ++i ) {
		m_Slots[i].nNextFree = i + 1 < m_Slots.size() ? i + 1 : UINT32_MAX;
	}
	m_nCount = 0;
}

uint32_t SIREventRegistry::count( void ) const noexcept
{
	SIRScopedLock<SIRMutex> lock( m_Mutex );
	return m_nCount;
}
