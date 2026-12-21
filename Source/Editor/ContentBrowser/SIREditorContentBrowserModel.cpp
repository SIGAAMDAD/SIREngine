#include <Editor/ContentBrowser/SIREditorContentBrowserModel.h>

#include <algorithm>
#include <string.h>

static int sirBrowserComparePath( const SIRVFSPath& lhs, const SIRVFSPath& rhs ) noexcept
{
	const SIRStringView a = lhs.getView();
	const SIRStringView b = rhs.getView();
	const uint32_t nCommon = a.size() < b.size() ? a.size() : b.size();
	for ( uint32_t i = 0; i < nCommon; ++i ) {
		char x = a[i], y = b[i];
		if ( x >= 'A' && x <= 'Z' )
			x = static_cast<char>( x + ( 'a' - 'A' ) );
		if ( y >= 'A' && y <= 'Z' )
			y = static_cast<char>( y + ( 'a' - 'A' ) );
		if ( x != y )
			return x < y ? -1 : 1;
	}
	if ( a.size() != b.size() )
		return a.size() < b.size() ? -1 : 1;
	for ( uint32_t i = 0; i < a.size(); ++i )
		if ( a[i] != b[i] )
			return a[i] < b[i] ? -1 : 1;
	return 0;
}

static bool sirBrowserHasFilter( const SIREditorBrowserEntry& entry, const char *pszFilter, uint16_t nLength ) noexcept
{
	if ( nLength == 0 )
		return true;
	const SIRStringView path = entry.Path.getView();
	uint32_t iName = 0;
	for ( uint32_t i = 0; i < path.size(); ++i )
		if ( path[i] == '/' )
			iName = i + 1;
	if ( path.size() - iName < nLength )
		return false;
	for ( uint32_t i = iName; i + nLength <= path.size(); ++i ) {
		uint32_t j = 0;
		for ( ; j < nLength; ++j ) {
			char a = path[i + j], b = pszFilter[j];
			if ( a >= 'A' && a <= 'Z' )
				a = static_cast<char>( a + ( 'a' - 'A' ) );
			if ( b >= 'A' && b <= 'Z' )
				b = static_cast<char>( b + ( 'a' - 'A' ) );
			if ( a != b )
				break;
		}
		if ( j == nLength )
			return true;
	}
	return false;
}

static bool sirBrowserEntryLess( const SIREditorBrowserEntry& lhs, const SIREditorBrowserEntry& rhs, SIREditorBrowserSort sort ) noexcept
{
	switch ( sort ) {
	case SIREditorBrowserSort::NameDescending:
		return sirBrowserComparePath( lhs.Path, rhs.Path ) > 0;
	case SIREditorBrowserSort::TypeAscending:
		if ( lhs.Kind != rhs.Kind )
			return lhs.Kind < rhs.Kind;
		return sirBrowserComparePath( lhs.Path, rhs.Path ) < 0;
	case SIREditorBrowserSort::ModifiedDescending:
		if ( lhs.ModifiedNanoseconds != rhs.ModifiedNanoseconds )
			return lhs.ModifiedNanoseconds > rhs.ModifiedNanoseconds;
		return sirBrowserComparePath( lhs.Path, rhs.Path ) < 0;
	case SIREditorBrowserSort::SizeDescending:
		if ( lhs.SizeBytes != rhs.SizeBytes )
			return lhs.SizeBytes > rhs.SizeBytes;
		return sirBrowserComparePath( lhs.Path, rhs.Path ) < 0;
	default:
		return sirBrowserComparePath( lhs.Path, rhs.Path ) < 0;
	}
}

SIREditorBrowserResult SIREditorContentBrowserModel::initialize(
	uint64_t epoch,
	uint32_t maxTabs,
	uint32_t maxEntries,
	uint32_t maxHistory,
	uint32_t maxPins
) noexcept
{
	if ( m_bInitialized )
		return SIREditorBrowserResult::InvalidArgument;
	if ( epoch == 0 || maxTabs == 0 || maxTabs > SIR_EDITOR_BROWSER_MAX_TABS || maxEntries == 0 || maxEntries > SIR_EDITOR_BROWSER_MAX_ENTRIES ||
		 maxHistory == 0 || maxHistory > SIR_EDITOR_BROWSER_MAX_HISTORY || maxPins > SIR_EDITOR_BROWSER_MAX_PINS )
		return SIREditorBrowserResult::InvalidArgument;
	m_Epoch = epoch;
	m_MaxTabs = maxTabs;
	m_MaxEntries = maxEntries;
	m_MaxHistory = maxHistory;
	m_MaxPins = maxPins;
	for ( uint32_t i = 0; i < maxTabs; ++i )
		if ( !m_Tabs[i].Entries.reserve( maxEntries ) )
			return SIREditorBrowserResult::CapacityExceeded;
	if ( m_Collections.initialize() != SIREditorBrowserCollectionResult::Ok )
		return SIREditorBrowserResult::CapacityExceeded;
	m_bInitialized = true;
	return SIREditorBrowserResult::Ok;
}

