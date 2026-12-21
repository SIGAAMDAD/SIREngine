/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://www.mozilla.org/MPL/2.0/.
===========================================================================
*/

#ifndef __SIR_EDITOR_DIAGNOSTICS_TYPES_H__
#define __SIR_EDITOR_DIAGNOSTICS_TYPES_H__

#include <Core/Jobs/SIRTaskTypes.h>
#include <Core/VFS/SIRVFSPath.h>

enum class SIREditorDiagnosticKind : uint8_t
{
	ResourceGraph,
	Leases,
	Scheduler,
	MemorySegments,
	Allocators,
	GpuMemory,
	Shaders,
	RenderPasses,
	RenderTargets,
	VirtualPages,
	CVars,
	History,
	Count
};

constexpr uint32_t SIR_EDITOR_DIAGNOSTIC_KIND_COUNT = static_cast<uint32_t>( SIREditorDiagnosticKind::Count );
constexpr uint32_t SIR_EDITOR_DIAGNOSTIC_MAX_ROWS = 64;

[[nodiscard]] constexpr uint32_t sirEditorDiagnosticKindBit( SIREditorDiagnosticKind eKind ) noexcept
{
	const uint32_t nIndex = static_cast<uint32_t>( eKind );
	return nIndex < SIR_EDITOR_DIAGNOSTIC_KIND_COUNT ? 1u << nIndex : 0;
}

enum class SIREditorDiagnosticResult : uint8_t
{
	Ok,
	Unavailable,
	InvalidArgument,
	InvalidState,
	CapacityExceeded,
	Stale,
	NotFound,
	Forbidden,
	Busy,
	ProviderError
};

enum class SIREditorDiagnosticSource : uint8_t
{
	Unavailable,
	Fixture,
	Live
};
enum class SIREditorDiagnosticClock : uint8_t
{
	Unavailable,
	CpuMonotonic,
	GpuMonotonic,
	Utc
};
enum class SIREditorDiagnosticCoverage : uint8_t
{
	Unavailable,
	Partial,
	Complete
};

struct SIREditorDiagnosticSample
{
	uint64_t nProjectEpoch{};
	uint64_t nRevision{};
	uint64_t nSampleNanoseconds{};
	uint64_t nWindowNanoseconds{};
	SIREditorDiagnosticClock eClock{};
	SIREditorDiagnosticCoverage eCoverage{};
};

enum class SIREditorDiagnosticRowKind : uint8_t
{
	Resource,
	Task,
	Dependency,
	Lease,
	Worker,
	MemorySegment,
	Allocator,
	GpuHeap,
	ShaderVariant,
	RenderPass,
	RenderTarget,
	VirtualPage,
	CVar,
	HistoryEntry
};

enum class SIREditorDiagnosticMetricKind : uint8_t
{
	None,
	Reserved,
	Committed,
	AllocationCount,
	Fragmentation,
	Budget,
	ResidentBytes,
	Duration,
	Readers,
	CompletedWork,
	TotalWork
};

enum class SIREditorDiagnosticUnit : uint8_t
{
	None,
	Count,
	Bytes,
	BasisPoints,
	Nanoseconds
};
enum class SIREditorDiagnosticValueState : uint8_t
{
	Unavailable,
	Measured,
	Estimated
};

struct SIREditorDiagnosticMetric
{
	SIREditorDiagnosticMetricKind eKind{};
	SIREditorDiagnosticUnit eUnit{};
	SIREditorDiagnosticValueState eState{};
	uint64_t nValue{};
};

enum class SIREditorDiagnosticLeaseAccess : uint8_t
{
	Unavailable,
	None,
	Read,
	Write
};
enum class SIREditorDiagnosticResidency : uint8_t
{
	Unavailable,
	Nonresident,
	Streaming,
	Resident
};
enum class SIREditorDiagnosticSeverity : uint8_t
{
	Trace,
	Info,
	Warning,
	Error,
	Fatal,
	Count
};

// Renderer-owned handles must be checked against the renderer's current
// generation at draw time. A default handle denotes unavailable preview.
struct SIREditorDiagnosticTexture
{
	uint32_t nSlot{ UINT32_MAX };
	uint32_t nGeneration{};
};

struct SIREditorDiagnosticRow
{
	uint64_t nId{};
	uint64_t nSourceId{};
	uint64_t nTargetId{};
	uint64_t nBackingRevision{};
	uint64_t nWriterId{};
	uint32_t nOrder{};
	SIREditorDiagnosticRowKind eKind{};
	SIREditorDiagnosticLeaseAccess eLeaseAccess{};
	SIREditorDiagnosticResidency eResidency{};
	SIREditorDiagnosticSeverity eSeverity{};
	SIRTaskState eTaskState{};
	bool bReadOnly{ true };
	SIREditorDiagnosticMetric Metrics[4]{};
	SIREditorDiagnosticTexture Texture{};
	SIRVFSPath Resource{};
	char szLabel[64]{};
	char szCategory[32]{};
	char szText[160]{};
};

struct SIREditorDiagnosticHistoryFilter
{
	uint32_t nSeverityMask{ UINT32_MAX };
	SIRStringView Category{};
	SIRVFSPath Resource{};

	[[nodiscard]] bool matches( const SIREditorDiagnosticRow& row ) const noexcept;
};

// A typed request to the CVar authority. It receives a variable ID and value
// separately. It must validate permissions and the current revision again.
struct SIREditorDiagnosticAction
{
	uint64_t nProjectEpoch{};
	uint64_t nExpectedRevision{};
	uint64_t nTargetId{};
	uint64_t nSequence{};
	char szValue[160]{};
};

struct SIREditorDiagnosticCapabilities
{
	SIREditorDiagnosticSource eSource{};
	uint32_t nSnapshotKinds{};
	bool bSetCVar{};
};

#endif
