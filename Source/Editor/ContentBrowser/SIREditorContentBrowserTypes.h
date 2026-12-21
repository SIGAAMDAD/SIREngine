#ifndef __SIR_EDITOR_CONTENT_BROWSER_TYPES_H__
#define __SIR_EDITOR_CONTENT_BROWSER_TYPES_H__

#include <Core/Containers/Detail/SIRSequenceOps.h>
#include <Core/Containers/Detail/SIRLifetimeOps.h>
#include <Core/Containers/Sequences/SIRVector.h>
#include <Core/VFS/SIRVirtualFileSystem.h>

constexpr uint32_t SIR_EDITOR_BROWSER_MAX_TABS = 8;
constexpr uint32_t SIR_EDITOR_BROWSER_MAX_PINS = 64;
constexpr uint32_t SIR_EDITOR_BROWSER_MAX_HISTORY = 64;
constexpr uint32_t SIR_EDITOR_BROWSER_MAX_ENTRIES = 8192;
constexpr uint32_t SIR_EDITOR_BROWSER_FILTER_BYTES = 256;

enum class SIREditorBrowserResult : uint8_t
{
	Ok = 0,
	InvalidArgument,
	NotInitialized,
	CapacityExceeded,
	UnsupportedNamespace,
	PrivatePath,
	StaleRequest,
	ListingFailed,
	EntryCapacityExceeded,
	UnsupportedMutation,
	SymlinkMetadataUnavailable,
	ThumbnailProviderUnavailable,
	NotFound,
	InvalidFilter,
	Locked
};

enum class SIREditorBrowserEntryKind : uint8_t
{
	File,
	Directory,
	Symlink,
	Unknown
};
enum class SIREditorBrowserSort : uint8_t
{
	NameAscending,
	NameDescending,
	TypeAscending,
	ModifiedDescending,
	SizeDescending
};
enum class SIREditorBrowserView : uint8_t
{
	Grid,
	List
};
enum class SIREditorBrowserCapability : uint8_t
{
	Available,
	Unavailable,
	Unknown
};
enum class SIREditorBrowserNavigationOrigin : uint8_t
{
	ExplicitUser,
	ExternalReveal
};
enum class SIREditorBrowserMutationKind : uint8_t
{
	CreateDirectory,
	Rename,
	Delete
};

struct SIREditorBrowserTabId
{
	uint32_t Slot{ UINT32_MAX };
	uint32_t Generation{};

	bool operator==( const SIREditorBrowserTabId& r ) const noexcept
	{
		return Slot == r.Slot && Generation == r.Generation;
	}

	bool operator!=( const SIREditorBrowserTabId& r ) const noexcept
	{
		return !( *this == r );
	}
};

// Caller-owned, read-only projection used by tab bars; it never retains model storage.
struct SIREditorBrowserTabView
{
	SIREditorBrowserTabId Id{};
	SIRVFSPath Directory{};
	uint64_t ListingRevision{};
	bool bActive{};
	bool bListingPending{};
	bool bHasListing{};
};

struct SIREditorBrowserEntry
{
	SIRVFSPath Path{};
	SIREditorBrowserEntryKind Kind{ SIREditorBrowserEntryKind::Unknown };
	bool bSymlink{};
	uint64_t SizeBytes{};
	uint64_t ModifiedNanoseconds{};
	uint64_t ContentRevision{};
};

struct SIREditorBrowserScanRequest
{
	uint64_t Epoch{};
	uint64_t Request{};
	SIREditorBrowserTabId Tab{};
	SIRVFSPath Directory{};
};

struct SIREditorBrowserListing
{
	uint64_t Epoch{};
	uint64_t Request{};
	SIREditorBrowserTabId Tab{};
	SIRVFSPath Directory{};
	SIREditorBrowserResult Result{ SIREditorBrowserResult::InvalidArgument };
	SIREditorBrowserCapability SymlinkMetadata{ SIREditorBrowserCapability::Unavailable };
	SIREditorBrowserCapability SymlinkTraversal{ SIREditorBrowserCapability::Unknown };
	uint32_t EntryCapacity{};
	SIRVector<SIREditorBrowserEntry> Entries{};

	explicit SIREditorBrowserListing( uint32_t nCapacity = 0 ) noexcept
		: EntryCapacity( nCapacity )
	{
		if ( nCapacity <= SIR_EDITOR_BROWSER_MAX_ENTRIES ) {
			static_cast<void>( Entries.reserve( nCapacity ) );
		}
	}

	SIREditorBrowserListing( SIREditorBrowserListing&& ) noexcept = default;
	SIREditorBrowserListing& operator=( SIREditorBrowserListing&& ) noexcept = default;
	SIREditorBrowserListing( const SIREditorBrowserListing& ) = delete;
	SIREditorBrowserListing& operator=( const SIREditorBrowserListing& ) = delete;
};

struct SIREditorBrowserMutationRequest
{
	uint64_t Epoch{};
	uint64_t ExpectedListingRevision{};
	uint64_t Request{};
	SIREditorBrowserTabId Tab{};
	SIREditorBrowserMutationKind Kind{ SIREditorBrowserMutationKind::Delete };
	SIRVFSPath Source{};
	SIRVFSPath Destination{};
};

struct SIREditorBrowserMutationReceipt
{
	uint64_t Epoch{};
	uint64_t Request{};
	SIREditorBrowserResult Result{ SIREditorBrowserResult::InvalidArgument };
};

#endif