SIREditorAssetIndexResult SIREditorContentBrowserModel::initializeAssetIndex( const SIREditorAssetIndexStorage& storage ) noexcept
{
	if ( !m_bInitialized || m_bAssetIndexInitialized ) {
		return SIREditorAssetIndexResult::InvalidArgument;
	}
	const SIREditorAssetIndexResult result = m_AssetIndex.initialize( storage );
	if ( result == SIREditorAssetIndexResult::Ok ) {
		m_bAssetIndexInitialized = true;
	}
	return result;
}

bool SIREditorContentBrowserModel::isResourcePath( const SIRVFSPath& path ) noexcept
{
	return path.isValid() && path.getNamespace().equals( "res" ) && !isProjectPrivatePath( path );
}

SIREditorContentBrowserModel::Tab *SIREditorContentBrowserModel::findTab( SIREditorBrowserTabId id ) noexcept
{
	if ( !m_bInitialized || id.Slot >= m_MaxTabs )
		return nullptr;
	Tab& tab = m_Tabs[id.Slot];
	return tab.bOpen && tab.Generation == id.Generation ? &tab : nullptr;
}

const SIREditorContentBrowserModel::Tab *SIREditorContentBrowserModel::findTab( SIREditorBrowserTabId id ) const noexcept
{
	if ( !m_bInitialized || id.Slot >= m_MaxTabs )
		return nullptr;
	const Tab& tab = m_Tabs[id.Slot];
	return tab.bOpen && tab.Generation == id.Generation ? &tab : nullptr;
}

SIREditorBrowserResult SIREditorContentBrowserModel::createTab( SIREditorBrowserTabId *pTab ) noexcept
{
	if ( !m_bInitialized )
		return SIREditorBrowserResult::NotInitialized;
	if ( pTab == nullptr )
		return SIREditorBrowserResult::InvalidArgument;
	for ( uint32_t i = 0; i < m_MaxTabs; ++i ) {
		Tab& tab = m_Tabs[i];
		if ( tab.bOpen )
			continue;
		++tab.Generation;
		if ( tab.Generation == 0 )
			++tab.Generation;
		tab.bOpen = true;
		tab.Entries.clear();
		tab.HistoryCount = tab.HistoryCursor = 0;
		tab.SelectionCount = 0;
		tab.Current.clear();
		tab.FilterLength = 0;
		tab.Filter[0] = '\0';
		tab.Sort = SIREditorBrowserSort::NameAscending;
		tab.bLocked = false;
		tab.PendingHistoryCursor = 0;
		tab.View = SIREditorBrowserView::Grid;
		tab.SymlinkMetadata = SIREditorBrowserCapability::Unavailable;
		tab.SymlinkTraversal = SIREditorBrowserCapability::Unknown;
		const SIREditorBrowserTabId id{ i, tab.Generation };
		SIRVFSPath root{};
		if ( root.tryAssign( "res://" ) != SIRVFSPathResult::VfsPathOk || queue( tab, id, root, HistoryAction::Push ) != SIREditorBrowserResult::Ok ) {
			tab.bOpen = false;
			return SIREditorBrowserResult::CapacityExceeded;
		}
		m_ActiveTab = id;
		*pTab = id;
		return SIREditorBrowserResult::Ok;
	}
	return SIREditorBrowserResult::CapacityExceeded;
}

uint32_t SIREditorContentBrowserModel::getOpenTabCount() const noexcept
{
	if ( !m_bInitialized )
		return 0;
	uint32_t count = 0;
	for ( uint32_t i = 0; i < m_MaxTabs; ++i )
		if ( m_Tabs[i].bOpen )
			++count;
	return count;
}

