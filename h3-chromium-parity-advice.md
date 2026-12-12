# H3 dialog: Chromium pixel parity — consolidated advice

*Compiled Dec 11, 2026 from seven contributors: **Alex** (read the repo, ran experiments), **Maya**, **Daniel**, **Priya**, **Ravi** and **Elena** (analyses of the agent's last report), and an **earlier answer from Sam** (superseded by Maya's; only the parts Alex verified in code were kept).
Repo facts were read from `main` at `79a5e76` (Dec 10, 2026). **Check them against your working branch before relying on them.***

**Labels:** `[verified]` = read in code or reproduced by experiment · `[plausible]` = reasoned, not yet tested · `[convergent]` = suggested independently by 2+ reviewers.
Every idea below comes with a test that can confirm or kill it. Treat the rest as hypotheses.

---

## TL;DR for the agent

1. **Stop tuning margins and stop optimizing the global pixel count.** A net change of +96 can hide thousands of pixels swapping sides. First read *which* pixels the 1px experiment fixed and which it broke, where the rest cluster, and how large the deltas are (§3, step 1).
2. **Two error layers are stacked, and the page diff cannot tell them apart.**
   (a) *Text coverage:* Litebird's glyph rasterizer differs from FreeType on ~80–90% of ink pixels even at identical geometry `[verified]`.
   (b) *Select geometry:* the select's UA rule is a set of fitted numbers (`vertical-align: middle; margin-top: 2px; height: 15px; border: 2px solid #101010`) that bypasses baseline alignment `[verified]`.
   A text-coverage floor masks correct geometry fixes — that is why the fractional-position/size patches and the 1px margin looked worse.
3. **Gate each fix on its own oracle** (§2). The whole-frame diff is the final integration test, never the thing being optimized.
4. **Build the glyph oracle first** (script in Appendix B), then port FreeType's rasterizer faithfully, then fractional sizes (13.3333px) and quarter-pixel x phases.
5. **In parallel run Maya's controlled experiments** (hide the select with `visibility:hidden`, baseline probe, pinned dialog top), a layout-only run in the vendored Ahem font (Ravi), and read Chromium's *real* computed styles instead of trusting fitted UA values.
6. **Native chrome (button/select/focus ring) last**, replicated from Chromium's own draw calls. The strict full-RGBA gate stays; no parity claim until it passes.

---

## 0. Ground rules (unchanged)

- Strict full-RGBA comparison stays. Never edit reference frames. No parity claim until exact. Keep the frozen interaction replay green. Keep documenting failed experiments.
- Don't modify `AGENTS.md` to silence `check_docs.py`. An unchanged `AGENTS.md` that "differs from `origin/main`" most likely means the branch is **behind main**; AGENTS.md's own rule is to merge `main` into the branch. (Ravi reads it the same way: pre-existing drift, orthogonal to rendering.) `[plausible]`
- Use FreeType and Skia only as **test oracles** (as the repo already does for libjpeg/libwebp/jsdom); the engine keeps its own implementation.

---

## 1. Diagnosis

### 1a. Pixel layer: glyph coverage `[verified]` (Alex)

- Closed H3 frame, a page with one button, differs from Chromium 131 by **747 px**; open frame **4,609 px** (phase 812 notes). Text-only probe rows differ by 629/279/313/1429/619/627 px; a nine-row size sweep of "Update details" sits at 716–857 px (finding 517). Row counts barely move (±5%) whatever size/phase experiment is tried, and the patches were rejected because single rows got worse. They left the rasterizer untouched.
- `TrueTypeFont::rasterize_glyph_index` (`src/render/FontRenderer.cpp`, ≈L4900–5010): 4 vertical sub-scanlines × exact horizontal spans, nonzero winding, float math, `lround(cov*255)`, **integer** pixel size, origin at an integer pen position (one bitmap per glyph and size, no subpixel phase).
- Chromium's glyph masks come from FreeType's smooth rasterizer: outline scaled to 26.6, curves flattened *coarsely* (bisect until the second difference ≤ ¼ px), exact area, `coverage = min(255, floor(area*256))`. With `--font-render-hinting=none` (the `@sparticuz/chromium` args used by `oracle.cjs` include it) outlines are unhinted and glyph x positions use quarter-pixel phases `[plausible]`; baselines are whole pixels.
- Experiment (`glyph_oracle.py selftest`, Appendix B; DejaVu Sans, FreeType 2.13.2; a Python replica of the algorithm, **confirm on the real function**). Same glyphs, same size, same position:

| string (13.3333px, phase 0) | ink px | old-style differs | …by ≥4 levels | max Δ | FreeType-faithful differs | max Δ |
|---|---|---|---|---|---|---|
| Update details | 558 | 481 | 326 | 31 | 69 | 1 |
| Cancel | 247 | 213 | 141 | 30 | 41 | 3 |
| Confirm | 277 | 223 | 126 | 31 | 25 | 1 |
| Favorite animal: (16px) | 690 | 519 | 296 | 28 | 96 | 4 |

  Quarter-pixel phases (0.25/0.5/0.75) give the same picture. The faithful version's residue is float-vs-fixed-point arithmetic; an integer port of `ftgrays` should reach 0.
- Two traps: **"more exact" is not enough** (64 sub-scanlines still left 244 pixels off by ≥4 on "Update details" 13px, because FreeType itself approximates curves), and **the final quantization matters** (`floor(cov*256)` vs `lround(cov*255)`: 54 vs ~219 differing pixels on the same string).

### 1b. Geometry layer: the select hack stack `[verified]` (Alex; Maya and Sam point the same way)

