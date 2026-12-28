# Finding 913 — what the objects a tree hands out agree on

Status: **closed — nothing to fix**, and the second lane in a row to say so. The
lane is Phase 913's (`docs/phases/913-the-objects-a-tree-hands-out.md`): 200 pages,
**4,412 answers graded, 0 excluded, 0 disagreements, 0 unanswered, 0 refusals**.

jsdom 31.0.0 and Chromium 158.0.0 agree on every graded answer, and this engine
agrees with both on every one — over 41 question shapes across `classList`,
`relList`, `attributes`, `dataset`, the live collections and the static one.

## What agrees

- **A `DOMTokenList`**: `value` as a getter and as a setter (assigning
  `'  c   d '` rewrites the attribute to `c d`), `length`, `item()` and the index
  (including `item` past the end as `null`), `contains` (case-sensitive), `add`
  with several tokens at once and without duplicates, `remove` of a token that is
  not there, `toggle` with and without its force, `replace` returning false when the
  token is absent, `Array.from`, `forEach`, `keys`/`values`/`entries` and
  `Symbol.iterator`, and the `toStringTag` — `[object DOMTokenList]`.
- **Its validation**: an empty token is a `SyntaxError` and a token containing
  whitespace an `InvalidCharacterError`, from `add`, `remove` and `toggle` alike.
- **A `NamedNodeMap`**: `length`, `item()`, `getNamedItem`, the driver's own
  `attributes['data-x']`, the `Attr` behind an item (`nodeType` 2, `nodeName`,
  `localName`, `value`, `ownerElement`), the order the map keeps when an existing
  attribute is set again (the position does not move, the value changes),
  `setAttributeNode` with a node made by `createAttribute`, `removeAttribute`
  leaving `className` empty, and `hasAttribute` afterwards.
- **A `DOMStringMap`**: `data-x` read as `dataset.x` and `dataset.fooBar` read as
  `data-foo-bar`, writing through the map (`dataset.y = '2'`), `delete` removing
  the attribute, and `Object.keys` over the map.
- **Live against static**: `children`, `childNodes` and `getElementsByClassName`
  change under a reader that holds them, `querySelectorAll` does not, and `item()`
  and the index are the same entry in each.
- **A `relList`**: `value`, `length`, `contains`, and `supports('stylesheet')`.

## Why a second clean lane is a result and not an accident

Phase 881 found nothing in the walkers, and this finds nothing here. Between them
those two lanes cover the DOM surfaces that a page's own script touches most and
that a browser is judged on: walking, selecting, and the collections behind every
`querySelector`. Two independent implementations agreeing with this engine on
8,799 answers across them is evidence about a part of the engine that is *right*,
and the ledger files are the floors that keep it right.

It also moves the search. What the other lanes found sits in three places: the
cascade and the serialiser (806, 814, 847, 853, 894), the strictness of a refusal
(853's two `insertRule` rows, 859's `Attr` boundary), and a missing method (894's
`extend`). The next lane worth building is not another object model — it is an
oracle for one of those three areas, or for a place where these two references
*disagree*, where the third opinion is the engine's own behaviour and no
expectation exists yet.

## Rows

None. Nothing here is fixed or opened.
