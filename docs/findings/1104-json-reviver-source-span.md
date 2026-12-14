# Finding 1104: a reviver's source was copied whether or not it was read

`JsonParser::parse_value` built the `source` string for every primitive it
parsed: `m_text.substr(start, m_pos - start)` stored in a `std::string`. The
value is correct and the copy is invisible in the result, but it is paid
before the reviver is asked anything, so a reviver that ignores its third
argument — `(key, value) => value` — allocates one string per primitive for
nothing. The map of §25.5.5's walk keeps the entry either way; the cost is the
copy, not the lookup.

Phase 1104 keeps the span (`std::string_view`) and makes the string in
`internalize`, for every value that carries a source, immediately before the
reviver is called. The parse no longer copies; the walk still makes one string
per value, so a reviver that ignores `source` pays one copy rather than two.
The observable text is unchanged, byte for byte; the suite of Phase 1104 asserts
the same spellings, escapes, trimmed root and duplicate-key rule as the earlier
suites, and passes on the old implementation too.
