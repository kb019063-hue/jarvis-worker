# The network fuzzer is not yet a make target or a sanitizer-run part

`tools/fuzz/fuzz_network.py` runs on its own (`python3 tools/fuzz/fuzz_network.py --binary build/litebird`) and CI runs it through a direct step of `.github/workflows/ci.yml` in the build job, but it is not part of `make fuzz`, not a part of `asan-fuzz`, and so the sanitizer run never fuzzes the wire. Every other fuzzer of `tools/fuzz/` is: `FUZZ_PARTS := fuzz-pages fuzz-pipeline fuzz-xml fuzz-media fuzz-color fuzz-brotli`, each a Makefile target, `make fuzz` running them one after another, and `make asan-fuzz` running the parts against the sanitizer build — which is where a parse bug in a hostile response would actually be caught (the corpus's own docstring says so).

The wiring was left out of Phase 688 on purpose: the Makefile is held by open pull requests #565 (AV1) and #689 (the shaping-probe WOFF link), and a pull request changes no file another open pull request holds. The step in `ci.yml` is the collision-free half of the wiring; the Makefile half is this row.

**Still open:** add a `fuzz-network` target (`@python3 tools/fuzz/fuzz_network.py --binary $(TARGET)`, with an iterations/seed/timeout passthrough the way `fuzz-brotli` passes `BROTLI_VERIFY_FLAGS`), add it to `FUZZ_PARTS` so `make fuzz` and `make asan-fuzz` run it, and replace the direct `ci.yml` step with `make fuzz-network` so the two halves say one thing. `tools/ci/check_ci_parts.py` polices the `asan-*` parts when they change, so it must pass after the edit.

## Files

`Makefile`, `.github/workflows/ci.yml`

## Described in

[`docs/phases/688-a-mock-server-network-fuzzer.md`](docs/phases/688-a-mock-server-network-fuzzer.md), section "What is deliberately not here"

## Note

Start after #565 and #689 have landed (or after their Makefile hunks are on `main`): `git show` either for the shape of its fuzz target, then `make -j2 fuzz-network` and `python3 tools/ci/check_ci_parts.py`. The sanitizer half is the point: run `python3 tools/fuzz/fuzz_network.py --binary build-asan/litebird --iterations 40 --timeout 30` once by hand before trusting it in a job.
