# The network fuzzer is not yet a make target or a sanitizer-run part

**Done in Phase 749** ([phase](../phases/749-the-network-fuzzer-row-is-struck.md),
[finding](../findings/749-the-row-went-on-saying-open.md)) — the strike that
records the work, which is **#725**'s (4 December 2026): the three things
listed below as still open are on `main`. `make fuzz-network` is a target of
the `Makefile`, a part of `FUZZ_PARTS` (so `make fuzz` and `make asan-fuzz`
run it), and the step of `ci.yml` calls it, so the make target is the one place
the invocation lives. The row of the table is struck through; this file is what
the wiring did.

`tools/fuzz/fuzz_network.py` runs on its own (`python3 tools/fuzz/fuzz_network.py --binary build/litebird`) and CI ran it through a direct step of `.github/workflows/ci.yml` in the build job, but it was not part of `make fuzz`, not a part of `asan-fuzz`, and so the sanitizer run never fuzzed the wire. Every other fuzzer of `tools/fuzz/` was: `FUZZ_PARTS := fuzz-pages fuzz-pipeline fuzz-xml fuzz-media fuzz-color fuzz-brotli`, each a Makefile target, `make fuzz` running them one after another, and `make asan-fuzz` running the parts against the sanitizer build — which is where a parse bug in a hostile response would actually be caught (the corpus's own docstring says so).

The wiring was left out of Phase 688 on purpose: the Makefile was held by open pull requests #565 (AV1) and #689 (the shaping-probe WOFF link), and a pull request changes no file another open pull request holds. Both landed, and #725 then added the `fuzz-network` target (`@python3 tools/fuzz/fuzz_network.py --binary $(TARGET) $(FUZZ_NETWORK_FLAGS)`), with the same iterations/seed/timeout passthrough `fuzz-brotli` gives `BROTLI_VERIFY_FLAGS`, put it into `FUZZ_PARTS`, and replaced the direct `ci.yml` step with `make fuzz-network`. `tools/ci/check_ci_parts.py` polices the `asan-*` parts when they change and passed after the edit.

## Files

`Makefile`, `.github/workflows/ci.yml`

## Described in

[`docs/phases/688-a-mock-server-network-fuzzer.md`](docs/phases/688-a-mock-server-network-fuzzer.md),
section "What is deliberately not here"; [Phase 749](../phases/749-the-network-fuzzer-row-is-struck.md),
[finding 749](../findings/749-the-row-went-on-saying-open.md)

## Note

`make fuzz-network` needs `build/litebird`; against the sanitizer build it runs as one of the seven parts of `make asan-fuzz`. The hand-run the wiring was verified with, before it was trusted in a job: `python3 tools/fuzz/fuzz_network.py --binary build-asan/litebird --iterations 40 --timeout 30`.
