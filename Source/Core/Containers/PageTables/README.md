# SIR page tables

Page tables translate a **virtual page identifier** into a **physical page identifier**. A physical identifier is normally a slot in an independently managed cache or a mapped-file-window descriptor. It is not a pointer, ownership token, reference count, byte offset, or native OS page-table entry. These containers never allocate or free the physical data they describe.

The API is deliberately uniform. Choose the storage model at construction; use `map`, `resolve`, and `unmap` in runtime code. All eight page tables use the allocator supplied to their constructor. Allocation occurs during `initialize` or `build`; subsequent mutations use reserved storage and never request growth. There is no virtual base class, hidden global cache, or compatibility API.

## Choosing a table

| Table | Virtual keys | Initialization | Best use |
| --- | --- | --- | --- |
| `SIRPageTable<P>` | Dense 32-bit bounded interval | `initialize(virtualPages)` | Direct meshlet/geometry IDs, CPU/GPU residency array |
| `SIRSparsePageTable<P, LeafBits, DirectoryType>` | Large bounded 32-bit interval | `initialize(virtualPages, reservedLeaves)` | Pack streaming, clustered file-window IDs, terrain |
| `SIRPackedPageTable<SlotBits, WordContained>` | Dense bounded interval | `initialize(virtualPages)` | Compact GPU-visible bit-packed page entries |
| `SIRHashPageTable<K, P>` | Arbitrary unsigned keys | `initialize(maxMappings)` | Scattered keys without a known catalog |
| `SIRRadixPageTable<K, P, LevelBits, ...>` | Full unsigned key domain | `initialize(levelCapacities)` or `initialize(leaves, denseLeaves)` | Large 64-bit domains, sparse hierarchies |
| `SIRPerfectPageTable<K, P>` | Predetermined unique keys | `build(keys[, values])` | Cooked lookup, known resource catalog |
| `SIRFrozenPageTable<K, P>` | Predetermined unique keys and input ordinals | `build(keys[, values])` | Asset membership, stable original order |
| `SIRBidirectionalPageTable<V, P>` | Bounded forward and reverse domains | `initialize(virtualPages, physicalPages)` | Exclusive slot ownership and eviction |

`K` denotes the key type, `P` the physical page type, and `V` the virtual owner type. Use the narrowest unsigned physical type that can express every cache slot plus a reserved sentinel. For `uint16_t`, valid physical page IDs are 0 through 65,534. `INVALID_PAGE` is 65,535. In a packed 12-bit table, valid IDs are 0 through 4,094, and 4,095 is the sentinel. Zero is a valid mapping, not an empty marker.

## Common contract

```cpp
using Table = SIRPageTable<uint16_t>;
Table table( pAllocator );
if ( !table.initialize( 65536 ) ) {
    return false;
}

if ( !table.map( 1024, 17 ) ) {
    return false;
}
uint16_t iPrevious = Table::INVALID_PAGE;
if ( !table.map( 1024, 31, &iPrevious ) ) {
    return false;
}
// iPrevious == 17, size() == 1, resolve(1024) == 31.
const uint16_t iRetired = table.unmap( 1024 ); // 31
// size() == 0, resolve(1024) == INVALID_PAGE.
```

All classes expose `key_type`, `page_type`, and `INVALID_PAGE`. The ordinary interface is:

```cpp
page_type resolve( key_type iVirtual ) const noexcept;
bool map( key_type iVirtual, page_type iPhysical, page_type *pPrevious = nullptr ) noexcept;
page_type unmap( key_type iVirtual ) noexcept;
bool is_mapped( key_type iVirtual ) const noexcept;
uint32_t size( void ) const noexcept;
bool empty( void ) const noexcept;
void clear( void ) noexcept;
SIRContainerFootprint footprint( void ) const noexcept;
```

