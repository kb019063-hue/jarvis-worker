# 1170. `insert_node` adopted a `DocumentFragment` itself, while `nodes_from_arguments` and the replacement paths skipped `adopt_node`

Reproducing the `tp` item in `docs/tasks/1116-a-templates-content-has-the-pages-document.md`
(`tp` note `7712811321` in #1118) and probing all 17 DOM insertion and
replacement entry points against Chromium 158 and jsdom 31.0.0 traced the
mismatch to two places in `src/js/DomNodeBindings.cpp`:

1. **`insert_node` adopted `node` before expanding a `DocumentFragment`**:
   `insert_node` (`DomNodeBindings.cpp:360`) called `adopt_node(realm, *node, to)`
   on `node` itself before checking `node->is_document_fragment()`. In DOM
   §4.2.4 ("insert"), when *node* is a `DocumentFragment`, its children are
   removed from *node* first and each child in *nodes* is adopted into
   *parent*'s node document; *node* itself keeps its `ownerDocument` (even
   when *nodes* is empty). Adopting the fragment rebound `template.content` (or
   any foreign `DocumentFragment`) to the target document across `appendChild`,
   `insertBefore`, single-argument `prepend`/`append`/`before`/`after`, and
   `Range.prototype.insertNode`, causing elements and `<img>` tags later placed
   into `template.content` to belong to the active page document instead of the
   inert template document.

2. **`nodes_from_arguments`, `replaceChild`, `replaceWith`, and
   `replace_all_children` bypassed `adopt_node`**:
   - `nodes_from_arguments` (`DomNodeBindings.cpp:577`) appended converted
     arguments to its temporary `DocumentFragment` via `Node::append_child`,
     which mutated `m_owner` directly through `adopt_child` without calling
     `adopt_node`. When `pre_insert` later inserted that temporary fragment into
     `parent`, `from == to` was already true, so `adoptedCallback(oldDoc, newDoc)`
     never fired on multi-argument `prepend`, `append`, `before`, `after`,
     `replaceWith`, or `replaceChildren`.
   - `replaceChild`, `replaceWith`, and `replace_all_children` (`replaceChildren`)
     placed `node` via `Node::insert_before` / `Node::append_child` without
     calling `adopt_node`, skipping `adoptedCallback` on single-argument
     cross-document elements and `DocumentFragment` children alike.

Taking a `DocumentFragment`'s children first via `take_children()` and adopting
and inserting each moved child in tree order (and calling `pre_insert` per
argument in `nodes_from_arguments`) preserves the fragment's own
`ownerDocument`, queues `MutationObserver` records in spec order (`frag:+0/-N`
followed by `parent:+M/-K`, and nothing on an empty fragment), and enqueues
`adoptedCallback` before `connectedCallback` per child.

Resolved in [Phase 1170](../phases/1170-inserting-a-document-fragment-adopts-its-children.md);
`HTMLImageElement.prototype.complete` remains open in
`docs/tasks/1116-a-templates-content-has-the-pages-document.md`.
