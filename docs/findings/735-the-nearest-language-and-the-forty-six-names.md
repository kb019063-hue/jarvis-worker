# Finding 735 — the nearest language, and the forty-six names

**Severity:** no defect of its own — this is what Phase 735 measured *while*
closing the two gaps [finding 733](733-the-engine-never-matches-lang-and-reads-html-attribute-values-byte-for-byte.md)
recorded. It is written down because three of the decisions below are ones a
reader of Selectors 4 or of the HTML standard would get wrong, and because two
of them are deliberate divergences from Selectors 4 that the engine makes to stay
with its two oracles. Nothing here was assumed: every row is a selector run in
Chrome 158 (over the debugging protocol), in nwsapi 2.2.28 under jsdom 31.0.0,
and in this engine, on the same page.

**Evidence:** the Phase 733 differential — 400 generated trees, 3,160 selectors,
each asked as `querySelectorAll`, `matches` and `closest` in all three
implementations — after the fix reads `3160 graded: 3160 agree, 0 disagree … not
graded: 0 because the references differ among themselves`. That last zero is the
load-bearing one: on this corpus Blink and nwsapi agree with *each other* on every
selector, so where this engine now agrees with the ledger-free run it agrees with
both. The suite is
[`tests/suites/735-lang-matches-and-html-attribute-values-fold-case.cpp`](../../tests/suites/735-lang-matches-and-html-attribute-values-fold-case.cpp).

## 1. The nearest language is a walk, and an empty value ends it

`:lang(x)` compares against the element's *content language*, which Selectors 4
defines as the nearest `lang` (HTML) or `xml:lang` (XML) on the element or an
ancestor. Four things about that walk were measured rather than read, and all
four are now in `element_language` (`src/dom/Selector.cpp`):

| measured on | Chrome 158 | nwsapi 2.2.28 |
| :--- | :--- | :--- |
| a child of `<div lang="EN">`, asked `:lang(en)` | matches | matches |
| an element carrying `lang=""` under `lang="en"` | does **not** match | does **not** match |
| an element carrying `xml:lang="en"` in an **HTML** document, asked `:lang(en)` | does **not** match | does **not** match |
| `<html lang="en">` with no closer `lang`, asked `:lang(en)` of a deep element | matches | matches |

The second row is the surprising one and the one a first implementation gets
wrong: an empty `lang` is *no language*, and the walk **stops** there rather than
falling through to the parent. The third row is why an HTML document reads `lang`
alone and never `xml:lang` — Chrome ignores `xml:lang` in an HTML document, and
nwsapi reads `lang` alone, so this engine does too. The fourth is the inheritance
the first gap was about: a language declared once on `<html>` or on a wrapper
reaches every descendant that does not override it.

## 2. A well-formed range, matched up to a subtag boundary

A range matches a language when it *is* the language or is the language up to a
`-`, so `en` matches `en-gb` and `en-us` but not `enc-bc`. A range or a language
that is not well-formed — empty, beginning or ending in `-`, containing `--` —
matches nothing. Measured, Chrome 158 and nwsapi agree on every row:

| selector (page `lang="de-Latn-DE"`, `lang="en-"`, document `lang="en-US"`) | both references |
| :--- | :--- |
| `:lang(de-Latn-DE)` | matches |
| `:lang(de)` | matches |
| `:lang(de-DE)` | does **not** match — `de-DE` is not a prefix of `de-Latn-DE` up to a boundary |
| `:lang(EN-lATN)` | matches — a language tag carries no case (RFC 5646 §2.1) |
| `:lang(en-)` | does **not** match — `en-` is not well-formed |
| `:lang(x-piglaps)`, `:lang(i-default)` | do **not** match |

There is **no asterisk wildcard**. Selectors 4 says `:lang(*-Latn)` matches every
language in the `Latn` script; both references answer `SyntaxError` to `:lang(*-Latn)`
and match nothing to `:lang(\*-Latn)`, so this engine has no wildcard either. This
is the first of the two divergences from Selectors 4, and it follows from §3.

## 3. The argument grammar: one bare range, because both references say so

Selectors 4, "The Language Pseudo-class", lets `:lang()` take a **comma-separated
list** of extended language ranges, each written as a CSS `<ident>` **or a CSS
`<string>`**, so `*:lang(\*-Latn)` and `:lang("*-Latn")` are both legal, and the
whole thing is filtered by RFC 4647 §3.3.2 after canonicalisation. **Neither
reference implements any of it.** Measured on the same page, Chrome 158:

| selector | Chrome 158 | nwsapi 2.2.28 |
| :--- | :--- | :--- |
| `:lang(en, fr)`, `:lang(en,fr)` | `SyntaxError` | does not match |
| `:lang("en")`, `:lang('en')` | `SyntaxError` | does not match |
| `:lang(*-Latn)` | `SyntaxError` | does not match |
| `:lang()` (empty), `:lang(en,)` (trailing comma) | `SyntaxError` | does not match |
| `:lang(en)` (one bare range) | matches | matches |

