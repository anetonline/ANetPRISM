# Upgrading to ANetPRISM 1.1.3

**From 1.1.0, 1.1.1 or 1.1.2:** stop every node and sync job, replace the program, and start again; nothing is converted. **From 1.0.8, 1.0.9 or 1.0.10:** stop every node and sync job, back up, replace the
program, and start again. Nothing is converted. (1.1.0 adds a `pref_color`
line to each player file the first time that player plays; older versions
ignore it, so rolling back is safe.) **From 1.0.7 or earlier:** follow all of this
page.

## Stop and back up

Stop **every ANetPRISM node and every scheduled/background synchronization job**
before replacing binaries. Wait for their processes to exit. Mixed 1.0.7 and later
processes **sharing the same local installation/data directory** are unsafe:
the versions use different local lock implementations. A coordinated restart
of that installation is required, including when rolling back.

**Separate BBS installations may run any versions from v1.0.7 on simultaneously** in the
same InterBBS community. The existing network protocol and hub configuration
are retained; sysops do not need to upgrade together. See
[InterBBS compatibility](INTERBBS-COMPATIBILITY.md) for executed coverage.

Back up the **complete installation**, including the executable, data/, hub/,
names.dat, player files, scores.tsv, outbox, cursor, cached leaderboards,
configuration, permissions and any locally retained history. Keep the backup
outside the installation. Inventory/checksum the backup before proceeding.
Never delete data/ or hub/ to resolve an upgrade problem.

## Replace the application

Extract the release into a separate staging directory and inspect it. Copy only
the executable and desired documentation into the existing installation. Do not
replace data/, hub/ or sysop configuration. Release archives do not include
installation-specific player data, score queues, checkpoints or credentials.
No conversion is required. Keep the executable's existing working directory.
Check `anetprism --version` (Windows: `anetprism.exe --version`) reports 1.1.3.

**Linux and Raspberry Pi:** `data/` and `hub/` should belong to the user the BBS
runs the door as. `anetprism --sync` (including from cron) and
`anetprism --rebuild-scores` are best run as that user; run as root, they give
the files they make to whoever owns the folder. 1.0.8 could leave files there
that the door couldn't open, so that new players were turned away or InterBBS
scores stopped. To repair that, run both commands once as root with 1.0.9 or later, or
give everything under `data/` back to the BBS user with `chown`.

After stopping all old processes, inspect old `data/interbbs-sync.lock` and
`data/players/*.lock` **directories**. Old sync locks have no verifiable PID;
1.0.8 and later refuse to guess whether an old worker is alive. Remove an abandoned
legacy directory only after confirming all old workers/nodes are stopped.
Do not remove persistent `*.guard` **files**: deleting one can split a kernel
lock between different inodes while another process holds or acquires it.
Kernel locks release automatically on process/handle termination.

## Verify and restart

Retain the backup while checking representative new and experienced characters:
identity, career, stage, tier, upgrades, shards, Daily date/score/eligibility,
Gauntlet and preferences. Compare player-file checksums/fields with the backup.
A login/save may update last_seen; a leaderboard view may rebuild scores.tsv.
Ranking positions may improve because all eligible players are now considered.
Earned values must not change merely because the binary was upgraded.

Local player files are authoritative. Before rebuilding an existing index,
1.0.8 and later save its original bytes under `data/scores-history/<SHA256>.tsv` and
writes `data/scores-reconciliation.txt`. 1.0.9 and later keep the
oldest snapshot, which is the index from before the first rebuild, and the newest
20, and removes others; copy any you want to keep elsewhere before upgrading.
Compare old snapshots with the current
index if you have orphan, duplicate, corrupt or missing rows. Missing player
files cannot be reconstructed from a score row alone; preserve that evidence
and recover the player from your backup. An unreadable/invalid record fails
closed; no new character is written over it. Fix permissions/sharing conflicts
or restore a verified copy, rather than deleting the record.

Start one node, check the lobby configuration and local rankings, then restart
the remaining nodes and synchronization schedule. Existing outbox bytes, byte
offsets and event IDs remain compatible. Never compact, reorder or edit a
pending outbox, and never reset its cursor to zero to resolve an error.

## Rejected scores and troubleshooting

Read `data/interbbs-sync.log`. Transport/408/429/server errors retain the cursor
for retry; authentication and configuration failures need sysop repair.
Unknown rejections remain pending for review. Known record-specific
400/422 rejections are preserved before advancing the cursor in
`data/interbbs-rejected/<event-id>.raw`, `.json` and `.meta`. Metadata includes
HTTP status, reason, UTC epoch timestamp, original byte offset and an integrity
seal. Preserve all three files and the enrollment identity/secret.

After correcting the server-side cause, replay an unchanged valid rejection:

```
anetprism --replay-rejected <64-character-lowercase-event-id>
```

Replay verifies the sealed raw record and exact canonical request before sending
its original event ID. It retains the evidence after success. Do not edit the
JSON to repair it: modified/unsealed requests and malformed raw records are
refused. Malformed records remain available for investigation; no automatic
repair invents scores. Changing the BBS identity/secret can invalidate historical
seals and changes event-ID derivation; keep your existing configuration.

An incomplete final outbox record remains untouched, and new appends refuse to
join an incomplete tail. Inspect disk errors and recover the tail from backup
before retrying; do not discard earlier complete records. Back up the queue
before any manual repair. Unknown legacy locks also require explicit inspection.

## Rollback

Stop all nodes and sync workers first. The automated upgrade suite verifies that
1.0.7 reads unchanged records and records saved by the current version, including an existing
player's additional earned career/shards. Player-file keys and outbox layout
are unchanged. Immediate binary rollback and player-record rollback after saves
are therefore tested in isolation.

**Queue rollback is more limited.** 1.0.7 does not understand quarantine or its
replay command. If a later version advanced past a rejected record, that record stays in
quarantine and must be retained for replay; 1.0.7 will not upload it. Do not
reset the cursor or rewrite the outbox to make the old worker see it. Prefer
keeping synchronization stopped until 1.0.8 or later is available again. A full restore
of the pre-upgrade backup rolls back all post-upgrade gameplay and may lose new
progress; preserve the current installation before restoring anything. Never
mix a restored cursor with an unrelated/reordered outbox.

The native tests cover local Linux/Windows filesystems. Network filesystem lock
semantics and physical power-loss guarantees depend on the filesystem, storage
and OS. Keep backups even after a successful qualification run.


Historical names in data/scores-reserved.txt prevent missing-record accounts from
becoming blank characters after reconciliation. Retain this file with backups.
Restore a verified player record to recover such an account; do not clear the
reservation to bypass the protection. Run `anetprism --rebuild-scores` for an
explicit local rebuild; it does not contact the hub. Version 1.0.7 cannot enforce
these reservations, so do not roll back and log into missing-record accounts.
