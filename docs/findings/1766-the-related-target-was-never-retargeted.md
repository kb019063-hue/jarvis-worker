# The related target was never retargeted

**Finding 1766.** A dispatch retargets `target` into each listener's tree and
left `relatedTarget` as the node it was handed. Nothing leaks while the two are
in one tree, which is nearly every page, and the difference appears the moment a
focus, a `mouseover` or a `mouseout` crosses into or out of a shadow tree:

```html
<div id="host"></div><input id="lightInput">
<script>
var root = host.attachShadow({ mode: 'closed' });
root.innerHTML = "<input id='shadowInput'>";
root.getElementById('shadowInput').focus();
window.addEventListener('focus', e => out(e.relatedTarget), true);
lightInput.focus();
// Chromium 158: DIV#host. Here: INPUT#shadowInput -- the closed tree's node.
</script>
```

The closed tree exists to keep that node out of reach, and `relatedTarget` was
the way around it. `dom/events/shadow-relatedTarget.html` asks the same thing
twice — at the window ("at capturing phase, at window object") and at the target
— and this engine answered `INPUT#shadowInput` to both.

Two things the measurement settled that the sentence "retarget `relatedTarget`"
leaves open:

- **Against what it is retargeted.** DOM retargets it against the *struct's
  shadow-adjusted target* — the same node the listener sees as `target` — and not
  against the listening node. The two agree everywhere the node is one the walk
  reached, and the struct is the one that is written down, so `entry.target` is
  the value to pass. A window struct carries the last shadow-adjusted target and
  so needs no special case.
- **What is left afterwards.** The last struct a dispatch reached keeps its
  answer: after a `mouseover` targeted at a light node with a closed tree's node
  as `relatedTarget`, Chromium 158 reads `DIV#host` from the event object, not
  the node that was handed to the constructor. `target` behaves this way already
  (`state.target = path.back().target`), so `relatedTarget` is set per struct and
  not put back.

The wider lesson: a value that crosses a tree boundary is not one of the event's
own fields. `target` was moved out of the field table and into a per-dispatch
value for exactly this reason; `relatedTarget` is the second of those, and the
next retargeted member (`offsetX`, `offsetY`) will be the third — see the
finding's own "still open" in the task.
