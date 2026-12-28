# Finding 1307: the media prelude stopped inside a group

In `parse_rules`, every unquoted `{` ended the prelude, regardless of an open
parenthesis or bracket. CSS Syntax consumes a component value recursively:
within a group, nested blocks, semicolons and braces are part of that group,
not the containing at-rule's block. Consequently the stylesheet
`@media screen and (min-width: 1px { #p { color: red } }` has no rule in
Chromium 158; this engine made an `@media` rule and applied its child. It also
incorrectly recovered a following rule, which the unclosed group consumes.

This is not a blanket ban on unbalanced-looking preludes: in
`@media (unknown: foo(bar) {#p{color:red}}) {#p{color:blue}}`, the first
braced block belongs inside the group, which subsequently closes, and the
second is the actual media block. Strings, comments and escapes shield their
characters; a `;` inside a group does not terminate the at-rule. The new
media-specific stack in `src/js/DomStyleBindings.cpp` tracks those values.

Phase 1307's 200-reading browser trial and remaining differences are in the
[phase](../phases/1307-media-preludes-consume-component-values.md). CSSOM
`insertRule` still has separate, pre-existing failures for some balanced
inner blocks; the style/paint parser has separate recovery limitations.
