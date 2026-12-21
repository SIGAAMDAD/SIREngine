/* MPL-2.0; see repository LICENSE. */
#include "SIREditorGraphEditorModel.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace
{
using Result = SIREditorServiceResult;
using Data = SIREditorGraphData;
using Node = SIREditorGraphNode;
using Key = SIREditorGraphPinKey;
using Point = SIREditorGraphPoint;
using Selection = SIREditorGraphSelection;
using Direction = SIREditorGraphDirection;
using Kind = SIREditorGraphNodeKind;
using Policy = SIREditorGraphCyclePolicy;
using Operation = SIREditorGraphOperation;
using HistoryResult = SIREditorPersistenceResult;
constexpr uint32_t Missing = UINT32_MAX;
constexpr float CoordinateLimit = 100000000.0f;

struct HistoryPayload
{
	uint64_t project, graph, domain, version, highest;
	Data data;
};

static_assert( std::is_trivially_copyable<HistoryPayload>::value, "History payload must be copyable as bytes" );

bool validPoint( Point p ) noexcept
{
	return std::isfinite( p.x ) && std::isfinite( p.y ) && std::fabs( p.x ) <= CoordinateLimit && std::fabs( p.y ) <= CoordinateLimit;
}

template <size_t N>
bool terminated( const char ( &text )[N] ) noexcept
{
	return std::memchr( text, 0, N ) != nullptr;
}

bool same( Key a, Key b ) noexcept
{
	return a.nNode == b.nNode && a.nSlot == b.nSlot;
}

uint32_t indexOf( const Data& data, uint64_t id ) noexcept
{
	for ( uint32_t i = 0; i < data.nNodes; ++i ) {
		if ( data.Nodes[i].nId == id ) {
			return i;
		}
	}
	return Missing;
}

const SIREditorGraphPin *pin( const Data& data, Key key ) noexcept
{
	const uint32_t i = indexOf( data, key.nNode );
	if ( i == Missing || key.nSlot >= data.Nodes[i].Type.nPins ) {
		return nullptr;
	}
	return &data.Nodes[i].Type.Pins[key.nSlot];
}

bool occupied( const Data& data, Key key ) noexcept
{
	for ( uint32_t i = 0; i < data.nLinks; ++i ) {
		if ( same( key, data.Links[i].From ) || same( key, data.Links[i].To ) ) {
			return true;
		}
	}
	return false;
}

bool validType( const SIREditorGraphTemplate& type, uint64_t domain ) noexcept
{
	if ( type.nDomain != domain || type.nType == 0 || !terminated( type.szLabel ) || type.szLabel[0] == 0 || type.nPins > SIR_EDITOR_GRAPH_PINS ||
		 type.Kind > Kind::Group ) {
		return false;
	}
	for ( uint32_t i = 0; i < type.nPins; ++i ) {
		if ( type.Pins[i].nType == 0 || type.Pins[i].Direction > Direction::Output || type.Pins[i].bMultiple > 1 ) {
			return false;
		}
	}
	if ( type.Kind == Kind::Reroute ) {
		return type.nPins == 2 && type.Pins[0].nType == type.Pins[1].nType && type.Pins[0].Direction != type.Pins[1].Direction;
	}
	return true;
}

bool validNode( const Node& node, uint64_t domain ) noexcept
{
	return validType( node.Type, domain ) && validPoint( node.Position ) && validPoint( node.Size ) && node.Size.x > 0 && node.Size.y > 0 &&
		   terminated( node.szComment ) && node.bPinned <= 1 && node.bCollapsed <= 1;
}

Result selectIndices( const Data& data, const Selection& selection, uint32_t *indices ) noexcept
{
	if ( selection.nCount > SIR_EDITOR_GRAPH_NODES ) {
		return Result::CapacityExceeded;
	}
	uint64_t used = 0;
	for ( uint32_t i = 0; i < selection.nCount; ++i ) {
		indices[i] = indexOf( data, selection.Ids[i] );
		if ( indices[i] == Missing ) {
			return Result::NotFound;
		}
		const uint64_t bit = UINT64_C( 1 ) << indices[i];
		if ( ( used & bit ) != 0 ) {
			return Result::Duplicate;
		}
		used |= bit;
	}
	return Result::Ok;
}

// Bitset transitive closure. At most 64 rows, independent of graph depth or cycles.
void reachability( const Data& data, uint64_t ( &rows )[SIR_EDITOR_GRAPH_NODES] ) noexcept
{
	std::memset( rows, 0, sizeof( rows ) );
	for ( uint32_t i = 0; i < data.nLinks; ++i ) {
		const uint32_t from = indexOf( data, data.Links[i].From.nNode );
		const uint32_t to = indexOf( data, data.Links[i].To.nNode );
		rows[from] |= UINT64_C( 1 ) << to;
	}
	for ( uint32_t mid = 0; mid < data.nNodes; ++mid ) {
		for ( uint32_t src = 0; src < data.nNodes; ++src ) {
			if ( rows[src] & ( UINT64_C( 1 ) << mid ) ) {
				rows[src] |= rows[mid];
			}
		}
	}
}

Result canConnect( const Data& data, Policy policy, Key from, Key to ) noexcept
{
	const SIREditorGraphPin *output = pin( data, from );
	const SIREditorGraphPin *input = pin( data, to );
	if ( output == nullptr || input == nullptr ) {
		return Result::NotFound;
	}
	if ( output->Direction != Direction::Output || input->Direction != Direction::Input || output->nType != input->nType ) {
		return Result::InvalidArgument;
	}
	for ( uint32_t i = 0; i < data.nLinks; ++i ) {
		const bool usesFrom = same( from, data.Links[i].From ), usesTo = same( to, data.Links[i].To );
		if ( usesFrom && usesTo ) {
			return Result::Duplicate;
		}
		if ( ( usesFrom && !output->bMultiple ) || ( usesTo && !input->bMultiple ) ) {
			return Result::Conflict;
		}
	}
	if ( policy == Policy::Reject ) {
		uint64_t rows[SIR_EDITOR_GRAPH_NODES];
		reachability( data, rows );
		if ( from.nNode == to.nNode || ( rows[indexOf( data, to.nNode )] & ( UINT64_C( 1 ) << indexOf( data, from.nNode ) ) ) ) {
			return Result::Conflict;
		}
	}
	return Result::Ok;
}

Result addLink( Data& data, Policy policy, Key from, Key to, uint64_t& highest, uint64_t& id ) noexcept
{
	const Result result = canConnect( data, policy, from, to );
	if ( result != Result::Ok ) {
		return result;
	}
	if ( data.nLinks == SIR_EDITOR_GRAPH_LINKS || highest == UINT64_MAX ) {
		return Result::CapacityExceeded;
	}
	id = ++highest;
	data.Links[data.nLinks++] = { id, from, to };
	return Result::Ok;
}

bool hasAncestor( const Data& data, uint64_t parent, uint64_t candidate ) noexcept
{
	for ( uint32_t i = 0; parent != 0 && i < data.nNodes; ++i ) {
		if ( parent == candidate ) {
			return true;
		}
		const uint32_t index = indexOf( data, parent );
		if ( index == Missing ) {
			return false;
		}
		parent = data.Nodes[index].nGroup;
	}
	return false;
}

bool validData( const Data& data, uint64_t domain, Policy policy, uint64_t highest ) noexcept
{
	if ( data.nNodes > SIR_EDITOR_GRAPH_NODES || data.nLinks > SIR_EDITOR_GRAPH_LINKS ) {
		return false;
	}
	for ( uint32_t i = 0; i < data.nNodes; ++i ) {
		const Node& node = data.Nodes[i];
		if ( !validNode( node, domain ) || node.nId == 0 || node.nId > highest || indexOf( data, node.nId ) != i ||
			 ( node.bCollapsed && node.Type.Kind != Kind::Group ) ) {
			return false;
		}
		if ( node.nGroup ) {
			const uint32_t group = indexOf( data, node.nGroup );
			if ( group == Missing || data.Nodes[group].Type.Kind != Kind::Group || hasAncestor( data, node.nGroup, node.nId ) ) {
				return false;
			}
		}
	}
	for ( uint32_t i = 0; i < data.nLinks; ++i ) {
		const SIREditorGraphLink& link = data.Links[i];
		const SIREditorGraphPin *from = pin( data, link.From );
		const SIREditorGraphPin *to = pin( data, link.To );
		if ( !link.nId || link.nId > highest || indexOf( data, link.nId ) != Missing || !from || !to || from->Direction != Direction::Output ||
			 to->Direction != Direction::Input || from->nType != to->nType ) {
			return false;
		}
		for ( uint32_t j = 0; j < i; ++j ) {
			const bool usesFrom = same( data.Links[j].From, link.From ), usesTo = same( data.Links[j].To, link.To );
			if ( data.Links[j].nId == link.nId || ( usesFrom && usesTo ) || ( usesFrom && !from->bMultiple ) || ( usesTo && !to->bMultiple ) ) {
				return false;
			}
		}
	}
	if ( policy == Policy::Reject ) {
		uint64_t rows[SIR_EDITOR_GRAPH_NODES];
		reachability( data, rows );
		for ( uint32_t i = 0; i < data.nNodes; ++i ) {
			if ( rows[i] & ( UINT64_C( 1 ) << i ) ) {
				return false;
			}
		}
	}
	return true;
}

void arrange( Data& data ) noexcept
{
	uint64_t rows[SIR_EDITOR_GRAPH_NODES];
	reachability( data, rows );
	uint32_t representatives[SIR_EDITOR_GRAPH_NODES]{}, levels[SIR_EDITOR_GRAPH_NODES]{};
	for ( uint32_t i = 0; i < data.nNodes; ++i ) {
		uint32_t rep = i;
		for ( uint32_t j = 0; j < data.nNodes; ++j ) {
			if ( ( rows[i] & ( UINT64_C( 1 ) << j ) ) && ( rows[j] & ( UINT64_C( 1 ) << i ) ) && data.Nodes[j].nId < data.Nodes[rep].nId ) {
				rep = j;
			}
		}
		representatives[i] = rep;
	}
	// Longest predecessor path in the acyclic component graph.
	for ( uint32_t iteration = 0; iteration < data.nNodes; ++iteration ) {
		bool changed = false;
		for ( uint32_t i = 0; i < data.nNodes; ++i ) {
			if ( representatives[i] != i ) {
				continue;
			}
			for ( uint32_t j = 0; j < data.nNodes; ++j ) {
				if ( representatives[j] != j || j == i || !( rows[i] & ( UINT64_C( 1 ) << j ) ) ) {
					continue;
				}
				if ( levels[j] <= levels[i] ) {
					levels[j] = levels[i] + 1;
					changed = true;
				}
			}
		}
		if ( !changed ) {
			break;
		}
	}
	for ( uint32_t i = 0; i < data.nNodes; ++i ) {
		if ( data.Nodes[i].bPinned ) {
			continue;
		}
		const uint32_t rep = representatives[i];
		uint32_t row = 0;
		for ( uint32_t j = 0; j < data.nNodes; ++j ) {
			const uint32_t other = representatives[j];
			if ( levels[other] == levels[rep] &&
				 ( data.Nodes[other].nId < data.Nodes[rep].nId || ( other == rep && data.Nodes[j].nId < data.Nodes[i].nId ) ) ) {
				++row;
			}
		}
		data.Nodes[i].Position = { levels[rep] * 240.0f, row * 120.0f };
	}
}

float& component( Node& node, SIREditorGraphAxis axis ) noexcept
{
	return axis == SIREditorGraphAxis::Horizontal ? node.Position.x : node.Position.y;
}

Result alignOrDistribute( Data& data, uint32_t *indices, uint32_t count, const SIREditorGraphEdit& edit ) noexcept
{
	if ( edit.Axis > SIREditorGraphAxis::Vertical || count == 0 ) {
		return Result::InvalidArgument;
	}
	std::sort( indices, indices + count, [&]( uint32_t a, uint32_t b ) {
		const float x = component( data.Nodes[a], edit.Axis ), y = component( data.Nodes[b], edit.Axis );
		return x == y ? data.Nodes[a].nId < data.Nodes[b].nId : x < y;
	} );
	if ( edit.Op == Operation::Align ) {
		const float anchor = component( data.Nodes[indices[0]], edit.Axis );
		for ( uint32_t i = 1; i < count; ++i ) {
			Node& node = data.Nodes[indices[i]];
			if ( !node.bPinned ) {
				component( node, edit.Axis ) = anchor;
			}
		}
	} else {
		uint32_t first = 0;
		for ( uint32_t last = 1; last < count; ++last ) {
			if ( last + 1 != count && !data.Nodes[indices[last]].bPinned ) {
				continue;
			}
			const float start = component( data.Nodes[indices[first]], edit.Axis );
			const float end = component( data.Nodes[indices[last]], edit.Axis );
			for ( uint32_t j = first + 1; j < last; ++j ) {
				component( data.Nodes[indices[j]], edit.Axis ) = start + ( end - start ) * float( j - first ) / float( last - first );
			}
			first = last;
		}
	}
	return Result::Ok;
}
} // namespace

