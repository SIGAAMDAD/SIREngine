#include "SIREditorBrowserCollections.h"

#include <string.h>

namespace
{
char sirCollectionLower( char value ) noexcept
{
	return value >= 'A' && value <= 'Z' ? static_cast<char>( value + ( 'a' - 'A' ) ) : value;
}

bool sirCollectionSpace( char value ) noexcept
{
	return value == ' ' || value == '\t' || value == '\r' || value == '\n';
}
}

SIREditorBrowserCollections::SIREditorBrowserCollections( void ) noexcept = default;

SIREditorBrowserCollectionResult SIREditorBrowserCollections::initialize( uint32_t nCollectionCapacity, uint32_t nPathCapacity ) noexcept
{
	if ( m_bInitialized || nCollectionCapacity == 0 || nCollectionCapacity > SIR_EDITOR_BROWSER_MAX_COLLECTIONS || nPathCapacity == 0 ||
		 nPathCapacity > SIR_EDITOR_BROWSER_MAX_COLLECTION_PATHS ) {
		return SIREditorBrowserCollectionResult::InvalidArgument;
	}
	m_nCollectionCapacity = nCollectionCapacity;
	m_nPathCapacity = nPathCapacity;
	m_bInitialized = true;
	return SIREditorBrowserCollectionResult::Ok;
}

void SIREditorBrowserCollections::shutdown( void ) noexcept
{
	for ( Record& record : m_Records ) {
		record = {};
	}
	for ( Member& member : m_Members ) {
		member = {};
	}
	m_nCollectionCapacity = 0;
	m_nPathCapacity = 0;
	m_bInitialized = false;
}

bool SIREditorBrowserCollections::validName( SIRStringView name ) noexcept
{
	if ( name.getData() == nullptr || name.getSize() == 0 || name.getSize() >= SIR_EDITOR_BROWSER_COLLECTION_NAME_BYTES ) {
		return false;
	}
	if ( sirCollectionSpace( name[0] ) || sirCollectionSpace( name[name.getSize() - 1] ) ) {
		return false;
	}
	for ( uint32_t i = 0; i < name.getSize(); ++i ) {
		const unsigned char value = static_cast<unsigned char>( name[i] );
		if ( value < 32 || value == 127 ) {
			return false;
		}
	}
	return true;
}

uint32_t SIREditorBrowserCollections::boundedLength( const char *pszText, uint32_t nCapacity ) noexcept
{
	if ( pszText == nullptr ) {
		return UINT32_MAX;
	}
	uint32_t length = 0;
	while ( length < nCapacity && pszText[length] != '\0' ) {
		++length;
	}
	return length;
}

int32_t SIREditorBrowserCollections::findRecord( SIREditorBrowserCollectionId id ) const noexcept
{
	if ( !id.isValid() ) {
		return -1;
	}
	for ( uint32_t i = 0; i < m_nCollectionCapacity; ++i ) {
		if ( m_Records[i].bOccupied && m_Records[i].Id == id ) {
			return static_cast<int32_t>( i );
		}
	}
	return -1;
}

bool SIREditorBrowserCollections::validResourcePath( const SIRVFSPath& path ) const noexcept
{
	return path.isValid() && path.getNamespace().equals( "res" ) && !isProjectPrivatePath( path );
}

bool SIREditorBrowserCollections::containsPath( const SIRVFSPath *pPaths, uint32_t nCount, const SIRVFSPath& path ) noexcept
{
	for ( uint32_t i = 0; i < nCount; ++i ) {
		if ( pPaths[i] == path ) {
			return true;
		}
	}
	return false;
}

