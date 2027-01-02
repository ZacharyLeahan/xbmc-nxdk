# Victus acceptance · January 2, 2027

Victus owns development, testing, coordination, and the engineering record. The [physical session](README.md) is closed and the [hardware queue](../../../../../HARDWARE-QUEUE.md) is idle. No follow-up lease, synchronization, automatic worker or release change is requested. Preserve the original workstation and evidence.

## Scope and verification

The private import preserved eight lab heads under refs/mesh137/final-8f097e91dee7/ with 184 commits beyond 45c87a5c098b443144369206f3da8e3aa1c4e631. The first 116 reached e3b6f60c96d5d316f2bb22594f5c3e8e10027c50. The remaining 68 include final host 8f097e91dee772a815d905a04f89f7f53693f67d. All heads matched the source inventory. No production branch was switched or merged.

The transfer reused five pinned local files. All 71 additional volumes passed SHA-256 checks. Restored 219,114 paths totaling 99,482,525,617 bytes with 72,283 distinct file hashes. Full file readback, both seal identities and the source proof agree. All 18 SQLite databases passed integrity and table checks with 91 tasks, 597 events and 17 control rows. Five ready and 86 review tasks are historical. No leases were resumed.

The inventory covers 23 dependencies, seven patches, 20 modified entries and three untracked entries. The archive already includes the changed contents. Both unchanged Git blobs omitted from the file snapshot were verified from local repositories. Credentials, unrelated files, machine-specific environment installations, caches and Git administrative files remain excluded. Private captures, binaries, logs and machine paths stay outside the repository.

## Independent smoke check

Victus used the final host worktree and a fresh scratch directory with disposable inputs. The xemu 0.8.140 single-worker Linux probe under Python 3.12.10 and LLVM 21.1.8 matched the full verified.json record. PID 1, i686 kernel 6.1.128-0-lts, 1,616 cases, 73,216 pixels, zero mismatches, zero guard errors, one expected deliberate error, checksum 2774177068. This is a correctness check only.

## Next decision

**Defer further H.264 work.** Keep Rowsafe and the other experimental decoders outside production. The [physical evidence](README.md) leaves audio alignment unresolved. Preserve that limitation, the original failures and the separate research issues. No further campaign is scheduled.

Victus follows the [current priorities in #117](https://github.com/ZacharyLeahan/kodi-omega-xbox/issues/117). Qualify Beta 2 against the 720p MPEG-4 Part 2 and stereo AAC reference, address the [LAN interruptions](../../../../../HARDWARE-QUEUE.md#next-overnight-batch) and reconcile [XODK patches](../../../../../XODK-UPSTREAM-CANDIDATES.md) and upstream Omega changes before continuing comparisons. Preserve the frozen candidate and personal installation.
