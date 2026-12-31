# Phase 1614 — A CRL's own dates are exercised: an expired CRL and one not yet valid

- **Finding:** [1614 — The CRL's validity window was never exercised](../findings/1614-the-crls-validity-window-was-never-exercised.md)
- **Task:** [HTTPS certificate test coverage remains partial.](../tasks/https-certificate-test-coverage-remains-partial.md)
- **Harness:** `tools/security/verify_https.py`
- **Suite:** `tests/suites/1614-https-crl-dates.cpp`
- **Pull request:** `#1614`
- **Date:** 2026-12-29

## What was wrong

Every CRL in the HTTPS fixtures was made good for the next two days:
`openssl ca -gencrl -crldays 2` is the only form of the command this
repository used, and `-crldays` can only say "this many days from now". A
CRL is a signed statement with a window of its own, and the two ways that
window can be wrong — it closed before the check, or it has not opened yet —
were not fixtures that could be built at all. The task file said so:

> An expired-CRL fixture is not here: `openssl ca -gencrl` cannot put a
> nextUpdate in the past, and no new Python dependency is taken for it.

The engine's own verify callback enumerates exactly those two codes — "CRL
not yet valid (11), CRL has expired (12)" — in the family it waives at the
anchor's depth, so the codes were named in the source and exercised by
nothing.

The claim that `openssl ca -gencrl` could not write a CRL's dates was true of
the options the harness used and false of the tool: OpenSSL 3.0's `ca` takes
`-crl_lastupdate` and `-crl_nextupdate`, and the dates are signed into the
CRL as it is written. (A CRL whose dates were patched afterwards would fail
the *signature* check instead — code 8, a different fault — which is why the
dates are written and signed together rather than edited.)

## What changed

### 1. The harness builds two CRLs with windows of their own

`dated_crl()` writes a CRL whose `lastUpdate` and `nextUpdate` are the ones
asked for. The two fixtures are:

| fixture | `lastUpdate` | `nextUpdate` | OpenSSL's answer |
| --- | --- | --- | --- |
| the expired CRL | three days ago | two days ago | code 12, `CRL has expired` |
| the not-yet-valid CRL | in two days | in three days | code 11, `CRL is not yet valid` |

The control is the CRL this harness has always made: good for the next two
days. It has to keep the chain acceptable, so that the two refusals below are
the dates' doing and not the CRL check refusing everything.

### 2. The two code names are earned from `openssl verify`, not written down

`confirm_verify_names` builds the two fixtures too and reads the codes back
over the table, the way it already does for the revocation, path-length,
purpose and name-constraint names. The table now learns

```
11: 'CRL is not yet valid'
12: 'CRL has expired'
```

from the tool that decides, and `CODE_FOR_REASON` carries the same two
strings. The names are not typed from memory: an earlier draft of that table
had 64 as "hostname mismatch" and 79 as "invalid CA", and the run showed both
were wrong.

### 3. Two differential cases, held to Python's `ssl`

Each case is decided twice on the same bytes: by Python's verifying `ssl`
client and by Litebird's CLI. A refusal must be a certificate failure with
the right code and no HTTP byte reaching the server; an acceptance must
render the marker the fixture served.

| case | Python `ssl` | Litebird |
| --- | --- | --- |
| a CRL that has expired | `CRL has expired` | refused, code 12 `CRL has expired` |
| a CRL that is not yet valid | `CRL is not yet valid` | refused, code 11 `CRL is not yet valid` |

### 4. An in-process suite holds the same two answers

`tests/suites/1614-https-crl-dates.cpp` builds the CA, the leaf and the three
CRLs, serves the leaf over a loopback TLS server, and asks the engine for
each in turn: the control is accepted with its body, the expired CRL is
refused with `certificate verification failed (code 12` and no request
reaching the server, the not-yet-valid CRL with code 11.

The suite was made to fail: with the expected code changed from 12 to 13 it
stops at the assertion (`tests/suites/1614-https-crl-dates.cpp:263`), so the
two refusals are read out of the engine and not assumed.

### 5. The task file's own links are rewritten

The task file this phase writes in held 14 links written from the repository
root (`docs/phases/1096-….md`), which GitHub resolves from the file that
holds them and so shows broken. `tools/docs_relative_links.py`'s own rule
rewrote them (`../phases/1096-….md`), and the same tool now finds none left
in that file: a task's file changes only in the pull request for that task,
so its links are that pull request's to rewrite.

### 6. No engine change was needed

`src/net/ResourceLoader.cpp` is unchanged. The engine already refused both
fixtures exactly as OpenSSL does; what was missing was a fixture that could
expose a regression in that check. This phase is the missing coverage, not a
claim of an engine behaviour change — and it is the second time this task
file's answer has been "the finding is the blind spot, not a bug behind it"
(Phase 1271 for purpose and name constraints, Phase 1285 for the `iPAddress`
subtrees).

## How it is verified

- `make security-https` → **73 HTTPS cases; 0 failures** (71 before). The two
  new ones are the expired CRL and the not-yet-valid CRL; the other 71 are
  unchanged.
- `make suite SUITE=tests/suites/1614-https-crl-dates.cpp` → **1 suite
  passed**: the control is accepted, the expired CRL is refused with code 12,
  the not-yet-valid CRL with code 11, and no HTTP request reaches the server
  for either refusal.
- The suite is not vacuous: with the expected code changed to 13 it fails.
- The suite is clean under the sanitizers. `make asan-suite` compiles the
  whole 982-suite translation unit in one go, which no longer fits this
  sandbox (3.9 GB, no swap; it was measured at 1.8 GB with 634 suites on 30
  November 2026, and the compiler is now killed), so the suite was built into
  a one-suite sanitizer binary instead — the same `tests/test_suite.cpp`, the
  same ASan+UBSan flags, a `suite_files.inc` holding only this file. It
  passes with no report, and the sanitizer in that binary is live: a
  deliberate heap-buffer-overflow in the suite is reported as
  `AddressSanitizer: heap-buffer-overflow`, so the clean run is coverage and
  not a blind binary. CI runs the sanitizer unit suites over the whole tree.
- `python3 -m py_compile tools/security/verify_https.py` and `git diff --check`
  pass.

## What is still open

The CRL's other date is still not covered: a CRL whose `nextUpdate` field is
malformed (OpenSSL's code 13, `error in CRL next update field`) has no
fixture, because a CRL with a broken field cannot be signed with one.

Online OCSP/CRL retrieval, default-on revocation, pinning, TLS 1.3
resumption and an independent TLS implementation remain open in the task, as
they were before this phase.

The two fixtures need OpenSSL 3.0's `-crl_lastupdate` and `-crl_nextupdate`.
Where the tool is older the harness prints `SKIP the CRL dates` and the suite
says that the case was not run, and the control still runs: a coverage gap is
said out loud rather than passed over.
