#include "SIREditorBulkRenameModel.h"

#include <Core/Algorithms/SIRStringOps.h>
#include <string.h>

namespace
{
bool validStamp( const SIREditorBulkRenameStamp& stamp ) noexcept
{
	return stamp.nEpoch != 0 && stamp.Tab.Slot < SIR_EDITOR_BROWSER_MAX_TABS && stamp.Tab.Generation != 0 && stamp.nListingRevision != 0;
}

bool sameTab( const SIREditorBulkRenameStamp& lhs, const SIREditorBulkRenameStamp& rhs ) noexcept
{
	return lhs.nEpoch == rhs.nEpoch && lhs.Tab == rhs.Tab;
}

bool isResourcePath( const SIRVFSPath& path ) noexcept
{
	return path.isValid() && path.getNamespace().equals( "res" ) && !isProjectPrivatePath( path );
}

SIRStringView leafName( const SIRVFSPath& path ) noexcept
{
	const SIRStringView relative = path.getRelativePath();
	for ( uint32_t i = relative.getSize(); i != 0; --i ) {
		if ( relative[i - 1] == '/' ) {
			return relative.substr( i );
		}
	}
	return relative;
}

bool isLeafFragment( SIRStringView value ) noexcept
{
	if ( value.isEmpty() ) {
		return true;
	}
	if ( value.getSize() > SIR_EDITOR_BULK_RENAME_MAX_NAME_BYTES || value.getData() == nullptr || !SIRStringOps::isValidUtf8( value ) ) {
		return false;
	}
	for ( uint32_t i = 0; i < value.getSize(); ++i ) {
		const uint8_t nByte = static_cast<uint8_t>( value[i] );
		if ( nByte < 0x20 || nByte == 0x7f || nByte == '/' || nByte == '\\' ) {
			return false;
		}
	}
	return true;
}

bool appendName( char *pszName, uint32_t& nWritten, SIRStringView value ) noexcept
{
	if ( value.getSize() > SIR_EDITOR_BULK_RENAME_MAX_NAME_BYTES - nWritten ) {
		return false;
	}
	if ( !value.isEmpty() ) {
		memcpy( pszName + nWritten, value.getData(), value.getSize() );
		nWritten += value.getSize();
	}
	return true;
}

bool appendReplacedStem( char *pszName, uint32_t& nWritten, SIRStringView stem, const SIREditorBulkRenameRule& rule ) noexcept
{
	if ( rule.Find.isEmpty() ) {
		return appendName( pszName, nWritten, stem );
	}
	uint32_t i = 0;
	while ( i < stem.getSize() ) {
		if ( stem.substr( i, rule.Find.getSize() ).equals( rule.Find ) ) {
			if ( !appendName( pszName, nWritten, rule.Replace ) ) {
				return false;
			}
			i += rule.Find.getSize();
		} else {
			if ( !appendName( pszName, nWritten, stem.substr( i, 1 ) ) ) {
				return false;
			}
			++i;
		}
	}
	return true;
}

bool appendNumber( char *pszName, uint32_t& nWritten, uint32_t nNumber, uint32_t nWidth ) noexcept
{
	char szDigits[10];
	uint32_t iBegin = sizeof( szDigits );
	do {
		szDigits[--iBegin] = static_cast<char>( '0' + nNumber % 10 );
		nNumber /= 10;
	} while ( nNumber != 0 );
	while ( sizeof( szDigits ) - iBegin < nWidth ) {
		szDigits[--iBegin] = '0';
	}
	return appendName( pszName, nWritten, { szDigits + iBegin, static_cast<uint32_t>( sizeof( szDigits ) ) - iBegin } );
}

SIREditorBulkRenameResult makeDestination(
	const SIRVFSPath& directory,
	const SIREditorBrowserEntry& source,
	const SIREditorBulkRenameRule& rule,
	uint32_t iSelection,
	SIRVFSPath& destination
) noexcept
{
	const SIRStringView leaf = leafName( source.Path );
	uint32_t iExtension = leaf.getSize();
	if ( source.Kind == SIREditorBrowserEntryKind::File ) {
		for ( uint32_t i = leaf.getSize(); i > 1; --i ) {
			if ( leaf[i - 1] == '.' ) {
				iExtension = i - 1;
				break;
			}
		}
	}
	char szName[SIR_EDITOR_BULK_RENAME_MAX_NAME_BYTES];
	uint32_t nWritten = 0;
	if ( !appendName( szName, nWritten, rule.Prefix ) || !appendReplacedStem( szName, nWritten, leaf.substr( 0, iExtension ), rule ) ||
		 !appendName( szName, nWritten, rule.Suffix ) || ( rule.bNumber && !appendNumber( szName, nWritten, rule.nStart + iSelection, rule.nWidth ) ) ||
		 !appendName( szName, nWritten, leaf.substr( iExtension ) ) ) {
		return SIREditorBulkRenameResult::InvalidName;
	}
	const SIRStringView name( szName, nWritten );
	if ( name.isEmpty() || name.equals( "." ) || name.equals( ".." ) || directory.tryJoin( name, destination ) != SIRVFSPathResult::VfsPathOk ||
		 !leafName( destination ).equals( name ) ) {
		return SIREditorBulkRenameResult::InvalidName;
	}
	return isResourcePath( destination ) ? SIREditorBulkRenameResult::Ok : SIREditorBulkRenameResult::InvalidPath;
}

bool aliasesName( const SIREditorBulkRenameListing& listing, SIRStringView lhs, SIRStringView rhs ) noexcept
{
	return SIRStringOps::equalsAsciiInsensitive( lhs, rhs ) || ( listing.pfnExtraAlias != nullptr && listing.pfnExtraAlias( listing.pAliasContext, lhs, rhs ) );
}

SIREditorBulkRenameResult planExecutionOrder(
	const SIREditorBulkRenameListing& listing,
	const uint32_t *pSelectedIndices,
	SIREditorBulkRenamePlan& plan
) noexcept
{
	uint32_t waitFor[SIR_EDITOR_BULK_RENAME_MAX_ITEMS]{};
	bool scheduled[SIR_EDITOR_BULK_RENAME_MAX_ITEMS]{};
	uint32_t nChanges = 0;
	for ( uint32_t i = 0; i < plan.nItemCount; ++i ) {
		const SIREditorBulkRenameItem& item = plan.Items[i];
		if ( item.Source.Path == item.Destination ) {
			scheduled[i] = true;
			continue;
		}
		++nChanges;
		waitFor[i] = UINT32_MAX;
		const SIRStringView name = leafName( item.Destination );
		for ( uint32_t j = 0; j < i; ++j ) {
			if ( aliasesName( listing, name, leafName( plan.Items[j].Destination ) ) ) {
				return SIREditorBulkRenameResult::Collision;
			}
		}
		for ( uint32_t j = 0; j < listing.nEntryCount; ++j ) {
			if ( !aliasesName( listing, name, leafName( listing.pEntries[j].Path ) ) ) {
				continue;
			}
			if ( j == pSelectedIndices[i] ) {
				return SIREditorBulkRenameResult::RequiresStaging;
			}
			uint32_t iOccupant = 0;
			while ( iOccupant < plan.nItemCount && pSelectedIndices[iOccupant] != j ) {
				++iOccupant;
			}
			if ( iOccupant == plan.nItemCount || plan.Items[iOccupant].Source.Path == plan.Items[iOccupant].Destination || waitFor[i] != UINT32_MAX ) {
				return SIREditorBulkRenameResult::Collision;
			}
			waitFor[i] = iOccupant;
		}
	}
	// Acyclic chains can move directly once their destinations are free.
	while ( plan.nOperationCount < nChanges ) {
		const uint32_t nBefore = plan.nOperationCount;
		for ( uint32_t i = 0; i < plan.nItemCount; ++i ) {
			if ( !scheduled[i] && ( waitFor[i] == UINT32_MAX || scheduled[waitFor[i]] ) ) {
				plan.ExecutionOrder[plan.nOperationCount++] = i;
				scheduled[i] = true;
			}
		}
		if ( plan.nOperationCount == nBefore ) {
			return SIREditorBulkRenameResult::RequiresStaging;
		}
	}
	return SIREditorBulkRenameResult::Ok;
}
}

