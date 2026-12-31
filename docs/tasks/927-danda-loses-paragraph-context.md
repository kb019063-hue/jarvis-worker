# Danda loses paragraph context at word and digit boundaries

~~**Still open:** the shaping/layout boundary does not pass full paragraph
script context to an isolated word.~~ **Done in #1650**: the paragraph's
strong-script endpoints are resolved around each word and passed as a plan
(`FontRenderer::danda_context_plan`), so an isolated danda takes the browser's
plan — Dev2 at a Devanagari edge, the shared neighbour script when both sides
agree, the default plan when the paragraph has none. Isolated dandas and
spaced Latin pairs now match Chromium; bounded cases and the digit-policy
cases below are unchanged.

The independent Chromium158/main/PR trial in Phase 927 keeps eight existing
wrong answers visible after its ten improvements (zero LOST):

- Isolated U+0964/U+0965: engine width60px, browser20px with the synthetic
  feature sentinel font. The no-context legacy Dev2 fallback is preserved.
- `क0।X` / `A।0क` and their U+0965 equivalents: engine180/200px,
  browser200/220px. Existing digit/Common-run policy splits the digit from
  the supported Indic plan. Phase 927 changes no digit policy.
- `A । X` / `A ॥ X`: engine160px, browser120px. Shaping the whole string
  directly chooses the expected Latin plan, but word-by-word layout loses
  that context. These two independent HarfBuzz expectations remain a
  failing CLI diagnostic, not a passing floor.

Reproduce after building Phase 927's configured CLI:

```
python3 tests/font/927-check-devanagari-script-render.py --diagnostic-context
```

Current result **0/2**, exit1, before the repair; **2/2** after it (PR #1650).
For the separate
209-question browser trial, see the phase's `927-build-browser-trial.py` and
`tools/watch/try.sh` commands. A future repair must preserve the already-right
mixed, leading/trailing Indic, doubled and spaced Indic cases. Merely making
all unbounded danda Latin lost those cases during Phase 927's trial and was
rejected before landing. General ScriptExtensions and paragraph-context
propagation need their own contract; do not fix this with a font-specific
advance or by relaxing the diagnostic.

## Files

`src/render/FontRenderer.cpp`, `src/layout/LayoutTree.cpp`,
`tests/font/927-build-browser-trial.py`,
`tests/font/927-check-devanagari-script-render.py`.

## Described in

[Phase 927](../phases/927-devanagari-script-itemization.md),
[finding 927](../findings/927-danda-punctuation-forced-devanagari.md).

## Note

Pre-existing mismatches, unchanged by the final candidate. The compatibility
fallback avoids a regression; it is not a claim of complete browser parity.
