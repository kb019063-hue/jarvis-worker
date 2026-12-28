# `-webkit-background-clip: text` is not read, where `background-clip: text` is

**Done in Phase 904 (finding 904).** Since Phase 849 `background-clip: text`
paints a background through the glyphs; the prefixed name is read as the same
property since Phase 904. The cascade canonicalises the name in
`apply_declaration` before the shorthands, so a prefixed and a plain declaration
compete for one winner and the later one wins, and `webkit_aliases()` gives the
declaration API (`style=`, `setProperty`, `getPropertyValue`, the camelCase
accessor) the same property. The prefixed page is the plain page to the byte
(35,000 red pixels before, 1,896 after, on the 700x50 box below); the suite
`tests/suites/904-webkit-background-clip-is-background-clip.cpp` fails on the
reverted engine at the box's corner.

**Still open** (seen while measuring, neither the prefixed name's fault and both
identical under the two names): `@supports (background-clip: text)` is false
because `CssParser::supports_declaration`'s list has neither name, and a
`background-clip` written beside a `background` shorthand reads an empty
computed value and serialises inside the shorthand. Other prefixed background
names (`-webkit-background-origin`, `-webkit-background-size`) are aliased
nowhere yet.

The original task, as the row read before Phase 904:

Since Phase 849 `background-clip: text` paints a background The prefixed name, `-webkit-background-clip: text`, is
the one pages have written for years, and is what a page writes beside the
plain one to reach older browsers; every browser reads it as an alias. Here
it is dropped, so the background fills the whole box, and with the
`color: transparent` that always goes with it the text cannot be read: a
filled box where a headline should be. Measured on 6 December 2026 by the
landing session, on `main` at `e145cf2` and on `main` before Phase 849
(`0889091`), one `div` of 784 by 50 px each, the text 40px bold:

| the declarations | before Phase 849 | now |
| :--- | :--- | :--- |
| `background: rgb(200,0,0); background-clip: text; color: transparent` | the box red, 39,200 px | the glyphs red, 1,544 px |
| `background: rgb(200,0,0); -webkit-background-clip: text; color: transparent` | the box red | the box red: the same |

No step back: the prefixed form draws as it did. A page of ten ordinary
backgrounds (colours, a gradient, three `background-clip` boxes, two layers,
a table, a button, an input) is the same picture byte for byte before and
after Phase 849, and the terminal draws both pages as before.

How it was seen:

```
printf '<!doctype html><body style="font-size:40px;font-weight:bold"><div style="background:rgb(200,0,0);-webkit-background-clip:text;color:transparent">BBBB</div>' > /tmp/clip.html
build/litebird --render-png /tmp/clip.png /tmp/clip.html     # a red box, 784 by 50, and no letters
```

## Files

`src/css/StyleResolver.cpp` (where `background-clip` is read: the prefixed
name as an alias, in a declaration and in `element.style`), the suite of
Phase 849.

## Described in

CSS Backgrounds 4 (`background-clip: text`); Compatibility Standard
(`-webkit-background-clip`); Phase 849 and its finding.
