# GRDG: pooled resource registry and versioned execution

## Registry and ownership

`SIRResourceGraph` owns logical identities, strong references, access permissions,
resource dependencies and representation lifetime. Initialize an empty graph with
its existing allocator, then register resources as needed:

```cpp
SIRResourceGraph graph( pAllocator );
if ( !graph.initialize() ) {
    return false;
}
// create(type, initial, destroy, context, owner, permissions);
// createFixed(type, span, owner, permissions);
```

The registry has no configured resource, version, type, edge, auxiliary, batch
or transfer capacities. Indexed pools acquire 256-entry pages on demand; page
directories grow geometrically. Live entries do not relocate. Record and version
indices remain stable while allocated; page descriptors retain generation history
when empty storage is released. The graph uses the supplied allocator and returns
`Capacity` on allocation refusal or representational limits. On 64-bit targets
logical records are 32 bytes and version entries are 48 bytes. Sparse auxiliary
records are allocated only when required. `metadataBytes()` includes resident pages,
page directories and retained sorting scratch, not payloads or owning handles.

Factory-backed registration no longer accepts a version count. Additional versions
are allocated only as needed. Fixed backing remains limited to the supplied span.
Type descriptors and transaction scratch grow dynamically. Failed registrations
retain caller ownership; failed publication leaves all reservations unchanged.

Group IDs are integers 0 through 31, assigned by the engine composition root;
there is no dynamic group registry. `SIRResourcePermissions` supplies read and
write masks to `create`/`createFixed`; `setPermission` changes them. Permissions
are checked at acquisition and when new reader leases are attached at publication.
Existing leases and reservations survive revocation. Reused plans validate active
accesses at admission instead of checking a global permission epoch.
`create` transfers ownership of the initial representation on success only.

`SIRResourcePtr<T>` owns a logical reference. `read` pins an exact immutable
representation; `write` reserves the sole writer. A factory returns independent
backing, seeded from current for a modifying write. `createFixed` registers
caller-owned contiguous preconstructed trivial objects; slot zero is initially
published. `writeFixed` uses a physical backing slot and optionally copies current.
Fixed ranges are indexed by a paged AVL tree; overlaps are rejected. Fixed
backing must outlive all graph users. Factories/destructors run outside metadata
locks and are serialized per resource. Shared callback contexts must synchronize
across resources. Factories must not mutate published data or return live aliases.

`SIRResourceReservation` identifies a pooled entry and its generation. Use
`SIRResourceWritePtr::reservation()` for raw publication/cancellation; a physical
slot number is not a reservation token. A read lease's `slot()` is a pooled entry
index, not a fixed backing index. `Busy` means a writer/callback is outstanding or fixed backing is exhausted;
`Capacity` means an allocation or representational limit was reached. Do not retry
capacity exhaustion blindly.

## Batch access and multi-frame work

`readBatch(group, requests, grants)` pins the requested versions under one shared
guard. `reserveBatch(group, requests, grants)` reserves all destinations under one
exclusive guard, constructs backing outside that guard, and finalizes the entries
under another exclusive guard. Both unwind unsuccessful admission. Outputs must
start empty. Reset each read grant (`grant = {}`) after consuming its contents.
Write grants contain raw reservation tokens, not owning RAII write pointers; the
caller must publish or cancel each reservation. Do not overwrite outstanding grants.
`publishBatch(SIRSpan<const Publication>)` validates every entry and transfer target
before publishing any of them. The publication is atomic with respect to registry
operations; individual reads outside a read batch do not form a snapshot transaction.
Duplicate publication slots and destination lease addresses are rejected with growable
sort scratch. Invalidation traverses the combined affected subgraph once and marks
reachable dependents immediately. Regeneration may be spread across later frames.

Example of processing a bounded subset of pending operations, using preallocated
caller-owned request/grant/publication arrays (error handling is required):

```cpp
const SIRResourceResult e = graph.reserveBatch( group, requests, grants );
if ( e == SIRResourceResult::Ok ) {
    // Fill staging representations; keep the grants if work spans frames.
    // Construct Publication entries with the exact handle, token and group.
    // Once all required CPU/GPU work is complete:
    // graph.publishBatch( publications );
}
graph.collect( nRetirementSteps );
```