Result SIREditorGraphEditorModel::initializeFixture( SIREditorDocumentKey key, uint64_t domain, Policy policy, SIREditorHistory& history ) noexcept
{
	if ( isFixture() ) {
		return Result::InvalidState;
	}
	if ( !key.nProjectEpoch || !key.nDocumentId || !domain || policy > Policy::Reject ) {
		return Result::InvalidArgument;
	}
	m_Key = key;
	m_nDomain = domain;
	m_Policy = policy;
	m_pHistory = &history;
	m_nRevision = m_nContentRevision = 1;
	return Result::Ok;
}

uint32_t SIREditorGraphEditorModel::historyPayloadBytes() noexcept
{
	return sizeof( HistoryPayload );
}

HistoryResult SIREditorGraphEditorModel::applyHistory(
	SIREditorDocumentKey key,
	SIREditorHistoryOperation op,
	uint64_t expected,
	const uint8_t *bytes,
	uint32_t count,
	uint64_t *outRevision
) noexcept
{
	if ( !isFixture() ) {
		return HistoryResult::Unsupported;
	}
	if ( key.nProjectEpoch != m_Key.nProjectEpoch || key.nDocumentId != m_Key.nDocumentId || expected != m_nContentRevision ) {
		return HistoryResult::Conflict;
	}
	if ( bytes == nullptr || count != sizeof( HistoryPayload ) || outRevision == nullptr ) {
		return HistoryResult::InvalidArgument;
	}
	if ( m_nRevision == UINT64_MAX ) {
		return HistoryResult::CapacityExceeded;
	}
	HistoryPayload payload{};
	std::memcpy( &payload, bytes, sizeof( payload ) );
	if ( payload.project != key.nProjectEpoch || payload.graph != key.nDocumentId || payload.domain != m_nDomain || payload.version == 0 ||
		 op > SIREditorHistoryOperation::Redo || ( op == SIREditorHistoryOperation::Apply && payload.version != m_nRevision + 1 ) ||
		 ( op == SIREditorHistoryOperation::Undo && payload.version >= expected ) || ( op == SIREditorHistoryOperation::Redo && payload.version <= expected ) ||
		 !validData( payload.data, m_nDomain, m_Policy, payload.highest ) ) {
		return HistoryResult::InvalidArgument;
	}
	m_Data = payload.data;
	m_nHighestId = ( std::max )( m_nHighestId, payload.highest );
	m_nContentRevision = payload.version;
	++m_nRevision;
	*outRevision = m_nContentRevision;
	return HistoryResult::Ok;
}

