# Phase 647: skip unused JSON source text

Phase 541 stopped inserting source records into the map when `JSON.parse`
has no callable reviver, but `parse_value` still made a `substr` for every
primitive and stored it in `last_source`, only to discard it. Now it returns
the parsed value immediately in that mode. A callable reviver still records
all source text and all holder/key entries as before. This is an allocation
and copying reduction, not a change in the parsed JSON result.

The focused suite checks callable, absent and non-callable revivers, duplicate
keys, nested/reentrant parses, source eligibility on replacement/deletion,
escapes, signed zero, infinity and syntax errors. Unlike a semantic bug fix,
these correctness assertions are expected to pass on the old implementation;
they guard the observable result of the performance change. The independent
`python3 tools/conformance/verify_json_reviver_source.py` compares eight source
scenarios with Node v22.22.3 (8/8), and `--benchmark` times five no-reviver
parses of a 100001-string array in each of seven processes. Timing is
workload- and machine-dependent, not a CI threshold.

Node v22.22.3 is not an oracle for every mutation: replacing parsed `-0` with
`+0` gives its reviver the new value but the old `-0` source, whereas
ECMA-262's SameValue comparison distinguishes them. The suite asserts no
source there; the Node comparator deliberately excludes that case.

**Still open:** a callable reviver retains a source map and an owning string
per primitive; its memory use remains unmeasured. The benefit here only
applies when no callable reviver is provided. The stale task note's claim that
duplicate-key behavior was unasserted was already resolved by Phase 541.