Published versions remain readable while a writer prepares a new representation.
Only publish GPU-backed output after completion; the FrameGraph integration already
handles this through retained grants and completion timelines. The resource graph
never schedules GPU work itself. `collect(budget)` processes at most the requested
number of retirement queue steps, not a time budget: destructors may have variable
cost. There is no eager collection on read, write, release or completion. The frame
owner calls `collect(budget)` explicitly; `endFrame(budget)` and `pump(budget)`
provide a default 64-step quota per completed CPU frame (zero disables that call).
Only eligible versions enter retirement queues; a last-pin release enqueues the
exact version, which is unlinked in constant time. Fixed backing can be reused
immediately on final-pin release. Empty pages remain available for at least three
maintenance calls to avoid recurring batch allocation churn; the oldest excess pages
are then released incrementally, with one warm page per pool retained. Directory
metadata and batch scratch remain allocated until shutdown. A zero collection budget
does no work. Shared read locking and exclusive metadata transactions
replace the previous per-resource shard paths; callbacks remain independent. There
is no lock-free guarantee. The graph must outlive its users; shutdown drains pending
retirement and fails while owners, leases or reservations remain. Instances cannot
be reused after shutdown. Mapped-file `View::bytes()` returns the existing
`SIRSpan<const uint8_t, uint64_t>`; use `data()` and `size()`.

## Frame execution

Configure `SIRFrameExecutionGraph::Config` with bounded pass, access, edge,
retention and scratch capacities; pass an initialized `SIRTaskScheduler` to
use native worker/provider dispatch. Without it only CPU passes execute inline.
The system has four ownership boundaries:

- `SIRFrameExecutionPlan`: immutable declarations, hazard compilation through
  `SIRTaskGraph`, producer-reader indices, scratch placement and references.
- `SIRFrameExecutionResources`: live access grants, write publication, retained
  leases and their completion requirements. It never schedules a callback.
- `SIRFrameExecutionGraph`: one execution of a plan; activation, ready queue,
  dispatch, dependency counters, cancellation and terminal results.
- `SIRFrameExecutionRing`: admission and retirement across frame tickets,
  inter-frame hazards and history transfer.

`SIRExecutionContext` exposes the current pass's grant
slice and scratch address only. It does not refer back to the graph.
All owner
control calls must be serialized, including completion notifications. Worker
callbacks receive already admitted resource access and do not control the graph.
Provider-affine passes need a bound provider owner pumping that executor.

1. `beginFrame()` starts a new plan; obtain the writable plan with `buildPlan()`; register passes and explicit
   dependencies on that plan with `addPass` and `addDependency`. `compile()` validates permissions,
   derives edges and plans scratch. `discardFrame()` abandons an undispatched plan.
2. `execute()` launches persistent CPU work records for homogeneous normal-
   priority CPU graphs. Workers admit passes, execute callbacks, publish outputs
   and release successors through atomic prerequisite counters. A worker can
   continue directly into the first newly ready successor; additional ready
   passes enter the bounded MPMC queue. Mixed-priority, provider-affine and
   raw simulation plans use native scheduler task handles. All dispatch modes
   share admission, callback completion, publication and dependency release. External fence
   tracking and record bookkeeping remain synchronized. `Deferred` means outstanding tasks, reservations,
   provider completions or retention capacity; continue pumping and retry.
   Failure suppresses dependent callbacks; independent branches can finish.
3. `endFrame()` succeeds only after all passes reach terminal states. The plan
   retains resource references until replaced or destroyed.
4. On recurring frames, `beginFrame(true)` reuses topology and storage. Update
   callback contexts with `bindPass(id, function, context)` before executing. Change topology by
   starting a new plan. Callback contexts and names must remain valid while used.

Access declarations:

- `read<T>(h)` reads latest at the compiled hazard point; a numeric version
  requests an existing published or leased version at acquisition time.
- `snapshot<T>(h)` pins the frame-entry version at first execution, before writers
  dispatch. Optional numeric version selects an existing representation.
