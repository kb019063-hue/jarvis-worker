// Phase 1090, finding 1090: the last of the host cascade the engine refused
// where Chromium 158 agrees. Four truths, each measured against the browser
// on the watch's pages (task row 131, 12 December 2026):
//
//   `:host-context(...)` is the host question about the flat tree — the host
//   itself and every flat ancestor answer it, crossing a shadow boundary
//   upward; a tree descendant asks the same question on its own chain, so the
//   rule crosses to the tree's contents; `:is()`/`:not()` of it style; its
//   argument's specificity counts against `:host` whatever the rule order.
//
//   `:host:has(...)` — the `:has()` candidates are the shadow tree's
//   elements, never the host's light children, and a compound named
//   `:host:has(...)` crosses to the tree's descendants.
//
//   A `:not()` whose branches answer through a host question names the host
//   when the not is satisfied: `:not(:host(.x))` styles the host of another
//   feature class and crosses, where `:not(:host)` — the host IS a host —
//   styles nothing.
//
//   A universal type falls through a compound beside the host parts only
//   when a wrapper of them (`:is`/`:not`) is present: `*:is(:host)` styles
//   and crosses, `*:host` refuses.
//
// The argument of `:host-context` is one compound, as `:host`'s is: a list,
// a combinator or a `:has()` in it is no selector, and the sheet keeps no
// rule of it (CSS Scoping 1 §3.2 for the question, the watch's probes for
// the shapes Chromium 158 refuses).
TEST(host_context_and_host_has_follow_the_browser) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page(
        "<!doctype html><html><head></head><body class=outer><div id=out></div>"
        "<script>"
        "customElements.define('x-a', class extends HTMLElement {});"
        "customElements.define('x-n', class extends HTMLElement {});"
        "function treer(id, css) {"
        "  var h = document.createElement('x-a'); h.id = id; h.className = 'c';"
        "  var wrap = document.createElement('div'); wrap.className = 'wrap';"
        "  wrap.appendChild(h); document.getElementById('out').appendChild(wrap);"
        "  var root = h.attachShadow({mode: 'open'});"
        "  var st = document.createElement('style'); st.textContent = css; root.appendChild(st);"
        "  var span = document.createElement('span'); span.className = 'inner';"
        "  var b = document.createElement('b'); span.appendChild(b);"
        "  root.appendChild(span);"
        "  return root;"
        "}"
        "function treen(host_id, id, css) {"
        "  var nh = document.createElement('x-n'); nh.id = id;"
        "  document.getElementById(host_id).shadowRoot.appendChild(nh);"
        "  var nr = nh.attachShadow({mode: 'open'});"
        "  var st = document.createElement('style'); st.textContent = css; nr.appendChild(st);"
        "  var p = document.createElement('p'); nr.appendChild(p);"
        "}"
        "treer('c1', ':host-context(.c){color:rgb(1,0,0)}');"
        "treer('c3', ':host-context(.outer){color:rgb(1,1,0)}');"
        "treer('c4', ':host-context(.nomatch){color:rgb(1,0,0)}');"
        "treer('c5', ':host-context(.nomatch) .inner{color:rgb(1,0,0)}');"
        "treer('w1', ':is(:host-context(.outer)){color:rgb(2,0,0)}');"
        "treer('w2', ':host:is(:host-context(.outer)){color:rgb(2,1,0)}');"
        "treer('w3', ':not(:host-context(.nomatch)){color:rgb(2,2,0)}');"
        "treer('x1', ':host-context(.outer) .inner{color:rgb(3,0,0)}');"
        "treer('h1', ':host:has(.inner) b{color:rgb(3,1,0)}');"
        "treer('h4', ':host:has(span) .inner{color:rgb(3,2,0)}');"
        "treer('h5', ':host:has(i){color:rgb(4,0,0)}');"
        "document.getElementById('h5').innerHTML = '<i>s</i>';"
        "treer('h6', ':host:has(*){color:rgb(4,1,0)}');"
        "treer('s1', ':host{color:rgb(5,0,0)} :host-context(.outer){color:rgb(5,1,0)}');"
        "treer('s2', ':host-context(.outer){color:rgb(5,2,0)} :host{color:rgb(5,3,0)}');"
        "treer('n1', ':not(:host){color:rgb(1,1,0)}');"
        "treer('n2', ':not(:host(.x)){color:rgb(1,1,0)}');"
        "treer('n3', ':not(:host(.c)){color:rgb(1,1,0)}');"
        "treer('n4', ':not(:host) .inner{color:rgb(2,0,0)}');"
        "treer('n6', ':not(:host(.x)) .inner{color:rgb(2,1,0)}');"
        "treer('n8', ':not(:host) b{color:rgb(2,2,0)}');"
        "treer('u1', '*:host{color:rgb(1,2,3)}');"
        "treer('u2', '*:is(:host){color:rgb(1,2,3)}');"
        "treer('u4', '*:where(:host){color:rgb(1,2,3)}');"
        "treer('u5', '*:not(:not(:host)){color:rgb(1,2,3)}');"
        "treer('u6', ':is(*:host){color:rgb(1,2,3)}');"
        "treer('u7', ':where(*:host){color:rgb(1,2,3)}');"
        "treer('u8', 'x-a:is(:host){color:rgb(1,2,3)}');"
        "treer('u9', ':host:is(*){color:rgb(1,2,3)}');"
        "treer('u10', 'x-a:where(:host){color:rgb(1,2,3)}');"
        "treer('u11', '*:host(.c){color:rgb(1,2,3)}');"
        "treer('u12', ':is(x-a:host){color:rgb(1,2,3)}');"
        "treer('u13', '*:host:not(.z){color:rgb(1,2,3)}');"
        "treer('u14', '*:where(:host) .inner{color:rgb(2,2,2)}');"
        "treer('u16', '*:is(:host) .inner{color:rgb(3,3,3)}');"
        "treer('a1', ':host-context(.outer .nomatch){color:rgb(1,2,3)}');"
        "treer('a2', ':host-context(.outer, .nomatch .zz){color:rgb(1,2,3)}');"
        "treer('a3', ':host-context(.outer, .zz){color:rgb(1,2,3)}');"
        "treer('a4', ':host-context(.zz, .outer){color:rgb(1,2,3)}');"
        "treer('a5', ':host-context(:has(i)){color:rgb(1,2,3)}');"
        "treer('a6', ':host-context( .c ){color:rgb(1,2,3)}');"
        "treer('a7', ':host-context(*){color:rgb(1,2,3)}');"
        "treer('a8', ':host-context(x-a){color:rgb(1,2,3)}');"
        "treer('a9', ':host-context(x-n){color:rgb(1,2,3)}');"
        "treer('a10', ':host-context(.c.d){color:rgb(1,2,3)}');"
        "function treerb(id, css) {"
        "  var outer = document.createElement('div'); outer.className = 'o';"
        "  var host = document.createElement('section'); host.id = id; host.className = 'a';"
        "  var light = document.createElement('i'); light.className = 'light';"
        "  var next = document.createElement('i'); next.className = 'next';"
        "  host.appendChild(light); outer.appendChild(host); outer.appendChild(next);"
        "  document.getElementById('out').appendChild(outer);"
        "  var root = host.attachShadow({mode: 'open'});"
        "  var st = document.createElement('style'); st.textContent = css; root.appendChild(st);"
        "  var wrap = document.createElement('div'); wrap.className = 'wrap';"
        "  var inner = document.createElement('span'); inner.className = 'inner';"
        "  var sib = document.createElement('em'); sib.className = 'sib';"
        "  wrap.appendChild(inner); wrap.appendChild(sib); root.appendChild(wrap);"
        "  return root;"
        "}"
        "treerb('b1', ':host:has(+ .next){color:rgb(1,2,3)}');"
        "treerb('b2', ':host:has(~ .next){color:rgb(1,2,3)}');"
        "treerb('b3', ':host:is(:has(.inner)){color:rgb(1,2,3)}');"
        "treerb('b4', ':host:where(:has(.inner)){color:rgb(1,2,3)}');"
        "treerb('b5', ':is(:host):has(.inner){color:rgb(1,2,3)}');"
        "treerb('b6', ':is(:host, .wrap):has(.inner){color:rgb(1,2,3)}');"
        "treerb('b7', ':host:not(:has(.inner)){color:rgb(1,2,3)}');"
        "treerb('b8', ':host:has(.inner){color:rgb(1,2,3)}');"
        "treerb('b9', ':host:has(.inner + .sib){color:rgb(1,2,3)}');"
        "treerb('b10', ':host:has(.inner):has(.sib){color:rgb(1,2,3)}');"
        "treerb('b11', ':host:has(.light){color:rgb(1,2,3)}');"
        "treerb('b12', ':host:has(:has(.inner)){color:rgb(1,2,3)}');"
        "treerb('b13', ':host:has(.wrap:has(.inner)){color:rgb(1,2,3)}');"
        "treerb('b14', ':host:has(:not(:has(.inner))){color:rgb(1,2,3)}');"
        "treen('c1', 'c6', ':host-context(.outer){color:rgb(6,0,0)}');"
        "</script></body></html>");
    js.notify_document_loaded();
    js.eval(R"JS(
        var failures = [];
        function ok(label, got, want) {
            if (String(got) !== String(want)) failures.push(label + ': ' + got + ' != ' + want);
        }
        function color(id) { return getComputedStyle(document.getElementById(id)).color; }
        function inner(id) { return getComputedStyle(document.getElementById(id).shadowRoot.querySelector('span')).color; }
        function grand(id) { return getComputedStyle(document.getElementById(id).shadowRoot.querySelector('b')).color; }
        function nested(id) { return getComputedStyle(document.getElementById(id)).color; }
        function rules(id) { return document.getElementById(id).shadowRoot.querySelector('style').sheet.cssRules.length; }

        // ---- the host question runs over the flat tree: the host itself
        // answers its own class, a light ancestor answers, a tree element
        // asks the same question on its chain, and a nested host answers
        // through the outer host's light ancestors ----
        ok('the host answers its own class', color('c1'), 'rgb(1, 0, 0)');
        ok('a tree element asks on its chain', inner('c1'), 'rgb(1, 0, 0)');
        ok('a light ancestor answers', color('c3'), 'rgb(1, 1, 0)');
        ok('no ancestor of the feature matches nothing', color('c4'), 'rgb(0, 0, 0)');
        ok('and the crossing refuses with it', inner('c5'), 'rgb(0, 0, 0)');
        ok('a nested host answers through the outer chain', nested('c6'), 'rgb(6, 0, 0)');
        ok('so does a tree element of the nested tree',
           getComputedStyle(document.getElementById('c6').shadowRoot.querySelector('p')).color,
           'rgb(6, 0, 0)');

        // ---- :is() and :not() of the host question style the host ----
        ok('is of the host question', color('w1'), 'rgb(2, 0, 0)');
        ok('host beside is of the host question', color('w2'), 'rgb(2, 1, 0)');
        ok('not of a refusing host question', color('w3'), 'rgb(2, 2, 0)');

        // ---- the rule crosses to the tree's contents: the child asks the
        // question on its own chain and answers, and matches() agrees ----
        ok('the rule crosses to the tree child', inner('x1'), 'rgb(3, 0, 0)');
        ok('the child answers the question',
           document.getElementById('x1').shadowRoot.querySelector('span')
               .matches(':host-context(.outer) .inner'), true);
        ok('an element without the subject compound does not',
           document.getElementById('x1').shadowRoot.querySelector('b')
               .matches(':host-context(.outer) .inner'), false);

        // ---- :host:has() — the candidates are the tree's elements ----
        ok('host beside has of an inner child styles the grandchild',
           grand('h1'), 'rgb(3, 1, 0)');
        ok('the tree child is no candidate of the b compound', inner('h1'), 'rgb(0, 0, 0)');
        ok('and matches from the grandchild',
           document.getElementById('h1').shadowRoot.querySelector('b')
               .matches(':host:has(.inner) b'), true);
        ok('host beside has of a span crosses to the child', inner('h4'), 'rgb(3, 2, 0)');
        ok('a light i child is no candidate', color('h5'), 'rgb(0, 0, 0)');
        ok('a tree with any element answers has of *', color('h6'), 'rgb(4, 1, 0)');

        // ---- the argument of :host-context counts its specificity: one
        // pseudo-class over :host's, whichever rule comes second ----
        ok('host then host-context', color('s1'), 'rgb(5, 1, 0)');
        ok('host-context then host', color('s2'), 'rgb(5, 2, 0)');

        // ---- a not whose branches answer through a host question names
        // the host when the not is satisfied on it ----
        ok('not of bare host refuses the host', color('n1'), 'rgb(0, 0, 0)');
        ok('the host is not of another class, so the not names it',
           color('n2'), 'rgb(1, 1, 0)');
        ok('the host is of the named class, so the not refuses', color('n3'), 'rgb(0, 0, 0)');
        ok('not of bare host crosses to nothing', inner('n4'), 'rgb(0, 0, 0)');
        ok('the child answers the not from its ancestor as false',
           document.getElementById('n4').shadowRoot.querySelector('span')
               .matches(':not(:host) .inner'), false);
        ok('the satisfied not crosses to the child', inner('n6'), 'rgb(2, 1, 0)');
        ok('and matches from the child',
           document.getElementById('n6').shadowRoot.querySelector('span')
               .matches(':not(:host(.x)) .inner'), true);
        ok('the grandchild answers the not on the span', grand('n8'), 'rgb(2, 2, 0)');

        // ---- a universal beside the host parts refuses bare, and falls
        // through beside a wrapper of them ----
        ok('universal beside bare host matches nothing', color('u1'), 'rgb(0, 0, 0)');
        ok('universal beside is of host styles the host', color('u2'), 'rgb(1, 2, 3)');
        ok('and crosses to the tree child', inner('u2'), 'rgb(1, 2, 3)');
        ok('universal beside where of host', color('u4'), 'rgb(1, 2, 3)');
        ok('universal beside not of not of host', color('u5'), 'rgb(1, 2, 3)');
        ok('a wrapped universal beside host matches nothing', color('u6'), 'rgb(0, 0, 0)');
        ok('the same under where', color('u7'), 'rgb(0, 0, 0)');
        ok('a type beside is of host matches nothing', color('u8'), 'rgb(0, 0, 0)');
        ok('host beside is of universal matches nothing', color('u9'), 'rgb(0, 0, 0)');
        ok('a type beside where of host matches nothing', color('u10'), 'rgb(0, 0, 0)');
        ok('universal beside host of a class matches nothing', color('u11'), 'rgb(0, 0, 0)');
        ok('a type and the host inside one is matches nothing', color('u12'), 'rgb(0, 0, 0)');
        ok('universal beside host beside not matches nothing', color('u13'), 'rgb(0, 0, 0)');
        ok('the wrapped universal crosses', inner('u14'), 'rgb(2, 2, 2)');
        ok('and matches from the child',
           document.getElementById('u14').shadowRoot.querySelector('span')
               .matches('*:where(:host) .inner'), true);
        ok('the is-wrapped universal crosses', inner('u16'), 'rgb(3, 3, 3)');
        ok('and matches from the child',
           document.getElementById('u16').shadowRoot.querySelector('span')
               .matches('*:is(:host) .inner'), true);

        // ---- the argument is one compound, as :host's is: a list, a
        // combinator and a :has() drop the rule; one compound of any shape
        // is kept and judged over the flat chain ----
        ok('a combinator in the argument drops the rule', rules('a1'), 0);
        ok('a complex member of the list drops it', rules('a2'), 0);
        ok('a list of two compounds drops it', rules('a3'), 0);
        ok('the list in the other order too', rules('a4'), 0);
        ok('a has in the argument drops it', rules('a5'), 0);
        ok('space inside the argument is fine', color('a6'), 'rgb(1, 2, 3)');
        ok('the universal compound answers', color('a7'), 'rgb(1, 2, 3)');
        ok('the type of the host answers', color('a8'), 'rgb(1, 2, 3)');
        ok('the type of another element refuses', color('a9'), 'rgb(0, 0, 0)');
        ok('two classes of the argument are kept but refuse', rules('a10'), 1);
        ok('the kept rule does not match', color('a10'), 'rgb(0, 0, 0)');

        // ---- the landing watch's send-back: the shadow tree is asked only
        // for a :has() that stands bare beside a top-level :host. A sibling
        // step of the relative selector finds no candidate there (the host
        // has no sibling inside its tree), and every other :has() of a
        // host-naming compound — inside a wrapper, or beside a host named
        // through one — is asked of the host's own light context, where the
        // tree's .inner is not; :host:not(:has(.inner)) styles the host
        // through it ----
        ok('a sibling step of the tree question names nothing', color('b1'), 'rgb(0, 0, 0)');
        ok('the later-sibling step either', color('b2'), 'rgb(0, 0, 0)');
        ok('a has inside is is asked of the light context', color('b3'), 'rgb(0, 0, 0)');
        ok('the same under where', color('b4'), 'rgb(0, 0, 0)');
        ok('a has beside a host named through is too', color('b5'), 'rgb(0, 0, 0)');
        ok('and beside a wrapped host branch with a feature branch', color('b6'), 'rgb(0, 0, 0)');
        ok('the not of the light question styles the host', color('b7'), 'rgb(1, 2, 3)');
        ok('the bare has beside the host still asks the tree', color('b8'), 'rgb(1, 2, 3)');
        ok('tree siblings answer the tree question', color('b9'), 'rgb(1, 2, 3)');
        ok('two bare tree questions answer together', color('b10'), 'rgb(1, 2, 3)');
        ok('the bare tree question sees no light child', color('b11'), 'rgb(0, 0, 0)');

        // ---- the landing watch's second send-back: the argument of a
        // :has() holds no :has() of its own, at any depth through the
        // wrappers — the browser refuses such a selector, the sheet keeps
        // no rule of it, and the script API throws SyntaxError ----
        ok('a has inside the has drops the rule', rules('b12'), 0);
        ok('and the host is not styled', color('b12'), 'rgb(0, 0, 0)');
        ok('one on a compound of the argument drops it', rules('b13'), 0);
        ok('one inside a not of the argument drops it', rules('b14'), 0);
        var threw12 = '';
        try { document.getElementById('b12').shadowRoot.querySelectorAll(':host:has(:has(.inner))'); }
        catch (e) { threw12 = e.name; }
        ok('the script matcher throws for it', threw12, 'SyntaxError');
    )JS");
    auto failures = js.eval("failures.join('; ')").to_string();
    if (!failures.empty()) std::fprintf(stderr, "FAILURES: %s\n", failures.c_str());
    assert(failures.empty());
}
