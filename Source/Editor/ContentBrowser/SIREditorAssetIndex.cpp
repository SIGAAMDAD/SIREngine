#include "SIREditorAssetIndex.h"

#include <string.h>

namespace
{
char sirAssetFold( char ch ) noexcept
{
	return ch >= 'A' && ch <= 'Z' ? static_cast<char>( ch + ( 'a' - 'A' ) ) : ch;
}

bool sirAssetTextMatch( SIRStringView value, SIRStringView literal, SIREditorSearchOperator op ) noexcept
{
	if ( value.isEmpty() || literal.isEmpty() ) {
		return false;
	}
	if ( op == SIREditorSearchOperator::Exact ) {
		if ( value.size() != literal.size() ) {
			return false;
		}
		for ( uint32_t i = 0; i < value.size(); ++i ) {
			if ( sirAssetFold( value[i] ) != sirAssetFold( literal[i] ) ) {
				return false;
			}
		}
		return true;
	}
	if ( op == SIREditorSearchOperator::Prefix ) {
		if ( value.size() < literal.size() ) {
			return false;
		}
		for ( uint32_t i = 0; i < literal.size(); ++i ) {
			if ( sirAssetFold( value[i] ) != sirAssetFold( literal[i] ) ) {
				return false;
			}
		}
		return true;
	}
	if ( op != SIREditorSearchOperator::Contains ) {
		return false;
	}
	for ( uint32_t i = 0; i + literal.size() <= value.size(); ++i ) {
		bool bEqual = true;
		for ( uint32_t j = 0; j < literal.size(); ++j ) {
			if ( sirAssetFold( value[i + j] ) != sirAssetFold( literal[j] ) ) {
				bEqual = false;
				break;
			}
		}
		if ( bEqual ) {
			return true;
		}
	}
	return false;
}

bool sirAssetCompareNumber( uint64_t value, uint64_t literal, SIREditorSearchOperator op ) noexcept
{
	switch ( op ) {
	case SIREditorSearchOperator::Exact:
		return value == literal;
	case SIREditorSearchOperator::Less:
		return value < literal;
	case SIREditorSearchOperator::LessEqual:
		return value <= literal;
	case SIREditorSearchOperator::Greater:
		return value > literal;
	case SIREditorSearchOperator::GreaterEqual:
		return value >= literal;
	default:
		return false;
	}
}

bool sirAssetMatchToken( const SIREditorAssetIndexRecord& record, const SIREditorSearchToken& token, bool *pKnown ) noexcept
{
	*pKnown = true;
	bool bMatch = false;
	const SIRStringView value( token.szValue, static_cast<uint32_t>( strnlen( token.szValue, sizeof( token.szValue ) ) ) );
	const SIRStringView relative = record.Path.getRelativePath();
	if ( strcmp( token.szField, "name" ) == 0 || strcmp( token.szField, "text" ) == 0 || strcmp( token.szField, "any" ) == 0 ) {
		uint32_t nStart = 0;
		for ( uint32_t i = 0; i < relative.getSize(); ++i ) {
			if ( relative[i] == '/' ) {
				nStart = i + 1;
			}
		}
		const SIRStringView leaf = relative.substr( nStart );
		bMatch = sirAssetTextMatch( leaf, value, token.eOperator );
		if ( !bMatch && ( strcmp( token.szField, "text" ) == 0 || strcmp( token.szField, "any" ) == 0 ) ) {
			bMatch = sirAssetTextMatch( relative, value, token.eOperator );
		}
	} else if ( strcmp( token.szField, "path" ) == 0 ) {
		bMatch = sirAssetTextMatch( record.Path.getView(), value, token.eOperator );
	} else if ( strcmp( token.szField, "type" ) == 0 ) {
		*pKnown = record.szType[0] != '\0';
		bMatch =
			*pKnown && sirAssetTextMatch(
						   SIRStringView( record.szType, static_cast<uint32_t>( strnlen( record.szType, sizeof( record.szType ) ) ) ), value, token.eOperator
					   );
	} else if ( strcmp( token.szField, "tag" ) == 0 ) {
		*pKnown = record.bTagKnown;
		bMatch = *pKnown && sirAssetTextMatch(
								SIRStringView( record.szTag, static_cast<uint32_t>( strnlen( record.szTag, sizeof( record.szTag ) ) ) ), value, token.eOperator
							);
	} else if ( strcmp( token.szField, "size" ) == 0 ) {
		*pKnown = record.bSizeKnown;
		bMatch = *pKnown && sirAssetCompareNumber( record.SizeBytes, token.nLiteral, token.eOperator );
	} else if ( strcmp( token.szField, "width" ) == 0 ) {
		*pKnown = record.bDimensionsKnown;
		bMatch = *pKnown && sirAssetCompareNumber( record.Width, token.nLiteral, token.eOperator );
	} else if ( strcmp( token.szField, "height" ) == 0 ) {
		*pKnown = record.bDimensionsKnown;
		bMatch = *pKnown && sirAssetCompareNumber( record.Height, token.nLiteral, token.eOperator );
	} else if ( strcmp( token.szField, "modified" ) == 0 ) {
		*pKnown = record.bModifiedKnown && token.eLiteral != SIREditorSearchLiteral::Date && token.eLiteral != SIREditorSearchLiteral::Today;
		bMatch = *pKnown && sirAssetCompareNumber( record.ModifiedNanoseconds, token.nLiteral, token.eOperator );
	} else if ( strcmp( token.szField, "import" ) == 0 ) {
		*pKnown = record.bImportKnown;
		const char *pszState = record.Import == SIREditorAssetImportState::Pending	? "pending"
							   : record.Import == SIREditorAssetImportState::Failed ? "failed"
							   : record.Import == SIREditorAssetImportState::Stale	? "stale"
							   : record.Import == SIREditorAssetImportState::Ready	? "ready"
																					: "unknown";
		bMatch = *pKnown && sirAssetTextMatch( SIRStringView( pszState, static_cast<uint32_t>( strlen( pszState ) ) ), value, token.eOperator );
	} else if ( strcmp( token.szField, "is" ) == 0 ) {
		if ( token.eFlag == SIREditorSearchFlag::Symlink ) {
			bMatch = record.Kind == SIREditorBrowserEntryKind::Symlink;
		} else if ( token.eFlag == SIREditorSearchFlag::Pinned ) {
			*pKnown = record.bPinnedKnown;
			bMatch = *pKnown && record.bPinned;
		} else if ( token.eFlag == SIREditorSearchFlag::Unused ) {
			*pKnown = record.References != SIREditorAssetReferenceState::Unknown;
			bMatch = *pKnown && record.References == SIREditorAssetReferenceState::Unused;
		} else {
			*pKnown = false;
		}
	} else {
		*pKnown = false;
	}
	return token.bNegated ? ( *pKnown && !bMatch ) : bMatch;
}

bool sirAssetMatches( const SIREditorAssetIndexRecord& record, const SIREditorSearchQuery& query, bool *pKnown ) noexcept
{
	for ( uint32_t i = 0; i < query.nTokenCount; ++i ) {
		bool bTokenKnown = false;
		if ( !sirAssetMatchToken( record, query.tokens[i], &bTokenKnown ) ) {
			*pKnown = bTokenKnown;
			return false;
		}
		if ( !bTokenKnown ) {
			*pKnown = false;
			return false;
		}
	}
	*pKnown = true;
	return true;
}
}