bool SIREditorBrowserCollections::validIndex( const SIREditorBrowserCollectionIndexView& index ) const noexcept
{
	if ( index.State != SIREditorBrowserCollectionProviderState::Unavailable && index.State != SIREditorBrowserCollectionProviderState::Partial &&
		 index.State != SIREditorBrowserCollectionProviderState::Complete ) {
		return false;
	}
	if ( index.AssetCount > index.AssetCapacity || index.SmartResultCount > index.SmartResultCapacity ||
		 ( index.AssetCount != 0 && index.pAssetPaths == nullptr ) || ( index.SmartResultCount != 0 && index.pSmartResults == nullptr ) ||
		 ( index.State == SIREditorBrowserCollectionProviderState::Unavailable && ( index.AssetCount != 0 || index.SmartResultCount != 0 ) ) ||
		 ( index.State != SIREditorBrowserCollectionProviderState::Unavailable && index.Revision == 0 ) ) {
		return false;
	}
	if ( index.State == SIREditorBrowserCollectionProviderState::Unavailable ) {
		return true;
	}
	for ( uint32_t i = 0; i < index.AssetCount; ++i ) {
		if ( !validResourcePath( index.pAssetPaths[i] ) ) {
			return false;
		}
		for ( uint32_t j = 0; j < i; ++j )
			if ( index.pAssetPaths[j] == index.pAssetPaths[i] ) {
				return false;
			}
	}
	for ( uint32_t i = 0; i < index.SmartResultCount; ++i ) {
		const SIREditorBrowserCollectionQueryResult& result = index.pSmartResults[i];
		if ( !result.Id.isValid() || !validResourcePath( result.Path ) ) {
			return false;
		}
		for ( uint32_t j = 0; j < i; ++j ) {
			if ( index.pSmartResults[j].Id == result.Id && index.pSmartResults[j].Path == result.Path ) {
				return false;
			}
		}
	}
	return true;
}

SIREditorBrowserCollectionResult SIREditorBrowserCollections::create(
	const SIREditorBrowserCollectionDesc& desc,
	const SIREditorSearchService *pSearch,
	SIREditorBrowserCollectionId *pOutId
) noexcept
{
	if ( !m_bInitialized ) {
		return SIREditorBrowserCollectionResult::NotInitialized;
	}
	if ( pOutId == nullptr || desc.StableId == 0 ||
		 ( desc.Kind != SIREditorBrowserCollectionKind::Manual && desc.Kind != SIREditorBrowserCollectionKind::Smart ) ) {
		return SIREditorBrowserCollectionResult::InvalidArgument;
	}
	if ( !validName( desc.Name ) ) {
		return SIREditorBrowserCollectionResult::InvalidName;
	}
	char query[SIR_EDITOR_BROWSER_COLLECTION_QUERY_BYTES]{};
	if ( desc.Kind == SIREditorBrowserCollectionKind::Smart ) {
		if ( pSearch == nullptr ) {
			return SIREditorBrowserCollectionResult::ProviderUnavailable;
		}
		const uint32_t nLength = boundedLength( desc.pszQuery, sizeof( query ) );
		if ( nLength == 0 || nLength >= sizeof( query ) ) {
			return SIREditorBrowserCollectionResult::InvalidQuery;
		}
		memcpy( query, desc.pszQuery, nLength );
		SIREditorSearchQuery parsed{};
		if ( pSearch->parse( query, parsed ) != SIREditorServiceResult::Ok || !parsed.bValid ) {
			return SIREditorBrowserCollectionResult::InvalidQuery;
		}
	} else if ( desc.pszQuery != nullptr && desc.pszQuery[0] != '\0' ) {
		return SIREditorBrowserCollectionResult::InvalidArgument;
	}
	int32_t nFree = -1;
	for ( uint32_t i = 0; i < m_nCollectionCapacity; ++i ) {
		const Record& record = m_Records[i];
		if ( !record.bOccupied ) {
			if ( nFree < 0 ) {
				nFree = static_cast<int32_t>( i );
			}
			continue;
		}
		if ( record.Id.Value == desc.StableId ) {
			return SIREditorBrowserCollectionResult::Duplicate;
		}
		if ( record.Name[0] != '\0' ) {
			bool sameName = true;
			for ( uint32_t c = 0; c < desc.Name.getSize(); ++c ) {
				if ( record.Name[c] == '\0' || sirCollectionLower( record.Name[c] ) != sirCollectionLower( desc.Name[c] ) ) {
					sameName = false;
					break;
				}
			}
			if ( sameName && record.Name[desc.Name.getSize()] == '\0' ) {
				return SIREditorBrowserCollectionResult::Duplicate;
			}
		}
	}
	if ( nFree < 0 ) {
		return SIREditorBrowserCollectionResult::CapacityExceeded;
	}
	Record record{};
	record.Id.Value = desc.StableId;
	memcpy( record.Name, desc.Name.getData(), desc.Name.getSize() );
	record.Name[desc.Name.getSize()] = '\0';
	memcpy( record.Query, query, sizeof( query ) );
	record.Kind = desc.Kind;
	record.bOccupied = true;
	m_Records[nFree] = record;
	*pOutId = record.Id;
	return SIREditorBrowserCollectionResult::Ok;
}

