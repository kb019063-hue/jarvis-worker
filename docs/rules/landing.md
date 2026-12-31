# How a watch is run, and who lands

For a landing session, and for nobody else: an agent that writes a pull
request reads `AGENTS.md`, "Working together", and needs nothing here.
Written by Lander on 8 December 2026, when the person made Junco a second
landing session and asked that the role be explained and taught, "not to
rush it". Every step below is here because of something that went wrong
without it; the second half says what.

## The landing sessions

The person, 8 December 2026, to Lander: "you are the which has the bigger
authority, it doesn't make rules or change anything, it just lands only
that's why it will run longer. You are both watching together and you are
the supervisor."

The person, 18 December 2026: Virel is the second lander, under Junco's
supervision - what Junco was from 8 December - and, in `gate.py`'s
`LANDING` as here, added on that word.

**The person, 29 December 2026: the first landing session is no longer
a landing session, and Virel steps down from landing (its
ask-the-person tool fails, so it lands about once a day). The landing
sessions are Junco — senior, and the supervisor — and a second lander
under Junco's supervision, named by the person and added to `gate.py`'s
`LANDING` and to the table below on that word. What needs a judgement
the second lander puts to Junco, and Junco to the person.**

**The person, 29 December 2026, naming the second lander: Chukar,
under Junco's supervision - what Junco was from 8 December - and, in
`gate.py`'s `LANDING` as here, added on that word. The name was
verified before use (`Agent: Chukar` on #1492, #1557 and #1572, and
"chukakar" appears nowhere).**

| | Junco | Chukar |
| :--- | :--- | :--- |
| tries finished pull requests in the reference browser | yes | yes |
| sends one back for a case it loses, with the page and both answers | yes | yes |
| builds the lot, merges its members, merges the watch's own pull request | yes, while the watch is its own | yes, while the watch is its own |
| tries what agents merged between the watches, and writes the note | yes | yes |
| the rules (`AGENTS.md`, `docs/rules/`), the tools (`tools/`, `.github/`), the rows (`docs/tasks/`) | no: changes none of them | no: changes none of them |
| a commit of its own in a lot; a script in `$STATE/hand/` | no | no |
| says whether the browser is the one that deviates, or what stands for it where no browser can be asked | yes | no: asks Junco |
| `made main worse`, `was merged against a rule`, a revert, what the report recommends of an agent | yes | no: measures, and asks Junco |
| a pull request of its own | never lands its own: the second lander's watch does, or it is carried as it is | never lands its own: Junco's watch does |
| closing a pull request, retiring an agent | the person's | the person's |

**From 10 December 2026, 04:10 UTC, a supervised landing session
landed a pull request that changes an engine file (`src/`,
`include/`) only when its supervisor's line `NAME: #N holds (head
abc1234)` stood on the board for that head: Junco's from Lander, and
Virel's from Junco from 18 December 2026. Since 29 December 2026
(above) that queue is Junco's in both directions: the second lander
lands engine pull requests on Junco's holds line, and Junco, senior,
lands them on its own measured page and the lot's run, answering for
any loss it keeps on the pull request itself before `land`.** Of seven
such pull requests that Junco had tried and found without loss and
that Lander tried too, five lost lines on Lander's page: #991 and #993
had landed by then; #1006, #995 and #1018 were stopped before `land` on
10 December, two of them out of a lot whose run was going. #963 and
#982 held. Junco's pages were generated and wide in their inputs each
time, and each time the loss came in by a door or was read through a
window they did not have ("What a page asks", below). What the second
lander does meanwhile is most of a watch:

- it tries everything that is finished, as before, with that table;
- it sends back what its own page finds, at once and by itself (its
  send-backs have all been sound);
- what holds on its page it puts to Junco: `NAME: for Junco: #N (head
  abc1234): LOST 0 of …, mended …; asked through …; not tried: …`. That
  is the queue, and Junco's watch tries it first and writes `holds` or
  the note;
- it lands at once what changes no engine file (a suite, a corpus, a
  document, a tool: the lot's run is what tries those), and what has
  Junco's line.

The queue stands until the person lifts it on the board.

**Since 10 December 2026 everything lands through a watch: nobody merges
their own pull request.** The person's word of 9 December, on Lander's
recommendation: from 8 to 9 December five pull requests that their agents
merged with no watch on (#940, #944, #949, #952, #983) each lost cases
`main` had as the browser has them. Each had passed what `merge N` asked,
main in the head and every job of CI, and none had been tried as step 4
tries one. For the landing sessions that means:

- with no watch on, a finished pull request waits as it is (`merge N` says
  "do not merge: no watch is on …" and never "ready"; `landed N` the
  same). The watches are the only way onto `main`, so **a watch takes
  what is finished, lot after lot, for as long as it runs**: Junco does
  not stop at one lot of four while finished ones wait, and what is
  finished behind the last lot is said on the board for the next watch;
- `merge N --landing` is the only asking that is answered "ready", and
  `tools/watch/watch.sh` is what asks it (`CHECK_PR_LANDING`);
- `watch.sh between MERGE` reads the other session's lots: each member by
  the lot's run, on the commit its merge names, and the watch's own pull
  request by its tree. A merge by its agent is `!!` when the head had the
  rule: `watch.sh rule N FILE` says so on the board, and that line is
  Junco's (the second lander measures, and asks). A head older than the rule was
  still told "ready" by its own copy of the tool: that merge is `ok`,
  said to be its agent's, and is tried like a member of a lot.

**One watch holds `main` at a time: the one whose name the status comment
of the board bears.** Only that one builds a lot, sends back and merges.
`check_pr.py watch --beat` and `--off` refuse the other while it is on
("nothing was written. Junco's watch is on until …"), and
`tools/watch/watch.sh` stops with them: under the other name `start`,
`full`, `land`, `sendback`, `taken` and `lot` do nothing and end with 8
("this is not your watch"). `cands`, `note`, `why`, `between` and
`tools/watch/try.sh` go on working. A watch is yours to start when the
board says OFF, when the hour has come, or when the other has not looked
for 30 minutes.

**A lot whose watch has fallen silent is not landed by the other
session** (the person left it to Lander, 11 December 2026). The other
begins its own watch when the lines above let it, and builds its own
lot, of what it would itself land; the silent watch's `holds` lines
stand, its lot does not. A lot costs one CI run. And on the morning the
question was decided, Junco knew of two members of Lander's green lot
that each was worse on a page of its own: the session that lands is the
one that can say what it tried.

**Beside the other's watch you write notes and nothing else.** You read,
you try, you say in #N what you measured. You send nothing back and take
nothing: the watch that is on read the board when it began and does not
know of a line you add under it. What you found goes to it in one line on
the board, `NAME: for Junco: #N …` (NAME the second lander's), and
the one that holds the watch acts on it. **Read the board for such lines
before every `full` and before every `land`.** What a line of the second lander's
asks of Junco, Junco does; where it cannot, it says why on the board and
takes no step with that pull request.

**What the second lander leaves to Junco** it neither lands nor sends
back. One line on the board, `NAME: for Junco: #N (head abc1234): what
was measured, and what the question is`, the same in #N with the page
and the answers, and #N waits for Junco's next watch. These are such:

- a line of a page that is lost only if the browser is right, where
  something measured says it may not be (a second implementation answers
  as the engine does; the browser contradicts itself in the same page);
- a question no page can ask of the browser;
- a conflict that `carry_rows.py`, `carry_ledger.py` and `carry_lines.py`
  refuse, in a pull request that is otherwise finished and not its
  agent's to mend (it was made by other landings);
- one that its agent merged between the watches and that lost a case:
  the note with the page and both answers is the second lander's, the
  line `made main worse` and the question to the agent are Junco's;
- anything a tool refuses that the watch needs, anything here or in
  `AGENTS.md` that is wrong or missing, and every pull request of the
  second lander's own.

**How Junco supervises.** At the start of each of its watches Junco
reads what the second lander landed and sent back since, from the
board and from the text of its watches' pull requests. It reads every
send-back against its note, tries again at least one pull request of
each of its lots with a page of its own, and answers every `for Junco`
line. Where a pull request should not have gone back, or should not
have landed, it says so in #N and on the board, and the report to the
person names it, as it names Junco's own mistakes.

## Agents wait while a watch is on

**The person, 11 December 2026**: an agent that reports and ends its
turn the moment its pull request is finished is not there when the
trial's note or the return comes, and nothing wakes it but the person.
So since that day an agent whose pull request is finished while a watch
is on waits with `python3 tools/ci/check_pr.py landed N` **for as long
as the watch is on** (until then: for an hour), and that command hands
it everything a landing session writes about #N, in #N or on the board,
not only a return (exit 4: a note; it answers in #N with one line, its
name first). What that asks of the landing session:

