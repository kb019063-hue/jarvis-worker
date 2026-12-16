# Phase 1059 — a layered `background` and a `border-image` read back

Row 106's two defects, both on the read-back of a shorthand that its longhands
already carried: a layered `background` echoed the text it was stored with
(relative urls and all), and a `border-image` was not read back at all. Both
references compose these shorthands from their longhands; this phase does the
same. The original measurements use jsdom 31.0.0 and Chromium 158.0.0 on a page
whose base is `http://example.test/dir/`.

## What was wrong, and what the references answer

| written | this engine, before | jsdom 31.0.0 | Chromium 158.0 |
| :--- | :--- | :--- | :--- |
| `background: url(x.png),url(y.png) red; background-color: blue`, computed `background` | `url(x.png),url(y.png) red` | `url("…/x.png"), url("…/y.png") rgb(0, 0, 255)` | `url("…/x.png") repeat scroll 0% 0% / auto padding-box border-box, rgb(0, 0, 255) url("…/y.png") repeat scroll 0% 0% / auto padding-box border-box` |
| the same, computed `background-image` | `""` | `url("…/x.png"), url("…/y.png")` | the same |
| the same on a `style` attribute, declared `background` | `""` | `url("x.png"), url("y.png") blue` | the same |
| `border-image: url(img.png) 30 round`, declared | `""` | `url("img.png") 30 round` | `url("img.png") 30 / 1 / 0 round` |
| the same, computed | `url("…/img.png") 30 round` | `url("…/img.png") 30 round` | `url("…/img.png") 30 / 1 / 0 round` |
| `border-image: url(img.png) 30`, declared and computed | `""` / `url("…/img.png") 30` | `url("img.png") 30` / `url("…/img.png") 30` | `url("img.png") 30 / 1 / 0 stretch` / the same |
| `border-image-source/-slice/-repeat` set one at a time, computed `border-image` | `""` | `url("…/img.png") 30 round` | `url("…/img.png") 30 / 1 / 0 round` |
| `border-image: url(img.png) 30 fill / 2px / 3px round space`, declared and computed | `""` / `url("…/img.png") 30 fill / 2px / 3px round space` | `url("img.png") 30 fill / 2px / 3px round space` / the computed with absolute url | the same as jsdom |
| `border-image: none` | `none` (already) | `none` | `none` |
| `border-image: url(img.png) 100%`, declared | `""` | `url("x.png")` | `url("x.png")` |
| `border-image-width`, `border-image-outset` of a box that set only three of the five longhands | `""`, `""` | `1`, `0` | `1`, `0` |

The two references split on one thing: where Chromium 158.0 fills the reset
parts into the full form (`url("img.png") 30 / 1 / 0 round`), jsdom 31.0.0
writes the shorter `url("img.png") 30 round`. The full form is what reads back
in full — the row's demand — and it is what both write when every part is
written (`url("img.png") 30 fill / 2px / 3px round space`, word for word).

## What changed

`src/js/DomStyleBindings.cpp`:

- **The layered `background` grammar** (`expand_inline_shorthand`): the value
  splits on its top-level commas into one layer per comma and each layer is
  parsed as the one-layer grammar always did; the longhands hold one comma
  slot per layer. `<bg-color>` is the final layer's alone — in an earlier
  layer it is a parse error and the declaration is dropped, as both
  references drop it. The same expansion answers the longhand reads of a
  stored shorthand (`expanded_longhand` runs it), so `background-image` of a
  layered declaration computes to the absolute urls of both references.
- **The `border-image` grammar** (`parse_border_image`): `<source> || <slice>
  [ / <width> [ / <outset> ] ]? || <repeat>` (CSS Backgrounds 3 §6), each
  part checked against its own longhand's grammar, the source and the repeat
  taken out wherever they are written. It replaces an expander that took only
  `none`, which is why every other shorthand was dropped at the `style`
  attribute and the CSSOM setter alike.
