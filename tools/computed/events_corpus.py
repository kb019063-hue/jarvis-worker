"""The events differential's cases: a dispatch, its three phases and its listeners.

One case is a page of ten hosts, each a three-deep chain (`#h0 > #h0m > #h0b`), a
second button outside them, two canaries, and a programme of questions about
`dispatchEvent`: the order capture, target and bubble run in; listeners in the
order they were registered, and a capture listener before a bubble one at the
target; `stopPropagation` and `stopImmediatePropagation`; `preventDefault`, the
return value and `defaultPrevented`; `once`, and a listener removed or added while
the event is being dispatched; `handleEvent` objects and the same function added
twice; `composedPath`, `currentTarget` and `target`; an event dispatched from
inside its own dispatch; `CustomEvent` and the constructor's defaults; the
`AbortSignal` option; and the three throws.

Two things make this lane honest, and both were learned the hard way:

- **Every question owns an element and an event type.** A listener added by one
  question is a listener on a type no other question dispatches, so no question
  can see what another did.
- **Every listener is wrapped.** A listener that throws is reported to the page as
  an uncaught error and does *not* propagate out of `dispatchEvent` — so a
  listener body that throws silently answers `''`, and an empty answer agrees with
  itself in all three implementations. Here each listener body is wrapped and
  pushes `!Name:message` into the journal instead, and the journal starts with
  `start`, so an empty log cannot pass for an answer.
"""

from __future__ import annotations

import argparse
import json
import random

CANARY = (("canary", "cssText", "margin-top: 7px;"),
          ("canary-off", "cssText", ""),
          ("canary-off", "length", "0"))

CANARY_HTML = '<div id="canary" style="margin-top: 7px"></div><div id="canary-off"></div>'

CANARY_CODE = (
    "OUT('canary:cssText | hits=' + document.getElementById('canary').style.cssText);",
    "OUT('canary-off:cssText | hits=' + document.getElementById('canary-off').style.cssText);",
    "OUT('canary-off:length | hits=' + document.getElementById('canary-off').style.length);",
)

#: `journal` holds the log; `listening` wraps a listener body so a throw is an entry
#: and not a vanished question; `el` reaches an element by id.
HELPERS = (
    "function journal() { var l = ['start'];"
    " return { p: function (s) { l.push(String(s)); },"
    " t: function () { return l.join(','); } }; }",
    "function listening(j, fn) { return function (e) {"
    " try { fn(j, e); } catch (x) { j.p('!' + x.name + ':' + x.message); } }; }",
    "function safe(f) { try { var v = f(); return v === undefined ? 'undefined'"
    " : String(v); } catch (x) { return '!' + x.name; } }",
    "function el(i) { return document.getElementById(i); }",
)

#: Ten hosts, each a chain three deep, so bubbling and capture have somewhere to go.
HOSTS = "".join(
    f'<div id="h{n}"><div id="h{n}m"><button id="h{n}b">b{n}</button></div></div>'
    for n in range(10))

