# Finding 813 — a primitive transfer list was refused in the iterator's words

**Severity:** low. The refusal was still a `TypeError` for a number, a boolean,
a symbol and a BigInt, so a caller that catches `TypeError` was not misled. The
string `'ab'` was the exception: it was refused as a `DataCloneError`, a
different class from Node's.

**Found in:** Phase 691, section 5 ("A non-iterable transfer list says `5 is not
iterable` here, where Node's Web IDL reading says …"). It was never a row of
the table, so it was not visible as open work.

## Where it came from

`9c3fce14` (2026-11-17, "Implement module workers and structured clone") is
the first commit that reads a `postMessage` transfer argument through the
iterator, in `reject_nonempty_message_transfer_list`. Phase 640 (`9008dbb2`)
moved that read into `message_transfer_list` and did not change it. The
iterator's wording is therefore the wording of the first read, not something a
later phase introduced.

## Why it survived

- **Nothing names the sentence.** The suites for the transfer list checked the
  serializer's own refusals (`Found invalid value in transferList.`), and no
  suite fed a primitive to the transfer argument.
- **The gap sat in a "still open" paragraph.** Phase 691 named it, and its row
  was already struck, so no table line showed it.

## Lesson

A refusal that a reference engine words its own way is a sentence to check, not
only a class. The cheap probe is one call per primitive kind, and the suite
should pin the sentence and the class, as Phase 813's does.