SIREditorAssetIndexResult SIREditorAssetIndex::initialize( const SIREditorAssetIndexStorage& storage ) noexcept
{
	if ( m_bInitialized || storage.pRecords == nullptr || storage.pScratch == nullptr || storage.pRecords == storage.pScratch || storage.nCapacity == 0 ||
		 storage.nCapacity > SIR_EDITOR_ASSET_INDEX_MAX_ENTRIES ) {
		return SIREditorAssetIndexResult::InvalidArgument;
	}
	m_Storage = storage;
	m_View = { storage.pRecords, 0, 0, SIREditorAssetIndexProviderState::Unavailable };
	m_bInitialized = true;
	return SIREditorAssetIndexResult::Ok;
}

void SIREditorAssetIndex::shutdown() noexcept
{
	m_Storage = {};
	m_View = {};
	m_nSourceRevision = 0;
	m_bInitialized = false;
}

bool SIREditorAssetIndex::validRecord( const SIREditorAssetIndexRecord& record ) noexcept
{
	if ( !record.Path.isValid() || !record.Path.getNamespace().equals( "res" ) || isProjectPrivatePath( record.Path ) ||
		 record.Kind == SIREditorBrowserEntryKind::Unknown || record.Import > SIREditorAssetImportState::Ready ||
		 record.References > SIREditorAssetReferenceState::Unused ) {
		return false;
	}
	if ( strnlen( record.szType, sizeof( record.szType ) ) == sizeof( record.szType ) ||
		 strnlen( record.szTag, sizeof( record.szTag ) ) == sizeof( record.szTag ) ) {
		return false;
	}
	if ( record.bDimensionsKnown && ( record.Width == 0 || record.Height == 0 ) ) {
		return false;
	}
	if ( record.bImportKnown && record.Import == SIREditorAssetImportState::Unknown ) {
		return false;
	}
	return true;
}