#: Every question names its own host (`h0`…`h9`) and its own event type (`t0`…`tN`),
#: so no listener one question registers can ever see another question's dispatch.
READS: list[tuple[str, str]] = [
    # -- the three phases
    ("order", "var j = journal(), o = el('h0'), m = el('h0m'), b = el('h0b');"
              " o.addEventListener('t0', listening(j, function (j, e) { j.p('o' + e.eventPhase); }));"
              " m.addEventListener('t0', listening(j, function (j, e) { j.p('m' + e.eventPhase); }));"
              " b.addEventListener('t0', listening(j, function (j, e) { j.p('b' + e.eventPhase); }));"
              " b.dispatchEvent(new Event('t0', { bubbles: true })); return j.t();"),
    ("capture", "var j = journal(), o = el('h1'), m = el('h1m'), b = el('h1b');"
                " o.addEventListener('t1', listening(j, function (j, e) { j.p('oc' + e.eventPhase); }), true);"
                " m.addEventListener('t1', listening(j, function (j, e) { j.p('mc' + e.eventPhase); }), true);"
                " b.addEventListener('t1', listening(j, function (j, e) { j.p('b' + e.eventPhase); }));"
                " b.dispatchEvent(new Event('t1', { bubbles: true })); return j.t();"),
    ("no-bubble", "var j = journal(), o = el('h2'), b = el('h2b');"
                  " o.addEventListener('t2', listening(j, function (j) { j.p('o'); }));"
                  " b.addEventListener('t2', listening(j, function (j) { j.p('b'); }));"
                  " b.dispatchEvent(new Event('t2')); return j.t();"),
    ("bubbles-flag", "var j = journal(), o = el('h3'), b = el('h3b');"
                     " o.addEventListener('t3', listening(j, function (j) { j.p('o'); }));"
                     " b.addEventListener('t3', listening(j, function (j, e) {"
                     " j.p('b' + String(e.bubbles)); }));"
                     " b.dispatchEvent(new Event('t3', { bubbles: true })); return j.t();"),
    # -- listeners at one target
    ("listener-order", "var j = journal(), b = el('h4b');"
                       " b.addEventListener('t4', listening(j, function (j) { j.p(1); }));"
                       " b.addEventListener('t4', listening(j, function (j) { j.p(2); }));"
                       " b.addEventListener('t4', listening(j, function (j) { j.p(3); }));"
                       " b.dispatchEvent(new Event('t4')); return j.t();"),
    ("capture-before-bubble", "var j = journal(), b = el('h5b');"
                              " b.addEventListener('t5', listening(j, function (j) { j.p('b'); }));"
                              " b.addEventListener('t5', listening(j, function (j) { j.p('c'); }), true);"
                              " b.dispatchEvent(new Event('t5')); return j.t();"),
    ("duplicate-listener", "var j = journal(), b = el('h6b');"
                           " var f = listening(j, function (j) { j.p('f'); });"
                           " b.addEventListener('t6', f); b.addEventListener('t6', f);"
                           " b.dispatchEvent(new Event('t6')); return j.t();"),
    ("handle-event", "var j = journal(), b = el('h7b');"
                     " b.addEventListener('t7', { handleEvent: listening(j, function (j, e) {"
                     " j.p('h' + e.type); }) });"
                     " b.dispatchEvent(new Event('t7')); return j.t();"),
    ("listener-added-during", "var j = journal(), b = el('h8b');"
                              " b.addEventListener('t8', listening(j, function (j) {"
                              " j.p('1'); b.addEventListener('t8', listening(j, function (j) {"
                              " j.p('2'); })); }));"
                              " b.dispatchEvent(new Event('t8')); return j.t();"),
    # -- what stops a dispatch
    ("stop-propagation", "var j = journal(), m = el('h9m'), o = el('h9'), b = el('h9b');"
                         " o.addEventListener('t9', listening(j, function (j) { j.p('o'); }));"
                         " m.addEventListener('t9', listening(j, function (j, e) {"
                         " j.p('m'); e.stopPropagation(); }));"
                         " b.addEventListener('t9', listening(j, function (j) { j.p('b'); }));"
                         " b.dispatchEvent(new Event('t9', { bubbles: true })); return j.t();"),
    ("stop-immediate", "var j = journal(), m = el('h0m'), b = el('h0b');"
                       " m.addEventListener('t10', listening(j, function (j) { j.p('m'); }));"
                       " b.addEventListener('t10', listening(j, function (j, e) {"
                       " j.p('1'); e.stopImmediatePropagation(); }));"
                       " b.addEventListener('t10', listening(j, function (j) { j.p('2'); }));"
                       " b.dispatchEvent(new Event('t10', { bubbles: true })); return j.t();"),
    ("stop-propagation-same-target", "var j = journal(), b = el('h1b');"
                                     " b.addEventListener('t11', listening(j, function (j, e) {"
                                     " j.p('1'); e.stopPropagation(); }));"
                                     " b.addEventListener('t11', listening(j, function (j) { j.p('2'); }));"
                                     " b.dispatchEvent(new Event('t11')); return j.t();"),
    # -- preventDefault and the return value
    ("prevent-default", "var j = journal(), b = el('h2b');"
                        " b.addEventListener('t12', listening(j, function (j, e) {"
                        " e.preventDefault(); j.p(String(e.defaultPrevented)); }));"
                        " var ev = new Event('t12', { cancelable: true });"
                        " var r = b.dispatchEvent(ev);"
                        " return j.t() + ' r=' + r + ' d=' + String(ev.defaultPrevented);"),
    ("prevent-uncancelable", "var j = journal(), b = el('h3b');"
                             " b.addEventListener('t13', listening(j, function (j, e) {"
                             " j.p(String(e.cancelable)); e.preventDefault(); }));"
                             " var ev = new Event('t13'); var r = b.dispatchEvent(ev);"
                             " return j.t() + ' r=' + r + ' d=' + String(ev.defaultPrevented);"),
    ("return-value", "var j = journal(), b = el('h4b');"
                     " b.addEventListener('t14', listening(j, function (j) { j.p('x'); }));"
                     " var ev = new Event('t14', { cancelable: true });"
                     " ev.preventDefault(); var r = b.dispatchEvent(ev);"
                     " return j.t() + ' r=' + r + ' d=' + String(ev.defaultPrevented);"),
    ("prevent-then-return-value", "var j = journal(), b = el('h5b');"
                                  " b.addEventListener('t15', listening(j, function (j, e) {"
                                  " e.preventDefault(); j.p(String(e.returnValue)); }));"
                                  " var ev = new Event('t15', { cancelable: true });"
                                  " var r = b.dispatchEvent(ev);"
                                  " return j.t() + ' r=' + r + ' rv=' + String(ev.returnValue);"),
    # -- a listener's lifetime
    ("once", "var j = journal(), b = el('h6b');"
             " b.addEventListener('t16', listening(j, function (j) { j.p('a'); }), { once: true });"
             " b.dispatchEvent(new Event('t16')); b.dispatchEvent(new Event('t16'));"
             " return j.t();"),
    ("once-object-and-capture", "var j = journal(), b = el('h7b');"
                                " b.addEventListener('t17', listening(j, function (j, e) {"
                                " j.p('c' + e.eventPhase); }), { capture: true });"
                                " b.addEventListener('t17', listening(j, function (j, e) {"
                                " j.p('b' + e.eventPhase); }), { capture: false });"
                                " b.dispatchEvent(new Event('t17')); return j.t();"),
    ("remove-during", "var j = journal(), b = el('h8b');"
                      " var f = listening(j, function (j) { j.p('f');"
                      " b.removeEventListener('t18', f); });"
                      " b.addEventListener('t18', f);"
                      " b.addEventListener('t18', listening(j, function (j) { j.p('g'); }));"
                      " b.dispatchEvent(new Event('t18')); b.dispatchEvent(new Event('t18'));"
                      " return j.t();"),
    ("abort-signal", "var j = journal(), b = el('h9b');"
                     " var ac = new AbortController();"
                     " b.addEventListener('t19', listening(j, function (j) { j.p('a'); }),"
                     " { signal: ac.signal });"
                     " b.dispatchEvent(new Event('t19')); ac.abort();"
                     " b.dispatchEvent(new Event('t19'));"
                     " return j.t() + ' ' + String(ac.signal.aborted);"),
    ("remove-listener", "var j = journal(), b = el('h0b');"
                        " var f = listening(j, function (j) { j.p('f'); });"
                        " b.addEventListener('t20', f); b.dispatchEvent(new Event('t20'));"
                        " b.removeEventListener('t20', f); b.dispatchEvent(new Event('t20'));"
                        " return j.t() + ' ' + String(b.dispatchEvent(new Event('t20')));"),
    # -- the event itself
    ("composed-path", "var j = journal(), b = el('h1b');"
                      " b.addEventListener('t21', listening(j, function (j, e) {"
                      " var p = e.composedPath();"
                      " j.p(p.length + ' ' + p[0].id + ' ' + p[p.length - 1].nodeName); }));"
                      " b.dispatchEvent(new Event('t21', { bubbles: true })); return j.t();"),
    ("current-target", "var j = journal(), o = el('h2'), b = el('h2b');"
                       " o.addEventListener('t22', listening(j, function (j, e) {"
                       " j.p(e.currentTarget.id + '/' + e.target.id); }));"
                       " b.addEventListener('t22', listening(j, function (j, e) {"
                       " j.p(e.currentTarget.id + '/' + e.target.id); }));"
                       " b.dispatchEvent(new Event('t22', { bubbles: true })); return j.t();"),
    ("event-defaults", "var e = new Event('t23');"
                       " return [e.bubbles, e.cancelable, e.composed, e.defaultPrevented,"
                       " e.eventPhase, String(e.target), e.isTrusted, e.type].join(',');"),
    ("custom-event", "var j = journal(), b = el('h3b');"
                     " b.addEventListener('t24', listening(j, function (j, e) {"
                     " j.p(e.detail.n + ' ' + e.type + ' ' + String(e instanceof CustomEvent)); }));"
                     " b.dispatchEvent(new CustomEvent('t24', { detail: { n: 1 } }));"
                     " return j.t();"),
    ("window-target", "var j = journal();"
                      " window.addEventListener('t25', listening(j, function (j, e) {"
                      " j.p(String(e.target === window) + ' ' + e.eventPhase); }));"
                      " window.dispatchEvent(new Event('t25')); return j.t();"),
    ("document-capture", "var j = journal(), b = el('h4b');"
                         " document.addEventListener('t26', listening(j, function (j, e) {"
                         " j.p('d' + e.eventPhase); }), true);"
                         " b.addEventListener('t26', listening(j, function (j, e) {"
                         " j.p('b' + e.eventPhase); }));"
                         " b.dispatchEvent(new Event('t26', { bubbles: true })); return j.t();"),
    ("stop-and-prevent", "var j = journal(), m = el('h5m'), b = el('h5b');"
                         " b.addEventListener('t27', listening(j, function (j, e) {"
                         " e.stopPropagation(); e.preventDefault(); j.p('b'); }));"
                         " m.addEventListener('t27', listening(j, function (j) { j.p('m'); }));"
                         " var ev = new Event('t27', { bubbles: true, cancelable: true });"
                         " var r = b.dispatchEvent(ev);"
                         " return j.t() + ' r=' + r + ' d=' + String(ev.defaultPrevented);"),
]