| Operation | Success | Failure/miss |
| --- | --- | --- |
| `initialize` / `build` | Storage ready; `build` optionally populates values | `false`; do not proceed as if initialized. A failed rebuild retains the previous known-key catalog. |
| `map` | New key mapped or existing mapping replaced; optional previous output receives old page or sentinel | `false`, mappings and previous output unchanged. Reject sentinel, invalid domain, absent cooked key, exhausted pool, or reverse ownership conflict as applicable. |
| `resolve` | Physical ID | `INVALID_PAGE` for unmapped, unknown, out-of-domain or uninitialized key |
| `unmap` | Previous physical ID | `INVALID_PAGE`; no mapping changed |
| `is_mapped` | `resolve(key) != INVALID_PAGE` | `false` |
| `size` / `empty` | Number of active mappings / zero active mappings | Do not confuse with domain size or pool capacity. |
| `clear` | Remove all mappings; keep reserved allocation and known keys | Does not evict actual data or invalidate membership in cooked catalogs. |

`map` is an upsert: replacing a mapping does not increase the mapping count. Mapping the identical key/value pair is successful. An already unmapped key can be unmapped repeatedly; subsequent removals return the sentinel. None of the ordinary tables except `SIRBidirectionalPageTable` enforce exclusive physical ownership. If two virtual pages alias a physical page, the owner must track that physical lifetime separately.

All `initialize` operations are one-time provisioning calls. Use `clear` to reuse storage, not `initialize` again. Build-based tables allow explicit rebuilds; their key slots and input ordinals then become invalid. Omitting the allocator selects `getDefaultAllocator()`. An explicit `SIRContainerAllocator` descriptor overrides the default; keep both the descriptor and its backing domain alive for the entire table lifetime. Allocator reclamation semantics still apply: staging memory from a linear arena may remain committed until its owner resets it. Supply an allocator budget that can accommodate build-time staging as well as persistent storage.

### Threading and lifetime

The page tables are externally synchronized containers. They do not themselves publish atomic snapshots, pin pages, hold leases, wait on GPU fences, or schedule I/O. The owning system serializes mutation and establishes an appropriate reader lifetime boundary. Multiple readers may read an unchanged table. A reader must not access any table concurrently with unsynchronized mutation, including mapping a different key; shared counts, hash probes, cached prefixes and packed words can be affected. `CountShards` is a count-layout tuning option, not thread safety.

For an SWMR frame scheduler, perform mutations during the exclusive writer stage, publish the corresponding resource version at the dependency boundary, and retire physical resources only after all prior readers and GPU submissions finish. With snapshot copies, the same rule applies to the lifetime of each snapshot. Reusing empty radix nodes is safe because no readers may still access those nodes during mutation. Table-owned spans are borrowed views, not persistent copies; do not retain them across destruction, rebuild, move, or unsynchronized mutation.

### Batch and range operations

Every variant exposes `resolve_batch(keys, pages)`, `resolve_range(first, pages)` and `unmap_range(first, count)`. `map_range(first, pages)` exists on dense, sparse, packed, radix, perfect and frozen tables. Hash and bidirectional tables omit `map_range`: a sequence can encounter tombstone pressure or ownership conflicts and no atomic multi-map operation is implied.

```cpp
const uint16_t values[] = { 10, 11, 12, 13 };
uint16_t resolved[4]{};
const uint32_t keys[] = { 130, 127, 128, 129 };

// Dense/sparse examples; sparse range crosses its default 128-entry leaf boundary.
if ( !table.map_range( 127, SIRSpan<const uint16_t>( values, 4 ) ) ) {
    return false;
}
if ( !table.resolve_range( 127, SIRSpan<uint16_t>( resolved, 4 ) ) ) {
    return false;
}
// resolved = {10, 11, 12, 13}
if ( !table.resolve_batch( SIRSpan<const uint32_t>( keys, 4 ), SIRSpan<uint16_t>( resolved, 4 ) ) ) {
    return false;
}
// resolved = {13, 10, 11, 12}
const uint32_t nRemoved = table.unmap_range( 127, 4 ); // 4
```

