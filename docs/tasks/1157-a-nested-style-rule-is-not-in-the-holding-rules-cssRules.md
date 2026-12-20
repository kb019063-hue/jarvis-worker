# A nested style rule is not in the holding rule's `cssRules`

**A main fault found by the landing session's trial of #1120** (the watch of
17 December 2026; the page `1120nest`, measured against Chromium 158.0.8127.0).

```js
var s = document.createElement('style');
s.textContent = '.a { color: red; .b { color: blue; } }';
document.head.appendChild(s);

var outer = document.styleSheets[0].cssRules[0];
outer.cssRules.length;          // Chromium 158: 1 (the nested .b rule)
                                // here: 0

var m = document.createElement('style');
m.textContent = '.a { color: red; @media (min-width: 0px) { .c { color: green; } } }';
document.head.appendChild(m);

var outer2 = document.styleSheets[1].cssRules[0];
outer2.cssRules.length;         // Chromium 158: 1 (the nested at-rule)
                                // here: 0
outer2.cssRules[0].type;        // Chromium 158: 4 (CSSRule.MEDIA_RULE)
```

CSS Nesting makes a nested rule a child of the rule that holds it, and
`CSSGroupingRule.cssRules` is where a reader finds the children: the
holding rule's `cssRules` must list every nested style rule and nested
at-rule, in source order, with `cssRules[0]` the first one. Here the
holding rule answers an empty list for both shapes, so a reader that
walks `cssRules` never sees the nested declarations at all, while
`document.styleSheets[0].rules` and a selector match on the page both
find them. The cause is where #1120 puts the nested rules: they are
kept beside the holding rule's own declarations instead of inside its
`cssRules` collection.

**1. A nested style rule (the count, and the child itself).** After a
rule whose block holds another style rule, the holding rule's
`cssRules.length` is 1 and `cssRules[0]` is the nested rule with its
own `selectorText` and `style`.

**2. A nested at-rule (the count, and the rule's `type`).** After a
rule whose block holds an `@media`, the holding rule's `cssRules.length`
is 1 and `cssRules[0].type` is `CSSRule.MEDIA_RULE`, with the nested
style rule inside the at-rule's own `cssRules` in turn.

Both shapes are on one page and counted once each: two lines, neither
of which main answers as the browser does.