SIREditorBrowserResult SIREditorContentBrowserModel::getOpenTabAt( uint32_t iOpenIndex, SIREditorBrowserTabView *pView ) const noexcept
{
	if ( !m_bInitialized )
		return SIREditorBrowserResult::NotInitialized;
	if ( pView == nullptr )
		return SIREditorBrowserResult::InvalidArgument;
	for ( uint32_t i = 0; i < m_MaxTabs; ++i ) {
		const Tab& tab = m_Tabs[i];
		if ( !tab.bOpen )
			continue;
		if ( iOpenIndex != 0 ) {
			--iOpenIndex;
			continue;
		}
		SIREditorBrowserTabView view{};
		view.Id = { i, tab.Generation };
		view.Directory = tab.Current.isValid() ? tab.Current : tab.Pending;
		view.ListingRevision = tab.ListingRevision;
		view.bActive = m_ActiveTab == view.Id;
		view.bListingPending = tab.bHasPending || tab.bRequestQueued;
		view.bHasListing = tab.Current.isValid();
		*pView = view;
		return SIREditorBrowserResult::Ok;
	}
	return SIREditorBrowserResult::NotFound;
}

SIREditorBrowserResult SIREditorContentBrowserModel::closeTab( SIREditorBrowserTabId id ) noexcept
{
	Tab *pTab = findTab( id );
	if ( pTab == nullptr )
		return SIREditorBrowserResult::NotFound;
	if ( getOpenTabCount() == 1 ) {
		SIRVFSPath root{};
		if ( root.tryAssign( "res://" ) != SIRVFSPathResult::VfsPathOk )
			return SIREditorBrowserResult::InvalidArgument;
		pTab->Entries.clear();
		pTab->SelectionCount = 0;
		pTab->HistoryCount = pTab->HistoryCursor = 0;
		pTab->Current.clear();
		pTab->bLocked = false;
		return queue( *pTab, id, root, HistoryAction::Push );
	}
	pTab->bOpen = false;
	pTab->bHasPending = pTab->bRequestQueued = false;
	pTab->Entries.clear();
	pTab->SelectionCount = 0;
	if ( m_ActiveTab == id ) {
		m_ActiveTab = {};
		for ( uint32_t i = 0; i < m_MaxTabs; ++i )
			if ( m_Tabs[i].bOpen ) {
				m_ActiveTab = { i, m_Tabs[i].Generation };
				break;
			}
	}
	return SIREditorBrowserResult::Ok;
}

SIREditorBrowserResult SIREditorContentBrowserModel::activateTab( SIREditorBrowserTabId id ) noexcept
{
	if ( findTab( id ) == nullptr )
		return SIREditorBrowserResult::NotFound;
	m_ActiveTab = id;
	return SIREditorBrowserResult::Ok;
}

SIREditorBrowserResult SIREditorContentBrowserModel::queue( Tab& tab, SIREditorBrowserTabId id, const SIRVFSPath& path, HistoryAction action ) noexcept
{
	if ( !isResourcePath( path ) )
		return path.isValid() && path.getNamespace().equals( "res" ) ? SIREditorBrowserResult::PrivatePath : SIREditorBrowserResult::UnsupportedNamespace;
	if ( m_NextRequest == 0 )
		return SIREditorBrowserResult::CapacityExceeded;
	tab.Pending = path;
	tab.PendingAction = action;
	tab.Request = m_NextRequest++;
	tab.bHasPending = true;
	tab.bRequestQueued = true;
	static_cast<void>( id );
	return SIREditorBrowserResult::Ok;
}

SIREditorBrowserResult SIREditorContentBrowserModel::navigate( SIREditorBrowserTabId id, const SIRVFSPath& path ) noexcept
{
	return navigate( id, path, SIREditorBrowserNavigationOrigin::ExplicitUser );
}

SIREditorBrowserResult SIREditorContentBrowserModel::navigate(
	SIREditorBrowserTabId id,
	const SIRVFSPath& path,
	SIREditorBrowserNavigationOrigin origin
) noexcept
{
	Tab *p = findTab( id );
	if ( p == nullptr )
		return m_bInitialized ? SIREditorBrowserResult::NotFound : SIREditorBrowserResult::NotInitialized;
	if ( !path.isValid() )
		return SIREditorBrowserResult::InvalidArgument;
	if ( origin == SIREditorBrowserNavigationOrigin::ExternalReveal && p->bLocked )
		return SIREditorBrowserResult::Locked;
	if ( origin != SIREditorBrowserNavigationOrigin::ExplicitUser && origin != SIREditorBrowserNavigationOrigin::ExternalReveal )
		return SIREditorBrowserResult::InvalidArgument;
	return queue( *p, id, path, HistoryAction::Push );
}

