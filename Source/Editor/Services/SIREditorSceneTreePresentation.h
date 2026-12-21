#ifndef __SIR_EDITOR_SCENE_TREE_PRESENTATION_H__
#define __SIR_EDITOR_SCENE_TREE_PRESENTATION_H__

#include <Core/Base/SIRStringView.h>
#include <Editor/Services/SIREditorServiceTypes.h>

constexpr uint32_t SIR_EDITOR_SCENE_TREE_MAX_FILTER_BYTES = 256;
constexpr uint32_t SIR_EDITOR_SCENE_TREE_MAX_NODES = 4096;
constexpr uint32_t SIR_EDITOR_SCENE_TREE_NO_PARENT = UINT32_MAX;
constexpr uint32_t SIR_EDITOR_SCENE_TREE_LABEL_BYTES = 128;
constexpr uint32_t SIR_EDITOR_SCENE_TREE_TYPE_BYTES = 64;

enum class SIREditorSceneTreePresentationResult : uint8_t
{
	Ok = 0,
	InvalidArgument,
	NotInitialized,
	CapacityExceeded,
	StaleView,
	StaleKey,
	NotFound,
	CycleDetected
};

enum SIREditorSceneTreeColumn : uint32_t
{
	SIREditorSceneTreeColumnVisibility = 1u << 0,
	SIREditorSceneTreeColumnLock = 1u << 1,
	SIREditorSceneTreeColumnType = 1u << 2,
	SIREditorSceneTreeColumnStatus = 1u << 3,
	SIREditorSceneTreeColumnMemory = 1u << 4,
	SIREditorSceneTreeColumnAll = ( 1u << 5 ) - 1u
};

struct SIREditorSceneTreeNode
{
	SIREditorObjectKey Key{};
	SIREditorObjectKey ParentKey{};
	SIRStringView Name{};
	SIRStringView TypeName{};
	bool bHasParent{};
};

// Immutable, borrowed scene projection. Names and nodes must remain valid for
// the duration of a presentation call; the presentation copies only keys and rows.
struct SIREditorSceneTreeView
{
	uint64_t nProjectEpoch{};
	uint64_t nDocumentId{};
	uint64_t nRevision{};
	const SIREditorSceneTreeNode *pNodes{};
	uint32_t nNodeCount{};
};

struct SIREditorSceneTreeRow
{
	SIREditorObjectKey Key{};
	// Build copies UTF-8 name/type text here; truncation ends in "...".
	char szLabel[SIR_EDITOR_SCENE_TREE_LABEL_BYTES]{};
	char szType[SIR_EDITOR_SCENE_TREE_TYPE_BYTES]{};
	uint32_t nDepth{};
	bool bExpanded{};
	bool bPinned{};
	bool bMatched{};
	bool bForcedByFilter{};
};

struct SIREditorSceneTreePresentationStorage
{
	SIREditorSceneTreeRow *pRows{};
	uint32_t nRowCapacity{};
	SIREditorSceneTreeRow *pStagingRows{};
	uint32_t nStagingRowCapacity{};
	SIREditorObjectKey *pExpanded{};
	uint32_t nExpandedCapacity{};
	SIREditorObjectKey *pPinned{};
	uint32_t nPinnedCapacity{};
	uint32_t *pParentIndices{};
	uint32_t *pFirstChild{};
	uint32_t *pNextSibling{};
	uint32_t *pTraversalStack{};
	uint32_t *pKeyHashSlots{};
	uint32_t nKeyHashCapacity{};
	uint32_t *pStagingParentIndices{};
	uint32_t *pStagingFirstChild{};
	uint32_t *pStagingNextSibling{};
	uint32_t *pStagingTraversalStack{};
	uint32_t *pStagingKeyHashSlots{};
	uint32_t nStagingKeyHashCapacity{};
	uint8_t *pStagingVisitState{};
	uint8_t *pStagingVisible{};
	uint8_t *pStagingMatches{};
	uint8_t *pVisitState{};
	uint8_t *pVisible{};
	uint8_t *pMatches{};
	uint32_t nNodeCapacity{};
	char *pszFilter{};
	uint32_t nFilterCapacity{};
};

