# Rendering FrameGraph

`SIRRenderFrameGraph` replaces the old renderer-to-GRDG registration adapter.
It is a small rendering-specific organizer, based on Yuriy O'Donnell's GDC 2017
presentation [FrameGraph: Extensible Rendering Architecture in Frostbite](https://www.gdcvault.com/play/1024612/FrameGraph-Extensible-Rendering-Architecture-in),
particularly slides 15-29 and 30-33. The [presentation slides](https://www.slideshare.net/slideshow/framegraph-extensible-rendering-architecture-in-frostbite/72795495)
show per-frame setup, resource versions, output-driven liveness, allocation
lifetimes, and ordinary rendering callbacks. The fixed capacities and the
in-place version restriction below are SIR design decisions, not Frostbite claims.

## Setup, compile, execute

One recording owner constructs the frame in execution order. The graph holds
32 passes, 64 logical resources, 128 resource versions and 256 accesses in fixed
arrays. No task scheduling or CPU/GPU fence polling is performed here. Calls
are non-reentrant; callbacks must not mutate or reset the graph. A graph and its
frame-local handles must not be used concurrently. Callback data and names
remain caller-owned through recording. `beginFrame()` discards CPU planning
metadata, not native resources or outstanding GPU work. Every setup result must
be checked; on failure abandon that frame's setup.

```cpp
// recordGeometry, recordLighting, recordPresent and prepareResources are
// ordinary renderer functions matching SIRRenderFrameFunction.
SIRRenderFrameGraph graph;
graph.beginFrame();

const SIRRenderFrameHandle backbuffer = graph.importResource( nBackbufferId );
if ( backbuffer == SIR_RENDER_FRAME_INVALID ) {
    return false;
}
if ( !graph.addPass( "Geometry", recordGeometry, pRenderer ) ) {
    return false;
}
const SIRRenderFrameHandle gbuffer = graph.create( gbufferDesc, COLOR_WRITE );
if ( gbuffer == SIR_RENDER_FRAME_INVALID ) {
    return false;
}
if ( !graph.addPass( "Lighting", recordLighting, pRenderer ) ) {
    return false;
}
if ( !graph.read( gbuffer, SHADER_READ ) ) {
    return false;
}
const SIRRenderFrameHandle hdr = graph.create( hdrDesc, COLOR_WRITE );
if ( hdr == SIR_RENDER_FRAME_INVALID ) {
    return false;
}
if ( !graph.addPass( "Present", recordPresent, pRenderer ) ) {
    return false;
}
if ( !graph.read( hdr, SHADER_READ ) ) {
    return false;
}
const SIRRenderFrameHandle output = graph.write( backbuffer, COLOR_WRITE );
if ( output == SIR_RENDER_FRAME_INVALID ) {
    return false;
}
return graph.exportResource( output ) && graph.compile() &&
       graph.execute( pCommands, prepareResources, pBackend );
```

The usage bits and resource descriptors are provided by the eventual RHI;
these example constants are illustrative. A concrete renderer pass can expose
its `execute(const SIRRenderFrameContext&, void*) noexcept` as a static member
or use an ordinary function. No inheritance, wrapper, or object adapter.
The recording callback reads its declared access slice, resolves the logical
resource to an imported ID or planned slot, and issues ordinary RHI commands.
The optional renderer-wide submission operation belongs outside this graph.

### Resource semantics

- `importResource()` imports a nonzero, unique, externally owned native ID.
- `create()` declares a transient output and its allocation requirements.
- `read()` declares a dependency on the producer of the current version.
- `write()` declares a full overwrite and returns a new version; a discarded
  predecessor need not execute. `write(..., true)` declares a preserving write
  (read-modify-write), making the previous producer necessary.
- Versions of a logical resource refer to the same physical backing. An older
  version cannot be declared after its replacement. A pass may access one
  logical resource once (combine usage bits or use a preserving write).
- `exportResource()` marks a current version as externally required; no later
  overwrite of that logical resource is allowed in the same setup. Passes
  with other side effects, such as presentation, can opt in via `addPass`.
- Compile traces inputs backward from exports and side effects using one
  32-bit pass mask. No callbacks from culled branches are executed. Ordering is
  the declared pass order; full-overwrite dependencies need not keep dead
  producers alive. `resources()`/`slots()` expose the plan; `resource(handle)`
  resolves a current handle after compile. Handles expire on `beginFrame()`.
- Live accesses determine first/last pass and required usage. A greedy planner
  assigns equal-size/alignment/compatibility-key resources with nonoverlapping
  lifetimes to reusable slots. Exports remain live to the end of recording.
  Compatibility key zero prevents reuse; other keys must be backend-defined
  equivalence classes for allocation compatibility. Culled transients have
  no slot. Resource/slot indices are not actual native handles.

### Backend contract

`execute()` invokes `prepareResources` before each live pass and then invokes
that pass's actual recording function once. The backend realizes the planned
allocations, validates combined usage flags, binds external IDs, and records
native resource-state, visibility, ownership and aliasing barriers. If the
backend cannot safely reuse a slot, it must use separate physical allocations
or reject recording. A callback failure aborts recording; no retry on a
partially recorded command stream. The caller discards that stream. Exported
native resources must remain retained for their actual GPU lifetime, including
fences and any outside consumers. A graph reset is not a GPU synchronization.

This isolated archive contains no RHI or renderer build composition root.
Only a single ordered graphics/compute recording timeline is implemented;
actual async compute queue synchronization and lifetime extension from slides
30-33 require the RHI, and are not simulated by CPU jobs. Whole-resource
accesses are supported; subresource views and MoveSubresource are not yet
implemented. No actual GPU allocations, barriers or submission are claimed.

The engine's existing `SIRFrameExecutionGraph`, resource graph, frame ring and
scheduler remain available for engine-wide SWMR work. The renderer may be one
ordinary scheduled callback in that system; its internal GPU passes use this
render graph rather than individually reserving GRDG versions or CPU tasks.