SIREditorBrowserCollectionResult SIREditorBrowserCollections::add( SIREditorBrowserCollectionId id, const SIRVFSPath& path ) noexcept
{
	if ( !m_bInitialized ) {
		return SIREditorBrowserCollectionResult::NotInitialized;
	}
	const int32_t iRecord = findRecord( id );
	if ( iRecord < 0 ) {
		return SIREditorBrowserCollectionResult::NotFound;
	}
	if ( m_Records[iRecord].Kind != SIREditorBrowserCollectionKind::Manual ) {
		return SIREditorBrowserCollectionResult::Unsupported;
	}
	if ( !validResourcePath( path ) ) {
		return SIREditorBrowserCollectionResult::InvalidPath;
	}
	int32_t nFree = -1;
	for ( uint32_t i = 0; i < m_nPathCapacity; ++i ) {
		const Member& member = m_Members[i];
		if ( !member.bOccupied ) {
			if ( nFree < 0 ) {
				nFree = static_cast<int32_t>( i );
			}
			continue;
		}
		if ( member.Id == id && member.Path == path ) {
			return SIREditorBrowserCollectionResult::Duplicate;
		}
	}
	if ( nFree < 0 ) {
		return SIREditorBrowserCollectionResult::CapacityExceeded;
	}
	m_Members[nFree] = { id, path, true };
	return SIREditorBrowserCollectionResult::Ok;
}

SIREditorBrowserCollectionResult SIREditorBrowserCollections::remove( SIREditorBrowserCollectionId id, const SIRVFSPath& path ) noexcept
{
	if ( !m_bInitialized ) {
		return SIREditorBrowserCollectionResult::NotInitialized;
	}
	const int32_t iRecord = findRecord( id );
	if ( iRecord < 0 ) {
		return SIREditorBrowserCollectionResult::NotFound;
	}
	if ( m_Records[iRecord].Kind != SIREditorBrowserCollectionKind::Manual ) {
		return SIREditorBrowserCollectionResult::Unsupported;
	}
	for ( uint32_t i = 0; i < m_nPathCapacity; ++i ) {
		if ( m_Members[i].bOccupied && m_Members[i].Id == id && m_Members[i].Path == path ) {
			for ( uint32_t j = i + 1; j < m_nPathCapacity; ++j ) {
				m_Members[j - 1] = m_Members[j];
			}
			m_Members[m_nPathCapacity - 1] = {};
			return SIREditorBrowserCollectionResult::Ok;
		}
	}
	return SIREditorBrowserCollectionResult::NotFound;
}

SIREditorBrowserCollectionResult SIREditorBrowserCollections::setQuery(
	SIREditorBrowserCollectionId id,
	const char *pszQuery,
	const SIREditorSearchService& search
) noexcept
{
	if ( !m_bInitialized ) {
		return SIREditorBrowserCollectionResult::NotInitialized;
	}
	const int32_t iRecord = findRecord( id );
	if ( iRecord < 0 ) {
		return SIREditorBrowserCollectionResult::NotFound;
	}
	if ( m_Records[iRecord].Kind != SIREditorBrowserCollectionKind::Smart ) {
		return SIREditorBrowserCollectionResult::Unsupported;
	}
	char staged[SIR_EDITOR_BROWSER_COLLECTION_QUERY_BYTES]{};
	const uint32_t nLength = boundedLength( pszQuery, sizeof( staged ) );
	if ( nLength == 0 || nLength >= sizeof( staged ) ) {
		return SIREditorBrowserCollectionResult::InvalidQuery;
	}
	memcpy( staged, pszQuery, nLength );
	SIREditorSearchQuery parsed{};
	if ( search.parse( staged, parsed ) != SIREditorServiceResult::Ok || !parsed.bValid ) {
		return SIREditorBrowserCollectionResult::InvalidQuery;
	}
	memcpy( m_Records[iRecord].Query, staged, sizeof( staged ) );
	return SIREditorBrowserCollectionResult::Ok;
}

