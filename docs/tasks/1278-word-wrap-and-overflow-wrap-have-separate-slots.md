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

**Still open:** canonicalize the legacy alias to the same declaration slot as `overflow-wrap`,
covering parse and script-property doors without collapsing unrelated prefixed properties. Measure
`wordWrap`/`overflowWrap`, `getPropertyValue`, `setProperty`, `removeProperty`, index order and
priority, and computed-style behavior, before changing alias tables.

## Files

`src/js/DomStyleBindings.cpp` (property-name canonicalization and legacy aliases),
`tests/computed/1278-declaration-order.js` (the `alias` question)

## Described in

CSS Text (overflow wrapping and the legacy `word-wrap` alias), CSSOM (property-name mapping),
the three-implementation probe above.

## Note

The indexed order problem for duplicate *canonical* names is fixed separately. Mapping these two
names to one slot must not be implemented by changing every script replacement to append.
