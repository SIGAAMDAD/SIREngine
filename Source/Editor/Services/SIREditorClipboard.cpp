#include "SIREditorClipboard.h"
#include <string.h>

SIREditorClipboard::SIREditorClipboard( void ) noexcept
	: m_pStorage( nullptr ),
	  m_nCapacity( 0 ),
	  m_nBytes( 0 ),
	  m_nSchema( 0 ),
	  m_Kind( SIREditorClipboardKind::None ),
	  m_bInitialized( false )
{
}

SIREditorPersistenceResult SIREditorClipboard::initialize( const SIREditorClipboardDesc& d ) noexcept
{
	if ( m_bInitialized || d.pStorage == nullptr || d.nCapacity == 0 )
		return SIREditorPersistenceResult::InvalidArgument;
	m_pStorage = d.pStorage;
	m_nCapacity = d.nCapacity;
	clear();
	m_bInitialized = true;
	return SIREditorPersistenceResult::Ok;
}

void SIREditorClipboard::shutdown( void ) noexcept
{
	clear();
	m_pStorage = nullptr;
	m_nCapacity = 0;
	m_bInitialized = false;
}

SIREditorPersistenceResult SIREditorClipboard::copy( const SIREditorClipboardPayload& p ) noexcept
{
	if ( !m_bInitialized || p.Kind == SIREditorClipboardKind::None || p.nSchema == 0 || p.pBytes == nullptr || p.nBytes == 0 )
		return SIREditorPersistenceResult::InvalidArgument;
	if ( p.nBytes > m_nCapacity )
		return SIREditorPersistenceResult::CapacityExceeded;
	memmove( m_pStorage, p.pBytes, p.nBytes );
	m_nBytes = p.nBytes;
	m_nSchema = p.nSchema;
	m_Kind = p.Kind;
	return SIREditorPersistenceResult::Ok;
}

SIREditorPersistenceResult SIREditorClipboard::read(
	SIREditorClipboardKind kind,
	uint32_t schema,
	uint8_t *pOutput,
	uint32_t capacity,
	uint32_t *pBytes
) const noexcept
{
	if ( pBytes == nullptr || ( capacity != 0 && pOutput == nullptr ) )
		return SIREditorPersistenceResult::InvalidArgument;
	if ( !m_bInitialized || m_Kind == SIREditorClipboardKind::None )
		return SIREditorPersistenceResult::Unsupported;
	if ( kind != m_Kind || schema != m_nSchema )
		return SIREditorPersistenceResult::ForeignSchema;
	if ( capacity < m_nBytes )
		return SIREditorPersistenceResult::CapacityExceeded;
	memmove( pOutput, m_pStorage, m_nBytes );
	*pBytes = m_nBytes;
	return SIREditorPersistenceResult::Ok;
}

void SIREditorClipboard::clear( void ) noexcept
{
	if ( m_pStorage != nullptr && m_nBytes != 0 )
		memset( m_pStorage, 0, m_nBytes );
	m_nBytes = m_nSchema = 0;
	m_Kind = SIREditorClipboardKind::None;
}

bool SIREditorClipboard::isAvailable( void ) const noexcept
{
	return m_bInitialized && m_Kind != SIREditorClipboardKind::None;
}
