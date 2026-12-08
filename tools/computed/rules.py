"""The rule-list differential's cases: a `<style>` sheet, read, written and read again.

One case is a page with one `<style>` element holding a stylesheet of one to
three rules, and a program that reads the sheet and its rule objects back, writes
to the sheet with `insertRule`/`deleteRule`, reads the result of each write, and
then hands `insertRule` three rules a sheet cannot take and reads the errors.
Nothing on the page is styled by the sheet — the questions are about the object
model, not about a computed value — so the elements the sheet names are there
only to make the selectors mean something.
"""

from __future__ import annotations

import argparse
import json
import random

# Every page carries these two, whatever it asks: the first says the declaration
# API still reads what the page wrote, the second that an element with no style
# reads empty. The references agree about both, and a case whose canary moves is
# refused rather than graded.
CANARY = (("canary", "cssText", "margin-top: 7px;"),
          ("canary-off", "cssText", ""),
          ("canary-off", "length", "0"))

CANARY_HTML = '<div id="canary" style="margin-top: 7px"></div><div id="canary-off"></div>'

# The program's helpers: a rule list is live and a write can leave index `i` with
# no rule behind it, so every read of an index is guarded and every write is
# wrapped. An index that moved and a write that threw are answers, not crashes.
HELPERS = (
    "function txt(i) { var r = sheet.cssRules[i]; return r ? r.cssText : 'none'; }",
    "function sel(i) { var r = sheet.cssRules[i]; return r && r.selectorText !== undefined"
    " ? r.selectorText : 'none'; }",
    "function sty(i) { var r = sheet.cssRules[i]; return r && r.style ? r.style.cssText"
    " : 'none'; }",
    "function len() { return sheet.cssRules.length; }",
    "function at(i) { return sheet.cssRules[i]; }",
    # A group rule's `cssText` holds newlines, and an answer is one line: they are
    # written as `\\n` on both sides of the comparison rather than dropped, so a
    # difference in the layout of a group rule is still an answer.
    "function flat(v) { return String(v).replace(/\\r/g, '\\\\r').replace(/\\n/g, '\\\\n'); }",
)

CANARY_CODE = (
    "OUT('canary:cssText | hits=' + document.getElementById('canary').style.cssText);",
    "OUT('canary-off:cssText | hits=' + document.getElementById('canary-off').style.cssText);",
    "OUT('canary-off:length | hits=' + document.getElementById('canary-off').style.length);",
)

