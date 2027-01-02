# DOM accessor functions omit their get and set prefixes

**Still open:** the generic DOM binding helpers create accessor functions
whose `name` is just the property name. Web IDL and Chromium name them
`get NAME` and `set NAME`. Phase 1804 gives its new active-descendant accessor
the right names using the existing low-level named-function/accessor helpers;
it does not change every other interface in passing.

## Files

`include/litebird/js/DomBindings.hpp`: `Iface::getter` and `Iface::accessor`.
A bounded follow-up must audit their callers, including interfaces that
already create correctly named functions themselves. Do not change method
names, getter/setter lengths, descriptors, receiver branding, realm/error
behavior or property identity while fixing the prefixes.

## Described in

[Phase 1804](../phases/1804-internals-active-descendant-default.md). The first
implementation of that phase passed 104 of its 105 independent snapshots but
failed the accessor-function-name snapshot. It was fixed locally for the new
member; the generic defect is independently reproduced below.

## Note

Measured on unchanged main `01681e5b8a10eaee19db07d944896bc3eae82234`, binary
SHA256 `231bee2136a78d5065ecabb86301ff1ca4b7b210c1ddc89c7c1948723e0269d7`,
and Chromium 158 through `tools/watch/chrome.sh`. With any empty HTML body,
run this exact script with the browser driver and `litebird --run-script`:

```js
function OUT(s) { console.log(s); }
[['ElementInternals','ariaLabel'],['ElementInternals','shadowRoot'],['Element','ariaLabel']].forEach(function(p) {
  var d = Object.getOwnPropertyDescriptor(globalThis[p[0]].prototype, p[1]);
  OUT(p.join('.') + ' => ' + JSON.stringify([d.get.name, d.set ? d.set.name : null]));
});
```

| Property | Chromium getter / setter names | Main getter / setter names |
| --- | --- | --- |
| ElementInternals.ariaLabel | get ariaLabel / set ariaLabel | ariaLabel / ariaLabel |
| ElementInternals.shadowRoot | get shadowRoot / no setter | shadowRoot / no setter |
| Element.ariaLabel | get ariaLabel / set ariaLabel | ariaLabel / ariaLabel |

All three discrepancies predate the new member. No generic binding helper
or existing accessor is changed by Phase 1804, and no test expectation is
changed to accept its initially incorrect metadata. This is a metadata task,
not an ARIA default-storage or scope-policy change.
