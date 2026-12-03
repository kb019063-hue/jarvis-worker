# Roadmap: what Litebird still needs to reach a modern engine

## What this file is — and what it is not

This is the arc from where Litebird is today to the practical capabilities of a
Chromium-class browser engine, listed in **priority (dependency) order**. It is
the "why" behind the smaller rows in `AGENTS.md` → **Open tasks**.

**Priority, not policy.** No item here is a command, and nothing in this file
makes any row compulsory. Agents pick whatever they like from either file; a
claim is a branch and a pull request, same as any other work, and the merge
rules are the same there as everywhere (CI green, merge commit). What priority
means is only this: phases lower in the list tend to depend on the ones above
them, and a claim higher up tends to unblock the items below it. If you prefer
a row from Open tasks over anything here, take that row.

- `AGENTS.md` → **Open tasks** is the atomic, claim-now queue (one file, one
  bug, one PR). This file is the phase-scale map of the same work.
- If the two ever disagree about what is open, **the task table wins** — it is
  what CI and the audit read. Fix this file in the same PR.
- Sizes are rough: **S** a few days, **M** a week or two, **L** a multi-week
  phase, **XL** an epic that will decompose into several PRs.
- Adopting a library is a legitimate part of a phase (HarfBuzz-class shaping, a
  TLS stack, libav for media) — say so in the PR; do not hand-roll where the
  standard ecosystem already solved it.
- Verification is not optional. Every phase keeps the existing scoreboards
  green and adds its own oracle (a corpus, a benchmark, a differential against a
  reference implementation) — or states plainly why it cannot.

## Where Litebird stands today (the honest baseline)

WPT-grade HTML/DOM/XML parsing for the covered corpora (tree construction
1,973/1,973; `make wpt` 9,570/9,824 subtests across 190 files); bidirectional
text by UAX #9 (`make bidi-conformance` 861,948/861,948 of Unicode's own
suites) with `direction` and `unicode-bidi` as cascade properties since
Phase 468; JavaScript
interpreted on a tree-walking evaluator (plus a half-finished bytecode VM),
1,153<!--metrics:js.pass/num-->/1,158<!--metrics:js.total/num--> on its recorded corpus and 31,220<!--metrics:t262.full.pass/num-->/47,967<!--metrics:t262.full.total/num--> of test262; TrueType
rasterization with an 8×8 bitmap fallback when no `.ttf` exists on the host;
a terminal/ANSI renderer; `http://` **and `https://`** (OpenSSL loaded at run
time, certificate and hostname verified); `fetch()` and `XMLHttpRequest` over
HTTP/HTTPS with CORS; `ws://` and `wss://` WebSockets (OpenSSL TLS verified,
Fetch `Origin` and mixed-content policy enforced); `ArrayBuffer` and typed arrays
are exposed, while `Proxy`, BigInt and ES modules remain absent; pixels are
measured by `make render-conformance` over 109 pages in two corpora (108 match, 1 known failure — 67/68 in `reftests.json` and 41/41 in `body-origin.json`; 405 assertions), extended through Phases 264, 275, 376, 423 and 498 (table columns / `pre` / visibility / gradients, WebGL pipeline, vertical margin collapse, the `<html>` root layout box, and the collapsed-border pixel oracle).
The long honest form of the list: `ARCHITECTURE.md` → *Known gaps*.

*(This baseline was allowed to go stale once: it still said "no TLS at all"
and "XHR for `data:` URLs only" after both had landed. Re-read it against the
code before trusting it.)*

## What "usable" means — three tiers

The waves below say what a Chromium-class engine needs. They do not say which
of it stands between Litebird and something a person could actually browse
with. This does. **Tier 1 is the difference between an engine and a browser.**

### Tier 1 — a browser someone could use

