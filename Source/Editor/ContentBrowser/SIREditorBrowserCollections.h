#ifndef __SIR_EDITOR_BROWSER_COLLECTIONS_H__
#define __SIR_EDITOR_BROWSER_COLLECTIONS_H__

#include <Core/SIRPCH.h>
#include <Core/VFS/SIRVFSPath.h>
#include <Editor/Services/SIREditorSearchService.h>

constexpr uint32_t SIR_EDITOR_BROWSER_MAX_COLLECTIONS = 64;
constexpr uint32_t SIR_EDITOR_BROWSER_MAX_COLLECTION_PATHS = 128;
constexpr uint32_t SIR_EDITOR_BROWSER_COLLECTION_NAME_BYTES = 64;
constexpr uint32_t SIR_EDITOR_BROWSER_COLLECTION_QUERY_BYTES = 512;

struct SIREditorBrowserCollectionId
{
	uint64_t Value{};

	bool isValid( void ) const noexcept
	{
		return Value != 0;
	}

	bool operator==( const SIREditorBrowserCollectionId& other ) const noexcept
	{
		return Value == other.Value;
	}

	bool operator!=( const SIREditorBrowserCollectionId& other ) const noexcept
	{
		return !( *this == other );
	}
};

enum class SIREditorBrowserCollectionKind : uint8_t
{
	Manual,
	Smart
};
enum class SIREditorBrowserCollectionProviderState : uint8_t
{
	Unavailable,
	Partial,
	Complete
};
enum class SIREditorBrowserCollectionResult : uint8_t
{
	Ok,
	Partial,
	InvalidArgument,
	NotInitialized,
	CapacityExceeded,
	Duplicate,
	NotFound,
	Unsupported,
	InvalidName,
	InvalidPath,
	InvalidQuery,
	ProviderUnavailable
};

struct SIREditorBrowserCollectionDesc
{
	uint64_t StableId{};
	SIRStringView Name{};
	SIREditorBrowserCollectionKind Kind{ SIREditorBrowserCollectionKind::Manual };
	const char *pszQuery{};
};

struct SIREditorBrowserCollectionQueryResult
{
	SIREditorBrowserCollectionId Id{};
	SIRVFSPath Path{};
};

struct SIREditorBrowserCollectionIndexView
{
	SIREditorBrowserCollectionProviderState State{ SIREditorBrowserCollectionProviderState::Unavailable };
	uint64_t Revision{};
	const SIRVFSPath *pAssetPaths{};
	uint32_t AssetCount{};
	uint32_t AssetCapacity{};
	const SIREditorBrowserCollectionQueryResult *pSmartResults{};
	uint32_t SmartResultCount{};
	uint32_t SmartResultCapacity{};
};

struct SIREditorBrowserCollectionItem
{
	SIRVFSPath Path{};
	bool bMissing{};
	bool bMissingKnown{};
};

struct SIREditorBrowserCollectionInfo
{
	SIREditorBrowserCollectionId Id{};
	char Name[SIR_EDITOR_BROWSER_COLLECTION_NAME_BYTES]{};
	char Query[SIR_EDITOR_BROWSER_COLLECTION_QUERY_BYTES]{};
	SIREditorBrowserCollectionKind Kind{ SIREditorBrowserCollectionKind::Manual };
	uint32_t PathCount{};
};

class SIREditorBrowserCollections final
{
public:
	SIREditorBrowserCollections( void ) noexcept;
	[[nodiscard]] SIREditorBrowserCollectionResult initialize(
		uint32_t nCollectionCapacity = SIR_EDITOR_BROWSER_MAX_COLLECTIONS,
		uint32_t nPathCapacity = SIR_EDITOR_BROWSER_MAX_COLLECTION_PATHS
	) noexcept;

	[[nodiscard]] bool isInitialized( void ) const noexcept
	{
		return m_bInitialized;
	}

	void shutdown( void ) noexcept;
	[[nodiscard]] SIREditorBrowserCollectionResult create(
		const SIREditorBrowserCollectionDesc& desc,
		const SIREditorSearchService *pSearch,
		SIREditorBrowserCollectionId *pOutId
	) noexcept;
	[[nodiscard]] SIREditorBrowserCollectionResult add( SIREditorBrowserCollectionId id, const SIRVFSPath& path ) noexcept;
	[[nodiscard]] SIREditorBrowserCollectionResult remove( SIREditorBrowserCollectionId id, const SIRVFSPath& path ) noexcept;
	[[nodiscard]] SIREditorBrowserCollectionResult setQuery(
		SIREditorBrowserCollectionId id,
		const char *pszQuery,
		const SIREditorSearchService& search
	) noexcept;
	[[nodiscard]] SIREditorBrowserCollectionResult evaluate(
		SIREditorBrowserCollectionId id,
		const SIREditorBrowserCollectionIndexView *pIndex,
		SIREditorBrowserCollectionItem *pItems,
		uint32_t nItemCapacity,
		uint32_t *pOutCount,
		SIREditorBrowserCollectionProviderState *pOutProvider,
		uint64_t *pOutRevision
	) const noexcept;
	[[nodiscard]] uint32_t getCollectionCount( void ) const noexcept;
	[[nodiscard]] SIREditorBrowserCollectionResult getCollectionAt( uint32_t iCollection, SIREditorBrowserCollectionInfo *pOutInfo ) const noexcept;
	[[nodiscard]] uint32_t getPathCount( SIREditorBrowserCollectionId id ) const noexcept;
	[[nodiscard]] SIREditorBrowserCollectionResult getPathAt( SIREditorBrowserCollectionId id, uint32_t iPath, SIRVFSPath *pOutPath ) const noexcept;
	[[nodiscard]] const char *getName( SIREditorBrowserCollectionId id ) const noexcept;
	[[nodiscard]] const char *getQuery( SIREditorBrowserCollectionId id ) const noexcept;
	[[nodiscard]] SIREditorBrowserCollectionResult getKind( SIREditorBrowserCollectionId id, SIREditorBrowserCollectionKind *pOutKind ) const noexcept;

private:
	struct Record
	{
		SIREditorBrowserCollectionId Id{};
		char Name[SIR_EDITOR_BROWSER_COLLECTION_NAME_BYTES]{};
		char Query[SIR_EDITOR_BROWSER_COLLECTION_QUERY_BYTES]{};
		SIREditorBrowserCollectionKind Kind{ SIREditorBrowserCollectionKind::Manual };
		bool bOccupied{};
	};

	struct Member
	{
		SIREditorBrowserCollectionId Id{};
		SIRVFSPath Path{};
		bool bOccupied{};
	};

	[[nodiscard]] int32_t findRecord( SIREditorBrowserCollectionId id ) const noexcept;
	[[nodiscard]] bool validResourcePath( const SIRVFSPath& path ) const noexcept;
	[[nodiscard]] bool validIndex( const SIREditorBrowserCollectionIndexView& index ) const noexcept;
	[[nodiscard]] static bool validName( SIRStringView name ) noexcept;
	[[nodiscard]] static bool containsPath( const SIRVFSPath *pPaths, uint32_t nCount, const SIRVFSPath& path ) noexcept;
	[[nodiscard]] static uint32_t boundedLength( const char *pszText, uint32_t nCapacity ) noexcept;

	Record m_Records[SIR_EDITOR_BROWSER_MAX_COLLECTIONS]{};
	Member m_Members[SIR_EDITOR_BROWSER_MAX_COLLECTION_PATHS]{};
	uint32_t m_nCollectionCapacity{};
	uint32_t m_nPathCapacity{};
	bool m_bInitialized{};
};

#endif