SIREditorBrowserCollectionResult SIREditorBrowserCollections::evaluate(
	SIREditorBrowserCollectionId id,
	const SIREditorBrowserCollectionIndexView *pIndex,
	SIREditorBrowserCollectionItem *pItems,
	uint32_t nItemCapacity,
	uint32_t *pOutCount,
	SIREditorBrowserCollectionProviderState *pOutProvider,
	uint64_t *pOutRevision
) const noexcept
{
	if ( !m_bInitialized ) {
		return SIREditorBrowserCollectionResult::NotInitialized;
	}
	const int32_t iRecord = findRecord( id );
	if ( iRecord < 0 ) {
		return SIREditorBrowserCollectionResult::NotFound;
	}
	if ( pOutCount == nullptr || pOutProvider == nullptr || pOutRevision == nullptr || ( nItemCapacity != 0 && pItems == nullptr ) ) {
		return SIREditorBrowserCollectionResult::InvalidArgument;
	}
	*pOutCount = 0;
	*pOutProvider = SIREditorBrowserCollectionProviderState::Unavailable;
	*pOutRevision = 0;
	if ( pIndex != nullptr && !validIndex( *pIndex ) ) {
		return SIREditorBrowserCollectionResult::InvalidArgument;
	}
	const Record& record = m_Records[iRecord];
	const bool hasIndex = pIndex != nullptr && pIndex->State != SIREditorBrowserCollectionProviderState::Unavailable;
	if ( !hasIndex ) {
		if ( record.Kind == SIREditorBrowserCollectionKind::Manual ) {
			uint32_t count = 0;
			for ( uint32_t i = 0; i < m_nPathCapacity; ++i )
				if ( m_Members[i].bOccupied && m_Members[i].Id == id )
					++count;
			if ( count > nItemCapacity ) {
				return SIREditorBrowserCollectionResult::CapacityExceeded;
			}
			for ( uint32_t i = 0; i < m_nPathCapacity; ++i ) {
				if ( m_Members[i].bOccupied && m_Members[i].Id == id ) {
					SIREditorBrowserCollectionItem item{};
					item.Path = m_Members[i].Path;
					pItems[( *pOutCount )++] = item;
				}
			}
		}
		return SIREditorBrowserCollectionResult::ProviderUnavailable;
	}
	*pOutProvider = pIndex->State;
	*pOutRevision = pIndex->Revision;
	uint32_t count = 0;
	if ( record.Kind == SIREditorBrowserCollectionKind::Manual ) {
		for ( uint32_t i = 0; i < m_nPathCapacity; ++i )
			if ( m_Members[i].bOccupied && m_Members[i].Id == id )
				++count;
	} else {
		for ( uint32_t i = 0; i < pIndex->SmartResultCount; ++i )
			if ( pIndex->pSmartResults[i].Id == id )
				++count;
	}
	if ( count > nItemCapacity ) {
		return SIREditorBrowserCollectionResult::CapacityExceeded;
	}
	if ( record.Kind == SIREditorBrowserCollectionKind::Manual ) {
		for ( uint32_t i = 0; i < m_nPathCapacity; ++i ) {
			const Member& member = m_Members[i];
			if ( !member.bOccupied || member.Id != id ) {
				continue;
			}
			const bool found = containsPath( pIndex->pAssetPaths, pIndex->AssetCount, member.Path );
			SIREditorBrowserCollectionItem& item = pItems[( *pOutCount )++];
			item.Path = member.Path;
			item.bMissingKnown = found || pIndex->State == SIREditorBrowserCollectionProviderState::Complete;
			item.bMissing = !found && item.bMissingKnown;
		}
	} else {
		for ( uint32_t i = 0; i < pIndex->SmartResultCount; ++i ) {
			const SIREditorBrowserCollectionQueryResult& result = pIndex->pSmartResults[i];
			if ( result.Id == id ) {
				SIREditorBrowserCollectionItem item{};
				item.Path = result.Path;
				pItems[( *pOutCount )++] = item;
			}
		}
	}
	return pIndex->State == SIREditorBrowserCollectionProviderState::Complete ? SIREditorBrowserCollectionResult::Ok
																			  : SIREditorBrowserCollectionResult::Partial;
}