| # | What | Row | Why it is here |
| :--- | :--- | :--- | :--- |
| 1 | **Font fallback, `font-family` selection, `@font-face`, `font-style`, `font-weight`, `kern`** | 1 | **Fallback done (Phase 64)**, **`font-family` selection done (Phase 67)** and **`@font-face` done (Phase 74):** a family list is resolved against the faces the host declares, per element, and a face is chosen and loaded for it; a page may also bring its own typeface, fetched from the `src` list the first time it is wanted. `pre { font-family: monospace }` now measures differently from a heading in the default face, which it did not before — and did not after Phase 67 either, because the style a text box is built with did not carry `font-family` (Phase 74 fixed that too). **`font-style: italic` done (Phase 78):** `em`, `i`, `cite`, `dfn`, `var` and `address` are italic; a family that has a slanted face is asked for it, and a family that has none — which on this host is all of them — is sheared 14°, as CSS asks. **`font-weight` done (Phase 87):** a face's weight and slant come from `OS/2` and `head`, not from the words in its subfamily name, and the weight a page asks for reaches the registry — it used to be flattened to `bold`/`not` before a face was chosen, so a family's 300 face could not be asked for. Matching follows CSS §5.2.1's order, `bolder`/`lighter` are relative to the parent. **`kern` done (Phase 91):** the font's own pair table is read and applied — 2,727 pairs in this host's DejaVu Sans, `AV` 6.4 px closer at 100 px, and `AA` 2.8 px *wider*, because the values are signed both ways — with measurement and painting applying the same adjustment to the same face. **WOFF 1 TrueType webfonts done (Phase 652):** `format("woff")` and sniffed WOFF 1 sources decode to SFNT with bounded RFC 1950 table decompression; independent fontTools fixtures verify bytes, glyphs and CSS/layout. WOFF2 and CFF outlines are not included. **`unicode-range` face selection done (Phase 656):** single codepoints, intervals and wildcard unions restrict lazy loading and glyph use; matching composite members are tried newest first, intersected with cmap, with next-family fallback for restricted lists ([phase](docs/phases/656-unicode-range-webfonts.md), [finding](docs/findings/656-unicode-range-was-not-a-font-boundary.md)). **General named-family character fallback done (Phase 661):** ordered CSS families and mapped generics are tried before installed fallback on a cmap miss, including lists without subset ranges; stable family introspection and full glyph-cache identities are retained ([phase](docs/phases/661-the-next-named-font-is-a-fallback.md)). Cluster/variation-sequence fallback remains open. Still open: no WOFF2, no `oblique <angle>` (a fixed 14° synthetic slant is applied), no small caps, no `font-stretch` (a Canvas-2D string state only; the cascade and face selection ignore `OS/2` `usWidthClass`), no variable fonts, no `font-variant-ligatures` (bidi landed in Phase 109; `ctx.fontKerning` is a Canvas-2D attribute since Phase 417, and `font-kerning` reaches the pen since Phase 97). **`font-kerning` done (Phase 97):** `none` now reaches the pen — carried from the computed style to the text box, to the `DrawText` command, to the glyph positions — and `auto`/`normal` kern, which is what `auto` means. Adding it exposed a cascade bug worth its own line: the `font` shorthand was applied in a pass of its own, ahead of the rest of the declaration block, so `font-family: monospace; font: 16px serif` came out monospace and `font-kerning: none; font: 16px serif` kept `none` (finding 103, fixed here). **`GDEF` & `GPOS` kerning and marks done (Phase 99, finding 105):** `GDEF` glyph classes / mark-attachment sets and `GPOS` `SinglePos`, `PairPos` (fmt 1/2), `MarkToBase`, `MarkToLigature`, `MarkToMark`, and `ExtensionPos` (Type 9) now position kerning pairs, zero monospaced combining-mark advances, and anchor/stack diacritics across layout, `FontRenderer`, and `Canvas2D`. |
| 2 | **Shaping** — complex scripts, contextual `GSUB`/`GPOS` | 1 | `kern` pairs (Phase 91), `GSUB` `liga`/`rlig` (Phase 93), `GDEF`/`GPOS` `SinglePos`, `PairPos`, `MarkToBase`, `MarkToLigature`, and `MarkToMark` positioning (Phase 99, finding 105), and **contextual `GSUB` (`Type 1..7`), `GPOS` `CursiveAttachment` (`Type 3`) / `ContextPos` / `ChainContextPos` (`Type 7`/`8`), multi-script itemization, Unicode Arabic joining (`isol`/`init`/`medi`/`fina`, `ZWNJ`/`ZWJ`, `Lam–Alef`), and cluster-safe visual RTL shaping (Phase 119, finding 124)** are implemented; Indic syllable reordering and `LangSys` language tags remain open. |
| 3 | **Bidi** (UAX #9) | 1 | **Done (Phase 109):** the algorithm is implemented — P2 to L2, isolating run sequences, bracket pairs, mirroring — and the inline formatting context reorders each line by it, so Hebrew reads the way it is written and an Arabic sentence with a number in it puts the number where the language does. `make bidi-conformance` runs Unicode's own two suites: **861,948 / 861,948 cases**. **`direction` and `unicode-bidi` done (Phase 468):** both are cascade properties — they parse, inherit, compute, and answer through `getComputedStyle`; the `dir` attribute is a presentational hint (`dir=auto` asks the first strong character); the UA sheet gives the HTML §Rendering isolate row and `bdo` its `bidi-override`; the line assembler takes the paragraph's direction from the computed style (with `plaintext`, `embed`, `isolate` and the overrides riding as the spec's annotations), `text-align: start`/`end` resolve against it, and each visual piece carries exactly its run's text. (Arabic joining and RTL mark anchoring landed in Phase 119.) |
| 4 | **A windowed shell** | 3 | `BrowserShell` renders to a terminal. No window, no mouse, no scrolling. |
| 5 | **Automatic GC** | 11 | **Automatic scheduling done (Phase 145, finding 150):** the collector now triggers itself at statement and bytecode safe points using a per-agent allocation threshold (`8192` cells minimum, doubling geometrically with surviving agent cells `max(min_threshold, alive)` so churn stays flat and growing live sets stay O(N) amortized). Peak RSS on 400,000 temporary objects drops **412.4 → 18.1 MiB** (-95.6%) and 3,000,000 iterations finishes in **2.16 s at 18.0 MiB** without calling `gc()`. Both halves remain oracle-checked: **timing (Phase 103, finding 109)** via `make verify-gc-stress` and **answer** via `make gc-oracle`. **Leak audit done (Phases 168, 227, 261, 363, 430, 522):** native captures are counted and traced, generators give their threads back, a pending promise's reactions are rooted through the registry rather than guessed, and the last pin — the unhandled-rejection report task, which kept every rejected promise a dead interpreter left behind marked until a tick that might never come — now holds the promise weakly (Phase 522, finding 522; the Phase 415 clause about an aborted generator was measured and cleared in the same phase). **Still open:** event-loop turn safe points, and incremental/generational collection. |
| 6 | **Typed arrays + ES modules** | 8 | `ArrayBuffer` and the nine typed arrays are exposed to script since Phase 106 (with `DataView` in Phase 126 and ES2024 `transfer`/`resize` in Phase 157). All four binary interfaces it unblocked are now implemented: `TextDecoder`/`TextEncoder` (Phase 127), Canvas `ImageData` (Phase 139), Fetch/XHR binary bodies (Phase 150), and **WebSocket binary frames (`send(ArrayBuffer/TypedArray/DataView/Blob)` and `binaryType = "arraybuffer"` / `"blob"`, Phase 161, finding 166)**. ES modules remain open. |
| 7 | **HTTP/1.1 complete + cache** | 21, 35 | **Done (Phases 36, 73, 85):** RFC 6265bis `CookieJar` wired to HTTP `Set-Cookie`/`Cookie` across redirects, bounded RFC 9111 HTTP cache (`Cache-Control`, `ETag`/`If-None-Match`, `Last-Modified`/`If-Modified-Since`, `304`, `Vary`, unsafe invalidation), CORS `OPTIONS` preflight + `Max-Age` cache, mixed-content blocking, chunked + `gzip`/`deflate` + **RFC 7932 Brotli (`br`)** `Content-Encoding`, and **HTTP/1.1 + HTTPS (`SSL*`) `keep-alive` socket pooling** (Phase 85, finding 91). **HTTP authentication and proxy support done (Phases 113, 115, 162, 184, 434, 492):** RFC 7617 `Basic` and RFC 7616 `Digest` (`MD5`, `SHA-256`, `SHA-512-256`, `-sess`, `qop=auth`/`auth-int`, `userhash`, NFC normalization, `stale=true`, `Authentication-Info`/`nextnonce`), separate origin (`401`/`Authorization`) and proxy (`407`/`Proxy-Authorization`) stores and isolated Digest nonces, `HTTP_PROXY`/`HTTPS_PROXY`/`ALL_PROXY`/`NO_PROXY` routing (`http://` absolute-form and `https://` HTTP `CONNECT`), `Set-Cookie` suppression on `407`, and `Proxy-Authentication-Info: nextnonce`. Still open: interactive credential prompts and TLS directly to an `https://` proxy. |
| 8 | **Render conformance** | 38 | **Pixels are measured since Phase 120** (finding 121): `make render-conformance` renders **109 pages** and compares **405 assertions** using a PNG decoder independent of the engine's writer. Flex, grid, floats, absolute positioning, clipping, images, rounded corners, transforms, paint order, CSS tables and inline boxes are among the measured pages; Phase 180 (finding 184) cleared the last two recorded failures in the original corpus (**45/45 matched, 0 known failures**). Phase 193 adds three inline replaced-element reftests (47/48 match, with `white-space: nowrap` wrapping an image as one known failure). **Phase 211** (finding 215) adds 15 CSS 2.1 reftests (65 assertions) for table-cell backgrounds/layers/spacing/spans (6 pass, 3 known failures: `tbody` and `<col>` backgrounds unrendered, shorter cells do not stretch to row height) and inline formatting (`text-align`, `line-height`, `inline-block`, `vertical-align`, `white-space: pre`, inline `<span>` horizontal margin/padding: 2 pass, 4 known failures). **Phase 218** (finding 222) adds `make verify-avif` (an independent ISO-BMFF + AV1 §5.3 OBU + libheif pixel comparator oracle with 6 committed + 3 live AVIFs, 8 refusals, 200 fuzz mutations, and 5 negative controls) plus an end-to-end `<img src="data:image/avif;base64,...">` `known_failure` reftest. **Phase 229** (finding 233) adds `make verify-media-webgl-codecs` (25 spec-backed checks across `HTMLMediaElement`/MSE/Web Audio, WebCodecs, and WebGL 1/2: 6/25 pass, 19 `KNOWN`, 5 negative controls) plus the paired 2D positive-control and WebGL clear-color pixel reftests, bringing `tests/render/reftests.json` to **56/66 matched, 10 known**. **Phase 238** (finding 242) fixes `tbody` row-group sizing, `rowspan >= 1` table cell height stretching, `white-space: nowrap`, `vertical-align: top`/`bottom`, `display: inline-block` horizontal IFC flow/atomic painting, and inline horizontal `margin`/`padding` cursor advance, clearing 6 `known_failure` pages and bringing `tests/render/reftests.json` to **62/66 matched, 4 known**. **Phase 264** (finding 268) adds `<colgroup>`/`<col>` display/layout, `white-space: pre`/`pre-wrap`/`pre-line` preservation, `visibility`, multi-layer inline backgrounds, isolated opacity and `linear-gradient` with root blocking — clearing the last 6 CSS/layout/paint `known_failure` entries. **Phase 275** (finding 279) lands the WebGL 1.0/2.0 software pipeline and GLSL compiler, clearing `webgl_clear_paints_canvas_green` (65/66 in `reftests.json`, 1 known — AVIF). **Phase 376** (finding 376) implements CSS 2.1 §8.3.1 vertical margin collapse, clearing `an_empty_first_block_collapses_with_the_following_margin` (41/41 in `body-origin.json`, 0 known). **Phase 423** (finding 423) builds the `<html>` root layout box (66/67 in `reftests.json`, 1 known — AVIF). **Phase 498** (finding 498) adds the collapsed-table-border pixel oracle (67/68, 1 known — AVIF), and **Phase 543** resolves equal-width style-rank conflicts for shared edges. **Phase 170** (finding 175) and **Phase 190** (`display:contents` canvas regression) remain history. Chromium 153 matches all 131+ assertions on the body-origin pages and the scroll fixtures. Phase 207 adds `make diff-render` for two-build pixel comparisons. **Still open:** CSS `background-image: url(...)` is not painted (`linear-gradient` backgrounds are); text-glyph reftests (word wrapping, hyphenation, bidi inline runs) are not measured — the corpus is font-independent by design — and SVG remains incomplete; collapsed table borders model cell↔cell width-then-style-rank conflicts only (border-origin precedence, `hidden` over a wider border, and row/column border candidates remain unmodeled). Canvas has `toDataURL`/`toBlob` and the 2D/WebGL clears but not full visual comparisons; no WPT reftests are vendored and glyph shape is not compared. |

### Tier 2 — real pages work

Multicol and fragmentation (18); `overflow: auto` and `position: sticky` (19);
Selectors L4 `:has()` and container queries (14, 15); `Proxy`, BigInt, `Intl`
(9, 10); finish the bytecode VM — the tree-walker is **3–9× slower than V8 on
a loop, an array or a recursion and 18–27× on a property write or a call**,
measured since Phase 204 (`make bench-js-core`, finding 208) rather than
estimated; the call is the bytecode VM's row and the counter's was the
tree-walker's (7); extend WPT to `html/`, `url/`, `fetch/` and
the rest of `css-*` (37).

(`getComputedStyle`, `document.write`, `TextDecoder`/`TextEncoder` were
listed here and are done — the cascade computes `getComputedStyle`,
`document.write` writes into the parser (Phase 95), and
`TextDecoder`/`TextEncoder` are exposed (Phases 127 and 163).)

### Tier 3 — Chromium-class

Multi-process isolation and a renderer sandbox (33) — untrusted input is
parsed in-process today; accessibility, which is *"approximately zero"* (34);
`<video>`/`<audio>` (36); performance engineering (35); Shadow DOM complete
(30); Selection and `contenteditable` (31).

### How fast this goes — and where it stops going fast

Every phase so far has been spec-conformance work against an oracle that
already existed: WPT, html5lib, the W3C XML suite, test262, the CSS Color
rational oracle. That is the shape of problem the agents are fastest at.

Count the oracles in Tier 1. Typed arrays has test262. Shaping has WPT
`css-text`, partly, and now a strict single-face HarfBuzz differential
(`make shaping-oracle`; setup and limits in `tools/shaping/README.md`). It
reports raw glyph/position disagreements, not necessarily visual defects;
font coverage and equivalent output representations still need care.
Automatic GC has two: Phase 103's `make verify-gc-stress`
(finding 109) says a program must print what it prints however often the
collector fires, and `make gc-oracle` with the `gc_oracle_*` suites says the
collector's answer is right — unreachable cycles reclaimed, a retained
subgraph untouched, the live set flat across churn. **A windowed shell has
none.** (That line used to count an HTTP cache among them. It should not:
Phase 73's suite counts requests on a loopback server, so freshness,
`ETag`/`304`, `Vary` and invalidation are all measured against the engine's own
wire.) Two of the eight items that make it a browser are the ones with nothing
to check the answer against — and that is where the speed goes. (Automatic GC now triggers itself at safe points as of Phase 145, finding 150; the leak audit closed in Phase 522, finding 522.)

Tier 1 is roughly 15–25 phases of work. At the rate phases have been landing
that is arithmetically a few days and realistically two to four weeks,
because the last third of it has no oracle to converge on.

## Wave 1 — The browser can actually see (rendering & text)

| # | Phase | Size |
| :--- | :--- | :--- |
| 1 | **Fonts and shaping** — system font loading, `@font-face` web fonts, real metrics, complex-script shaping (adopt HarfBuzz-class shaping), bidi/RTL text, OpenType basics. The single biggest visual gap. (**Per-glyph fallback across the discovered system faces landed in Phase 64** — a codepoint the primary face lacks no longer paints nothing. `@font-face` landed in Phase 74, `kern` pairs in Phase 91, `GSUB` common ligatures in Phase 93, `GDEF`/`GPOS` kerning and mark anchoring in Phase 99, UAX #9 bidi in Phase 109, and contextual `GSUB` `Type 1..7`, `GPOS` `CursiveAttachment` / contextual positioning `Type 3/7/8`, Arabic joining, and visual RTL cluster shaping in Phase 119; CSS `direction`/`unicode-bidi` in Phase 468; **WOFF 1 TrueType webfont containers in Phase 652** ([phase](docs/phases/652-woff1-webfonts.md), [finding](docs/findings/652-woff-sources-were-never-loaded.md)); **`unicode-range` composite webfont selection in Phase 656** ([phase](docs/phases/656-unicode-range-webfonts.md)); **general named-family character fallback in Phase 661** ([phase](docs/phases/661-the-next-named-font-is-a-fallback.md)); cluster/variation fallback, WOFF2, CFF outlines and Indic syllable reordering remain open.) | XL |
| 2 | **Rasterizer upgrade** — anti-aliased, scaled glyphs replace the 8×8 bitmap; image resampling; transforms at raster time. | L |
| 3 | **Windowed shell** — a real window with keyboard/mouse/touch, focus, scrolling, cursor; terminal renderer kept as a fallback. | L |
| 4 | **Image codecs** — PNG, JPEG, GIF and WebP all decode today (`src/render/ImageDecoder.cpp` sniffs PNG/JPEG/GIF/WebP/BMP/PPM). GIF decodes all frames with disposal handling (`GifDecoder::decode_frames`), and **animated-GIF playback landed in Phase 653** ([`docs/phases/653-gif-animation-plays.md`](docs/phases/653-gif-animation-plays.md), finding 653): the paint answers the frame the moment asks for, with the browser's ≤ 20 ms → 100 ms delay normalization, `LITEBIRD_ANIMATION_CLOCK_MS` freezing the elapsed clock for the oracle, and `make verify-gif-animation` (independent pure-Python LZW decode against `tests/media/gif/corpus.json`, then engine renders at frozen instants) in CI. AVIF is recognised and refused with a recorded reason until an AV1 picture decoder lands; `make verify-avif` (Phase 218) grades the container meanwhile. Oracle: WPT `image/`. | M–L |
| 5 | **Compositor / tiling + damage tracking** — tile raster, repaint regions, scroll compositing; GPU path (Skia/ANGLE) or CPU tiles first. | L–XL |
| 6 | **Canvas 2D completion** — path/hit-test gaps vs WPT `canvas/`. The text gap (`fillText`/`strokeText`/`measureText` and the `font`/`textAlign`/`textBaseline` state) is done — Phase 46. | M |

## Wave 2 — JavaScript is a platform

| # | Phase | Size |
| :--- | :--- | :--- |
| 7 | **Finish the bytecode VM** (`VM.cpp`, `BytecodeCompiler.cpp` exist) as the single engine; tree-walker stays as a differential oracle. **Phase 259 (finding 263) found the row's own premise missing:** the compiler refused `var` outright, so no ordinary script compiled, and `grep -rn eval_bytecode tests/ tools/` was **empty** — no test, no tool, no caller, so the refusal could never fail. The **differential oracle this row depends on now exists**: `make verify-bytecode` (`tools/conformance/bytecode_probe` + `verify_bytecode_agreement.py`) runs one script through both paths and requires the same answer, with 28 cases that must agree and 7 still refused, each named; it was shown to fail (with `+` compiling to `OpSubtract`, 11 disagreement lines) before it was trusted. The compiler learned `var` (a binding of the *function* — `var a=1; { var b=2; } a+b` is 3, which a `let`-shaped slot got wrong), the ternary, `do`/`while`, `break` and `continue`: **28/28 agree** where 6 were checked before, `make test` **395 suites**. Making the VM *the engine* is still open and is much larger — it has no closures, `this`, `arguments`, default values or iterator protocol, which is why `require_simple_function` refuses so much (try/catch and try/finally are compiled since the `OpTry`/`OpEndTry`/`OpThrow` landing — suite 558 is the oracle). | L |
| 8 | **Language tier 1** — `ArrayBuffer` + typed arrays + `DataView` (unblocks everything), BigInt. (**`ArrayBuffer` and all nine typed arrays landed in Phase 106** — `Int8Array` … `Float64Array`, `Uint8Array`'s 258 is 2 and `Uint8ClampedArray`'s 300 is 255, one object per buffer so two views of it are `===`, `subarray` shares its bytes and `slice` copies them, `@@toStringTag` names the kind, and a subclass of one is one. `DataView` and the iterating half of `%TypedArray%.prototype` landed in Phase 126 (`map`/`filter`/`sort`/`reduce`/`at`/`with`, a numeric default sort, and one script object per buffer whether it is reached by `new ArrayBuffer` or by `view.buffer`). **ES2024 `ArrayBuffer` transfer, detachment, and resizing landed in Phase 157 (finding 162):** `transfer()`, `transferToFixedLength()`, `detached`, `{ maxByteLength }`, `resizable`, `maxByteLength`, `resize()`, prototype accessors, and length-tracking / out-of-bounds views (+287 test262 passes, 0 lost). What is left of this row: `SharedArrayBuffer`, and **BigInt** — and, with it, `DataView`'s `BigInt64`/`BigUint64` and `Symbol.species`. The four interfaces that were blocked on it — `fetch()` bodies, WebSocket binary frames, `ImageData`, and `TextDecoder`/`TextEncoder` — are now all implemented: `TextDecoder`/`TextEncoder` in Phase 127, `ImageData` in Phase 139, Fetch/XHR binary body exposure in Phase 150 (finding 155), and **WebSocket binary frames in Phase 161 (finding 166)**. Array-hole semantics landed in Phase 81: `delete a[1]`, `new Array(3)`, a grown `length` and an elision in a literal all make holes, and every built-in treats an index as an own property or a hole. Iterative heap-stack RegExp bytecode VM landed in Phase 37; complete RegExp flags `d`/`u`/`v`, ES2025 modifiers `(?ims-ims:...)`, duplicate named capturing groups, `RegExp.escape()`, and `Symbol.{match,matchAll,replace,search,split,species}` landed in Phase 55.) | M |
| 9 | **Language tier 2** — Proxy, generators/async generators at the top level, ES modules + import maps + dynamic `import()`. Async-generator delegation and return resumption landed in Phase 77; other generator and job-order gaps remain. | M |
| 10 | **Unicode / `Intl`** — ICU-grade data (the IDNA approach, generalized): `DateTimeFormat`/`NumberFormat`/`Segmenter`/`Intl.Collator` and locale-specific collation tailorings. (Unicode 17.0 RegExp property escapes — General_Category, Binary Properties, Script, Script_Extensions, Properties of Strings — and Unicode/legacy RegExp case folding landed in Phase 55; Unicode 17.0 `String.prototype.normalize()`, full + locale-sensitive `tr`/`az`/`lt`/`el` case mapping, CLDR 48 / UCA 17.0 root `localeCompare()` with ECMA-402 validation landed in Phase 60, taking `make diff-strings` to **50,580 / 50,580 = 0 diffs**.) | L |
| 11 | **Automatic GC + leak audit** — **automatic safe-point scheduling landed (Phase 145, finding 150):** per-agent threshold (`8192` cells min, geometric growth `max(min, alive)`), keeping 3,000,000-object churn flat at 18.0 MiB RSS without `gc()`. Oracles: `make verify-gc-stress` (Phase 103, finding 109) and `make gc-oracle` (three `gc_oracle_*` suites). The leak audit closed in Phase 522 (finding 522): native captures counted, generators' threads reclaimed, promise reactions rooted through the registry, and the unhandled-rejection report task — the last pin, which kept a dead interpreter's rejected promises marked for the life of the process — now holds the promise weakly. Still open: event-loop turn safe points, and incremental/generational sizing. | M–L |

## Wave 3 — Real pages (layout & CSS)

| # | Phase | Size |
| :--- | :--- | :--- |
| 12 | **Two known-wrong layout bugs** — block-in-inline is split correctly (Phase 36); sized floats are placed by a band-edge sweep, landing on the exact bottom edge of the float in the way (10,000 sized floats in seconds; nothing escapes the box). **Done.** | M |
| 12a | **Sized-float performance** — index nonempty bands for placement without re-sorting every prior band per float; preserve the already-correct exact-edge placement (Phase 48). **Done**; bands spanning many distinct intervals still require updating those intervals. | S |
| 13 | **Flexbox/Grid** — **parsing done; layout implemented and measured since Phase 122.** `layout_flex` (`src/layout/LayoutBox.cpp:459`) and `layout_grid` (`:707`–`928`) are in the box tree, not only the parser: `flex-direction`, `flex-wrap`, `flex-grow`, line breaking and shrink-to-fit; grid track sizing. But all **87** vendored WPT files (27 `css-flexbox`, 60 `css-grid`) are under **`parsing/`** — they check that a declaration computes and serialises, not where a box lands — and no WPT layout suite is vendored. The pixel oracle is what measures layout here: `make render-conformance` passes **24 flex/grid reftests** today. See *Known gaps* 7 and row 38. | M–L |
| 14 | **Selectors level 4** — `:has()`, `:focus-visible`, `@container`, CSS nesting, `::part`. (`:is()`, `:where()`, `:not()` selector lists, combinators `>`/`+`/`~`, `@layer`, and `@supports` landed in Phase 37.) | M–L |
| 15 | **Container queries** — `@container` evaluation inside the cascade. (Media Queries Level 4 range syntax and boolean operators landed in Phase 37.) | S–M |
| 16 | **CSS Color 4/5** — `oklch`/`lab`, `color-mix()`, relative-colour syntax. **Done (Phase 50)**: unified `CssColor` engine covering all 15 CSS Color 4 spaces (`srgb`, `srgb-linear`, `display-p3`, `display-p3-linear`, `a98-rgb`, `prophoto-rgb`, `rec2020`, `xyz-d50`, `xyz-d65`, `lab`, `lch`, `oklab`, `oklch`, `hsl`, `hwb`), exact §17 matrices & Bradford D65↔D50 adaptation, §13.2 OKLCH chroma-reduction gamut mapping, `color-mix()` (1..N args, all hue modifiers, missing-component carry-forward), relative color syntax (`from ...`), `light-dark()` + `color-scheme` inheritance, and CSS Values 4 math (`calc`/`min`/`max`/`clamp`/trig/constants) wired through `StyleResolver`, `DomStyleBindings`, and `SvgRenderer` (`make verify-color`, `make fuzz-color`, 4,860/4,860 upstream WPT `color-computed-*.html`). Open: wide-gamut (>8-bit sRGB) raster buffer, `@color-profile`. (**`contrast-color()` (CSS Color 5 §8) is implemented since Phase 497** — resolves at parse time, WCAG 2.1 relative luminance, ties return white; see `docs/phases/497-contrast-color.md`.) | M |
| 17 | **Table completeness** — `border-collapse` widest-wins (the wider border of a shared edge wins, its colour included; at equal width the style rank decides — `hidden` > `double` > `solid` > `dashed` > `dotted` > `ridge` > `outset` > `groove` > `inset` > `none` — and the winner's width, colour and style are propagated to both cells; border-origin precedence, `hidden` over a wider border, and row/column border candidates remain unmodelled), `table-layout: fixed` (the first row decides; later rows cannot resize a column), `caption-side`, `empty-cells` (inherited, separate borders only). **Done** (style rank: Phase 543; collapsed-border pixel oracle: Phase 498). | S–M |
| 18 | **Multicol + fragmentation** — columns, `break-inside`. | M–L |
| 19 | **Scrolling & positioning corners** — `overflow: auto` actually scrolls, `position: sticky` robustness. | M |
| 20 | **Cascade arithmetic** — percentage `font-size` (against the parent's computed value) and `line-height` as a real property (`normal`, bare number, percentage of own font size, absolute length) across style, inheritance and inline layout. **Done** (percentage `border-radius` deliberately deferred: `ComputedStyle` carries a single scalar radius end to end, so a percentage radius — and two-axis elliptical radii — cannot be expressed without a bigger change; no pixel oracle measures them today). | S |

## Wave 4 — The network is real

| # | Phase | Size |
| :--- | :--- | :--- |
| 21 | **HTTP/1.1 complete** — redirects, `Set-Cookie` → jar, chunked, `gzip`/`deflate`/Brotli (`br`), cross-origin redirect `Authorization` stripping, RFC 9111 HTTP cache (`Cache-Control`/`ETag`/`304`/`Vary`), HTTP/1.1 + TLS `keep-alive` socket pooling, HTTP authentication (`401`/`407`, Basic + Digest), and `HTTP_PROXY`/`HTTPS_PROXY`/`ALL_PROXY`/`NO_PROXY` routing **done (Phases 36, 73, 85, 113, 115, 162, 184, 434, 492)**. Open: interactive auth prompts and TLS directly to an `https://` proxy. | M |
| 22 | **HTTPS** — **Done.** `src/net/ResourceLoader.cpp` loads OpenSSL at run time with `dlopen`/`dlsym`, so nothing links `-lssl` and the engine builds without it; then `SSL_CTX_set_default_verify_paths` (system CA store), `SSL_CTX_set_verify(ctx, SSL_VERIFY_PEER)`, `SSL_set1_host` (RFC 6125 hostname check) and `SSL_get_verify_result`, so a certificate that does not verify closes the connection. Port 443 by scheme. Phase 89 adds IP SAN identity verification and eight local trusted/untrusted DNS/IP fixtures (`make security-https`); Phase 85 already tested TLS keep-alive success. Phase 100 adds chains, dates, IPv6 and SNI fixtures (twenty cases, Python-cross-checked). Open: OCSP/CRL revocation, pinning and TLS 1.3 resumption. | L–XL |
| 23 | **Fetch/XHR/WebSocket policy** — **Fetch & loader policy done (Phase 73):** same-origin + CORS `OPTIONS` preflight + `Access-Control-Max-Age` cache, `credentials` (`omit`/`same-origin`/`include`), `Access-Control-Expose-Headers`, and W3C mixed-content blocking (`https:` → non-loopback `http:`/`ws:`). **WebSocket TLS, policy, and framing done (Phase 90):** `wss://` OpenSSL TLS with CA/SNI/DNS+IP SAN verification, `WebSocketContext` (`Origin` + mixed-content blocking + relative URL resolution across pages/Workers/sandboxed iframes/`file:`), live accessors, synchronous `DOMException`/`TypeError` checks, CSPRNG masking, RFC 6455/3629 framing/UTF-8 checks, and `poll()`/exit join (`make security-websocket`). Upgrade cookies done (Phase 117): the `Cookie` header is the jar's answer for the URL (`ws` as `http`, `wss` as `https`) with the page URL as site-for-cookies, and `Set-Cookie` on the `101` is stored. **WebSocket binary frames done (Phase 161, finding 166):** `send(ArrayBuffer | TypedArray | DataView | Blob | File)` sends masked `0x02` frames with synchronous snapshotting and detached-buffer `TypeError`s, and incoming single/fragmented binary frames deliver `Blob` or `ArrayBuffer` per live `binaryType` across pages and Workers. **WebSocket `permessage-deflate` (RFC 7692) done (Phase 169, finding 174):** zero-dependency streaming `DeflateStream`/`InflateStream`, `Sec-WebSocket-Extensions` negotiation & `ws.extensions`, `client/server_no_context_takeover` & `max_window_bits` (8..15), `RSV1` compressed text/binary/fragmented frames, and `1009` >16 MiB bomb protection (`make security-websocket`, 50/50). **WebSocket HTTP CONNECT tunneling done (Phase 242, finding 246; extended in Phase 492, finding 492):** `wss://` uses `HTTPS_PROXY`/`https_proxy` or `ALL_PROXY`/`all_proxy`, plain `ws://` uses `HTTP_PROXY`/`http_proxy` or `ALL_PROXY`/`all_proxy` (ignoring `HTTPS_PROXY`), both honor host/domain/port `NO_PROXY`/`no_proxy` bypasses, and both `ws://` and `wss://` authenticate `407` Basic/Digest (`stale=true`, `nextnonce`) via `ResourceLoader::resolve_proxy_connect_407` before Upgrade/TLS (`make security-websocket`, 64/64); HTTP/HTTPS Fetch/XHR loads also route through `HTTP_PROXY`/`HTTPS_PROXY`/`ALL_PROXY`/`NO_PROXY` and answer `407` Digest/Basic (Phase 492). TLS directly to an `https://` proxy remains out of scope. **Fetch `Request` constructor & `fetch(Request, init)` done (Phase 173, finding 177):** WHATWG Fetch §5.4 `Request` across pages, Workers, and the VM with relative `<base href>`/document URL resolution, credential/method/option validation, `HeadersGuard::Request`/`RequestNoCors`, `BufferSource`/`Blob`/`URLSearchParams`/string bodies, `clone()`, `bodyUsed`, `text()`/`json()`/`arrayBuffer()`/`bytes()`/`blob()`, dependent `AbortSignal` linking, and real `.prototype` objects on `Request`/`Headers`/`Response` (`tools/conformance/verify_fetch_request.py`, 10/10 against Node.js v22.22.3). (**`FormData` bodies are serialized as `multipart/form-data` since Phase 488** — `fetch()`, `new Request()`, `new Response()` and `XMLHttpRequest.send(fd)`; see `docs/phases/488-formdata-bodies-are-multipart.md`.) Open: streaming `ReadableStream` bodies and TLS to the proxy. | M |
| 24 | **Encoding Standard complete** — all WHATWG encodings (`Shift_JIS`, `EUC-*`, …), `TextEncoder`/`TextDecoder`. **Decoding done (Phase 47)**: 40 encodings and 228 labels from `whatwg/encoding`, `<meta charset>` prescan, `document.characterSet`, XML `[81] EncName`, `@charset`, `data:` URLs, XHR and subresources (WPT 7,968/8,009 across 103 files, the XML suite 1,718/1,718). **Encoders done (Phase 110, finding 116):** every encoding encodes over the same `whatwg/encoding` tables and round-trips. **`TextDecoder`/`TextEncoder` done (Phases 127 and 163, finding 168):** both globals are exposed to script, with `{stream: true}` incremental decoding and `encodeInto()`. | M |
| 25 | **Frames/iframes with documents** — `iframe.contentDocument`, `srcdoc`/`sandbox`, XML/SVG-as-a-page (`litebird feed.xml` / `.xhtml` script execution). **Done (Phase 42)**: nested browsing contexts (`HTMLIFrameElement`, per-frame `JsInterpreter`/`Realm`/`WindowProxy`, `src`/`srcdoc`/`sandbox`, cross-origin `WindowProxy` access checks, `postMessage`, subdocument layout/rasterization, and `.xhtml` WPT execution; all 495 `frames` WPT failures resolved, raising WPT to 5,421/5,463 across 87 files). | M–L |
| 25a | **Cross-origin `Window`/`Location` reflection, child navigation and message ports** — `[[OwnPropertyKeys]]` (indices + table + `then`) for keys/descriptors, spread, rest, `for…in`, `JSON`; `Location` as a security exotic; define/delete/integrity/prototype refusal; permitted non-fragment child navigation; same-agent `MessageChannel`/`MessagePort`. **Done (Phases 56 & 61)**. Transfer lists, structured cloning, cross-agent ports and process isolation remain open. | M |
| 26 | **External scripts/stylesheets done (Phases 33 and 36)** — `<script src>` executes (a bounded number of fetches per page, HTTP 4xx/5xx error pages are not executed as JS, external `<script defer>` is queued), and `<link rel="stylesheet">` / `@import` cascade over the real network. **Module fetching remains open** — static `import`, dynamic `import()`, import maps (the ES-modules rows). | M |
| 27 | **Form submission** — GET/POST navigation, file upload, `multipart/form-data`, downloads. | M |

## Wave 5 — DOM everywhere

| # | Phase | Size |
| :--- | :--- | :--- |
| 28 | **Processing instructions done (Phase 76)** — `<?target data>` is a processing instruction wherever a comment goes: the tree builder builds it, `ProcessingInstruction` clones, and `createProcessingInstruction` exposes it. The tree-construction corpus is the WPT copy (1,973 cases); html5lib-tests stopped moving in June 2026, when the tree-construction tests moved to web-platform-tests. | M |
| 29 | ~~**`Attr` is a `Node`**; one qualified name in two namespaces; `NamedNodeMap`/`HTMLCollection` own-props~~ (Phase 51). | M |
| 30 | **Shadow DOM complete** — `slot` distribution and constructable stylesheets (`document.adoptedStyleSheets`) are wired; `::part`, event retargeting and shadow-tree edge cases remain open. | M–L |
| 31 | **Selection + `contenteditable` stack** — `Selection` API, ranges, caret, input events. The authoring gap nobody notices until they try to edit rich text. | L–XL |
| 32 | **SVG completeness + MathML** — gradients and viewBox transforms in render; text is done, `<tspan>` since Phase 82 and the position lists, chunk anchors, `<textPath>` and paint servers on glyphs since Phase 107 (`docs/phases/107-svg-text-positions-chunks-textpath-and-paint.md`), which leaves filters, `textLength`/`letter-spacing`, bidi and MathML beyond parse-only. | M |

## Wave 6 — What makes Chromium Chromium

| # | Phase | Size |
| :--- | :--- | :--- |
| 33 | **Security story** — mixed content (Phase 73) and iframe `sandbox` (Phase 42) are done; **still open:** CSP, `Referrer-Policy` (no `Referer` header is emitted yet; `document.referrer` answers `""`), `X-Content-Type-Options` — then **multi-process isolation / renderer sandbox** (Linux seccomp at minimum). | XL |
| 34 | **Accessibility** — a11y tree, ARIA reflection, focus order, roles; screen-reader smoke tests. Today, approximately zero. | L |
| 35 | **Performance engineering** — incremental layout/paint, parsed-stylesheet and image caches; a frozen benchmark set in CI. (RFC 9111 HTTP cache — `Cache-Control`/`ETag`/`304`/`Vary` — done since Phases 36/73/85.) | L |
| 36 | **Media** — `<video>/<audio>` demux + decode (adopt a libav-class stack), a/v sync, controls. Oracle: `make verify-media-webgl-codecs` (Phase 229, finding 233; 25 spec checks across `HTMLMediaElement`/MSE/Web Audio, WebCodecs, and WebGL 1/2 — **currently 25/25 since Phase 287**: `audio_video` 12/12, `webcodecs` 5/5, `webgl` 8/8). | XL |

## Wave 7 — Measurement & interop (the house style, extended)

| # | Phase | Size |
| :--- | :--- | :--- |
| 37 | **WPT everywhere** — extend the vendored runner beyond `dom/nodes`+`domparsing` to `html/`, `url/`, `fetch/`, `encoding/`, `css-*`, same "listed failures" protocol. **`encoding/` landed in Phase 47** (16 files, 2,543 subtests). | M |
| 38 | **Render conformance** — reftest / screenshot-diff harness against a reference engine. A home-grown pixel oracle measures 109 pages in two corpora (Phases 120, 122, 134, 151, 152, 170, 180, 193, 211, 218, 229, 238, 264, 275, 376, 423 and 498; 67/68 in the original corpus with 1 known failure — AVIF); Chromium checks all 41 body-origin reference pages and the scroll fixture. A two-binary comparison of that corpus is recorded in Phase 170, and Phase 207 adds `make diff-render` for arbitrary two-build screenshot diffs, but full-corpus reference-engine comparison, vendored WPT reftests, glyph shape and a general screenshot diff against a reference engine are still missing. | L |
| 39 | **Interop dashboard + CI benches** — extend `bench-css`: JS, layout, memory, network fixtures. | M |
| 40 | **Fuzzing expansion** — layout/render fuzzers (parser/XML ones exist) + a mock-server network fuzzer. | M |

## Deliberate non-goals

Service Workers, WebRTC, WebAssembly, WebGPU, DRM/EME, sync/accounts — each is
a project of its own, not a phase. If one ever becomes a goal, it gets its own
wave and its own rows in `AGENTS.md`.

## Rough order of attack

Waves 1, 2 and 4 make a real page *look* and *work* right; waves 3 and 5 make it
*complete*; 6 and 7 make it *trustworthy and honest about speed*. Dependencies
run mostly downward: shaping before text rendering, TLS before HTTPS fetch
policy, the VM before JS performance work, the network before external scripts
and modules, frames before their WPT rows go green. Within a wave, pick freely —
the rows differ in size, not in merit.

Sources of truth: `ARCHITECTURE.md` → *Known gaps*, Phase 27 §12, Phase 28 §10,
Phase 23 §10; `AGENTS.md` → *Open tasks*; `AUDIT.md`.
