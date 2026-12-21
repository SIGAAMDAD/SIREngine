# Compile-time frozen hash map and set

## Purpose

`SIRFrozenHashMap<Key, Value, N, Policy, COMPACT>` and
`SIRFrozenHashSet<Key, N, Policy, COMPACT>` are immutable, fixed-key associative
containers for C++17. Every layout is computed and verified during constant
evaluation, even when the returned handle is copied into a runtime variable.
They require no allocator, memory-manager initialization, rehash, SIMD setup,
thread synchronization, or runtime construction of a hash layout.

Use them for fixed dispatch tables, file extensions, serialization identifiers,
RHI enumerations, command metadata, parser keywords, and other keys known at
compile time. Use the existing runtime hash tables for keys discovered at
runtime; use `SIRFrozenIntegerMap` or `SIRPerfectPageTable` when the complete
key set is only known during asset cooking or initialization.

## Map: complete example

```cpp
#include <Core/Containers/Associative/Hashed/SIRFrozenHashMap.h>

using OpcodeMap = SIRFrozenHashMap<SIRStringView, uint32_t, 4>;
inline constexpr OpcodeMap::input_type OPCODE_INPUT = OpcodeMap::make_input( {
    { "draw", 0 }, { "dispatch", 1 }, { "copy", 2 }, { "resolve", 3 }
} );
inline constexpr OpcodeMap OPCODES = OpcodeMap::make<OPCODE_INPUT>();

static_assert( OPCODES.contains( "draw" ) );
static_assert( *OPCODES.find( "dispatch" ) == 1 );
static_assert( !OPCODES.contains( "invalid" ) );
static_assert( OPCODES.index_of( "copy" ) == 2 );
```

At runtime, check the returned pointer before use:

```cpp
const uint32_t *pOpcode = OPCODES.find( commandName );
if ( pOpcode != nullptr ) {
    execute( *pOpcode );
}
```

`get_or(key, fallback)` returns a value copy, including on misses. `find()`
returns a pointer to the immutable stored value. There is no `operator[]`
that could insert an entry or obscure the missing-key case.

## Set: complete example

```cpp
#include <Core/Containers/Associative/Hashed/SIRFrozenHashSet.h>

using ExtensionSet = SIRFrozenHashSet<SIRStringView, 3>;
inline constexpr ExtensionSet::input_type EXTENSION_INPUT =
    ExtensionSet::make_input( { ".sirm", ".sirp", ".sirt" } );
inline constexpr ExtensionSet EXTENSIONS = ExtensionSet::make<EXTENSION_INPUT>();

static_assert( EXTENSIONS.contains( ".sirp" ) );
static_assert( EXTENSIONS.find( ".txt" ) == nullptr );
```

Set `find()` returns a pointer to the matching stored key. `contains()` is
preferable when only membership is needed. Both containers expose `index_of()`
for indexing separate constant arrays in declaration order. The sentinel
`INVALID_INDEX` is `SIZE_MAX`; never use it as an array index.

## Direct integer layouts

```cpp
using Table = SIRFrozenHashMap<int32_t, uint32_t, 4>;
inline constexpr Table::input_type INPUT = Table::make_input( {
    { -4, 10 }, { 0, 20 }, { 4, 30 }, { 8, 40 }
} );
inline constexpr Table TABLE = Table::make<INPUT>();
static_assert( TABLE.strategy() == SIRPerfectHashStrategy::Direct );
static_assert( TABLE.metadata_bytes() == 0 );
```

For an evenly spaced power-of-two stride, the builder can subtract the lowest
key and shift. Unordered input retains its declaration order with an ordinal
translation plane. The candidate is always compared with the complete key;
for example, `1` is not mistaken for `0` even though shifting can yield the
same candidate. Signed, unsigned, and scoped-enum keys are supported.

## Input creation and lifetime

`N` is the exact count, not a capacity. `make_input()` accepts a brace-enclosed
array of exactly N entries, or no arguments for N=0. Large generated catalogs
can use a constexpr function returning `input_type` with `entries` populated
in a loop. Declare the input at namespace scope as `inline constexpr`, or as
a static constexpr data member; call `make<INPUT>()`. C++17 reference non-type
template arguments cannot refer to automatic variables or arbitrary temporary
objects. The factory creates one constant-evaluated immutable copy per input
instantiation. The handle references this copy, not the caller's original
object. Handle copies share storage; assignment and default construction are
unavailable. No lifetime-dependent runtime initialization is required.

Entries must be trivially copyable, nothrow copy constructible literal data.
Pointer and string-view payloads borrow their referenced objects; they do not
own or deep-freeze those objects. Refer to immutable static-lifetime bytes
or objects. Never mutate data reachable through a key or use a mutable member
as part of its hash or equality. String keys are byte sequences, case-sensitive,
and support embedded NUL bytes when an explicit length is supplied. Construct
runtime `const char*` inputs with `SIRStringView::fromCString()`.

