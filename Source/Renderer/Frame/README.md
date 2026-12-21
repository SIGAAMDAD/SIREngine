# FrameGraph

One frame: declare passes and resources, compile, record once, reset.

- `SIRRenderFrameGraph`: fixed-capacity pass and resource declarations, logical versions, culling and execution.
- `SIRRenderFrameGraphCompiler.cpp`: physical plan, lifetimes, compatible allocation reuse, transitions, legal transfer selection and queue dependencies.
- `SIRRenderFrameTypes.h`: rendering data records and callback contracts.
- `SIRRenderTransientResources`: realize allocation slots through the backend; retain native objects until completion and reuse compatible completed allocations.

Declare passes in dependency order using `addPass`, `create`, `read`, `write`, and the attachment/transfer declarations. Imported writes and explicit exports are observable roots, along with passes explicitly marked as having side effects. Compile with the actual backend capabilities. Prepare physical bindings, then record using `execute` or `executeQueued` as appropriate. Each graph may record only once before `beginFrame` resets it.

Persistent GRDG resources are declared using `importResource(handle, typeTag, mode, resolver)`; `importExternal` is only for genuinely externally owned native resources. Setup and compile do not acquire access. After compile, the recording owner passes an empty stack-local lease array indexed by logical resource to `acquireImports`; only surviving imports are admitted, with an exclusive lease if any surviving pass writes. The native resolver receives the admitted resource address and returns its native identity. Pass the same live leases to transient preparation and recording; after recording, the submission owner transfers each live lease to the GPU timeline before submission and reports exactly one completion per transferred reservation after actual completion (or confirmed cancellation before submission). On failed recording, discard commands and release CPU leases. Native allocation, barrier emission, submission, and completion remain backend responsibilities.

The supplied Core archive does not contain the native RHI implementations or concrete renderer passes. No native backend or concrete rendering algorithms are supplied by this reconstruction.