SIREditorBulkRenameResult SIREditorBulkRenameModel::preview(
	const SIREditorBulkRenameListing& listing,
	const uint32_t *pSelectedIndices,
	uint32_t nSelectedCount,
	const SIREditorBulkRenameRule& rule
) noexcept
{
	if ( m_bInCallback ) {
		return SIREditorBulkRenameResult::Busy;
	}
	if ( !validStamp( listing.Stamp ) || pSelectedIndices == nullptr || nSelectedCount == 0 || listing.pEntries == nullptr ||
		 nSelectedCount > listing.nEntryCount ) {
		return SIREditorBulkRenameResult::InvalidArgument;
	}
	if ( nSelectedCount > SIR_EDITOR_BULK_RENAME_MAX_ITEMS || listing.nEntryCount > SIR_EDITOR_BROWSER_MAX_ENTRIES || m_Plan.nId == UINT64_MAX ) {
		return SIREditorBulkRenameResult::CapacityExceeded;
	}
	const SIREditorBulkRenameStamp& lastAttempt = m_LastAttempt[listing.Stamp.Tab.Slot];
	if ( ( sameTab( lastAttempt, listing.Stamp ) && listing.Stamp.nListingRevision <= lastAttempt.nListingRevision ) ||
		 ( sameTab( m_Plan.Stamp, listing.Stamp ) && listing.Stamp.nListingRevision < m_Plan.Stamp.nListingRevision ) ) {
		return SIREditorBulkRenameResult::Stale;
	}
	if ( !isResourcePath( listing.Directory ) ) {
		return SIREditorBulkRenameResult::InvalidPath;
	}
	if ( ( rule.Find.isEmpty() && !rule.Replace.isEmpty() ) || !isLeafFragment( rule.Find ) || !isLeafFragment( rule.Replace ) ||
		 !isLeafFragment( rule.Prefix ) || !isLeafFragment( rule.Suffix ) ||
		 ( rule.bNumber && ( rule.nWidth == 0 || rule.nWidth > 10 || rule.nStart > UINT32_MAX - ( nSelectedCount - 1 ) ) ) ) {
		return SIREditorBulkRenameResult::InvalidName;
	}
	for ( uint32_t i = 0; i < listing.nEntryCount; ++i ) {
		const SIRVFSPath& path = listing.pEntries[i].Path;
		SIRVFSPath parent{};
		if ( !isResourcePath( path ) || path.isRoot() || path.getParentPath( parent ) != SIRVFSPathResult::VfsPathOk || parent != listing.Directory ) {
			return SIREditorBulkRenameResult::InvalidPath;
		}
	}
	SIREditorBulkRenamePlan candidate{};
	candidate.nId = m_Plan.nId + 1;
	candidate.Stamp = listing.Stamp;
	candidate.Directory = listing.Directory;
	candidate.nItemCount = nSelectedCount;
	for ( uint32_t i = 0; i < nSelectedCount; ++i ) {
		const uint32_t iSource = pSelectedIndices[i];
		if ( iSource >= listing.nEntryCount ) {
			return SIREditorBulkRenameResult::InvalidArgument;
		}
		for ( uint32_t j = 0; j < i; ++j ) {
			if ( pSelectedIndices[j] == iSource ) {
				return SIREditorBulkRenameResult::InvalidArgument;
			}
		}
		const SIREditorBrowserEntry& source = listing.pEntries[iSource];
		if ( source.bSymlink || ( source.Kind != SIREditorBrowserEntryKind::File && source.Kind != SIREditorBrowserEntryKind::Directory ) ) {
			return SIREditorBulkRenameResult::UnsupportedEntry;
		}
		SIREditorBulkRenameItem& item = candidate.Items[i];
		item.Source = source;
		const SIREditorBulkRenameResult result = makeDestination( listing.Directory, source, rule, i, item.Destination );
		if ( result != SIREditorBulkRenameResult::Ok ) {
			return result;
		}
	}
	m_bInCallback = true;
	const SIREditorBulkRenameResult result = planExecutionOrder( listing, pSelectedIndices, candidate );
	m_bInCallback = false;
	if ( result == SIREditorBulkRenameResult::Ok ) {
		m_Plan = candidate;
		m_bConsumed = false;
	}
	return result;
}

