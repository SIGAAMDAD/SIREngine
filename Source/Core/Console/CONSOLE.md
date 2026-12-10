# Console execution

The console registry owns command dispatch, typed CVar mutation and deferred
command text. Input and key bindings are separate systems. The console does not
store bindings, receive key events, or translate input into commands.

## Initialization and ownership

Configure `SIRConsoleSystemConfig` with an initialized string pool and the
Core allocator. Supply an initialized VFS through `pVFS` for `exec`, and a logger
through `pLogger` for deferred output and retained logs. The configuration
bounds object entries, CVar value slots, override history, queued bytes,
statement size, script size and commands executed per update independently.
The system activates static declarations during initialization. Register,
unregister, mutate CVars, run immediate commands and pump the queue on its
owning thread. Stop producers before destroying the console system.

Include `<Core/Console/SIRConsoleObject.h>` for typed objects and automatic
declarations; include `<Core/Console/SIRConsoleSystem.h>` for registry operations.
The old Core-level header and legacy handle APIs have been removed.

```cpp
static SIRAutoConsoleVariable<int32_t> s_Quality(
    { "r.Quality", "Rendering quality" }, 2
);

// After successful initialization and declaration activation:
console.append( "set r.Quality 3; wait 2; echo ready" );
console.update( 0.0f );
```

## Commands

`append` queues explicit console statements; `submit` carries the permitted
invocation origin and issuer. `insert` places a batch before remaining commands.
`executeNow` executes exactly one statement immediately on the console thread.
A failed batch admission leaves the deque unchanged. A successful admission
means the text was queued, not that its commands have succeeded.

The preallocated circular deque owns text bytes and scalar invocation metadata,
not input events, CVar pointers or callback pointers. Multiple producers can
append; the owning thread alone inserts at the front and consumes records.
Append producers serialize publication; the consumer copies committed records
without locking, then releases their byte range. Stop producers and quiesce the
consumer before destruction. Statements separate on semicolons and newlines outside quotes and
comments. Quoted tokens support escaped quotes and backslashes. Comments begin
at token boundaries so paths such as `res://settings.cfg` remain intact.

Built-ins are ordinary registered commands: `set`, `reset`, `wait`, `exec`,
`vstr`, `echo`, `help`, `cmdlist`, `cvarlist`. `exec` and `vstr` insert their
expansion before remaining work; origin restrictions follow nested invocations.
`wait N` in a deferred statement executed at update F resumes at F+N. A per-update
execution budget and a bounded nested expansion depth prevent an unbounded pump.
The first 64 statement boundaries are cached during admission; longer scripts
replay only their uncached suffix. Plain tokens are views of dispatch scratch.
`exec` uses temporary allocator storage for the file, bounded by `nMaxScriptBytes`,
and releases it immediately after expansion. The ordinary command and scalar
CVar paths still allocate no memory after initialization.

## CVar reads and writes

Typed CVar values have separate preallocated main/render cells. Commands and
aliases do not consume value slots. Access typed values only while their objects
are registered. For hot consumers, cache a typed value address after registration;
never retain it after unregistration. Main values are read in the main domain.
Render values may be read by workers only within an established render-domain
read epoch. Mutate values using the console registry's `set`/`unset` methods,
which enforce precedence and the object's restrictions. Reference-backed values
are changed through the same registry.

### Automatic specialized declarations

All concrete console object types use the same automatic registration wrapper.
Reference declarations borrow an existing mutable lvalue; the value is sampled
at activation, and registry assignments update the referenced storage. The
referent is main-domain storage; render workers read the ordered render shadow.
The borrowed variable, bit storage, delegate context and alias target text must
outlive their declaration's active lifetime. The bit mask must select exactly
one bit, the delegate must have a getter and setter, and the ranged default
must satisfy its inclusive range.

```cpp
static int32_t s_nQuality = 3;
static uint32_t s_nRenderFlags = 0;
static SIRAutoConsoleVariableRef<int32_t> s_QualityRef(
    { "r.Quality" }, s_nQuality
);
static SIRAutoConsoleVariableBitRef s_Bloom(
    { "r.Bloom" }, { &s_nRenderFlags, 1u << 0u }
);
static SIRAutoConsoleVariableRanged<int32_t> s_Samples(
    { "r.Samples" }, { 4, { 1, 16 } }
);
static SIRAutoConsoleAlias s_OldQuality(
    { "r.OldQuality" }, { "r.Quality", true }
);
```

`SIRAutoConsoleVariableDelegated<T>` accepts the existing
`SIRConsoleVariableDelegated<T>::Binding` (getter, setter, optional validator,
context). Its getter runs only during activation, not during static registration.
Aliases intern their canonical target at activation; the target object need not
have registered yet. The target is resolved by name at execution, including
following module reactivation. None of these declarations allocates or accesses
the string pool during static construction.

Capture immutable dirty shadow packets on the console thread and publish them
in FIFO order at the render-domain boundary, after prior readers have retired.
Drain all packets and stop readers before unregistering their variables or
releasing storage. Parent engine framegraph integration must establish this
boundary; no additional scheduling framework is installed by Core.

## Registry and output storage

Names are folded and hashed once for lookup, then checked against the canonical
string-pool bytes. Collisions are resolved by full comparison, including cooked
names which require decoding. The entry free list and name buckets share one
link field. Override history retains the most recent highest-priority winner;
removal of that winner or reactivation recomputes it. Forced assignments do not
replace the ordinary history winner. Render publication copies exact typed
representations into live value objects without virtual dispatch; custom shadow
groups retain their typed publication hooks. The registry owner thread must
remain alive throughout the initialized console lifecycle.

The retained log sink is single-producer/single-consumer and separately bounds
record count and text bytes. `nLogTextBytes == 0` selects 256 text bytes per
configured (clamped) record. Set it to `896 * nLogCapacity` to retain the former
worst-case text capacity (512 message + 256 source + 128 function bytes per
record). If either capacity is exhausted, the sink rejects the whole incoming
record; it does not overwrite unread records. The drained public record still
owns its message, source and function text. Reset and shutdown require both
participants to be quiescent.