int32_t SIREditorAssetIndex::findIn( const SIREditorAssetIndexRecord *pRecords, uint32_t nCount, const SIRVFSPath& path ) const noexcept
{
	for ( uint32_t i = 0; i < nCount; ++i ) {
		if ( pRecords[i].Path == path ) {
			return static_cast<int32_t>( i );
		}
	}
	return -1;
}

SIREditorAssetIndexResult SIREditorAssetIndex::replaceSnapshot(
	const SIREditorAssetIndexRecord *pRecords,
	uint32_t nCount,
	uint64_t nSourceRevision,
	bool bComplete
) noexcept
{
	if ( !m_bInitialized ) {
		return SIREditorAssetIndexResult::NotInitialized;
	}
	if ( nCount > m_Storage.nCapacity || ( nCount != 0 && pRecords == nullptr ) || nSourceRevision == 0 ) {
		return nCount > m_Storage.nCapacity ? SIREditorAssetIndexResult::CapacityExceeded : SIREditorAssetIndexResult::InvalidArgument;
	}
	if ( nSourceRevision < m_nSourceRevision ) {
		return SIREditorAssetIndexResult::StaleRevision;
	}
	if ( m_View.nRevision == UINT64_MAX ) {
		return SIREditorAssetIndexResult::CapacityExceeded;
	}
	for ( uint32_t i = 0; i < nCount; ++i ) {
		if ( !validRecord( pRecords[i] ) ) {
			return pRecords[i].Path.isValid() ? SIREditorAssetIndexResult::InvalidPath : SIREditorAssetIndexResult::InvalidArgument;
		}
		for ( uint32_t j = 0; j < i; ++j ) {
			if ( pRecords[i].Path == pRecords[j].Path ) {
				return SIREditorAssetIndexResult::InvalidArgument;
			}
		}
		m_Storage.pScratch[i] = pRecords[i];
	}
	if ( nCount != 0 ) {
		memmove( m_Storage.pRecords, m_Storage.pScratch, nCount * sizeof( *m_Storage.pRecords ) );
	}
	m_nSourceRevision = nSourceRevision;
	++m_View.nRevision;
	m_View.nCount = nCount;
	m_View.eIndexState = bComplete ? SIREditorAssetIndexProviderState::Complete : SIREditorAssetIndexProviderState::Partial;
	return bComplete ? SIREditorAssetIndexResult::Ok : SIREditorAssetIndexResult::Partial;
}

