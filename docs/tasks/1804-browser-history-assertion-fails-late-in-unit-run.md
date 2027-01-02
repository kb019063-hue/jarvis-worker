# Browser-server history assertion fails late in a normal unit run

**Still open:** explain or reproduce the browser-server `/api/back` assertion
failure late in Phase 1804's reconciled ordinary whole-unit run, without
changing response expectations, timeouts, the suite order, process lifetime,
allocator settings or memory-pressure policy. The exact original suite passes
once in isolation; that does not establish the cause or exonerate this branch.

## Files

`tests/test_suite.cpp`: `web_browser_server_and_http11_gzip_chunked_cors_and_gui_e2e`,
line 20051 on main `6fe8e8b6a976a506262c8092225a636f3d974189`;
`src/shell/WebBrowserServer.cpp`, `src/net/ResourceLoader.cpp`, and the normal
whole-test process. Any implementation or harness change needs a separate
claim; this record changes no runtime or test policy.

## Described in

[Phase 1804](../phases/1804-internals-active-descendant-default.md), after
merging landed main and independently owned Phase 1810. This is not the
prior 906 timing failure, nor main CI's intermittent 1516 worker-state
assertion, nor an ElementInternals browser/native assertion failure.

## Note

Source `edd18bdeb` includes actual main `6fe8e8b`. Only production delta
against that main is the 27-line Internals default binding. Test source is
byte-identical to main. Ran exclusively, with core dumps disabled:

```
make -j1 test
```

The run ends with make exit 2 after **1340 PASSED markers / 1341 tests
started**, at the original assertion:

```cpp
assert(back_resp.success && back_resp.body.find("/demo/index.html") != std::string::npos);
```

The last memory observation just before exit: `test_suite` **3,825,756 KiB
RSS**, host **87 MiB available**, no swap. A stop request then found the
process **already exited**; do not report that as a controlled pre-failure
stop, a successful full run, or a sanitizer finding. The failing response
itself was not captured, and the observation does not prove that memory,
network scheduling, navigation state, another suite, or the new API caused
it. No new memory-exhausting whole-run retry or matched-pressure escalation
was made. Later cross-origin target checks were not reached.

One exact original isolated wrapper, with the full process ended and
memory released, passes:

```
make -j1 suite SUITE=web_browser_server_and_http11_gzip_chunked_cors_and_gui_e2e
```

That pass differs in process history and memory footprint and establishes
only the isolated result. It does not solve the original failure. A clean
main whole-local retry is not justified at the observed headroom; full
normal and sanitizer/deep CI coverage is still required before landing.

Normal CLI SHA256:
`5e22725fce86957caf8333f87ee047d178a692e01a1413b574a97c54e0d1ced1`.
Normal test binary SHA256:
`3d743594a72c295eeff8f43cba520d17b8ab72c045f95b94f97c343c8cf0e786`.
Generated logs `/tmp/bramble1804-reconciled-full-test.log` and
`/tmp/bramble1804-reconciled-http-isolated.log` are not required to retain
these exact observations. New checks on later revisions must name them
rather than retroactively relabel this failed run as passed.