# The sheets a page starts with. `rules` is how many rules the sheet holds, which
# is what tells the corpus how many rule objects to read; it is part of the entry
# because a wrong count would ask about a rule that is not there.
SHEETS = [
    # -- one rule, the smallest sheet there is
    {"group": "one", "text": "p { color: red }", "rules": 1},
    {"group": "one", "text": "p { }", "rules": 1},
    {"group": "one", "text": "* { margin: 0 }", "rules": 1},
    {"group": "one", "text": ".a { padding: 1px 2px }", "rules": 1},
    {"group": "one", "text": "#p { color: red !important }", "rules": 1},
    # -- two rules: an index and an insertion point matter
    {"group": "two", "text": "p { color: red } div { color: blue }", "rules": 2},
    {"group": "two", "text": "p { color: red } div { }", "rules": 2},
    {"group": "two", "text": "p{color:red}div{color:blue}", "rules": 2},
    {"group": "two", "text": "p { color: red } p { color: blue }", "rules": 2},
    # -- a selector that is a list, and one that is not a simple one
    {"group": "selector", "text": ".a, .b { color: red }", "rules": 1},
    {"group": "selector", "text": "p > div + span ~ em { color: red }", "rules": 1},
    {"group": "selector", "text": "p:hover::before { color: red }", "rules": 1},
    {"group": "selector", "text": "[data-x='1'] { color: red }", "rules": 1},
    # -- a value that is not a declaration the grammar takes, and a custom property
    {"group": "value", "text": "p { color: nope }", "rules": 1},
    {"group": "value", "text": "p { --x: 7px }", "rules": 1},
    {"group": "value", "text": "p { color: red; color: blue }", "rules": 1},
    # -- three rules: deleting the middle one leaves the other two
    {"group": "three", "text": "p { color: red } div { } span { margin: 1px }", "rules": 3},
    {"group": "three", "text": "em { color: red } p { } div { margin: 1px }", "rules": 3},
    # -- an `@media` rule: a rule object with rules of its own
    {"group": "media", "text": "@media (min-width: 100px) { p { color: red } }", "rules": 1,
     "media": (0,)},
    {"group": "media", "text": "p { color: red } @media screen { div { color: blue } }", "rules": 2,
     "media": (1,)},
    {"group": "media", "text": "@media print { }", "rules": 1, "media": (0,)},
    {"group": "media", "text": "@media screen and (min-width: 10px) { div { color: blue } }",
     "rules": 1, "media": (0,)},
    {"group": "media", "text": "em { color: blue } @media print { p { color: red } }", "rules": 2,
     "media": (1,)},
    # -- a comment between the rules, and whitespace that a sheet keeps
    {"group": "text", "text": "/* x */ p { color: red }", "rules": 1},
    {"group": "text", "text": "p { color: red; } div{color:blue;}", "rules": 2},
    # -- a sheet with a `media` attribute (Phase 857): the sheet exists whatever
    #    the query answers, and its MediaList starts as the attribute's text.
    #    Phase 949 asks `not` and an unknown type among the attributes too:
    #    the object model does not turn on what the query answers.
    {"group": "media-sheet", "text": "p { color: red }", "rules": 1, "attr": "print"},
    {"group": "media-sheet", "text": "em { margin: 2px }", "rules": 1, "attr": "screen"},
    {"group": "media-sheet", "text": "div { }", "rules": 1, "attr": "print"},
    {"group": "media-sheet", "text": "p { color: red }", "rules": 1, "attr": "not print"},
    {"group": "media-sheet", "text": "em { color: blue }", "rules": 1, "attr": "not all"},
    {"group": "media-sheet", "text": "div { }", "rules": 1, "attr": "bogus"},
]