nwsapi's grammar is one bare range of word characters and hyphens; Chrome's is
the same. This engine therefore parses **one bare range** — `[a-z0-9-]`,
lowercased — and a list, a quote, an asterisk, an empty argument or anything else
outside that makes the selector invalid, which is an error the script is told
about and a rule that styles nothing. This is a deliberate divergence from
Selectors 4: the engine would rather match the two oracles that grade it than the
specification neither of them implements. When one of the references eventually
adopts Selectors 4's grammar, this is the line to revisit, and the differential
will say so by refusing the case ("the references differ among themselves")
rather than by failing it.

## 4. The forty-six names, and the two flags

The second gap was that an HTML attribute's value was compared byte for byte.
HTML 4.16.2, "Case-sensitivity of selectors", names the attribute attributes
whose **values** are matched ASCII case-insensitively on an HTML element in an
HTML document — `lang` and `type` among them, `bgcolor` "even if bgcolor has no
effect for a given element (e.g. div)". There are **forty-six**, listed in
`html_attribute_value_ignore_case` (`src/dom/Selector.cpp`) and identical to the
list in the WHATWG standard, in W3C HTML 5.1 and in nwsapi's `HTML_TABLE`:

```
accept accept-charset align alink axis bgcolor charset checked clear codetype
color compact declare defer dir direction disabled enctype face frame hreflang
http-equiv lang language link media method multiple nohref noresize noshade
nowrap readonly rel rev rules scope scrolling selected shape target text type
valign valuetype vlink
```

`class`, `id`, `data-*`, `role`, `aria-*` and every name not on the list are
compared as written, which is what the differential measured: `[data-kind$=Box]`
against `data-kind="box"` matches nothing in all three implementations, and
`[data-kind=box]` matches in all three. So the rule is not "the engine is case
sensitive and the world is not" — it is one enumerated set, folded in an HTML
document, everything else as written.

On top of the set, two flags from the same section of the standard, both recorded
on `AttributeMatch` (`ignore_case`, `case_sensitive`) by `src/css/CssParser.cpp`
and read by `attribute_value_folds`, which **both** matchers call:

- the **`i` flag** folds the case of *every* attribute's value, listed or not —
  `[lang=EN i]` and `[data-kind=BOX i]` both fold;
- the **`s` flag** folds *none* of them, "regardless of whether the value is
  invalid" — `[type=button s]` matches `type="button"` and not `type="BUTTON"`,
  which is the only reason `s` exists, since the listed names already fold.

The `s` flag is the second, smaller divergence. Chrome 158 **rejects**
`[type=button s]` with a `SyntaxError` — it does not implement `s` at all — while
this engine has always parsed it and now gives it the meaning the standard
describes. The differential never grades an `s`-flag selector, because Blink
refuses to parse it, so the only witness here is the suite
(`[type=button s]` → `m`, `[lang=en s]` → `g,i`).

## 5. Where `|=` and `:lang()` part, and the one page where the references part

`[lang|=en]` and `:lang(en)` are not the same question, and Selectors 4 says so:
`|=` compares against the attribute on the element alone and matches the value
exactly **or beginning with the value immediately followed by `-`**; `:lang()`
uses the walk of §1 and, per Selectors 4, would add wildcard matching. This
engine gives `|=` the standard's prefix rule and no wildcard, in both matchers
(`match_attr_operator` in the cascade, the shared operator code in the DOM API).

One page makes the references disagree, and it is worth recording because the
engine has to choose. On `<p id="z" lang="en-">`, asked `[lang|=en]`:

- **nwsapi matches** — `en-` begins with `en` followed by `-`, which is the rule;
- **Chrome 158 does not match** — it treats a trailing-hyphen value as not a
  language subcode and declines;
- **this engine matches**, keeping the standard's plain prefix rule that it
  already had for `|=` before Phase 735.

Because the two references disagree, the differential **excludes** the case
("not graded … because the references differ among themselves") and grades
nothing, so this is not a ledger line and not a regression either way; it is a
suite assertion, and the suite states the choice in its comment. `:lang(en-)`, by
contrast, is graded by neither reference matching (§2): the well-formedness rule
ends the question before `|=`'s prefix rule is reached.

## What is not claimed

No claim here is about specificity, about the order `querySelectorAll` returns
nodes in, or about `:has()` invalidation — Phase 733's lane grades all three and
3,138 of the 3,160 selectors already agreed before this phase, so the order and
the rest of the matcher were asked and were right. No claim is about
`:dir()`, `:host()`, `:host-context()` or `:state()`, which stay `Never`. And the
divergences in §3 and §4 are divergences from *Selectors 4 and Chrome*, made to
stay with the oracles that grade this engine; if those oracles change, the
differential will refuse the case rather than fail it, and that is the signal to
revisit, not a green run to trust forever.