- `src/css/StyleResolver.cpp` (≈L1673–1690): `select { … border: 2px solid #101010; border-radius: 4px; width: 114px; height: 15px; padding: 0 2px; vertical-align: middle; margin-top: 2px; }`. These look fitted to the screenshot, not Chromium's defaults. The dark 2px "border" is most likely Chromium's **focus ring** (a dialog focuses its first focusable control, the select, on open) `[plausible]`; the real select border is 1px.
- `vertical-align: middle` **skips baseline alignment**: `fragment_baseline()` returns nothing for non-baseline fragments (`src/layout/LayoutBox.cpp` ≈L2981–2984), so `finish_line()` (≈L2994–3020) only sees the select through `max_h = max(max_h, f.rect.height)`. Its margin box (15 + 4 border + 2 margin = 21) sets the line height. That is the 21px vs Chromium's 20px; a 1px margin lines the outer boxes up numerically but is not Chromium's rule.
- Baseline fallback: `inline_block_baseline()` (≈L2969–2979) returns the **bottom margin edge** when the box has no line boxes. `LayoutTree.cpp` (≈L1072–1079) only synthesizes a text child for a select when the selected option's label is non-empty; H3's select shows a blank option, so it has no line box. Chromium gives an empty select a strut line, so its baseline is the inner text baseline. This is probably why the `vertical-align: middle` workaround exists. `[plausible]`
- **`line-height: normal` is a constant, not font metrics** `[verified]`: `effective_line_height()` returns `font_size * 1.25` (`include/litebird/css/StyleResolver.hpp` ≈L752–756) and `text_baseline()` assumes the same 1.25em box (`LayoutBox.cpp` ≈L2950–2967). Chromium's `normal` is rounded ascent + descent + line gap: for DejaVu Sans (hhea 1901/−483 per 2048 em) that is 19px at 16px and 15px at 13.33px, versus 20px and 16.67px here. That is probably why the UA sheet hard-codes `line-height: 15px` on buttons and `height: 15px` on the select. Litebird's 20px strut and Chromium's select-driven 20px line may agree only by coincidence, so any fit made on this page can break on the next. `[Chromium side plausible; check with the baseline probe]`
- **What the margin really moves** `[verified on main]`: because the select is `vertical-align: middle`, text fragments keep `line.baseline` (the strut baseline) whatever the select's margin is, so the margin does **not** move the paragraph's glyphs relative to the line top (as a baseline-aligned select would). It changes the select's own position and the line, paragraph and dialog heights. (Priya's "the margin shifts every glyph up by 1px" holds for a baseline-aligned select, not for this code path.)
- **Fractional control size is lost in the painter, not in layout** `[verified]` (Ravi's suspect "a", confirmed in a different place): the UA sheet keeps `font-size: 13.3333px` for `button` and `select` (`StyleResolver.cpp` ≈L1662, ≈L1677), but the text painter draws glyphs at `lround(font_size)` = 13px (`FontRenderer.cpp` ≈L6291) with pen x and baseline y each rounded to whole pixels (≈L6316, ≈L6328). Chromium rasterizes at 13.3333px (26.6 fixed) with quarter-pixel x phases. See step 3.
- Dialog centering `[convergent: Alex, Maya, Daniel, Priya]`: `dialog:modal { position: fixed; top: 0; bottom: 0; margin: auto; height: fit-content }` (≈L1713–1722) centres with float auto margins, so a 1px change in content height moves the dialog top by 0.5px. Going from margin 2px to 1px therefore moves the label about +0.5px and the button row about −0.5px relative to the screen (dialog +0.5, paragraph −1). Chromium lays out in 1/64-px `LayoutUnit`s, snaps boxes at paint as `round(x+w) − round(x)`, rounds font ascent and descent separately and puts text baselines on whole pixels; if Litebird rounds those half-pixels differently, whole text rows land one pixel off, which alone could explain a net +96. `[plausible]`

### 1c. Native chrome and reference determinism

- Chromium paints button borders/fills, the select chevron and the focus ring through its theme code; finding 517 records that approximations regressed rows. Use Chromium's own draw calls as the spec (§3 step 5). `[plausible]`
- Reference: `tools/real_pages/holdout-01/oracle.cjs` runs `@sparticuz/chromium` (HeadlessChrome 131) with that package's args, which include ANGLE/SwiftShader GL. If raster happens on the GPU path, AA and blend arithmetic can differ slightly from CPU raster. Other notes cite Chromium 153/158; pin **one** build for H3. `[verified args, untested effect]`

---

## 2. Operating principle: one oracle per layer

| Layer | Oracle | Accept when |
|---|---|---|
| Glyph coverage | FreeType via `freetype-py` (Appendix B) | 0 differing bytes: glyphs used on H3 × sizes {13.3333, 16} × phases {0, .25, .5, .75} |
| Layout geometry | Chromium CDP: `getBoundingClientRect`, `Range.getClientRects`, `DOMSnapshot.captureSnapshot`, `getComputedStyle` | every box equal at 1/64 px |
| Paint ops | Chromium `LayerTree.makeSnapshot` → `snapshotCommandLog` (draw calls) | same rects / rrects / paths / text origins |
| Pixels | frozen RGBA frames | integration test only; per-region and total |

A change is accepted when it passes **its own layer's oracle** and does not regress the others, not because the total fell. A dominant error elsewhere masks correct fixes; that is what happened with the fractional patches and the margin experiment.

---

## 3. Plan

### Step 1 — Read the pixels (cheap, do first) `[convergent]`

1. **Pixel-set diff** (Maya): with RGBA arrays for Chromium, the 2px checkpoint and the 1px experiment:
   `bad2 = (m2 != chrome).any(-1)`, `bad1 = (m1 != chrome).any(-1)`,
   `fixed = bad2 & ~bad1`, `introduced = bad1 & ~bad2`, `persistent = bad1 & bad2`.
   Draw fixed in green and introduced in magenta over a dimmed reference. A net +96 could be 96 new errors and none fixed, or 1,096 new and 1,000 fixed; the next step differs.
2. Cluster each set (connected components: bbox, count, max channel delta) and report counts per region: dialog frame/background, paragraph text, select (background/border/arrow/ring), button text/chrome, outside. Add a **histogram of per-channel deltas** (Daniel): ±1–2 everywhere means anti-aliasing/rounding noise; large deltas mean something structural (wrong colour, missing ring, unpainted region). The fixes are completely different.
3. **Where is the mass?** Daniel's hypothesis, a guess from the numbers: most of the ~3k pixels sit inside the select widget (native theme paint no margin can fix). Alex's rough expectation from the repo's own numbers (not measured): the lone "Update details" button already costs ~750 px in the closed frame, so about a quarter of the open-frame diff may sit outside the dialog; each text row and each button adds hundreds; the select's ring and chevron are probably a minority share. Crop the diff to each element's rect and count — minutes of work, and it settles the argument.
4. **Best global shift** (Daniel): before diffing, compute the best integer translation of the Litebird frame against Chromium's. If shifting everything by (0, −1) collapses the diff, the error is a global offset (e.g. the centred dialog snapping a fractional centre differently) and no margin will fix it.
5. **Noise floor and environment:** capture the Chromium frame twice (once with `--disable-gpu`) and Litebird twice. They must be identical, or parity is undefined. Diff Chromium 131 against the newest build the harness has used. Lock the environment (Daniel): `--force-device-scale-factor=1`, `--force-color-profile=srgb`, fixed viewport, same scrollbar visibility, animations and caret off, same headless mode; compare with what `oracle.cjs` passes. Capture every reference the same way: headless and headed Chromium may use different native themes for form controls (Elena). `[plausible]`
6. **Layout dump diff** (Daniel + Alex): in Chromium walk the DOM and emit JSON with `getBoundingClientRect()` at full precision, key computed styles (`margin`, `border`, `padding`, `height`, `vertical-align`, `line-height`, font) and per-line `Range.getClientRects()`; emit the same JSON from Litebird's layout tree and diff the two textually. That turns pixel-hunting into "which box, line or baseline disagrees". Matching three outer rectangles does not prove 1px is the right rule, just as the lower count does not prove 2px is. Also read Chromium's metrics for the resolved font with a canvas `ctx.measureText('Hg').fontBoundingBoxAscent/Descent` (Ravi); that is what `line-height: normal` is built from. "Geometry aligns" must include the select's border-box **top**, not just the paragraph height: two different (height, margin) splits give the same line height with contents 1px apart (Ravi). Ready-to-run Python and JS snippets for steps 1.2 and 1.6 are in Appendix A4.
7. **Per-region shift search** (Priya): for each region (dialog frame, label text, select, each button, the background button) try shifts dx, dy ∈ {−2…+2} against the Chromium crop. If one shift takes a region to 0 it is a pure offset (layout/rounding). If no shift helps, the remainder is paint or rasterization. Expect no shift to rescue the text regions until the glyph port (step 3) lands; that is itself a confirmation. Group by Y-band as well as by element.
8. **Report more than one number** (Ravi): strict and tolerant counts side by side (Δ≤2, Δ≤8, Δ≤32) plus per-region buckets. These are diagnostics only — the gate stays strict — but a change that kills large deltas while adding tiny ones is real progress that the strict count hides.

### Step 2 — Controlled experiments (Maya + Sam)

- **Hide the select** with `visibility:hidden` in both renderers (keeps layout, suppresses paint). If paragraph and dialog then match, the problem is inside the select. If the paragraph text still differs by hundreds of anti-aliased pixels at identical geometry, it is glyph coverage (step 3).
- **Baseline probe:** insert an empty zero-size inline-block (`vertical-align: baseline`, no whitespace) beside the select and compare `marker.bottom − paragraph.top` in both renderers. Two 20px paragraphs can still have text at different heights.
- **Pin the dialog:** on a diagnostic copy give the dialog a fixed top (no vertical auto margins) in both renderers and repeat the 2px/1px comparison. If the regression disappears, the cause is fractional dialog origin / snapping.
- **Variants A–D:** paragraph only; + an ordinary inline-block with the select's exact box; + the select; + select with `appearance:none` (Chromium side). Compare each separately.
- **Reduction ladder with Ahem** (Ravi): run H3 in both engines with every font replaced by the vendored Ahem (`tests/wpt/fonts/Ahem.ttf`: square glyphs, exact metrics, no anti-aliasing ambiguity at integer sizes). Rung 1: boxes only, no text. Rung 2: Ahem text. If rung 2 differs, it is layout; if it matches, the residue is rasterization. It will also expose the 1.25em `line-height: normal` constant at once (Ahem's normal line height is 1em). Rung 3: `appearance: none` select. Rung 4: native skin.
- When dumping Litebird internals, print the intermediate values from `finish_line()` (strut, ascent, descent, baseline, line height), not just final coordinates.
- **Probe tables** (Daniel): on scratch pages sweep the select's margin, font-size and line-height (and the paragraph's font-size) and record the next line's top and the text baseline in both engines. A constant +1 points to rounding; an error that scales with size points to font metrics. Suspects: strut handling, half-leading distribution (CSS 2.1 §10.8), baseline of atomic inlines, Chromium's 1/64-px `LayoutUnit` and snapping (floor vs round).
- **Triangulate** (Daniel, optional): run the same page in Firefox and WebKit (Playwright). If they agree with Chromium, fix to the spec; if they agree with Litebird, it is a Blink quirk to mimic deliberately.
- **Focus path** (Daniel): the select's ring only appears if focus arrives the way Chromium's `:focus-visible` rules expect (here: the dialog's initial focus). Make sure the replay reaches that state the same way, and capture an unfocused select in Chromium so border and ring are not confused. `[plausible]`

### Step 3 — Glyph oracle and rasterizer (highest expected payoff) `[verified problem]`

0. **Prove the oracle once:** render a few glyphs in Chromium (black on white, `position:absolute; left:10.25px`, `font: 13.3333px 'DejaVu Sans'`) and check the pixels equal FreeType's bitmap at phase .25 (pixel = 255 − coverage if no gamma). If they do not, the difference tells you what else Skia does; fix the model before porting.
1. Add a small C++ harness that dumps `rasterize_glyph_index` bitmaps in the JSON format described in Appendix B; run `glyph_oracle.py compare`. Expect widespread mismatch at first.
2. Replace coverage with the FreeType-faithful algorithm: outline scaled to 26.6 with `FT_MulFix` rounding, conic flattening by `ftgrays`' bisection rule, exact-area cells in 24.8, `coverage = min(255, area >> 9)`. The Python in Appendix B is a readable spec; port `ftgrays` for bit-exactness.
3. Fractional sizes in 26.6 (13.3333px → 853/64), not integer sizes.
4. Subpixel x phase: cache glyphs by (glyph, size, phase ∈ {0, .25, .5, .75}); quantize pen x like Skia (add ⅛, floor to a quarter pixel); baseline y to a whole pixel (`floor(y + 0.5)`). `[plausible; verify against Chromium output]`
5. Advances: unhinted linear advances; compare per-glyph positions with `Range.getClientRects`.
6. Blend: on Linux Chromium the gamma/contrast pre-blend is not applied to grayscale (A8) glyphs (`SK_GAMMA_APPLY_TO_A8` is Android-only; Linux uses gamma 1.2 / contrast 0.2 for LCD masks). So grayscale text should be plain coverage blending. Check Skia's 8-bit blend arithmetic against Chromium on a flat colour. If the reference ever comes from Android, the LUT matters. Sources: `chromium.googlesource.com/chromium/src/+/HEAD/skia/BUILD.gn`, `groups.google.com/g/skia-discuss/c/V4h5WhmzV8Y`.

**Accept when** the oracle reports 0 differing bytes; then re-measure text rows.

### Step 4 — Select and dialog geometry (Maya + Sam + Alex)

- Replace the fitted select values with values read from Chromium (step 1.6). Blink applies part of a select's style in C++ theme code (`LayoutTheme`/`NativeTheme`), so `html.css` alone is not the source of truth (Ravi). Make the focus ring an **outline** drawn per Chromium's ring rules, not a border. Give an empty select a strut baseline.
- Drop `vertical-align: middle` and `margin-top: 2px` only when baseline alignment reproduces the same boxes (gate: CDP boxes equal at 1/64 px). The same fitted-numbers pattern probably applies to `button` (`border: 2px solid #767676`, `line-height: 15px`); check against computed styles.
- Model Chromium's rounding: 1/64-px layout units, paint-time snapping, ascent/descent rounded separately, whole-pixel baselines, plus strut and half-leading handling (CSS 2.1 §10.8).

### Step 5 — Native chrome

- Capture draw calls for the buttons and the select with `LayerTree.makeSnapshot` → `snapshotCommandLog` (experimental CDP; confirm it exists in the build) and replicate op by op: rounded 1px borders, the chevron stroke, the focus ring.
- Capture Chromium's select and buttons at device scale factor 8 (Ravi) to read radii, chevron path and colours off a near-vector render.
- For anti-aliased paths use a Skia oracle (`pip install skia-python`) rather than screenshots.
- Check whether the reference rasterizes on CPU or on the SwiftShader GPU path (step 1.3).

### Step 6 — Integration

Re-run H3 frames, record the per-region table (not only the total), merge `main`, keep docs current. Track (geometry-error count, pixel count) as a pair and add the geometry assertions to the frozen replay so box parity becomes a permanent gate (Ravi).

---

## 4. Where the reviewers agree and differ

Key: **A** Alex · **M** Maya · **D** Daniel · **P** Priya · **R** Ravi · **E** Elena

| Topic | Who | Notes / status |
|---|---|---|
| Stop margin tuning / chasing the global count | A M D P R E | convergent (6/6) |
| Diff *which* pixels changed, by region, with a delta histogram | A M D P R E | convergent (6/6). M: fixed/introduced/persistent; P: Y-bands; R: ready-made script |
| Read Chromium's real computed select style and full-precision boxes | A M D P R E | convergent. E: boxes only; E assumes Chromium also has the 2px margin, R and D suspect it does not |
| Dialog centring shifts by 0.5px | A M D P R | convergent (5/6), plausible. E: snapping at paint |
| Layout dump diff, Chromium vs Litebird | A D P R E | convergent. R: JS snippet |
| Select baseline / inline layout logic | A M D P R E | verified in code (A). M: baseline probe; R: bottom-margin-edge fallback; P: "margin moves the baseline" (does not hold on `main`) |
| `line-height: normal` / font metrics | A D R | verified: 1.25em constant (A). D: half-leading; R: hhea vs typo vs win, `fontBoundingBox*` |
| Fractional 13.3333px size | A R | verified lost in the painter, not layout (A) |
| Glyph rasterizer is the pixel floor | A D P R E | verified by experiment, Python replica (A); the others in general terms (AA, hinting, subpixel) |
| Isolation / reduction experiments | A M D P R E | complementary: A bisect; M `visibility:hidden`, pinned dialog; D sweeps, Firefox/WebKit; P shift search; R ladder with Ahem; E repro ladder |
| The select interior is the bulk of the diff | D | untested; estimates conflict |
| Focus ring and `:focus-visible` path | A D E | plausible |
| Reference lockdown / noise floor | A M D R E | convergent. R: integer-positioned text; E: same capture path and theme |
| CPU vs GPU raster of the reference | A | untested |
| Keep verified geometry even if the count rises | A M D P R | agreed, with the condition below (M: three matching boxes are not proof; R: Pareto pair) |
| Edit the page, share Chromium's rasterizer, tolerance | D R (A M: no) | not adopted (§5) |

**Where the reviewers conflict, and how to settle it**

- *Priya: margin-top moves the paragraph's baseline and glyphs.* True for a baseline-aligned select; on `main` the select is `vertical-align: middle` and the text baseline does not move (§1b). The margin moves the select and the dialog height, hence the dialog's centring. Settle with the baseline probe and the pinned-dialog test.
- *Priya: don't revert a geometry fix because the count rose* vs *Maya: three matching outer boxes don't prove the fix.* Both hold. A geometry change counts as verified only when Chromium's computed/used values, baselines and line boxes match at 1/64 px (step 1.6), not when three outer boxes match. Once verified, keep it whatever the count does.
- *Daniel: the bulk is inside the select* vs *Alex: spread over text rows and buttons.* Settle by cropping the diff per element (step 1.3).
- *Ravi: Skia's gamma/contrast on glyph blending guarantees edge deltas forever.* On Linux Chromium, grayscale (A8) glyph masks skip that pre-blend (step 3.6 sources); it applies to LCD masks and, for A8, on Android only. Settle empirically with step 3.0: does a Chromium glyph pixel equal 255 − FreeType coverage? If not, measure the real curve from Chromium's output and bake that in.
- *Ravi and Elena: backdrop alpha or rounding (229 vs 230, or straight vs premultiplied compositing) may tint the whole frame.* Ruled out by the numbers `[verified]`: the reference backdrop is 229 and covers 444,996 of 480,000 pixels, so a mismatch would show up as ~445k differing pixels, not ~3k.
- *Elena: "if both engines apply `margin-top: 2px`…" vs Ravi/Daniel: Chromium may not have that margin at all.* Everything downstream depends on it. Read `getComputedStyle(select).marginTop` first (step 1.6).
- *Ravi: regenerate the reference with `--disable-font-subpixel-positioning` (integer-positioned text).* Useful as a **diagnostic** (does the text diff collapse when both sides use integer positions?), not as a replacement: the frozen frames are the target, and swapping them needs the owner's consent.

**Open questions:** Does the agent's branch differ from `main` in the code above? Which raster path produced the frozen frames? Does this Chromium build really give the select a non-zero top margin (read `getComputedStyle`)? Is the first option blank in the page the agent loads? Where do the ~3k pixels sit: inside the select (Daniel) or spread over text rows, buttons and the background button (Alex's estimate)?

---

## 5. Don'ts

- No more margin sweeps; no new fitted constants in the UA sheet.
- Don't accept or reject a change by the total count alone.
- Don't edit reference frames, relax the strict gate, or claim parity early.
- Don't ship a third-party rasterizer in the engine; use FreeType/Skia as oracles only.

**Suggested but not adopted**

- *Edit the test page* (`appearance: none` plus flat styles; Daniel). H3 is a frozen holdout page; the point is to match Chromium on it as it is.
- *Share Chromium's rasterizer and font stack* (Daniel). Conflicts with the engine's design; port the algorithms instead (step 3).
- *Fuzzy tolerance* (small per-pixel delta plus a small pixel budget, as web-platform reftests allow; Daniel, and Ravi's "tolerance contract for glyph AA"). Conflicts with the strict full-RGBA gate, and §1a suggests exact equality is reachable for text. If exact parity ever proves infeasible for native chrome, that is a decision for the human owner, not the agent.

---

## Appendix A — Original answers (verbatim)

### A1 — Maya

~~~text
I’d ask the agent to map which pixels the 1px experiment fixed and which it broke, rather than try another margin. The increase from 3,070 to 3,166 is a net change of 96. That could mean 96 newly wrong pixels and none fixed, or 1,096 newly wrong pixels and 1,000 fixed. Those cases call for different next steps.

Keep 2px as the checkpoint. Using the Chromium reference and both experimental screenshots as decoded RGBA arrays, the agent can compute:

bad2 = (margin2 != chromium).any(axis=-1)  
bad1 = (margin1 != chromium).any(axis=-1)  
  
fixed      = bad2 & ~bad1   # now matches Chromium  
introduced = bad1 & ~bad2   # used to match Chromium  
persistent = bad1 & bad2    # wrong in both versions

Draw fixed in green and introduced in magenta over a dimmed reference. If possible, first capture the same frozen frame twice in each renderer to verify that the diff is repeatable. Then use where the colors land to choose the next experiment:

- If the dialog’s top border, heading, and controls all show shifted edges: On a diagnostic copy, pin the dialog to the same fixed top in both renderers, disable its vertical auto margins, and repeat the 2px/1px comparison. If the dialog is vertically centered, shrinking its height by 1px can move its top by 0.5px. If pinning it makes the regression disappear, compare fractional dialog origins and device-pixel snapping before touching the select again.
- If the paragraph box matches but its text shows shifted edges: Measure the baseline relative to the paragraph top, not just the paragraph height. On a diagnostic copy, insert an empty, zero-size, zero-margin inline-block with vertical-align: baseline beside the select, without adding whitespace. Its bottom edge marks the line baseline. Compare marker.bottom - paragraph.top in both renderers, checking that the probe didn’t change wrapping or geometry. Two 20px paragraphs can put their text at different heights.
- If the differences cluster inside the select: Try visibility: hidden on the select in both renderers. Unlike display: none, this keeps its inline footprint while suppressing its paint. If the surrounding paragraph and dialog then match, inspect the select’s text inset, actual font, arrow, border, and focus state rather than tuning paragraph height.

I’d also have it read Chromium’s actual getComputedStyle(select).marginTop for this fixture. Matching three outer rectangles doesn’t prove 1px is the correct UA rule, just as the lower pixel count doesn’t prove 2px is correct. The useful next report is “these pixels were fixed here, these were introduced there, and this controlled test explains why.” None of that requires relaxing the final full-RGBA check.
~~~

### A2 — Daniel

~~~text
The agent is stuck hill-climbing a scalar (pixel-diff count) and it's stopped correlating with correctness — note that the *correct* geometry made the metric worse. That's a sign to change the measurement strategy, not the CSS values. Some ideas, roughly in priority order:

## 1. Stop optimizing a number; localize the diff

- **Emit a diff image** (highlight changed pixels), then cluster it (connected components + bounding boxes) and attribute clusters to elements. One picture usually ends this kind of guessing.
- **Histogram the per-channel deltas** of the 3,070 pixels. Tiny deltas (±1–2) = anti-aliasing/rasterization noise; large deltas = structural (wrong color, missing focus ring, unpainted region). The fix is completely different for each.
- Speculative but worth checking: 3,070 is suspiciously close to the *area* of a `<select>` widget, and "shifting by 1px added ~96 diffs" is the classic signature of translating a fully-mismatched rectangle (≈ its width). **Hypothesis: most of the diff is the select's interior** (native theme paint — gradient, chevron, border-radius), which no margin value can ever fix. Verify by cropping the diff to the select's rect.
- Measure the **noise floor**: capture Chromium twice and diff (should be zero; if not, the target is moving). Re-run their own build N times to see if 3,070 vs 3,166 is even above run-to-run variance.

## 2. Chase 20-vs-21 as a layout bug, not a margin value

Their engine produces 21px from the *same input* (2px margin) where Chromium produces 20px. That disagreement is the real bug; setting margin to 1px masks it on this page and breaks others.

- **Confirm Chromium's actual UA value** instead of assuming: `getComputedStyle(select).marginTop` in the reference browser, plus Blink's `html.css`/theme source.
- **Differential geometry dump**: in Chromium, walk the DOM dumping `getBoundingClientRect()`, key computed styles, and text line positions via `Range.getClientRects()`. Emit the same dump from their engine's layout tree. Diff textually — this converts pixel-hunting into "which box/line/baseline disagrees."
- **Probe tables**: on scratch pages, sweep select margin/font-size/line-height and record the next line's position in both engines. A constant +1 suggests rounding; proportional suggests font metrics. Suspects: strut handling, half-leading distribution (CSS 2.1 §10.8), baseline of atomic inlines, and Chromium's 1/64px `LayoutUnit` + device-pixel snapping (floor-vs-round is a classic systematic 1px).
- **Triangulate with Firefox/WebKit** on the same page: if they agree with Chromium, fix to spec; if they agree with the agent's engine, it's a Blink quirk to mimic deliberately.
- Cheap check: compute the **best integer translation** of their frame vs Chromium's before diffing. If shifting everything by (0,−1) collapses the diff, the offset is global — e.g., the centered dialog (`margin: auto`) snapping a fractional center differently after a 1px content-height change. No margin will fix that.

## 3. Suspects for the remaining pixel mass

- **Focus ring**: if the replay focuses the select, Chromium draws a ~2px ring (possibly translucent), and `:focus-visible` heuristics mean *how* focus happened (keyboard vs script vs mouse) changes whether it appears. A missing/extra ring is hundreds of pixels around the widget.
- **Text rasterization**: AA mode (grayscale vs LCD), hinting, subpixel positioning, and font version/fallback must match exactly for bit-identical glyphs. Test with a text-only page to see if text is *ever* exactly equal in this harness.
- **Environment lockdown** for the reference captures: `--force-device-scale-factor=1`, `--force-color-profile=srgb`, fixed viewport, consistent scrollbar visibility, animations/caret disabled, same headless mode.
- Dialog UA details: default `border: solid` (= 3px), `padding: 1em`, `fit-content` + auto-margin centering.

## 4. Strategic points to relay

- The metric currently *rewards a compensating error* (wrong geometry scored better). Keep the spec-correct/observed-correct values, fix root causes, and use the pixel count only as a final gate.
- If strict full-RGBA equality turns out to require matching Skia's AA and native theme paint, the achievable paths are: (a) neutralize in the test page if it's theirs to modify — `appearance: none` + flat explicit styles; (b) share the rasterizer/font stack with Chromium; or (c) adopt Chromium's own reftest practice (fuzzy tolerance: small per-pixel delta + small pixel budget). The delta histogram from step 1 will tell them which world they're in before they sink more time into layout tweaks.

If I had to bet on one thing: generate the diff image first. My strong suspicion is it'll show the bulk of the 3,070 pixels sitting inside the select widget itself, which immediately redirects the work from margins to theme painting.
~~~

### A3 — Priya

~~~text
Your agent is stuck in a classic **local-minimum trap**: it is using a **single global number** (total differing pixels: `3,070` vs `3,166`) as its accept/reject criterion.

 Look closely at what the agent reported:
> *"reducing that margin to 1px ... **aligns the measured dialog, paragraph, and select geometry with Chromium**, but **worsens** full-frame pixel differences from 3,070 to 3,166, so I reverted the experiment."*

When a change makes the **measured layout geometry match the reference** yet increases the **raw pixel diff count**, reverting it is almost always the wrong move. It means either **two 1px errors were canceling each other out**, or fixing the box height shifted a baseline/centering offset by 1px.

Here are 5 concrete things you can instruct your agent to try next:

---

### 1. "Diff the Diffs" (Find out *which* 96 pixels got worse)
Right now, the agent only sees `3,070 -> 3,166` (+96 pixels) and panics. Tell the agent to run a diagnostic comparison between the `margin-top: 2px` output and the `margin-top: 1px` output against Chromium:
* **Which specific pixels became *equal* to Chromium at `1px`, and which pixels became *unequal*?**
* Group the differing pixels by **element bounding box or horizontal `Y`-band** (e.g., dialog top border, heading, `<p>` text glyphs, `<select>` box, buttons below `<p>`, dialog bottom border/shadow).
* You will likely find that `margin-top: 1px` **fixed** alignment in one band (e.g., below the paragraph or the dialog bottom edge) while **exposing** a 1px shift in another band (e.g., the text baseline inside `<p>` or the dialog's vertical centering).

---

### 2. Check the Inline Baseline Trap (`margin-top` vs. `margin-bottom` / baseline)
In CSS inline formatting, a `<select>` is an inline-block aligned to the text `baseline`. The `<p>` line-box height is calculated from the **highest ascent above the baseline** to the **lowest descent below the baseline**:
* If `<select>`'s top margin edge was the highest point on the line, reducing `margin-top` from `2px` to `1px` doesn't just shrink `<p>` from `21px` to `20px`—**it shifts the baseline (and therefore every glyph in `<p>`!) UP by 1px relative to `<p>`'s top edge.**
* **What to test:** What if the extra 1px of line-box height was actually **below the baseline**, or inside the `<select>`'s internal baseline calculation?
  * Have the agent test keeping the top alignment fixed and reducing the **bottom** instead (e.g., `margin-bottom`, `<select>`'s internal baseline position, or font descent/line-gap), OR compare the exact `Y` coordinate of the **text glyphs inside `<p>`** (`Range.getClientRects()`) against Chromium.
  * Two paragraphs can both have identical `20px` bounding boxes while their text baselines are 1px apart!

---

### 3. Check `<dialog>` Vertical Centering Rounding (`(viewport_height - dialog_height) / 2`)
A modal `<dialog>` is vertically centered in the viewport (`margin: auto`).
* When the agent changed `<p>`'s height from `21px` to `20px`, the **entire `<dialog>` height shrunk by 1px**.
* Shrinking a centered dialog by 1px changes `(viewport_height - dialog_height)` from odd to even (or vice versa), which changes how the `0.5px` top offset is rounded/snapped!
* If your engine and Chromium round `.5px` dialog centering differently (e.g., `floor` vs `round`, or subpixel layout vs integer snapping), changing the dialog height by 1px will shift the **top half of the dialog** by 1px!
* **What to check:** Have the agent log the exact `top` and `bottom` `getBoundingClientRect()` coordinates (including fractional/subpixel values) of `<dialog>`, `<p>`, and `<select>` in both Chromium and your renderer.

---

### 4. Run a Per-Element `±1px` Shift / Cross-Correlation Diagnostic
Instead of guessing which CSS property to tweak, have the agent write a small script that takes each major region of the rendered frame (dialog box, `<p>` text, `<select>` widget, footer buttons) and tests shifting that cropped region by `dx, dy ∈ {-2, -1, 0, +1, +2}` against the Chromium reference image:
* If shifting the `<p>` text crop by `dy = +1` drops its pixel diffs from 400 to 0, the agent immediately knows for a fact: *"The `<p>` text rasterization is identical to Chromium, it is just painted 1px too high."*
* If no `dx, dy` shift improves a region, then the remaining diffs in that region are **not layout/geometry bugs**—they are **paint/rasterization diffs** (font hinting/AA, `<select>` arrow glyph, border bevel, shadow blur, or backdrop alpha blending).

---

### 5. Give the Agent a New Rule: Lock in Verified Geometry First
You can paste this instruction directly to the agent to unstick its workflow:

> **"Stop reverting layout fixes solely because the full-frame scalar pixel-diff count increases. A single 1px change in `<p>` height changes both inline baseline placement and `<dialog>` vertical-centering parity (`(vh - dialog_h) / 2`), which can expose a compensating 1px offset elsewhere. Instead:**
> 1. **Compare exact `top`, `bottom`, `height`, and text-range client rects (`Range.getClientRects()`) for `<dialog>`, `<p>`, `<p>` text, `<select>`, and `<select>` text against Chromium.**
> 2. **Compare the per-pixel diff mask of `margin-top: 2px` (3,070) vs `margin-top: 1px` (3,166) by Y-band/element to see which region improved and which region regressed by those 96 pixels.**
> 3. **Once all element and baseline Y-coordinates match Chromium, keep the geometry fixed and diagnose the remaining pixel diffs by region (layout shift vs. text AA vs. widget paint)."**
~~~

### A4 — Ravi

~~~text
The non-monotonic result is the most informative thing in that report: fixing *real geometry* made the pixel count *worse*. That almost always means you have two or more independent errors that partially cancel in the scalar metric. The 2px margin is probably compensating for a second bug (baseline rounding, font metrics, or dialog centering), so "fixing" it shifts every glyph row by 1px and lights up thousands of new AA-edge diffs. Tuning one knob against a global count will keep trapping the agent in this local minimum. Here's what I'd have it try, roughly in order of payoff.

## 1. Stop searching against the scalar; decompose the diff

Before any more source experiments, build a diff analysis script. Three views answer most questions in minutes:

```python
import numpy as np
from PIL import Image
from scipy import ndimage

ours = np.asarray(Image.open("ours.png").convert("RGBA"), np.int16)
ref  = np.asarray(Image.open("chromium.png").convert("RGBA"), np.int16)
d = np.abs(ours - ref).max(axis=2)

# Cluster diffs into connected components -> per-region counts + bboxes
lab, n = ndimage.label(d > 0, structure=np.ones((3, 3)))
sizes = ndimage.sum(d > 0, lab, range(1, n + 1))
for i in np.argsort(sizes)[::-1][:12]:
    ys, xs = np.where(lab == i + 1)
    print(int(sizes[i]), (xs.min(), ys.min(), xs.max(), ys.max()), "maxΔ", d[ys, xs].max())

# Delta magnitude histogram: geometry vs antialiasing
print(np.histogram(d[d > 0], bins=[1, 2, 4, 8, 16, 32, 64, 128, 256]))
```

- If most diffs are **Δ ≤ 8 clustered on glyph edges**, the residual is text rasterization (hinting/gamma/subpixel), and *no layout change will ever fix it* — layout tweaks just reshuffle which edge pixels differ. That alone would explain 3070 → 3166 → 3526.
- If diffs are **large deltas in solid runs**, it's geometry/shift.

Then run a **per-cluster translation search**: for each cluster's bbox (padded a few px), try shifting your crop by dx, dy ∈ [−2, 2] against the reference and find the minimizing offset. If shifting the paragraph up 1px collapses most of its cluster, you've found a baseline bug directly — and the margin experiment was masking it.

Also do a **three-way diff**: your 3070-run frame vs your 3166-run frame vs Chromium. Classify pixels as *fixed*, *broken*, *unchanged-bad*. The "broken" set shows exactly what the margin knob moved (I'd bet it's a 1px-tall band across every text line, plus the dialog contents shifting — see §3d).

## 2. Make geometry, not pixels, the search signal

Pixel parity requires box parity first; treat geometry error as the metric you drive to zero, with pixels as the final gate. Dump Chromium's ground truth from the actual test page (DevTools console or CDP):

```js
const rows = [];
for (const el of document.querySelectorAll("*")) {
  const r = el.getBoundingClientRect(), cs = getComputedStyle(el);
  rows.push({tag: el.tagName, rect: [r.x, r.y, r.width, r.height],
    marginTop: cs.marginTop, fontSize: cs.fontSize, lineHeight: cs.lineHeight,
    fontFamily: cs.fontFamily, boxSizing: cs.boxSizing, appearance: cs.appearance,
    padding: cs.padding, borderWidth: cs.borderWidth});
}
// Actual line-box rects per text node:
const w = document.createTreeWalker(document.body, NodeFilter.SHOW_TEXT);
while (w.nextNode()) {
  const rg = document.createRange(); rg.selectNodeContents(w.currentNode);
  rows.push({text: w.currentNode.data,
    rects: [...rg.getClientRects()].map(r => [r.x, r.y, r.width, r.height])});
}
// Chromium's exact font metrics for the resolved font:
const cs = getComputedStyle(document.querySelector("select"));
const ctx = document.createElement("canvas").getContext("2d");
ctx.font = `${cs.fontSize} ${cs.fontFamily}`;
const m = ctx.measureText("Hg");
console.log(m.fontBoundingBoxAscent, m.fontBoundingBoxDescent);
```

Diff that structurally against your engine's layout dump. "Geometry aligns" needs to mean *every* rect including the select's border-box **top**, not just the paragraph height — two different (height, margin) splits produce identical line-box heights with contents 1px apart.

## 3. Specific root-cause suspects, ranked

**a) Select default font-size is fractional.** Chromium's UA default for `select`/`input`/`button` computes to **13.3333px**, not 13px. If your engine rounds that, the select's content height comes out ~1px short and a fabricated margin "fixes" it. Check the computed `fontSize` above, and keep fractional sizes through layout (Blink uses 1/64px LayoutUnits and snaps late; rounding each box independently accumulates exactly these 1px errors).

**b) The 2px margin's provenance.** Don't trust the copied UA sheet — dump Chromium's *computed* `margin-top` on that exact select. Select styling in Blink comes partly from C++ theme adjustments (`LayoutTheme`/`NativeTheme`), not just `html.css`. If Chromium reports 0px, your margin is invented and the real deficit is in (a) or padding/border/`box-sizing`. If it reports 2px, reducing it is definitionally wrong even when heights coincide.

**c) Baseline synthesis for the inline-block select.** The fact that margin-top *raises the paragraph* suggests you're aligning it by bottom-margin-edge (replaced-style). CSS2.1 §10.8.1: an inline-block's baseline is its last in-flow line box's baseline, falling back to bottom margin edge only for non-visible overflow / no line boxes. If Chromium synthesizes from the select's internal text and you don't (or vice versa), you get precisely this margin↔line-height coupling. Also check `line-height: normal` resolution: hhea vs OS/2 typo vs usWinAscent/Descent (and the USE_TYPO_METRICS bit) routinely differ by 1px; compare against the canvas `fontBoundingBox*` numbers. Then check half-leading distribution and baseline snapping (floor vs round).

**d) Dialog auto-centering feedback.** A modal `<dialog>` is centered with auto margins; changing its height 21→20 changes the vertical leftover and, depending on odd-pixel rounding, **moves the entire dialog and all its glyphs by 1px**. That is a very plausible mechanism for "geometry fixed, full-frame worse." During layout experiments, pin the dialog with explicit top/left (in both browsers) to decouple this, and separately verify your auto-margin/centering rounding against Chromium. While there: UA `dialog` border is `solid` → **3px** (medium), padding 1em, and `::backdrop` is rgba(0,0,0,0.1) — over white that's 229.5, so a 229-vs-230 rounding mismatch tints the whole backdrop.

