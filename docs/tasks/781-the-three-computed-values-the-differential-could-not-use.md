# The three properties the selector differential could not use

**The three properties the selector differential could not use are fixed, since Phase 781** ([`docs/phases/781-three-computed-values-the-differential-can-ask.md`](docs/phases/781-three-computed-values-the-differential-can-ask.md), [finding 781](docs/findings/781-a-pool-nobody-drew-from-is-a-decoration.md)): finding 751 measured thirteen candidate markers over 400 generated pages and had to drop three, because this engine does not read them back the way jsdom and Blink do — `outline-width` on 64 selectors of 400, `scroll-margin-top` on 40, `inset-block-start` on 22. Those are not instrument problems. On every one of those selectors the two references agreed with each other and the engine did not, which is the class of defect the differential exists to find, and it found it without being asked to.

The three, as the source stood and as it answers now:

```
                                    before     jsdom 31 / Chromium 158    now
outline-width: 7px, no style        "0px"      7px / 7px                  "7px"
inset-block-start: 7px              ""         7px / 7px                  "7px"
scroll-margin-top: 7px              ""         7px / 7px                  "7px"
scroll-margin: 1px 2px 3px 4px      whole,     1/2/3/4 / 1/2/3/4        "1px", "2px", "3px", "4px"
                                    no longhands
```

* **`outline-width`** was zeroed whenever `outline-style` was `none`, which is CSS UI 4 §2.1's computed-value line and not what ships. Both references keep the declared length — `7px` here, and `0px` for `border-top-width: 7px`, which is the rule that does apply to a border. The engine now follows the references; `tests/dom-conformance/README.md` no longer lists the property as a place jsdom leaves the standard, because it does not.
* **The logical insets** (`inset-block-start/end`, `inset-inline-start/end` and the `inset-block`/`inset-inline` shorthands) were stored nowhere, so `getComputedStyle` answered `""`. They now read back as declared — a percentage stays a percentage, `auto` stays `auto`, a negative stays negative, the shorthands expand into their pairs and read back collapsed — which is exactly what both references answer for the one writing mode this engine has.
* **`scroll-margin-*` and `scroll-padding-*`** were consumed and dropped, the shorthands stored whole with their longhands unknown. They now carry their own initial values (`0px` for a margin, `auto` for a padding), expand from the shorthand, may be negative or not as CSS Scroll Snap 1 §4–5 says, and read back through `el.style` as both references do.

Each fix is proved twice: a unit suite (`tests/suites/781-three-values-the-differential-could-not-ask.cpp`) that asserts every value above, taken from jsdom 31.0.0 and Chromium 158.0.0 through the differential's own probes; and the selector differential, run whole over the same 400 cases, where the three properties are back in `MARKER_POOL` and agree with both references on every element — `5542 questions, 18992 answers: 5542 agree, 0 disagree`, 18/18 controls, and 16 pooled properties each drawn 191 to 203 times.

The instrument needed one repair to make that possible, and it is the finding: a case draws at most twelve markers and the pool was indexed in order, so every property past the twelfth could never be drawn at all. `word-spacing` had been in the pool since Phase 751 and had never been asked. Which property marks which selector is now rotated by the case number — with no number drawn from the generator's stream, so the trees, the selectors and the pairs are the ones the seed has always made — and the run counts the draws per property and refuses if one is left out.

## Files

`src/js/DomStyleBindings.cpp` (the three property sets, the initial values, four shorthand tables, `may_be_negative`, and the one `-width` rule that is now about borders and column rules), `tests/suites/781-three-values-the-differential-could-not-ask.cpp`, `tests/test_suite.cpp` (one assertion in `computed_style_answers_for_every_property`), `tests/dom-conformance/README.md` (the row about jsdom and the standard), `tools/selectors/gen_cases.py` (`MARKER_POOL` and the rotation), `tools/selectors/diff_selectors.py` (the marks census)

## Described in

CSS UI 4 §2.1 (`outline-width`, and the computed-value line the references do not keep); CSS Logical 1 §4 (`inset-*`); CSS Scroll Snap 1 §4–5 (`scroll-margin`, `scroll-padding`); `tests/suites/781-three-values-the-differential-could-not-ask.cpp`

## Note

**A pool nobody draws from is a decoration.** The defect the properties were excluded for was not the only thing wrong in the lane: the corpus could not have caught a regression in `word-spacing` either, and would not have said so. The census is a line of output and a refusal, and it is worth more than the three properties it was written for.

**Two more of the same kind were measured and left open**, each with a row of its own: the references also map a logical inset onto the physical computed value (`inset-block-start: 7px` reads `top: 7px` in both) and this engine leaves `top` at `auto`; and `column-rule-width: 7px` with no `column-rule-style` reads `0px` here where both references read `7px` — the same "a width that is not drawn" rule, narrowed but not removed.