# What a case does to its sheet. `code` runs in order with `sheet` already bound;
# `probes` are what is read afterwards, in the order they are asked.
WRITES = [
    {"group": "insert", "name": "insert-at-0",
     "try": "took = sheet.insertRule('div { color: blue }', 0);",
     "probes": [("w:return", "String(took)"), ("w:length", "len()"),
                ("w:at0", "txt(0)"), ("w:sel0", "sel(0)"), ("w:style0", "sty(0)")]},
    {"group": "insert", "name": "insert-in-middle",
     "try": "took = sheet.insertRule('em { color: blue }', 1);",
     "probes": [("w:return", "String(took)"), ("w:length", "len()"),
                ("w:at1", "txt(1)")]},
    {"group": "insert", "name": "insert-at-end",
     "try": "took = sheet.insertRule('em { color: blue }', len());",
     "probes": [("w:return", "String(took)"), ("w:length", "len()"),
                ("w:last", "txt(len() - 1)")]},
    {"group": "insert", "name": "insert-important",
     "try": "took = sheet.insertRule('em { color: blue !important }', 0);",
     "probes": [("w:return", "String(took)"), ("w:at0", "txt(0)"),
                ("w:prio", "at(0) && at(0).style ? at(0).style.getPropertyPriority('color') : 'none'")]},
    {"group": "insert", "name": "insert-media",
     "try": "took = sheet.insertRule('@media (min-width: 10px) { em { color: blue } }', 0);",
     "probes": [("w:return", "String(took)"), ("w:at0", "txt(0)"),
                ("w:media", "at(0) && at(0).media ? at(0).media.mediaText : 'none'"),
                ("w:inner", "at(0) && at(0).cssRules && at(0).cssRules[0] ? "
                            "at(0).cssRules[0].cssText : 'none'")]},
    {"group": "insert", "name": "insert-selector-list",
     "try": "took = sheet.insertRule('.c, .d { color: blue }', 0);",
     "probes": [("w:return", "String(took)"), ("w:at0", "txt(0)"), ("w:sel0", "sel(0)")]},
    {"group": "delete", "name": "delete-0",
     "try": "took = sheet.deleteRule(0);",
     "probes": [("w:return", "String(took)"), ("w:length", "len()"), ("w:at0", "txt(0)")]},
    {"group": "delete", "name": "delete-last",
     "try": "took = sheet.deleteRule(len() - 1);",
     "probes": [("w:return", "String(took)"), ("w:length", "len()"), ("w:at0", "txt(0)")]},
    {"group": "media", "name": "media-set-print",
     "try": "sheet.media.mediaText = 'print';",
     "probes": [("m:after", "sheet.media ? sheet.media.mediaText : 'none'"),
                ("m:len", "sheet.media ? String(sheet.media.length) : 'none'"),
                ("m:attr", "document.querySelector('style') ?"
                 " document.querySelector('style').getAttribute('media') : 'no-el'"),
                ("m:pcolor", "getComputedStyle(document.getElementById('p')).color")]},
    {"group": "media", "name": "media-append-screen",
     "try": "sheet.media.appendMedium('screen');",
     "probes": [("m:after", "sheet.media ? sheet.media.mediaText : 'none'"),
                ("m:len", "sheet.media ? String(sheet.media.length) : 'none'"),
                ("m:attr", "document.querySelector('style') ?"
                 " document.querySelector('style').getAttribute('media') : 'no-el'")]},
    {"group": "media", "name": "media-delete-print",
     "try": "sheet.media.deleteMedium('print');",
     "probes": [("m:after", "sheet.media ? sheet.media.mediaText : 'none'"),
                ("m:len", "sheet.media ? String(sheet.media.length) : 'none'"),
                ("m:attr", "document.querySelector('style') ?"
                 " document.querySelector('style').getAttribute('media') : 'no-el'")]},
    {"group": "media", "name": "attr-change-print",
     # A repeated attribute write must replace a list edit even when its text
     # equals the attribute's old text. Read the live list before the cascade.
     "try": "document.querySelector('style').setAttribute('media', 'print'); "
            "sheet.media.mediaText = 'screen'; "
            "document.querySelector('style').setAttribute('media', 'print');",
     "probes": [("m:early", "sheet.media.mediaText"),
                ("m:earlyItem", "String(sheet.media.item(0))"),
                ("m:color", "getComputedStyle(document.getElementById('p')).color"),
                ("m:mediaText", "sheet.media ? sheet.media.mediaText : 'none'"),
                ("m:attr", "document.querySelector('style') ?"
                 " document.querySelector('style').getAttribute('media') : 'no-el'")]},
    {"group": "media", "name": "attr-remove",
     "try": "document.querySelector('style').removeAttribute('media');",
     "probes": [("m:early", "sheet.media.mediaText"),
                ("m:color", "getComputedStyle(document.getElementById('p')).color"),
                ("m:mediaText", "sheet.media ? sheet.media.mediaText : 'none'"),
                ("m:attr", "document.querySelector('style') ?"
                 " document.querySelector('style').getAttribute('media') : 'no-el'")]},
    {"group": "read-after-write", "name": "insert-then-read-rule",
     "try": "took = sheet.insertRule('em { margin: 2px }', 0);",
     "probes": [("w:parent", "at(0) ? String(at(0).parentStyleSheet === sheet) : 'none'"),
                ("w:margin", "at(0) && at(0).style ? at(0).style.getPropertyValue('margin')"
                            " : 'none'"),
                ("w:index", "String(at(0) === sheet.cssRules[0])")]},
]

# Rules a sheet cannot take: `insertRule` throws for each, the message is not the
# question (the two references word it differently) but the error's name and the
# fact that the list is unchanged are.
BAD = [
    ("empty", ""),
    ("no-block", "p"),
    ("no-selector", "{ color: red }"),
    ("unclosed", "p { color: red"),
    ("import", '@import "x.css";'),
    ("media-no-query", "@media { p { color: red } }"),
    ("extra-brace", "p { color: red } }"),
    ("at-rule-unknown", "@nope x;"),
    ("declaration-only", "color: red"),
]

