# Malformed media-query grammar was ignored

**Finding 924.** A media query that does not parse must match nothing, including when prefixed by `not`. The parser accepted dangling `and`, repeated modifiers, extra media-type tokens, and misplaced `or`; string-based evaluators could consequently apply malformed queries.

Phase 924 validates the single-query structure and routes `matchMedia`, stylesheet media, and `@media` evaluation through the shared parser. Its focused suite passes. Canonical `MediaList` serialization, invalid feature values, and empty comma-list alternatives remain open in [task 915](../tasks/915-a-malformed-media-query-matches.md).