SIREditorAssetIndexResult SIREditorAssetIndex::reconcileDirectory(
	const SIRVFSPath& directory,
	const SIREditorBrowserEntry *pEntries,
	uint32_t nEntryCount,
	bool bDirectoryComplete,
	const SIRVFSPath *pPins,
	uint32_t nPinCount
) noexcept
{
	if ( !m_bInitialized ) {
		return SIREditorAssetIndexResult::NotInitialized;
	}
	if ( !directory.isValid() || !directory.getNamespace().equals( "res" ) || isProjectPrivatePath( directory ) ||
		 ( nEntryCount != 0 && pEntries == nullptr ) || ( nPinCount != 0 && pPins == nullptr ) || nEntryCount > m_Storage.nCapacity ||
		 m_nSourceRevision == UINT64_MAX ) {
		return nEntryCount > m_Storage.nCapacity ? SIREditorAssetIndexResult::CapacityExceeded : SIREditorAssetIndexResult::InvalidArgument;
	}
	uint32_t nCandidateCount = 0;
	for ( uint32_t i = 0; i < m_View.nCount; ++i ) {
		SIRVFSPath parent{};
		const bool bInDirectory = m_Storage.pRecords[i].Path.getParentPath( parent ) == SIRVFSPathResult::VfsPathOk && parent == directory;
		if ( bDirectoryComplete && bInDirectory ) {
			continue;
		}
		if ( nCandidateCount == m_Storage.nCapacity ) {
			return SIREditorAssetIndexResult::CapacityExceeded;
		}
		m_Storage.pScratch[nCandidateCount++] = m_Storage.pRecords[i];
	}
	for ( uint32_t i = 0; i < nEntryCount; ++i ) {
		SIRVFSPath parent{};
		if ( pEntries[i].Path.getParentPath( parent ) != SIRVFSPathResult::VfsPathOk || parent != directory ) {
			return SIREditorAssetIndexResult::InvalidPath;
		}
		SIREditorAssetIndexRecord record{};
		record.Path = pEntries[i].Path;
		record.Kind = pEntries[i].Kind;
		record.SizeBytes = pEntries[i].SizeBytes;
		record.ModifiedNanoseconds = pEntries[i].ModifiedNanoseconds;
		record.ContentRevision = pEntries[i].ContentRevision;
		record.bSizeKnown = pEntries[i].Kind == SIREditorBrowserEntryKind::File;
		record.bModifiedKnown = true;
		if ( pEntries[i].Kind == SIREditorBrowserEntryKind::Symlink ) {
			record.bSizeKnown = false;
			record.bModifiedKnown = false;
		}
		record.bPinnedKnown = true;
		for ( uint32_t j = 0; j < nPinCount; ++j ) {
			if ( pPins[j] == record.Path ) {
				record.bPinned = true;
				break;
			}
		}
		if ( !validRecord( record ) ) {
			return SIREditorAssetIndexResult::InvalidPath;
		}
		bool bReplaced = false;
		for ( uint32_t j = 0; j < nCandidateCount; ++j ) {
			if ( m_Storage.pScratch[j].Path == record.Path ) {
				if ( bDirectoryComplete ) {
					return SIREditorAssetIndexResult::InvalidArgument;
				}
				m_Storage.pScratch[j] = record;
				bReplaced = true;
				break;
			}
		}
		if ( !bReplaced ) {
			if ( nCandidateCount == m_Storage.nCapacity ) {
				return SIREditorAssetIndexResult::CapacityExceeded;
			}
			m_Storage.pScratch[nCandidateCount++] = record;
		}
	}
	const SIREditorAssetIndexResult result = replaceSnapshot( m_Storage.pScratch, nCandidateCount, m_nSourceRevision + 1, false );
	return result == SIREditorAssetIndexResult::Ok ? SIREditorAssetIndexResult::Partial : result;
}