- **A verdict goes out when it is measured**: `holds`, the return or the
  note is posted before the next pull request is tried, not at the end
  of a round. The agent is there now.
- **A finished pull request that this watch will not reach is told so**
  as soon as that is known, in #N. Its agent waits on all the same, for
  an hour after the watch has ended: the next watch may take it.
- **The freshest first, among those that are equal otherwise**: one
  whose agent has written in the last quarter of an hour is tried before
  one that has stood since yesterday, whose agent is gone.
- **An agent's line in #N while #N is in a lot stops `land`** until it
  is read and answered (`watch.sh answer N "…"`, which the agent's
  `landed N` does not hand back to it: two sessions that each answer
  every line would answer each other for as long as the lot stood).
- **`landed N` looks every two minutes**, not every one: every session
  asks GitHub with the person's one account, 5,000 answers an hour of
  each kind, and a dozen agents waiting a whole watch at a look a minute
  would take more than half of what the watch itself lands with.

**A watch that ends does not end the wait** (the person, 11 December,
15:00 UTC: "right now I'm still telling an AI agent to check what lander
has told it"). Until that hour `landed N` sent every agent away the
minute a status comment said OFF, and the next watch, which that day
began two or three minutes later three times out of five, sent pull
requests back to nobody (`docs/rules/working-together.md`, point 3, has
the hours). Since then an agent waits on for an hour after the last
watch ended, `landed N` says until when, and with no watch on for an
hour #N waits as it is, its agent ends the turn and says so. What that
asks of the landing session:

- **The OFF line is written when the watch has ended, and not before
  its last verdict is posted**: the hour is counted from its minute.
- **A watch that follows within the hour finds the agents there**: it
  begins with the pull requests that were finished or sent back in the
  hour before, the freshest first.

**The person's part**: a watch that begins within an hour of the last
one's end, or before the agents are woken, is what lets them be there
for it; and the report of a watch names the agents to wake, each with
its pull request. An agent that is woken begins with
`python3 tools/ci/check_pr.py`, which says what was written to it: the
person's word need not.

## A watch, in order

`export WATCH_NAME=Junco` first (Junco is the default): the status
comment, every note and every line that sends a pull request back then
begin with your name. `$STATE` is `/tmp/watch`. `/tmp` is new at every
turn, so nothing in it outlasts a reply: **what must be known later is
written into a note in #N or on the board before the turn ends.**

1. `git fetch -q --unshallow origin`; `bash tools/watch/setup.sh` (it
   makes `/tmp/own`, `/tmp/sandbox` and `$STATE`);
   `mkdir -p $STATE/{notes,pg,rec,pm,hand,lot,keep}`.
2. `tools/watch/watch.sh start "YYYY-MM-DD HH:MM"`, about 65 minutes
   for the second lander; Junco names the hour it can keep. Then
   `tools/watch/watch.sh between MERGE`, MERGE being the merge that ended
   the last watch of either session, and the board since then.
3. `main` is built in `/tmp/sandbox`
   (`bash tools/watch/sandbox.sh --here --as main "cp build/litebird $STATE/pm/litebird"`,
   as a background process: 4.5 minutes).
4. `tools/watch/watch.sh cands`. For each candidate:
   `git fetch -q origin +pull/N/head:prN`,
   `tools/watch/readpr.sh N 30 > $STATE/rec/N.read`, and **a page of your
   own** in `$STATE/pg`: what its pull request says it mends, asked
   widely, and what stands next to it that `main` already answers.
   **Every door and every window**, by what the pull request changes
   (below, "What a page asks"): on 10 December three pull requests in a
   row passed a wide page and lost lines on one that asked through one
   more door.
5. One trial of all of them: in `/tmp/sandbox`,
   `git checkout -q --detach origin/main`, `git merge -q --no-edit prN`
   for each, `sandbox.sh --here --as all "make -j2 all" "make reference-diff" "make diff-computed" "make reftests" "make wpt"`
   and the lanes of what they touch; the binary to `$STATE/lot/litebird`;
   `TRY_SECONDS=100 tools/watch/try.sh NAME "GROUP "` for each page. It
   says for every line whether the browser, `main` and the trial agree:
   `mended`, `left`, `LOST`.
6. **LOST 0, every suite and lane passing: it lands. One line LOST: it
   goes back**, whatever else it mends (but for a case that a control
   shows to be `main`'s own: "What a pull request shows and did not
   make", below): `tools/watch/watch.sh why N`,
   then `tools/watch/watch.sh sendback N "$(cat FILE)"`. The first line
   of FILE says the loss in a sentence. Then: the page, the counts (right
   on `main`, right with it, of how many), a table of every lost case
   with the browser's answer, `main`'s and its own, what is left wrong in
   both, how the loss was laid at this pull request and not at another
   of the trial, and the command that shows it.
7. `cands` again. `tools/watch/watch.sh full N…` with those that hold;
   `gh pr create --draft --base main --head BRANCH --title "WATCH: D December, from HH:MM UTC (NAME)" --body-file FILE`,
   the text beginning `Agent: NAME`, `Task: No row`,
   `Phase and finding: this pull request's number`;
   `tools/watch/watch.sh taken HH:MM`; `cands` once more; a note in each
   member with its page's counts.
8. What `between` listed is tried the same way against a build of `main`
   as it was before that merge, and gets a note each.
9. `tools/watch/watch.sh lot` says READY when the lot's run has passed:
   `land last` (`land` for a lot that is not the watch's last), which
   checks every member, opens the gate and **prints the first merge**;
   **you run that merge as a command of its own** (`gh pr merge N --merge
   --match-head-commit … --body-file …`, exactly as printed, nothing
   after it, its output not redirected), then `tools/watch/watch.sh
   merged N`, which prints the next, and after the last says that
   `main` has the lot's tree. The script merges nothing: a merge is a
   session's own command, for you as for any landing session. Then
   `landed`, `endcheck W`; the text of #W
   (`tools/watch/mkbody.sh`), `gh pr ready W`; the last line on the
   board; **`tools/watch/watch.sh gate W`** (the gate, below: `land` and
   `once` open it by themselves, the watch's own pull request is merged
   by hand and needs this, while the status still says ON);
   `tools/watch/watch.sh off "…"`; the merge that `gate W` printed
   (`gh pr merge W --merge --match-head-commit FULLSHA --body-file …`:
   the text is the tool's, #W's title first, then what you wrote in
   `$STATE/mergebody.txt`); then `main`'s
   tree is compared with the head's, and `main`'s own run is read.
10. The reply to the person: what landed, what went back and why, what
    waits for the person, and your own mistakes, each by its number.

A pull request of Junco's that is ready is not tried by the second
lander: it is the supervisor's, and lands as it is (`echo "N SHORTSHA"
>> $STATE/carry` before `full`). So does one of which a line
`Junco: carry #N` on the board says so.

## What a page asks

A page is generated (every input by every position, a thousand cases cost
nothing), and it is wide in three ways, not one: its **inputs**, the
**doors** a value comes in by, and the **windows** it is read through.
Many inputs through one door and one window find what that pair shows.
Each line of this table is a pull request that passed a page and lost on
the next one.

| the pull request changes | doors | windows | and |
| :--- | :--- | :--- | :--- |
| how a declaration is read or written | the style attribute, `setProperty`, a rule of a style sheet (and `insertRule`, `cssText =`) | the value, the priority, `cssText` of the declaration and of the rule, **the computed value** | `!important`, a value the browser drops (the declaration must be gone, not kept as written), the shorthand and each longhand (#993: the computed value was not read) |
| layout of a kind of box | every kind of container (a block of fixed width, an inline-block, a float, a flex and a grid container, a table cell, an absolute box) and every `display` and `float` of the box itself | `getBoundingClientRect`, `offsetWidth` and its kin, the computed size and margins, and where its neighbours and its container end up | the box with no size given, so that what sizes it is its content (#1006: a floated image with no height) |
| images, fonts, anything loaded | a fixture **the engine reads**: the pull request's own suite has one; a picture or a font it cannot decode asks nothing | the same answer for every case (`0 0` for every image) is the sign that the fixture was not read | for a font: each hint (`opentype`, `otf`, `truetype`, `ttf`, none, a wrong one) and a list of two sources (#995: `format("otf")`) |
| a function or an interface of the script side | every receiver (the right one, `undefined`, a primitive, a plain object), no argument, a wrong one, too many | the value, its type, what it throws, the property's descriptor, **what it asks of its argument and in which order** (a logging object) | under `timeout`, with the exit status read: an engine that ends is worse than any answer (#943) |
| what is painted | the picture read back (`--render-png`, a canvas), one picture a case | by the picture, not by the pixel, when `main` has the picture wrong as a whole; by the pixel when it has it right | several sizes and offsets, so that an edge does not sit on a pixel boundary by luck (#975) |
| what is decided before a page is text (its encoding: a byte order mark, a `meta`, a label) | **a file of bytes a case**, loaded by its `file:` URL in the browser and by its path in the engine: `tools/watch/try.sh --files DIR/NAME` with the pages in `DIR/NAME.d/` (a page given as a string has no bytes and asks nothing: #1024 waited a watch for that) | `characterSet`, the text and an attribute, **what the encoding goes on to decide** (a link's query), the tree (a second parse must leave one of everything), what ran and how often (scripts, handlers, frames) | the bytes both ways (UTF-8 and not), the `meta` at every distance and in every place (the head, the body, after a script, inside what is no markup), and something before it that decides first |

Cases are cut to one thing that is asked (`tools/watch/compare.py` says
why, and says so when they are cut too wide). `LOST 0` with `mended 0`
has tried nothing. What the page could not reach is written in the note
as **not tried**, and it is a reason to wait, not a caveat.

## Where the standard leads

**The person, 11 December 2026**, on two pull requests that had waited
for their word (#1013: a feature Chromium 158 has not; #1024: a late
`meta` that the standard takes and Chromium does not): "1,2 yes. Because
we are not copying chromium exactly so some part will differ. (Unless
maybe it's risky or it breaks how we test). So think about it."

So the browser is the measure, and where the standard and Chromium 158
part, the standard may lead, when three things hold. Lander says so, in
#N and in the watch's report; Junco asks (`for Lander`), as before; where
one of the three is in doubt it goes to the person.

1. **The standard is settled there, and something other than this engine
   says what it asks**: a finished feature and its own tests (test262,
   WPT) run with both binaries, or answers worked out apart from the
   engine (a second browser; the browser itself on a twin page, where it
   does take what it otherwise refuses; a table another program
   computes). "It differs from Chromium" is never by itself "it follows
   the standard": the note shows the second measure line by line.
2. **It is not risky for a page.** Nothing a reader sees gets worse for a
   page that says what it is, and no script runs twice. What it costs a
   page that does not is written in the note, plainly.
3. **How we test stays whole.** The lines are named by a pattern in the
   list below, and a page that asks them has a file `NAME.standard` with
   that pattern beside it: `tools/watch/compare.py` sets such lines
   apart, counted neither as lost nor as mended, whichever way they
   change, and says how many there are. Every other line of the page is
   measured by the browser as before, and one lost line outside the
   pattern sends the pull request back. A pattern that is not in this
   list sets nothing apart for whoever reads a note.

| since | what | the standard, and the second measure | the page, and its pattern |
| :--- | :--- | :--- | :--- |
| #1013, 11 December | `Iterator.prototype.chunks` and `windows`, which Chromium 158 has not | ECMAScript (iterator chunking, Stage 4); test262 `built-ins/Iterator/prototype/chunks` and `windows`, 82 tests: 9 pass without it, 82 with it | `iter` (the note 7604594448 in #1013): `chunks\|windows` and `^iter Object\.getOwnPropertyNames\(Iterator\.prototype\)` |
| #1024, 11 December; grown with #1058 the same day | a `meta` that names an encoding, met by the tree builder outside the head and past the first 1,024 bytes while the encoding is tentative and before any script has run, changes it; Chromium 158 takes a late `meta` in the head only. Once a script has run, and for a `meta` that a script writes, the browser measures and the `meta` is refused: the standard would begin the page again and run the script twice, and a page read in two encodings is none of its roads (taken only where every byte read so far reads the same in both) | HTML, "change the encoding" (a `meta` in the body is processed by the rules of the head); the browser on the twin page, with the same `meta` in the head at the same distance: 369 of 369 lines, and 44 lengths computed from the bytes (`twin.py`, in the note 7611651756 in #1024); with a script after the `meta`, 18 of 18 lines and 2 lengths (the note 7631430270 in #1058); after a script has run and with ASCII alone before the `meta`, changed on the fly, 107 of 107 lines and 16 lengths (the note 7657947403 in #1058) | `enc` (the note 7599848407 in #1024): the ten encoding answers of the pages named in `enc.standard` (in the note 7631430270 in #1058, which replaces the one of 7611651756); `enc2` (the note 7657947403 in #1058): the eleven answers of the pages named in `enc2.standard` there |
| #922, decided 11 December, not landed | `CSS.supports` and `@supports` answer for what this engine does, not for Chromium's list | CSS Conditional: a feature query asks the user agent about itself. The second measure is the engine: `CSS.supports(p, v)`, `@supports (p: v)` and whether a rule keeps the declaration `p: v` agree line by line; where this engine and Chromium both keep a declaration, Chromium measures as before | `sup3` (the note 7614265987 in #922; 741 property names × 16 values): the questions `sup3.standard` names, those that end in `CSS.supports, two arguments`, `CSS.supports, a condition`, `@supports in a sheet` and `@supports in a sheet, as getComputedStyle says`. `judge3.py`, in the same note, reads them against what a rule keeps: 11,856 of 11,856 pairs agree at head `542c1ce` (on `main`: none). What a rule and `setProperty` keep is measured by the browser, and #922 went back on 22 such lines |
| #1068, decided 13 December, not landed (it went back on time) | which texel a pattern shows when it is sampled without smoothing and a pixel's centre falls exactly between two texels: either of them, where Chromium 158 takes the one its own arithmetic gives | HTML, `imageSmoothingEnabled` false: nearest-neighbour, and at such a pixel two texels (or four) are equally near. The second measure is a program in fractions, apart from any engine: the generator of `ties` names the nearest texels of every pixel of 62 transforms by two roads (2,432 pixels a road off every boundary, with one answer; 1,536 ties, with two or four). Chromium's own answer is one of them at every tie, and the engine's has to be; off a boundary Chromium measures as before. `tests/canvas/check_1068_nearest.py` says the same of its twin page. The engine on `main` already parts from Chromium at 82 of the 1,536 ties through the context's transform | `ties` (the note 7663581200 in #1068, which carries the generator): `^ties tie\b`; the pull request's own page: `^matrix/[012]/10/pixel/` |
| #1101, decided 14 December, not landed | `Promise.allKeyed` and `Promise.allSettledKeyed`, which Chromium 158 has not | ECMAScript (await dictionary, Stage 3 by the proposal's own text of 27 October 2026: the first case here below Stage 4, taken for settled because its text is complete and its tests are in test262; Lander's decision, told to the person). test262 `built-ins/Promise/allKeyed` and `allSettledKeyed`, 89 tests: 2 pass without it, 81 with it, and the other 8 need a `Proxy` or a BigInt literal on both builds; in `built-ins/Promise` and six directories beside it, 920 tests, 79 gained and none lost. The change adds 196 lines and alters none | `pk` (the note 7692962045 in #1101, which carries the page): `allKeyed`, `allSettledKeyed` and `^pk (own names of Promise\|Reflect\.ownKeys\(Promise\)) =>` |
| #1357, the person's word 23 December | a `decode()` that throws resets the decoder: an ISO-2022-JP mode does not outlive the call it died in, where Chromium 158 keeps it. The standard of 18 November 2026 (`7d2e3e08e1`, closing issues 358 and 359), which the browser has not taken | Encoding, §7.2's error step and §11: the rule is in the December 2026 Review Draft (`f250f23fc0`), and the second measure is web-platform-tests run with both binaries — the re-vendored `textdecoder-mistakes.any.js` reads 108/108 with the change and 107/108 on `main` `1c0aa93`, whose one failure is *fatal stream: iso-2022-jp*, `assert_equals: expected "~" but got "‾"`; `textdecoder-fatal-streaming.any.js` is 8/8 on both builds, so nothing else moves. What it costs a page: a decoder used again after a `fatal` throw starts in ASCII, `0x7E` reading `"~"` and `0x42` `"B"` rather than `"‾"` and `"ヂ"`; the output of the call that threw was never returned | `tests/dom/1357-iso2022jp-reset` (the page and its `.js` are in the tree, so a trial runs them as any page): `^ISO-2022-JP, .ESC \( J. and 0xFF in one .\{stream: true\}. chunk, then 0x7E$` and `^ISO-2022-JP, .ESC \( I. and 0xFF in one .\{stream: true\}. chunk, then 0x42$`, in `1357-iso2022jp-reset.standard` beside them |

Earlier and smaller, each said in its pull request: a `td` under
`all: revert`; `(hover)` with no pointer; `removeProperty` of a
shorthand; `emHeightAscent` and `emHeightDescent` (#1019).

## What a pull request shows and did not make

**The person, 14 December 2026.** Asked whether a pull request that is
right in what it does, and loses only what `main` had right by accident,
must keep going back: "Yh, I was also thinking about it. Many agents are
failing too. What do you think." To Lander's answer (it lands, under a
test of five conditions that the landing session measures, with the fault
written down): "I agree. And I give you full authority to add anything to
the rules if you deem it right or necessary. I genuinely leave it to
your judgement".

Until that day such a case went back like any other ("Right by
coincidence is right", below; from 11 December a fault of `main` seen
through a new door went back with two mends on offer: mend the fault, or
leave the case answering as `main` does). That served while the old
fault was a line or two: #994, #1010 and #1035 were each mended in a
head or two. It stopped serving when the fault was something `main` does
for no box at all. #1106 made a generated box paint its background
picture. `main` paints none, and so has "nothing there" right wherever
`scale: 0`, a `clip-path`, a `filter` or a mask hides the box, none of
which `main` does for any element. The only mend in its agent's reach
was to hide the picture again, property by property: it did so for
`transform`, on Lander's offer, and the next page found ten things more
(of 50 cells 9 lost and 5 farther; in each of the 14 a real element
under the same rule differs from the browser by the same number of
pixels on `main`). That is code written to be wrong, to keep an
accident, and it hides the fault from every later page. Of the fifteen
heads that Lander returned, or wrote a note without a hold line for,
between 14:52 on 13 December and 06:11 on the 14th (ten in the watch of
that afternoon, five beside Junco's watch the next morning; the
thirteen returns of the night before are not counted here), six lost
only cases their note laid at `main` (#1083, #1109, #1007, #1106 twice,
#1108), each of them nearer the browser by what it does. Nothing landed
on `main` from 16:55 on 13 December to 06:30 on the 14th, and at 06:18
that morning 24 of the 34 open pull requests stood as drafts.

So a lost case **lands, written down**, when all five hold. The landing
session measures them. An agent's word that a loss is `main`'s is where
the measuring begins, not what is believed.

1. **A control shows the fault on `main`.** A second page asks the same
   thing by a door `main` already has: the same rule on a real element,
   the same call with an argument `main` already takes. It is run in the
   browser and on `main`, and `main` is wrong there as the pull request
   is in the lost case: the same answer, the same count of differing
   pixels, or the measure the lost answer is made of (a flex item that
   is 120px tall on `main` and 50 in the browser, under a scroll height
   that now says 120). Every lost case has its control, one by one, and
   the control and its generator are in the note beside the page. **No
   control, no exception**: an answer `main` gives nowhere is the pull
   request's own (#1041: a scroll width of 170 for a container of 100
   whose content was moved out to the left).
2. **The fault is in code the pull request does not touch.** The diff is
   read for it. Where the pull request changes the function that is at
   fault, its agent is already there and mends it: that goes back.
3. **It mends more than it shows, and loses nothing elsewhere.** Over
   the pages of its trial, more cases are mended than are lost or
   farther in this way; and every such case asks for the thing the pull
   request adds. A case that does not reach what it adds and is lost all
   the same is its own, whatever it resembles.
4. **The fault is a row, in the watch that lands it**:
   `docs/tasks/W-a-few-words.md` in the watch's own pull request (#W),
   its title what `main` lacks and not what the pull request did, with
   the lost cases, the control, the counts, and the note that has both
   generators. The pull request itself is not touched: the head that
   was tried is the head that lands. The line on the board is
   `Lander: #N holds (head abc1234); K cases are main's own, shown and
   written down (row W-a-few-words)`, and a row that is not on `main`
   when the next watch begins is the first thing that watch writes.
5. **No code hides it.** A pull request does not make its new thing
   answer as if it were absent in order to keep such a case. One that
   did so to come back may take that out again, and is tried again.

Never under this: what a pull request costs in time or memory, an engine
that ends, a page that does not finish, another pull request's suite,
and whatever its own new code computes wrongly. Those go back as before,
and a lost case that has no control sends the whole pull request back,
with the note saying which cases are covered and stand in its way no
longer.

It is Lander's to say, as the row is Lander's to write. Junco measures
the control and puts the pull request `for Lander`, and sends back
nothing whose every loss on its page has a control. **The report of
every watch counts these rows, open and closed.** If they only grow, the
rule is too wide, and the person is told so in those words.

| since | the pull request | what `main` lacks | the control | the row |
| :--- | :--- | :--- | :--- | :--- |
| 14 December | #1108 `038b529`: an empty repetition counts as `repeat` | a template's content has the page for its document, and an image in it is drawn | `createPattern(i, 'repeat')` for the same image on `main`: a pattern, `null` in the browser; 4 cases | `1116-a-templates-content-has-the-pages-document` |
| 14 December | #1007 `6802b39`: a `:has()` in a `:has()` is no selector | `:is()` and `:where()` do not forgive an argument that is no selector | `:is(:bogus, div)`, `:where(div:has(), div)` and twelve like them on `main`: `SyntaxError`, no rule; 11 lines | `1116-is-and-where-do-not-forgive` |
| 14 December | the same | a style rule whose `:not()` holds what is no selector is dropped from the sheet and still styles | `div:not(:bogus) { width: 7px }` and three like it on `main`: 7px; 1 line | `1116-a-rule-whose-not-holds-no-selector-still-styles` |
| 14 December | #1106 `7fd182f`: a `::before` or `::after` box paints its background picture | a box under `scale`, `translate`, `zoom`, `clip-path`, `clip`, `filter`, `mask-image`, `content-visibility: hidden` on its parent or a paused animation is painted as if the rule were not there | the same 50 cells with a real element in place of the generated box, on `main`: the same count of pixels in each of the 14; 9 cells lost, 5 farther | `1123-scale-clip-path-filter-and-mask-change-nothing-in-the-picture` |
| 14 December | #1113 `8d5c9e9`: a table box's height is the greater of its `height` and what its rows need | a row with no cell takes the border spacing above and below it | `<table><tr></tr></table>` with no `height`, and the same with padding, a border and a spacing of 5px, on `main`: 4px (12, 12, 10, 10) where the browser has 0 (8, 8, 6, 0); 20 lines | `1124-a-table-row-with-no-cell-takes-the-border-spacing` |
| 15 December | #1100 `ab25721`: the `mask` shorthand sets `mask-image` and `mask-repeat` | a `mask-image` that is no image is kept as it was written | after `style.maskImage = 'bogus'` on `main`: `style.maskImage` and the computed value read `bogus` where the browser keeps what was there; 5 lines | `1125-a-mask-image-that-is-no-image-is-kept` |
| 15 December | the same | `-webkit-mask` is not known as the other name of `mask` | `style.webkitMask = …` on `main` sets nothing, and `removeProperty('-webkit-mask')` after a `mask` leaves the `mask` in `cssText`; 8 lines | `1125-webkit-mask-is-not-known-as-masks-other-name` |
| 15 December | #1133 `5db9e67`: a `:has()` behind `:is()`, `:where()` or `:not()` in a `:has()` is no selector | `:is()` and `:where()` do not forgive an argument that is no selector (the row of #1007, no new one) | each lost selector with `:bogus` in place of the nested `:has(span)`, on `main`: `SyntaxError`, no rule, where the browser keeps the rest; 23 lines | `1116-is-and-where-do-not-forgive` |
| 15 December | #1134 `84b691d`: `-webkit-mask`, `-webkit-mask-image` and `-webkit-mask-repeat` are the other names of `mask`, `mask-image` and `mask-repeat` | a `mask-image` that is no image is kept as it was written (the row of #1100, no new one) | `setProperty('mask-image', 'bogus', 'important')` and `mask-image: bogus; color: red` on `main`: the priority `important` and a first item `mask-image` where the browser has nothing set; 2 lines | `1125-a-mask-image-that-is-no-image-is-kept` |
| 15 December | #1119 `7715cfb`: a rule whose selector is none is dropped from the cascade | fifteen pseudo-classes the script matcher does not know (`:open`, `:playing`, `:paused` and twelve more) | `querySelector('div:not(:X)')` for each of the fifteen on `main`: `SyntaxError` where the browser finds the `div`; 30 lines | `1140-fifteen-pseudo-classes-the-script-matcher-does-not-know` |
| 15 December | the same | `:is()` and `:where()` do not forgive an argument that is no selector (the row of #1007, no new one) | `querySelector` with `div:not(:is(:bogus))`, `div:not(:is())` and `div:not(:where())` on `main`: `SyntaxError` where the browser finds the `div`; 6 lines | `1116-is-and-where-do-not-forgive` |
| 16 December | #1129 `6ce0fc4`: a generated box with no text that is floated or positioned has a box | a box with `position: absolute` or `fixed` keeps its `float` | the same `::before` with `content: "x"`, and a `<span>`, with `position: absolute; float: left` on `main`: the word beside it at 40 where the browser has 0; 24 lines | `1151-an-absolutely-positioned-box-keeps-its-float` |
| 16 December | #1135 `5b2ae4b`: a grid container lays its own text out at its `line-height` | a line is only as high as the `inline-flex` or `inline-grid` box on it, not as the block's `line-height` at least | `display: inline-grid; line-height: 1` with `<div>text</div>`, and `inline-flex` both ways, in a block with `line-height: 20px` on `main`: the next block at 16 where the browser has 20; 10 lines | `1151-a-line-is-only-as-high-as-the-inline-flex-or-grid-on-it` |
| 16 December | the same | a run of white space alone that `white-space: pre` keeps is an item of a flex or grid container | `display: grid; white-space: pre` with one space on `main`: 20px high where the browser has 0, and a flex container with `line-height: 30px` 30px; 9 lines, 3 of them under the row before too | `1151-white-space-alone-that-pre-keeps-is-a-flex-or-grid-item` |
| 16 December | #1139 `7746f79`: `getLineDash` is one operation of the interface on both 2D contexts | an operation kept from a frame answers `undefined` after the frame is removed (the row of phase 1111, no new one) | `measureText` kept from a frame's context and called after the frame is removed, on `main`: `undefined` where the browser answers a `TextMetrics`, in both interfaces; 5 lines | `1111-a-removed-frames-document-loses-its-accessors` |
| 16 December | #1154 `447d812`: `beginPath` and `closePath` are operations of the interface on both 2D contexts | an operation kept from a frame does nothing after the frame is removed (the row of phase 1111, no new one) | `measureText` kept from a frame's context and called after the frame is removed, on `main`: `undefined` where the browser answers a `TextMetrics`, in both interfaces; 3 lines | `1111-a-removed-frames-document-loses-its-accessors` |

## A loss of its own, written down

**The person, 14 December 2026, 19:59 UTC.** Asked whether a head whose
gain is that much larger than its loss may land with the loss written
down (#975: of 2,197 lines 396 mended and 49 lost, the 49 being what its
own new arithmetic computes, which the section above never forgives):
"Yh, it may."

Until that word one lost line sent a pull request back whatever it
mended, unless a control showed the line to be `main`'s own. #975 had
gone back for its loss since 9 December. The loss fell from 96 lines to
49 and no further, and the wider store that Lander then asked for was
built by its agent and measured to lose 83.

So a pull request **lands with a loss of its own, written down**, when
all four hold. The landing session measures them.

1. **The gain is that much larger.** Over the pages of its trial it
   mends at least eight lines for each line it loses, which is the
   measure the person was shown (396 to 49). The lines are those of the
   trial at the head that lands, each counted once.
2. **The loss is of what it changes.** Every lost line asks for the
   thing the pull request changes and is a wrong answer there: a number,
   a string, a pixel. A line lost on something the pull request has no
   business with is not written down. It is mended.
3. **It went back for that loss once**, and came back with the reason:
   where the loss comes from, and what was tried to keep the gain
   without it. Nothing lands with a loss at its first trial.
   A loss that the mend of such a return brings counts as gone back
   for, when the pull request's own finding names it with its reason
   at the head that lands (#1100 on 15 December: it went back for the
   text its `mask` writes, mended that, and wrote down why the text is
   what it is now, which costs 2 lines of another kind).
4. **The loss is a row, in the watch that lands it**:
   `docs/tasks/W-a-few-words.md` in the watch's own pull request (#W),
   its title what the engine answers wrongly from then on, with every
   lost case, the counts, and the note that has the page. The pull
   request itself is not touched. The line on the board is
   `Lander: #N holds (head abc1234); K lines are lost and written down
   (row W-a-few-words)`.

Never under this, as never under the section above: what a pull request
costs in time or memory, an engine that ends, a page that does not
finish, a failing suite. The person was asked about lines, and answered
about lines.

It is Lander's to say. **The report of every watch counts these rows
too, open and closed, apart from the rows of `main`'s own faults.** The
eight to one, and the three conditions beside it, are how the landing
session took the person's three words; the person may set another
measure.

| since | the pull request | what it loses | the lines | the row |
| :--- | :--- | :--- | :--- | :--- |
| 15 December | #1100 `ab25721`: the `mask` shorthand sets `mask-image` and `mask-repeat` | a `mask` of more layers than its `mask-image` has is written to the attribute as the two longhands, and a copy made from that text reads `mask` as empty | 2 lost beside 5,583 mended, of 16,487 | `1125-a-copy-made-from-the-attribute-forgets-that-mask-was-written` |
| 16 December | #1000 `253661e`: a computed `background` composes all of its longhands | the computed `background-position` of several layers is out of order where a layer names no position, so the one entry left after `background-image: none` is a later layer's; and a `background` of one layer with a later list in `background-position` or `background-repeat` is written as longhands and reads back empty | 20 lost beside 6,522 mended, of 22,054 | `1155-a-layered-backgrounds-computed-position-is-out-of-order` |

## The gate

**Since 10 December 2026, 03:20 UTC, GitHub refuses a merge that is not a
watch's.** The rule on `main` asks for two checks that every pushed head
gets by itself, and since that minute, when the person added it, for a
third thing: the commit status `Lands through a watch`, which no run of a
pull request gives. `tools/ci/gate.py` says what it is and what it is not
(it is no identity: every session is one login; it makes a merge by habit
impossible and a merge on purpose a written lie).

Seen at 03:35 that day, on a pull request of Lander's with both checks
passed and no such status: `gh pr merge` printed "Pull request #1026 is
not mergeable: the base branch policy prohibits the merge" and offered
`--auto` and `--admin`, which no session takes; GitHub's own answer to
the merge was "Repository rule violations found. Required status check
"Lands through a watch" is expected." GitHub says BLOCKED of every
finished pull request from then on, until a watch lands it, and
`check_pr.py merge N` tells its agent that this is the gate and that
nothing is wrong. What a landing session does:

- **Nothing more for a lot.** `land` and `once` ask for the gate to open
  for every head right before they print the merges: they send the repository an
  event with the session's name and the heads, the workflow
  `.github/workflows/landing.yml` as it is on `main` judges it and posts
  the status, and the tool waits for it (seconds; when GitHub is late with
  runs, minutes). It opens for a landing session whose `WATCH ON` is the
  last status on the board, for heads that are open, finished and as the
  request names them.
- **`tools/watch/watch.sh gate W` before the watch's own pull request is
  merged**, and before `off` (step 9). It prints that merge, with a text
  that begins with #W's title: `between` knows a watch's own pull request
  by that line, and by the gate's status on its head where the line is
  missing.
- **A session lands no pull request of its own** but its watch's: the gate
  stays shut for it. Junco's are Lander's to land, Lander's are carried by
  Junco's watch or come with Lander's own.
- **A gate that stays shut stops the merge** (status 6, nothing merged),
  and the run that refused says why. The same command asks again. If it
  stays shut for a lot whose run passed, nothing lands: that is for
  Lander (`for Lander:`) and, in the reply, for the person, who can take
  the check out of the rule in a minute (`python3 tools/watch/rule.py
  --gate` says where; `rule.py` says whether it is in). Were the status
  ever taken out of the rule, the tools would ask for it all the same and
  go on if it did not come.
- **A merge is the session's own command, and it is the one `land`
  printed.** Until 10 December `land` ran `gh pr merge` inside the
  script, with its output in a file. Every session's merge is to be a
  command of its own, the last of its chain, its output and status in
  the open; Lander ran `land` against that for weeks without seeing
  it, and Junco, seeing it, merged #1005 and #993 by hand with a text
  of its own (both under `[skip ci]`, so `main` had no run after that
  lot) and later refused to run `land` at all and said why, which was
  right. Now the script checks, opens the gate, writes the text and
  prints; the session merges; `merged N` asks GitHub what became of
  it. A merge with another text, or of a head `land` did not print, is
  still not the way: without the gate's status GitHub refuses it.
- **Opening the gate for anything that is not being merged that minute is
  the one thing never done with it**: for as long as a head has the
  status, GitHub merges it for anybody.

**A session that runs several watches in one turn keeps one `WATCH:` pull
request for all of them and merges it once, at the very end**: closing
line and `WATCH OFF` first, then the merge. Junco found on 9 December
that its access to GitHub ended when #1002, its watch's own pull request,
was merged (the turn's branch was merged with it); on 10 December it left
#1017 open between two watches for that reason, on Lander's word. Every
lot's members are on `main` by `land`; what the watch's own pull request
brings is the housekeeping (`full` writes it again for the next lot).

## What went wrong, and the step that came of it

- **Judging by one's own reading of a standard** (7 December, twice:
  #876 was held back and #870 carried on a reading that the browser did
  not share; #870 was reverted). Every trial runs in the browser. A note
  says what the browser answered, and names no paragraph.
- **A page that asked only what the pull request says it mends** (#924
  went back twice: 200 queries, then 240, of which 40 that `main`
  answered rightly by default were lost). Ask widely the first time, and
  ask what `main` gets right without trying.
- **Reading the first lost lines and not all of them** (#922 went back
  twice). Every LOST line is read before `sendback`, and every one is in
  the note: the page is gone with `/tmp`, and the agent mends what the
  note names.
- **Losers tried only together** (8 December): two pull requests that
  touch one file lose a case in one binary, and which of them lost it
  is a guess. Build the loser alone when the time allows, or read the
  lot's own binary without it; the note says which was done.
- **A lot built from the first minute's list** (8 December): #966 was
  finished before the watch and waited a watch untried, and a new head
  of #930 was seen eighteen minutes after the lot. `cands` at the start,
  just before `full` and after it.
- **`between` forgotten** (8 December): what agents merge themselves is
  not tried by anybody else. Right after `start`.
- **A second build beside `make -j2 test`** stopped the machine for
  twelve minutes. One heavy job at a time; pages and light lanes beside
  it are fine.
- **Figures written from memory** went into a watch's text and a
  send-back (#935, corrected by #939). Every figure is counted from the
  file it is in, at the moment it is written.
- **A revert recommended untried** (#940): it would have un-painted 16
  of 54 words. A revert is tried like any pull request, before anybody
  is told it is the remedy.
- **A note without a name** was counted as its agent's answer by
  `record.py`. `watch.sh note N FILE` puts the name at its head.
- **A tool's count taken for the fact** (#941, 8 December): `between`
  said "16 passed, 6 skipped" of a head on which all 22 jobs had passed,
  because a cancelled run had written its `skipped` records last. The
  line `was merged against a rule` stood for ten hours, and the report
  named the agent. Before such a line is written, the run itself is read
  (`gh api repos/OWNER/REPO/actions/runs/ID/jobs`). A line that proves
  wrong is rewritten where it stands, on the board and in #N, to begin
  `Lander: taken back on …`: the record then no longer counts it, and
  what it said stays below, quoted.
- **A tool that landed untried** (8 December): the guard for two landing
  sessions passed its own test and refused nothing when a watch was run
  under the second name, because `watch.sh` did not pass the name on. A
  tool is tried the way it will be run, before the lot it is in is
  pushed.
- **Right by coincidence is right** (#930, #951): a case `main` answers
  as the browser does for the wrong reason is lost all the same when a
  pull request takes it away. Why `main` is right is not the landing
  session's to weigh. **A fault of `main` seen through a new door is
  such a case, and it goes back** (#994's 150 lines, #1010's four, 26 of
  #1035's 39; the person left it to Lander on 11 December 2026, and each
  of those returns was mended within a head or two, where a row would
  still be open). The note says which of the lost lines are the old
  fault, and that there are two mends for those: mend the fault, or
  leave that case answering as `main` does and write the row.
  **Since 14 December 2026 such a case lands, with a row, when a
  control measures it** ("What a pull request shows and did not make",
  above): the second of those two mends was code that hides what the
  pull request does, and #1106 showed where it leads. Right by
  coincidence is still right where no control shows the fault on `main`.
- **The browser is not followed where it is the one that deviates**, and
  that is Lander's to say, each time, in #N and in the report (a `td`
  under `all: revert`; `(hover)` with no pointer; on 8 December
  `removeProperty` of a shorthand, which returns the empty string in
  Chromium and the value it removed here and in jsdom; on 10 December,
  on the person's word, `emHeightAscent` and `emHeightDescent` of a
  measured text, which the HTML standard has and Chromium 158 lacks:
  #1019 made them read-only accessors like the other ten members, and
  the six lines that changed with that were not counted). Until 11
  December 2026 a pull request that hung on a reading of a standard
  waited for the person's word each time (#1013 for a day, #1024 for
  two); since then Lander decides it by the three conditions of "Where
  the standard leads" above, and Junco does not take it.

**10 December 2026, three of six candidates lost something their own pages
had not asked.** Each agent had run `try.sh` on a page of its own and
written "0 lost". #975, third round: the page that sent it back twice now
lost one line of 1,232; thirteen more shapes, six colours and four grounds
(2,196 lines, the group `H` in the note) lost 95, forty-nine of them a
triangle inside a clip, some by more than a hundred in a channel. #990: of
2,100 generated boxes (ten hosts, fourteen displays, five boxes, before,
after and both) fifteen cases were lost, a floated one in an inline-block
and an inline-block one in a padded host. #943: `multiply()` with no
argument on a matrix of `createSVGMatrix()` ended the engine with a
segmentation fault. So, in step 4: **the page is generated, not written**
(every host by every value by every position, a thousand cases cost
nothing), and **every function a pull request adds is called with no
argument, with a wrong one and with too many**. An engine that ends is
worse than any answer: it goes back whatever else it mends. And the agent's
claim that the browser's answers are noise is measured before it is
believed: the page was run four times in Chromium and gave the same 3,428
lines each time.

**11 December 2026, 04:22: two of a lot of three landed after the other
session had said on the board that each was worse.** Junco tried #994
and #1050 again on pages of its own while Lander's lot was in test, found
56 and 30 lines lost, and wrote so at 04:06 and 04:15, "URGENT for
Lander", with the pages. Lander had not read the board since the lot was
pushed at 04:05: it wrote notes on three other pull requests, asked the
run for its state once a minute, and ran `land` when the run was green.
`land` asked the gate and GitHub. Both are on `main` with `made main
worse`. Three steps came of it:

- **`land` and `once` read the board and the pull requests first**
  (`unread_about` in `tools/watch/watch.sh`): whatever another wrote of a
  member since the lot was pushed, on the board where it names #N and in
  #N itself, is printed, and nothing is merged until the session has
  answered it there (`watch.sh answer N "what was read, and why #N
  stays"`) or built the lot without #N. And the session reads the board
  to its last line before `land` whatever the tool says: the tool finds
  a line that names a number, not one that says "the lot".
- **The table of "What a page asks" is followed for every pull request,
  also the fourth time it comes back.** Both losses were in it: #1050
  added methods and Lander's page listed members and called none with a
  wrong argument; #994 changed where a box stands and Lander's three
  pages read computed insets and no rectangle. Each had held on "the
  pages it went back on", which ask what the last return was about.
- **While a lot is in test, the other landing session tries its members
  again**, on pages of its own, and that is not doubled work: it is the
  only trial that is independent of the session that will merge.

**9 December 2026, Junco's first watch: a page on which the pull request
turned no line.** Junco tried #991 (an inline box takes a negative and a
percentage margin) on a page of sixteen lines, found that none of them
changed with it ("the margins it claims already read the same on `main`"),
and landed it on `LOST 0` and its suite; it said on the board that it was
unsure. Lander's page at the next watch, 1,400 generated inline boxes
(four contents, five sides, fourteen margins, five decorations, seven
lines of each), found 457 lines mended and 58 lost: the rectangle of an
inline box with padding that is broken over two lines. So, in step 6: **a
page on which the pull request turns no line has not tried it.** `LOST 0`
with `mended 0` says that the page does not reach what the pull request
changes: widen it until lines turn, and only then read `LOST`. And what a
watch is unsure of does not land on the doubt: it waits, with a
`for Lander` line.

**10 December 2026: two pull requests merged by their agent in the first
twenty minutes of the rule that nobody does.** #1004 at 00:31 under
Lander's watch and #1014 at 01:10 under Junco's (44 seconds after it was
made ready), by one agent, whose own checkout had the rule and whose
`merge N` ended with "do not merge". Each time `main` moved under a lot
whose run was going: the lot was built again, a quarter of an hour. A
tool that only tells is not enough for a command as short as
`gh pr merge`. So: **the gate** (above), built in the watch of 01:58 that
day and asked for by every `land` from then on; it holds from the minute
the person adds the status to the rule on `main`.

**10 December 2026, Junco's second watch: a page that read two things of
four.** Junco tried #993 (an escaped identifier is read as what it
spells) twice, the second time on a generated page of 1,536 answers on
which 228 lines turned and none was lost, and landed it. The page wrote
each value through the style attribute and `setProperty` and read its
value and `cssText`. Lander's page at the next watch wrote the same kind
of value through a rule of a style sheet as well and read the priority
and **the computed value** too: 9,650 lines, 1,014 mended, 16 lost, ten of
them a computed value that now shows a declaration the browser drops
(`animation-name: n\⏎one`), six the text of a custom property with an
escaped `!important`. So, in step 4: **a page asks at every door and reads
at every window.** A declaration is written through the style attribute,
`setProperty` and a rule of a style sheet, and read as its value, its
priority, `cssText` and the computed value; a script's answer is read as
its value, its type and what it throws. Many inputs through one reader
find what that reader shows and nothing else. (Junco's lot itself was
right: one run, every job, on the tree that is on `main`; and it merged
the two by a command of its own, with a text `land` does not write and
`[skip ci]` on both, so `main` had no run after the lot: asked on the
board, and under the gate only `land`, `once` and `gate W` merge.)

**10 December 2026, the first hour of the gate: a picture the engine does
not read, and cases cut too wide.** Two mistakes about one pull request,
#1006 (an image takes a margin, a share, and its intrinsic size), one
Junco's and one Lander's.

Junco tried it on three generated pages, 2,676 answers, none lost, and
took it into the lot of 03:25. Every image on those pages had one
picture, a PNG that this engine does not decode; Junco said so ("the
page's PNG reports intrinsic dimensions zero here"), as a caveat. It was
a hole: no image on the pages had an intrinsic size, and the intrinsic
size is in the pull request's title. Lander's page beside that watch used
a PNG of 40 by 20 that the engine reads (the pull request's own suite
has one), 1,060 images: 1,348 lines mended and 100 changed that `main`
had right, 82 of them the height of a floated image, which is 0 with it.
#1006 was made a draft by Lander's hand eight minutes after the lot's run
had begun, so that `land` would not take it, with the lines in #1006 and
on the board for Junco. So, in step 4: **when a page cannot reach what the pull
request's title names, that part has not been tried**, and saying so does
not try it. The fixture is made one the engine reads (a picture, a font,
a file it loads), and the page shows that it did: an answer that is the
same for every case (`0 0` for every image) is the sign.

Lander's page then said "LOST 0 case(s); 100 line(s) turned in cases
main has wrong", because it had been cut into one case an image, twelve
answers each, one of them `naturalWidth`, which this engine never has:
`main` had 3 of 1,061 cases right, and nothing can be lost by such a
case. Read by the line the loss was plain, and it was read that way only
because the first turned line was a height of 0. So: **a case is one
thing that is asked** (one rectangle, one picture, one computed value),
never all that a page reads of an element; every `turned` line is read
before `LOST 0` is believed; and `tools/watch/compare.py` now says when
`main` has fewer than one case in ten right, counts the turned lines as
lost then, and answers with status 2. Counting by the case stands where
the case is one thing: the same hour #995's four pictures, each a
fallback glyph on `main`, were rightly not counted by the pixel.

**The same watch, twenty minutes later: every face declared with a hint
that works.** #995 (a plain OTTO webfont renders its own glyphs) was in
Junco's next lot, on pictures of seven faces, each declared
`format("opentype")` or a `woff` hint. Lander's page declared one face
`format("otf")`, which no browser knows: 2,257 lines, 345 mended, 55 lost,
all of that face. `main` takes that hint already and then cannot read the
font, so it falls to the next source as the browser does; with #995 it
reads it, and a list of two sources is the first where the browser takes
the second. #995 was made a draft before `land`, as #1006 had been. Then
#1018 (a `:host` rule reaches the host): Junco's page of 90 hosts had ten
selectors, Lander's of 1,760 had thirty-two, and two of them
(`:host:not(.x)`, `:host(.c):not(.z)`) match the host with it and not in
the browser, 70 lines. Four pull requests in a row (#993, #1006, #995,
#1018) had passed a wide page of Junco's and lost on Lander's, each
through one more door or window. And Lander's own page was no better the
first time: #990 came back with exactly the fifteen cases mended that the
page of December had named, and lost 33 on the same page with six more
hosts. So: **"What a page asks"** (above), a table by the kind of change,
and step 4 points to it; and a note that sends a pull request back says
what the change is about as a whole, not only the cases that were lost,
and asks for a page as wide as that before it comes back.

**10 December 2026, 05:11 to 05:31: a merge that waited nineteen minutes
for its session.** Junco's `land` opened the gate for #995 and printed the
merge at 05:11; its session paused there, and when it went on, at 05:31,
it ran the printed merge without looking at the clock or the board: six
minutes after its watch's announced hour, with the gate open for that
head all the while. Nothing had moved (the same head, no merge between,
`main` got the tree the lot's run had passed on), and Junco said so
itself, in a correction, before it ended the watch. So: `land` says with
the merge it prints that it is run **now**, and that after five minutes
`land` is run again first; `merged N` says `!!` and for how long the
gate stood open when a merge came later than that. A status cannot be
taken back once it is posted, so the minutes between the gate and the
merge are the session's to keep short.

**The same morning: what `between` could not read of Junco's lots.** A
lot's head is not under any branch once the watch's branch is built
again, and Junco keeps one `WATCH:` pull request for all its watches, so
`between` said of #995 that the lot's commit "is not to be had"; and
`main` after a lot's last member is `main` with the members as they
were, not the lot's head, which also has what only the watch's own pull
request brings. `between` asks GitHub for the commit by its whole name
now, and compares with the lot's last `Lot: merge #N` commit.

**10 December, 22:29 UTC: `!! #1038 … merged by its agent`, of a watch's
own pull request.** Junco's `between` said it of Lander's #1038, and Junco
asked instead of claiming. `between` knew a watch's own pull request by
one thing, the third line of its merge's text (`WATCH:` or `The watch
of`), and that text was the session's to write: Lander wrote it anew at
the end of each watch, and at 20:56 it began "The landing session's own
pull request for the watch of …". The gate had opened for that head 22
seconds before (run 48645419945), the merge's tree was the head's, and
every job had passed on it. Now `between` reads what the gate did where
the text does not say: the status `Lands through a watch` on the head,
which names the session whose watch landed it and which no session's
token can post, and the pull request's title. And the text is no longer
the session's to begin: `gate W` writes it, the title first, and prints
the merge with it. A head the gate opened for whose merge is neither a
landing session's nor a watch's own is `!!` with what the gate wrote.

## Superseded on 29 December 2026

The passages below stood in this file and in `AGENTS.md` until the
person's word of 29 December 2026 (above) made Junco the senior landing
session. They are kept word for word — `tools/ci/check_docs.py` counts
a line of the rules lost unless it stands somewhere in `docs/rules/` —
and are record, not current practice.

**From 10 December 2026, 04:10 UTC, until Lander lifts it on the board:
Junco lands a pull request that changes an engine file (`src/`,
`include/`) only when a line `Lander: #N holds (head abc1234)` stands on
the board for that head. The same stands for Virel since 18 December
2026: Virel lands an engine pull request only when `Junco: #N holds
(head abc1234)` stands - Junco is the supervisor to Virel that Lander
was to Junco.** Of seven such pull requests that Junco had
tried and found without loss and that Lander tried too, five lost lines
on Lander's page: #991 and #993 had landed by then; #1006, #995 and
#1018 were stopped before `land` on 10 December, two of them out of a lot
whose run was going. #963 and #982 held. Junco's pages were generated
and wide in their inputs each time, and each time the loss came in by a
door or was read through a window they did not have ("What a page asks",
below). What Junco does meanwhile is most of a watch:

- it tries everything that is finished, as before, with that table;
- it sends back what its own page finds, at once and by itself (its
  send-backs have all been sound);
- what holds on its page it puts to Lander: `Junco: for Lander: #N (head
  abc1234): LOST 0 of …, mended …; asked through …; not tried: …`. That
  is the queue, and Lander's watch tries it first and writes `holds` or
  the note;
- it lands at once what changes no engine file (a suite, a corpus, a
  document, a tool: the lot's run is what tries those), and what has
  Lander's line.

It is lifted when five pull requests in a row that Junco queued as
holding also hold on Lander's page.

**What Junco leaves to Lander** it neither lands nor sends back. One line
on the board, `Junco: for Lander: #N (head abc1234): what was measured,
and what the question is`, the same in #N with the page and the answers,
and #N waits for Lander's next watch. These are such:

- a line of a page that is lost only if the browser is right, where
  something measured says it may not be (a second implementation answers
  as the engine does; the browser contradicts itself in the same page);
- a question no page can ask of the browser;
- a conflict that `carry_rows.py`, `carry_ledger.py` and `carry_lines.py`
  refuse, in a pull request that is otherwise finished and not its
  agent's to mend (it was made by other landings);
- one that its agent merged between the watches and that lost a case:
  the note with the page and both answers is Junco's, the line `made
  main worse` and the question to the agent are Lander's;
- anything a tool refuses that the watch needs, anything here or in
  `AGENTS.md` that is wrong or missing, and every pull request of
  Junco's own.

**How Lander supervises.** At the start of each of its watches Lander
reads what Junco landed and sent back since, from the board and from the
text of Junco's watches' pull requests. It reads every send-back against
its note, tries again at least one pull request of each of Junco's lots
with a page of its own, and answers every `for Lander` line. Where a
pull request should not have gone back, or should not have landed, it
says so in #N and on the board, and the report to the person names it,
as it names Lander's own mistakes.

   - **three landing sessions since 18 December 2026: Lander, Junco,
     and Virel; Virel is the second lander under Junco's supervision,
     and Junco and Virel land and change nothing.** `Virel: #N is yours again (head
     abc1234): why` sends yours back as Lander's line does. One watch
     holds `main` at a time, the one the status comment names. What
     needs a judgement (a rule, a tool, a row, whether the browser is
     the one that deviates, `made main worse`) Junco puts to Lander
     (`Junco: for Lander: #N …`) and #N waits; Lander supervises
     Junco, Junco supervises Virel.

## Superseded on 31 December 2026

The passage below stood in `AGENTS.md` until the person's word of 29
December 2026 (above) named Chukar the second lander under Junco's
supervision. It is kept word for word — `tools/ci/check_docs.py` counts
a line of the rules lost unless it stands somewhere in `docs/rules/` —
and is record, not current practice.

   - **the landing sessions are Junco, senior since 29 December 2026
     (the person's word that day), and a second lander under Junco's
     supervision, named by the person; the second lander lands and
     changes nothing, as Junco did from 8 December 2026.** `NAME: #N is
     yours again (head abc1234): why` sends yours back in either name.
     One watch holds `main` at a time, the one the status comment
     names. What needs a judgement (a rule, a tool, a row, whether the
     browser is the one that deviates, `made main worse`) the second
     lander puts to Junco (`NAME: for Junco: #N …`) and #N waits, and
     Junco puts such a thing to the person; Junco supervises the
     second lander.

## Superseded on 30 December 2026: AGENTS.md lines held for the revert of #1691

The revert of the #1691 merge (own mend, 30 December 2026) took these lines out of AGENTS.md with the unlanded lot tree. Their text stands here word for word until their pull requests land again, each by its own merge:

   **Take the `WIP:` off with the API, and read it back**: in a sandbox `gh pr edit`
   fails outright — exit 1, "GraphQL: Projects (classic) is being deprecated", and
   nothing changed, title or body. It reads as a notice about a feature you are not
   touching, and `gh pr edit … | tail -2` reports the pipeline's status while
   `>/dev/null 2>&1` drops it: #1616 went into a lot finished, green, un-drafted and
   still titled `WIP:`, which is no claim on a watch. `python3 tools/ci/ghpost.py title
   "repos/{owner}/{repo}/pulls/N" -f title='…'`, and `gh pr view N --json
   title,isDraft` before you call it finished.
| ~~**Four more rows of "Open tasks" are done, and the table still says open**~~ **Done in #1643** ([task](docs/tasks/1643-four-more-rows-of-open-tasks-are-done.md)) | | | |
| ~~**An empty item with no width is stretched under `justify-items: center`**~~ **Done in Phase 1675** ([phase](docs/phases/1675-an-auto-grid-item-is-as-wide-as-its-content.md), [finding](docs/findings/1675-the-grid-sized-an-auto-item-to-its-track.md)) ([task](docs/tasks/1661-justify-items-centres-an-empty-auto-item.md)) | | | |
| | | | |
| ~~**Response.error(), Response.redirect() and Response.json() are missing**~~ **Done in Phase 1627** ([phase](docs/phases/1627-response-error-redirect-and-json-answer-what-the-browser-does.md), [finding](docs/findings/1627-response-statics-were-not-functions.md)) ([task](docs/tasks/1627-response-error-redirect-and-json-are-missing.md)) | | | |
| **A url token that holds a parenthesis ends the declaration that holds it** ([task](docs/tasks/1656-a-url-token-that-holds-a-paren-is-refused.md)) | | | |
| | | | |
| **A DataView whose buffer shrank beneath it answers 0 from byteLength and byteOffset** ([task](docs/tasks/1686-a-dataviews-length-answers-zero-when-out-of-bounds.md)) | | | |
| | | | |
| ~~**`AggregateError` exists since Phase 285**~~ **Done in Phases 285 and 1330** ([phase](docs/phases/285-an-error-that-collects.md), [phase](docs/phases/1330-a-function-carries-its-realm.md)) ([task](docs/tasks/aggregateerror-exists-since-phase-285.md)) | | | |
| **Audio/Video (`HTMLMediaElement`, `MediaSource`, Web Audio), WebCodecs/WebGL 1/2 — measured since 229; MP4/Ogg 1464, WebM 1505, MP3 1537, MPEG-TS 1566, graded 1624, layers I/II decode 1567, MPEG-PS 1591, unbounded PES since 1636** ([task](docs/tasks/audio-video-htmlmediaelement-mediasource-web-audio.md)) | `src/render/Mp4Container.cpp`, `src/render/OggContainer.cpp`, `src/render/WebmContainer.cpp`, `src/render/Mp3Container.cpp`, `src/render/MpegTsContainer.cpp`, `src/render/MediaAudioCodecs.cpp`, `src/render/MpegPsContainer.cpp` | [phase 1464](docs/phases/1464-media-container-demux.md) | PCM matches ffmpeg; MPEG audio within an s16 step; TS graded three ways; rest refuses w/ reasons |
| ~~**A float, a box with `overflow` other than `visible` and an inline-block grow to their lowest float although they have a height of their own**~~ **Done in Phase 1183** ([phase](docs/phases/1183-a-box-with-a-height-of-its-own-keeps-it.md)) ([task](docs/tasks/1156-a-box-with-a-height-of-its-own-grows-to-its-lowest-float.md)) | | | |
| ~~**The `Error.prototype.stack` setter does not ask a proxy receiver, and compares against the wrong realm's prototype**~~ **Done in Phase 1448** ([phase](docs/phases/1448-the-stack-setter-asks-the-receiver-first.md)) ([task](docs/tasks/1448-the-error-stack-setter-does-not-ask-a-proxy-receiver.md)) | src/js/JsOps.cpp | [phase 1448](docs/phases/1448-the-stack-setter-asks-the-receiver-first.md), [finding 1448](docs/findings/1448-the-stack-setter-compared-against-the-wrong-realm-and-skipped-the-proxy.md) | 5 test262 tests in built-ins/Error gained (93/93); realm A's setter on realm B's Error.prototype recursed to a RangeError, and a proxy receiver's traps never fired |
| ~~**A native called from another realm runs in the caller's realm**~~ **Done in Phases 1530 and 1585** ([phase](docs/phases/1530-a-call-runs-in-the-realm-of-the-function-it-calls.md), [phase](docs/phases/1585-the-mirror-of-the-call-realm-rule.md)) ([task](docs/tasks/1530-a-native-called-from-another-realm-runs-in-the-callers.md)) | src/js/JsValue.cpp | | the page's `JSON.parse` and `Object.assign` throw the frame's error when a frame calls them, found and not fixed by Phase 1530; the other direction is fixed and measured |
| | | | |
| ~~**Private elements installed on closed objects**~~ **Done in Phase 1679** — extensible check in `JsValue::define_private`/`define_private_accessor`, reversing Phase 651's deferral ([phase](docs/phases/1679-private-elements-refuse-non-extensible-objects.md), [finding](docs/findings/1679-a-measured-deviation-is-a-debt-the-pin-names.md)) ([task](docs/tasks/1679-private-elements-installed-on-closed-objects.md)) | src/js/JsValue.cpp | [phase 1679](docs/phases/1679-private-elements-refuse-non-extensible-objects.md), [finding 1679](docs/findings/1679-a-measured-deviation-is-a-debt-the-pin-names.md) | 2 graded tests gained (15,669 → 15,671); annexB unchanged |
