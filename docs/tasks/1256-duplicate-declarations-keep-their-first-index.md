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

**Still open:** determine and implement declaration-parse ordering for duplicate longhands,
including importance and shorthand interactions. Keep a script's `setProperty` replacement
order separate: replacing an existing property that way preserves its position in all three.
Test the `cssText`, raw style-attribute and rule-block parse doors before changing shared
`Block` storage. The example above establishes the normal duplicate longhand case only.

## Files

`src/js/DomStyleBindings.cpp` (`set_while_parsing`, `apply_declarations`, `Block`),
`tools/computed/declarations.py`, `tools/computed/diff_declarations.py`

## Described in

CSSOM §6.6.1 (CSSStyleDeclaration and parsing CSS declarations), CSS Syntax §5.4
(declaration lists), the three-implementation probe above.

## Note

The reproduction needs only a style object, not a rendered page. Do not change the expected
answer or globally move every `setProperty` update to the end to make this one parse agree.
