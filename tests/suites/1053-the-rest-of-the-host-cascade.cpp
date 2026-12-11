// Phase and finding: this pull request's number. The rest of the host
// cascade: Phase 1018's watch left three pieces of the host cascade on main,
// and this is the suite of its own the task asked for: a tree child inherits
    // what styles its host (inline, declared in the tree's sheet, or declared
// in a document rule for the host); a compound of a tree rule that names
    // `:host` crosses the boundary to reach the tree's children, and the host
// is then the ceiling — nothing left of the `:host` compound is a candidate,
// and a plain compound crosses nothing; the script matcher gives `:host` the
// tree context of the element it is asked of, or of the root a query walks.
// Held against Chromium 158 (the landing watch's pages and the ceiling
// probes of 11 December 2026).
TEST(the_rest_of_the_host_cascade) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page(
        "<!doctype html><html><head><style id=docsheet></style></head>"
        "<body>"
        "<div id=out></div>"
        "<script>"
        "customElements.define('x-a', class extends HTMLElement {});"
        "function treer(id, css, docrule) {"
        "  var h = document.createElement('x-a'); h.id = id; h.className = 'a';"
        "  document.body.appendChild(h);"
        "  var root = h.attachShadow({mode: 'open'});"
        "  var st = document.createElement('style'); st.textContent = (css || '') + ' span.inner { display:block }';"
        "  root.appendChild(st);"
        "  if (docrule) { try { document.getElementById('docsheet').sheet.insertRule(docrule.replace('%I', id), 0); } catch (e) {} }"
        "  var span = document.createElement('span'); span.className = 'inner';"
        "  var b = document.createElement('b'); b.className = 'deep'; span.appendChild(b);"
        "  root.appendChild(span);"
        "  return {h: h, root: root, span: span, b: b};"
        "}"
        "</script></body></html>");
    js.notify_document_loaded();
    js.eval(R"JS(
        var failures = [];
        function ok(label, got, want) {
            if (String(got) !== String(want)) failures.push(label + ': ' + got + ' != ' + want);
        }
        function color(id) { return getComputedStyle(document.getElementById(id)).color; }

        // ---- the watch's sixth take: the rest of the host cascade. A tree
        // child inherits from its host; a compound of a tree rule that names
        // :host crosses the boundary to reach the tree's children and the
        // host is then the ceiling; the script matcher gives :host the tree
        // context of the element it is asked of or the root the query walks. ----
        var r1 = treer('n1', ':host { color: rgb(1,2,3) }');
        ok('the tree child inherits the host rule', getComputedStyle(r1.span).color, 'rgb(1, 2, 3)');
        ok('the grandchild inherits it too', getComputedStyle(r1.b).color, 'rgb(1, 2, 3)');
        var r2 = treer('n2', ':host { color: rgb(1,2,3) }');
        r2.h.style.color = 'rgb(9,8,7)';
        ok('the child inherits the inline style', getComputedStyle(r2.span).color, 'rgb(9, 8, 7)');
        var r3 = treer('n3', null, 'x-a#%I { color: rgb(2,2,2) }');
        ok('a document rule styles the host', getComputedStyle(r3.h).color, 'rgb(2, 2, 2)');
        ok('the child inherits what the document rule gave', getComputedStyle(r3.span).color, 'rgb(2, 2, 2)');
        var r4 = treer('n4', ':root { color: rgb(1,2,3) }');
        ok('a tree rule styles nothing on the child', getComputedStyle(r4.span).color, 'rgb(0, 0, 0)');
        ok('and nothing on the host', getComputedStyle(r4.h).color, 'rgb(0, 0, 0)');
        var r5 = treer('n5', 'x-a { color: rgb(2,2,2) }');
        ok('a tree type rule styles nothing on the child', getComputedStyle(r5.span).color, 'rgb(0, 0, 0)');
        ok('and nothing on the host', getComputedStyle(r5.h).color, 'rgb(0, 0, 0)');
        var r6 = treer('n6', ':host .inner { color: rgb(5,0,0) }');
        ok('the host compound reaches the child', getComputedStyle(r6.span).color, 'rgb(5, 0, 0)');
        ok('and the grandchild', getComputedStyle(r6.b).color, 'rgb(5, 0, 0)');
        var r7 = treer('n7', ':host > .inner { color: rgb(5,1,0) }');
        ok('the host child combinator reaches the child', getComputedStyle(r7.span).color, 'rgb(5, 1, 0)');
        var r8 = treer('n8', ':host(.a) .inner { color: rgb(5,8,0) }');
        ok('the host argument is judged on the host', getComputedStyle(r8.span).color, 'rgb(5, 8, 0)');
        r8.h.className = 'b';
        ok('and again when the class has gone', getComputedStyle(r8.span).color, 'rgb(0, 0, 0)');
        r8.h.className = 'a';
        ok('and back when it returns', getComputedStyle(r8.span).color, 'rgb(5, 8, 0)');
        var r9 = treer('n9', 'body :host .inner { color: rgb(8,0,0) }');
        ok('nothing above the crossed host is a candidate', getComputedStyle(r9.span).color, 'rgb(0, 0, 0)');
        var r10 = treer('n10', '.outer2 .inner { color: rgb(5,4,0) }');
        document.getElementById('out').className = 'outer2';
        ok('a plain tree compound crosses nothing', getComputedStyle(r10.span).color, 'rgb(0, 0, 0)');
        var r11 = treer('n11', null, 'x-a#%I .inner { color: rgb(7,0,0) }');
        ok('a document rule reaches no tree child', getComputedStyle(r11.span).color, 'rgb(0, 0, 0)');
        var hn = document.createElement('x-a'); hn.className = 'a'; document.body.appendChild(hn);
        var rn = hn.attachShadow({mode: 'open'});
        var sn = document.createElement('span'); sn.className = 'inner'; rn.appendChild(sn);
        var dn = document.createElement('b'); dn.className = 'deep'; sn.appendChild(dn);
        ok('matches gives :host the element tree', dn.matches(':host b'), true);
        ok('mid-walk compounds cross', dn.matches(':host .inner b'), true);
        ok('the child combinator crosses', sn.matches(':host > .inner'), true);
        ok('but the grandchild is not the host child', dn.matches(':host > b'), false);
        ok('matches on the host is the document tree', hn.matches(':host'), false);
        ok('so is matches on the tree child', sn.matches(':host'), false);
        ok('and nothing above the crossed host', dn.matches('body :host b'), false);
        ok('nor over the child combinator', dn.matches('body > :host b'), false);
        ok('the argument of a crossed host is judged on the host', dn.matches(':host(body) b'), false);
        ok('a query from the root walks its tree', rn.querySelector(':host span') === sn, true);
        ok('the query finds the crossed match', rn.querySelectorAll(':host .inner').length, 1);
        ok('closest crosses nothing', dn.closest(':host'), null);
        ok('a query from the document has no tree', document.querySelectorAll(':host').length, 0);

        // ---- the watch's seventh take: a compound the browser refuses for
        // the host crosses nothing, however it is asked — the judgment the
        // host rule asks (every part a :host-family part or an
        // :is/:where/:not judged branch by branch, one family part
        // answering) is asked at the crossing too. ----
        var r12 = treer('n12', ':host.c .inner { color: rgb(6,0,0) }');
        r12.h.setAttribute('data-a', '1');
        ok('a class beside the host refuses the compound', getComputedStyle(r12.span).color, 'rgb(0, 0, 0)');
        ok('and the query crosses nothing for it', r12.root.querySelectorAll(':host.c .inner').length, 0);
        var r13 = treer('n13', ':host:not(.nomatch) b { color: rgb(6,1,0) }');
        ok('so does a not of a class', getComputedStyle(r13.b).color, 'rgb(0, 0, 0)');
        ok('and the matcher refuses it too', r13.b.matches(':host:not(.nomatch) b'), false);
        ok('and closest crosses nothing for *:host', r13.b.closest('*:host > .inner > b'), null);
        var r14 = treer('n14', 'x-a:host .inner { color: rgb(6,2,0) }');
        ok('a type beside the host refuses it', getComputedStyle(r14.span).color, 'rgb(0, 0, 0)');
        ok('the matcher refuses it too', r14.span.matches('x-a:host .inner'), false);
        var r15 = treer('n15', ':host[data-a] .inner { color: rgb(6,3,0) }');
        ok('an attribute beside the host refuses it', getComputedStyle(r15.span).color, 'rgb(0, 0, 0)');
        var r16 = treer('n16', ':host:is(.c) .inner { color: rgb(6,4,0) }');
        ok('an is of a class beside the host refuses it', getComputedStyle(r16.span).color, 'rgb(0, 0, 0)');
        ok('the bare host compound still crosses', getComputedStyle(r6.span).color, 'rgb(5, 0, 0)');
        ok('and the argument compound still follows the class', getComputedStyle(r8.span).color, 'rgb(5, 8, 0)');
    )JS");
    auto failures = js.eval("failures.join('; ')").to_string();
    if (!failures.empty()) std::fprintf(stderr, "FAILURES: %s\n", failures.c_str());
    assert(failures.empty());
}
