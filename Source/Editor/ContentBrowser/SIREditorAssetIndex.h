#ifndef __SIR_EDITOR_ASSET_INDEX_H__
#define __SIR_EDITOR_ASSET_INDEX_H__

#include <Editor/ContentBrowser/SIREditorContentBrowserTypes.h>
#include <Editor/Services/SIREditorServiceTypes.h>

constexpr uint32_t SIR_EDITOR_ASSET_INDEX_MAX_ENTRIES = 65536;

enum class SIREditorAssetIndexResult : uint8_t
{
	Ok = 0,
	Partial,
	InvalidArgument,
	NotInitialized,
	CapacityExceeded,
	InvalidPath,
	StaleRevision,
	ProviderUnavailable,
	InvalidQuery
};

enum class SIREditorAssetImportState : uint8_t
{
	Unknown = 0,
	Pending,
	Failed,
	Stale,
	Ready
};
enum class SIREditorAssetReferenceState : uint8_t
{
	Unknown = 0,
	HasReferences,
	NoKnownReferences,
	Unused
};
enum class SIREditorAssetIndexProviderState : uint8_t
{
	Unavailable = 0,
	Partial,
	Complete
};

struct SIREditorAssetIndexRecord
{
	SIRVFSPath Path{};
	SIREditorBrowserEntryKind Kind{ SIREditorBrowserEntryKind::Unknown };
	uint64_t SizeBytes{};
	uint64_t ModifiedNanoseconds{};
	uint64_t ContentRevision{};
	uint64_t ImportRevision{};
	uint32_t Width{};
	uint32_t Height{};
	char szType[32]{};
	char szTag[128]{};
	SIREditorAssetImportState Import{ SIREditorAssetImportState::Unknown };
	SIREditorAssetReferenceState References{ SIREditorAssetReferenceState::Unknown };
	bool bSizeKnown{};
	bool bModifiedKnown{};
	bool bDimensionsKnown{};
	bool bImportKnown{};
	bool bTagKnown{};
	bool bPinned{};
	bool bPinnedKnown{};
};

struct SIREditorAssetIndexStorage
{
	SIREditorAssetIndexRecord *pRecords{};
	SIREditorAssetIndexRecord *pScratch{};
	uint32_t nCapacity{};
};

struct SIREditorAssetIndexView
{
	const SIREditorAssetIndexRecord *pRecords{};
	uint32_t nCount{};
	uint64_t nRevision{};
	SIREditorAssetIndexProviderState eIndexState;
};

class SIREditorAssetIndex final
{
public:
	[[nodiscard]] SIREditorAssetIndexResult initialize( const SIREditorAssetIndexStorage& storage ) noexcept;
	void shutdown() noexcept;
	[[nodiscard]] SIREditorAssetIndexResult replaceSnapshot(
		const SIREditorAssetIndexRecord *pRecords,
		uint32_t nCount,
		uint64_t nSourceRevision,
		bool bComplete
	) noexcept;
	[[nodiscard]] SIREditorAssetIndexResult reconcileDirectory(
		const SIRVFSPath& directory,
		const SIREditorBrowserEntry *pEntries,
		uint32_t nEntryCount,
		bool bDirectoryComplete,
		const SIRVFSPath *pPins = nullptr,
		uint32_t nPinCount = 0
	) noexcept;
	[[nodiscard]] SIREditorAssetIndexResult setPinned( const SIRVFSPath& path, bool bPinned, uint64_t nExpectedIndexRevision ) noexcept;
	[[nodiscard]] SIREditorAssetIndexResult upsert( const SIREditorAssetIndexRecord& record, uint64_t nExpectedIndexRevision ) noexcept;
	[[nodiscard]] SIREditorAssetIndexResult remove( const SIRVFSPath& path, uint64_t nExpectedIndexRevision ) noexcept;
	[[nodiscard]] const SIREditorAssetIndexRecord *find( const SIRVFSPath& path ) const noexcept;

	[[nodiscard]] const SIREditorAssetIndexView& view() const noexcept
	{
		return m_View;
	}

	[[nodiscard]] SIREditorAssetIndexResult query(
		const SIREditorSearchQuery& query,
		SIREditorAssetIndexRecord *pOutput,
		uint32_t nCapacity,
		uint32_t *pCount
	) const noexcept;

private:
	[[nodiscard]] static bool validRecord( const SIREditorAssetIndexRecord& record ) noexcept;
	[[nodiscard]] int32_t findIn( const SIREditorAssetIndexRecord *pRecords, uint32_t nCount, const SIRVFSPath& path ) const noexcept;
	SIREditorAssetIndexStorage m_Storage{};
	SIREditorAssetIndexView m_View{};
	uint64_t m_nSourceRevision{};
	bool m_bInitialized{};
};

#endif
