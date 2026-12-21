# Comment token boundaries still differ outside concrete margin separators

**Found while measuring Phase 1315** ([phase](../phases/1315-margin-comments.md),
[finding](../findings/1315-margin-comments.md)). The committed browser fixture
`tests/computed/1315-comment-separated-margin.{html,js}` retains these cases.
On base `85b18812ebc906656fc9416cace8c8a724025f41` and after the bounded concrete-margin
fix, jsdom 31.0.0 and Chromium 158.0.0 agree on the expected answers below.

**Still open:** tokenize comments without joining adjacent tokens or manufacturing whitespace
where a grammar needs an actual whitespace token. This needs source to survive the sheet,
declaration and value scanners consistently, rather than a global remove-or-space substitution:

| Input | Reference answer | Remaining engine behavior |
| --- | --- | --- |
| `margin: calc(1px/**/+/**/2px) 4px` in a closed rule | Invalid | Rule scanner manufactures whitespace and accepts it |
| `margin: calc(1px /*a*/+ /*b*/2px)/**/4px` | `calc(3px) 4px` | Rejected by cssText/attribute/script; rule path accepts it |
| `margin: 1p\78/**/2px` in a closed rule | `1px 2px` | One inserted space terminates the hex escape, then decoding joins the next component; `1p\78/**/23px` has the same issue |
| `style.margin = '/*a*/calc(1px + 2px'` | `calc(3px)` | Script EOF recovery rejects it (cssText/attribute accept it) |
| `padding: 1px/**/2px`, `border-width: 1px/**/2px` | Accept two values | cssText/attribute/setProperty reject them; rule scanner accepts them |
| `color: r/**/ed`, `width: 1/**/px` | Invalid | cssText/attribute join tokens and accept the result |
| `--x: 1px/**/2px` | Preserve `1px/**/2px` | cssText/attribute join the dimensions; rule replaces the comment with a space |

A pending `margin:var(--m)/**/2px` also differs in five doors: it needs both correct
comment token-stream serialization and covered-longhand enumeration. The enumeration half is
already in [the duplicate-order task](1256-duplicate-declarations-keep-their-first-index.md);
do not claim it twice. It is deliberately untouched by Phase 1315.

These are **27 remaining snapshots** in the 204-snapshot fixture, not new allowed debt in a
ledger. No difference was lost by Phase 1315; it fixes only top-level concrete margin comment
separators and the mixed-CSS-wide-keyword acceptance that those new components exposed.

## Files

`src/js/DomStyleBindings.cpp` (sheet scanner, `parse_declarations`, value normalization),
`include/litebird/css/CssText.hpp`, `src/css/CssParser.cpp`,
`tests/computed/1315-comment-separated-margin.html`, `tests/computed/1315-comment-separated-margin.js`

## Described in

CSS Syntax 3 tokenization and consume-declaration rules; CSS Values math operator whitespace;
CSS Variables token-stream serialization; [Phase 1315](../phases/1315-margin-comments.md).

## Note

Use the fixture through `tools/watch/try.sh` and compare_with_jsdom before changing a shared
comment helper. Keep quoted/escaped delimiters and unquoted URL-token content separate from
real comments. A global replacement with spaces would regress the currently invalid
`calc(1px/**/+/**/2px)` inline/script cases; the fixture makes that visible.