## 4. Reduction ladder: separate layout from paint

Get to zero diff on progressively harder pages, in both browsers:

1. Solid-color boxes only (no text, no theme) → validates geometry, borders, compositing.
2. Text in **Ahem** (the WPT test font: exact metrics, square glyphs, no AA ambiguity) → validates line boxes and baselines with rasterization noise removed. If Ahem doesn't match, it's purely layout; if it does, the residual is rasterization.
3. The select with `appearance: none` + explicit background/border/font on both sides → neutralizes theme painting.
4. Re-enable the native select skin and port Chromium's actual drawing (read the theme code, or capture Chromium's select at DSF 8 to reverse-engineer the gradient, radii, and arrow path exactly). Two *different* skins overlapping at a 1px offset change diff counts non-monotonically — another reason the margin experiment behaved weirdly.

## 5. Make the Chromium reference deterministic

If the agent generates the reference itself (rather than it being truly frozen), capture with:

```
--headless --screenshot --window-size=W,H --force-device-scale-factor=1
--force-color-profile=srgb --hide-scrollbars --font-render-hinting=none
--disable-lcd-text --disable-font-subpixel-positioning
--run-all-compositor-stages-before-draw --disable-threaded-animation
```

This forces grayscale, unhinted, integer-positioned text — far easier to match than default hinted/subpixel output. Pin the font binary (verify with `fc-match` that both sides resolve the same file) and the FreeType version. If the reference is frozen with default flags, know that **Skia applies gamma/contrast to glyph mask blending**; linear coverage blending in your engine guarantees small deltas on every glyph edge forever. Matching that curve (or negotiating a tolerance contract for glyph AA) is its own workstream — the delta histogram from §1 tells you whether it dominates.

