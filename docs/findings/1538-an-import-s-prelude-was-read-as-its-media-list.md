# An `@import`'s prelude was read as its media list

**Finding 1538.** An `@import` with a `layer` or a `supports(...)` loaded its sheet and then
dropped it: the cascade read the whole tail after the URL as one media query, so
`layer(base) supports(display:grid) screen` was a media list that matches nothing, and the
imported rules never reached `getComputedStyle` or the layout.

The reason is in two readers of the same text, which both took everything between the URL
and the `;` as the media list:

- `src/css/DocumentStyles.cpp`, the collector that builds the sheet the layout and the
  painting read: `media_matches_or_needs_wrapper` was given the raw tail.
- `src/js/DomStyleBindings.cpp`, `parse_import_prelude`, which builds the `CSSImportRule` the
  object model and `getComputedStyle` walk: the rule's `import_media` held the raw tail, and
  the walk matched it against the viewport.

CSS Cascading 5 §4.1 gives the prelude a fixed order: the URL, then `layer` or `layer(name)`,
then `supports(...)`, then the media list. A `layer` after a `supports(...)` is media, and
Chromium reads it so: `supports(display:grid) layer(base.sub)` applies nothing.

Measured in Chromium 158 and on the engine after the fix (`.scratch-next/import-layer/`, not
committed). Before the fix, the same pages showed the imports as the media list: the
`layer(base) supports(display:grid) screen` paragraph was black, the `supports(display:flex)`
paragraph was black, and `layer` alone was the media `layer`, so the import did not apply.

| import | Chromium 158 | engine after |
| :--- | :--- | :--- |
| `layer(base)` alone | `p` red | `p` red |
| `layer` (bare), then `layer` again, the later one wins | `span` orange | `span` orange |
| `supports(not (display:flex))` | does not apply | does not apply |
| `supports(display:flex)`, unlayered | applies | applies |
| `supports(font-tech(color-COLRv1))` | applies | applies |
| `layer print` | does not apply | does not apply |
| `supports(display:grid) layer(base.sub)`: a `layer` after the `supports` is media | does not apply, `mediaText` `layer(base.sub)` | does not apply, `mediaText` `not all` |

A failed `supports()` is not a missing sheet in Chromium: the import is loaded and answers the
`styleSheet` it loaded, and the cascade keeps none of its rules. The object model does the same
here. The collector loads nothing for an import whose condition does not hold, which changes no
rule the cascade reads.

Chromium's `CSSImportRule` answers `layerName` (`null` with no layer, `""` for the bare
keyword), `supportsText` (`null` with no `supports`, the condition as written) and `cssText`
with the layer and the support written back in that order.
