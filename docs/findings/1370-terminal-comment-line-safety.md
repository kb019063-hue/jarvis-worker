# Finding 1370: a comment could forge a terminal dump line

The human DOM dump embedded comment and processing-instruction data after
`terminal_safe`, which lets newline and tab through. A page could therefore
make its data appear as another dump line. Phase 1370 adds a single-line
filter for those fields; other dump fields remain open.