SIREditorBrowserResult SIREditorContentBrowserModel::setLocked( SIREditorBrowserTabId id, bool bLocked ) noexcept
{
	Tab *p = findTab( id );
	if ( p == nullptr )
		return m_bInitialized ? SIREditorBrowserResult::NotFound : SIREditorBrowserResult::NotInitialized;
	p->bLocked = bLocked;
	return SIREditorBrowserResult::Ok;
}

bool SIREditorContentBrowserModel::isLocked( SIREditorBrowserTabId id ) const noexcept
{
	const Tab *p = findTab( id );
	return p != nullptr && p->bLocked;
}

uint32_t SIREditorContentBrowserModel::getHistoryCount( SIREditorBrowserTabId id ) const noexcept
{
	const Tab *p = findTab( id );
	return p != nullptr ? p->HistoryCount : 0;
}

const SIRVFSPath *SIREditorContentBrowserModel::getHistoryEntry( SIREditorBrowserTabId id, uint32_t iIndex ) const noexcept
{
	const Tab *p = findTab( id );
	return p != nullptr && iIndex < p->HistoryCount ? &p->History[iIndex] : nullptr;
}

SIREditorBrowserResult SIREditorContentBrowserModel::jumpHistory( SIREditorBrowserTabId id, uint32_t iIndex ) noexcept
{
	Tab *p = findTab( id );
	if ( p == nullptr )
		return m_bInitialized ? SIREditorBrowserResult::NotFound : SIREditorBrowserResult::NotInitialized;
	if ( iIndex >= p->HistoryCount )
		return SIREditorBrowserResult::NotFound;
	if ( iIndex == p->HistoryCursor && p->Current == p->History[iIndex] )
		return refresh( id );
	const SIREditorBrowserResult result = queue( *p, id, p->History[iIndex], HistoryAction::Jump );
	if ( result == SIREditorBrowserResult::Ok )
		p->PendingHistoryCursor = iIndex;
	return result;
}

SIREditorBrowserResult SIREditorContentBrowserModel::back( SIREditorBrowserTabId id ) noexcept
{
	Tab *p = findTab( id );
	if ( p == nullptr )
		return SIREditorBrowserResult::NotFound;
	if ( p->HistoryCursor == 0 || p->HistoryCount == 0 )
		return SIREditorBrowserResult::NotFound;
	return queue( *p, id, p->History[p->HistoryCursor - 1], HistoryAction::Back );
}

SIREditorBrowserResult SIREditorContentBrowserModel::forward( SIREditorBrowserTabId id ) noexcept
{
	Tab *p = findTab( id );
	if ( p == nullptr )
		return SIREditorBrowserResult::NotFound;
	if ( p->HistoryCursor + 1 >= p->HistoryCount )
		return SIREditorBrowserResult::NotFound;
	return queue( *p, id, p->History[p->HistoryCursor + 1], HistoryAction::Forward );
}

SIREditorBrowserResult SIREditorContentBrowserModel::up( SIREditorBrowserTabId id ) noexcept
{
	const SIRVFSPath *pCurrent = getCurrentDirectory( id );
	if ( pCurrent == nullptr )
		return SIREditorBrowserResult::NotFound;
	SIRVFSPath parent{};
	if ( pCurrent->getParentPath( parent ) != SIRVFSPathResult::VfsPathOk )
		return SIREditorBrowserResult::NotFound;
	return navigate( id, parent );
}

SIREditorBrowserResult SIREditorContentBrowserModel::refresh( SIREditorBrowserTabId id ) noexcept
{
	Tab *p = findTab( id );
	if ( p == nullptr )
		return SIREditorBrowserResult::NotFound;
	if ( !p->Current.isValid() )
		return SIREditorBrowserResult::NotFound;
	return queue( *p, id, p->Current, HistoryAction::Refresh );
}

