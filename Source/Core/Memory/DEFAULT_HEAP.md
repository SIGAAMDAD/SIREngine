# Process-wide default general heap

`getDefaultHeap()` returns the same `SIRGeneralHeap` instance throughout the process when Core is linked once. `getDefaultAllocator()` returns its stable `SIRContainerAllocator` descriptor. Neither creates a second memory-manager reservation or falls back to CRT allocation.

## Startup and lifetime

1. Initialize SIMD and the process `SIRMemoryManager` as usual.
2. Create the default heap's small, medium and large segments within that existing reservation, in `MemoryDomainCore`. Allocate the segment sizes and commit limits from the engine's memory profile; the default heap does not choose a budget. Initialize the backing allocators using those segments.
3. Fill the existing `SIRGeneralHeapConfig` with those live backends and segments. Call `getDefaultHeap().init(config)` once before starting worker threads or constructing objects that need dynamic storage. Do not continue engine startup if initialization fails. The heap's facade is process-wide; the supplied manager and backing allocators must remain alive until shutdown.
4. Workers may attach/detach via the heap's existing thread-lifecycle APIs. Initialization and shutdown are composition-root operations, not concurrent with allocation/free. Release all allocations and retire workers before shutdown; retain the original heap until all weak control blocks and other allocator users have been released. Detach attached workers before shutting down the backends. Call `getDefaultHeap().shutdown()` and check its result, then shut down the backing allocators and memory manager in that order.

The descriptor and facade may be obtained before startup. Fallible allocations through the default return failure until the heap is configured, and after it is shut down. Inline-only operations still work without backing allocation. No allocation is migrated when the heap is initialized. Do not destroy or reconfigure the backing manager while allocations are live. No engine-wide `new`/`delete` overrides are installed.

For a normal configuration with compact buckets, TLSF and page runs, the existing config can be filled as follows after all three backends have been initialized:

```cpp
SIRGeneralHeapConfig config{};
config.pSmall = &small;
config.pSmallSegment = pSmallSegment;
config.pTLSF = &medium;
config.pMediumSegment = pMediumSegment;
config.pPageRuns = &large;
config.pLargeSegment = pLargeSegment;
config.nSmallMaximumBytes = small.getMaximumBytes();
config.nLargeMinimumBytes = 4096;
config.bUseTLSF = true;
config.bUsePageRuns = true;

if ( !getDefaultHeap().init( config ) ) {
    return false;
}
```

The 64 KiB routing threshold in the example is illustrative, not a fixed engine policy. The full configuration remains explicit so subsystems can share the manager's reservation and budget accounting.

## Default allocation

```cpp
SIRVector<int> values;
SIRString text( "Example" );
SIRHashMap<uint32_t, uint32_t> mapping;
SIRSharedPtr<MyObject> pShared = SIRMakeShared<MyObject>( constructorArg );
SIRLocalSharedPtr<MyObject> pLocal = SIRMakeLocalShared<MyObject>();
SIRUniquePtr<MyObject> pUnique = SIRMakeUnique<MyObject>();
```

All heap-backed owning containers, including sequences, associative containers, adaptors, bit vectors, graphs, page tables, concurrent structures and specialized integer caches, use `getDefaultAllocator()` when the allocator argument is omitted. Initialization, capacity and budget arguments remain explicit. Inline vectors spill into the default heap when necessary. Fixed-capacity and non-owning containers need no heap; `SIRVirtualVector` retains its virtual reservation or explicit memory-segment backing. Internal storage helpers receive the owning container's allocator explicitly.

An explicit allocator still overrides the default. Explicit null allocator arguments retain their prior nonallocating meaning. The shared factories also accept `SIRGeneralHeap&` directly or the original `SIRSharedAllocationCallbacks`. The unique factories retain their existing explicit allocator/deleter overloads. To construct a type whose first constructor argument itself is a heap/callback descriptor (or allocator pointer for unique ownership), supply the desired allocator explicitly before that argument.

The `SIRTryMake*` factories return false on allocation failure without replacing an existing output. Checked `SIRMake*` factories assert on allocation failure. Shared ownership retains the original heap context through the last weak owner; the context is internal to normal default calls. Container layouts, explicit allocation callbacks and reference-count layouts are unchanged.

## Smart pointer fallback contracts

Include `Core/Memory/Pointers/SIRPointerFallback.h` for the optional owning alternatives.

- `SIRTryMakeUnique` and `SIRTryMakeShared` use the initialized default heap. Explicit `SIRTryMakeUniqueInHeap`, `SIRTryMakeSharedInHeap`, and `SIRTryMakeUniqueArrayInHeap` use the supplied heap. `SIRTryMakeUniqueWithFallback`, `SIRTryMakeUniqueArrayWithFallback`, and `SIRTryMakeSharedWithFallback` try the primary then the fallback, only if both are initialized and belong to the same manager and domain. The successful allocation's actual heap is retained by the owner. A shared block's heap must outlive all weak references.
- `SIRPoolOrHeapPtr<T>` is a distinct owning pointer: `SIRTryMakePoolOrHeap` tries the pool then the compatible heap. The ordinary pool pointer retains its original layout and release API.
- `SIRArenaOrHeapPtr<T>` and `SIRFrameOrHeapPtr<T>` use `SIRTryMakeArenaOrHeap` and `SIRTryMakeFrameOrHeap`. The borrowed arm keeps the original epoch/generation contract; the owning heap arm survives reset/epoch completion and must be destroyed explicitly. They are move-only and do not migrate expired borrowed allocations. A frame must have an admitted active epoch, and the backing segment and fallback heap must share a manager/domain. Do not use an owning fallback to circumvent frame/GPU retirement rules.
- `SIRTryMakeIntrusiveInHeap` and `SIRTryMakeComInHeap` require an engine-owned object whose constructor accepts the heap and establishes one initial reference. Its intrusive release hook or COM-compatible `Release` must destroy and return the object to that same heap. External COM interfaces must still be created by their provider; no generic COM allocation is assumed.
- `SIRTryMakeDeferredInHeap` and `SIRTryMakeDeferred` construct new objects from the selected heap and preserve retirement semantics. `SIRTryMakeFenceRetiredInHeap` and `SIRTryMakeFenceRetired` require the actual provider completion API. Failed replacement destroys only the never-published new object. Retirement queues must outlive their owners and have sufficient capacity; they cannot be replaced with immediate destruction when full.
- Non-owning, relative, weak, hazard and RCU pointers do not acquire backing storage on access or promotion. `SIRTryMakeUniqueArrayInHeap` can provision hazard records, RCU reader records or retirement entry arrays at initialization. Their domain/queue must be destroyed before the backing owner. Keep record capacity bounded; no per-acquisition allocation fallback.
- Default/explicit heap array deleters retain the element count. Adopt or replace raw arrays only with the correct count and heap via the explicit deleter; do not reset an array to an unrelated raw address using a stale count.
- All heap and specialized allocator lifetimes must exceed their owners. Explicit allocation factories may commit pages; the router's optional frame-phase policy controls only calls through that router. Do not call general heap factories from a phase that forbids arbitrary allocation.
