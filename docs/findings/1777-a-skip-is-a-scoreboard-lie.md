# Finding 1777 — a skip is a scoreboard lie

**Finding 1777, Phase 1777.** The four skipped tests were not
engine failures, and that is exactly why they were dangerous:
the runner's summary line read "2,951 pass, 10 fail, 4 skip" and
every reader (including several phases of this project) treated
the skip count as weather. Skips that come from the harness, not
the engine, silently shrink the measured corpus — the documents
publish pass counts against the full denominator, and a test
that never ran is indistinguishable in the output from one that
passed. The honest states are pass, fail, crash, timeout; skip
should mean only "this runner cannot run this kind of test"
(modules, by design), never "the spawn failed".

The fix is boring in the right way: stop passing the program as
an argument. Files have no NUL restriction and no length cap
that matters here, and the binary already had the mode that
reads them, with the same exit contract. Two smaller lessons
ride along. First, workarounds outlive their reasons: the
runner already carried one (host hooks only when `$262` appears,
added when the assembled script outgrew argv once before) — it
stays, but now as a scoping choice rather than a size necessity,
and its comment should say so. Second, staleness compounds:
the runner's own docstring still listed `IsHTMLDDA` among the
`$262` members not provided, two phases after the engine grew
the object and the hooks began handing it over. Phase 1777
corrects that line while it is in the file; the general rule is
that a docstring enumerating what a harness *cannot* do needs
re-reading whenever the engine grows.
