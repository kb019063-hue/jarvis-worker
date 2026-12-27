# Phase 1370: comment dump fields stay on one line

Human DOM dumps include page-controlled comments and processing instructions.
`terminal_safe` already refuses terminal control sequences, but deliberately
preserves tabs and newlines for other output. In a comment dump those bytes
could make a forged line or indentation. `terminal_safe_line` first applies the
existing filter, then writes those two characters visibly as `\n` and `\t`.
Comment data and processing-instruction target and data use it; DOM values and
multiline console output are unchanged. This is a partial fix: other dump
fields still need their own single-line treatment.

The regression suite checks an injected line, tab, escape byte, unchanged DOM
data and valid UTF-8. The real CLI was also exercised with an HTML comment
containing a newline and a tab.
