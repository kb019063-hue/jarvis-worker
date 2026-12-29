# Five more rows of "Open tasks" are done, and the table still says open

Found on 29 December 2026, checking the open rows after #1590 landed the
first set: five rows have nothing left in them, each read whole and probed
against the engine on `5a58280` (`build/litebird --run-script` pages of my
own; answers below). The rule that lets this pull request strike them —
a document-only pull request may strike a row whose work is in the tree
when the strike is the only change to the row and every phase named has a
write-up — is `AGENTS.md` point 4, enforced by `struck_only` in
`tools/ci/check_pr.py`; #1590 (docs/tasks/1574) is the first use of it, and
rows 46, 116 and 117 from that audit are not in this set because their
remainders are real.

**Done in #1619** (no phase, no finding: a document-only pull request): the
five rows struck in `AGENTS.md` with phase links only (see the Note), and
this file's own row struck with them. Measured 29 December 2026 on
`5a58280`; every probe in the table answers as its phases left it.

| row | done in | evidence |
| :--- | :--- | :--- |
| `Reflect.get`/`Reflect.set` use the receiver they are given | Phases 414 and 462 | probe: an accessor on the prototype answers the receiver's tag through `Reflect.get`; `Reflect.set(target, "x", 7, recv)` creates `x` on `recv` and leaves the target's `1`; a proxy's get trap receives the caller's receiver. The file's struck-through remainders (Proxy since Phase 1323, follow-through 1416, dispose symbols 1011) are other rows' closures; `using` parsing is a different row's question |
| `apply` throws the caller's realm's TypeError | Phase 1540 | probe in a page: the iframe realm's `Function.prototype.apply` on a non-callable throws an error whose constructor is the iframe's `TypeError` (`instanceof` it, not the local one), and the non-object argArray refusal likewise. In code, the installing realm's prototype is captured where `call`/`apply` are defined (`BuiltinsObject.cpp:2702`) |
| Legacy Date time fields are bounded | Phase 584 | probe: 27 leading zeros in the minutes field still parse (60000); an oversized minutes field answers `NaN`, not a wrapped overflow. Suite 584 pins the same shapes in minute, second and GMT-offset fields, with and without a `0000` prefix, zeros to 78 digits |
| Date month normalization avoids an unsafe cast | Phases 594 and 1343 | probe: a month of ±10^16 answers `NaN`; `Date.UTC(500000, 0, 1, -4365641328)` answers `0` and one hour past the range maximum answers `NaN` — Phase 594's leftover, the year-cutoff guard, was replaced by Phase 1343's measured +-8.64e15 boundary |
| XML serialization writes `xmlns=""` when it means something | Phase 360 | probe: `--xml-canonical` on `<root xmlns="" xmlns:foo="urn:bar"/>` keeps the empty declaration. What the file lists as still open is not engine work: `serializer-standard-moved` waits on the upstream WPT fix (wpt#64508) and a re-vendor, and the `another-tree`/`not-well-formed` lines expect output that is not well-formed XML (upstream faults 44 and 45), which the engine refuses on purpose |

**Still open:** nothing of this task. The five struck rows wait for the
landing session's move to `docs/tasks-done.md`, as every struck row does;
the XML row's lines stay in `tests/wpt/expected-failures.txt` until the
upstream fix is re-vendored, which is no remainder of this task's to chase.

## Files

`AGENTS.md` (the five strikes and this file's row),
`docs/tasks/1619-five-more-rows-of-open-tasks-are-done.md` (this file)

## Described in

`AGENTS.md`, "The files every pull request changes", point 4 (the strike
rule); `docs/tasks/1574-eleven-rows-of-open-tasks-are-done.md` and #1590,
the first audit and strikes under it; `docs/rules/files.md`, 28 December
2026 entry.

## Note

The strikes preserve each row byte-for-byte outside the strike itself, with
phase links only: `AGENTS.md` weighed 80,866 of its (already raised) 82,000
bytes without the waiting rows on 29 December 2026, and the canonical
phase-and-finding form does not fit what is left. Every constructed strike
passes `struck_only` against `main`'s checker before it is committed.
Struck in #1619 on that shape.