- **The two read-backs** (`serialize_inline`, `computed_value`): a `border-image`
  is composed from its five longhands — the source alone when every other part
  sits at its reset value (both references read `border-image: url(x.png) 100%`
  as `url("x.png")`), the full form when one is written, `none` on the computed
  side when the source is `none`, and the declared shorthand `''` when the
  longhands were set one at a time (both references leave it so, as they leave
  `columns`). A layered `background` composes one layer at a time in the order
  the one-layer form has used since Phase 934 (Chromium 158.0's order), the
  colour the final layer's, and a longhand list shorter than the image's
  repeats to the layer count (CSS Backgrounds 3 §2.1).
- **The five `border-image` initials** (`initial_value`): `none`, `100%`, `1`,
  `0`, `stretch`. They were the only gap in the table — `borderImageWidth` of
  a box with no `border-image` answered `""` where both references answer `1`,
  and the composition above needs the same values the row's targets quote
  (`… 30 / 1 / 0 round`).

## Verification

`tests/suites/1059-a-layered-background-and-a-border-image-read-back.cpp`
holds the strings above: the ones both references agree on word for word, and
Chromium 158.0's where they split (jsdom's shorter forms named beside them,
the pattern suite 934 set). The follow-up assertions also cover rejected
invalid border-image values preserving prior declarations, a trailing empty
background layer, `all: unset` inline and in a rule, and border reset
serialization. Suite 934's `#layer` pin — the
stored-text fallback — moved to the composed form and its comment says why;
its other pins did not move. On the reconstructed candidate merged with
`origin/main` at `a8b486b07`, `make test` passed all 1,011 engine suites and
114 cross-origin checks. That candidate also passed `make conformance`
(1,973/1,973), `make dom-conformance` (678/678), `make url-conformance`
(1,188/1,188), `make xml-conformance` (1,718/1,718), `make diff-trees`
(6,000/6,000), `make diff-computed`, `make diff-style-api`, `make diff-values`,
and `make reference-diff` (308 boxes, 35 pages, no disagreements).
`make diff-xml` reported 3,958/4,000 agreement, with 13 Expat/libxml2 reference
disagreements and 29 out-of-grammar cases refused. The JS corpus was
1,154/1,158 (four listed failures), and WPT was 9,570/9,824 (254 failures listed
by the existing triage reasons). `make fuzz` could not run because its required
`build-asan/litebird` was absent; repository rules prohibit building ASan in
this sandbox.

The browser comparisons below are from that pre-latest-main candidate. After
Lander returned the PR for a code conflict caused by #1100, the branch was
merged with `origin/main` at `e259f78ae`; the focused suite and `make test` then
passed on the merged tree (1,032 engine suites and 114 cross-origin checks).

Chromium 158 watch pages on the pre-latest-main candidate reported no losses:

| page | lines | main differs | candidate differs | mended | LOST |
| :--- | ---: | ---: | ---: | ---: | ---: |
| `bim` | 42,083 | 28,356 | 16,844 | 11,512 | 0 |
| `bgc` | 10,369 | 7,413 | 5,824 | 1,589 | 0 |
| `wide` | 7,800 | 2,083 | 1,521 | 562 | 0 |
| `fsh2` | 57,873 | 6,988 | 6,854 | 134 | 0 |

`make diff-computed`, `make diff-style-api`, and `make diff-values` each report
zero disagreements, unanswered values, and refusals; `make reference-diff` grades
308 boxes across 35 pages with zero disagreements. `python3 tools/ci/check_suites.py`,
`python3 tools/ci/check_docs.py --base origin/main`, and `git diff --check` pass.

## What is still open

- A layered shorthand whose layers are gradients, or whose positions are the
  keyword form, takes the fallback read-back — the same normalization gap the
  one-layer form has ("gradients and keyword positions need their own
  normalization", the composer's own note), the family of
  [task 910](../tasks/910-a-background-read-after-a-later-colour-shows-the-colour-alone.md).
- A remaining known issue is that an invalid layered declaration kept by the
  cascade (`background: red, url(x.png)`) can still echo its text as computed
  `background` where both references return the untouched value. That is a
  separate task: [task 1059](../tasks/1059-an-invalid-background-declaration-is-echoed.md).

## Ownership handoff

The three background CSSOM read-back cases returned by Lander in comment
7760632374 (hidden synthesized declared positions, clipping computed longhands
to a shorter image list, and preserving a longer image list in declared
`background`/`cssText`) are owned by #1000, as Grebe confirmed in comment
7761768557. Their temporary implementation and regression cases were removed
from this branch. The Chromium results above describe that temporary candidate,
not the current head. This PR retains its separate relative-URL and
`border-image` work.

## Integration with #1000

After #1000 landed (`123eaad`, with `main` at `7050c4c`), this branch merged
that `main` and resolved the two CSSOM conflicts in favor of #1000's general
background read-back implementation, retaining #1059's independent
`border-image` grammar and tests. The inherited-background probe was removed
from this suite because it belongs to #1000's ground.

I ran Smew's 15-case three-engine probe from #1147 against the merged tree.
Fourteen cases matched Chromium 158 on every reading, including all five
`border-image` cases and the layered URL, color, and longhand cases. The only
remaining difference is `b3-kw`: two computed `background` readings place the
`10px 20px` position on the second layer instead of the first. This is a
background-composition issue outside the retained `border-image` work; it is
being reported on #1000 rather than reimplemented here.
`make test` passes all 1,050 engine suites and 114 cross-origin checks on this
merged tree; suite and documentation shape checks pass.