MUTATIONS: list[tuple[str, str]] = [
    ("type-renamed", "var j = journal(), b = el('h6b');"
                     " b.addEventListener('t28', listening(j, function (j) { j.p('a'); }));"
                     " b.dispatchEvent(new Event('t28'));"
                     " b.dispatchEvent(new Event('t28x'));"
                     " return j.t() + ' ' + String(b.dispatchEvent(new Event('t28')));"),
    ("two-captures", "var j = journal(), o = el('h7'), b = el('h7b');"
                     " o.addEventListener('t29', listening(j, function (j) { j.p('oc'); }), true);"
                     " b.addEventListener('t29', listening(j, function (j) { j.p('b'); }), true);"
                     " b.dispatchEvent(new Event('t29', { bubbles: true })); return j.t();"),
]

ERRORS: list[tuple[str, str]] = [
    ("dispatch-not-an-event", "el('h8b').dispatchEvent({}); return 'ok';"),
    ("listener-not-a-function", "el('h8b').addEventListener('t30', 5); return 'ok';"),
    ("empty-type", "el('h9b').addEventListener('', function () {}); return 'ok';"),
    ("dispatch-during-dispatch",
     "var j = journal(), b = el('h9b');"
     " b.addEventListener('t31', listening(j, function (j, e) {"
     " j.p(safe(function () { b.dispatchEvent(e); return 'ok'; })); }));"
     " b.dispatchEvent(new Event('t31')); return j.t();"),
    ("removed-before-dispatch",
     "var j = journal(), b = el('h0b');"
     " var f = listening(j, function (j) { j.p('f'); });"
     " b.addEventListener('t32', f); b.removeEventListener('t32', f);"
     " b.dispatchEvent(new Event('t32')); return j.t();"),
    ("signal-already-aborted",
     "var j = journal(), b = el('h1b'); var ac = new AbortController(); ac.abort();"
     " b.addEventListener('t33', listening(j, function (j) { j.p('a'); }),"
     " { signal: ac.signal });"
     " b.dispatchEvent(new Event('t33')); return j.t();"),
]