SIREditorBulkRenameResult SIREditorBulkRenameModel::commit(
	uint64_t nPlanId,
	const SIREditorBulkRenameStamp& current,
	const SIREditorBulkRenameProvider& provider,
	SIREditorBulkRenameReceipt& receipt
) noexcept
{
	if ( m_bInCallback ) {
		return SIREditorBulkRenameResult::Busy;
	}
	if ( nPlanId == 0 || !validStamp( current ) ) {
		return SIREditorBulkRenameResult::InvalidArgument;
	}
	if ( nPlanId != m_Plan.nId || !sameTab( current, m_Plan.Stamp ) || current.nListingRevision != m_Plan.Stamp.nListingRevision ) {
		return SIREditorBulkRenameResult::Stale;
	}
	if ( m_bConsumed ) {
		return SIREditorBulkRenameResult::Consumed;
	}
	const bool bHasChanges = m_Plan.nOperationCount != 0;
	if ( bHasChanges && provider.pfnRename == nullptr ) {
		return SIREditorBulkRenameResult::ProviderUnavailable;
	}

	m_bConsumed = true;
	if ( bHasChanges ) {
		m_LastAttempt[current.Tab.Slot] = current;
	}
	receipt.nPlanId = nPlanId;
	receipt.Stamp = current;
	receipt.Result = SIREditorBulkRenameResult::Ok;
	receipt.nItemCount = m_Plan.nItemCount;
	receipt.nAppliedCount = 0;
	for ( uint32_t i = 0; i < receipt.nItemCount; ++i ) {
		SIREditorBulkRenameItemReceipt& record = receipt.Items[i];
		record.Item = m_Plan.Items[i];
		const bool bUnchanged = record.Item.Source.Path == record.Item.Destination;
		record.State = bUnchanged ? SIREditorBulkRenameItemState::Unchanged : SIREditorBulkRenameItemState::NotAttempted;
		record.VfsResult = bUnchanged ? SIRVFSResult::VfsOk : SIRVFSResult::VfsUnsupported;
	}
	m_bInCallback = true;
	for ( uint32_t iOperation = 0; iOperation < m_Plan.nOperationCount; ++iOperation ) {
		const uint32_t i = m_Plan.ExecutionOrder[iOperation];
		SIREditorBulkRenameItemReceipt& record = receipt.Items[i];
		const SIREditorBulkRenameMutationResult result = provider.pfnRename( provider.pContext, m_Plan.Stamp, m_Plan.Items[i] );
		record.VfsResult = result.VfsResult;
		const bool bVfsCommitted = result.VfsResult == SIRVFSResult::VfsOk || result.VfsResult == SIRVFSResult::VfsCommittedNotDurable;
		if ( result.State == SIREditorBulkRenameItemState::Applied && bVfsCommitted ) {
			record.State = result.State;
			++receipt.nAppliedCount;
			continue;
		}
		if ( result.State == SIREditorBulkRenameItemState::Rejected && !bVfsCommitted ) {
			record.State = result.State;
			receipt.Result = receipt.nAppliedCount == 0 ? SIREditorBulkRenameResult::Rejected : SIREditorBulkRenameResult::Partial;
		} else {
			record.State = SIREditorBulkRenameItemState::Uncertain;
			receipt.Result = SIREditorBulkRenameResult::ReconcileRequired;
		}
		break;
	}
	m_bInCallback = false;
	return receipt.Result;
}
