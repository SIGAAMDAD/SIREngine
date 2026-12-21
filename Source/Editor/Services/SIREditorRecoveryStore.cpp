#include "SIREditorRecoveryStore.h"
#include <string.h>

namespace
{
constexpr uint32_t SIR_RECOVERY_MAGIC = UINT32_C( 0x31524353 );
constexpr uint32_t SIR_RECOVERY_SCHEMA = 1;
constexpr uint32_t SIR_RECOVERY_HEADER_BYTES = 36;

void put32( uint8_t *p, uint32_t v ) noexcept
{
	for ( uint32_t i = 0; i < 4; ++i )
		p[i] = static_cast<uint8_t>( v >> ( i * 8 ) );
}

void put64( uint8_t *p, uint64_t v ) noexcept
{
	for ( uint32_t i = 0; i < 8; ++i )
		p[i] = static_cast<uint8_t>( v >> ( i * 8 ) );
}

uint32_t get32( const uint8_t *p ) noexcept
{
	uint32_t v = 0;
	for ( uint32_t i = 0; i < 4; ++i )
		v |= static_cast<uint32_t>( p[i] ) << ( i * 8 );
	return v;
}

uint64_t get64( const uint8_t *p ) noexcept
{
	uint64_t v = 0;
	for ( uint32_t i = 0; i < 8; ++i )
		v |= static_cast<uint64_t>( p[i] ) << ( i * 8 );
	return v;
}

SIREditorPersistenceResult mapVfsResult( SIRVFSResult result ) noexcept
{
	if ( result == SIRVFSResult::VfsOk )
		return SIREditorPersistenceResult::Ok;
	if ( result == SIRVFSResult::VfsForbidden )
		return SIREditorPersistenceResult::Forbidden;
	if ( result == SIRVFSResult::VfsUnsupported )
		return SIREditorPersistenceResult::Unsupported;
	if ( result == SIRVFSResult::VfsCommittedNotDurable )
		return SIREditorPersistenceResult::CommittedNotDurable;
	return SIREditorPersistenceResult::IoError;
}

struct EnumerateContext
{
	SIREditorRecoveryPath *pOut;
	uint32_t nCapacity;
	uint32_t nCount;
	bool bOverflow;
	const SIRVFSPath *pFolder;
};
}

SIREditorRecoveryStore::SIREditorRecoveryStore( void ) noexcept
	: m_pVFS( nullptr ),
	  m_pIoBuffer( nullptr ),
	  m_nIoCapacity( 0 ),
	  m_bInitialized( false )
{
}

SIREditorPersistenceResult SIREditorRecoveryStore::initialize( const SIREditorRecoveryStoreDesc& d ) noexcept
{
	if ( m_bInitialized || d.pIoBuffer == nullptr || d.nIoCapacity < SIR_RECOVERY_HEADER_BYTES )
		return SIREditorPersistenceResult::InvalidArgument;
	m_pVFS = d.pVFS;
	m_pIoBuffer = d.pIoBuffer;
	m_nIoCapacity = d.nIoCapacity;
	m_bInitialized = true;
	return SIREditorPersistenceResult::Ok;
}

void SIREditorRecoveryStore::shutdown( void ) noexcept
{
	m_pVFS = nullptr;
	m_pIoBuffer = nullptr;
	m_nIoCapacity = 0;
	m_bInitialized = false;
}

SIREditorPersistenceResult SIREditorRecoveryStore::write(
	const SIRVFSPath& path,
	const SIRVFSPath& temporary,
	SIREditorDocumentKey key,
	uint64_t revision,
	const uint8_t *payload,
	uint32_t nBytes
) noexcept
{
	if ( !m_bInitialized )
		return SIREditorPersistenceResult::InvalidState;
	if ( m_pVFS == nullptr )
		return SIREditorPersistenceResult::Unsupported;
	if ( !path.isValid() || !temporary.isValid() || !path.getNamespace().equals( "editor" ) || !temporary.getNamespace().equals( "editor" ) ||
		 key.nProjectEpoch == 0 || key.nDocumentId == 0 || payload == nullptr || nBytes == 0 ||
		 static_cast<uint64_t>( nBytes ) + SIR_RECOVERY_HEADER_BYTES > m_nIoCapacity )
		return SIREditorPersistenceResult::InvalidArgument;
	SIRVFSPath parentA, parentB;
	if ( path.getParentPath( parentA ) != SIRVFSPathResult::VfsPathOk || temporary.getParentPath( parentB ) != SIRVFSPathResult::VfsPathOk ||
		 parentA != parentB )
		return SIREditorPersistenceResult::InvalidArgument;
	put32( m_pIoBuffer, SIR_RECOVERY_MAGIC );
	put32( m_pIoBuffer + 4, SIR_RECOVERY_SCHEMA );
	put64( m_pIoBuffer + 8, key.nProjectEpoch );
	put64( m_pIoBuffer + 16, key.nDocumentId );
	put64( m_pIoBuffer + 24, revision );
	put32( m_pIoBuffer + 32, nBytes );
	memmove( m_pIoBuffer + SIR_RECOVERY_HEADER_BYTES, payload, nBytes );
	SIRVFSAtomicWriteRequest request{};
	request.Destination = path;
	request.Temporary = temporary;
	request.Bytes = SIRSpan<const uint8_t>( m_pIoBuffer, SIR_RECOVERY_HEADER_BYTES + nBytes );
	return mapVfsResult( m_pVFS->writeAtomically( request ) );
}

