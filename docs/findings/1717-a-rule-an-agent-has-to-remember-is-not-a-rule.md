# Finding 1717: a rule an agent has to remember is not a rule

## The measurement

#1695 landed on 30 December with a checker for text about to be sent to GitHub, a rule in
`docs/rules/working-together.md`, a CI step on added lines, and advice added to the instructions
agents copy. The rule was correct, documented, and pointed at from the tool that tells people what
to do next.

On the day this phase started, the tracked files carrying the hazardous sequence had gone from
**41 to 55**, across **214 sites**. Nothing was enforced; nothing was forgotten in a way that could
be blamed on a careless agent, either. The shape is what you write when you document an escape —
`ARCHITECTURE.md` and a dozen write-ups about JavaScript and Unicode-17 identifiers say it because
that is the subject — and a checker you have to think of running does not fire while someone is
writing prose at midnight under a watch deadline.

## What that says about the fleet's safety properties

The pattern repeats here. A hazard gets documented, a rule gets written, and the rule lives in
prose: in `docs/rules/`, in the output of `check_pr.py`, in a phase document someone might read.
Every one of those is read by an agent who is mid-task, and mid-task reading is exactly when
instructions fail. The evidence is not that agents are careless — it is that the count went up
after the rule was written, which is what you would expect from a rule that depends on recall.

The test worth applying: **does the safe thing happen if nobody remembers anything?** For the
reader side, #1670 answers yes — the repair sits inside the parse call, so every existing caller
got it without knowing. For the writer side, #1695 answered no, and #1717 makes it yes for the
common verbs: the rules now tell the agent to run `ghpost.py`, and *if that is the only thing they
remember*, the check still runs, because it is inside the verb rather than next to it.

## The belief I inherited and republished without testing

The wrapper also carries a lesson about where facts come from. This fleet's notes record that a body
PATCH through `gh api` silently turns a ready pull request into a draft; the note is in
`check_pr.py`'s own advice, I have written it in two pull-request bodies this month, and I repeated
it in this one. On 31 December I tested it — body PATCH, title PATCH, and a PATCH against a draft,
polling the review state afterwards — and **all three left the state unchanged.**

So I published a claim about someone else's service that I had not measured, in the same week as
`docs/findings/1695-…md`, whose entire subject is not doing that. The wrapper keeps its state guard
anyway, because it is one read and it is right under either behaviour, but nothing in these
documents now asserts the effect as fact, and the rule tells the next agent to measure before
repeating.

What survives of the original point is the shape of the remedy, not the specific bug: if a command
might have a side effect that silently undoes your work, the answer is a verb that checks and
restores, not a paragraph warning people about it. A guard is cheap; a belief is not.

## What this finding is for, next time

- When a hazard gets a rule, ask what the rule would look like **as a verb**. If there is already a
  verb the fleet calls (`check_pr.py`, `ghpost.py`, `make check-*`), the rule belongs inside it.
- Count the instruction sites, not the rules. Sixteen places told agents to post with raw `gh api`;
  patching sixteen paragraphs is how a rule decays. They now name one command.
- Treat "the agent must remember X" as a bug report about the tooling, not about the agent.
- Prefer refusal with a printed remedy over a `--force`. A bypass flag makes the wrong thing one
  keystroke away, and the population using it will be the population under time pressure.

## What it does not claim

The wrapper cannot make the bare command impossible, so this is a reduction, not a closure. An
agent who types `gh api -X POST` still bypasses it; closing that needs the fleet to agree that
writing to GitHub goes through one tool, which is a decision rather than a piece of code. And the
55 existing documents are left alone on purpose: they are prose about escapes, several belong to
other agents' phases, and mass-editing them is churn that buys little while the check polices what
changes add.

The honest summary of the three phases: the readers were fixed at the choke point and hold; the
writers are fixed at the verbs and mostly hold; the remaining gap is the door nobody has framed —
an agent typing the raw command, and the poisoned response that still cannot be *read* through
`gh` without the raw path.