- `resolve_batch` accepts arbitrary key order and duplicates; misses produce `INVALID_PAGE`. Key and output spans must have identical length and be disjoint. Invalid metadata returns false before writing. All spans must refer to valid storage of their declared size.
- `resolve_range` writes consecutive keys. Bounded tables reject a range outside their virtual domain; unbounded/key-catalog tables reject overflow of the key type and write sentinel for absent keys. An empty range succeeds at a valid start (including one-past-end for bounded tables). Outputs may not alias table storage.
- `map_range` rejects sentinel/out-of-representation physical IDs, invalid span metadata, invalid key range, unknown cooked keys, or insufficient leaf/node storage. It validates the whole request before publication. No partial updates on failure. The supplied input must not alias table storage. Within one call the writer has exclusive access; transactional means failure leaves mappings unchanged, not synchronization against simultaneous readers.
- `unmap_range` returns the number of previously mapped keys removed. It does not return individual physical IDs. Use individual `unmap` calls when physical ownership must be retired. Invalid ranges remove nothing and return zero. Valid but empty ranges also return zero.
- Range lengths are element counts, not bytes. For bounded tables, validate `count <= virtual_capacity() - first`, never calculate the end in an overflowing narrow integer. Construct spans explicitly; value-initialize unused `SIRSpan` objects with `{}`.

### Capacity and memory statistics

`virtual_capacity()` exists on dense, sparse, packed and bidirectional tables. `physical_capacity()` exists on the bidirectional table. `mapping_capacity()` is the configured maximum live mappings in the hash table; maintenance pressure can cause earlier refusal. `key_count()` is the number of known keys for perfect/frozen tables. Sparse `leaf_count()`/`leaf_capacity()` and radix `node_count(level)`/`node_capacity(level)` report the assigned and reserved units, excluding sentinel entries. Radix `dense_leaf_count()`/`dense_leaf_capacity()` distinguish dense leaf blocks from prefix nodes. Invalid level indices return zero.

`footprint().nLiveDomainBytes` reports allocated backing-array bytes; it includes the directory, reserved pools, guard storage, free-list metadata, and prefix caches where applicable. It does not include actual physical page data, native allocator metadata, object storage on the stack, or external resources. The other `SIRContainerFootprint` fields follow the underlying container accounting, so logical payload counts can differ between layouts. `size()` is the authoritative mapping count. Some count policies (dense `TrackCount=false`) compute this by scanning.

## 1. Dense: SIRPageTable

Header: `Core/Containers/PageTables/SIRPageTable.h`.

```cpp
SIRPageTable<uint16_t> table( pAllocator );
if ( !table.initialize( 65536 ) ) { return false; }
if ( !table.map( 1024, 32 ) ) { return false; }
const uint16_t iPhysical = table.resolve( 1024 );
const SIRSpan<const uint16_t> rUpload = table.entries();
// Upload rUpload.data(), rUpload.size_bytes() after the writer stage.
```

The key is a direct array index. The default representation reserves one extra sentinel slot for checked lookup; `entries()` excludes it. With 65,536 virtual entries and `uint16_t` values, the page plane occupies about 128 KiB plus the sentinel. It does not matter how many are mapped. `SentinelSlot=false` is an optional storage/lookup policy; `TrackCount=false` disables maintained counts and makes `size()` and `empty()` scan. `CountShards` distributes maintained counts. `resolve_unchecked` is for an initialized, proven in-range index. Prefer the checked method until that invariant has been established. `map_range` retains the optimized contiguous assignment implementation and `resolve_range` copies a contiguous range. Use dense for compact geometry or texture indexing rather than for extremely sparse large files.

## 2. Sparse: SIRSparsePageTable

Header: `Core/Containers/PageTables/SIRSparsePageTable.h`.

```cpp
using PackTable = SIRSparsePageTable<uint16_t, 7, uint32_t>;
PackTable table( pAllocator );
if ( !table.initialize( 16777216, 1024 ) ) { return false; }
if ( !table.map( 8192000, 42 ) ) { return false; }
const uint16_t iSlot = table.resolve( 8192000 );
const uint16_t iRetired = table.unmap( 8192000 );
```

A leaf covers `1 << LeafBits` pages; default 128. The directory index is `virtualPage >> LeafBits`; the leaf offset is `virtualPage & (leafSize - 1)`. A directory entry of zero resolves through the shared immutable sentinel leaf. Mapping attaches a reserved leaf automatically. When the last mapping in a leaf is removed, the directory entry is cleared and the leaf ID is returned to an intrusive free list stored in reserved metadata. Both operations use already allocated storage. In a range mapping, the entire range is checked for leaf availability first, then updated in contiguous leaf chunks. The caller never prepares a leaf manually.

