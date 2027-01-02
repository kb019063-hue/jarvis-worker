# Four tests were skipped by the kernel's argv limit

**The conformance runner handed each test to the binary as one
`--run-js` argument, and four tests could not be one argument.**
Three RegExp-modifier tests carry a U+0000 byte in their source,
and an argument cannot hold a NUL; spawning them raised
`OSError`/`ValueError`, which the runner recorded as `skip`.
The fourth, `property-escapes/generated/strings/RGI_Emoji.js`,
assembles to ~140 KB — past the kernel's per-argument limit —
and was skipped the same way. Nothing about the engine was being
measured for any of them: the scoreboard simply had fewer tests
than it claimed (`built-ins/RegExp` with `annexB` read 2,951 pass,
10 fail, **4 skip** of 2,965).

Fixed in Phase 1777 by running each script from a temporary file
under the binary's `--run-script` mode with a shared blank page —
whose exit contract (1 iff an exception went uncaught) is the one
the runner's classification already assumes, verified against
the exact assembled scripts, end-marker and appended-failure
included. The four tests now run and pass; the graded set is
unchanged at 15,669 of 15,686 (finding 1777).
[phase](../phases/1777-test262-scripts-run-from-files.md),
[finding](../findings/1777-a-skip-is-a-scoreboard-lie.md).

## Files

- `tools/conformance/run_test262.py`
