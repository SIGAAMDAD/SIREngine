# Project filesystem

The VFS remains the filesystem interface. There is no second filesystem,
path registry, cache backend hierarchy, or importer/exporter framework.

## Bootstrap

Initialize the memory manager/default heap, dedicated VFS pools, and
`SIRVirtualFileSystem` first. Set `SIRVFSConfig::bEditor` explicitly. Then
initialize a `SIRProjectPaths` instance with absolute, trusted, existing native
roots. The bootstrap supplies unique source IDs and enough mount, source and
file slots. The editor needs seven directory sources; runtime needs three.
The project, user, cache and temp roots are provided by the caller; automatic
XDG/AppData discovery is not part of this implementation.

| Root | Editor | Runtime |
|---|---|---|
| `res://` | Project (excluding `.sir`) | Mounted resource sources, no directory source |
| `cache://` | `.sir/cache` | Configured application cache |
| `imported://` | `.sir/imported` | Forbidden |
| `exported://` | `.sir/exported` | Forbidden |
| `editor://` | `.sir/editor` | Forbidden |
| `temp://` | `.sir/temp/session-...` | Session under configured temp root |
| `user://` | Configured user root | Configured user root |
| `mods://` | Explicit read-only mounts | Explicit read-only mounts |

Directories for specific artifacts are created by the consumer on demand.
Project paths do not create or interpret project descriptors. Source IDs must
not collide with other mount owners. Bootstrap and teardown are externally
serialized. Retire caches, file mappings and file handles before unmounting
project paths, then stop VFS and its allocator dependencies. Check all
shutdown results; busy resources must be released before destruction.

## Paths

Use `tryAssign`, `tryAppend`, `tryJoin`, `getParentPath`, `getFilename`,
`getStem`, `getExtension`, `tryReplaceFilename`, `tryReplaceExtension`,
`isRelativeTo`, `tryRelativeTo`, and component iteration. Owning path
storage is fixed-capacity. Path composition is transactional. `tryRelativeTo`
uses the allocator of the output string. Namespace names are ASCII folded;
relative path spelling is retained. Native Windows directory lookup still
uses the existing native case-insensitive rules; identical case behavior
between platforms has not been established. Legacy single-slash spelling
continues to normalize to canonical `namespace://`.

`SIRVFSPathView` borrows the path bytes. `internPath` and `acquirePath` use
an existing `SIRStringPool`; a `SIRStringLease` owns the returned view's
lifetime. The 32-bit atom is process-local and must not be serialized. Persist
canonical bytes instead. Use one pool for a project scope.

## Temporary and persistent files

`SIRTemporaryFile` is one move-only owner for both scratch files and sibling
staging. Use `createTemporary(vfs, prefix)` or `createSiblingStage(vfs, path)`,
write through `getFile()`, and call `commit()` for a staged file. Discard or
scope exit closes and removes an uncommitted file. Do not independently close
the borrowed file. Stage and destination share the same rooted parent.
Publication flushes before rename and reports `VfsCommittedNotDurable` when
rename succeeded but parent sync failed; do not blindly retry such a commit.
Multi-file import/export generation manifests are owned by the importer or
exporter; the VFS provides single-file atomic publication, not a multi-file
transaction manager.

A persistent registry lock serializes temp session creation and recovery.
Each active session holds a rooted owner lock. Startup checks at most 128
recognized sessions and only cleans a session with an existing owner lock
that can be acquired. Cleanup is depth-bounded and does not follow links.
The lock file under the session is hidden from virtual paths. Incomplete or
unrecognized sessions are left untouched. The registry lock file remains.

## Disk cache

`SIRDiskCache` owns `cache://artifacts` exclusively. Do not mount overlays
on the cache namespace or manipulate its managed files/lock through raw VFS
or external native operations while the cache is active. Other directories
under `cache://` are available for subsystem-managed scratch data.

Initialize with a byte budget, maximum entry count and allocator. The cache
acquires a persistent exclusive lock; another instance returns Busy. It pins
its VFS source until shutdown. Pass a complete canonical caller-built key
containing all relevant input, settings, dependency, format and target
versions. `store` writes one staged artifact with the full key and payload
checksum; `lookup` returns a read-only `SIRCacheLease`. A 64-bit filename hash
is only a lookup accelerator; collisions never return the wrong artifact.
The payload checksum detects accidental corruption, not hostile modification.
`invalidate` and `trim` refuse open paths; trim considers only managed
artifact filenames. The budget counts published files and the pending staged
write, not arbitrary contents or abandoned staging files. Entries are scanned
on store/trim; recency is in-process and modification time is used on reopen.
Maintenance work is entry-count bounded. An over-capacity existing directory
requires explicit maintenance. Imported and exported data are never evicted.
Call `release` on cache leases and `shutdown` on the cache before tearing down
project paths or the memory manager.

## Overlay behavior and limitations

Read/query fall through only on NotFound; other errors stop resolution.
Enumeration merges by priority, suppressing names found in higher sources;
callbacks are synchronous and must not reenter VFS. Mounts are maintained in
priority order, eliminating per-resolution sorting. Namespace matching and
lease-slot searches remain bounded linear scans. Pack sources and catalog
integration require the missing Streaming/Pack module. The engine's actual
bootstrap must call these APIs; this Core distribution has no parent runtime
or editor entry point. Windows changes are unqualified by a Windows build.
