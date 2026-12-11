# Finding 1058 — The change-the-encoding restart could not keep what a script had done

- **Phase:** [1058 — The change-the-encoding restart keeps what a script has done](../phases/1058-the-change-the-encoding-restart-keeps-what-a-script-has-done.md)
- **Task:** [The restart that keeps the script's element and writes](../tasks/1024-a-restart-that-keeps-the-scripts-element-and-writes.md)
- **Date:** 2026-12-11

## Root cause

Phase 1024's restart was a fresh parse: whoever held the bytes re-decoded the
whole page and parsed it once more into a new document. A fresh parse cannot
keep what a script has already executed and written — a replayed page runs the
script a second time and loses its `document.write` output — so the phase
installed a gate: the tree builder refused the change outright once a script
element had been reached, before or after the meta. A windows-1252 page whose
late meta sits behind a script kept the transport encoding and its replacement
characters where Chromium 158 re-decodes the tail; the browser answers the
shape as a *partial* restart, and the gate is what this finding is about.

The partial restart the phase built first failed in a way that looked like an
off-by-one. The parse loop moved the restart's text through a `std::string`
scratch (`m_restart_input`): the responder answered, the loop held the answer
in the scratch, the tokenizer's swap took a `std::string_view` of it — and the
no-newline branch of the swap aliased the view instead of copying — and the
loop cleared the scratch the moment the view was taken. libstdc++'s
`string::clear()` writes the NUL terminator at `[0]`, so the first byte of the
aliased buffer became NUL and the remainder began with `\0script>` where the
page said `<script>`: the rest of the head parsed as text, and token hex
`00 73 63 72 69 70 74 3e` sat where `3c 73 63 72 69 70 74 3e` belonged. The
rule the tokenizer now follows: code that receives a view of caller-owned
scratch storage copies it when the caller clears on return, and the swap-input
setter always copies with CRLF normalisation.

Two more traps sat behind it, both of them re-runs of the first attempt's
sniffs where the browser has none:

- The remainder re-decode ran the encoding prescan over the remainder. A page
  with two late metas had the second one inside the remainder, and the prescan
  — which holds only the first 1,024 bytes of the *document*, so it never saw
  that meta on the first attempt — found it there and decided the remainder
  was its encoding. The first meta's answer was refused and the second meta
  won, where the browser's decoder swap takes the first meta's encoding and
  never asks again. The re-decode is deterministic now: the tree builder has
  already decided, the transport label keeps the authority §13.2.3.1 gives it,
  and no byte order mark and no prescan run again.
- The prefix compare sliced the decoded text at a tokenizer cursor and
  re-decoded raw bytes against it. The tokenizer normalises CRLF to LF before
  it counts anything, so on a page with `\r\n` endings the cursor counts
  characters the raw bytes do not have, and the compare fails by exactly the
  number of carriage returns before the meta. Both sides normalise now.

The landing session's trial of the finished phase found the deeper half of the
root cause, in the partial restart itself: the browser does not keep what
stands before a late meta when nothing has executed — it reads the page again
from its first byte in the asked encoding (the standard's "change the
encoding": the decoder changes on the fly only when the bytes read so far mean
the same in both encodings; otherwise the page is read again from the start),
so the title before the meta re-decodes and a `replacement` page comes out
empty. Keeping the tree there lost 261 lines on 153 pages. The restart has two
points now: the first byte when nothing has executed, and the tail after the
asking meta when a script has — its effects cannot be rebuilt without running
it again, which is the one thing a fresh parse cannot give. The first build of
the rewind then scrambled the re-parsed page: the parse state was put back,
but the stack's parallel indexes — where each open element sits, which of them
bound a scope or is special — still belonged to the dropped parse, and the
adoption agency chased a "furthest block" past the end of the fresh stack.
The indexes go back with the rest.

The second trial settled the scripted half by the landing rules. A meta met in
the body after a script, and one a script wrote, are pages read in two
encodings whose `characterSet` names one of them — the tail re-decoded where
the browser refuses the meta whole. The standard has three roads there and
none of them is that page: the on-the-fly change, only where every byte read
so far reads the same in both encodings; beginning again, which runs the
script a second time; or "set the confidence to certain and ignore the new
encoding", the browser's answer. The engine takes the first where it can: the
responder's answer says whether the bytes before the meta read the same in
both encodings, and once a script has executed — its end tag processed, or
the tokens written by the running script's own `document.write` — the change
is kept only there and refused everywhere else. Where the bytes agree, the
kept parse is the twin's whole page in the asked encoding; where they do not,
the refusal is the browser's answer, and the landing session takes those lines
by the same pattern.

## The fix

The restart is in place: the builder carries a responder
(`EncodingRestart`) that receives the offset just past the meta and the asked
encoding and answers the re-decoded remainder as text; `process_meta_encoding`
asks it after the confidence rules, the parse loop swaps the tokenizer's
remaining input for the answer between tokens, and the same parse continues —
the script runs once, its element and its writes stand, and everything after
the meta is parsed from the re-decoded text. The change commits only when the
restart can answer: without bytes there is no restart, and a refused answer
changes nothing so a later meta may still ask.

## Bite proof

On the pre-phase engine the two probe pages fail as the gate says: the script
before the late meta runs once but the tail keeps three replacement
characters, and the script after it cannot run from re-decoded text. The
first in-place build answered with a corrupted remainder (`\0script>` as
text). The phase's suite asks both shapes of Chromium 158's answer and the
engine now gives it: the pre-meta script runs once with its element, its
write and the re-decoded tail standing; the post-meta script's source re-decodes
and runs once.
