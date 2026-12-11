# The two open items of Phase 1061 were never written

**Finding 1074.** Measured on Chromium 158 with `tools/watch/chrome.sh`, on
one page of 17 answers, and printed identically by the browser and by
`build/litebird` after this phase.

**What was missing, and where it came from.** The event family was written in
one commit, `5c319ff48` ("DOM bindings: events, Node and character data, lists
and attribute objects; not linked yet", 13 November 2026). That commit added
`initUIEvent` and `initMouseEvent`, the `pageX` and `offsetX` getters (which it
wrote as aliases of `clientX`), and the `KeyboardEvent` branch with its
constants and `getModifierState`. It did not add `initKeyboardEvent`, and it
did not add `layerX` or `layerY`. Checked with `git log -S`:

```
git log --oneline -S'"initMouseEvent"' -- src/js/DomEventBindings.cpp   -> 5c319ff48
git log --oneline -S'"getModifierState"' -- src/js/DomEventBindings.cpp -> 5c319ff48
git log --oneline -S'"layerX"' -- src/ include/                         -> (none)
git log --oneline -S'"initKeyboardEvent"'                               -> (none)
```

Neither method was ever in the engine, so the origin is an omission, not a
change that broke them. Phase 1061 found the other order problem in the same
family, the one `initMessageEvent` made, and left these two as its open items.

**What a page sees.** A page that calls `initKeyboardEvent` gets a
`TypeError` and never gets a keyboard event with its own fields. A page that
reads `layerX` gets `undefined` where Chromium gives the coordinate relative to
the nearest positioned element:

```
<div id="p" style="position:absolute;left:100px;top:50px;border:7px solid">
  <div id="s" style="margin:30px 0 0 20px;width:50px;height:20px"></div>
</div>
s.dispatchEvent(new MouseEvent('click', {clientX: 130, clientY: 80}))
// Chromium 158:  layerX = 30, layerY = 30   (130 - 100, 80 - 50)
// before this phase: layerX undefined
```

**What the measurement separated.** Three things were measured because a
wrong guess would have looked right on the simple case:

- **`layerX` is not `pageX` when there is a target.** Chromium reads a target
  inside a positioned element from the target's origin, not from the page. With
  no target it is `pageX`, which includes the view's scroll.
- **The scroll is not added in the target case.** With the view scrolled to 100,
  a target at `clientY` 80 inside a positioned element at top 50 reads 30, not
  130. The scroll enters only with no target (`initMouseEvent` at `clientY` 55
  reads 155 at that scroll).
- **`initKeyboardEvent`'s fifth argument is `keyIdentifier`, not `key`.** A
  value in the fifth position is converted as a string and refused like any
  other argument if it cannot be, but the method never sets `key` from it: the
  `key` of the event is the same after the call as before.

**Also found, and not part of this finding.** `offsetX` on a target inside a
positioned element reads the page coordinate in this engine (130) and the
target's padding-edge coordinate in Chromium (10). It has the same origin
commit, `5c319ff48`, which wrote it as an alias of `clientX`. It is open and is
not fixed here.
