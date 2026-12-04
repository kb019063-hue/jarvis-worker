# Finding 733 — the engine never matches `:lang()`, and reads an HTML attribute's value byte for byte

**Severity:** two causes, 22 recorded selector answers, and no crash or wrong
paint on either — both are a selector that should match and does not. The first
is a deliberate choice that has quietly become a functional hole; the second is
one missing comparison. Nothing here was measured before: `tests/wpt` parses
selectors in style sheets, and no oracle asked what a selector matches.

**Evidence:** `make diff_selectors` — 400 generated trees, 3,160 selectors, each
asked as `document.querySelectorAll`, `Element.matches` and `Element.closest` in
Litebird, in jsdom 31.0.0's nwsapi and in Blink; the 22 lines of
`tests/selectors/ledger.txt` are those where the two references agree with each
other and not with this engine. Every number below is from a page and a selector
run in all three, not from the ledger alone.

| lines | cause | what the three say |
| :--- | :--- | :--- |
| 12 | `:lang()` parses to "never matches" | `<div id="a" lang="EN">`: the references match `a,b,c,d` for `:lang(en)`, including the child of the element carrying the attribute; this engine matches nothing |
| 8 | an HTML attribute's *value* is compared exactly | `lang="EN"` in the page, `[lang=en]` in the selector: the references match, this engine does not |
| 2 | the same, on `type` | `type="button"` in the page, `[type=BUTTON]`: the references match, this engine does not |

## 1. `:lang(x)` is parsed into `Pseudo::Never` (12 of the 22)

`src/dom/Selector.cpp:377` handles every pseudo-class that takes an argument:

```cpp
if (name == "lang" || name == "dir" || name == "host" || name == "host-context" || name == "state") {
    out.kind = Pseudo::Never;
    --pos;
    return skip_balanced();
}
```

The branch is right for four of those five — `:host` and `:host-context` need a
shadow tree this engine's DOM does not build for matching, `:state` needs custom
states, `:dir` is a form-input question — and it sits next to a list whose
comment reads "States nothing is in here, and the old one-colon pseudo-elements",
which is the same reasoning as `:visited` and `:fullscreen`. `:lang()` is the one
in that list whose entire input the matcher already has: the `lang` attribute of
the element and of its ancestors, which `match_attribute` reads two dozen lines
away.

What that costs, measured on one page (`lang="EN"` on a `div` whose child is a
`p`, `lang="en-GB"` on another):

| selector | Litebird | nwsapi | Blink |
| :--- | :--- | :--- | :--- |
| `:lang(en)` | — | `a,b,c,d` | `a,b,c,d` |
| `[lang=en]` | — | `a` | `a` |
| `[lang=EN]` | `a` | `a` | `a` |
| `[lang\|=en]` | `c` | `a,c` | `a,c` |
| `div:lang(en) p` | — | `b` | `b` |

Three things are visible in that table, and they are three different amounts of
work. The engine does not know that a language inherits, so `:lang(en)` picks out
nothing even where the attribute is written in the case the selector asks for. It
does implement language *ranges* for `|=` — `c` is `en-GB` and matched — but
compares the subtag before it folds case, so `a`, whose `lang="EN"`, is missed.
And with `:lang()` in an author style sheet, the rule cannot apply to anything,
so a page that localises with `:lang()` or `[lang=]` gets the untranslated
declarations. That last is why this is a paint bug waiting to be a selector bug
and not only a DOM-API gap: the same matcher styles every page.

And it is not only the DOM API: `getComputedStyle` on a page whose author rules
are `p:lang(en) { color: rgb(1,2,3) }` leaves the `lang="EN"` paragraph at
`rgb(0, 0, 0)`, so the rule applies to nothing either.

`Never` is not an accident of parsing, so the fix is not "parse it". The matcher
needs the element's language: walk up for the nearest `lang` (or `xml:lang`),
compare it case-insensitively, and for `x-y` treat `x` as a member — the `|=`
code path already does the second half.

## 2. Attribute values are not folded for the legacy HTML attributes (10 of the 22)

There are two matchers in this engine, and they have to be kept in step by hand:
`SelectorList::matches` in `src/dom/Selector.cpp:747`, which the DOM API calls,
and `StyleResolver::match_selector_impl` in `src/css/StyleResolver.cpp:1486`,
which decides what applies — the second delegates to the first only for the
arguments of `:not()`, `:is()` and `:has()` and for specificity. Both fold an
attribute value's case only when the selector carries the `i` flag
(`src/dom/Selector.cpp:472` and `src/css/StyleResolver.cpp:1225`), and that was
measured rather than read: on a page whose only rules are `div[lang=en]`,
`span[TYPE=TEXT]` and `em[lang|=EN]` over elements carrying `lang="EN"`,
`type="text"` and `lang="en-gb"`, every computed colour stays `rgb(0, 0, 0)` and
every `Element.matches` says `false`. So the two paths agree with each other and
disagree with the references, which is the good news in this finding — the rule
is missing once in each of two places, not implemented differently in them.

The DOM's `match_attribute_value` lower-cases both sides only when the selector
carried the `i` flag:

```cpp
if (part.ignore_case) {
    value = ascii_lower(value);
    wanted = ascii_lower(wanted);
}
```

Names already have their own rule, `names_ignore_case` (`src/dom/Selector.cpp:442`),
which is true for every attribute of an element in an HTML document and false for
a foreign one, with the comment that it is "asked only when the selector has a
capital letter in the name; otherwise both ways are the same comparison". Values
have no such rule. So in an HTML document `[lang=en]` does not match
`lang="EN"`, and — because `|=`, `^=`, `$=`, `*=` and `~=` all compare through the
same `value`/`wanted` pair — none of them does either.

The corpus says which way this cuts, and it is the narrow way: for `data-kind`,
which is not one of the attributes HTML singles out, `[data-kind$=Box]` against
`data-kind="box"` matches nothing in all three implementations, and
`[data-kind=box]` matches in all three. So this is not "the engine is case
sensitive and the world is not" — the engine applies one rule (case-sensitive,
always, plus the `i` flag) where the references apply two (a case-insensitive set
of named attributes in HTML documents, everything else as written).

Which set `lang` and `type` are in is a question for the standard, and this lane
deliberately does not answer it: the finding is that Blink and nwsapi, on the same
page, agree with each other and not with this engine, on 10 of 3,160 selectors.
The rule they agree on — an enumerated group of HTML attributes whose *values* are
matched ASCII-case-insensitively in an HTML document — is a short function next to
`names_ignore_case`, and the ledger of 10 lines is the test that it stayed right.

## What is not claimed

No claim here is about specificity, about the order `querySelectorAll` returns
nodes in, or about `:has()` invalidation — all three are graded by this lane too
(the `hits=` column is document order, and 3,138 selectors agree, so the order and
the rest of the matcher were asked and were right). The two causes are worth 22
lines because 12 and 10 selectors in a 400-case corpus touch `:lang()` or a
case-twisted value; they are not 22 defects, and a fix should empty the ledger
rather than shrink it.