Result SIREditorGraphEditorModel::checkTarget( SIREditorGraphStamp target, uint64_t sequence ) const noexcept
{
	if ( !isFixture() ) {
		return Result::Unsupported;
	}
	if ( !sequence ) {
		return Result::InvalidArgument;
	}
	if ( sequence <= m_nLastSequence || target.nProject != m_Key.nProjectEpoch || target.nGraph != m_Key.nDocumentId || target.nRevision != m_nRevision ) {
		return Result::Stale;
	}
	return m_nRevision == UINT64_MAX ? Result::CapacityExceeded : Result::Ok;
}

Result SIREditorGraphEditorModel::validateConnection( Key from, Key to ) const noexcept
{
	return isFixture() ? canConnect( m_Data, m_Policy, from, to ) : Result::Unsupported;
}

Result SIREditorGraphEditorModel::evaluate( const SIREditorGraphEdit& edit, Data& next, uint64_t& highest, SIREditorGraphReceipt& receipt ) const noexcept
{
	const Result check = checkTarget( edit.Target, edit.nSequence );
	if ( check != Result::Ok ) {
		return check;
	}
	next = m_Data;
	highest = m_nHighestId;
	uint32_t indices[SIR_EDITOR_GRAPH_NODES]{};
	const Result selection = selectIndices( next, edit.Selection, indices );
	if ( selection != Result::Ok ) {
		return selection;
	}
	const uint32_t count = edit.Selection.nCount;
	switch ( edit.Op ) {
	case Operation::Create:
	case Operation::CreateAndConnect:
	case Operation::InsertIntoLink: {
		if ( next.nNodes == SIR_EDITOR_GRAPH_NODES || highest == UINT64_MAX ) {
			return Result::CapacityExceeded;
		}
		if ( !validNode( edit.NewNode, m_nDomain ) ) {
			return Result::InvalidArgument;
		}
		Node& created = next.Nodes[next.nNodes++];
		created = edit.NewNode;
		created.nId = receipt.nCreatedNode = ++highest;
		created.nGroup = 0;
		created.bCollapsed = false;
		if ( edit.Op == Operation::Create ) {
			return Result::Ok;
		}
		const Key endpoint{ created.nId, edit.nNewPin };
		if ( edit.Op == Operation::CreateAndConnect ) {
			const SIREditorGraphPin *source = pin( m_Data, edit.From );
			if ( source == nullptr ) {
				return Result::NotFound;
			}
			const bool outgoing = source->Direction == Direction::Output;
			return addLink( next, m_Policy, outgoing ? edit.From : endpoint, outgoing ? endpoint : edit.From, highest, receipt.nCreatedLink );
		}
		for ( uint32_t i = 0; i < next.nLinks; ++i ) {
			if ( next.Links[i].nId != edit.nLink ) {
				continue;
			}
			const SIREditorGraphLink original = next.Links[i];
			next.Links[i] = next.Links[--next.nLinks];
			const Result first = addLink( next, m_Policy, original.From, endpoint, highest, receipt.nCreatedLink );
			if ( first != Result::Ok ) {
				return first;
			}
			return addLink( next, m_Policy, { created.nId, edit.nNewOutput }, original.To, highest, receipt.nCreatedLink );
		}
		return Result::NotFound;
	}
	case Operation::Connect:
		return addLink( next, m_Policy, edit.From, edit.To, highest, receipt.nCreatedLink );
	case Operation::Arrange:
		arrange( next );
		return Result::Ok;
	case Operation::Align:
	case Operation::Distribute:
		return alignOrDistribute( next, indices, count, edit );
	case Operation::Remove: {
		if ( !count ) {
			return Result::InvalidArgument;
		}
		for ( uint32_t i = 0; i < count; ++i ) {
			const uint64_t id = edit.Selection.Ids[i];
			for ( uint32_t j = next.nLinks; j-- > 0; ) {
				if ( next.Links[j].From.nNode == id || next.Links[j].To.nNode == id ) {
					next.Links[j] = next.Links[--next.nLinks];
				}
			}
			for ( uint32_t j = 0; j < next.nNodes; ++j ) {
				if ( next.Nodes[j].nGroup == id ) {
					next.Nodes[j].nGroup = 0;
				}
			}
			const uint32_t index = indexOf( next, id );
			next.Nodes[index] = next.Nodes[--next.nNodes];
		}
		return Result::Ok;
	}
	case Operation::Move:
	case Operation::SetPinned:
	case Operation::SetCollapsed:
	case Operation::SetGroup:
	case Operation::SetComment:
	case Operation::Snap:
		break;
	default:
		return Result::InvalidArgument;
	}
	if ( !count ) {
		return Result::InvalidArgument;
	}
	for ( uint32_t i = 0; i < count; ++i ) {
		Node& node = next.Nodes[indices[i]];
		switch ( edit.Op ) {
		case Operation::SetGroup: {
			if ( edit.nGroup ) {
				const uint32_t group = indexOf( next, edit.nGroup );
				if ( group == Missing || next.Nodes[group].Type.Kind != Kind::Group ) {
					return Result::NotFound;
				}
				if ( hasAncestor( next, edit.nGroup, node.nId ) ) {
					return Result::Conflict;
				}
			}
			node.nGroup = edit.nGroup;
			break;
		}
		case Operation::SetPinned:
			node.bPinned = edit.bEnabled;
			break;
		case Operation::SetCollapsed:
			if ( node.Type.Kind != Kind::Group ) {
				return Result::InvalidArgument;
			}
			node.bCollapsed = edit.bEnabled;
			break;
		case Operation::SetComment:
			if ( !terminated( edit.szComment ) ) {
				return Result::InvalidArgument;
			}
			std::memcpy( node.szComment, edit.szComment, sizeof( node.szComment ) );
			break;
		case Operation::Snap:
			if ( !std::isfinite( edit.step ) || edit.step <= 0 ) {
				return Result::InvalidArgument;
			}
			if ( !node.bPinned ) {
				node.Position = { static_cast<float>( std::round( static_cast<double>( node.Position.x ) / edit.step ) * edit.step ),
					static_cast<float>( std::round( static_cast<double>( node.Position.y ) / edit.step ) * edit.step ) };
			}
			break;
		case Operation::Move:
			if ( !validPoint( edit.Delta ) ) {
				return Result::InvalidArgument;
			}
			if ( !node.bPinned ) {
				node.Position.x += edit.Delta.x;
				node.Position.y += edit.Delta.y;
			}
			break;
		default:
			return Result::InvalidArgument;
		}
		if ( !validPoint( node.Position ) ) {
			return Result::InvalidArgument;
		}
	}
	return Result::Ok;
}

