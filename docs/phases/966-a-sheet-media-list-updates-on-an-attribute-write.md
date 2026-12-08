# A sheet media list updates on an attribute write

**Phase 966** makes a connected stylesheet owner's existing `MediaList` follow
every actual null-namespace `media` attribute mutation immediately, not at
the next cascade. A write of the existing attribute value still replaces a
prior `mediaText` edit. This applies to `<style>` and `<link>`; list writes
remain independent of the element's attribute. No sheet is created merely by
writing an attribute.

The DOM attribute-change hook calls the style bindings for the affected owner;
the existing sheet's media text and remembered attribute are updated together,
and its generation and the computed-style generation are invalidated. Removing
an absent attribute sends no hook; unrelated and namespaced attributes are not
media mutations. The existing fallback in the cascade remains for changes it
might not have observed. A disconnected element does not rewrite the old sheet
held by a script. Sheet lifecycle on removal and reinsertion is a separate
limitation of the engine and is not changed by this phase.

## Measurements and verification

`python3 tools/computed/media_attribute_probe.py` runs 12 independent pages in
jsdom 31, Chromium 158, and Litebird (after `make diff-rules` installs the
references). The references agree, and after this phase all six printed
answers match for all 12 pages. They include a held list read before the
cascade; same-value `setAttribute`, reflected property and null-namespace
writes; `Attr.value`; repeated writes; list editing after an attribute write;
removing an absent attribute; unrelated and foreign-namespace attributes; and
a detached element. Before the fix seven of these cases differed from both
references in at least one answer.

`make -j2 suite SUITE=tests/suites/966-sheet-media-attribute-updates-the-live-list.cpp`
pins these cases, including a cached computed-style object, list `item`,
length and stringification. The existing Phase 864 suite remains in place.
The rule-list differential now reads the list before asking the cascade and
writes the same attribute twice around a list edit. `make diff-rules`: 200
cases, 7,754 graded answers, zero excluded, zero disagreements, and an exact
empty ledger; before the added questions it graded 7,718 and had no debt.

Finding: `docs/findings/966-comparing-the-attribute-text-missed-writes.md`.
Task: `docs/tasks/868-a-sheets-media-list-follows-the-attribute-at-the-next-cascade.md`.
