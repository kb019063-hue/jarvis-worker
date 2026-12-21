# Finding 1264 — attribute selector namespaces were not resolved

The selector parser resolved namespace prefixes on type selectors but rejected
them in attribute selectors, and the matcher stored no attribute namespace URI
to compare. CSSOM serialization also kept an explicit empty prefix, such as
`[|href]`, instead of serializing it as `[href]`.

Phase 1264 resolves declared prefixes for attribute selectors, matches their
expanded names, preserves wildcard matching, and serializes an explicit empty
prefix as the unprefixed attribute name. A focused suite covers CSSOM,
stylesheet matching and the no-namespace distinction. See
[Phase 1264](../phases/1264-attribute-selector-namespace-resolution.md).
