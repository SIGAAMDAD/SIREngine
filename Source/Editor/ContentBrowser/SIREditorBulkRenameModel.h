#ifndef __SIR_EDITOR_BULK_RENAME_MODEL_H__
#define __SIR_EDITOR_BULK_RENAME_MODEL_H__

#include <Editor/ContentBrowser/SIREditorContentBrowserTypes.h>

constexpr uint32_t SIR_EDITOR_BULK_RENAME_MAX_ITEMS = 64;
constexpr uint32_t SIR_EDITOR_BULK_RENAME_MAX_NAME_BYTES = 255;

enum class SIREditorBulkRenameResult : uint8_t
{
	Ok = 0,
	InvalidArgument,
	InvalidPath,
	InvalidName,
	CapacityExceeded,
	UnsupportedEntry,
	Collision,
	RequiresStaging,
	Stale,
	Consumed,
	Busy,
	ProviderUnavailable,
	Rejected,
	Partial,
	ReconcileRequired
};

struct SIREditorBulkRenameStamp
{
	uint64_t nEpoch{};
	SIREditorBrowserTabId Tab{};
	uint64_t nListingRevision{};
};

// Add mount-specific name equivalence to the built-in ASCII case collision
// check. Both arguments are UTF-8 leaf names from the same directory.
using SIREditorBulkRenameExtraAlias = bool ( * )( const void *pContext, SIRStringView lhs, SIRStringView rhs ) noexcept;

struct SIREditorBulkRenameListing
{
	SIREditorBulkRenameStamp Stamp{};
	SIRVFSPath Directory{};
	// Borrowed complete, unfiltered directory listing. Selection uses its indices.
	const SIREditorBrowserEntry *pEntries{};
	uint32_t nEntryCount{};
	const void *pAliasContext{};
	SIREditorBulkRenameExtraAlias pfnExtraAlias{};
};

struct SIREditorBulkRenameRule
{
	// Replace all literal non-overlapping matches in the stem, then form
	// prefix + stem + suffix + optional number + original extension.
	SIRStringView Find{};
	SIRStringView Replace{};
	SIRStringView Prefix{};
	SIRStringView Suffix{};
	bool bNumber{};
	uint32_t nStart{ 1 };
	uint32_t nWidth{ 1 };
};

struct SIREditorBulkRenameItem
{
	SIREditorBrowserEntry Source{};
	SIRVFSPath Destination{};
};

struct SIREditorBulkRenamePlan
{
	uint64_t nId{};
	SIREditorBulkRenameStamp Stamp{};
	SIRVFSPath Directory{};
	uint32_t nItemCount{};
	uint32_t nOperationCount{};
	SIREditorBulkRenameItem Items[SIR_EDITOR_BULK_RENAME_MAX_ITEMS]{};
	uint32_t ExecutionOrder[SIR_EDITOR_BULK_RENAME_MAX_ITEMS]{};
};

enum class SIREditorBulkRenameItemState : uint8_t
{
	NotAttempted = 0,
	Unchanged,
	Applied,
	Rejected,
	Uncertain
};

struct SIREditorBulkRenameMutationResult
{
	SIREditorBulkRenameItemState State{ SIREditorBulkRenameItemState::Uncertain };
	SIRVFSResult VfsResult{ SIRVFSResult::VfsUnsupported };
};

// The authority must revalidate the stamp, write permission, nofollow source
// identity, and atomically refuse replacement at the destination. Uncertain
// means the caller needs a fresh listing before it can decide what changed.
// A replacing VFS rename does not satisfy this contract.
using SIREditorBulkRenameMutation =
	SIREditorBulkRenameMutationResult ( * )( void *pContext, const SIREditorBulkRenameStamp& stamp, const SIREditorBulkRenameItem& item ) noexcept;

struct SIREditorBulkRenameProvider
{
	void *pContext{};
	SIREditorBulkRenameMutation pfnRename{};
};

struct SIREditorBulkRenameItemReceipt
{
	SIREditorBulkRenameItem Item{};
	SIREditorBulkRenameItemState State{};
	SIRVFSResult VfsResult{ SIRVFSResult::VfsUnsupported };
};

struct SIREditorBulkRenameReceipt
{
	uint64_t nPlanId{};
	SIREditorBulkRenameStamp Stamp{};
	SIREditorBulkRenameResult Result{};
	uint32_t nItemCount{};
	uint32_t nAppliedCount{};
	SIREditorBulkRenameItemReceipt Items[SIR_EDITOR_BULK_RENAME_MAX_ITEMS]{};
};

// UI-owner model. It issues each accepted plan at most once and stops at the
// first failed mutation. Caller-owned receipts record the complete outcome.
class SIREditorBulkRenameModel final
{
public:
	SIREditorBulkRenameModel() noexcept = default;
	SIREditorBulkRenameModel( const SIREditorBulkRenameModel& ) = delete;
	SIREditorBulkRenameModel& operator=( const SIREditorBulkRenameModel& ) = delete;

	// Validation errors leave the prior preview intact.
	[[nodiscard]] SIREditorBulkRenameResult preview(
		const SIREditorBulkRenameListing& listing,
		const uint32_t *pSelectedIndices,
		uint32_t nSelectedCount,
		const SIREditorBulkRenameRule& rule
	) noexcept;

	[[nodiscard]] const SIREditorBulkRenamePlan& plan() const noexcept
	{
		return m_Plan;
	}

	// Errors before a mutation is attempted leave the receipt unchanged.
	[[nodiscard]] SIREditorBulkRenameResult commit(
		uint64_t nPlanId,
		const SIREditorBulkRenameStamp& current,
		const SIREditorBulkRenameProvider& provider,
		SIREditorBulkRenameReceipt& receipt
	) noexcept;

private:
	SIREditorBulkRenamePlan m_Plan{};
	SIREditorBulkRenameStamp m_LastAttempt[SIR_EDITOR_BROWSER_MAX_TABS]{};
	bool m_bInCallback{};
	bool m_bConsumed{};
};

#endif