Result SIREditorGraphEditorModel::planEdit( const SIREditorGraphEdit& edit ) const noexcept
{
	Data next{};
	uint64_t highest = 0;
	SIREditorGraphReceipt receipt{};
	return evaluate( edit, next, highest, receipt );
}

Result SIREditorGraphEditorModel::publish( const Data& next, uint64_t sequence, uint64_t highest, SIREditorGraphReceipt& receipt ) noexcept
{
	const HistoryPayload forward{ m_Key.nProjectEpoch, m_Key.nDocumentId, m_nDomain, m_nRevision + 1, highest, next };
	const HistoryPayload inverse{ m_Key.nProjectEpoch, m_Key.nDocumentId, m_nDomain, m_nContentRevision, m_nHighestId, m_Data };
	const HistoryResult result = m_pHistory->commit(
		m_Key,
		inverse.version,
		forward.version,
		reinterpret_cast<const uint8_t *>( &forward ),
		sizeof( forward ),
		reinterpret_cast<const uint8_t *>( &inverse ),
		sizeof( inverse )
	);
	if ( result == HistoryResult::Ok ) {
		m_nLastSequence = sequence;
		receipt.nRevision = m_nRevision;
		return Result::Ok;
	}
	switch ( result ) {
	case HistoryResult::Unsupported:
		return Result::Unsupported;
	case HistoryResult::CapacityExceeded:
		return Result::CapacityExceeded;
	case HistoryResult::Conflict:
		return Result::Conflict;
	case HistoryResult::InvalidArgument:
		return Result::InvalidArgument;
	default:
		return Result::InvalidState;
	}
}