READS = [
    ("sheets:length", "document.styleSheets.length"),
    ("sheets:type", "document.styleSheets[0].type"),
    ("sheets:disabled", "String(document.styleSheets[0].disabled)"),
    ("sheets:href", "String(document.styleSheets[0].href)"),
    ("sheets:media",
     "document.styleSheets[0].media ? document.styleSheets[0].media.mediaText"
     " : 'none'"),
    ("sheets:mediaType", "document.styleSheets[0].media ?"
     " typeof document.styleSheets[0].media : 'none'"),
    ("sheets:mediaLen", "document.styleSheets[0].media ?"
     " String(document.styleSheets[0].media.length) : 'none'"),
    ("sheets:mediaItem0", "document.styleSheets[0].media &&"
     " document.styleSheets[0].media.item(0) !== null ?"
     " document.styleSheets[0].media.item(0) : 'none'"),
    ("sheets:mediaStr", "document.styleSheets[0].media ?"
     " String(document.styleSheets[0].media) : 'none'"),
    ("sheets:mediaIdx", "document.styleSheets[0].media ?"
     " String(document.styleSheets[0].media['print']) : 'none'"),
    ("own:mediaText", "(function () { var own = new CSSStyleSheet();"
     " return own.media ? own.media.mediaText : 'none'; })()"),
    ("own:len", "(function () { var own = new CSSStyleSheet({media: 'print'});"
     " return own.media ? String(own.media.length) : 'none'; })()"),
    ("rules:length", "sheet.cssRules.length"),
]

# The six questions a rule object answers. A sheet is allowed not to have a rule
# at an index — a sheet whose only rule is an empty `@media` block may hold none —
# so every read says `none` rather than throwing, and "there is no rule here" is
# an answer the two references can be compared on.
RULE_ASKS = [
    ("cssText", "txt({i})"),
    ("selectorText", "sel({i})"),
    ("styleText", "sty({i})"),
    ("type", "at({i}) ? at({i}).type : 'none'"),
    ("ident", "String(at({i}) !== undefined && at({i}) === sheet.cssRules.item({i}))"),
    ("parent", "at({i}) ? String(at({i}).parentStyleSheet === sheet) : 'none'"),
    ("mediaText", "at({i}) && at({i}).media ? at({i}).media.mediaText : 'none'"),
    ("inner0", "at({i}) && at({i}).cssRules ? at({i}).cssRules.length : 'none'"),
]


def _rule_asks(index: int, media: bool = False) -> list[tuple[str, str]]:
    """The questions a rule object answers, about the rule at `index`."""
    wanted = RULE_ASKS if media else [ask for ask in RULE_ASKS
                                      if ask[0] not in ("mediaText", "inner0")]
    return [(f"rule{index}:{suffix}", expr.replace("{i}", str(index)))
            for suffix, expr in wanted]


def vocabulary() -> list[dict]:
    """Every sheet, write and bad rule the corpus draws from, and their counts."""
    entries: list[dict] = []
    for sheet in SHEETS:
        entries.append({"group": sheet["group"], "kind": "sheet", "text": sheet["text"]})
    for write in WRITES:
        entries.append({"group": write["group"], "kind": "write", "text": write["name"]})
    for name, text in BAD:
        entries.append({"group": name, "kind": "bad", "text": text})
    return entries