SIREditorPersistenceResult SIREditorRecoveryStore::read(
	const SIRVFSPath& path,
	SIREditorDocumentKey key,
	uint64_t *pRevision,
	uint8_t *pPayload,
	uint32_t capacity,
	uint32_t *pBytes
) noexcept
{
	if ( !m_bInitialized )
		return SIREditorPersistenceResult::InvalidState;
	if ( m_pVFS == nullptr )
		return SIREditorPersistenceResult::Unsupported;
	if ( !path.isValid() || !path.getNamespace().equals( "editor" ) || pRevision == nullptr || pBytes == nullptr || ( capacity != 0 && pPayload == nullptr ) ||
		 key.nProjectEpoch == 0 || key.nDocumentId == 0 )
		return SIREditorPersistenceResult::InvalidArgument;
	SIRVFSFile *file = nullptr;
	if ( m_pVFS->open( path, static_cast<uint32_t>( SIRFileOpenFlag::FileOpenRead ), &file ) != SIRFileResult::FileOk )
		return SIREditorPersistenceResult::IoError;
	uint64_t nSize = 0, nRead = 0;
	SIRFileResult result = file->getSize( &nSize );
	if ( result == SIRFileResult::FileOk && nSize <= m_nIoCapacity && nSize >= SIR_RECOVERY_HEADER_BYTES )
		result = file->readAt( 0, m_pIoBuffer, nSize, &nRead );
	else
		result = SIRFileResult::FileOutOfRange;
	const SIRVFSResult closed = m_pVFS->close( &file );
	if ( result != SIRFileResult::FileOk || closed != SIRVFSResult::VfsOk || nRead != nSize )
		return SIREditorPersistenceResult::IoError;
	const uint32_t nPayload = get32( m_pIoBuffer + 32 );
	if ( get32( m_pIoBuffer ) != SIR_RECOVERY_MAGIC || static_cast<uint64_t>( nPayload ) + SIR_RECOVERY_HEADER_BYTES != nSize )
		return SIREditorPersistenceResult::CorruptData;
	if ( get32( m_pIoBuffer + 4 ) != SIR_RECOVERY_SCHEMA )
		return SIREditorPersistenceResult::ForeignSchema;
	if ( get64( m_pIoBuffer + 8 ) != key.nProjectEpoch || get64( m_pIoBuffer + 16 ) != key.nDocumentId )
		return SIREditorPersistenceResult::ForeignProject;
	if ( nPayload > capacity )
		return SIREditorPersistenceResult::CapacityExceeded;
	if ( nPayload != 0 && pPayload == nullptr )
		return SIREditorPersistenceResult::InvalidArgument;
	memmove( pPayload, m_pIoBuffer + SIR_RECOVERY_HEADER_BYTES, nPayload );
	*pRevision = get64( m_pIoBuffer + 24 );
	*pBytes = nPayload;
	return SIREditorPersistenceResult::Ok;
}

bool SIREditorRecoveryStore::visit( SIRStringView name, const SIRVFSFileInfo *info, void *context ) noexcept
{
	EnumerateContext *c = static_cast<EnumerateContext *>( context );
	if ( info == nullptr || !info->bRegularFile )
		return true;
	if ( c->nCount == c->nCapacity ) {
		c->bOverflow = true;
		return false;
	}
	SIREditorRecoveryPath& output = c->pOut[c->nCount];
	if ( c->pFolder->tryJoin( name, output.Path ) != SIRVFSPathResult::VfsPathOk )
		return true;
	output.nSizeBytes = info->nSizeBytes;
	output.nModifiedNanoseconds = info->nModifiedNanoseconds;
	++c->nCount;
	return true;
}

SIREditorPersistenceResult SIREditorRecoveryStore::enumerate(
	const SIRVFSPath& folder,
	SIREditorRecoveryPath *output,
	uint32_t capacity,
	uint32_t *count
) noexcept
{
	if ( !m_bInitialized )
		return SIREditorPersistenceResult::InvalidState;
	if ( m_pVFS == nullptr )
		return SIREditorPersistenceResult::Unsupported;
	if ( !folder.isValid() || !folder.getNamespace().equals( "editor" ) || output == nullptr || capacity == 0 || count == nullptr )
		return SIREditorPersistenceResult::InvalidArgument;
	EnumerateContext context{ output, capacity, 0, false, &folder };
	const SIRFileResult result = m_pVFS->enumerate( folder, &SIREditorRecoveryStore::visit, &context );
	*count = context.nCount;
	if ( context.bOverflow )
		return SIREditorPersistenceResult::CapacityExceeded;
	return result == SIRFileResult::FileOk ? SIREditorPersistenceResult::Ok : SIREditorPersistenceResult::IoError;
}

SIREditorPersistenceResult SIREditorRecoveryStore::discard( const SIRVFSPath& path ) noexcept
{
	if ( !m_bInitialized )
		return SIREditorPersistenceResult::InvalidState;
	if ( m_pVFS == nullptr )
		return SIREditorPersistenceResult::Unsupported;
	if ( !path.isValid() || !path.getNamespace().equals( "editor" ) )
		return SIREditorPersistenceResult::InvalidArgument;
	return mapVfsResult( m_pVFS->removeClosed( path ) );
}