def vocabulary() -> list[dict]:
    entries: list[dict] = []
    for name, _ in READS:
        entries.append({"group": "read", "kind": "read", "text": name})
    for name, _ in MUTATIONS:
        entries.append({"group": "mutation", "kind": "mutation", "text": name})
    for name, _ in ERRORS:
        entries.append({"group": "error", "kind": "error", "text": name})
    return entries


def make_case(seed: int, index: int, size: int = 0) -> dict:
    rng = random.Random(f"events:{seed}:{index}")
    wanted = size or rng.randint(10, 14)
    chosen = rng.sample(READS, min(wanted, len(READS)))
    mutation = rng.choice(MUTATIONS)

    lines = ["function OUT(s) { console.log(s); }", *HELPERS]
    asks: list[list[str]] = []
    decl: dict[str, str] = {}
    for name, body in chosen:
        lines.append(f"OUT('ev:read:{name} | hits=' + safe(function () {{ {body} }}));")
        asks.append(["ev", f"read:{name}"])
        decl[f"ev:read:{name}"] = name
    name, body = mutation
    lines.append(f"OUT('ev:mut:{name} | hits=' + safe(function () {{ {body} }}));")
    asks.append(["ev", f"mut:{name}"])
    decl[f"ev:mut:{name}"] = name
    for name, body in ERRORS:
        lines.append(f"OUT('ev:err:{name} | hits=' + safe(function () {{ {body} }}));")
        asks.append(["ev", f"err:{name}"])
        decl[f"ev:err:{name}"] = name

    for element, suffix, _ in CANARY:
        asks.append([element, suffix])
        decl[f"{element}:{suffix}"] = "the canary"
    lines.extend(CANARY_CODE)

    html = ("<!DOCTYPE html><html><head><title>events case</title></head><body>"
            f'<div id="out">outside</div>{HOSTS}' + CANARY_HTML + "</body></html>")

    # The mutation control's page: one event type renamed, so a listener registered
    # under the old name never fires. `t0` is dispatched by the `order` question and
    # by nothing else, and the text to move is on the page once.
    perturb = None
    old = '<div id="h1m"><button id="h1b">'
    new = '<div id="h1m"><div id="h1x"><button id="h1b">'
    if html.count(old) == 1:
        perturb = {"field": "html", "old": old, "new": new,
                   "asks": [[element, key] for element, key in asks]}
    return {"name": f"case-{index:04d}", "html": html, "code": "\n".join(lines) + "\n",
            "asks": asks, "decl": decl, "perturb": perturb}


def make_cases(count: int, seed: int = 1, size: int = 0) -> list[dict]:
    return [make_case(seed, number, size) for number in range(1, count + 1)]


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="the events differential's cases")
    parser.add_argument("--count", type=int, default=200)
    parser.add_argument("--seed", type=int, default=1)
    parser.add_argument("--size", type=int, default=0, help="read questions per case")
    parser.add_argument("--case", type=int, default=0)
    parser.add_argument("--vocabulary", action="store_true")
    args = parser.parse_args(argv)
    if args.vocabulary:
        entries = vocabulary()
        groups: dict[str, int] = {}
        for entry in entries:
            groups[entry["group"]] = groups.get(entry["group"], 0) + 1
        print(f"{len(entries)} entries: " + ", ".join(f"{n} {c}" for n, c in groups.items()))
        for entry in entries:
            print(f"  {entry['kind']:8s} {entry['group']:14s} {entry['text']!r}")
        return 0
    cases = make_cases(args.count, args.seed, args.size)
    if args.case:
        case = cases[args.case - 1]
        print(case["html"])
        print(case["code"])
        print(f"{len(case['asks'])} answers")
        return 0
    print(f"{len(cases)} cases, {sum(len(c['asks']) for c in cases)} answers")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
