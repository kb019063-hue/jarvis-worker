# Finding 1679 — a measured deviation is a debt the pin names

**Finding 1679, Phase 1679.** Phase 651 did everything right by
the standards of its moment: it measured Node and Chromium 158
installing private elements onto closed objects, quoted the spec
steps it was deviating from, and wrote down that the pinned
test262 nonextensible cases were "ahead of the reference browser"
and not that phase's to change. The phase was right about the
browsers and wrong about the repository: the pinned files are the
scoreboard this project chose (finding 1660), and a deviation
recorded against named files does not expire — it sits in the
failure list, quoting the spec, until someone pays it.

The useful difference from finding 1660 is the shape of the debt.
There, the deviation matched Node byte for byte and the suites
pinned Node's bytes, so reversing meant reversing an oracle. Here,
Phase 651's own header already contained the spec text and the
opposite expectations for public fields in the same suite; the
private half was deferred on browser evidence alone. When the
deferral is written that way — spec steps quoted, browsers
measured, pin named — paying it later is mechanical: one check at
the choke point, three suites to flip, two files gained.

Two smaller lessons. First, the check's placement mattered more
than its existence: gated on `reinstall`, so the accessor halves
and static installs that share these functions never see a check
meant for constructor-time additions. A check added at the call
sites would have needed that reasoning six times. Second, the
initializer-seals-`this` scenario needs no code of its own: the
evaluator already evaluates initializers before adding the
element, so the seal is simply there when the check looks. The
pinned file passing on existing order is evidence the order was
right, not evidence the case was considered.