For `V` virtual pages, `L` reserved leaves and `F = 1 << LeafBits`, approximate reserved backing bytes are:

```
ceil(V / F) * sizeof(DirectoryType)
+ (L + 1) * F * sizeof(PageType)
+ (L + 1) * 8  // live count and free-list link
```

There is no prefix cache for this two-level variant. The calculation excludes allocator rounding and inline object metadata. The directory type limits the representable leaf IDs; `uint16_t` can represent up to 65,535 nonzero leaf IDs, subject to other storage bounds. Larger leaves reduce directory bytes but waste more storage if resident keys are far apart. Smaller leaves favor sparse distributions but require more directory entries and metadata.

**Capacity planning for packs.** A 1 TiB address space at 64 KiB per page has 16,777,216 virtual pages. A 512 MiB cache has 8,192 physical slots. With `LeafBits=7`, `DirectoryType=uint32_t`, `PageType=uint16_t`, and 1,024 reserved leaves, backing arrays total roughly 0.76 MiB. That configuration is only sufficient for at most 1,024 simultaneously occupied leaves. If every resident page may be in a different leaf, budget 8,192 leaves (roughly 2.56 MiB of table storage with the same geometry), or use larger bounds/more appropriate radix storage. `leaf_count()` tells the owner whether leaf pressure is approaching capacity. The table does not allocate more leaves if full. Evict a mapping from an entire leaf or choose an appropriate reserve at initialization. Unmapping one of several pages in a leaf does not free the leaf.

### Pack streaming lifecycle

```cpp
constexpr uint32_t PAGE_SHIFT = 16;
constexpr uint64_t PAGE_BYTES = UINT64_C( 1 ) << PAGE_SHIFT;
// Validate nFileOffset against the pack size and configured virtual domain.
const uint64_t nVirtual = nFileOffset >> PAGE_SHIFT;
if ( nVirtual >= table.virtual_capacity() ) {
    return nullptr;
}
const uint32_t iVirtual = uint32_t( nVirtual );
const uint32_t nOffset = uint32_t( nFileOffset & ( PAGE_BYTES - 1 ) );
const uint16_t iSlot = table.resolve( iVirtual );
if ( iSlot == PackTable::INVALID_PAGE ) {
    // Cache owner schedules the read/map-window operation if not pending.
    requestPage( iVirtual );
    return nullptr;
}
// The owner must hold a valid reader lease or resource snapshot here.
return pCacheBase + uint64_t( iSlot ) * PAGE_BYTES + nOffset;
```

On I/O completion, validate the request generation, physical slot, range and content. Only publish `table.map(iVirtual, iPhysical)` after the corresponding bytes are ready. Handle false by keeping the page unpublished and returning the unused physical slot to its owner. For memory-mapped packs, the value can index a reserved descriptor table holding native mapping addresses and lengths; do not copy simply because the translation uses a page ID. An asset can cross virtual pages; resolve/pin each required page or use a validated contiguous mapped window. For eviction, `iRetired = table.unmap(iVirtual)` invalidates future lookups and returns the physical slot. The cache—not the page table—defers unmapping/reusing the underlying data until all readers of the previous mapping are finished. Never use `unmap_range` when each old slot must be returned to an eviction allocator unless you have captured those slots separately.

## 3. Packed: SIRPackedPageTable

Header: `Core/Containers/PageTables/SIRPackedPageTable.h`.

```cpp
using Table = SIRPackedPageTable<12>;
Table table( pAllocator );
if ( !table.initialize( 65536 ) ) { return false; }
const uint32_t pages[] = { 0, 255, 4094 };
if ( !table.map_range( 1024, SIRSpan<const uint32_t>( pages, 3 ) ) ) { return false; }
const SIRSpan<const uint8_t> rUpload = table.packed_entries();
```