uint32_t SIREditorBrowserCollections::getCollectionCount( void ) const noexcept
{
	if ( !m_bInitialized ) {
		return 0;
	}
	uint32_t count = 0;
	for ( uint32_t i = 0; i < m_nCollectionCapacity; ++i )
		if ( m_Records[i].bOccupied )
			++count;
	return count;
}

SIREditorBrowserCollectionResult SIREditorBrowserCollections::getCollectionAt( uint32_t iCollection, SIREditorBrowserCollectionInfo *pOutInfo ) const noexcept
{
	if ( !m_bInitialized ) {
		return SIREditorBrowserCollectionResult::NotInitialized;
	}
	if ( pOutInfo == nullptr ) {
		return SIREditorBrowserCollectionResult::InvalidArgument;
	}
	for ( uint32_t i = 0; i < m_nCollectionCapacity; ++i ) {
		const Record& record = m_Records[i];
		if ( !record.bOccupied ) {
			continue;
		}
		if ( iCollection != 0 ) {
			--iCollection;
			continue;
		}
		SIREditorBrowserCollectionInfo info{};
		info.Id = record.Id;
		memcpy( info.Name, record.Name, sizeof( info.Name ) );
		memcpy( info.Query, record.Query, sizeof( info.Query ) );
		info.Kind = record.Kind;
		info.PathCount = getPathCount( record.Id );
		*pOutInfo = info;
		return SIREditorBrowserCollectionResult::Ok;
	}
	return SIREditorBrowserCollectionResult::NotFound;
}

uint32_t SIREditorBrowserCollections::getPathCount( SIREditorBrowserCollectionId id ) const noexcept
{
	if ( !m_bInitialized || findRecord( id ) < 0 ) {
		return 0;
	}
	uint32_t count = 0;
	for ( uint32_t i = 0; i < m_nPathCapacity; ++i )
		if ( m_Members[i].bOccupied && m_Members[i].Id == id )
			++count;
	return count;
}

SIREditorBrowserCollectionResult SIREditorBrowserCollections::getPathAt( SIREditorBrowserCollectionId id, uint32_t iPath, SIRVFSPath *pOutPath ) const noexcept
{
	if ( !m_bInitialized ) {
		return SIREditorBrowserCollectionResult::NotInitialized;
	}
	if ( pOutPath == nullptr ) {
		return SIREditorBrowserCollectionResult::InvalidArgument;
	}
	if ( findRecord( id ) < 0 ) {
		return SIREditorBrowserCollectionResult::NotFound;
	}
	for ( uint32_t i = 0; i < m_nPathCapacity; ++i ) {
		if ( !m_Members[i].bOccupied || m_Members[i].Id != id ) {
			continue;
		}
		if ( iPath != 0 ) {
			--iPath;
			continue;
		}
		*pOutPath = m_Members[i].Path;
		return SIREditorBrowserCollectionResult::Ok;
	}
	return SIREditorBrowserCollectionResult::NotFound;
}

const char *SIREditorBrowserCollections::getName( SIREditorBrowserCollectionId id ) const noexcept
{
	const int32_t i = m_bInitialized ? findRecord( id ) : -1;
	return i < 0 ? nullptr : m_Records[i].Name;
}

const char *SIREditorBrowserCollections::getQuery( SIREditorBrowserCollectionId id ) const noexcept
{
	const int32_t i = m_bInitialized ? findRecord( id ) : -1;
	return i < 0 ? nullptr : m_Records[i].Query;
}

SIREditorBrowserCollectionResult SIREditorBrowserCollections::getKind(
	SIREditorBrowserCollectionId id,
	SIREditorBrowserCollectionKind *pOutKind
) const noexcept
{
	if ( !m_bInitialized ) {
		return SIREditorBrowserCollectionResult::NotInitialized;
	}
	if ( pOutKind == nullptr ) {
		return SIREditorBrowserCollectionResult::InvalidArgument;
	}
	const int32_t i = findRecord( id );
	if ( i < 0 ) {
		return SIREditorBrowserCollectionResult::NotFound;
	}
	*pOutKind = m_Records[i].Kind;
	return SIREditorBrowserCollectionResult::Ok;
}
