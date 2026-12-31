# The approved own-sanitizer-suite build exhausts sandbox headroom

**Open, measured while verifying PR #1638 (Bramble).** This is a compiler/build
resource blocker, separate from the old full-process Worker runtime blocker.
No feature assertion failed: the selected sanitizer suite never ran. No claim
is made that the shadow-root change caused the compiler's footprint, or that
current main reproduces it; no clean-main sanitizer control was attempted.

## Approved command and exact observation

After pushing `f8ae12a07`, ran only the approved wrapper, single-threaded:

```sh
make -j1 asan-suite SUITE=tests/suites/1638-element-internals-shadow-root.cpp
```

No full local `make asan`, `make deep`, or `make asan-unit` was run. No other
heavy build/test ran beside it. The wrapper:

1. Successfully built `build-asan/litebird` with the unchanged engine flags
   `-std=c++20 -O1 -g -fno-var-tracking -Wall -Wextra -Iinclude -MMD -MP
   -fsanitize=address,undefined -fno-omit-frame-pointer`.
2. Began compiling the combined `tests/test_suite.cpp` translation unit,
   including all numbered suite files, with the wrapper's existing
   **`TEST_OPT='-O0 -g0'`** override. This is already its low-memory path,
   not an accidental optimized/debug unit compilation.
3. At a sample 4 minutes 35 seconds into that compiler process, `cc1plus`
   held **3,832,252 KiB RSS** (about 3.65 GiB); system MemAvailable was only
   **87 MiB** in the 3.9 GiB/swap-zero sandbox. Parent
   `memory.max=3997061120` was unchanged. No other large process was present.
4. Stopped the whole approved command through the process tool to protect
   the sandbox. This is **interrupted compilation**, not a failed test,
   sanitizer report, timed-out suite, completed make result, or pass.

Immediately after stopping, MemAvailable recovered to about 3.7 GiB and the
compiler/make process group was gone. Parent `high`, `max`, `oom`, and
`oom_kill` counters were all zero. No `build-asan/test_suite` or completed
`build-asan/test_suite.o` existed. Do not repeat this near-limit compile here
or run the whole sanitizer unit binary as a workaround.

The successfully built sanitizer CLI has SHA256
`a62d3d1ae5a2acaaf9f0dfcf0d83cad7ae117deb6ff21ace05150ae0b63cc42c`.
It was subsequently used by the unchanged `make -j1 asan-fuzz` recipe,
exclusively and sequentially: all seven parts complete, exit 0, zero findings.
Those checks avoid compiling the unit translation unit and **cannot replace**
the unexecuted feature sanitizer suite. The normal feature and 1605 regression
suites pass, as documented in [the phase](../phases/1638-element-internals-shadow-root.md).

Generated build output: `/tmp/bramble1638-own-asan-suite.log`. The command,
flags, resource sample and interruption classification above are the durable
evidence if that log or the large ignored build is lost on replacement.

## Safe completion boundary

The approved own-suite path must either fit its supported sandbox with
measured headroom or refuse safely before near-exhaustion. Any compilation
isolation/harness change belongs in its own bounded task; preserve the exact
selected suite, engine sanitizer instrumentation, original assertions, and
CI's whole-suite coverage. Do not add an unapproved manual sanitizer driver,
disable instrumentation, count the normal suite/fuzz as a sanitizer-suite
pass, or silently broaden this feature PR into a harness rewrite. A larger
permitted verification environment can run the unchanged wrapper and record
its actual result. Until then, PR #1638's own sanitizer verification is pending.