Result SIREditorGraphEditorModel::commit( const SIREditorGraphEdit& edit, SIREditorGraphReceipt& out ) noexcept
{
	Data next{};
	uint64_t highest = 0;
	SIREditorGraphReceipt receipt{};
	Result result = evaluate( edit, next, highest, receipt );
	if ( result == Result::Ok ) {
		result = publish( next, edit.nSequence, highest, receipt );
	}
	if ( result == Result::Ok ) {
		out = receipt;
	}
	return result;
}

namespace
{
char folded( char c ) noexcept
{
	return c >= 'A' && c <= 'Z' ? static_cast<char>( c + ( 'a' - 'A' ) ) : c;
}

bool fuzzyScore( const char *query, const char *label, uint32_t& score ) noexcept
{
	uint32_t matched = 0, last = Missing;
	score = 0;
	for ( uint32_t i = 0; label[i] && query[matched]; ++i ) {
		if ( folded( label[i] ) != folded( query[matched] ) ) {
			continue;
		}
		score += 64 - i;
		if ( i == 0 || i == last + 1 ) {
			score += 100;
		}
		last = i;
		++matched;
	}
	return query[matched] == 0;
}
}

Result SIREditorGraphEditorModel::searchNodes(
	const SIREditorGraphTemplate *types,
	uint32_t count,
	const char *query,
	const Key *context,
	SIREditorGraphSearchHit *hits,
	uint32_t capacity,
	uint32_t& written
) const noexcept
{
	if ( !isFixture() ) {
		return Result::Unsupported;
	}
	if ( ( count && !types ) || ( capacity && !hits ) || !query ) {
		return Result::InvalidArgument;
	}
	constexpr uint32_t MaxTypes = 128;
	if ( count > MaxTypes ) {
		return Result::CapacityExceeded;
	}
	const SIREditorGraphPin *source = context ? pin( m_Data, *context ) : nullptr;
	if ( context && !source ) {
		return Result::NotFound;
	}
	SIREditorGraphSearchHit ordered[MaxTypes]{};
	uint32_t found = 0;
	for ( uint32_t i = 0; i < count; ++i ) {
		const SIREditorGraphTemplate& type = types[i];
		if ( type.nDomain != m_nDomain ) {
			continue;
		}
		if ( !validType( type, m_nDomain ) ) {
			return Result::InvalidArgument;
		}
		uint32_t slot = Missing, score = 0;
		if ( !fuzzyScore( query, type.szLabel, score ) ) {
			continue;
		}
		if ( source ) {
			if ( !source->bMultiple && occupied( m_Data, *context ) ) {
				continue;
			}
			for ( uint32_t j = 0; j < type.nPins; ++j ) {
				if ( type.Pins[j].Direction != source->Direction && type.Pins[j].nType == source->nType ) {
					slot = j;
					break;
				}
			}
			if ( slot == Missing ) {
				continue;
			}
		}
		ordered[found++] = { i, slot, score };
	}
	if ( found > capacity ) {
		return Result::CapacityExceeded;
	}
	std::sort( ordered, ordered + found, [&]( const SIREditorGraphSearchHit& a, const SIREditorGraphSearchHit& b ) {
		if ( a.nScore != b.nScore ) {
			return a.nScore > b.nScore;
		}
		const uint64_t idA = types[a.nTemplate].nType, idB = types[b.nTemplate].nType;
		return idA == idB ? a.nTemplate < b.nTemplate : idA < idB;
	} );
	if ( found ) {
		std::memcpy( hits, ordered, found * sizeof( *hits ) );
	}
	written = found;
	return Result::Ok;
}