def make_case(seed: int, index: int) -> dict:
    """One page, one sheet, one write, three bad rules and the program that reads them."""
    rng = random.Random(f"rule:{seed}:{index}")
    sheet = rng.choice(SHEETS)
    write = rng.choice(WRITES)
    media = set(sheet.get("media", ()))

    lines = ["function OUT(s) { console.log(s); }", "var sheet = document.styleSheets[0];",
             *HELPERS]
    asks: list[list[str]] = []
    decl: dict[str, str] = {}

    for key, expr in READS:
        lines.append(f"OUT('sheet:{key} | hits=' + flat({expr}));")
        asks.append(["sheet", key])
        decl[f"sheet:{key}"] = f"style text {sheet['text']!r}"
    for rule in range(sheet["rules"]):
        for key, expr in _rule_asks(rule, rule in media):
            lines.append(f"OUT('sheet:{key} | hits=' + flat({expr}));")
            asks.append(["sheet", key])
            decl[f"sheet:{key}"] = f"style text {sheet['text']!r}, rule {rule}"

    lines.append("{ var took = undefined; var wErr = 'none'; try {")
    lines.append("    " + write["try"])
    lines.append("  } catch (x) { wErr = String(x.name); }")
    lines.append("  OUT('sheet:w:throw | hits=' + wErr); }")
    asks.append(["sheet", "w:throw"])
    decl["sheet:w:throw"] = f"style text {sheet['text']!r}, then {write['name']}"
    for key, expr in write["probes"]:
        lines.append(f"OUT('sheet:{key} | hits=' + flat({expr}));")
        asks.append(["sheet", key])
        decl[f"sheet:{key}"] = f"style text {sheet['text']!r}, then {write['name']}"

    for name, text in BAD:
        lines.append("{ var err = 'none'; try { sheet.insertRule(%s, sheet.cssRules.length); }"
                     " catch (x) { err = String(x.name); } }" % (json.dumps(text),))
        lines.append(f"OUT('sheet:bad:{name} | hits=' + err);")
        asks.append(["sheet", f"bad:{name}"])
        decl[f"sheet:bad:{name}"] = f"insertRule({text!r})"
    lines.append("OUT('sheet:bad:length | hits=' + sheet.cssRules.length);")
    asks.append(["sheet", "bad:length"])
    decl["sheet:bad:length"] = "after the three bad rules"

    for element, suffix, _ in CANARY:
        asks.append([element, suffix])
        decl[f"{element}:{suffix}"] = "the canary"
    lines.extend(CANARY_CODE)

    attr = sheet.get("attr", "")
    open_tag = f"<style media=\"{attr}\">{sheet['text']}</style>" if attr else f"<style>{sheet['text']}</style>"
    html = ("<!DOCTYPE html><html><head><title>rule list case</title>"
            + open_tag + "</head><body>"
            "<p id=\"p\">a</p><div id=\"d\">b</div><span>c</span><em>d</em>"
            + CANARY_HTML + "</body></html>")

    # The mutation control's page: one rule of the sheet rewritten, on the page the
    # engine alone reads. The write is chosen so that the sheet keeps its shape —
    # same rule count — and the declaration the rule names is one of another value
    # in the same grammar.
    others = [other for other in SHEETS
              if other["rules"] == sheet["rules"]
              and tuple(other.get("media", ())) == tuple(sheet.get("media", ()))
              and other.get("attr", "") == sheet.get("attr", "")
              and other["text"] != sheet["text"]]
    perturb = None
    if others:
        old = open_tag
        chosen = rng.choice(others)
        new = (f"<style media=\"{chosen['attr']}\">{chosen['text']}</style>"
               if chosen.get("attr") else f"<style>{chosen['text']}</style>")
        if html.count(old) == 1:
            perturb = {"field": "html", "old": old, "new": new,
                       "asks": [[element, key] for element, key in asks
                                if element == "sheet" and not key.startswith("bad:")]}

    return {"name": f"case-{index:04d}", "html": html, "code": "\n".join(lines) + "\n",
            "asks": asks, "decl": decl, "perturb": perturb, "sheet": sheet["text"],
            "write": write["name"]}


def make_cases(count: int, seed: int = 1) -> list[dict]:
    return [make_case(seed, number) for number in range(1, count + 1)]


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="the rule-list differential's cases")
    parser.add_argument("--count", type=int, default=200)
    parser.add_argument("--seed", type=int, default=1)
    parser.add_argument("--case", type=int, default=0)
    parser.add_argument("--show", action="store_true")
    parser.add_argument("--vocabulary", action="store_true")
    args = parser.parse_args(argv)
    if args.vocabulary:
        entries = vocabulary()
        groups: dict[str, int] = {}
        for entry in entries:
            groups[entry["group"]] = groups.get(entry["group"], 0) + 1
        print(f"{len(entries)} entries, {sum(groups.values())} of them asked")
        print("  " + ", ".join(f"{name} {count}" for name, count in groups.items()))
        for entry in entries:
            print(f"  {entry['kind']:5s} {entry['group']:16s} {entry['text']!r}")
        return 0
    cases = make_cases(args.count, args.seed)
    if args.case:
        case = cases[args.case - 1]
        print(case["html"])
        print(case["code"])
        print(f"{len(case['asks'])} answers; sheet {case['sheet']!r}, write {case['write']}")
        return 0
    spread: dict[str, int] = {}
    for case in cases:
        spread[case["sheet"]] = spread.get(case["sheet"], 0) + 1
    print(f"{len(cases)} cases, {sum(len(c['asks']) for c in cases)} answers, "
          f"{len(spread)} distinct sheets")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
