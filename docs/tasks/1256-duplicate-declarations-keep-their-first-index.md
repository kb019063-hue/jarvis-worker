# Duplicate declarations keep their first collection index

**Found in Phase 1256** ([phase](../phases/1256-a-rule-keeps-its-style-collection.md),
[finding](../findings/1256-style-collections-and-a-rules-same-object.md)) while extending the
collections differential. On main `aaa30ff72636cf440bbd431040d009a020de0646`, both jsdom 31.0.0 and
Chromium 158.0.0 list `color,width,height` after this parse; this engine lists
`width,color,height`. All three give length 3 and width `30px`:

```javascript
var style = document.createElement('div').style;
style.cssText = 'width: 10px; color: red; width: 30px; height: 20px;';
var names = [];
for (var i = 0; i < style.length; i++) names.push(style.item(i));
console.log([style.length, names.join(','), style.getPropertyValue('width')].join('|'));
```

Both references: `3|color,width,height|30px`; engine: `3|width,color,height|30px`.
The winning declaration's value is already right; its collection position is not. Phase 1256
fixes only CSSStyleRule.style identity and does not change parsing order. This probe is recorded
here rather than added as debt to the collections lane's previously empty ledger.

**Resolved for concrete normal declarations in Phase 1278**
([phase](../phases/1278-duplicate-declarations-follow-the-winning-order.md),
[finding](../findings/1278-a-parse-replaced-the-value-but-not-its-place.md)): completed parses now
sort their surviving entries by the application order already recorded by `Block`. This fixes
normal duplicates (even identical values), repeated custom properties, physical/logical names,
and expanded shorthand/longhand overlaps through `cssText`, raw style attributes and rule blocks.
Direct `setProperty` and DOM-property replacements still keep their existing slots. Invalid
later values do not acquire a new position, and importance still selects the winning value.
The tracked browser trial has 68 snapshots, 27 mended, LOST 0; the dedicated suite pins ten
patterns at all three parse doors plus priority-value/script-write controls.

**Still open:** priority-list ordering and pending-substitution shorthand indexing. Chromium puts
normal declarations before important ones; jsdom preserves source-relative positions, so the
references disagree on the priority cases measured in Phase 1278. This change does not partition
by priority or claim to settle that difference. A pending `margin: var(--x)` is still listed as
`margin` here rather than its four covered longhands, including when duplicated; that is a
representation gap, not repaired by ordering concrete entries. The row therefore stays open.
`word-wrap`/`overflow-wrap` name aliasing, also found by the probe, is tracked in
[its own task](1278-word-wrap-and-overflow-wrap-have-separate-slots.md).

## Files

`src/js/DomStyleBindings.cpp` (`set_while_parsing`, `apply_declarations`, `Block`),
`tools/computed/declarations.py`, `tools/computed/diff_declarations.py`,
`tests/suites/1278-a-parsed-duplicate-occupies-its-winning-position.cpp`,
`tests/computed/1278-declaration-order.html`, `tests/computed/1278-declaration-order.js`

## Described in

CSSOM §6.6.1 (CSSStyleDeclaration and parsing CSS declarations), CSS Syntax §5.4
(declaration lists), the three-implementation probe above.

## Note

The reproduction needs only a style object, not a rendered page. Do not change the expected
answer or globally move every `setProperty` update to the end to make this one parse agree.