SIREditorBrowserResult SIREditorContentBrowserModel::takeScanRequest( SIREditorBrowserScanRequest *pRequest ) noexcept
{
	if ( pRequest == nullptr )
		return SIREditorBrowserResult::InvalidArgument;
	for ( uint32_t i = 0; i < m_MaxTabs; ++i ) {
		Tab& tab = m_Tabs[i];
		if ( !tab.bOpen || !tab.bRequestQueued )
			continue;
		pRequest->Epoch = m_Epoch;
		pRequest->Tab = { i, tab.Generation };
		pRequest->Request = tab.Request;
		pRequest->Directory = tab.Pending;
		tab.bRequestQueued = false;
		return SIREditorBrowserResult::Ok;
	}
	return SIREditorBrowserResult::NotFound;
}

SIREditorBrowserResult SIREditorContentBrowserModel::acceptListing( const SIREditorBrowserListing& listing ) noexcept
{
	Tab *p = findTab( listing.Tab );
	if ( p == nullptr )
		return SIREditorBrowserResult::StaleRequest;
	if ( listing.Epoch != m_Epoch || !p->bHasPending || listing.Request != p->Request || listing.Directory != p->Pending )
		return SIREditorBrowserResult::StaleRequest;
	if ( listing.SymlinkTraversal != SIREditorBrowserCapability::Unknown )
		p->SymlinkTraversal = listing.SymlinkTraversal;
	if ( listing.Result != SIREditorBrowserResult::Ok ) {
		p->bHasPending = false;
		return SIREditorBrowserResult::ListingFailed;
	}
	if ( listing.Entries.size() > m_MaxEntries ) {
		p->bHasPending = false;
		return SIREditorBrowserResult::EntryCapacityExceeded;
	}
	for ( const SIREditorBrowserEntry& entry : listing.Entries ) {
		SIRVFSPath parent{};
		if ( !isResourcePath( entry.Path ) || entry.Path.getParentPath( parent ) != SIRVFSPathResult::VfsPathOk || parent != listing.Directory ) {
			p->bHasPending = false;
			return SIREditorBrowserResult::InvalidArgument;
		}
	}
	if ( m_bAssetIndexInitialized ) {
		const SIREditorAssetIndexResult indexResult =
			m_AssetIndex.reconcileDirectory( listing.Directory, listing.Entries.data(), listing.Entries.size(), true, m_Pins, m_nPinCount );
		if ( indexResult != SIREditorAssetIndexResult::Partial && indexResult != SIREditorAssetIndexResult::Ok ) {
			p->bHasPending = false;
			return indexResult == SIREditorAssetIndexResult::CapacityExceeded ? SIREditorBrowserResult::EntryCapacityExceeded
																			  : SIREditorBrowserResult::InvalidArgument;
		}
	}
	p->Entries.clear();
	for ( const SIREditorBrowserEntry& entry : listing.Entries ) {
		if ( !p->Entries.push_back( entry ) ) {
			p->Entries.clear();
			p->bHasPending = false;
			return SIREditorBrowserResult::CapacityExceeded;
		}
	}
	std::sort( p->Entries.begin(), p->Entries.end(), [p]( const auto& a, const auto& b ) { return sirBrowserEntryLess( a, b, p->Sort ); } );
	switch ( p->PendingAction ) {
	case HistoryAction::Push:
		if ( p->HistoryCount && p->HistoryCursor + 1 < p->HistoryCount )
			p->HistoryCount = p->HistoryCursor + 1;
		if ( p->HistoryCount == m_MaxHistory ) {
			for ( uint32_t i = 1; i < p->HistoryCount; ++i )
				p->History[i - 1] = p->History[i];
			--p->HistoryCount;
		}
		p->History[p->HistoryCount++] = p->Pending;
		p->HistoryCursor = p->HistoryCount - 1;
		break;
	case HistoryAction::Back:
		if ( p->HistoryCursor )
			--p->HistoryCursor;
		break;
	case HistoryAction::Forward:
		if ( p->HistoryCursor + 1 < p->HistoryCount )
			++p->HistoryCursor;
		break;
	case HistoryAction::Jump:
		if ( p->PendingHistoryCursor < p->HistoryCount )
			p->HistoryCursor = p->PendingHistoryCursor;
		break;
	case HistoryAction::Refresh:
		break;
	}
	p->Current = p->Pending;
	p->bHasPending = false;
	p->SymlinkMetadata = listing.SymlinkMetadata;
	p->SymlinkTraversal = listing.SymlinkTraversal;
	++p->ListingRevision;
	uint32_t i = 0;
	while ( i < p->SelectionCount ) {
		bool found = false;
		for ( const auto& entry : p->Entries )
			if ( entry.Path == p->Selection[i] ) {
				found = true;
				break;
			}
		if ( found )
			++i;
		else {
			for ( uint32_t j = i + 1; j < p->SelectionCount; ++j )
				p->Selection[j - 1] = p->Selection[j];
			--p->SelectionCount;
		}
	}
	return SIREditorBrowserResult::Ok;
}

