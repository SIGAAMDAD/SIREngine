/* MPL-2.0; see repository LICENSE. */
#ifndef SIR_EDITOR_GRAPH_EDITOR_MODEL_H
#define SIR_EDITOR_GRAPH_EDITOR_MODEL_H

#include "SIREditorHistory.h"
#include "SIREditorClipboard.h"
#include "SIREditorServiceTypes.h"

constexpr uint32_t SIR_EDITOR_GRAPH_NODES = 64;
constexpr uint32_t SIR_EDITOR_GRAPH_LINKS = 192;
constexpr uint32_t SIR_EDITOR_GRAPH_PINS = 8;

enum class SIREditorGraphNodeKind : uint8_t
{
	Operation,
	Reroute,
	Comment,
	Group
};
enum class SIREditorGraphDirection : uint8_t
{
	Input,
	Output
};
enum class SIREditorGraphCyclePolicy : uint8_t
{
	Allow,
	Reject
};
enum class SIREditorGraphAxis : uint8_t
{
	Horizontal,
	Vertical
};

struct SIREditorGraphPin
{
	uint32_t nType{}; // Domain-defined value type. Zero is invalid.
	SIREditorGraphDirection Direction{};
	uint8_t bMultiple{};
};

struct SIREditorGraphPinKey
{
	uint64_t nNode{};
	uint32_t nSlot{};
};

struct SIREditorGraphPoint
{
	float x{}, y{};
};

struct SIREditorGraphRect
{
	SIREditorGraphPoint Min{}, Max{};
};

struct SIREditorGraphPose
{
	SIREditorGraphPoint Center{};
	float zoom{ 1.0f };
};

struct SIREditorGraphTemplate
{
	uint64_t nDomain{}, nType{};
	char szLabel[64]{};
	SIREditorGraphNodeKind Kind{};
	uint32_t nPins{};
	SIREditorGraphPin Pins[SIR_EDITOR_GRAPH_PINS]{};
};

struct SIREditorGraphNode
{
	uint64_t nId{}, nGroup{};
	SIREditorGraphTemplate Type{};
	SIREditorGraphPoint Position{}, Size{ 128.0f, 64.0f };
	char szComment[128]{};
	uint8_t bPinned{}, bCollapsed{};
};

struct SIREditorGraphLink
{
	uint64_t nId{};
	SIREditorGraphPinKey From{}, To{};
};

struct SIREditorGraphData
{
	uint32_t nNodes{}, nLinks{};
	SIREditorGraphNode Nodes[SIR_EDITOR_GRAPH_NODES]{};
	SIREditorGraphLink Links[SIR_EDITOR_GRAPH_LINKS]{};
};

struct SIREditorGraphSelection
{
	uint32_t nCount{};
	uint64_t Ids[SIR_EDITOR_GRAPH_NODES]{};
};

struct SIREditorGraphStamp
{
	uint64_t nProject{}, nGraph{}, nRevision{};
};
enum class SIREditorGraphOperation : uint8_t
{
	Create,
	Connect,
	CreateAndConnect,
	InsertIntoLink,
	Remove,
	Move,
	SetPinned,
	SetComment,
	SetGroup,
	SetCollapsed,
	Align,
	Distribute,
	Snap,
	Arrange
};

struct SIREditorGraphEdit
{
	SIREditorGraphStamp Target{};
	uint64_t nSequence{};
	SIREditorGraphOperation Op{};
	SIREditorGraphSelection Selection{};
	SIREditorGraphNode NewNode{}; // IDs, group membership and collapse state are assigned by the model.
	SIREditorGraphPinKey From{}, To{}; // CreateAndConnect uses From and nNewPin.
	uint64_t nLink{}, nGroup{};
	uint32_t nNewPin{}, nNewOutput{}; // InsertIntoLink uses both local pin slots.
	SIREditorGraphAxis Axis{};
	SIREditorGraphPoint Delta{};
	float step{ 16.0f };
	bool bEnabled{};
	char szComment[128]{};
};

struct SIREditorGraphReceipt
{
	uint64_t nRevision{}, nCreatedNode{}, nCreatedLink{};
};

struct SIREditorGraphSearchHit
{
	uint32_t nTemplate{}, nCompatiblePin{}, nScore{};
};

class SIREditorGraphClipboard final
{
	friend class SIREditorGraphEditorModel;
	SIREditorGraphData m_Data{};
	uint64_t m_nProject{}, m_nDomain{};
};