SIREditorAssetIndexResult SIREditorAssetIndex::setPinned( const SIRVFSPath& path, bool bPinned, uint64_t nExpectedIndexRevision ) noexcept
{
	if ( !m_bInitialized ) {
		return SIREditorAssetIndexResult::NotInitialized;
	}
	if ( nExpectedIndexRevision != m_View.nRevision ) {
		return SIREditorAssetIndexResult::StaleRevision;
	}
	if ( m_View.nRevision == UINT64_MAX ) {
		return SIREditorAssetIndexResult::CapacityExceeded;
	}
	const int32_t iRecord = findIn( m_Storage.pRecords, m_View.nCount, path );
	if ( iRecord < 0 ) {
		return SIREditorAssetIndexResult::InvalidPath;
	}
	memmove( m_Storage.pScratch, m_Storage.pRecords, m_View.nCount * sizeof( *m_Storage.pRecords ) );
	m_Storage.pScratch[iRecord].bPinned = bPinned;
	m_Storage.pScratch[iRecord].bPinnedKnown = true;
	memmove( m_Storage.pRecords, m_Storage.pScratch, m_View.nCount * sizeof( *m_Storage.pRecords ) );
	++m_View.nRevision;
	return SIREditorAssetIndexResult::Ok;
}

SIREditorAssetIndexResult SIREditorAssetIndex::upsert( const SIREditorAssetIndexRecord& record, uint64_t nExpectedIndexRevision ) noexcept
{
	if ( !m_bInitialized ) {
		return SIREditorAssetIndexResult::NotInitialized;
	}
	if ( !validRecord( record ) ) {
		return record.Path.isValid() ? SIREditorAssetIndexResult::InvalidPath : SIREditorAssetIndexResult::InvalidArgument;
	}
	if ( nExpectedIndexRevision != m_View.nRevision ) {
		return SIREditorAssetIndexResult::StaleRevision;
	}
	if ( m_View.nRevision == UINT64_MAX ) {
		return SIREditorAssetIndexResult::CapacityExceeded;
	}
	memmove( m_Storage.pScratch, m_Storage.pRecords, m_View.nCount * sizeof( *m_Storage.pRecords ) );
	int32_t i = findIn( m_Storage.pScratch, m_View.nCount, record.Path );
	uint32_t nCount = m_View.nCount;
	if ( i < 0 ) {
		if ( nCount >= m_Storage.nCapacity ) {
			return SIREditorAssetIndexResult::CapacityExceeded;
		}
		i = static_cast<int32_t>( nCount++ );
	}
	m_Storage.pScratch[i] = record;
	memmove( m_Storage.pRecords, m_Storage.pScratch, nCount * sizeof( *m_Storage.pRecords ) );
	m_View.nCount = nCount;
	++m_View.nRevision;
	if ( m_View.eIndexState == SIREditorAssetIndexProviderState::Unavailable ) {
		m_View.eIndexState = SIREditorAssetIndexProviderState::Partial;
	}
	return SIREditorAssetIndexResult::Ok;
}

SIREditorAssetIndexResult SIREditorAssetIndex::remove( const SIRVFSPath& path, uint64_t nExpectedIndexRevision ) noexcept
{
	if ( !m_bInitialized ) {
		return SIREditorAssetIndexResult::NotInitialized;
	}
	if ( !path.isValid() || !path.getNamespace().equals( "res" ) || isProjectPrivatePath( path ) ) {
		return SIREditorAssetIndexResult::InvalidPath;
	}
	if ( nExpectedIndexRevision != m_View.nRevision ) {
		return SIREditorAssetIndexResult::StaleRevision;
	}
	if ( m_View.nRevision == UINT64_MAX ) {
		return SIREditorAssetIndexResult::CapacityExceeded;
	}
	const int32_t iFound = findIn( m_Storage.pRecords, m_View.nCount, path );
	if ( iFound < 0 ) {
		return SIREditorAssetIndexResult::InvalidPath;
	}
	memmove( m_Storage.pScratch, m_Storage.pRecords, m_View.nCount * sizeof( *m_Storage.pRecords ) );
	for ( uint32_t i = static_cast<uint32_t>( iFound ) + 1; i < m_View.nCount; ++i ) {
		m_Storage.pScratch[i - 1] = m_Storage.pScratch[i];
	}
	memmove( m_Storage.pRecords, m_Storage.pScratch, ( m_View.nCount - 1 ) * sizeof( *m_Storage.pRecords ) );
	--m_View.nCount;
	++m_View.nRevision;
	m_View.eIndexState = SIREditorAssetIndexProviderState::Partial;
	return SIREditorAssetIndexResult::Ok;
}