Result SIREditorGraphEditorModel::highlight( uint64_t start, Selection& reachable ) const noexcept
{
	if ( !isFixture() ) {
		return Result::Unsupported;
	}
	const uint32_t src = indexOf( m_Data, start );
	if ( src == Missing ) {
		return Result::NotFound;
	}
	uint64_t rows[SIR_EDITOR_GRAPH_NODES];
	reachability( m_Data, rows );
	Selection result{};
	for ( uint32_t i = 0; i < m_Data.nNodes; ++i ) {
		if ( i == src || ( rows[src] & ( UINT64_C( 1 ) << i ) ) ) {
			result.Ids[result.nCount++] = m_Data.Nodes[i].nId;
		}
	}
	std::sort( result.Ids, result.Ids + result.nCount );
	reachable = result;
	return Result::Ok;
}

bool SIREditorGraphEditorModel::pinVisible( Key key, bool hideUnused ) const noexcept
{
	return pin( m_Data, key ) && ( !hideUnused || occupied( m_Data, key ) );
}

bool SIREditorGraphEditorModel::nodeVisible( uint64_t node ) const noexcept
{
	const uint32_t index = indexOf( m_Data, node );
	if ( index == Missing ) {
		return false;
	}
	uint64_t parent = m_Data.Nodes[index].nGroup;
	while ( parent ) {
		const Node& group = m_Data.Nodes[indexOf( m_Data, parent )];
		if ( group.bCollapsed ) {
			return false;
		}
		parent = group.nGroup;
	}
	return true;
}