## 6. Process changes

- **Don't let the scalar revert correct fixes.** Track a Pareto pair: (geometry-error count, pixel count). Land the geometry-correct change on a branch, then fix the compensating bug it exposed. Geometry error must reach zero before strict pixel equality is even possible; a temporary pixel regression that zeroes a structural error is progress.
- Report **strict and tolerant counts** side by side (Δ≤2, Δ≤8, Δ≤32) plus per-region buckets ("select border: 412, paragraph glyphs: 2300, backdrop: 358"). A change that kills big deltas while adding tiny ones is real progress the strict count hides.
- Add the geometry assertions to the frozen replay so box parity becomes a permanent gate, not a one-off measurement.
- The `check_docs.py` failure is pre-existing AGENTS.md drift vs origin/main — orthogonal; rebase or note it, don't let it consume cycles.

If I had to bet on the single highest-value next step: run the cluster + translation analysis (§1) on the frames it already has. I'd expect it to show the margin change shifting all text by 1px, pointing straight at baseline/metrics rounding (§3a/c) or dialog centering (§3d) as the true bug the 2px margin was accidentally canceling.
~~~

### A5 — Elena

~~~text
Here's what I'd suggest, based on the most telling clue in the report: **making the geometry match made the pixel diff worse**. That's a strong signal that the agent is optimizing the wrong thing.

