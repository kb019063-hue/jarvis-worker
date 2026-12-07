# Phase 882 — group rule serialization

Agent Arena. Task: `docs/tasks/853-a-group-rule-is-serialised-on-one-line.md`.

## What was wrong

`@media` serialized its children on one line, including an empty group, and
`@container` fell through to style-rule text. The same serializer writes adopted
sheets back to the cascade, so the container fallback could lose its children.

## What changed

`rule_css_text` writes media and container groups with a newline after the
opening brace and one two-space prefix per child. It does not re-indent every
line of a child: both references serialize nested groups this way. The style
rule getter uses the same writer, exposing the container text even though the
container still has a style-rule interface. Keyframes are unchanged.

## Verification

`python3 tools/computed/group_rule_probe.py` asks jsdom 31.0.0 and Chromium
158.0.0 separately after `make diff-rules` installs the references. They agree
on empty, single, multiple and nested media groups and empty and single-child
containers. They disagree on keyframes, contrary to the old task description:
Chromium adds a space after the opening brace and indents frames, jsdom does
neither. They agree on the sampled supports and layer strings, but those rules
are flattened by this engine and are not fixed here.

`make diff-rules` grades 7,718 answers across 200 sheets with 0 excluded,
0 unanswered, 0 refusals, and 850 disagreements, down from 908 on this branch's
baseline. After merging Phase 875, the same run has 812 disagreements, down
from its 870-answer main baseline; 58 lines are removed and none added. `make rules-selftest`
passes and `make diff-rules-mutation` reports 193 cases perturbed, 179 moved,
and no unreported or spurious differences. The focused suite exercises empty,
multiple and nested groups, inserted rules, and a child declaration edit.

## Still open

Keyframes text, `@supports` and `@layer` group objects, and the container rule's
interface and live children remain open as described in the task. This fix does
not normalize query syntax or fix unrelated style serialization.
