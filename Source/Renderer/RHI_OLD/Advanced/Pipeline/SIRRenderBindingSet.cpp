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

#include "SIRRenderBindingSet.h"
#include <Core/Memory/SIRRawStorage.h>
#include <Core/Containers/Detail/SIRSequenceOps.h>

template <typename T>
static bool appendBindings( size_t nPrefix, SIRSpan<const T> source, SIRRawStorage::Layout& rLayout ) noexcept
{
	return source.getSize() <= UINT32_MAX && ( source.getSize() == 0 || source.getData() != nullptr ) &&
		   SIRRawStorage::appendPlane<T>( nPrefix, source.getSize(), rLayout );
}

template <typename T>
static SIRSpan<const T> copyBindings( void *pMemory, size_t nOffset, SIRSpan<const T> source ) noexcept
{
	static_assert( std::is_nothrow_copy_constructible_v<T> && std::is_nothrow_destructible_v<T> );
	static_assert( alignof( T ) <= alignof( max_align_t ) );
	if ( source.getSize() == 0 ) {
		return {};
	}
	T *pValues = reinterpret_cast<T *>( static_cast<uint8_t *>( pMemory ) + nOffset );
	SIRLifetimeOps<T>::copyConstructRange( pValues, source.getData(), static_cast<uint32_t>( source.getSize() ) );
	return SIRSpan<const T>( pValues, source.getSize() );
}

template <typename T>
static void destroyBindings( SIRSpan<const T> values ) noexcept
{
	for ( size_t i = values.getSize(); i != 0; --i ) {
		const_cast<T&>( values[i - 1] ).~T();
	}
}

SIRRenderBindingSet::SIRRenderBindingSet(
	const SIRSharedPtr<SIRRenderDevice>& pDevice,
	const SIRResourcePtr<SIRRenderBindingLayout>& pLayout,
	const Bindings& rBindings
) noexcept
	: SIRRenderResource( pDevice ),
	  m_pLayout( pLayout )
{
	m_Bindings.nSetIndex = rBindings.nSetIndex;
	SIRRawStorage::Layout buffers{}, views{}, textures{}, textureViews{}, samplers{}, constants{}, acceleration{}, bytes{};
	if ( !appendBindings( 0, rBindings.buffers, buffers ) || !appendBindings( buffers.nBytes, rBindings.bufferViews, views ) ||
		 !appendBindings( views.nBytes, rBindings.textures, textures ) ) {
		invalidateMetadata();
		return;
	}
	if ( !appendBindings( textures.nBytes, rBindings.textureViews, textureViews ) || !appendBindings( textureViews.nBytes, rBindings.samplers, samplers ) ||
		 !appendBindings( samplers.nBytes, rBindings.constants, constants ) ) {
		invalidateMetadata();
		return;
	}
	if ( !appendBindings( constants.nBytes, rBindings.acceleration, acceleration ) ) {
		invalidateMetadata();
		return;
	}
	size_t nConstantBytes = 0;
	for ( size_t i = 0; i < rBindings.constants.getSize(); ++i ) {
		const SIRRenderByteView value = rBindings.constants[i].constants;
		if ( !value.isValid() || !SIRStorageMath::checkedAdd( nConstantBytes, static_cast<size_t>( value.nSizeBytes ), &nConstantBytes ) ) {
			invalidateMetadata();
			return;
		}
	}
	if ( !SIRRawStorage::appendPlane<uint8_t>( acceleration.nBytes, nConstantBytes, bytes ) ||
		 SIRRawStorage::tryAllocate( getHostAllocator(), bytes.nBytes, alignof( max_align_t ), &m_pMetadata ) != SIRContainerResult::SIR_CONTAINER_OK ) {
		invalidateMetadata();
		return;
	}
	m_nMetadataBytes = bytes.nBytes;
	m_Bindings.buffers = copyBindings( m_pMetadata, buffers.nOffset, rBindings.buffers );
	m_Bindings.bufferViews = copyBindings( m_pMetadata, views.nOffset, rBindings.bufferViews );
	m_Bindings.textures = copyBindings( m_pMetadata, textures.nOffset, rBindings.textures );
	m_Bindings.textureViews = copyBindings( m_pMetadata, textureViews.nOffset, rBindings.textureViews );
	m_Bindings.samplers = copyBindings( m_pMetadata, samplers.nOffset, rBindings.samplers );
	m_Bindings.constants = copyBindings( m_pMetadata, constants.nOffset, rBindings.constants );
	m_Bindings.acceleration = copyBindings( m_pMetadata, acceleration.nOffset, rBindings.acceleration );
	size_t nOffset = bytes.nOffset;
	for ( size_t i = 0; i < m_Bindings.constants.getSize(); ++i ) {
		SIRRenderByteView& rValue = const_cast<ConstantBinding&>( m_Bindings.constants[i] ).constants;
		if ( rValue.nSizeBytes ) {
			uint8_t *pTarget = static_cast<uint8_t *>( m_pMetadata ) + nOffset;
			memcpy( pTarget, rValue.pData, static_cast<size_t>( rValue.nSizeBytes ) );
			rValue.pData = pTarget;
			nOffset += static_cast<size_t>( rValue.nSizeBytes );
		} else {
			rValue.pData = nullptr;
		}
	}
}

SIRRenderBindingSet::~SIRRenderBindingSet() noexcept
{
	destroyBindings( m_Bindings.acceleration );
	destroyBindings( m_Bindings.constants );
	destroyBindings( m_Bindings.samplers );
	destroyBindings( m_Bindings.textureViews );
	destroyBindings( m_Bindings.textures );
	destroyBindings( m_Bindings.bufferViews );
	destroyBindings( m_Bindings.buffers );
	SIRRawStorage::deallocate( getHostAllocator(), m_pMetadata, m_nMetadataBytes, alignof( max_align_t ) );
}