## 1. Stop hill-climbing on the scalar diff count

"3,070 vs 3,166 differing pixels" is a single number that conflates every cause: layout shifts, glyph antialiasing, widget painting, backdrop compositing. A ±96 change from a 1px layout shift is noise-level feedback for a decision like "revert the geometry fix." The agent needs **attribution**, not a smaller number.

Concretely, have it produce:
- A **diff map**: an image marking every differing pixel, so it can *see* where they are (text? select arrow? dialog border? everywhere?).
- A **magnitude histogram**: how many differing pixels have max channel delta of 1–2 (antialiasing-level noise) vs. larger (structural). If 90% of the 3,070 are ±1-per-channel, no layout change will ever fix them.
- **Per-region counts**: dialog chrome / paragraph text / select / outside.

One cheap hypothesis this immediately tests: if the differences are spread *uniformly* with tiny deltas, the dialog's semi-transparent backdrop (`::backdrop`) may be off by 1/255 in alpha or composited with straight instead of premultiplied alpha — that alone can produce thousands of diff pixels.

## 2. The 1px error may not be the margin at all

If Chromium and the agent's engine both apply `margin-top: 2px` from the UA stylesheet, and Chromium still gets a 20px paragraph, then the discrepancy is probably **not the margin value** — it's in how the select's own box or the line-box algorithm computes. Two possibilities worth checking:

