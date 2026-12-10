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
config.nLargeMinimumBytes = 65536;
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
SIRUniquePtr<MyObject, SIRAllocatorDeleter<MyObject>> pUnique = SIRMakeUnique<MyObject>();
```

The ordinary STL-style heap-backed sequences, associative containers, adaptors, packed bit vector, string and callable storage default to the descriptor when their allocator argument is omitted. Existing default inline-vector construction can now spill into the default heap. Fixed-capacity types still need no heap. Specialized subsystem storage (graphs, page tables, concurrent structures, streaming and specialized integer caches) continues to require its existing explicit allocation configuration, and may elect to use `getDefaultAllocator()`.

An explicit allocator still overrides the default. Explicit null allocator arguments retain their prior nonallocating meaning. The shared factories also accept `SIRGeneralHeap&` directly or the original `SIRSharedAllocationCallbacks`. The unique factory retains its explicit allocator-pointer overload. To construct a type whose first constructor argument itself is a heap/callback descriptor (or allocator pointer for unique ownership), supply the desired allocator explicitly before that argument.

The factories return empty pointers on allocation failure. Shared ownership retains the original heap context through the last weak owner; the context is internal to normal default calls. Container layouts, explicit allocation callbacks and reference-count layouts are unchanged.
