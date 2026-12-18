# A computed style spreads to a handful of entries

**A main fault found by the landing session's trial of #1159** (the watch of
17 December 2026; the page `1159iter`, measured against Chromium 158.0.8127.0).

```js
var d = document.createElement('div');
d.style.color = 'red';
document.body.appendChild(d);

var all = [...getComputedStyle(d)];
all.length;                    // Chromium 158: every longhand the engine
                               //    knows (about 330)
                               // here: a handful

var names = all.map(function (e) { return e[0]; });
names.indexOf('display');      // Chromium 158: a number >= 0
                               // here: -1 (not among the handful)
```

`getComputedStyle` returns a `CSSStyleDeclaration` whose iteration is
the whole of the computed style: spreading it gives one `[name, value]`
pair per computed longhand, in the order the engine lists them, and a
reader uses that to enumerate what a page's elements computed without
naming the properties first. Here the spread answers only a handful of
entries — the properties the declaration happens to answer by name on
demand — so `[...getComputedStyle(d)]` looks like a nearly empty style
while `getComputedStyle(d).display` still answers correctly. The same
object's `length` and `item(i)` say the same handful; the enumeration,
not the lookup, is what is missing.

**1. The spread's length.** `[...getComputedStyle(d)].length` is every
computed longhand the engine knows, not a handful.

**2. A name that must be among them.** `'display'` is a key of an entry
of the spread of a freshly appended element's computed style.

Both lines are on one page and counted once each; neither is answered
as the browser answers it on main.
