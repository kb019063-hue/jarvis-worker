# A danda takes the paragraph's script plan

**Phase 1650** passes the paragraph's script context into word shaping, so a danda
(U+0964/U+0965) that stands alone in its word takes the plan its paragraph's
neighbours decide instead of the legacy no-context Devanagari plan. Finding 1650
says why the context had to travel as a plan and not as the word's own preceding
strong script: the browser shapes the paragraph as one run, and a Devanagari edge
on *either* side of the danda keeps the Devanagari plan — a rule a single
"previous strong script" context cannot express.

This phase is row 138 of the board
(`docs/tasks/927-danda-loses-paragraph-context.md`), the open remainder of the
Tier-1 font/shaping lane in `ROADMAP.md` (items 1 and 2, "the single biggest
visual gap"). Phase 927 found the row with its CLI diagnostic and its 209-question
browser trial, and left it open: the engine agreed with Chromium 158 on the ten
normalization contracts and on every bounded danda case, and disagreed on the
eight the row names — two isolated dandas, two spaced Latin pairs, and four
digit-policy cases. The row's text is kept in AGENTS.md until the landing session
moves it, as the rule for a finished row says.

## What changed

- `src/render/FontRenderer.cpp`: `FontRenderer::danda_context_plan(prev_strong,
  next_strong)` is the contract — Devanagari when either neighbouring strong
  script is Devanagari, the shared neighbour script when both agree, and the
  default plan (`latn`) when the paragraph has no strong script at all.
  `itemize_codepoint_scripts` takes a `script_context_danda` and applies it to a
  danda that has no strong script on either side *inside its own word*: that
  danda takes the plan the caller resolved from the paragraph. Every bounded case
  is unchanged — a Devanagari edge inside the word still wins — and a caller that
  passes nothing shapes a context-free run under the default plan, as the
  browser's own shaping does.
- `src/layout/LayoutBox.cpp`: the inline formatting context's step 2a already
  propagated a strong-script context across the flat item stream; it now also
  resolves each word's `danda_context_plan` from the paragraph's strong endpoints
  on either side (`prev_strong` and the precomputed `next_strong`) and carries it
  on the item, the fragment and every measurement.
- `src/layout/FloatTableLayout.cpp`: the intrinsic-width walk of
  `max_content_width` measures words too. It precomputes each text's codepoints
  and the strong script following every position, so each word's danda plan is
  resolved from its paragraph neighbours as well — the inline-block and
  shrink-to-fit widths the browser trial measures go through this door.
- `include/litebird/render/FontRenderer.hpp`, `include/litebird/layout/LayoutBox.hpp`,
  `include/litebird/render/PaintCommand.hpp`, `src/render/PaintCommand.cpp`,
  `src/render/BitmapRenderer.cpp`, `src/render/Canvas2D.cpp`: the plan is carried
  beside the existing `script_context` through the measure, paint and canvas
  paths, and joins the `measure_text` cache key, so two words of the same text
  and context that differ only in their danda plan never share a cached width.
  The two plan tags (`latn`, `dev2`) are named on `FontRenderer` for the contract
  and the suite.
- `src/js/DomStyleBindings.cpp`, `src/js/DomTraversalBindings.cpp` and five
  existing suites: the inserted parameter is named at every call site that
  continued past `script_context`, so no spacing, caps or language argument
  shifted onto it.
- `tests/font/927-devanagari-script-oracle.json`: the two `alone-964`/`alone-965`
  contract entries move from the Devanagari plan (glyph 281, advance 60 px, ink
  30) to the Latin plan (glyph 280, advance 20 px, ink 20) — the browser's own
  answer for a lone danda, confirmed by HarfBuzz 12.1 shaping the fixture under
  `latn` independently. The entries' explicit-script rows are the font's
  contract; what moved is the plan the layout now selects.

## Verification

- The CLI diagnostic `tests/font/927-check-devanagari-script-render.py
  --diagnostic-context` — the row's own floor, 0/2 with exit 1 before — is **2/2**
  after the change: `A । X` and `A ॥ X` paint the browser's ink extent, 120.
- The 211 pinned HarfBuzz contracts: **211/211** (`--diagnostic-normalization`
  10/10 unchanged).
- The 209-question browser trial (`build/927-trial/danda`, Chromium 158.0.0):
  **mended 4, LOST 0** — the two spaced Latin pairs and both isolated dandas
  reach the browser's widths (120, 120, 20, 20); every bounded case the row
  says must be preserved (mixed, leading/trailing, doubled, spaced Indic) stays
  where it was. The four digit-policy cases (`क0।X`, `A।0क` and their U+0965
  twins) remain open: the danda there is already Devanagari by the bounded rule
  and the width differs in the digit's own plan, a policy Phase 927 changed
  none of and this phase does not touch.
- The suite `tests/suites/1650-a-danda-takes-the-paragraphs-script-plan.cpp`
  pins the plan contract, the plan reaching the shaper (glyph and advance from
  HarfBuzz's own shaping of the fixture), the bounded cases keeping their plan
  with the plan argument deliberately wrong, and the six layout widths above.
- `make test`: every suite passes except the worker-startup suites, which abort
  on `wait_for` timeouts in this sandbox — `main` built in the same sandbox
  aborts on the same suites (`text_codecs_are_installed_in_a_worker_scope`
  among them), so the aborts are the sandbox's worker timing, not this phase.
- `make render-conformance`: 95/95 and 41/41 pages match their reference pixels.
- `make reference-diff`: 36 pages, 321 boxes, 0 disagree.
- `tools/ci/check_docs.py`, `tools/ci/check_suites.py`, `make check-numbers`,
  `git diff --check`: each 0 failures.