- `readProduced<T>(h, producerPass)` acquires the producer's exact version
  atomically with its publication. An explicit producer edge is added. A later
  writer may run while this reader retains the earlier version.
- `write<T>(h, factory, context, modify)` reserves a distinct writable version.
  `writeFixed<T>(h, modify)` declares the corresponding fixed-backing write.
  Writers to the same logical resource serialize; distinct resources may have
  simultaneous writers. No per-phase administrative permission mutation is needed.

Scratch declarations (`m_scratchBytes`, `m_scratchAlignment`, up to 64-byte alignment)
use Core's lifetime planner and an initialization-allocated backing block.
`scratch()` is valid only during the callback. Physical aliases acquire explicit
ordering edges; external devices must never retain callback scratch addresses.

## Completion domains

A callback declares resource retention with `retainUntil(accessIndex, domain,
value)`, or `retainForGPU` for Graphics. Supported domains: Graphics, Compute,
Transfer, Physics, Streaming and Audio. `complete(domain, value)` advances a
monotonic completion value; `completeGPU` remains the Graphics convenience API.
External read leases move to a bounded retention pool independent of CPU frame
retirement. Per-domain ordered queues index both retained readers and deferred
write publication. Only signaled requirements and retention-capacity waiters
are reconsidered on completion, rather than scanning all deferred writes on
every execution pump. Writes (including failed writes) remain reserved until all declared
external completions arrive, so publication/cancellation cannot occur while an
external consumer still uses backing storage. Consumers of such outputs wait.
Signal completion only after the provider actually finishes; API-specific memory
visibility/barriers remain the provider's responsibility. The caller must drain
all external work and frames before destroying the frame graph.

## Page-level copy-on-write storage

`SIRResourcePagePool` is a bounded backing factory for large/sparse resources.
Initialize a physical-page capacity, virtual page count, power-of-two page size
(at least 64 bytes) and snapshot capacity. `create()` produces an empty snapshot;
register it with `SIRResourceGraph::create` and `SIRResourcePagePool::destroy`.
Use `SIRResourcePagePool::factory` for subsequent GRDG writes. New snapshots share
unchanged physical pages using Core page tables. `Snapshot::writePage` copies only
a shared dirty page; `readPage` returns null for unmapped pages; `discardPage`
removes a mapping. Capacity failures return null/false, with no heap growth.
Only the exclusive writer may mutate its snapshot. The backing pool must outlive
all its snapshots; use statistics for active/peak pages and copied bytes.
Full-representation and external-resource factories remain supported through the
existing generic factory API. No automatic VFS/streaming cache integration is
required by the pool itself.

## Multiple frame contexts and timeline ownership

Initialize `SIRFrameExecutionRing` with a shared registry, allocator, timeline,
per-context graph configuration and fixed context count. The ring is the sole
control-plane owner. `beginFrame` admits a request subject to presentation
backpressure and returns a ticket. Register a plan through `getGraph(ticket)`
while Building; do not keep or use that graph pointer after `submit`. `pump`
dispatches compatible plans and publishes timeline frames in ticket order.
`getResult` reports a terminal result only once the ticket retires; `release`
returns its context to the free set. To reuse topology, record `getContextIndex`
before release and request that exact context with `m_reuse=true`.

Alternatively, compile a root `SIRFrameExecutionGraph` during initialization
and pass it to `initializeShared` on another graph or the frame ring. The root plan
retains immutable topology, access declarations, producer-reader maps and
conflict metadata. Borrowers own callback bindings, grants, counters, queues,
leases and scratch. The graph owning the root plan must outlive every borrower and cannot rebuild
until they are destroyed. A shared ring automatically reuses that topology
in every admitted context. Rebind any frame-specific callback context before
submission; never modify a binding while its frame executes.

