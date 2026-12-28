# Phase 733 — The same selector, asked in three implementations

**Finding:** [`docs/findings/733-the-engine-never-matches-lang-and-reads-html-attribute-values-byte-for-byte.md`](../findings/733-the-engine-never-matches-lang-and-reads-html-attribute-values-byte-for-byte.md)
**Task:** the oracle family `ROADMAP.md` Wave 7 rows 37 and 38 are about — a
question asked of something outside this repository, so that a change here
cannot be graded by a judgement made here. Phase 714
([`docs/phases/714-a-corpus-of-pages-nobody-here-wrote.md`](714-a-corpus-of-pages-nobody-here-wrote.md))
brought that shape to pixels, Phase 704 to layout boxes; selectors were the
remaining surface with no witness at all, and the one with the least need for
fixtures, because a selector and a tree are 60 lines of grammar.
**Open rows it leaves:** [`docs/tasks/733-two-selector-gaps-the-differential-recorded-and-did-not-fix.md`](../tasks/733-two-selector-gaps-the-differential-recorded-and-did-not-fix.md)

## What landed

| file | |
| :--- | :--- |
| `tools/selectors/gen_cases.py` | the corpus: a tree and a selector list from a grammar, as one program that prints what the engine answers. Its seed and count are the whole test set — 400 cases, 7,600 elements, 3,160 selectors, 2,938 of them distinct — and there is no fixture directory to tune |
| `tools/selectors/select_ask.cjs` | the Blink reference: the same program evaluated in a page, one fresh context per case, the answers returned as an array |
| `tools/selectors/diff_selectors.py` | runs the program in Litebird, in jsdom's nwsapi and in Blink; grades a selector only where the two references agree; enforces `ledger.txt`; holds the ten controls and the perturbed-tree control |
| `tests/selectors/ledger.txt` | 22 lines: the answers this engine gives that both references, agreeing with each other, do not |
| `Makefile` | `diff-selectors`, `diff-selectors-write` |
| `.github/workflows/ci.yml` | the `selector-differential` job: the ten controls, the corpus, the mutation control |

## Why "differential" and not "scoreboard"

Every other oracle here needs something recorded: `tests/dom-conformance` holds
expectations captured from jsdom, `tests/wpt-reftests/ledger.txt` holds pairs
this engine paints apart, `tests/reference/ledger.json` holds boxes Chromium laid
out differently. A recorded expectation is a thing that can be refreshed to suit
a change — `--write` exists precisely because a lane that cannot be re-recorded
cannot be fixed — and it can only ever say what its author thought to ask.

Here nothing is recorded about the *answers*. The same JavaScript program runs in
three implementations and their printouts are compared; a selector is graded when
the two references say the same thing about it, and excluded with a count and a
reason when they do not. So the corpus does not need a human to be right about
CSS, and a fix in Litebird cannot be accommodated by editing a number: it shows
up as a `FIXED` line that has to be deleted.

Two references rather than one is what makes "the references differ" a category
at all. Grading against a single implementation makes that implementation's own
bugs into Litebird failures — with two, a case where one of them is simply wrong
is visible as disagreement between them and costs nobody a verdict. This is the
same distinction `tests/reference/corpus/table-cells.html` draws about `td`
padding: a difference says engines differ, and only a standard says who is wrong.

## The program

`gen_cases.py` writes a tree of five tags (`div`, `span`, `section`, `em`, `a`)
with every element carrying an id, then a selector list of one to three compound
selectors joined by each of the four combinators, plus lists, `:is`, `:where`,
`:not`, `:has`, `:nth-child`, `:nth-last-child`, `:lang`, and every attribute
operator — 3,160 of them over the corpus. For each selector the program asks the
engine the same three questions and prints one line:

```
div span | hits=b,c | matches=b,c | closest=-,b,b,c,c
```

`ORDER=` is printed first, from `getElementsByTagName('*')` filtered to the
identified elements, and a case is refused outright if the three engines do not
list the same tree: a selector answer given about a different document is not a
selector finding, it is a parser finding, and `make conformance` owns that.
`hits`/`matches`/`closest` are named in the failure line, so the report says
which of the three answers moved — `querySelectorAll` and `matches` share a
matcher and do not share a walk, and a difference in one of the three is a
different function to go read than a difference in all three.

