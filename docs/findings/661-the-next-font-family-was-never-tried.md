# Finding 661 — the next font family was never tried

For lists with no restricted `unicode-range`, font-family resolution kept
only the first known family. A cmap miss or failed source then jumped to
installed fallback, bypassing the next named family. This made rendering
host-dependent even when the author supplied the intended fallback font.
Phase 656 had recorded this as a separate remaining font-matching task.

Phase 661 retains all known families/mapped generics for string-based text
matching. Supported style/weight matching precedes cmap checks; a miss moves
to the next family rather than another weight of the same family. Public
family introspection returns the first stable family ID; private list IDs
are not exposed as family names. Single-unrestricted-family installed RTL
fallback preserves the old common-space/run behavior. Explicit lists honor
the named order. Font loading stays lazy and source/CORS policy is unchanged.

The wider family-list space also needs exact cache identities. Codepoint
keys previously truncated family IDs to 13 bits; shaped keys truncated a
face pointer to 16 folded bits. A structured equality key now includes full
identity, size/weight/shear and path kind. The standalone suite deliberately
loads two family IDs 8,192 apart and two simultaneously live font objects
1 MiB apart to catch those aliases, without loading thousands of fonts.

Independent fontTools 4.69.1 fixtures carry known 20/40/60px advances and
nonoverlapping cmaps, including supplementary and Hebrew characters. The
real CLI checker improves **1/12 → 12/12** with the same fixtures, measuring
known ink extent and 1,200 black pixels through the independent PNG reader.
The standalone suite adds **316 checks** for matching, lazy loading,
introspection, installed names/generics, 240 seeded list-order probes,
cache aliases and actual layout. This is not an external-browser screenshot
comparison. Full gates, commands, costs and limits are recorded in
[Phase 661](../phases/661-the-next-named-font-is-a-fallback.md).

**Still open:** cluster/variation-sequence fallback, async font loading,
negative caching, bounded list-resolution storage and wider cache lifetime
concerns, plus the other font gaps in the roadmap. General per-codepoint
family traversal is not all of CSS Fonts or a reference shaping engine.
