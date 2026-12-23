# Regression and qualification tests

From a clean self-contained source checkout, on Linux:

```
util/regression.sh
```

This configures CMake, builds standalone tests and runs **all fourteen CTest suites**,
including the isolated mock hub and upgrade/rollback test. Needs CMake 3.20+, a
C99 compiler and Python 3. No production configuration is read: every persistence,
HTTP and upgrade test uses a fresh temporary directory; all HTTP listeners bind
127.0.0.1. Test data is synthetic. Give the runner permission to bind loopback.
No test contacts the production InterBBS hub.

On Windows with a native MinGW toolchain and Python:

```
cmake -S . -B build-test -DAPR_TESTS_ONLY=ON
cmake --build build-test
ctest --test-dir build-test --output-on-failure
```

On a test machine without CMake, transfer the test executables and tests/ then
run `python tests/run.py <binary-directory>`. This executes all of them except `mixed_interbbs`.
The x86 executables can be tested using a 64-bit Python host on Windows 10 x64.
Do not use a test_driver executable as a game executable.

C regression targets explicitly undefine NDEBUG and reject builds with disabled
assertions. Python scripts likewise reject optimized assertion-free execution.

The suites cover board rules/100,000 deterministic seeds/forced fallback;
clock-driven Daily rollover and eligibility; mouse/keyboard gestures; concurrent
player persistence and write faults; queue/HTTP status/fault/crash/replay cases;
original v1.0.7 upgrade/rollback with 550 players and checkpoints; inherited
kernel handles; multiprocess locking/sharing; legacy and damaged-file integrity.
The
`finale` suite runs the real Story code through a drop in the last battle;
`history` checks that score snapshots stay bounded; `permissions` checks that
files made by another account stay usable. Run the last one as root for its
two-account cases (the Linux CI job does):
`sudo python3 tests/permissions.py build-regression/test_driver`.
The baseline reproduction is `python tests/baseline.py <original-driver>`.

`tests/legacy-v107/` contains byte-identical persistence sources and headers from
commit 489bbc0; do not update those files to make a future compatibility test
pass. The test harness generates realistic fields through the original
serializer, then replaces only its isolated binary. It inventories file SHA256s,
exports all fields, verifies complete eligible population and legacy event IDs,
and tests old readers after current saves. Supply a fourth argument to
`tests/upgrade.py new-driver old-driver report.json` to retain its structured
inventory/field report. Earlier repository versions share this serializer;
optional-preference and unknown-key fixtures are also exercised. No real player
records are used.

For a full application, omit APR_TESTS_ONLY; OpenDoors is included (unmodified).
Production builds should use `-DBUILD_TESTING=OFF -DAPR_TESTING=OFF`. Fault hooks
exist only in regression targets; the forced board hook exists only in
test_board. Daily clock and headless input stubs live entirely in tests/.

Sanitizers and performance:

```
util/regression.sh -DCMAKE_C_COMPILER=clang -DCMAKE_C_FLAGS='-fsanitize=address,undefined -fno-omit-frame-pointer -g'
python3 tests/benchmark.py build-test/test_driver build-test/legacy_driver
APR_DRIVER_PREFIX='valgrind --quiet --leak-check=full --track-fds=yes --errors-for-leak-kinds=all --error-exitcode=99' python3 tests/test_hub.py build-test/test_driver
```

Use a different APR_REGRESSION_BUILD when changing compilers. LeakSanitizer must
run outside tracers that prevent its process inspection. Valgrind's prefix
instruments the current driver, not curl itself. GitHub Actions configuration is
provided in .github/workflows.


The `mixed_interbbs` suite reproducibly builds the complete unchanged baseline client plus the current
client, then runs a four-BBS loopback network with signing, all three score
modes, bidirectional chat/cache visibility, staggered upgrades, retry/dedup,
quarantine/replay and rollback. It compares 1,461 same-date Daily definitions.
This suite needs full OpenDoors builds, CMake, `cc` and the platform HTTP helper;
the standalone `tests/run.py` qualification remains available on native
hosts. See INTERBBS-COMPATIBILITY.md for scope and executed results.

Optional actual Linux OpenDoors integration with an already-qualified full binary:

```
python3 tests/integration_smoke.py build-integration/new-empty-test build-native/anetprism
```

The destination must be a new isolated directory. It creates synthetic players
and DOOR32 files, drives an inherited loopback TCP socket, retains terminal logs
and checks save/disconnect/terminal cleanup. It needs the Daily comparison helper
created by the focused mixed_interbbs CTest in build-test/mixed-clients. It does
not configure a production BBS or contact a hub. Archive verification after packaging:

```
python3 util/inspect_release.py releases/anetprism_v1.1.0
```

It compares each packaged program with `util/release-binaries.sha256`.
