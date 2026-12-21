#ifndef __SIR_EDITOR_CONTENT_BROWSER_MODEL_H__
#define __SIR_EDITOR_CONTENT_BROWSER_MODEL_H__

#include <Editor/ContentBrowser/SIREditorContentBrowserTypes.h>
#include <Editor/ContentBrowser/SIREditorBrowserCollections.h>
#include <Editor/ContentBrowser/SIREditorAssetIndex.h>

class SIREditorContentBrowserModel final
{
public:
	SIREditorContentBrowserModel() noexcept = default;
	[[nodiscard]] SIREditorBrowserResult initialize(
		uint64_t nEpoch,
		uint32_t nMaxTabs,
		uint32_t nMaxEntries,
		uint32_t nMaxHistory = SIR_EDITOR_BROWSER_MAX_HISTORY,
		uint32_t nMaxPins = SIR_EDITOR_BROWSER_MAX_PINS
	) noexcept;
	[[nodiscard]] SIREditorBrowserResult createTab( SIREditorBrowserTabId *pTab ) noexcept;
	[[nodiscard]] SIREditorBrowserResult closeTab( SIREditorBrowserTabId tab ) noexcept;
	[[nodiscard]] SIREditorBrowserResult activateTab( SIREditorBrowserTabId tab ) noexcept;

	[[nodiscard]] SIREditorBrowserTabId getActiveTab() const noexcept
	{
		return m_ActiveTab;
	}

	[[nodiscard]] uint64_t getProjectEpoch() const noexcept
	{
		return m_bInitialized ? m_Epoch : 0;
	}

	[[nodiscard]] uint32_t getOpenTabCount() const noexcept;

	[[nodiscard]] uint32_t getTabCapacity() const noexcept
	{
		return m_bInitialized ? m_MaxTabs : 0;
	}

	[[nodiscard]] SIREditorBrowserResult getOpenTabAt( uint32_t iOpenIndex, SIREditorBrowserTabView *pView ) const noexcept;

	[[nodiscard]] SIREditorBrowserCollections& getCollections() noexcept
	{
		return m_Collections;
	}

	[[nodiscard]] const SIREditorBrowserCollections& getCollections() const noexcept
	{
		return m_Collections;
	}

	[[nodiscard]] SIREditorAssetIndexResult initializeAssetIndex( const SIREditorAssetIndexStorage& storage ) noexcept;

	[[nodiscard]] SIREditorAssetIndex *getAssetIndex() noexcept
	{
		return m_bAssetIndexInitialized ? &m_AssetIndex : nullptr;
	}

	[[nodiscard]] const SIREditorAssetIndex *getAssetIndex() const noexcept
	{
		return m_bAssetIndexInitialized ? &m_AssetIndex : nullptr;
	}

	[[nodiscard]] SIREditorBrowserResult navigate( SIREditorBrowserTabId tab, const SIRVFSPath& path ) noexcept;
	[[nodiscard]] SIREditorBrowserResult navigate( SIREditorBrowserTabId tab, const SIRVFSPath& path, SIREditorBrowserNavigationOrigin origin ) noexcept;
	[[nodiscard]] SIREditorBrowserResult setLocked( SIREditorBrowserTabId tab, bool bLocked ) noexcept;
	[[nodiscard]] bool isLocked( SIREditorBrowserTabId tab ) const noexcept;
	[[nodiscard]] uint32_t getHistoryCount( SIREditorBrowserTabId tab ) const noexcept;
	[[nodiscard]] const SIRVFSPath *getHistoryEntry( SIREditorBrowserTabId tab, uint32_t iIndex ) const noexcept;
	[[nodiscard]] SIREditorBrowserResult jumpHistory( SIREditorBrowserTabId tab, uint32_t iIndex ) noexcept;
	[[nodiscard]] SIREditorBrowserResult back( SIREditorBrowserTabId tab ) noexcept;
	[[nodiscard]] SIREditorBrowserResult forward( SIREditorBrowserTabId tab ) noexcept;
	[[nodiscard]] SIREditorBrowserResult up( SIREditorBrowserTabId tab ) noexcept;
	[[nodiscard]] SIREditorBrowserResult refresh( SIREditorBrowserTabId tab ) noexcept;
	[[nodiscard]] SIREditorBrowserResult takeScanRequest( SIREditorBrowserScanRequest *pRequest ) noexcept;
	[[nodiscard]] SIREditorBrowserResult acceptListing( const SIREditorBrowserListing& listing ) noexcept;
	[[nodiscard]] const SIRVFSPath *getCurrentDirectory( SIREditorBrowserTabId tab ) const noexcept;
	[[nodiscard]] const SIREditorBrowserEntry *getEntry( SIREditorBrowserTabId tab, uint32_t iIndex ) const noexcept;
	// Borrowed until the next browser mutation; intended for synchronous preview models.
	[[nodiscard]] const SIREditorBrowserEntry *getEntries( SIREditorBrowserTabId tab, uint32_t *pCount ) const noexcept;
	[[nodiscard]] uint32_t getEntryCount( SIREditorBrowserTabId tab ) const noexcept;
	[[nodiscard]] const SIREditorBrowserEntry *getVisibleEntry( SIREditorBrowserTabId tab, uint32_t iVisibleIndex ) const noexcept;
	[[nodiscard]] uint32_t getVisibleEntryCount( SIREditorBrowserTabId tab ) const noexcept;
	[[nodiscard]] uint64_t getListingRevision( SIREditorBrowserTabId tab ) const noexcept;
	[[nodiscard]] SIREditorBrowserCapability getSymlinkCapability( SIREditorBrowserTabId tab ) const noexcept;
	[[nodiscard]] SIREditorBrowserCapability getSymlinkTraversalCapability( SIREditorBrowserTabId tab ) const noexcept;

