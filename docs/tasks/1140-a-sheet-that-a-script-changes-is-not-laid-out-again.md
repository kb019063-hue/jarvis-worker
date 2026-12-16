# A sheet that a script changes is not laid out again

Found by the landing session on 15 December 2026 on the page that tried
#1120 (a nested style rule is a rule of its own; Lantern), and older than
it: `main` at `cec85c9` answers so without #1120.

A script deletes a rule (`deleteRule`), inserts one (`insertRule`), sets
a rule's `style` or its `selectorText`, or disables the sheet. In
Chromium 158 the page is laid out by the sheet as it now is. On `main`
the computed `color` and `display` follow the change and the layout does
not: the computed `width` and `offsetWidth` stay what they were.

| step | asked | Chromium 158 | on `main` |
| :--- | :--- | :--- | :--- |
| `.a { width: 10px; color: rgb(1, 2, 3); display: inline-block }`, then `sheet.deleteRule(0)` | width, `offsetWidth`, color and display of `.a` | `400px`, 400, `rgb(0, 0, 0)`, `block` | `10px`, 10, `rgb(0, 0, 0)`, `block` |
| `insertRule('.e { width: 70px; color: rgb(4, 5, 6); display: inline-block }', 0)` | the same of `.e` | `70px`, 70, `rgb(4, 5, 6)`, `inline-block` | `400px`, 400, `rgb(4, 5, 6)`, `inline-block` |
| the `style` of the rule `.c { width: 30px }` set to `width: 33px` | width and `offsetWidth` of `.c` | `33px`, 33 | `30px`, 30 |
| the `selectorText` of `.d { width: 40px }` set to `.zz` | the same of `.d` | `400px`, 400 | `40px`, 40 |
| `sheet.disabled = true` on the sheet of `.b { width: 20px }` | the same of `.b` | `400px`, 400 | `20px`, 20 |
| the text of the `<style>` element replaced by nothing | the same of `.c` | `400px`, 400 | `400px`, 400 |

It is the same whether or not anything was read before the change, and
for a rule inside an `@media` rule. Only the last line, the text of the
style element replaced, is laid out again.

**Met with #1120, which has not landed.** Until #1120 a rule nested in
a style rule styles nothing, so after `deleteRule(0)` takes the outer
rule away the elements have the widths of no rule, which is the
browser's answer, by accident. #1120 makes the nested rule style, and
its widths stay where the deletion is not laid out: 4 lines of the page
`nest` are lost at `b631ab3`, the widths after `deleteRule(0)` for the
sheets `.a { .b { width: 20px } width: 10px }`,
`.a { .b { width: 20px } }`, `.a { ; .b { width: 20px } }` and
`.a { .b { .d { width: 50px } } }`. The control is each of the four
written by hand without nesting (`.a .b { width: 20px }` and the like)
with every rule deleted: in all four `main` answers the control as #1120
answers the lost line, and the browser answers both with the widths of
no rule. The page has 621 lines; 48 are mended. #1120 went back on
15 December for its time alone; the page, the controls and the counts
are in the note 7750609565 in #1120. The watch that lands it puts these
4 lines under the rule of 14 December (`docs/rules/landing.md`, "What a
pull request shows and did not make") with this row.

**In progress, Phase 1143** ([phase](../phases/1143-cssom-layout-invalidation.md),
[finding](../findings/1143-cssom-layout-invalidation.md)): the draft makes
CSSOM edits invalidate layout and supplies the updated rules to its cascade.
Seven Chromium trials show 66 readings mended and none lost. **Still open:**
source replacement now creates a new CSSStyleSheet as Chromium does, but the
existing realm-wide CSSOM object cache retains every old sheet. In a 50,000
replacement test the candidate uses about 140 MiB peak RSS versus 14 MiB on
main. Fix that regression while retaining old-sheet and old-rule object
identity before declaring this task done. The linked-sheet CSSOM remains a
separate task (row 853); nested style rules remain #1120's task.