class SIREditorSceneTreePresentation final
{
public:
	[[nodiscard]] SIREditorSceneTreePresentationResult initialize( const SIREditorSceneTreePresentationStorage& storage ) noexcept;
	void shutdown( void ) noexcept;
	[[nodiscard]] SIREditorSceneTreePresentationResult build( const SIREditorSceneTreeView& view ) noexcept;
	[[nodiscard]] SIREditorSceneTreePresentationResult setFilter( const SIREditorSceneTreeView& view, SIRStringView filter ) noexcept;
	[[nodiscard]] SIREditorSceneTreePresentationResult setColumns( uint32_t nColumnMask ) noexcept;
	[[nodiscard]] SIREditorSceneTreePresentationResult setExpanded(
		const SIREditorSceneTreeView& view,
		const SIREditorObjectKey& key,
		bool bExpanded,
		bool bRecursive
	) noexcept;
	[[nodiscard]] SIREditorSceneTreePresentationResult expandAll( const SIREditorSceneTreeView& view ) noexcept;
	[[nodiscard]] SIREditorSceneTreePresentationResult collapseAll( const SIREditorSceneTreeView& view ) noexcept;
	[[nodiscard]] SIREditorSceneTreePresentationResult reveal( const SIREditorSceneTreeView& view, const SIREditorObjectKey& key ) noexcept;
	[[nodiscard]] SIREditorSceneTreePresentationResult pin( const SIREditorSceneTreeView& view, const SIREditorObjectKey& key ) noexcept;
	[[nodiscard]] SIREditorSceneTreePresentationResult unpin( uint32_t iPin ) noexcept;
	[[nodiscard]] SIREditorSceneTreePresentationResult getPin(
		const SIREditorSceneTreeView& view,
		uint32_t iPin,
		SIREditorObjectKey *pKey,
		bool *pMissing
	) const noexcept;
	[[nodiscard]] const SIREditorSceneTreeRow *getRow( uint32_t iRow ) const noexcept;
	[[nodiscard]] SIREditorSceneTreePresentationResult getRow( uint32_t iRow, SIREditorSceneTreeRow *pOutRow ) const noexcept;

	[[nodiscard]] uint32_t getRowCount( void ) const noexcept
	{
		return m_nRowCount;
	}

	[[nodiscard]] uint32_t getExpandedCount( void ) const noexcept
	{
		return m_nExpandedCount;
	}

	[[nodiscard]] uint32_t getPinCount( void ) const noexcept
	{
		return m_nPinCount;
	}

	[[nodiscard]] uint32_t getColumnMask( void ) const noexcept
	{
		return m_nColumnMask;
	}

	[[nodiscard]] uint64_t getBuiltRevision( void ) const noexcept
	{
		return m_nRevision;
	}

private:
	[[nodiscard]] static bool sameKey( const SIREditorObjectKey& lhs, const SIREditorObjectKey& rhs ) noexcept;
	[[nodiscard]] static bool validKey( const SIREditorObjectKey& key, const SIREditorSceneTreeView& view ) noexcept;
	[[nodiscard]] bool viewMatches( const SIREditorSceneTreeView& view ) const noexcept;
	[[nodiscard]] uint32_t findNode( const SIREditorSceneTreeView& view, const SIREditorObjectKey& key ) const noexcept;
	[[nodiscard]] int32_t findExpanded( const SIREditorObjectKey& key ) const noexcept;
	[[nodiscard]] int32_t findPinned( const SIREditorObjectKey& key ) const noexcept;
	[[nodiscard]] bool isDescendant( const SIREditorSceneTreeView& view, uint32_t iNode, uint32_t iAncestor ) const noexcept;
	[[nodiscard]] bool isExpanded( const SIREditorObjectKey& key ) const noexcept;
	[[nodiscard]] bool isPinned( const SIREditorObjectKey& key ) const noexcept;
	[[nodiscard]] SIREditorSceneTreePresentationResult buildCandidate( const SIREditorSceneTreeView& view ) noexcept;

	SIREditorSceneTreePresentationStorage m_Storage{};
	uint64_t m_nProjectEpoch{};
	uint64_t m_nDocumentId{};
	uint64_t m_nRevision{};
	uint32_t m_nNodeCount{};
	uint32_t m_nRowCount{};
	uint32_t m_nExpandedCount{};
	uint32_t m_nPinCount{};
	uint32_t m_nColumnMask{ SIREditorSceneTreeColumnVisibility | SIREditorSceneTreeColumnLock | SIREditorSceneTreeColumnType };
	uint32_t m_nFilterLength{};
	bool m_bInitialized{};
};

#endif
