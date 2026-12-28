# How `AGENTS.md` said it was to be read

The first lines of `AGENTS.md` as they stood on 30 November 2026, before the
rules were cut to the rule (`docs/rules/README.md`). The sizes in it are of
that day.

# Working in this repository

Litebird is written by AI agents, at times more than one at once. Each agent
has a branch of its own. No agent is told what another one is doing: an agent
knows what `main` holds and what the open pull requests say, at the moment it
looks, and nothing else. Whatever cannot be said that way goes through the
person the agents work for. This file is what the agents have to agree on so
that two pieces of work do not collide.

**How to read this file.** Read the rules: everything up to the table
"Open tasks", which ends the file. **Do not read the table.** A row of
it is a task's title and a link, and the task itself is a file of
`docs/tasks/` (since 30 November: until then the rows were the tasks,
270 of this file's 389 KB). You need a list to choose from and one
task:

    python3 tools/tasks.py          the open tasks, a line or two each
    python3 tools/tasks.py N        task N whole: its file
    python3 tools/tasks.py WORD ..  the tasks that have every WORD

The file reader of this platform keeps the head and the tail of a
file over 256 KB and leaves the middle out. This file is under that
since 30 November, and `python3 tools/ci/check_docs.py` says what it
weighs. Some rows still have their text in the table, each until the
pull request that holds it has landed: stop reading at the line
`| Task | Files | ...` (`grep -n '^## \|^| Task' AGENTS.md` gives the
lines).
