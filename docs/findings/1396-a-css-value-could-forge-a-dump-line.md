# Finding 1396 — A CSS declaration value could forge a line of --dump-css

**Severity:** log-line spoofing in a human dump: page text broke out of
its field and wrote a line of the dump itself.

Phase 1370 gave dumps a single-line filter, `terminal_safe_line`, for
page-controlled fields embedded in one structured line, and applied it to
comment and processing-instruction fields only. Measured for Phase 1396,
the two fields the CLI prints itself still used the multi-line filter:
a declaration value in `--dump-css` carrying a literal newline printed
that newline, so `--k2: one\ntwo` dumped as one declaration line and an
unindented `two` line the dump never wrote; a tab in a value passed
through raw. The `--dump-paint` text field is the same shape but no
craft reached it — layout segments text at its line and tab breaks
before a `DrawText` command exists (five crafts measured, `<pre>`,
`white-space: pre`, generated content, SVG text) — so it was switched by
construction and its checks are a pin, recorded as such.

Phase 1396 routes all three printings in `src/main.cpp` (declaration
property and value, paint text) through `terminal_safe_line`. Evidence:
the extended Phase 379 verifier fails exactly its two new CSS checks on
the unmodified binary (14/16) and passes 16/16 here; `make test`
1218/1218; every corpus at its total.

Recorded, not claimed: the DOM attribute line is Phase 1393's, in flight
in `src/dom/Node.cpp`; the layout dump's `id` and `text` fields and the
document dump's title still retain tabs and newlines behind files that
open pull requests claim. Text nodes keep their newlines on purpose
(Phase 368), and console output is unchanged (Phase 1370).
