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

#include <Streaming/Pack/SIRCompressionRegistry.h>
#include <string.h>

static SIRCompressionType sirPackToCoreCodec( sirPackCodec_t codec ) noexcept
{
	return codec == SIR_PACK_CODEC_ZSTD ? SIRCompressionType::CompressionTypeZstd : SIRCompressionType::CompressionTypeLz4;
}

SIRCompressionRegistry::SIRCompressionRegistry( void ) noexcept
	: m_pCodecs{},
	  m_nCount( 0 ),
	  m_bFrozen( false )
{
}

SIRPackResult SIRCompressionRegistry::registerCodec( SIRCompressionCodec& codec ) noexcept
{
	if ( m_bFrozen )
		return SIRPackResult::PackBusy;
	if ( m_nCount >= SIR_PACK_MAX_CODECS )
		return SIRPackResult::PackOutOfCapacity;
	if ( codec.getType() != SIRCompressionType::CompressionTypeZstd && codec.getType() != SIRCompressionType::CompressionTypeLz4 )
		return SIRPackResult::PackUnsupportedCodec;
	if ( find( codec.getType() == SIRCompressionType::CompressionTypeZstd ? SIR_PACK_CODEC_ZSTD : SIR_PACK_CODEC_LZ4 ) != nullptr )
		return SIRPackResult::PackBusy;
	m_pCodecs[m_nCount++] = &codec;
	return SIRPackResult::PackOk;
}

const SIRCompressionCodec *SIRCompressionRegistry::find( sirPackCodec_t codec ) const noexcept
{
	const SIRCompressionType type = sirPackToCoreCodec( codec );
	for ( uint32_t i = 0; i < m_nCount; ++i )
		if ( m_pCodecs[i]->getType() == type )
			return m_pCodecs[i];
	return nullptr;
}

SIRPackResult SIRCompressionRegistry::decompress( sirPackCodec_t codec, const SIRCompressionDesc& desc ) const noexcept
{
	if ( desc.nCodecVersion != 1 || desc.nDictionaryId != 0 || desc.source.m_pData == nullptr || desc.destination.m_pData == nullptr )
		return SIRPackResult::PackInvalidArgument;
	if ( codec == SIR_PACK_CODEC_NONE ) {
		if ( desc.source.m_nSize != desc.destination.m_nSize )
			return SIRPackResult::PackInvalidFormat;
		memcpy( desc.destination.m_pData, desc.source.m_pData, static_cast<size_t>( desc.source.m_nSize ) );
		return SIRPackResult::PackOk;
	}
	const SIRCompressionCodec *pCodec = find( codec );
	if ( pCodec == nullptr )
		return SIRPackResult::PackUnsupportedCodec;
	SIRSpan<uint8_t> input( const_cast<uint8_t *>( desc.source.m_pData ), static_cast<size_t>( desc.source.m_nSize ) );
	SIRSpan<uint8_t> output( desc.destination.m_pData, static_cast<size_t>( desc.destination.m_nSize ) );
	SIRSpan<uint8_t> scratch( desc.scratch.m_pData, static_cast<size_t>( desc.scratch.m_nSize ) );
	size_t nDecoded = 0;
	const SIRCompressionResult result = const_cast<SIRCompressionCodec *>( pCodec )->decode( input, output, scratch, nDecoded );
	if ( result != SIRCompressionResult::CompressionSuccess )
		return SIRPackResult::PackInvalidFormat;
	return nDecoded == desc.destination.m_nSize ? SIRPackResult::PackOk : SIRPackResult::PackInvalidFormat;
}

void SIRCompressionRegistry::freeze( void ) noexcept
{
	m_bFrozen = true;
}

bool SIRCompressionRegistry::isFrozen( void ) const noexcept
{
	return m_bFrozen;
}