const SIREditorAssetIndexRecord *SIREditorAssetIndex::find( const SIRVFSPath& path ) const noexcept
{
	if ( !m_bInitialized ) {
		return nullptr;
	}
	const int32_t iFound = findIn( m_Storage.pRecords, m_View.nCount, path );
	return iFound < 0 ? nullptr : &m_Storage.pRecords[iFound];
}

SIREditorAssetIndexResult SIREditorAssetIndex::query(
	const SIREditorSearchQuery& query,
	SIREditorAssetIndexRecord *pOutput,
	uint32_t nCapacity,
	uint32_t *pCount
) const noexcept
{
	if ( !m_bInitialized ) {
		return SIREditorAssetIndexResult::NotInitialized;
	}
	if ( pCount == nullptr || !query.bValid || query.nTokenCount > 64 || ( nCapacity != 0 && pOutput == nullptr ) ) {
		return SIREditorAssetIndexResult::InvalidQuery;
	}
	for ( uint32_t i = 0; i < query.nTokenCount; ++i ) {
		const SIREditorSearchToken& token = query.tokens[i];
		const bool bNeedsText =
			token.eLiteral == SIREditorSearchLiteral::Text || token.eLiteral == SIREditorSearchLiteral::Date || token.eLiteral == SIREditorSearchLiteral::Today;
		if ( token.szField[0] == '\0' || ( bNeedsText && token.szValue[0] == '\0' ) ||
			 strnlen( token.szField, sizeof( token.szField ) ) == sizeof( token.szField ) ||
			 strnlen( token.szValue, sizeof( token.szValue ) ) == sizeof( token.szValue ) || token.eOperator > SIREditorSearchOperator::GreaterEqual ||
			 token.eLiteral > SIREditorSearchLiteral::Flag ) {
			return SIREditorAssetIndexResult::InvalidQuery;
		}
		const bool bKnownField = strcmp( token.szField, "any" ) == 0 || strcmp( token.szField, "text" ) == 0 || strcmp( token.szField, "name" ) == 0 ||
								 strcmp( token.szField, "path" ) == 0 || strcmp( token.szField, "type" ) == 0 || strcmp( token.szField, "tag" ) == 0 ||
								 strcmp( token.szField, "size" ) == 0 || strcmp( token.szField, "width" ) == 0 || strcmp( token.szField, "height" ) == 0 ||
								 strcmp( token.szField, "modified" ) == 0 || strcmp( token.szField, "import" ) == 0 || strcmp( token.szField, "is" ) == 0;
		if ( !bKnownField ) {
			return SIREditorAssetIndexResult::InvalidQuery;
		}
	}
	uint32_t nMatches = 0;
	bool bUnknown = false;
	for ( uint32_t i = 0; i < m_View.nCount; ++i ) {
		bool bKnown = false;
		if ( sirAssetMatches( m_Storage.pRecords[i], query, &bKnown ) ) {
			++nMatches;
		} else if ( !bKnown ) {
			bUnknown = true;
		}
	}
	if ( nMatches > nCapacity ) {
		return SIREditorAssetIndexResult::CapacityExceeded;
	}
	uint32_t nOut = 0;
	for ( uint32_t i = 0; i < m_View.nCount; ++i ) {
		bool bKnown = false;
		if ( sirAssetMatches( m_Storage.pRecords[i], query, &bKnown ) ) {
			pOutput[nOut++] = m_Storage.pRecords[i];
		}
	}
	*pCount = nOut;
	return bUnknown || m_View.eIndexState != SIREditorAssetIndexProviderState::Complete ? SIREditorAssetIndexResult::Partial : SIREditorAssetIndexResult::Ok;
}
