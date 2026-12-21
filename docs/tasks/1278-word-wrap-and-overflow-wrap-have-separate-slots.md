# `word-wrap` and `overflow-wrap` occupy separate declaration slots

**Found in Phase 1278** ([phase](../phases/1278-duplicate-declarations-follow-the-winning-order.md),
[finding](../findings/1278-a-parse-replaced-the-value-but-not-its-place.md)) while probing duplicate
parse order. Both jsdom 31.0.0 and Chromium 158.0.0 canonicalize `word-wrap` to `overflow-wrap`.
On main `b4492495ee7f87ec875dd8d818dc7a41ac3963f4`, this engine keeps both names and both values:

```javascript
var style = document.createElement('div').style;
style.cssText = 'overflow-wrap:normal; color:red; word-wrap:break-word; height:20px;';
console.log(Array.from(style).join(',') + ' / ' + style.cssText);
```

Both references: `color,overflow-wrap,height / color: red; overflow-wrap: break-word; height: 20px;`.
Engine: `overflow-wrap,color,word-wrap,height / overflow-wrap: normal; color: red; word-wrap: break-word; height: 20px;`.
The same difference occurs through `setAttribute('style', text)` and a style rule's declaration block.
Phase 1278 changes completed parse ordering, not property-name aliasing, so this remains open.

**Resolved in Phase 1296** ([phase](../phases/1296-word-wrap.md),
[finding](../findings/1296-word-wrap.md)): `word-wrap` now maps to `overflow-wrap` in the existing
CSSOM property-name canonicalizer. Both names use one stored declaration, the same value grammar,
priority and script-property access. Parsed duplicates occupy their winning position; direct
script replacements keep their slot. Removal through either name returns the same value and
removes the same entry. Computed and inherited reads through either spelling agree.

The committed 77-snapshot fixture covers twelve inputs at three parse doors, script writes and
removals, rule mutation/reparse, custom/prefixed controls and computed/inherited reads. Chromium
158.0.0 and jsdom 31.0.0 agree on all 77; the base has 73 differences and Phase 1296 has none.
The dedicated suite fails on the base implementation and passes with the alias entry.

**Still open:** nothing in this alias task. Phase 1278's separate priority-list-order and
pending-shorthand-index questions remain in their original task; they are not aliasing changes.

## Files

`src/js/DomStyleBindings.cpp` (property-name canonicalization and legacy aliases),
`tests/computed/1278-declaration-order.js` (the `alias` question)

## Described in

CSS Text (overflow wrapping and the legacy `word-wrap` alias), CSSOM (property-name mapping),
the three-implementation probe above.

## Note

The indexed order problem for duplicate *canonical* names is fixed separately. Mapping these two
names to one slot must not be implemented by changing every script replacement to append.