Result SIREditorGraphEditorModel::bounds( const Selection *selection, SIREditorGraphRect& out ) const noexcept
{
	if ( !isFixture() ) {
		return Result::Unsupported;
	}
	uint32_t indices[SIR_EDITOR_GRAPH_NODES]{};
	const uint32_t count = selection ? selection->nCount : m_Data.nNodes;
	if ( selection ) {
		const Result result = selectIndices( m_Data, *selection, indices );
		if ( result != Result::Ok ) {
			return result;
		}
	}
	bool any = false;
	SIREditorGraphRect rect{};
	for ( uint32_t i = 0; i < count; ++i ) {
		const Node& node = m_Data.Nodes[selection ? indices[i] : i];
		if ( !nodeVisible( node.nId ) ) {
			continue;
		}
		const Point end{ node.Position.x + node.Size.x, node.Position.y + node.Size.y };
		if ( !any ) {
			rect = { node.Position, end };
			any = true;
		} else {
			rect.Min.x = ( std::min )( rect.Min.x, node.Position.x );
			rect.Min.y = ( std::min )( rect.Min.y, node.Position.y );
			rect.Max.x = ( std::max )( rect.Max.x, end.x );
			rect.Max.y = ( std::max )( rect.Max.y, end.y );
		}
	}
	if ( !any ) {
		return Result::NotFound;
	}
	out = rect;
	return Result::Ok;
}

Result SIREditorGraphEditorModel::saveBookmark( uint32_t slot, SIREditorGraphPose pose ) noexcept
{
	if ( !isFixture() ) {
		return Result::Unsupported;
	}
	if ( slot >= 16 || !validPoint( pose.Center ) || !std::isfinite( pose.zoom ) || pose.zoom <= 0 ) {
		return Result::InvalidArgument;
	}
	m_Bookmarks[slot] = { true, pose };
	return Result::Ok;
}

Result SIREditorGraphEditorModel::restoreBookmark( uint32_t slot, SIREditorGraphPose& pose ) const noexcept
{
	if ( !isFixture() ) {
		return Result::Unsupported;
	}
	if ( slot >= 16 ) {
		return Result::InvalidArgument;
	}
	if ( !m_Bookmarks[slot].bUsed ) {
		return Result::NotFound;
	}
	pose = m_Bookmarks[slot].Pose;
	return Result::Ok;
}

Result SIREditorGraphEditorModel::copy( const Selection& selection, SIREditorGraphClipboard& out ) const noexcept
{
	if ( !isFixture() ) {
		return Result::Unsupported;
	}
	if ( !selection.nCount ) {
		return Result::InvalidArgument;
	}
	uint32_t indices[SIR_EDITOR_GRAPH_NODES]{};
	const Result selected = selectIndices( m_Data, selection, indices );
	if ( selected != Result::Ok ) {
		return selected;
	}
	SIREditorGraphClipboard value{};
	value.m_nDomain = m_nDomain;
	value.m_nProject = m_Key.nProjectEpoch;
	Data& subset = value.m_Data;
	for ( uint32_t i = 0; i < selection.nCount; ++i ) {
		subset.Nodes[subset.nNodes++] = m_Data.Nodes[indices[i]];
	}
	for ( uint32_t i = 0; i < subset.nNodes; ++i ) {
		if ( subset.Nodes[i].nGroup && indexOf( subset, subset.Nodes[i].nGroup ) == Missing ) {
			return Result::Conflict;
		}
	}
	for ( uint32_t i = 0; i < m_Data.nLinks; ++i ) {
		const SIREditorGraphLink& link = m_Data.Links[i];
		if ( indexOf( subset, link.From.nNode ) != Missing && indexOf( subset, link.To.nNode ) != Missing ) {
			subset.Links[subset.nLinks++] = link;
		}
	}
	out = value;
	return Result::Ok;
}