The trees avoid `table` (implied `tbody`), `p` (an open `p` closes when the next
block starts), form controls, void elements and list items: a tree that must not
put a `div` inside a `ul` is a tree that needs its own test, and this lane is
about the selector engine.

## The run

```
$ make diff-selectors
Controls (made-up answers, right answers known by construction):
  agreement grades as agreement, and nothing-parseable is not graded  ok
  one extra id in one answer is a failure                             ok
  a difference between the references is not a verdict                ok
  a refusal is not a pass                                             ok
  no reference at all refuses the case instead of passing it          ok
  an ANSI-painted answer equals a plain one                           ok
  a selector the engine never answered is a failure                   ok
  a case whose tree differs is refused, not graded                   ok
  the same seed and number give the same case, in five tags only      ok
  a reference that did not answer is refused, not graded alone        ok
  10/10 controls pass

Selector differential — 400 cases, 3160 selectors asked, against jsdom 31.0.0 (nwsapi) and Blink
  3160 graded: 3138 agree, 22 disagree; 0 cases refused; not graded: 0 because the
  references differ among themselves, 0 because the generator wrote something nobody
  can parse
  disagreements by construct: [ 15, :lang( 12, * 8, #e 7, , 7, ~ 3, :is( 2, :where( 2, + 2, > 2
  ledger: 22 line(s) recorded, and exactly those this run
```

31 seconds on two cores with both references already installed, 41 from a cold
`build/` — the harness installs jsdom into `build/jsdom` at the version the DOM
lane pins (31.0.0) and reuses `build/reference`'s `@sparticuz/chromium`, so this
lane adds no dependency of its own and measures the same two implementations the
DOM and layout lanes measure. Two runs agree line for line; `--jobs 2` and
`--jobs 3` differ in nothing but the clock.

## Proving it can fail, twice over

A differential that cannot fail is a decoration, so the comparison is tested
before it is trusted, and the two halves are tested separately because they fail
in different ways.

The ten controls above are about *judging*: they run on made-up answers whose
right answers are known without asking any engine, and they say that agreement
reads as agreement, that one id added to one of three answers is a failure named
by its question, that a silence is not a pass, that a reference which went quiet
is not permission to grade against one implementation, and that a tree the
engines disagree about is refused rather than graded.

The perturbed-tree control is about the *path*, and it uses real engines:

```
$ python3 tools/selectors/diff_selectors.py --mutation --no-self-test
Mutation control — the engine is shown a page with one class renamed,
the references the page as written:
  27 selector(s) where the two references agree and the engine does not:
      27 of them are in the harness's failure list
  the differential notices a wrong answer, per selector and per question
```

Litebird is handed a page in which `alpha` is `alphb`; the references get the page
as generated. The ids and their order are untouched, so the tree check passes and
the case is graded: a differential that noticed this only through `ORDER` would
have caught the wrong thing. `--count 120` is enough to make it non-vacuous (the
control fails if it moves fewer than 20 answers), and "caught" is decided against
a second, dumber comparison done in the control itself, counted straight off the
strings — so the control fails if the harness swallows a difference. The precision
half is the controls' job: an oracle that reported everything as a failure would
pass this.

Both halves were run against a deliberately broken harness. Making `grade_case`
treat a per-selector difference as agreement gives `9/10 controls pass` and a
full run of `3160 graded: 3160 agree, 0 disagree` — an impossible green, which is
the failure mode these exist for. Deleting two recorded lines from `ledger.txt`
and adding one invented one produce `REGRESSION` and `FIXED` and exit 1 in both
directions, with the recorded set matching this run exactly when the file is left
alone (exit 0).

## What this lane does not cover

Shadow DOM and slotted content (`:host`, `::slotted`), pseudo-elements,
`:dir()` and `:state()`, namespaced and XML matching, and `:is()`'s
complex-selector arguments beyond the one level the grammar writes — the
first three need trees this lane refuses to build, and `:lang()` and
`:first-line`/`:before` are graded here *as never-matching pseudo-classes*, which
is what the finding is about rather than what it misses. `matches()` and
`closest()` on a detached element are not asked: without a parent the walk has no
interesting case, and `tests/dom-conformance` covers detached nodes already.