- The select's **intrinsic border-box height** may be 1px off (font metrics, inner padding, border). If Chromium's select is 18px tall and the agent's is 19px, the margin is a red herring and the real fix is in form-control sizing.
- Line-box height computation with a baseline-aligned inline-block carrying vertical margins is a subtle area; the engine may be absorbing the margin into the ascent when Chromium doesn't.

Editing the UA stylesheet value to force the geometry is treating the symptom — and it likely perturbs other painted pixels, which could explain the "worse" result. Have the agent dump **full-precision** rectangles (fractional, not rounded — `getBoundingClientRect` gives subpixel values; also `Range.getClientRects()` for text fragments) for the dialog, paragraph, line box, select, and its inner text, in *both* engines, and compare before touching CSS again. Also note Chromium snaps box painting to whole device pixels at paint time while layout stays fractional — matching rounded rects doesn't guarantee matching painted edges.

## 3. Build a minimal repro ladder

Bisection by page, measuring diff at each rung:

1. Empty dialog (chrome + backdrop only)
2. Paragraph with plain text, no select
3. Paragraph containing only the select
4. The full original page

Whichever rung introduces the bulk of the ~3,070 pixels identifies the subsystem. If rung 2 alone produces most of the diff, it's text rasterization and layout work is pointless.

## 4. If it's text: check the rasterization stack, not the CSS