	[[nodiscard]] SIREditorBrowserCapability getThumbnailCapability() const noexcept
	{
		return SIREditorBrowserCapability::Unavailable;
	}

	[[nodiscard]] SIREditorBrowserResult setFilter( SIREditorBrowserTabId tab, SIRStringView filter ) noexcept;
	[[nodiscard]] SIREditorBrowserResult setSort( SIREditorBrowserTabId tab, SIREditorBrowserSort sort ) noexcept;
	[[nodiscard]] SIREditorBrowserResult setView( SIREditorBrowserTabId tab, SIREditorBrowserView view ) noexcept;
	[[nodiscard]] SIREditorBrowserResult select( SIREditorBrowserTabId tab, const SIRVFSPath& path, bool bSelected ) noexcept;
	[[nodiscard]] bool isSelected( SIREditorBrowserTabId tab, const SIRVFSPath& path ) const noexcept;
	[[nodiscard]] SIREditorBrowserResult pin( const SIRVFSPath& path ) noexcept;
	[[nodiscard]] SIREditorBrowserResult unpin( uint32_t iIndex ) noexcept;
	[[nodiscard]] SIREditorBrowserResult movePin( uint32_t iFrom, uint32_t iTo ) noexcept;

	[[nodiscard]] uint32_t getPinCount() const noexcept
	{
		return m_nPinCount;
	}

	[[nodiscard]] const SIRVFSPath *getPin( uint32_t iIndex ) const noexcept;
	[[nodiscard]] SIREditorBrowserResult validateMutation( const SIREditorBrowserMutationRequest& request ) const noexcept;

private:
	enum class HistoryAction : uint8_t
	{
		Push,
		Back,
		Forward,
		Jump,
		Refresh
	};

	struct Tab
	{
		bool bOpen{};
		uint32_t Generation{};
		uint64_t Request{};
		uint64_t ListingRevision{};
		SIRVFSPath Current{};
		SIRVFSPath Pending{};
		SIRVFSPath History[SIR_EDITOR_BROWSER_MAX_HISTORY]{};
		uint32_t HistoryCount{};
		uint32_t HistoryCursor{};
		uint32_t PendingHistoryCursor{};
		HistoryAction PendingAction{ HistoryAction::Push };
		bool bHasPending{};
		bool bRequestQueued{};
		bool bLocked{};
		SIRVector<SIREditorBrowserEntry> Entries{};
		SIRVFSPath Selection[64]{};
		uint32_t SelectionCount{};
		char Filter[SIR_EDITOR_BROWSER_FILTER_BYTES]{};
		uint16_t FilterLength{};
		SIREditorBrowserSort Sort{ SIREditorBrowserSort::NameAscending };
		SIREditorBrowserView View{ SIREditorBrowserView::Grid };
		SIREditorBrowserCapability SymlinkMetadata{ SIREditorBrowserCapability::Unavailable };
		SIREditorBrowserCapability SymlinkTraversal{ SIREditorBrowserCapability::Unknown };
	};

	[[nodiscard]] Tab *findTab( SIREditorBrowserTabId tab ) noexcept;
	[[nodiscard]] const Tab *findTab( SIREditorBrowserTabId tab ) const noexcept;
	[[nodiscard]] SIREditorBrowserResult queue( Tab& tab, SIREditorBrowserTabId id, const SIRVFSPath& path, HistoryAction action ) noexcept;
	[[nodiscard]] static bool isResourcePath( const SIRVFSPath& path ) noexcept;

	Tab m_Tabs[SIR_EDITOR_BROWSER_MAX_TABS]{};
	SIRVFSPath m_Pins[SIR_EDITOR_BROWSER_MAX_PINS]{};
	SIREditorBrowserCollections m_Collections{};
	SIREditorAssetIndex m_AssetIndex{};
	uint64_t m_Epoch{};
	uint64_t m_NextRequest{ 1 };
	uint32_t m_MaxTabs{};
	uint32_t m_MaxEntries{};
	uint32_t m_MaxHistory{};
	uint32_t m_MaxPins{};
	uint32_t m_nPinCount{};
	SIREditorBrowserTabId m_ActiveTab{};
	bool m_bInitialized{};
	bool m_bAssetIndexInitialized{};
};

#endif
