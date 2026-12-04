# Finding 739 — a span was kept only as an absolute end line, so a span with no start was lost

**Severity:** correctness, in a common pattern. `grid-column: span 2` on an item
with no start line placed it in one track, and `grid-column-end: span 2` written
before `grid-column-start` disappeared. Both give a layout that differs from
Chromium, and the item after the span lands in the span's tracks.

**Found by:** the open list that Phase 723 wrote: its first two items are a span
with no start and the end span that depends on the start. A probe of the engine
as it stood showed each one, both in the same code.

## Why it survived

- **The fix for the reported case was right for the case it covered.** Phase 723
  stored `end = start + N` when the start was already set. A test that writes the
  start first, as the reference page does, passes.
- **The order of the longhands was not in any test.** A span written on the end
  side before the start was stored as line 0, which means "auto", and nothing
  noticed, because the start was then set and the end was not read again.
- **No-start spans were left out on purpose.** Phase 723 listed them as open
  rather than guessing a placement, so the gap was known, but it had no test.

## Origin

Commit `d743e94b`, Phase 723, wrote `end = start > 0 ? start + n : 0`. Checked
with `git log -S` and `git blame` on `origin/main`. That is the only place the
end-side span is stored.

## Lesson

A span is a count, and it should be stored as one. Turning it into a position
when it is parsed ties its meaning to the order of the declarations and to a start
line that may not be known yet. Store the count on its own side, and resolve it
in layout, once both sides are known.