The physical ID type is `uint32_t`, but valid values depend on `SlotBits`. `bits_per_page()` returns this constant. All-ones in the selected field is reserved. Standard bitstream mode stores entry `i` beginning at bit `i * SlotBits`, least-significant bit first within a byte; fields can cross bytes. A 12-bit, 65,536-entry table has 96 KiB of encoded logical storage, plus internal sentinel and load guards. `packed_entries()` exposes only the logical encoded byte count. Padding bits beyond the last logical field have no meaning. `WordContained=true` instead uses native-word groups; the number of entries per word is `nativeWordBits / SlotBits` rounded down. That policy may waste padding bits, but bounds field accesses to a word; its upload layout depends on native word width. Do not use it for cross-architecture serialization without defining a fixed external representation.

The aligned range kernels retain SIMD encoding/decoding for the supported widths; irregular starts and tails use scalar logic. `map_range` rejects out-of-width values and the sentinel. `unmap` returns the original 32-bit physical ID and writes the packed sentinel. As with dense, use unchecked resolve only for a proven valid index. Synchronize GPU reads and CPU writes, upload only the logical view, and make the shader decode the same bit width/layout.

## 4. Hash: SIRHashPageTable

Header: `Core/Containers/PageTables/SIRHashPageTable.h`.

```cpp
using Table = SIRHashPageTable<uint64_t, uint16_t>;
Table table( pAllocator );
if ( !table.initialize( 8192 ) ) { return false; }
const uint64_t iKey = UINT64_C( 0x100000000 );
if ( !table.map( iKey, 17 ) ) { return false; }
const size_t nMixed = table.mixed_hash( iKey );
const uint16_t iSlot = table.resolve_mixed( iKey, nMixed );
```

No contiguous virtual directory is necessary. The configured `mapping_capacity()` counts the maximum simultaneously active mappings, not allocated hash buckets. The underlying map reserves enough buckets for its load-factor policy at initialization. Narrow integer key/page types select specialized packed or split integer maps; wider keys use the flat hash map. Explicit `GroupWidth` and `Split` choose existing representation policies and should be left at defaults without workload evidence. `resolve_mixed` accepts only the hash of that exact key under the same hash policy; using another key's hash is invalid. Replacing an existing value is allowed at the mapping limit. Prepared insertion does not grow or perform a hidden maintenance rehash; long streams of unrelated inserts/erases can consume tombstone budget and cause a refusal before the live count reaches the configured limit. `clear()` resets both mappings and tombstones. If continuous churn must be sustained with no wholesale reset, choose a reclaimable sparse/radix table, or arrange explicit owner-managed reconstruction at a safe boundary. `resolve_batch` handles arbitrary key sequences; atomic `map_range` is not offered.

## 5. Radix: SIRRadixPageTable

Header: `Core/Containers/PageTables/SIRRadixPageTable.h`.

A radix tree avoids allocating one directory entry for every possible virtual region. For fixed-depth radix, `DEPTH = ceil(keyBits / LevelBits)`. `initialize` takes exactly `DEPTH - 1` capacity values, one for each level below the fixed root plane, ending with physical-page leaves. A 64-bit key and `LevelBits=8` use eight key chunks, a 256-entry root directory, six further directory levels, and a leaf plane. The seven capacity values budget the nonroot nodes, not the number of entries per node. An example:

```cpp
using Table = SIRRadixPageTable<uint64_t, uint16_t>;
Table table( pAllocator );
const uint32_t capacities[] = { 64, 128, 256, 512, 512, 1024, 1024 };
if ( !table.initialize( SIRSpan<const uint32_t>( capacities, Table::DEPTH - 1 ) ) ) { return false; }
if ( !table.map( UINT64_C( 0x100000000 ), 42 ) ) { return false; }
const uint32_t nLeaves = table.node_count( Table::DEPTH - 2 );
```

`LevelBits` is 1..12 and less than the key width. `DirectoryType` is an unsigned type at most 32 bits and must represent node IDs. A dense directory reserves a full `1 << LevelBits` child plane per node. The existing `CompactDirectory` policy for depth >= 4 uses sparse edge lists, promotes to dense child planes at `min(8, fanout)` children, and now demotes below that threshold to recycle the dense block. Each level has its own reserved node pool. Removing a leaf's last page frees the leaf and recursively removes empty ancestors. Prefix-cache entries are erased before node IDs are reused, retaining collision-overflow state so the authoritative tree still handles collisions. A range preflight counts each unique missing prefix at each level, not just the number of missing leaves. Exhausting any level fails the entire update; size alone is not a capacity estimate.