Empty containers return null from `data()`, `begin()`, `end()`, and `find()`;
`size()` is zero. Do not subtract their null iterators. Singleton containers
need no hash metadata plane and compare the single key directly.

## Custom key policies

A custom policy supplies stateless `static constexpr uint64_t hash(const Key&,
uint64_t seed) noexcept` and `static constexpr bool equal(const Key&, const
Key&) noexcept`. Equality must be an equivalence relation, and equal keys must
produce identical hashes for every seed. The seed must be used to hash the
original key, not just to remix a potentially colliding digest. Use the existing
`SIRHashOps` primitives rather than hashing arbitrary object padding.

```cpp
struct ResourceKey { uint32_t nType; uint32_t nId; };
struct ResourceKeyPolicy
{
    static constexpr uint64_t hash( const ResourceKey& rKey, uint64_t nSeed ) noexcept
    {
        return SIRHashOps::splitMixFinal(
            ( ( uint64_t( rKey.nType ) << 32 ) | rKey.nId ) ^ nSeed );
    }
    static constexpr bool equal( const ResourceKey& rLeft, const ResourceKey& rRight ) noexcept
    {
        return rLeft.nType == rRight.nType && rLeft.nId == rRight.nId;
    }
};
using Resources = SIRFrozenHashSet<ResourceKey, 2, ResourceKeyPolicy>;
inline constexpr Resources::input_type RESOURCE_INPUT =
    Resources::make_input( { { 1, 2 }, { 3, 4 } } );
inline constexpr Resources RESOURCE_KEYS = Resources::make<RESOURCE_INPUT>();
```

Direct arithmetic is enabled only for integral/enum keys with the default
policy, since a custom policy may define different equality semantics.

## Lookup and metadata

| Method | Meaning |
|---|---|
| `find(key)` | Exact stored value/key pointer or null |
| `contains(key)` | Membership |
| `index_of(key)` | Original input ordinal or `INVALID_INDEX` |
| `get_or(key, fallback)` | Map only; value copy |
| `size()`, `empty()` | Fixed count |
| `data()`, `begin()`, `end()` | Contiguous immutable entries in input order |
| `strategy()` | Selected compile-time strategy |
| `metadata_bytes()` | Emitted index and displacement planes only |
| `descriptor_bytes()` | Static layout descriptor size |

No allocation or collision chain occurs during lookup. The displacement
strategy reads one bucket tag; empty buckets miss, singleton buckets directly
identify an ordinal, and multi-key buckets calculate a displaced slot. Each
candidate is checked using full equality, so a nonmember cannot return an
existing member solely because their hashes collide. Integer lookup uses
bounded work; string hashing/equality is proportional to byte length.

Construction tries direct arithmetic, seeded hashing, then bucket displacement.
Seed attempts are 32 for N <= 32, otherwise 4. Displacement construction tries
16 primary seeds and up to 1024 displacements per multi-key bucket. Larger
buckets are placed first. All loops are compile-time work. Equal full digests
within a bucket trigger a retry with a new seed applied to the original key.
Every input ordinal is verified before the public factory returns.

## Footprint

The default hash slot plane has the next power of two >= 2N slots. The
optional `COMPACT=true` policy has exactly N slots (and may require more
compile-time search). This is a compact storage policy, not a guarantee of
minimum total metadata. Displacement layouts use a power-of-two bucket count
>= ceil(N/2), with a 32-bit tag per bucket. Singleton tags encode ordinals
without an index-plane load. The index plane uses 8 bits for N <= 255, 16 bits
for N <= 65535, and 32 bits beyond that; the all-ones value is reserved.

For N=256 default displaced storage: 512 * 2 + 128 * 4 = 1536 bytes of
metadata, plus entries, descriptor and handle. Compact reduces the index
plane to 256 * 2 bytes. Direct ordered layouts need zero array metadata.
On the measured x86-64 ABI, a handle is 16 bytes and the shared descriptor
is 40 bytes. These numbers exclude borrowed string bytes, object alignment,
linker padding, and compiler-emitted duplicate input data if independently
referenced. Construction scratch is not referenced by runtime code.

## Construction errors

Duplicate keys, mismatched input counts, non-constant input, non-constexpr
policies and exhausted searches are compilation failures. A compiler's own
constexpr evaluation limit can also be reached before the bounded search
finishes. Reduce the key count, use a better seeded hash policy, split the
catalog, or raise the compiler's constexpr budget when justified. There is no
runtime fallback. The theoretical representable limit is 2^29 entries, not a
practical compile-time scalability promise.

## Concurrency and integration

Use constant objects or independent handle copies concurrently. No container
state is written by a lookup. External mutable objects referenced by stored
pointer payloads remain the owning subsystem's responsibility. Include the
public headers directly; no Core build registration is required. No existing
runtime container or vendor source needs to change.