Disjoint resource domains can execute across contexts simultaneously. Conflicting
implicit resource versions, fixed simulation steps and legacy raw simulation
passes are conservatively ordered. Use `SIRFrameExecutionPlan::addSimulationPass` to register existing
Core simulation callbacks into a frame graph; this shares the task graph and
executor rather than submitting an independent simulation batch. The older
standalone simulation API remains available for clients not using the GRDG.
Failed frames do not publish timeline ticks; successful side effects from
independent callbacks are not automatically rolled back. Use graph-owned
versioned resources for transactional state and avoid irreversible effects in
callbacks which can fail. The ring forwards external completion values to every
context; all leases must drain before destruction.

## Scheduler configuration

`SIRTaskSchedulerConfig::nWorkerStackBytes` optionally selects an OS stack
reservation per worker. Zero retains platform defaults. Size the stack for the
worst-case callback and diagnostic requirements, not the synthetic workload.
`getStats` reports requested metadata bytes, embedded scheduler size and explicit
stack reservation request; combine with memory-manager and OS statistics for
actual commitment and residence. These counters are distinct, not additive.
CPU ingress uses Core bounded MPMC queues (one per priority) and worker-owned
work-stealing deques. Compiled records also have a worker-local deque. Dynamic
tickets carry a generation and are atomically claimed against cancellation;
bounded overflow and provider queues still use intrusive spin-locked lists.
Dynamic task-slot allocation, completion/dependency mutation and provider
coordination retain a mutex; compiled CPU completion does not. Configure
`nCpuIngressCapacity`, `nWorkerQueueCapacity` and `nCompiledCapacity` at init.
`nIdleSpinMinimum`/`nIdleSpinMaximum` bound adaptive spin before sleeping,
`nStealBatch` bounds additional steals and `pWorkerLocalityGroups` supplies
optional locality groups copied at initialization (not OS affinity).
`Config::m_workerSpinLimit` bounds a frame worker batch's idle retention.
These settings trade latency, CPU activity and fixed metadata consumption.

`waitForCPU` is an optional blocking owner wait for CPU completions; do not use
it for work requiring further owner/provider progress. For short nonblocking
CPU jobs, `Config::m_ownerAssistsCPU` permits the owner to execute ready CPU
jobs from the shared scheduler. Enable only when all such scheduler callbacks
are safe on the owner and cannot wait for additional owner-controlled work.

## Specialized backing policies

`SIRResourceDeltaPool<T>` uses a bounded page-COW snapshot for trivially-copyable
records, per-record validity and a fixed dirty-index list. `set`, `erase`,
`read` and `changes` operate on a single snapshot. Each child records changes
relative to its immediate parent; repeated updates to a record consume one
change slot. Exhaustion rejects the mutation. Use its factory/destroy hooks
with the regular GRDG lease and version protocol. This is a record-delta policy
with materialized page snapshots, not a replay-only log.

`Access::exclusive<T>(state, key, mode)` declares caller-owned, nonversioned
CPU state. The canonical task-graph key must have the high bit set and uniquely
identify the storage across all passes and contexts. The graph orders hazards;
access the data only during the callback and keep its address and lifetime
stable across plan reuse. External state cannot acquire GPU/provider leases.
This policy has no rollback or immutable historical version.

`SIRResourceMappedFilePool` reserves a bounded number of mapping slots and a
page-rounded mapping budget. Obtain a read-only file through the VFS; pass a
borrowed `SIRVFSFile` and exact range to `create` or the replacement factory.
Native files support read-only OS views with no payload copy. The file must not
change or be truncated until the last representation retires. Native views
remain valid after the original file handle is closed; map/unmap are streaming
operations, not per-frame allocation-free CPU hot paths. Mapping bytes are
virtual ranges, not actual resident RAM. Unmapped backends deny the operation;
pack mapping requires the actual pack implementation and is not supplied here.

### Initialization-time storage choice

`SIRResourceStoragePlanner::select(profile, plan)` chooses fixed rings for
whole-overwrite or dense data, page-COW for a bounded sparse live-page budget,
and delta records when a change list is required. It returns the physical and
virtual page capacities and payload reservation. The declared additional live
page bound must cover all simultaneously retained snapshots and the staging
writer, including nonconsecutive retained generations. Unknown sparsity uses
the full worst case; pool metadata, alignment and snapshot objects are not
included in the payload reservation. The caller instantiates the selected
strongly typed pool/view at initialization; the planner does not change a live
resource's C++ representation type or automatically migrate it. Existing native
file mapping, immutable/external backing and exclusive CPU state retain their
explicit access contracts.