- Confirm the **same font file** actually resolves in both engines (on the Chromium side, CDP's `CSS.getPlatformFontsForNode` reports the real file used).
- **Hinting, subpixel glyph positioning, and LCD vs. grayscale AA** will cause per-glyph pixel differences even with identical geometry. Note that headless Chromium typically disables LCD subpixel AA — if the agent's engine (or a headed reference capture) differs here, text pixels can never match.
- If the agent controls the reference capture, pinning flags (e.g., `--force-device-scale-factor=1`, `--disable-lcd-text`, `--font-render-hinting=none`, software rendering) removes degrees of freedom.

## 5. If it's the select: theme and state parity

- Chromium paints form controls via its theme; headless Chromium uses a default mock theme while headed Linux may follow GTK. The reference must be captured the same way every time.
- Check **focus state**: a dialog may autofocus the select, and a focus ring is a large painted feature. Both captures must be in identical focus/hover/active states, same caret behavior, animations settled.
- Verify determinism: capture the same build twice and require byte-identical screenshots before trusting any diff measurement.

## 6. Housekeeping

The `check_docs.py` failure on unchanged `AGENTS.md` is unrelated to parity — sync it with `origin/main` (or scope the check) so it stops polluting the signal.

**The one-line version for the agent:** stop iterating on CSS values against a scalar metric; generate the diff map and magnitude histogram, attribute the 3,070 pixels to regions and causes, and dump full-precision geometry for both engines — the data will say whether the problem is the select's box, the line layout, glyph rasterization, or the backdrop.
~~~

*(An earlier answer from Sam was superseded by Maya's (A1). Its still-valid, code-verified parts are folded into §3 step 2 and §3 step 4: the `inline_block_baseline` / `fragment_baseline` / `finish_line` code trail, isolation variants A–D, and "print intermediate values, not just final coordinates".)*

---

## Appendix B — `glyph_oracle.py` (FreeType oracle + reference algorithm)

`pip install freetype-py numpy`, then `python3 glyph_oracle.py selftest` reproduces the table in §1a on any machine with DejaVu Sans.
To use it on the real engine: write a tiny C++ harness that calls `TrueTypeFont::rasterize_glyph_index` for each glyph/size/phase and dumps `lite.json`, then run `python3 glyph_oracle.py compare lite.json`. Done when it exits 0 with `--tol 0`.

```python
#!/usr/bin/env python3
"""
Glyph-coverage oracle: Litebird text rasterizer vs FreeType (what Chromium/Skia uses on Linux).

  pip install freetype-py numpy
  python3 glyph_oracle.py selftest [--font PATH]      # shows old-style vs FreeType-faithful coverage
  python3 glyph_oracle.py compare lite.json [--font PATH] [--tol 0]

lite.json is dumped by a tiny C++ harness around TrueTypeFont::rasterize_glyph_index:
  [{"ch":"U","px":13.3333,"phase":0.0,"x0":0,"y0":-10,"w":8,"h":10,"cov":[...w*h bytes, row-major...]}, ...]
  x0/y0 = left/top of the bitmap relative to the pen origin on the baseline, y DOWN
  (so a glyph that rises 10px above the baseline has y0 = -10).
Reference settings = headless Chromium with --font-render-hinting=none: unhinted outlines,
grayscale (A8) coverage, size in 26.6 fixed point, glyph x shifted by 0/.25/.5/.75 px (26.6: 0/16/32/48).
"""
import sys, json, math, argparse
import numpy as np, freetype

DEFAULT_FONT = '/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf'

class FT:
    def __init__(self, path):
        self.face = freetype.Face(path); self.upem = self.face.units_per_EM
    def size(self, px):
        self.face.set_char_size(int(round(px * 64)), 0, 72, 72)        # 26.6 size, like Skia
    def gid(self, ch): return self.face.get_char_index(ord(ch))
    def render(self, gid, px, phase=0.0):
        """FreeType reference bitmap -> (cov[h,w] int, x0, y0_down)"""
        self.size(px)
        m = freetype.Matrix(0x10000, 0, 0, 0x10000)
        d = freetype.Vector(int(round(phase * 64)), 0)                  # outline translated in 26.6
        self.face.set_transform(m, d)
        self.face.load_glyph(gid, freetype.FT_LOAD_NO_HINTING | freetype.FT_LOAD_RENDER)
        g = self.face.glyph; bm = g.bitmap
        self.face.set_transform(m, freetype.Vector(0, 0))
        if bm.rows == 0 or bm.width == 0: return None
        arr = np.array(bm.buffer, dtype=np.int32).reshape(bm.rows, bm.pitch)[:, :bm.width]
        return arr, g.bitmap_left, -g.bitmap_top
    def scaled_segments(self, gid, px, phase=0.0):
        """FreeType's own scaled outline (26.6 ints), as ('L',p0,p1) / ('Q',p0,ctl,p1) segments"""
        self.size(px)
        self.face.load_glyph(gid, freetype.FT_LOAD_NO_HINTING | freetype.FT_LOAD_NO_BITMAP)
        dx = int(round(phase * 64)); segs = []; cur = [None]; st = [None]
        def close():
            if cur[0] is not None and st[0] is not None and cur[0] != st[0]: segs.append(('L', cur[0], st[0]))
        def mv(a, c): close(); cur[0] = (a.x + dx, a.y); st[0] = cur[0]; return 0
        def ln(a, c): p = (a.x + dx, a.y); segs.append(('L', cur[0], p)); cur[0] = p; return 0
        def cn(b, e, c): p = (e.x + dx, e.y); segs.append(('Q', cur[0], (b.x + dx, b.y), p)); cur[0] = p; return 0
        def cb(a, b, c, d): return 0
        self.face.glyph.outline.decompose(None, mv, ln, cn, cb); close()
        return segs

# ---- (1) what Litebird does today: 4 vertical sub-scanlines, exact horizontal spans, lround(cov*255)
def old_style(segs, ksub=4):
    L = []
    for s in segs:
        if s[0] == 'L': L.append((s[1][0], s[1][1], s[2][0], s[2][1]))
        else:
            p0, p1, p2 = s[1], s[2], s[3]; prev = p0
            for i in range(1, 17):
                t = i / 16
                x = (1-t)**2*p0[0] + 2*(1-t)*t*p1[0] + t*t*p2[0]; y = (1-t)**2*p0[1] + 2*(1-t)*t*p1[1] + t*t*p2[1]
                L.append((prev[0], prev[1], x, y)); prev = (x, y)
    E = [(a/64, -b/64, c/64, -d/64) for a, b, c, d in L]
    if not E: return None
    ix0 = math.floor(min(min(e[0], e[2]) for e in E)); iy0 = math.floor(min(min(e[1], e[3]) for e in E))
    ix1 = math.ceil(max(max(e[0], e[2]) for e in E)); iy1 = math.ceil(max(max(e[1], e[3]) for e in E))
    w, h = ix1 - ix0, iy1 - iy0; cov = np.zeros((h, w), np.int32)
    for row in range(h):
        acc = [0.0] * w
        for sy in range(ksub):
            sample = iy0 + row + (sy + .5) / ksub; cr = []
            for (x0, y0, x1, y1) in E:
                if (y0 <= sample < y1) or (y1 <= sample < y0):
                    cr.append((x0 + (sample - y0) / (y1 - y0) * (x1 - x0), 1 if y1 > y0 else -1))
            cr.sort(); wind = 0; start = 0.0
            for cx, dd in cr:
                prev = wind; wind += dd
                if prev == 0 and wind != 0: start = cx
                elif prev != 0 and wind == 0:
                    xl, xr = start - ix0, cx - ix0
                    for col in range(max(0, math.floor(xl)), min(w, math.ceil(xr))):
                        l, r = max(xl, col), min(xr, col + 1)
                        if r > l: acc[col] += r - l
        for col in range(w): cov[row, col] = math.floor(min(1.0, acc[col] / ksub) * 255 + .5)
    return cov, ix0, iy0

# ---- (2) FreeType-faithful: flatten conics with ftgrays' rule, exact area, coverage = min(255, floor(area*256))
def ft_faithful(segs):
    lines = []
    for s in segs:
        if s[0] == 'L': lines.append((s[1][0]*4, s[1][1]*4, s[2][0]*4, s[2][1]*4))      # 26.6 -> 24.8
        else:
            p0 = (s[1][0]*4, s[1][1]*4); p1 = (s[2][0]*4, s[2][1]*4); p2 = (s[3][0]*4, s[3][1]*4)
            dx = max(abs(p2[0] + p0[0] - 2*p1[0]), abs(p2[1] + p0[1] - 2*p1[1])); n = 1
            while dx > 64: dx >>= 2; n <<= 1            # bisect until 2nd difference <= 1/4 px (ONE_PIXEL/4 in 24.8)
            prev = p0
            for i in range(1, n + 1):
                t = i / n
                x = (1-t)**2*p0[0] + 2*(1-t)*t*p1[0] + t*t*p2[0]; y = (1-t)**2*p0[1] + 2*(1-t)*t*p1[1] + t*t*p2[1]
                lines.append((prev[0], prev[1], x, y)); prev = (x, y)
    L = [(a/256, -b/256, c/256, -d/256) for a, b, c, d in lines]
    if not L: return None
    ix0 = math.floor(min(min(a, c) for a, b, c, d in L)); iy0 = math.floor(min(min(b, d) for a, b, c, d in L))
    w = math.ceil(max(max(a, c) for a, b, c, d in L)) - ix0 + 2; h = math.ceil(max(max(b, d) for a, b, c, d in L)) - iy0
    acc = np.zeros((h, w + 2))
    for (x0, y0, x1, y1) in L:                       # signed-area accumulation (same idea as ftgrays cells)
        x0 -= ix0; x1 -= ix0; y0 -= iy0; y1 -= iy0
        if y0 == y1: continue
        dr, (px_, py_, qx, qy) = (1.0, (x0, y0, x1, y1)) if y0 < y1 else (-1.0, (x1, y1, x0, y0))
        k = (qx - px_) / (qy - py_)
        for y in range(max(0, int(math.floor(py_))), min(h, int(math.ceil(qy)))):
            yt, yb = max(y, py_), min(y + 1, qy); dd = dr * (yb - yt)
            xa, xb = px_ + k * (yt - py_), px_ + k * (yb - py_); xl, xr = min(xa, xb), max(xa, xb)
            i0, i1 = int(math.floor(xl)), int(math.ceil(xr))
            if i1 <= i0 + 1:
                xm = 0.5 * (xa + xb) - i0; acc[y, i0] += dd - dd * xm; acc[y, i0 + 1] += dd * xm
            else:
                s_ = 1.0 / (xr - xl); f0 = xl - i0; a0 = 0.5 * s_ * (1 - f0)**2; f1 = xr - i1 + 1; am = 0.5 * s_ * f1**2
                acc[y, i0] += dd * a0
                if i1 == i0 + 2: acc[y, i0 + 1] += dd * (1 - a0 - am)
                else:
                    a1 = s_ * (1.5 - f0); acc[y, i0 + 1] += dd * (a1 - a0)
                    for xi in range(i0 + 2, i1 - 1): acc[y, xi] += dd * s_
                    acc[y, i1 - 1] += dd * (1 - (a1 + (i1 - i0 - 3) * s_) - am)
                acc[y, i1] += dd * am
    cov = np.minimum(np.abs(np.cumsum(acc, axis=1)), 1.0)
    return np.minimum(255, np.floor(cov * 256 + 1e-9)).astype(np.int32)[:, :w], ix0, iy0

def diff(a, b):
    (A, ax, ay), (B, bx, by) = a, b
    x0, y0 = min(ax, bx), min(ay, by); x1 = max(ax + A.shape[1], bx + B.shape[1]); y1 = max(ay + A.shape[0], by + B.shape[0])
    CA = np.zeros((y1 - y0, x1 - x0), np.int32); CB = CA.copy()
    CA[ay-y0:ay-y0+A.shape[0], ax-x0:ax-x0+A.shape[1]] = A; CB[by-y0:by-y0+B.shape[0], bx-x0:bx-x0+B.shape[1]] = B
    d = np.abs(CA - CB)
    return dict(ink=int(((CA > 0) | (CB > 0)).sum()), ne=int((d > 0).sum()), ge2=int((d >= 2).sum()), ge4=int((d >= 4).sum()), mx=int(d.max()))

def selftest(font):
    f = FT(font); cases = [('Update details', 13.3333), ('Cancel', 13.3333), ('Confirm', 13.3333), ('Favorite animal:', 16)]
    print('text                 size   phase | old-style (4 sub-scanlines): ink  !=  >=4  max | FreeType-faithful: ink  !=  >=2  max')
    for text, px in cases:
        for phase in (0.0, 0.25, 0.5, 0.75):
            tot = {'o': dict(ink=0, ne=0, ge4=0, mx=0), 'f': dict(ink=0, ne=0, ge2=0, mx=0)}
            for ch in text:
                if ch == ' ': continue
                gid = f.gid(ch); ref = f.render(gid, px, phase); segs = f.scaled_segments(gid, px, phase)
                if ref is None: continue
                o = diff(ref, old_style(segs)); n = diff(ref, ft_faithful(segs))
                for k in ('ink', 'ne', 'ge4'): tot['o'][k] += o[k]
                for k in ('ink', 'ne', 'ge2'): tot['f'][k] += n[k]
                tot['o']['mx'] = max(tot['o']['mx'], o['mx']); tot['f']['mx'] = max(tot['f']['mx'], n['mx'])
            o, n = tot['o'], tot['f']
            print(f'{text:20} {px:6} {phase:5} | {o["ink"]:27} {o["ne"]:4} {o["ge4"]:4} {o["mx"]:4} | {n["ink"]:23} {n["ne"]:4} {n["ge2"]:4} {n["mx"]:4}')

def compare(path, font, tol):
    f = FT(font); bad = 0
    for e in json.load(open(path)):
        gid = f.gid(e['ch']); ref = f.render(gid, e['px'], e.get('phase', 0.0))
        mine = (np.array(e['cov'], np.int32).reshape(e['h'], e['w']), e['x0'], e['y0']) if e['w'] and e['h'] else None
        if ref is None or mine is None:
            print(f"{e['ch']!r} {e['px']}px: {'missing ref' if ref is None else 'missing lite bitmap'}"); bad += 1; continue
        d = diff(ref, mine); ok = d['mx'] <= tol; bad += (not ok)
        print(f"{'ok  ' if ok else 'FAIL'} {e['ch']!r} {e['px']}px phase {e.get('phase', 0.0)}: ink {d['ink']} differ {d['ne']} (>=2: {d['ge2']}, >=4: {d['ge4']}) max {d['mx']}")
    sys.exit(1 if bad else 0)

if __name__ == '__main__':
    ap = argparse.ArgumentParser(); ap.add_argument('cmd', choices=['selftest', 'compare']); ap.add_argument('file', nargs='?')
    ap.add_argument('--font', default=DEFAULT_FONT); ap.add_argument('--tol', type=int, default=0); a = ap.parse_args()
    selftest(a.font) if a.cmd == 'selftest' else compare(a.file, a.font, a.tol)
```

---

## Appendix C — Repo references (`main` at `79a5e76`; line numbers approximate)

| What | Where |
|---|---|
| Glyph rasterizer | `src/render/FontRenderer.cpp` ≈L4900–5010 (`TrueTypeFont::rasterize_glyph_index`) |
| Select / button / dialog UA rules | `src/css/StyleResolver.cpp` ≈L1655–1722 |
| Inline-block baseline, `fragment_baseline`, `finish_line`, vertical placement | `src/layout/LayoutBox.cpp` ≈L2969–3020, ≈L3138–3150 |
| Form controls become inline-block; select label synthesis | `src/layout/LayoutTree.cpp` ≈L301, ≈L1072–1079 |
| Reference harness (Chromium via `@sparticuz/chromium`) | `tools/real_pages/holdout-01/oracle.cjs`, `README.md` |
| Region diagnostics and native-control probes | `tools/real_pages/holdout-01/` → `pixel_diagnostic.py`, `h3_native.py`, `h3_reference_regions.cjs`, `native_button_compare.py`, `button_text_compare.py`, `fractional_size_compare.py` |
| Rejected experiments | `tools/real_pages/holdout-01/rejected_fractional_*.patch`; `docs/findings/517-chromium-native-control-pixels.md` |
| H3 notes | `docs/tasks/dialog-gets-its-ua-box-and-centring-since-phase-223.md`; `docs/phases/812-authored-button-border-styles.md` |
| `line-height: normal` = 1.25 × font size; text baseline model | `include/litebird/css/StyleResolver.hpp` ≈L752–756 (`effective_line_height`); `src/layout/LayoutBox.cpp` ≈L2950–2967 (`text_baseline`) |
| Vendored Ahem font (layout-only runs) | `tests/wpt/fonts/Ahem.ttf`, `tests/font/652-ahem-decoded.ttf` |
| Text painter: size, pen x, baseline y rounding | `src/render/FontRenderer.cpp` ≈L6291, ≈L6316, ≈L6328 |
| Frozen frames | `tools/real_pages/holdout-01/results-rerun06/oracle-frames/` |
