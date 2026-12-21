/* MPL-2.0; see repository LICENSE. */
#include "SIREditorImGuiDomainFixture.h"
#include <algorithm>
#include <cstring>

namespace
{
SIREditorPersistenceResult apply(
	void *context,
	SIREditorDocumentKey key,
	SIREditorHistoryOperation op,
	uint64_t rev,
	const uint8_t *bytes,
	uint32_t length,
	uint64_t *result
) noexcept
{
	SIREditorImGuiDomainFixture& fixture = *static_cast<SIREditorImGuiDomainFixture *>( context );
	if ( key.nDocumentId == 2 ) {
		return fixture.Graph.applyHistory( key, op, rev, bytes, length, result );
	}
	return fixture.Properties.applyHistory( &fixture.Properties, key, op, rev, bytes, length, result );
}

uint64_t next( void *context ) noexcept
{
	uint64_t& sequence = static_cast<SIREditorImGuiDomainFixture *>( context )->sequence;
	return sequence == UINT64_MAX ? 0 : ++sequence;
}

uint64_t sceneRevision( void *context ) noexcept
{
	return static_cast<SIREditorImGuiDomainFixture *>( context )->Properties.view().nRevision;
}
}

bool SIREditorImGuiDomainFixture::initialize( uint64_t project, SIREditorImGuiDomainBindings& bindings ) noexcept
{
	epoch = project;
	if ( Graph.historyPayloadBytes() > SlotBytes ) {
		return false;
	}
	for ( uint32_t i = 0; i < Capacity; ++i ) {
		Entries[i].pForward = Payloads[i][0];
		Entries[i].pInverse = Payloads[i][1];
		Entries[i].nPayloadCapacity = SlotBytes;
	}
	if ( Journal.initialize( { Entries, Capacity, project, this, apply } ) != SIREditorPersistenceResult::Ok ) {
		return false;
	}
	SIREditorFixturePropertyObject objects[3]{};
	for ( uint32_t i = 0; i < 3; ++i ) {
		Fields[i][0] = { { 1, 1, SIRPropertyKind::PropertyReal64, SIREditorPropertyUnit::Meters, 3 },
			1,
			"Position",
			SIREditorPropertyData::real( double( i ) * 2 ),
			{},
			true,
			true };
		Fields[i][1] = { { 1, 2, SIRPropertyKind::PropertyBool, SIREditorPropertyUnit::None, 1 }, 1, "Visible", { { 1 } }, { { 1 } }, true, true };
		objects[i] = { i + 1, Fields[i], 2 };
	}
	if ( Properties.initialize( { project, 1 }, 1, objects, 3 ) != SIREditorPersistenceResult::Ok ||
		 Graph.initializeFixture( { project, 2 }, 1, SIREditorGraphCyclePolicy::Reject, Journal ) != SIREditorServiceResult::Ok ||
		 Viewport.initializeFixture( project, 1, 1 ) != SIREditorServiceResult::Ok ||
		 Samples.initialize( project, SampleRows, SIR_EDITOR_DIAGNOSTIC_KIND_COUNT ) != SIREditorDiagnosticResult::Ok ) {
		return false;
	}
	Template.nType = Template.nDomain = 1;
	std::memcpy( Template.szLabel, "Operation", sizeof( "Operation" ) );
	Template.nPins = 2;
	Template.Pins[0] = { 1, SIREditorGraphDirection::Input, false };
	Template.Pins[1] = { 1, SIREditorGraphDirection::Output, true };
	SIREditorDiagnosticRow event{};
	event.nId = 1;
	event.eKind = SIREditorDiagnosticRowKind::HistoryEntry;
	event.eSeverity = SIREditorDiagnosticSeverity::Info;
	std::memcpy( event.szLabel, "Opened editor fixture", sizeof( "Opened editor fixture" ) );
	std::memcpy( event.szCategory, "Editor", sizeof( "Editor" ) );
	SIREditorDiagnosticSample sample{ project, 1, 0, 0, SIREditorDiagnosticClock::Unavailable, SIREditorDiagnosticCoverage::Complete };
	if ( Samples.publish( SIREditorDiagnosticKind::History, sample, &event, 1 ) != SIREditorDiagnosticResult::Ok ||
		 Diagnostics.initialize( Samples.provider() ) != SIREditorDiagnosticResult::Ok ) {
		return false;
	}
	bindings = { &Inspector, &Graph, &Viewport, &Diagnostics, this, next, sceneRevision, &Template };
	return true;
}

void SIREditorImGuiDomainFixture::updateBounds( uint32_t selected ) noexcept
{
	const uint64_t revision = Properties.view().nRevision;
	if ( revision == lastSceneRevision && selected == lastSelection ) {
		return;
	}
	SIREditorViewportBounds scene{}, selection{};
	for ( uint32_t i = 0; i < 3; ++i ) {
		if ( Fields[i][1].Value.Lanes[0] == 0 ) {
			continue;
		}
		const SIREditorPropertyData& p = Fields[i][0].Value;
		const SIREditorViewportBounds node{ { p.component( 0 ) - 0.5, p.component( 1 ) - 0.5, p.component( 2 ) - 0.5 },
			{ p.component( 0 ) + 0.5, p.component( 1 ) + 0.5, p.component( 2 ) + 0.5 },
			true };
		if ( selected == i + 1 ) {
			selection = node;
		}
		if ( !scene.bValid ) {
			scene = node;
			continue;
		}
		scene.Min = { std::min( scene.Min.x, node.Min.x ), std::min( scene.Min.y, node.Min.y ), std::min( scene.Min.z, node.Min.z ) };
		scene.Max = { std::max( scene.Max.x, node.Max.x ), std::max( scene.Max.y, node.Max.y ), std::max( scene.Max.z, node.Max.z ) };
	}
	if ( Viewport.setFixtureBounds( Viewport.target(), selection, scene ) == SIREditorServiceResult::Ok ) {
		lastSceneRevision = revision;
		lastSelection = selected;
	}
}
