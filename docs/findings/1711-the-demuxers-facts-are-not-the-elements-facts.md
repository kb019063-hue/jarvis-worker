# Finding 1711 — the demuxer's facts are not the element's facts

## What was wrong

The wiring's first draft tried to make the refusal path as informative
as the load path: the parsers answer a duration for every file they
open — the MP4's `mdhd`, the MP3 frames' arithmetic, the PTS span — and
refused files have that duration too, so the element could have
answered `MEDIA_ERR_SRC_NOT_SUPPORTED` **and** a finite duration at
once. Both facts would have been true.

## What the differential taught

- **True numbers can still make a false answer.** A finite duration
  with `HAVE_NOTHING` tells the page the resource is measured but not
  loadable, and `buffered [0, duration)` alongside an error tells it
  data sits there waiting. The specification's resource-selection
  failure answers as one shape — `HAVE_NOTHING`, NaN duration, empty
  ranges — because browsers answer it as one shape; the engine's
  refusal took that whole shape or none of it. The demuxer's facts
  belong to the demuxer's probe (`media_check`), where they grade
  parsing; the element's facts are the element's alone.
- **`play()`'s existing gate made the honesty testable.** `play()`
  resolves only at `readyState >= 1`, so a refusal that reported
  metadata would have silently changed `play()` from rejecting
  `NotSupportedError` into resolving — the one place a page could
  notice the difference. Pinning the rejection in the corpus (the
  Layer III case) is what keeps the refusal shape honest, not just
  the numbers.
- **`maybe` survived because it was never about this engine.** The
  stale `canPlayType` comment said the engine had no demux or codec
  stack — untrue since #1464 — and the tempting mend was to upgrade
  the answers to `probably` where the element now loads. `probably`
  claims the user agent can play the type; the element loads PCM and
  layers I/II only, and a type like `audio/mpeg` is mostly layer III.
  The comment mend names the real reason the answers stay: they
  describe the machine's tables, not this engine's loader.
