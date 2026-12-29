# Phase 1474: the object spread asks the own-property internal method

Follow-through of [ROADMAP.md row 9](../../ROADMAP.md), the `Proxy` entry of
Language tier 2 — the door Phase 1416 left: the built-ins answer through the
traps, the language's own object literal still did not;
[finding 1474](../findings/1474-the-spread-asked-has-and-never-gotownpropertydescriptor.md).

## What was wrong

The object literal's spread (`{...source}`) and a destructuring rest
(`({a, ...rest} = source)`) are one algorithm, ECMA-262 §7.3.24
`CopyDataProperties`, and the engine already had it in one place,
`copy_data_properties` (`src/js/JsEval.cpp`), called by the tree-walker's
object-literal evaluation and by the bytecode VM's `OpObjectSpread` — so
whatever it got wrong, both interpreters got wrong alike.

It got the source's own-enumerability wrong. Step 5 of §7.3.24 asks the
source's `[[OwnPropertyKeys]]`, which it did; step 6.b.i asks
`[[GetOwnProperty]]` of each key as the key is reached, and the copy asked the
flattened `has` hook instead — `[[HasProperty]]`, the **`has` trap** for a
proxy, or its target when there is none. The two internal methods are not the
same question, and the copy was answering the wrong one:

- a key whose descriptor said `enumerable: false` was copied whenever `has`
  said yes, and its value read;
- a key the target did not own was copied when the `has` trap said yes;
- a proxy of an empty target copied **nothing**, because `has` forwarded to
  the empty target and answered no — which is why `({a, ...rest} = proxy)` gave
  an empty `rest` and `({...proxy})` an empty object.

Six test262 tests in `language/expressions/object/` had been failing on it, all
of them with `Actual []`:

```
object-spread-proxy-no-excluded-keys            object-rest-proxy-no-excluded-keys's pair
object-spread-proxy-ownkeys-returned-keys-order object-rest-proxy-ownkeys-returned-keys-order
object-spread-proxy-get-not-called-on-dontenum-keys
                                                object-rest-proxy-get-not-called-on-dontenum-keys
                                                object-rest-proxy-gopd-not-called-on-excluded-keys
```

Measured first, as the tree stood: the default test262 set was **15,624 of
15,686, 62 fail**, and `language/expressions/object` **1,163 of 1,169**. The
failing messages were read one by one (`run_test262.py --show 200`) — they name
the trap log the tests keep, not a value, which is what pointed at an internal
method rather than at a copy rule.

## The change

`copy_data_properties` takes a proxy source through the two internal methods
§7.3.24 names, in the shape `Object.assign` already uses since Phase 1415:

```cpp
if (js_value_is_proxy(source)) {
    for (const std::string& key : js_proxy_own_keys(source)) {          // [[OwnPropertyKeys]]
        if (is_excluded(key)) continue;
        const JsValue descriptor = js_proxy_get_own_property_descriptor(source, key);  // [[GetOwnProperty]]
        if (descriptor.is_undefined()) continue;
        const JsValue enumerable = descriptor.get_property("enumerable");
        if (!(enumerable.type == JsType::Boolean && enumerable.bool_val)) continue;
        target.define_property(key, source.get_property(key), PropertyMap::Default);   // [[Get]] → CreateDataProperty
    }
    return;
}
```

Everything else is unchanged: a non-proxy source keeps its snapshot walk (which
is what makes a getter that flips a later key's enumerability observed), and
the executable-string and cross-origin Window paths are untouched. The excluded
names are skipped **before** the descriptor is asked, which is the test262
`gopd-not-called-on-excluded-keys` half; the value is read only after the
descriptor says the key is enumerable, which is the
`get-not-called-on-dontenum-keys` half.

The source is `[[OwnPropertyKeys]]`' order, so the proxy's trap order is the
copy order — symbols among the strings, never gathered after them.

## Evidence

Node v22.22.3 answered every snippet the suite holds, on the same afternoon,
and the two interpreters answer them alike:

| question | before | after, and Node |
| :--- | :--- | :--- |
| `({...p})`, p a proxy of `{}`, `ownKeys` → `[sym,"foo","0"]` | `ownKeys`, then nothing copied | `ownKeys`, `gopd`+`get` for each, symbol copied, key order `0,foo,Symbol()` |
| a key whose `gopd` says `enumerable: false` | copied, value read | skipped, value never read |
| a key whose `gopd` answers `undefined` | copied when `has` said yes | dropped without a read |
| `({a, ...rest} = p)`, `ownKeys` → `["a","b"]` | `get:a`, `ownKeys`, `rest` empty | `get:a`, `ownKeys`, `gopd:b`, `get:b`; `rest` = `{b}` |
| a symbol key with a `get` trap | — | copied, value from the trap |
| a proxy of `Object("ab")` | nothing | `0,1` and `o[1] === "b"` |
| a revoked proxy | nothing copied, no throw | `TypeError: Cannot perform 'ownKeys' on a proxy that has been revoked` |
| `gopd` reporting non-configurable on a key the target lacks; `ownKeys` omitting a key of a non-extensible target; `ownKeys` repeating a key | the trap was never asked | the proxy's own sentence, each |

- **test262** (default set, pinned `2e58f87d8350`), `main` `6ac3139` against
  this head: **15,669 → 15,675 of 15,686 pass, 6 gained, 0 lost** — the six
  `object-{spread,rest}-proxy-*` tests above; `language/expressions/object`
  is 100% either way. At the claim commit `77a4027` the same six were the
  difference between 15,624 and 15,630.
- **Suite**:
  `tests/suites/1474-the-object-spread-and-rest-ask-the-own-property-internal-method.cpp`
  (new) — 21 cases, every expected answer read from Node v22.22.3, each run on
  both interpreters through `agree()`. The proxies are written
  `new Proxy(target, handler)`: the suite was first measured while the VM did
  not construct, with `Reflect.construct(Proxy, […])` to keep the whole suite
  graded on both paths, and Phase 1485's `OpConstruct` landed while the pull
  request waited, so the ordinary form is back.
- **Unmoved**: js-conformance 1,202/1,203; dom-conformance 678/678;
  url-conformance 1,188/1,188; xml-conformance 1,718/1,718; diff-trees
  1,500/1,500; diff-xml 3,000/3,000; WPT 19,863/20,837 with 974 listed failures
  and 0 unlisted; verify-bytecode 1,074/1,074 agree.
- **`make test`** aborts in this sandbox at
  `worker_concurrent_startup_nested_and_clean_shutdown`
  (`tests/test_suite.cpp:22662`, `done === 8`), and a build of `main`
  `6ac3139` aborts at the same assertion in the same sandbox: it is not this
  change's, the suite passes alone on both heads, and CI's unit job is the
  authority for the whole run.

`make fuzz` was not run: it wants `build-asan/litebird`, and the sanitizer
build is CI's (docs/rules/done.md).

## Not in this phase

The VM's construction and its `e.constructor.name` were found by this phase's
probes — `new F()` answering `undefined`, `new Proxy({}, {})` calling the
constructor without `new` — and Phase 1485 added `OpConstruct` while the pull
request waited, so this phase no longer records them as open. The `Object` half
of the `ownkeys-returned-keys-order` family is Phase 1416's.
