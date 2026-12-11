# Finding 1018 — the host rule was dropped before any cascade could see it

Status: **closed**. Phase 1018
(`docs/phases/1018-getcomputedstyle-applies-a-host-rule-to-the-host.md`) closed the
task row ([923](../tasks/923-getcomputedstyle-does-not-apply-a-host-rule-to-the-host.md))
the landing session measured on 8 December 2026: ten of twelve hosts read
`rgb(0, 0, 0)` from `getComputedStyle` where Chromium 158 read the colour of the
`:host` rule that wins.

## What it was

Two losses, one behind the other. The cascade `getComputedStyle` reads collects the
sheets of the tree the element is in — for a host element, the document's — so the
shadow tree's sheet never entered its cascade; and the parser of the selectors that
cascade matches with took `:host` for a state nothing is ever in (`Pseudo::Never`)
and discarded `:host(...)`'s argument unread, so even a collected rule could not
have named the host. The painted path lost neither: the layout resolver has a
selector implementation of its own, whose `:host` matched the element and whose
`:host()` counted its argument (Phase 909), which is why the paint was right where
the read-back was black.

## The number

The task row's table, twelve hosts: ten wrong, now ten right, to the line — the
three lines where a `:host` rule of the tree must win (specificity among tree
rules: `:host(div)`, `:host(.k)`, `:host(#h.k)`), and the fourth where a rule of the
document must beat the tree's, beside what the lines stand for (the tree context
against the document's normal and `!important` declarations and against the inline
style, both directions; a plain rule of the tree styling nothing; a closed root; a
media query; the argument in both orders; and the script matcher unchanged, a query
walking a tree the host is not in). The landing watch's own page, 1,760 hosts and
7,779 answers against Chromium 158, took the branch back twice — first
`:host:not(.x)` and `:host(.c):not(.z)` matched a host that in its own tree has no
features, then `*:host` did (the universal is a part of the compound like any
other) — and with the refusal shaped as the browser has it (a `:host`-family part
beside another of the family and beside nothing else; the argument of an
`:is()`/`:where()` asked with `:host` matchable, so `:is(:host, .nomatch)` matches
and `:is(.nomatch)` does not) the page, grown to 3,355 hosts and 14,797 answers,
answers **mended 2,697, LOST 0**. The third take (5,401 hosts, 23,630 answers)
found eight families more, twenty lines each — every one `:host` somewhere with
something beside it the host cannot match — and asked for the rule and not the
list. The rule, branch by branch: a compound can be about the host only through
`:host`-family parts and an `:is()`/`:where()`/`:not()` whose qualifying branches
are judged the same way; a branch that is not about the host is no question and
answers nothing (`:is(*):host` refuses where `*:is(:host)` styles — the universal
in the compound is the difference), and any other simple selector in the compound
fails it. `:host()` takes one compound and nothing else — a list, a `:has()`, an
empty argument and a combinator list are no selectors and their rules are dropped
— and with that the page answered **mended 4,444, LOST 20**, the twenty the one
`@namespace url(…svg); :host(x-a)` selector, which the fourth take then mended
rather than declared: the browser gates every compound of a sheet that
declares a default namespace by it — classes, ids and attributes included —
an explicit namespace form overrides it, and the one compound exempt is the
one whose own part is `:host`. The fifth page took it back once more: a
`:host` inside a functional argument is no question under a default
namespace even where the host is of it, and the `@namespace` rule is itself
a rule of the sheet — a `CSSNamespaceRule` in `cssRules`. Both pages answer
**LOST 0** (the wide one 4,602 mended of 23,630, the namespace one 207 of
768).
What it still finds around the mend is
[another row](../tasks/1018-the-rest-of-the-host-cascade.md).

## What it leaves

The layout path is untouched on purpose. Its `:host` matching is broader than
CSS Scoping 1 §3.2 strictly allows — a `:host` rule of the *document* matches a host
element there, which a document cannot do in Chromium, and Phase 909's return on 8
December (`#923`) left it that way on purpose for the fourth line of that trial —
and the paint column of the task row's table stands as it measured, with an agent of
its own. `:host-context()` still matches nothing in either path.