const SIRVFSPath *SIREditorContentBrowserModel::getCurrentDirectory( SIREditorBrowserTabId id ) const noexcept
{
	const Tab *p = findTab( id );
	return p && p->Current.isValid() ? &p->Current : nullptr;
}

const SIREditorBrowserEntry *SIREditorContentBrowserModel::getEntry( SIREditorBrowserTabId id, uint32_t index ) const noexcept
{
	const Tab *p = findTab( id );
	const SIREditorBrowserEntry *pEntry = nullptr;
	return p != nullptr && p->Entries.try_at( index, pEntry ) ? pEntry : nullptr;
}

const SIREditorBrowserEntry *SIREditorContentBrowserModel::getEntries( SIREditorBrowserTabId id, uint32_t *pCount ) const noexcept
{
	if ( pCount != nullptr ) {
		*pCount = 0;
	}
	const Tab *p = findTab( id );
	if ( p == nullptr ) {
		return nullptr;
	}
	if ( pCount != nullptr ) {
		*pCount = p->Entries.size();
	}
	return p->Entries.empty() ? nullptr : p->Entries.begin();
}

uint32_t SIREditorContentBrowserModel::getEntryCount( SIREditorBrowserTabId id ) const noexcept
{
	const Tab *p = findTab( id );
	return p ? p->Entries.size() : 0;
}

uint32_t SIREditorContentBrowserModel::getVisibleEntryCount( SIREditorBrowserTabId id ) const noexcept
{
	const Tab *p = findTab( id );
	if ( !p )
		return 0;
	uint32_t n = 0;
	for ( const auto& entry : p->Entries )
		if ( sirBrowserHasFilter( entry, p->Filter, p->FilterLength ) )
			++n;
	return n;
}

const SIREditorBrowserEntry *SIREditorContentBrowserModel::getVisibleEntry( SIREditorBrowserTabId id, uint32_t visible ) const noexcept
{
	const Tab *p = findTab( id );
	if ( !p )
		return nullptr;
	uint32_t n = 0;
	for ( const auto& entry : p->Entries )
		if ( sirBrowserHasFilter( entry, p->Filter, p->FilterLength ) && n++ == visible )
			return &entry;
	return nullptr;
}

uint64_t SIREditorContentBrowserModel::getListingRevision( SIREditorBrowserTabId id ) const noexcept
{
	const Tab *p = findTab( id );
	return p ? p->ListingRevision : 0;
}

SIREditorBrowserCapability SIREditorContentBrowserModel::getSymlinkCapability( SIREditorBrowserTabId id ) const noexcept
{
	const Tab *p = findTab( id );
	return p ? p->SymlinkMetadata : SIREditorBrowserCapability::Unavailable;
}

SIREditorBrowserCapability SIREditorContentBrowserModel::getSymlinkTraversalCapability( SIREditorBrowserTabId id ) const noexcept
{
	const Tab *p = findTab( id );
	return p ? p->SymlinkTraversal : SIREditorBrowserCapability::Unavailable;
}

SIREditorBrowserResult SIREditorContentBrowserModel::setFilter( SIREditorBrowserTabId id, SIRStringView filter ) noexcept
{
	Tab *p = findTab( id );
	if ( p == nullptr )
		return SIREditorBrowserResult::NotFound;
	if ( filter.size() >= SIR_EDITOR_BROWSER_FILTER_BYTES )
		return SIREditorBrowserResult::InvalidFilter;
	for ( uint32_t i = 0; i < filter.size(); ++i ) {
		if ( filter[i] < 0x20 || filter[i] == '/' || filter[i] == '\\' )
			return SIREditorBrowserResult::InvalidFilter;
	}
	if ( filter.size() )
		memcpy( p->Filter, filter.data(), filter.size() );
	p->Filter[filter.size()] = '\0';
	p->FilterLength = static_cast<uint16_t>( filter.size() );
	return SIREditorBrowserResult::Ok;
}