### Alpha execution controls

All executor kinds share the frame's atomic dependency counters. Normal-priority
CPU-only plans retain the persistent worker-batch path. Mixed-priority and
provider-affine plans use scheduler terminal notifications, including the real
acknowledgement of a pending raw simulation callback. Main and provider owners
must still pump their own queues. The frame context and raw callback context must
outlive delivery and handle reclamation.

- `cancelFrame()` requests cancellation, then `execute()` drains until terminal.
  `Cancelled` does not roll back already published versions or exclusive mutable
  CPU state. External staging writes are discarded after their declared fences.
- A busy writer subscribes to the resource revision instead of retrying on each
  pump. `Config::m_enableReadinessWait` enables `waitForReadiness(milliseconds)`
  for the control-plane owner; it wakes on a relevant resource signal. Pump the
  graph after a signal. Never block the owner if a provider needs that thread.
- `Access::readPrevious<T>()` binds the immediate predecessor ticket's exact
  published output (ticket 1 binds the initial current version). Shared ring
  plans enable history automatically; nonshared plans opt in with
  `Config::m_crossFrameVersions`. Declare a writer for each history resource in
  each producing plan. A missing predecessor output fails rather than silently
  substituting the latest value. The ring holds an export pin until the successor
  binds its own lease, and writers remain ordered across ticket boundaries.
- `Access::exclusiveRange()` describes a bounded byte interval within a stable
  CPU-only region. Use `readRange()` or `writeRange()` inside the callback. All
  declarations for a canonical external key must use the same base and extent;
  independently registered regions must not alias. Versioned writes still own
  their entire staging representation.
- `setPassEnabled()` changes frame-context activation before dispatch. Passes
  are required by default; `m_bCullable` opts into backward reachability culling.
  Inactive passes never enter the ready queue. Ordering is contracted into a
  cached, bounded schedule; dense graphs use inline propagation through inactive
  ordering junctions without scheduling callbacks. An
  active exact-version consumer with a disabled producer rejects the frame.
- `SIRFrameExecutionPlan::setProducer()` associates a declared write with invalidation-driven execution
  at frame preparation. The producer clears only the invalidation revision it
  observed at admission. New invalidation remains dirty for a subsequent frame.
- `Config::m_profilePasses` enables preallocated timing records and ring timing;
  query `getPassStats()` and `getCriticalPathNs()` after retirement. The latter
  is a longest ready-to-terminal weighted DAG path, not CPU utilization. The
  scheduler's `m_profileWorkers` enables worker busy, sleep, lifetime and
  wake-to-work totals. Registry and pool snapshots report occupancy and capacity
  failures using their existing synchronization. All timing is disabled by
  default; the graph allocates timing records only when enabled.

## Direct callbacks and compact execution data

Register a plain `SIRFrameExecutionPass` containing a callback, caller-owned
context, and execution policy. The callback receives `SIRExecutionContext&`
and `void *`; no base class, object adapter or secondary callback is needed.
`bindPass(id, function, context)` checks the exact compiled function before
changing the context in an undispatched frame. The plan contains immutable
contiguous pass records and compiled accesses; factories and external ranges
use separate auxiliary payload records. A topology-only `SIRTaskGraph` retains
hazards and dependency edges but reserves no native task-batch metadata.
Runtime pass state is indexed by pass ID. Scheduler transport records carry
callback identity only where native submission requires it.
See `Rendering/Frame/README.md` for a direct renderer registration example.

### Const-correct execution grants

Published versions enter the execution context through `const void *` read
grants. A write grant contains a separate mutable staging address. Publication
only transfers the staging address to producer-bound readers by implicit
conversion to a const pointer, after successful publication. The mode and type
checks remain in effect for typed accessors, and byte ranges have distinct read
and write access paths. `write()`, `writeRange()` and `scratch()` require a
mutable execution context. Pass callbacks already receive one.
