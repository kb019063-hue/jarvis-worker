# Finding 1655 — a `counters()` naming no counter gave no text

**Phase 1655.** `eval_counters_function` in `src/css/StyleResolver.cpp`
answered the empty string when the counter it named was not in scope,
where `eval_counter_function` answered the value `0` — CSS Lists 3's
nonexistent-counter value. The asymmetry was invisible for `counter()`,
which always produced text, and fatal for `counters()` on its own: the
generated box's evaluated content was empty, `generated_box` built no
text node for it, and a block-level box with no text forms no line box —
the host stood 0px high and the used-size reader, which reads the text
the layout kept (Phase 1249), had nothing to read and answered
`auto`/`auto` against Chromium 158's `300px`/`12px`.

The tell that Chromium 158 does not evaluate the absent `counters()` to
the empty string is a width, not a height: an inline-block (or flex-item)
generated box of `content: counters(nope, ".")` answers `9.64062px` used
width at `font: 16px/12px monospace` — one glyph, to the digit the same
as its `counter(nope)` and its literal `"0"`, where `content: ""`
measures 0px. So the browser lays out the text `0`, styled as asked
(`upper-roman` measures the same glyph), and the block form's line is
that text's line. Phase 1655 evaluates `counters()` over an empty scope
to that value, against the layout's counters in push order, and keeps
even an empty evaluated text for the reader so the lists that genuinely
evaluate to nothing (`no-open-quote`, a `none` style) answer `0px`
instead of `auto`.

One boundary the probes drew: with **no** counter context at all (style
resolution computing a pseudo-element's `content`), both functions still
evaluate to nothing, as suite 364 has always asserted. The layout is the
counter-aware evaluation; resolution has no scope to look in, and its
`content` is never what paints.