class SIREditorGraphEditorModel final
{
public:
	SIREditorGraphEditorModel() noexcept = default;
	SIREditorGraphEditorModel( const SIREditorGraphEditorModel& ) = delete;
	SIREditorGraphEditorModel& operator=( const SIREditorGraphEditorModel& ) = delete;
	// The caller routes the shared history's provider callback to applyHistory for this document.
	SIREditorServiceResult initializeFixture( SIREditorDocumentKey key, uint64_t domain, SIREditorGraphCyclePolicy policy, SIREditorHistory& history ) noexcept;

	bool isFixture() const noexcept
	{
		return m_Key.nDocumentId != 0;
	}

	SIREditorGraphStamp stamp() const noexcept
	{
		return { m_Key.nProjectEpoch, m_Key.nDocumentId, m_nRevision };
	}

	const SIREditorGraphData *view() const noexcept
	{
		return isFixture() ? &m_Data : nullptr;
	}

	uint64_t historyRevision() const noexcept
	{
		return m_nContentRevision;
	}

	static uint32_t historyPayloadBytes() noexcept;
	SIREditorPersistenceResult applyHistory(
		SIREditorDocumentKey,
		SIREditorHistoryOperation,
		uint64_t expected,
		const uint8_t *,
		uint32_t bytes,
		uint64_t *outRevision
	) noexcept;

	SIREditorServiceResult validateConnection( SIREditorGraphPinKey from, SIREditorGraphPinKey to ) const noexcept;
	// Preview and commit run the same validation. Expected revision, sequence and IDs are checked again at commit.
	SIREditorServiceResult planEdit( const SIREditorGraphEdit& ) const noexcept;
	SIREditorServiceResult commit( const SIREditorGraphEdit&, SIREditorGraphReceipt& ) noexcept;
	SIREditorServiceResult searchNodes(
		const SIREditorGraphTemplate *,
		uint32_t count,
		const char *query,
		const SIREditorGraphPinKey *context,
		SIREditorGraphSearchHit *,
		uint32_t capacity,
		uint32_t& written
	) const noexcept;
	SIREditorServiceResult highlight( uint64_t start, SIREditorGraphSelection& reachable ) const noexcept;
	bool pinVisible( SIREditorGraphPinKey, bool hideUnused ) const noexcept;
	bool nodeVisible( uint64_t node ) const noexcept;
	SIREditorServiceResult bounds( const SIREditorGraphSelection *selection, SIREditorGraphRect& out ) const noexcept;
	SIREditorServiceResult saveBookmark( uint32_t slot, SIREditorGraphPose ) noexcept;
	SIREditorServiceResult restoreBookmark( uint32_t slot, SIREditorGraphPose& ) const noexcept;
	SIREditorServiceResult copy( const SIREditorGraphSelection&, SIREditorGraphClipboard& ) const noexcept;
	SIREditorServiceResult copy( const SIREditorGraphSelection&, SIREditorClipboard& ) const noexcept;
	SIREditorServiceResult paste(
		SIREditorGraphStamp,
		uint64_t sequence,
		const SIREditorGraphClipboard&,
		SIREditorGraphPoint offset,
		SIREditorGraphReceipt&
	) noexcept;
	SIREditorServiceResult paste(
		SIREditorGraphStamp,
		uint64_t sequence,
		const SIREditorClipboard&,
		SIREditorGraphPoint offset,
		SIREditorGraphReceipt&
	) noexcept;

private:
	struct Bookmark
	{
		bool bUsed{};
		SIREditorGraphPose Pose{};
	};

	SIREditorServiceResult checkTarget( SIREditorGraphStamp, uint64_t sequence ) const noexcept;
	SIREditorServiceResult publish( const SIREditorGraphData&, uint64_t sequence, uint64_t highestId, SIREditorGraphReceipt& receipt ) noexcept;
	SIREditorServiceResult evaluate( const SIREditorGraphEdit&, SIREditorGraphData&, uint64_t&, SIREditorGraphReceipt& ) const noexcept;
	SIREditorGraphData m_Data{};
	SIREditorDocumentKey m_Key{};
	uint64_t m_nDomain{}, m_nRevision{}, m_nContentRevision{}, m_nHighestId{}, m_nLastSequence{};
	SIREditorGraphCyclePolicy m_Policy{};
	SIREditorHistory *m_pHistory{};
	Bookmark m_Bookmarks[16]{};
};
#endif