### Compressed paths and inline singletons

```cpp
using Table = SIRRadixPageTable<uint64_t, uint16_t, 8, uint32_t, true, true, true>;
Table table( pAllocator );
if ( !table.initialize( 1024, 128 ) ) { return false; }
if ( !table.map( UINT64_C( 0x100000000 ), 7 ) ) { return false; }
if ( !table.map( UINT64_C( 0x100000001 ), 8 ) ) { return false; }
// Same leaf now holds two entries and consumes a dense leaf block.
const uint16_t iOld = table.unmap( UINT64_C( 0x100000001 ) );
// Leaf demotes to singleton; dense block is returned to the reserved pool.
```

`CompressedPaths=true` uses a Patricia tree that branches only at differing prefix bits. Reserve `nLeaves` leaf descriptors and up to `nLeaves - 1` internal branches. Use `initialize(nLeaves, nDenseLeaves)` instead of the level-capacity span. Without `InlineSingleton`, the two parameters must be equal, since every leaf has a dense page plane. With `InlineSingleton=true`, one mapping lives inline in its leaf descriptor; a second distinct entry needs one dense block. When removal returns a dense leaf to one or zero mappings, it demotes, preserving any remaining page and returning the block. The final removal also unlinks the Patricia leaf and its now-redundant parent. For compressed storage, `node_count(0)` counts branches and `node_count(1)` counts leaves, not fixed-depth radix levels; `dense_leaf_count()` gives dense blocks currently used. Capacity of the leaf descriptor pool and dense block pool are independently configurable. When no dense block is available, promotion fails without changing the original singleton. The atomic range preflight accounts for both new prefixes and required dense blocks.

## 6. Perfect: SIRPerfectPageTable

Header: `Core/Containers/PageTables/SIRPerfectPageTable.h`.

```cpp
using Table = SIRPerfectPageTable<uint32_t, uint16_t>;
Table table( pAllocator );
const uint32_t keys[] = { 10, 57, 4096 };
if ( !table.build( SIRSpan<const uint32_t>( keys, 3 ) ) ) { return false; }
if ( !table.map( 57, 4 ) ) { return false; }
const uint32_t iSlot = table.find_slot( 57 );
const uint16_t iPhysical = table.resolve_slot( iSlot );
```

All keys must be known and unique at build time. They can include the largest unsigned key; only physical page IDs reserve a sentinel. `build(keys)` constructs an initially unmapped catalog, while `build(keys, initialPages)` provides one value per key, using the sentinel for known nonresident keys. Building can allocate and search for a suitable collision-free placement; it is an initialization/cooking operation rather than a frame-time update. The index may use affine indexing, bit extraction or bucket pilots depending on the key pattern and hardware. The selected index is an implementation detail, and the full key is still checked. If a build fails, the previous catalog remains intact. `map` refuses unknown keys without growing. `contains_key` indicates membership independent of residency. `find_slot` returns `UINT32_MAX` on unknown key. Slots may be sparse, and `key_count()` is not a bound on all cooked slot indices. `resolve_slot` returns the sentinel on an invalid/unoccupied slot. A successful rebuild invalidates saved slots. `clear` removes residency but preserves key membership and slot layout. `PilotBits` and `PartitionBits` are builder tuning options; prefer defaults unless profiling the specific catalog.

## 7. Frozen: SIRFrozenPageTable

Header: `Core/Containers/PageTables/SIRFrozenPageTable.h`.

```cpp
using Table = SIRFrozenPageTable<uint64_t, uint16_t>;
Table table( pAllocator );
const uint64_t keys[] = { 900, 100, 400 };
const uint16_t initial[] = { Table::INVALID_PAGE, 8, Table::INVALID_PAGE };
if ( !table.build( SIRSpan<const uint64_t>( keys, 3 ), SIRSpan<const uint16_t>( initial, 3 ) ) ) { return false; }
const uint16_t iPage = table.resolve_ordinal( 1 ); // 8 (input key 100)
const uint32_t iSlot = table.find_slot( 100 );
const uint16_t iSame = table.resolve_slot( iSlot ); // 8
const bool bKnown = table.contains_key( 900 ); // true
const bool bResident = table.is_mapped( 900 ); // false
```

