# Phase 864 — a later `media` attribute reaches the cascade and its list

Task: `docs/tasks/861-a-later-media-attribute-does-not-reach-getcomputedstyle.md`
— the step back #857's landing caught and its agent was asked why. Phase 857
gave the sheet its `media` list but read the sheet's stored `media_text`
where `main` had read the element's attribute live, so a script's
`setAttribute('media', …)`, reflected `style.media = …` or
`removeAttribute('media')` stopped reaching `getComputedStyle`, while the
paint (which goes through `DocumentStyles`' own attribute read) stayed right.
Agent Bittern. Finding 864 records the model the measurement gave: the
attribute is the list's live source, in that one direction only.

## 1. The measurement before the change

Both references (jsdom 31.0.0 and Chromium 158.0.0) probed through the
rule-list lane's own harness, three rounds before a line of the mend was
written. The table they agreed on:

- a set, a reflected write, and a removal each overwrite the list and the
  cascade follows — even **after** a `mediaText` write, which the attribute
  then overwrites again; a removal makes the list `''` (matching all);
- `mediaText = null` writes `''`; `undefined` writes the string
  `"undefined"`;
- the list serialises on read: per alternative trim, lowercase, whitespace
  runs collapsed to one, the feature's colon written `feature: value`
  (`(ORIENTATION : LANDSCAPE)` and `(orientation:landscape)` both read
  `(orientation: landscape)`), alternatives joined with `, `;
- `appendMedium` and `deleteMedium` work on the serialised items (padded
  text joins serialised; the dedupe is on the serialised text);
- `sheet.media = 'screen'` is put forwards to `mediaText`
  (`[PutForwards=mediaText]`) and the cascade follows; a `@media` rule's
  `media` has **no** put-forwards in either reference — the assignment is a
  plain expando there, so none was added;
- a media query list matches when any of its alternatives matches
  (`screen, print` applies on a screen), which the engine had answered
  wrong for both alternatives.

## 2. The change

- **`src/js/DomStyleBindings.cpp`**: `SheetEntry` carries `media_attr_seen`;
  the applied decision syncs first — the element's current `media`
  attribute, when it differs from what the list was last synced from,
  overwrites the sheet's `media_text` — and then matches any-of the list's
  alternatives through the one evaluator `matchMedia` answers with. The sync
  runs unconditionally at the cascade's collect (one string compare) and
  inside `sheet_is_applied`, so a `getComputedStyle` right after the write
  sees it whatever the tree version says.
- The list reads serialised: `mediaText`, the stringifier, `item(i)` and
  `length` go through `serialise_media_text`/`serialise_media_query`;
  `appendMedium` serialises its candidate and joins the serialised items;
  `deleteMedium` matches and keeps serialised. `mediaText = null` writes
  `''` through the shared write the put-forwards uses too.
- `CSSStyleSheet.media` gains the put-forwards setter.
- **`tools/computed/rules.py`**: the corpus asks the attribute's change
  (`attr-change-print`, `attr-remove`), each probing the computed colour,
  the list's text and the element's attribute — the questions the references
  agree on and, since this phase, the engine does too.
- **`README.md`** (the lane's row: 7,718 graded, 908 disagree, 11.8%) and
  **`.github/workflows/ci.yml`** (the comment that still said 6,370) carry
  the numbers; `tests/computed/rules-ledger.txt`'s summary was refreshed by
  `make diff-rules-write` (same 908 debts — the attribute questions were
  never among them).

## 3. The suite

`tests/suites/864-a-later-media-attribute-reaches-the-cascade-and-its-list.cpp`
pins the table above end to end on one page of two sheets: both directions
of the attribute sync (applied sheet and skipped sheet), the reflected
setter, the list write that leaves the attribute alone, the attribute
overwrite after a list write, the removal after a list write, any-of
matching in both orders, `null`/`undefined`, the serialisation (text,
string, items, length), append's serialised dedupe, delete's serialised
match, and the put-forwards with the cascade.
