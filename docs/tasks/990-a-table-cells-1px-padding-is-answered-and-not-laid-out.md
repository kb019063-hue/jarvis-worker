# A table cell's 1px padding is answered by `getComputedStyle` and not laid out

**Still open:** `<td>host</td>` with `font: 16px/20px monospace` is `20px`
high and `38.53px` wide in the engine, and `22px` and `40.53px` in Chromium
158.0.8127.0, while `getComputedStyle(td).paddingTop` is `1px` in both. The
reader's user-agent sheet (`src/js/DomStyleBindings.cpp`) has
`td, th { padding: 1px }` and the layout's
(`src/css/StyleResolver.cpp`, `default_user_agent_stylesheet`) has
`td, th { display: table-cell }` and nothing else, so the cell is laid out
without the padding it answers. Measured on 10 December 2026 on
`86fbc10e3`.

The table-cell rows of the suite of Phase 990 give their cells a padding
and a border of their own, so that this does not stand between them and
Chromium.

## Files

`src/css/StyleResolver.cpp` (`default_user_agent_stylesheet`),
`src/js/DomStyleBindings.cpp` (the reader's user-agent sheet),
`tests/suites/`

## Described in

`docs/phases/990-a-block-level-generated-box-is-in-the-elements-flow.md`, §4

## Note

Found while the table-cell rows of the suite of Phase 990 were measured
against Chromium, on 10 December 2026. Start from the two user-agent
sheets: which of them the layout's cells are built from, and which the
reader answers from.