SIREditorBrowserResult SIREditorContentBrowserModel::setSort( SIREditorBrowserTabId id, SIREditorBrowserSort sort ) noexcept
{
	Tab *p = findTab( id );
	if ( p == nullptr )
		return SIREditorBrowserResult::NotFound;
	if ( sort > SIREditorBrowserSort::SizeDescending )
		return SIREditorBrowserResult::InvalidArgument;
	p->Sort = sort;
	std::sort( p->Entries.begin(), p->Entries.end(), [p]( const auto& a, const auto& b ) { return sirBrowserEntryLess( a, b, p->Sort ); } );
	return SIREditorBrowserResult::Ok;
}

SIREditorBrowserResult SIREditorContentBrowserModel::setView( SIREditorBrowserTabId id, SIREditorBrowserView view ) noexcept
{
	Tab *p = findTab( id );
	if ( p == nullptr )
		return SIREditorBrowserResult::NotFound;
	if ( view > SIREditorBrowserView::List )
		return SIREditorBrowserResult::InvalidArgument;
	p->View = view;
	return SIREditorBrowserResult::Ok;
}

SIREditorBrowserResult SIREditorContentBrowserModel::select( SIREditorBrowserTabId id, const SIRVFSPath& path, bool selected ) noexcept
{
	Tab *p = findTab( id );
	if ( p == nullptr )
		return SIREditorBrowserResult::NotFound;
	if ( !isResourcePath( path ) )
		return path.isValid() && path.getNamespace().equals( "res" ) ? SIREditorBrowserResult::PrivatePath : SIREditorBrowserResult::UnsupportedNamespace;
	uint32_t i = 0;
	while ( i < p->SelectionCount && p->Selection[i] != path )
		++i;
	if ( selected ) {
		if ( i < p->SelectionCount )
			return SIREditorBrowserResult::Ok;
		bool bListed = false;
		for ( const SIREditorBrowserEntry& entry : p->Entries )
			if ( entry.Path == path ) {
				bListed = true;
				break;
			}
		if ( !bListed )
			return SIREditorBrowserResult::NotFound;
		if ( p->SelectionCount == 64 )
			return SIREditorBrowserResult::CapacityExceeded;
		p->Selection[p->SelectionCount++] = path;
	} else if ( i < p->SelectionCount ) {
		for ( uint32_t j = i + 1; j < p->SelectionCount; ++j )
			p->Selection[j - 1] = p->Selection[j];
		--p->SelectionCount;
	}
	return SIREditorBrowserResult::Ok;
}

bool SIREditorContentBrowserModel::isSelected( SIREditorBrowserTabId id, const SIRVFSPath& path ) const noexcept
{
	const Tab *p = findTab( id );
	if ( p )
		for ( uint32_t i = 0; i < p->SelectionCount; ++i )
			if ( p->Selection[i] == path )
				return true;
	return false;
}

SIREditorBrowserResult SIREditorContentBrowserModel::pin( const SIRVFSPath& path ) noexcept
{
	if ( !m_bInitialized )
		return SIREditorBrowserResult::NotInitialized;
	if ( !isResourcePath( path ) )
		return path.getNamespace().equals( "res" ) ? SIREditorBrowserResult::PrivatePath : SIREditorBrowserResult::UnsupportedNamespace;
	for ( uint32_t i = 0; i < m_nPinCount; ++i )
		if ( m_Pins[i] == path )
			return SIREditorBrowserResult::Ok;
	if ( m_nPinCount == m_MaxPins )
		return SIREditorBrowserResult::CapacityExceeded;
	if ( m_bAssetIndexInitialized && m_AssetIndex.find( path ) != nullptr ) {
		const SIREditorAssetIndexResult ePin = m_AssetIndex.setPinned( path, true, m_AssetIndex.view().nRevision );
		if ( ePin != SIREditorAssetIndexResult::Ok ) {
			return ePin == SIREditorAssetIndexResult::CapacityExceeded ? SIREditorBrowserResult::CapacityExceeded : SIREditorBrowserResult::StaleRequest;
		}
	}
	m_Pins[m_nPinCount++] = path;
	return SIREditorBrowserResult::Ok;
}

