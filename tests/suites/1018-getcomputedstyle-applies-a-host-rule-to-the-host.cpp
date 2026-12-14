// Phase 1018, finding 1018: the cascade `getComputedStyle` reads applies a
// `:host` rule to the host element. The shadow tree's sheet — the `<style>` a
// script puts in the tree the element roots — was collected for every element
// inside the tree and for none of the host itself, and the script selector
// parser took `:host` for a state nothing is ever in, so a rule that named the
// host was dropped before any cascade could see it. The layout resolver
// matched host rules (Phase 909 gave `:host()` its argument's specificity),
// and the paint was right where the read-back was black: twelve hosts, and
// ten of them read `rgb(0, 0, 0)` where Chromium 158 reads the colour of the
// `:host` rule that wins (the task row, measured 8 December 2026).
//
// The oracle is the task row's table, measured against Chromium 158, and CSS
// Scoping 1 §3.3 for the tree context: at an equal layer a normal declaration
// of the document beats one of the tree, an `!important` one of the tree beats
// one of the document, and the specificity settles rules of one tree against
// each other — §3.1 gives `:host()` a pseudo-class plus its argument.
TEST(getcomputedstyle_applies_a_host_rule_to_the_host) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page(
        "<!doctype html><html><head><style>"
        "#h4{color:rgb(9,0,0)} #h7{color:rgb(9,0,0)} #h6{color:rgb(3,0,0) !important}"
        " :host{color:rgb(5,0,0) !important}"
        "</style></head><body>"
        "<div id=h1></div><div id=h2 class=k></div><div id=h3 class=k></div>"
        "<div id=h4></div><div id=h5></div><div id=h6></div><div id=h7></div>"
        "<div id=h9></div><div id=h10></div><div id=h11></div><div id=h12></div>"
        "<div id=h14></div><div id=h15></div><div id=h16 class=k></div><div id=h17 class=k></div>"
        "<div id=h18 class=k></div><div id=h19 class=k></div><div id=h20 class=k></div>"
        "<div id=h21></div><div id=h22 class=k></div>"
        "<div id=h23 class=k></div><div id=h24 class=k></div><div id=h25 class=k></div>"
        "<div id=h26 class=k></div><div id=h27 class=k></div><div id=h28 class=k></div><div id=h29></div>"
        "<div id=h30 class=k></div><div id=h31 class=k></div><div id=h32 class=k></div><div id=h33 class=k></div>"
        "<div id=h34 class=k></div><div id=h35 class=k></div><div id=h36 class=k></div><div id=h37 class=k></div>"
        "<div id=h38 class=k></div><div id=h39></div><div id=h40></div><div id=h41 class=c></div>"
        "<div id=h42 class=k></div>"
        "<div id=hd style=\"color:rgb(7,0,0)\"></div>"
        "<script>"
        "function tree(id, css, mode) {"
        "  document.getElementById(id).attachShadow({mode: mode || 'open'}).innerHTML ="
        "    '<style>' + css + '</style><span>s</span>';"
        "}"
        "function treex(id, css) {"
        "  var el = document.createElement('x-a'); el.id = id; el.className = 'c';"
        "  document.body.appendChild(el);"
        "  el.attachShadow({mode: 'open'}).innerHTML = '<style>' + css + '</style><span>s</span>';"
        "}"
        "tree('h1', ':host(div){color:rgb(1,0,0)} :host{color:rgb(2,0,0)}');"
        "tree('h2', ':host{color:rgb(2,0,0)} :host(.k){color:rgb(1,0,0)} :host{color:rgb(3,0,0)}');"
        "tree('h3', ':host(#h3.k){color:rgb(1,0,0)} :host(div){color:rgb(2,0,0)}');"
        "tree('h4', ':host(#h4.k){color:rgb(1,0,0)}');"
        "tree('h5', ':host{color:rgb(1,1,1)} :host{color:rgb(2,2,2)}');"
        "tree('h6', ':host{color:rgb(2,0,0) !important}');"
        "tree('h7', ':host{color:rgb(1,0,0)} :host{color:rgb(2,0,0) !important}');"
        "tree('h10', ':host{color:rgb(2,0,0) !important}');"
        "tree('h11', 'div{color:rgb(6,0,0)}');"
        "tree('h12', ':host{color:rgb(2,0,0)}', 'closed');"
        "tree('h14', ':host{color:rgb(8,0,0)}');"
        "tree('h15', ':host{color:rgb(8,0,0)}');"
        "tree('h16', ':host(.k){color:rgb(1,1,1)} :host(#h16.k){color:rgb(2,2,2)}');"
        "tree('h17', ':host(#h17.k){color:rgb(2,2,2)} :host(.k){color:rgb(1,1,1)}');"
        "tree('h18', ':host:not(.nomatch){color:rgb(1,2,3)}');"
        "tree('h19', ':host(.k):not(.z){color:rgb(1,2,3)}');"
        "tree('h20', ':host(:not(.nomatch)){color:rgb(1,2,3)}');"
        "tree('h21', ':host:host{color:rgb(1,2,3)}');"
        "tree('h22', ':host(.k):host(.k){color:rgb(1,2,3)}');"
        "tree('h23', '*:host{color:rgb(1,2,3)}');"
        "tree('h24', '*|*:host{color:rgb(1,2,3)}');"
        "tree('h25', ':host:is(.k){color:rgb(1,2,3)}');"
        "tree('h26', ':is(:host, .nomatch){color:rgb(1,2,3)}');"
        "tree('h27', ':where(:host, .inner){color:rgb(1,2,3)}');"
        "tree('h28', ':not(:host, .inner){color:rgb(1,2,3)}');"
        "tree('h29', ':is(:host){color:rgb(1,2,3)}');"
        "tree('h30', ':is(*):host{color:rgb(1,2,3)}');"
        "tree('h31', ':is(:host(.nomatch), .inner){color:rgb(1,2,3)}');"
        "tree('h32', ':is(:host):not(.z){color:rgb(1,2,3)}');"
        "tree('h33', ':is(:host, .inner):not(.z){color:rgb(1,2,3)}');"
        "tree('h34', ':host(:has(i)){color:rgb(1,2,3)}');"
        "tree('h35', ':host(.c,.d){color:rgb(1,2,3)}');"
        "tree('h36', ':host(.c, .nomatch){color:rgb(1,2,3)}');"
        "tree('h37', ':host(:not(.nomatch)){color:rgb(1,2,3)}');"
        "tree('h38', ':host:not(:host(.nomatch)){color:rgb(1,2,3)}');"
        "tree('h39', ':not(:not(:host)){color:rgb(1,2,3)}');"
        "tree('h40', ':is(:is(:host)){color:rgb(1,2,3)}');"
        "tree('h41', ':host:is(:host(.c)){color:rgb(1,2,3)}');"
        "tree('h42', ':host(.a .b){color:rgb(1,2,3)}');"
        "treex('h43', '@namespace url(http://www.w3.org/2000/svg); :host(x-a){color:rgb(1,2,3)}');"
        "treex('h44', '@namespace url(http://www.w3.org/2000/svg); :host{color:rgb(1,2,3)}');"
        "treex('h45', '@namespace url(http://www.w3.org/1999/xhtml); :host(x-a){color:rgb(1,2,3)}');"
        "treex('h46', '@namespace url(http://www.w3.org/2000/svg); :host(*){color:rgb(1,2,3)}');"
        "treex('h47', '@namespace url(http://www.w3.org/2000/svg); @namespace h url(http://www.w3.org/1999/xhtml); :host(h|x-a){color:rgb(1,2,3)}');"
        "treex('h48', '@namespace url(http://www.w3.org/2000/svg); :host(*|x-a){color:rgb(1,2,3)}');"
        "treex('h49', '@namespace url(http://www.w3.org/2000/svg); :host(|x-a){color:rgb(1,2,3)}');"
        "treex('h50', '@namespace url(http://www.w3.org/2000/svg); :host(.c){color:rgb(1,2,3)}');"
        "treex('h51', '@namespace url(http://www.w3.org/2000/svg); span{color:rgb(4,5,6)}');"
        "treex('h52', '@namespace url(http://www.w3.org/1999/xhtml); span{color:rgb(4,5,6)}');"
        "treex('h53', '@namespace url(http://www.w3.org/2000/svg); :is(:host){color:rgb(1,2,3)}');"
        "treex('h54', '@namespace url(http://www.w3.org/1999/xhtml); :is(:host){color:rgb(1,2,3)}');"
        "treex('h55', '@namespace url(http://www.w3.org/1999/xhtml); :is(:host(.a), .b){color:rgb(1,2,3)}');"
        "treex('h56', '@namespace url(http://www.w3.org/1999/xhtml); :where(:host(.a)){color:rgb(1,2,3)}');"
        "treex('h57', '@namespace s url(http://www.w3.org/2000/svg); :is(:host){color:rgb(1,2,3)}');"
        "treex('h58', ':host(.c){color:rgb(1,2,3)}');"
        "treex('h59', '@namespace url(http://www.w3.org/1999/xhtml); :host(.c){color:rgb(1,2,3)}');"
        "treex('h60', '@namespace url(http://www.w3.org/2000/svg); :host(:has(i)){color:rgb(1,2,3)}');"
        "treex('h61', '@namespace s url(http://www.w3.org/2000/svg); :host(s|x-a){color:rgb(1,2,3)}');"
        "treex('h62', '@namespace url(http://www.w3.org/1999/xhtml); :host(s|x-a){color:rgb(1,2,3)}');"
        "treex('h63', '@namespace url(http://www.w3.org/1999/xhtml); :host:is(.c){color:rgb(1,2,3)}');"
        "</script></body></html>");
    js.notify_document_loaded();
    js.eval(R"JS(
        var failures = [];
        function ok(label, got, want) {
            if (String(got) !== String(want)) failures.push(label + ': ' + got + ' != ' + want);
        }
        function color(id) { return getComputedStyle(document.getElementById(id)).color; }
        function innercolor(id) { return getComputedStyle(document.getElementById(id).shadowRoot.querySelector('span')).color; }

        // ---- the task row's table, line by line, the rules inside the tree ----
        // Line 1: `:host(div)` (0,1,1) beats `:host` (0,1,0) in the tree's own sheet.
        ok('line 1', color('h1'), 'rgb(1, 0, 0)');
        // Line 2: `:host(.k)` (0,2,0) beats two bare `:host` rules, whatever the order.
        ok('line 2', color('h2'), 'rgb(1, 0, 0)');
        // Line 3: `:host(#h3.k)` (1,2,0) beats `:host(div)` (0,1,1).
        ok('line 3', color('h3'), 'rgb(1, 0, 0)');
        // Line 4: a normal rule of the document beats a normal rule of the tree,
        // whatever the specificity — #h4 (1,0,0) over :host(#h4.k) (1,2,0).
        ok('line 4', color('h4'), 'rgb(9, 0, 0)');

        // ---- what the lines stand for ----
        // Source order settles two rules of one tree at the same specificity.
        ok('tree source order', color('h5'), 'rgb(2, 2, 2)');
        // An !important declaration of the tree beats an !important one of the
        // document (§3.3, the inner tree wins the important ones).
        ok('tree important beats document important', color('h6'), 'rgb(2, 0, 0)');
        // And it beats everything the document says normally: the tree's own
        // source order still decides between the tree's two rules.
        ok('tree important beats document normal', color('h7'), 'rgb(2, 0, 0)');
        // The element's own inline style is the outer context: it wins a normal
        // declaration, and loses an !important one to the tree (CSS Cascade 5
        // §6.1 compares the tree context before what is attached to the element).
        var h9 = document.getElementById('h9');
        h9.style.color = 'rgb(4,0,0)';
        ok('inline beats tree normal', color('h9'), 'rgb(4, 0, 0)');
        var h10 = document.getElementById('h10');
        h10.style.color = 'rgb(4,0,0) !important';
        ok('inline important loses to tree important',
           getComputedStyle(h10).color, 'rgb(2, 0, 0)');
        // A rule of the tree that names no host styles the tree's contents, not
        // the host: the host reads its default colour, not the rule's.
        ok('a plain rule of the tree does not style the host', color('h11'), 'rgb(0, 0, 0)');
        // A closed root styles the host exactly as an open one.
        ok('closed root', color('h12'), 'rgb(2, 0, 0)');
        // A sheet of the tree under a media query takes part when the query
        // matches and stays out when it does not, like a document sheet: the
        // owner element's attribute feeds the sheet's list (Phase 864).
        document.getElementById('h14').shadowRoot.querySelector('style')
            .setAttribute('media', '(min-width: 5000px)');
        ok('tree sheet under a refusing query', color('h14'), 'rgb(0, 0, 0)');
        document.getElementById('h15').shadowRoot.querySelector('style')
            .setAttribute('media', '(min-width: 1px)');
        ok('tree sheet under a matching query', color('h15'), 'rgb(8, 0, 0)');
        // §3.1: the argument of :host() counts, whatever the order of the rules.
        ok('argument specificity, first order', color('h16'), 'rgb(2, 2, 2)');
        ok('argument specificity, second order', color('h17'), 'rgb(2, 2, 2)');

        // ---- the watch's send-back of 10 December: in its own shadow tree
        // the host has no features. `:host`, `:host(...)` and
        // `:host-context(...)` match it and nothing else does, so a compound
        // that puts anything beside a :host matches nothing — the condition
        // belongs in the argument, which is what :host(.k) is. ----
        ok('host beside :not matches nothing', color('h18'), 'rgb(0, 0, 0)');
        ok('host(.k) beside :not matches nothing', color('h19'), 'rgb(0, 0, 0)');
        // `:host(:not(...))` is how the condition is written, and it matches.
        ok('the condition inside the argument', color('h20'), 'rgb(1, 2, 3)');
        // Two of the family beside each other match when both do.
        ok('host:host', color('h21'), 'rgb(1, 2, 3)');
        ok('host(.k):host(.k)', color('h22'), 'rgb(1, 2, 3)');

        // ---- the watch's second take: `*` is a part of the compound like
        // any other, and the host has no feature for it to match ----
        ok('universal beside host matches nothing', color('h23'), 'rgb(0, 0, 0)');
        ok('universal of any namespace beside host matches nothing', color('h24'), 'rgb(0, 0, 0)');
        // A functional list beside the bare :host still refuses, however
        // well its argument would do on the host's features.
        ok('host beside :is matches nothing', color('h25'), 'rgb(0, 0, 0)');
        // Without a top-level :host the compound can still name the host
        // through the argument: only the :host branches can answer, every
        // other branch asks the host's features.
        ok('is with a host branch matches', color('h26'), 'rgb(1, 2, 3)');
        ok('where with a host branch matches', color('h27'), 'rgb(1, 2, 3)');
        ok('not with a host branch matches nothing', color('h28'), 'rgb(0, 0, 0)');
        ok('is of nothing but :host matches', color('h29'), 'rgb(1, 2, 3)');

        // ---- the watch's third take: the rule, not the list. A compound
        // can be about the host only through :host-family parts and an
        // :is/:where/:not judged branch by branch the same way; any other
        // simple selector fails the compound, and :host() takes one
        // compound — no list, no :has() — whose rule the browser drops. ----
        ok('is of * beside host matches nothing', color('h30'), 'rgb(0, 0, 0)');
        ok('is with no answering host branch matches nothing', color('h31'), 'rgb(0, 0, 0)');
        ok('not beside is with a feature branch matches nothing', color('h32'), 'rgb(0, 0, 0)');
        ok('the same with the answering shape', color('h33'), 'rgb(0, 0, 0)');
        var sheet34 = document.getElementById('h34').shadowRoot.querySelector('style');
        ok('host of a :has is dropped', color('h34'), 'rgb(0, 0, 0)');
        ok('host of a :has drops the rule', sheet34.sheet.cssRules.length, 0);
        var sheet35 = document.getElementById('h35').shadowRoot.querySelector('style');
        ok('host of a list is dropped', color('h35'), 'rgb(0, 0, 0)');
        ok('host of a list drops the rule', sheet35.sheet.cssRules.length, 0);
        var sheet36 = document.getElementById('h36').shadowRoot.querySelector('style');
        ok('host of a two-entry list is dropped', color('h36'), 'rgb(0, 0, 0)');
        ok('host of a two-entry list drops the rule', sheet36.sheet.cssRules.length, 0);
        ok('host of a :not is kept and matches', color('h37'), 'rgb(1, 2, 3)');
        ok('host beside not of a host question matches', color('h38'), 'rgb(1, 2, 3)');
        ok('not of not of host matches', color('h39'), 'rgb(1, 2, 3)');
        ok('is of is of host matches', color('h40'), 'rgb(1, 2, 3)');
        ok('host beside is of a host question matches', color('h41'), 'rgb(1, 2, 3)');
        var sheet42 = document.getElementById('h42').shadowRoot.querySelector('style');
        ok('host of a combinator argument drops the rule', sheet42.sheet.cssRules.length, 0);

        // ---- the watch's fourth take: the sheet's default namespace. A
        // compound of a sheet that declares one is of it, whatever its
        // parts — the one exempt being the compound whose own part is
        // :host, which is not of the sheet's tree. ----
        ok('host of a type of another namespace is nothing', color('h43'), 'rgb(0, 0, 0)');
        ok('bare host answers under a default namespace', color('h44'), 'rgb(1, 2, 3)');
        ok('host of the default namespace is', color('h45'), 'rgb(1, 2, 3)');
        ok('host of * is of the default namespace', color('h46'), 'rgb(0, 0, 0)');
        ok('host of a prefixed type is of the prefix', color('h47'), 'rgb(1, 2, 3)');
        ok('host of an any-namespace type is any', color('h48'), 'rgb(1, 2, 3)');
        ok('host of a no-namespace type is none', color('h49'), 'rgb(0, 0, 0)');
        ok('the default namespace gates the argument compound', color('h50'), 'rgb(0, 0, 0)');
        ok('the default namespace gates a general compound', innercolor('h51'), 'rgb(0, 0, 0)');
        ok('and passes when the element is of it', innercolor('h52'), 'rgb(4, 5, 6)');
        ok('is of host is gated by the default namespace', color('h53'), 'rgb(0, 0, 0)');

        // ---- the watch's fifth take: the gate reaches the functional
        // arguments, and the @namespace rule is a rule of the sheet. Under
        // an HTML default namespace the host IS of the default namespace,
        // yet the browser styles nothing through `:is(:host)` — a `:host`
        // inside a functional argument of a sheet with a default namespace
        // is no question about the host at all. A prefix-only declaration
        // refuses nothing, and the `@namespace` rule itself is counted by
        // `cssRules`. ----
        ok('is of host is refused under an html default too', color('h54'), 'rgb(0, 0, 0)');
        ok('is of a host question and a plain branch is refused', color('h55'), 'rgb(0, 0, 0)');
        ok('where of a host question is refused', color('h56'), 'rgb(0, 0, 0)');
        ok('a prefix-only declaration refuses nothing', color('h57'), 'rgb(1, 2, 3)');
        ok('the gate on the argument passes when the host is of it', color('h58'), 'rgb(1, 2, 3)');
        var sheet59 = document.getElementById('h59').shadowRoot.querySelector('style');
        ok('the namespace rule is counted with the style rule', sheet59.sheet.cssRules.length, 2);
        var sheet61 = document.getElementById('h60').shadowRoot.querySelector('style');
        ok('the namespace rule is counted when the style rule is dropped', sheet61.sheet.cssRules.length, 1);
        ok('host of a declared-prefixed type is kept and asks the argument', sheet61.sheet.cssRules.length, 1);
        var sheet62 = document.getElementById('h61').shadowRoot.querySelector('style');
        ok('a declared prefix keeps the rule', sheet62.sheet.cssRules.length, 2);
        ok('host of a type of another namespace is nothing', color('h61'), 'rgb(0, 0, 0)');
        var sheet62 = document.getElementById('h62').shadowRoot.querySelector('style');
        ok('an undeclared prefix drops the rule', sheet62.sheet.cssRules.length, 1);
        ok('an is beside the host refuses under a default namespace too', color('h63'), 'rgb(0, 0, 0)');
        // A `:host` rule of the document styles nothing: the host is matched
        // from its own tree, and the document has none of it. The head's
        // `:host` is !important on purpose — had it matched, it would have
        // beaten #hd's inline declaration and read rgb(5, 0, 0).
        ok('a document :host rule styles nothing', color('hd'), 'rgb(7, 0, 0)');

        // ---- the script matcher is where it was: a query walks a tree the
        // host is not in, and `:host` matches nothing there ----
        ok('querySelector :host', JSON.stringify(document.querySelector(':host')), 'null');
        ok('querySelector div:host', JSON.stringify(document.querySelector('div:host')), 'null');
        var threw = '';
        try { document.querySelector(':host(1)'); } catch (e) { threw = e.name; }
        ok('querySelector :host(1)', threw, 'SyntaxError');
        ok('shadow querySelector :host',
           JSON.stringify(document.getElementById('h1').shadowRoot.querySelector(':host')), 'null');
    )JS");
        auto failures = js.eval("failures.join('; ')").to_string();
    if (!failures.empty()) std::fprintf(stderr, "FAILURES: %s\n", failures.c_str());
    assert(failures.empty());
}
