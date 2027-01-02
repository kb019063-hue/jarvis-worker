// Phase 1766, finding 1766: `relatedTarget` is retargeted into each listener's
// tree the way `target` is, so a node inside a closed shadow tree appears as
// that tree's host to every listener outside it, and the last struct a dispatch
// reached keeps its answer afterwards.
//
// The 23 lines below are Chromium 158's, line for line: the same script printed
// them through `tools/watch/chrome.sh` and through `build/litebird`, and the two
// outputs were identical before this suite was written -- the closed tree at the
// window and at the target, the same tree twice, an open tree two levels deep
// with the outer host, the inner tree and the document tree each answering, a
// composed and a non-composed mouse event across the boundary, the value kept
// after the dispatch, a related node in the document read from inside the tree,
// and a null. The first four lines were the engine's leak: `INPUT#shadowInput`
// where Chromium answers `DIV#host`, which WPT's `shadow-relatedTarget.html`
// asks about twice (`relatedTarget should not leak at capturing phase, at window
// object` and `relatedTarget should not leak at target`).

TEST(a_related_target_crosses_a_shadow_boundary_raw) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    page.load(R"HTML(<!DOCTYPE html><html><body>
<div id="host"></div><div id="ohost"></div><div id="nhost"></div>
<input id="lightInput"><input id="lightInput2">
</body></html>)HTML");
    page.js.eval("window.__r = { lines: [] };");
    page.js.eval(R"JS(
function OUT(s) { window.__r.lines.push(s); }
function name(n) { if (!n) return String(n); return (n.tagName || '?') + (n.id ? '#' + n.id : ''); }
function show(e) { return name(e.relatedTarget); }

var host = document.getElementById('host');
var root = host.attachShadow({ mode: 'closed' });
root.innerHTML = "<input id='shadowInput'>";
var si = root.getElementById('shadowInput');
var li = document.getElementById('lightInput');
var li2 = document.getElementById('lightInput2');
root.addEventListener('focus', function (e) { OUT('closed: inside tree focus target=' + name(e.target) + ' related=' + show(e)); }, true);
window.addEventListener('focus', function (e) { OUT('closed: window focus target=' + name(e.target) + ' related=' + show(e)); }, true);
li.addEventListener('focus', function (e) { OUT('closed: lightInput focus target=' + name(e.target) + ' related=' + show(e)); }, true);
si.focus();
li.focus();

// open root, two levels
var ohost = document.getElementById('ohost');
var oroot = ohost.attachShadow({ mode: 'open' });
oroot.innerHTML = "<div id='nhost'></div>";
var nhost = oroot.getElementById('nhost');
var nroot = nhost.attachShadow({ mode: 'open' });
nroot.innerHTML = "<input id='deepInput'>";
var di = nroot.getElementById('deepInput');
nroot.addEventListener('focus', function (e) { OUT('open: inner tree focus target=' + name(e.target) + ' related=' + show(e)); }, true);
oroot.addEventListener('focus', function (e) { OUT('open: outer tree focus target=' + name(e.target) + ' related=' + show(e)); }, true);
ohost.addEventListener('focus', function (e) { OUT('open: ohost focus target=' + name(e.target) + ' related=' + show(e)); }, true);
window.addEventListener('focus', function (e) { if (name(e.target).indexOf('deep') >= 0 || name(e.relatedTarget).indexOf('deep') >= 0) OUT('open: window focus target=' + name(e.target) + ' related=' + show(e)); }, true);
di.focus();
li2.focus();

// the same tree twice
window.addEventListener('focus', function (e) { if (e.target === li2 || e.relatedTarget === li2) OUT('same tree: window target=' + name(e.target) + ' related=' + show(e)); }, true);
li2.focus();
li.focus();

// a mouse event across a closed boundary, composed and not
li.addEventListener('mouseover', function (e) { window.__mouse = e; }, false);
window.addEventListener('mouseover', function (e) { OUT('mouse composed: window related=' + show(e) + ' phase=' + e.eventPhase); }, true);
li.dispatchEvent(new MouseEvent('mouseover', { relatedTarget: si, bubbles: true, composed: true }));
window.addEventListener('mouseout', function (e) { OUT('mouse not composed: window related=' + show(e)); }, true);
li.dispatchEvent(new MouseEvent('mouseout', { relatedTarget: si, bubbles: true, composed: false }));
OUT('mouse: after dispatch related=' + name(window.__mouse.relatedTarget));

// a related node in the document, target in the shadow tree
nroot.innerHTML = "<input id='deepInput2'>";
var di2 = nroot.getElementById('deepInput2');
window.addEventListener('focus', function (e) { if (e.target === di2) OUT('in->out: window target=' + name(e.target) + ' related=' + show(e)); }, true);
nroot.addEventListener('focus', function (e) { if (e.target === di2) OUT('in->out: inner tree target=' + name(e.target) + ' related=' + show(e)); }, true);
li.focus();
di2.focus();

// a relatedTarget that is null
window.addEventListener('focus', function (e) { if (e.target === li && !e.relatedTarget) OUT('null: related=' + e.relatedTarget); }, true);
li.dispatchEvent(new FocusEvent('focus', { relatedTarget: null, bubbles: true, composed: true }));
)JS");
    const std::string expected =
        "closed: window focus target=DIV#host related=null\n"
        "closed: inside tree focus target=INPUT#shadowInput related=null\n"
        "closed: window focus target=INPUT#lightInput related=DIV#host\n"
        "closed: lightInput focus target=INPUT#lightInput related=DIV#host\n"
        "closed: window focus target=DIV#ohost related=INPUT#lightInput\n"
        "open: ohost focus target=DIV#ohost related=INPUT#lightInput\n"
        "open: outer tree focus target=DIV#nhost related=INPUT#lightInput\n"
        "open: inner tree focus target=INPUT#deepInput related=INPUT#lightInput\n"
        "closed: window focus target=INPUT#lightInput2 related=DIV#ohost\n"
        "closed: window focus target=INPUT#lightInput related=INPUT#lightInput2\n"
        "same tree: window target=INPUT#lightInput related=INPUT#lightInput2\n"
        "closed: lightInput focus target=INPUT#lightInput related=INPUT#lightInput2\n"
        "mouse composed: window related=DIV#host phase=1\n"
        "mouse not composed: window related=DIV#host\n"
        "mouse: after dispatch related=DIV#host\n"
        "closed: window focus target=DIV#ohost related=INPUT#lightInput\n"
        "open: ohost focus target=DIV#ohost related=INPUT#lightInput\n"
        "open: outer tree focus target=DIV#nhost related=INPUT#lightInput\n"
        "open: inner tree focus target=INPUT#deepInput2 related=INPUT#lightInput\n"
        "in->out: inner tree target=INPUT#deepInput2 related=INPUT#lightInput\n"
        "closed: window focus target=INPUT#lightInput related=null\n"
        "null: related=null\n"
        "closed: lightInput focus target=INPUT#lightInput related=null";
    assert(page.js.eval("window.__r.lines.join(String.fromCharCode(10))").to_string() == expected);
}