SIREditorBrowserResult SIREditorContentBrowserModel::unpin( uint32_t index ) noexcept
{
	if ( index >= m_nPinCount )
		return SIREditorBrowserResult::NotFound;
	if ( m_bAssetIndexInitialized && m_AssetIndex.find( m_Pins[index] ) != nullptr ) {
		const SIREditorAssetIndexResult ePin = m_AssetIndex.setPinned( m_Pins[index], false, m_AssetIndex.view().nRevision );
		if ( ePin != SIREditorAssetIndexResult::Ok ) {
			return ePin == SIREditorAssetIndexResult::CapacityExceeded ? SIREditorBrowserResult::CapacityExceeded : SIREditorBrowserResult::StaleRequest;
		}
	}
	for ( uint32_t i = index + 1; i < m_nPinCount; ++i )
		m_Pins[i - 1] = m_Pins[i];
	--m_nPinCount;
	return SIREditorBrowserResult::Ok;
}

SIREditorBrowserResult SIREditorContentBrowserModel::movePin( uint32_t from, uint32_t to ) noexcept
{
	if ( from >= m_nPinCount || to >= m_nPinCount )
		return SIREditorBrowserResult::NotFound;
	if ( from < to )
		for ( uint32_t i = from; i < to; ++i )
			std::swap( m_Pins[i], m_Pins[i + 1] );
	else
		for ( uint32_t i = from; i > to; --i )
			std::swap( m_Pins[i], m_Pins[i - 1] );
	return SIREditorBrowserResult::Ok;
}

const SIRVFSPath *SIREditorContentBrowserModel::getPin( uint32_t index ) const noexcept
{
	return index < m_nPinCount ? &m_Pins[index] : nullptr;
}

SIREditorBrowserResult SIREditorContentBrowserModel::validateMutation( const SIREditorBrowserMutationRequest& request ) const noexcept
{
	if ( !m_bInitialized )
		return SIREditorBrowserResult::NotInitialized;
	if ( request.Epoch != m_Epoch )
		return SIREditorBrowserResult::StaleRequest;
	if ( request.Kind != SIREditorBrowserMutationKind::CreateDirectory && request.Kind != SIREditorBrowserMutationKind::Rename &&
		 request.Kind != SIREditorBrowserMutationKind::Delete )
		return SIREditorBrowserResult::InvalidArgument;
	const Tab *pTab = findTab( request.Tab );
	if ( pTab == nullptr || pTab->ListingRevision != request.ExpectedListingRevision )
		return SIREditorBrowserResult::StaleRequest;
	if ( !isResourcePath( request.Source ) )
		return request.Source.getNamespace().equals( "res" ) ? SIREditorBrowserResult::PrivatePath : SIREditorBrowserResult::UnsupportedNamespace;
	SIRVFSPath sourceParent{};
	if ( request.Source.getParentPath( sourceParent ) != SIRVFSPathResult::VfsPathOk || sourceParent != pTab->Current )
		return SIREditorBrowserResult::StaleRequest;
	if ( request.Kind == SIREditorBrowserMutationKind::Rename && ( !isResourcePath( request.Destination ) || request.Destination == request.Source ) )
		return SIREditorBrowserResult::InvalidArgument;
	if ( request.Kind == SIREditorBrowserMutationKind::Rename ) {
		SIRVFSPath destinationParent{};
		if ( request.Destination.getParentPath( destinationParent ) != SIRVFSPathResult::VfsPathOk || destinationParent != pTab->Current )
			return SIREditorBrowserResult::InvalidArgument;
		for ( const auto& entry : pTab->Entries )
			if ( entry.Path == request.Destination )
				return SIREditorBrowserResult::InvalidArgument;
	}
	if ( request.Kind == SIREditorBrowserMutationKind::CreateDirectory ) {
		for ( const auto& entry : pTab->Entries )
			if ( entry.Path == request.Source )
				return SIREditorBrowserResult::InvalidArgument;
	}
	if ( request.Kind == SIREditorBrowserMutationKind::Delete || request.Kind == SIREditorBrowserMutationKind::Rename ) {
		if ( pTab->SymlinkMetadata == SIREditorBrowserCapability::Unavailable )
			return SIREditorBrowserResult::SymlinkMetadataUnavailable;
		bool found = false;
		for ( const auto& entry : pTab->Entries )
			if ( entry.Path == request.Source && !entry.bSymlink )
				found = true;
		if ( !found )
			return SIREditorBrowserResult::StaleRequest;
	}
	return SIREditorBrowserResult::Ok;
}
