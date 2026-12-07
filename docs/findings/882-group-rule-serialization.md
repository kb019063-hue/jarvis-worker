# Finding 882 — group rule serialization

The serializer joined media children with spaces and rendered containers as
style rules. Phase 882 writes line-delimited media and container text, measured
against jsdom 31.0.0 and Chromium 158.0.0; the existing differential's debt
falls from 908 to 850 on the original baseline, and from 870 to 812 after
Phase 875 landed. Both references prefix each child once, including a
nested group's first line, rather than recursively indenting all its lines.

The task's earlier assertion that the references agree on keyframes was wrong:
`python3 tools/computed/group_rule_probe.py` shows a space after Chromium's
opening brace and two-space frame indents, neither present in jsdom. Keyframes
remain unchanged. Supports and layer are flattened instead of exposed as group
objects; container's interface and live children remain incomplete. See
`docs/phases/882-group-rule-serialization.md` and the task for scope and checks.
