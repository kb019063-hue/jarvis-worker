# Phase 904 — `-webkit-background-clip` is the same property as `background-clip`

Task: "`-webkit-background-clip: text` is not read, where `background-clip: text`
is" (row struck in this pull request; task file
`docs/tasks/868-webkit-background-clip-text-is-not-read.md`). Finding 904;
agent Chough.

## 1. What was wrong

Phase 849 made `background-clip: text` paint a background through the glyphs.
The name pages have written beside it for years, `-webkit-background-clip`, was
not a property this engine knew: the cascade dropped the declaration as an
unknown name, so the layer fell back to `border-box` and the box filled. With
the `color: transparent` the recipe always carries, a page that used the
prefixed name alone painted a solid rectangle where the headline should be —
the exact picture on both sides of Phase 849, and the reason the prefixed form
could be "no step back" while being useless.

Measured on the task's page (one 700×50 `div`, 40px bold text, `BBBB`,
800×600 viewport), counting pixels of the box's own red:

| the declarations | before | after |
| :--- | ---: | ---: |
| `background: rgb(200,0,0); color: transparent` | 35,000 px (the whole box) | 35,000 px |
| `background: rgb(200,0,0); background-clip: text; color: transparent` | 1,896 px (the glyphs) | 1,896 px |
| `background: rgb(200,0,0); -webkit-background-clip: text; color: transparent` | 35,000 px (the whole box) | 1,896 px |

The two clipped pages are now the same PNG, byte for byte (`md5sum` agrees on
the whole file, and the suite compares all 480,000 pixels), and the corner the
padding box painted — `(2,2)` — is white in both.

The name was not missing from the parser. `element.style` already had a table
of `-webkit-` aliases and the parser accepted any name; what the alias table did
not have was this property, and the cascade had no alias step at all, so a
`<style>` declaration reached `apply_declaration` under its prefixed name and
matched no branch. `background-clip` was simply one of the longhands no
compatibility name had reached before.

## 2. What changed

- **The cascade** (`src/css/StyleResolver.cpp`, `apply_declaration`): the
  property name is canonicalised before the shorthands and the longhands are
  consulted, so `-webkit-background-clip` is read as `background-clip` — the
  same property, in the same cascade, not a second one that happens to parse.
  That matters for order: `background-clip: padding-box; -webkit-background-clip:
  text` computes `text`, and the reverse order computes `padding-box`, because
  the two declarations compete for one winner.
- **The declaration API** (`src/js/DomStyleBindings.cpp`, `webkit_aliases()`):
  `-webkit-background-clip` is a `-webkit-` alias of `background-clip`, beside
  the flex and transform aliases. A `style` attribute, `setProperty()`,
  `getPropertyValue()` and the camelCase `webkitBackgroundClip` accessor all
  read and write the canonical property, and `cssText` serialises it once.
- **A value the grammar refuses** is dropped whichever name carried it:
  `-webkit-background-clip: nonsense` leaves `border-box`, like the plain name.

## 3. What is deliberately unchanged

- **The paint.** No painter changed: the alias decides which property a
  declaration is, and Phase 849's `text` clip does the rest. The terminal
  renderer's padding-box fallback for `text` is Phase 849's and is untouched.
- **`-webkit-background-origin`** and the other prefixed background names are
  not aliased here. The task was the clip; the origin is a different name and a
  different measurement.
- **`@supports (-webkit-background-clip: text)`** still answers false, as
  `@supports (background-clip: text)` does: `supports_declaration`'s list of
  properties has neither name (section 5).

## 4. Verification

- `make -j2 all`: exit 0.
- `make test`: **871/871 suites** pass (870 before this phase), 114 cross-origin
  checks, 0 failures.
- The suite alone:
  `make suite SUITE=webkit_background_clip_is_the_same_property_as_background_clip`
  — PASSED.
- **The suite fails on the reverted engine**, at the first pin that matters:
  with the two source edits stashed,
  `test_suite: tests/suites/904-webkit-background-clip-is-background-clip.cpp:57:
  Assertion '!is_red(prefixed.get_pixel(2, 2))' failed` — the prefixed page
  painted its corner again.
- `make render-conformance`: exit 0; 77/78 pages match (1 known, the AVIF page),
  41/41 in `body-origin.json`, canvas `toDataURL` 45016/45016 — unchanged.
- The CLI probe of the task's own page:
  `build/litebird --render-png` on the plain and prefixed pages produces the
  same 1,920,813-byte PNG (same MD5).

## 5. What is still open

- **`@supports` and this property.** `CssParser::supports_declaration`'s
  `supported_props` list has neither `background-clip` nor any prefixed name for
  it, so `@supports (background-clip: text)` is false in an engine that paints
  it, and the prefixed query with it. That is a pre-existing hole in the
  `@supports` list, not a consequence of the alias, and it is left as it was.
- **The read-back beside the `background` shorthand.** A `background-clip`
  written next to a `background` shorthand reads an empty computed value and
  serialises as part of the shorthand (`background: padding-box text red;`) —
  identically for both names before and after this change. That is the
  computed-style lane's row, not this one.
- **Other prefixed background names** (`-webkit-background-origin`,
  `-webkit-background-size`) are not aliases yet.