namespace
{
constexpr uint32_t GraphClipboardSchema = UINT32_C( 0x47525031 ); // GRP1, process-local typed clipboard.

Result clipboardStatus( HistoryResult status ) noexcept
{
	switch ( status ) {
	case HistoryResult::Ok:
		return Result::Ok;
	case HistoryResult::Unsupported:
		return Result::Unsupported;
	case HistoryResult::CapacityExceeded:
		return Result::CapacityExceeded;
	default:
		return Result::InvalidArgument;
	}
}
}

Result SIREditorGraphEditorModel::copy( const Selection& selection, SIREditorClipboard& clipboard ) const noexcept
{
	static_assert( std::is_trivially_copyable<SIREditorGraphClipboard>::value, "Clipboard payload owns its bytes" );
	SIREditorGraphClipboard value{};
	const Result result = copy( selection, value );
	if ( result != Result::Ok ) {
		return result;
	}
	return clipboardStatus(
		clipboard.copy( { SIREditorClipboardKind::ObjectValues, GraphClipboardSchema, reinterpret_cast<const uint8_t *>( &value ), sizeof( value ) } )
	);
}

Result SIREditorGraphEditorModel::paste(
	SIREditorGraphStamp target,
	uint64_t sequence,
	const SIREditorClipboard& clipboard,
	Point offset,
	SIREditorGraphReceipt& receipt
) noexcept
{
	const Result status = checkTarget( target, sequence );
	if ( status != Result::Ok ) {
		return status;
	}
	SIREditorGraphClipboard value{};
	uint32_t size = 0;
	const Result read = clipboardStatus(
		clipboard.read( SIREditorClipboardKind::ObjectValues, GraphClipboardSchema, reinterpret_cast<uint8_t *>( &value ), sizeof( value ), &size )
	);
	if ( read != Result::Ok ) {
		return read;
	}
	if ( size != sizeof( value ) ) {
		return Result::InvalidArgument;
	}
	return paste( target, sequence, value, offset, receipt );
}

Result SIREditorGraphEditorModel::paste(
	SIREditorGraphStamp target,
	uint64_t sequence,
	const SIREditorGraphClipboard& value,
	Point offset,
	SIREditorGraphReceipt& out
) noexcept
{
	const Result targetStatus = checkTarget( target, sequence );
	if ( targetStatus != Result::Ok ) {
		return targetStatus;
	}
	if ( value.m_nProject != m_Key.nProjectEpoch || value.m_nDomain != m_nDomain || !validPoint( offset ) ) {
		return Result::InvalidArgument;
	}
	const Data& subset = value.m_Data;
	if ( !subset.nNodes || !validData( subset, m_nDomain, m_Policy, UINT64_MAX ) ) {
		return Result::Conflict;
	}
	if ( subset.nNodes > SIR_EDITOR_GRAPH_NODES - m_Data.nNodes || subset.nLinks > SIR_EDITOR_GRAPH_LINKS - m_Data.nLinks ||
		 subset.nNodes + subset.nLinks > UINT64_MAX - m_nHighestId ) {
		return Result::CapacityExceeded;
	}
	Data next = m_Data;
	uint64_t highest = m_nHighestId;
	const uint32_t base = next.nNodes;
	for ( uint32_t i = 0; i < subset.nNodes; ++i ) {
		Node& copy = next.Nodes[next.nNodes++];
		copy = subset.Nodes[i];
		copy.nId = ++highest;
		copy.Position.x += offset.x;
		copy.Position.y += offset.y;
		if ( !validPoint( copy.Position ) ) {
			return Result::InvalidArgument;
		}
	}
	for ( uint32_t i = 0; i < subset.nNodes; ++i ) {
		Node& copy = next.Nodes[base + i];
		if ( copy.nGroup ) {
			copy.nGroup = next.Nodes[base + indexOf( subset, copy.nGroup )].nId;
		}
	}
	for ( uint32_t i = 0; i < subset.nLinks; ++i ) {
		SIREditorGraphLink link = subset.Links[i];
		link.nId = ++highest;
		link.From.nNode = next.Nodes[base + indexOf( subset, link.From.nNode )].nId;
		link.To.nNode = next.Nodes[base + indexOf( subset, link.To.nNode )].nId;
		next.Links[next.nLinks++] = link;
	}
	SIREditorGraphReceipt receipt{ 0, next.Nodes[base].nId, 0 };
	const Result result = publish( next, sequence, highest, receipt );
	if ( result == Result::Ok ) {
		out = receipt;
	}
	return result;
}
