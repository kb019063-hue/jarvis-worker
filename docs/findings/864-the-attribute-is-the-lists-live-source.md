# Finding 864 — the attribute is the list's live source

Phase 864 (a later `media` attribute reaching the cascade) measured the pair
Phase 857 had left half-asked, and the model that came out is worth writing
down because it is not the either/or it looks like.

## 1. Asymmetric coupling, not a choice of one source

Phase 857 measured list → attribute is dead (a `mediaText` write leaves the
element alone) and concluded "decoupled" — and then implemented the cascade
as if attribute → list were dead too. It is not. The full model both
references answer:

- attribute → list: **live, always**. A set, a reflected `style.media`
  write, or a removal overwrites the list's text, even right after a list
  write; a removal writes `''`, which matches everything.
- list → attribute: **dead, always**. A `mediaText` write changes the list
  and the cascade, and the attribute stays as the page wrote it.

So the list is not an independent copy and not a reflection — it is the
attribute's value **as of the last attribute change**, unless a list write
moved it since. The engine stores exactly that (`media_text` plus the
attribute it was last synced from, compared on every applied decision), which
makes both directions true at once. "Nothing is claimed either way" had been
the honest note in Phase 857's finding; the mistake was not the note but that
the implementation deleted `main`'s behaviour in the unprobed direction.
**An unprobed direction is a measurement you have not run, not a licence to
change what `main` does.**

## 2. Any-of matching is part of the same property

A media query list matches when any of its alternatives matches — the
references apply a sheet whose list is `screen, print` on a screen. The
engine had evaluated the whole text as one query, so both alternatives failed
(`screen, print` contains `print`; `print, screen` the same). Splitting on
the top-level commas and asking the one evaluator per alternative fixed both
orders, and is what makes `appendMedium`/`deleteMedium` (which work on
alternatives) and the serialisation (which joins them) one coherent story
about one list.

## 3. What the serialiser actually does

Both references serialise identically: per alternative — trim, lowercase
(everything, unknown mediums and pixel values included), collapse runs of
whitespace to one space, and write the media feature's colon as
`feature: value` — then join with `", "`. The colon's own space swallows the
source's: `(ORIENTATION : LANDSCAPE)`, `(orientation:landscape)` and
`(orientation: landscape)` all read `(orientation: landscape)`. Getting that
wrong produced `(orientation:  landscape)` from the append path (the joined
text is re-serialised on read, so a colon already followed by a space must
not gain another); the fix is the colon handler consuming the whitespace run
that follows it, not a flag. Two WebIDL corners measured alongside:
`mediaText = null` writes `''` while `undefined` writes the string
`"undefined"`, and the put-forwards exists on the *sheet's* `media`
(`[PutForwards=mediaText]`) but not on a `@media` rule's — there the
assignment is a plain expando in both references, and adding one would have
been a difference invented, not found.