Use frozen when another cooked asset array is indexed by original catalog ordinal. Internally, contiguous keys can use a base-relative array even when provided out of order, whereas sparse keys use perfect indexing and a cooked ordinal-to-slot map when necessary. `resolve_ordinal(i)` addresses the original input position, `find_slot(key)` and `resolve_slot(slot)` address the physical index representation. They are intentionally distinct. `key_count()` bounds ordinals but not necessarily cooked slots. Both remain stable until the next successful build. Build with or without initial pages, detect errors via bool, and change residency exclusively with `map/unmap/clear`. `uses_direct_index()` is an optional observation of the selected storage policy, not a required branch at call sites. Frozen and perfect are fixed-membership tables; neither is a generic read-only map of immutable values.

## 8. Bidirectional: SIRBidirectionalPageTable

Header: `Core/Containers/PageTables/SIRBidirectionalPageTable.h`.

```cpp
using Table = SIRBidirectionalPageTable<uint32_t, uint16_t>;
Table table( pAllocator );
if ( !table.initialize( 65536, 4096 ) ) { return false; }
if ( !table.map( 1024, 17 ) ) { return false; }
const uint16_t iPhysical = table.resolve( 1024 ); // 17
const uint32_t iOwner = table.resolve_virtual( 17 ); // 1024
// table.map(2048, 17) returns false; key 1024 still owns slot 17.
const uint32_t iEvicted = table.unmap_physical( 17 ); // 1024
// Wait for the old resource's readers before reusing its physical storage.
if ( !table.map( 2048, 17 ) ) { return false; }
```

The forward plane is bounded by virtual capacity; the reverse plane by physical capacity. `INVALID_OWNER` is the largest virtual owner type value, while `INVALID_PAGE` is the largest physical type value. Both are reserved, so initialize capacities must fit the corresponding domains. `resolve_virtual` returns the prior virtual owner, or `INVALID_OWNER` on an unowned or out-of-domain slot. `unmap_physical` removes the forward and reverse entries atomically with respect to the owner's exclusive mutation interval, returning the virtual ID. Replacement of a virtual mapping with an unowned slot releases its previous reverse entry and optionally returns the old slot. A mapping to a slot owned by another virtual key is rejected without changing either direction. Do not treat successful metadata unmap as proof that the physical slot is safe to overwrite. Use explicit eviction/retirement before republishing. `resolve_virtual_unchecked` requires a proven physical index in an initialized table. Map range is deliberately absent because eviction decisions belong to the cache owner.

## API migration summary

| Old | New |
| --- | --- |
| `try_map(key,page)` | `map(key,page[, &previous])` |
| `bool unmap(key)` | `unmap(key)`, returning the old ID or sentinel; compare explicitly to `INVALID_PAGE` |
| `try_map_range` / `try_map_leaf_range` | `map_range`, spanning leaf boundaries; sentinel is no longer a removal command |
| `capacity()` | `virtual_capacity()` or `mapping_capacity()` as appropriate |
| `try_prepare` / `try_map_prepared` | Internal; ordinary `map` handles reserved storage |
| `leaf` / `copy_leaf` | `resolve_range` (no exposed leaf geometry) |
| `try_initialize_compressed` | `initialize(leaves,denseLeaves)` |
| `try_build` | `build(keys[,values])` |
| Perfect `resolve_ordinal` | `resolve_slot` |
| Frozen `find_cooked_slot` / `resolve_cooked_slot` | `find_slot` / `resolve_slot`; original `resolve_ordinal` retained |
| `resolve_owner` / `resolve_owner_unchecked` | `resolve_virtual` / `resolve_virtual_unchecked` |
| `evict_physical` | `unmap_physical` |
| Dense raw insert/replace/exchange/unmap primitives | `map` and `unmap`, with previous-page reporting |

The removal return type is an important source migration: page zero is valid, and a miss is usually a nonzero all-ones value. Never use `if (table.unmap(key))` as a success condition. Write `if (table.unmap(key) != Table::INVALID_PAGE)` or retain the previous page to retire it. Similarly, compare reverse removal against `INVALID_OWNER`. No legacy wrappers are supplied.
