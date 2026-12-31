// Phase 1647, finding 1647: a proxy apply trap's arguments array is
// the caller's realm's array, whichever realm the proxy was made in.
//
// §10.5.16 step 5 builds the argument list with CreateArrayFromList
// (§7.3.18) in the realm that is running, before the trap is called in
// its own. The callable proxy's entry is a native function, so since
// Phase 1530 the call scope has already made the proxy's realm
// current when make_array stamped the list — cross-realm calls handed
// the trap the proxy-creation realm's %Array.prototype%, in whichever
// direction the call ran. The construct trap was already correct (its
// entry runs before the switch), pinning the asymmetry. Chromium 158
// answers the caller's realm on every case here (probed byte-identical
// after the fix), as does pinned test262's arguments-realm case.
TEST(a_proxy_apply_traps_arguments_belong_to_the_callers_realm) {
    using namespace litebird;
    TestPage page;
    JsValue result = page.js.eval(R"JS(
(function () {
    var failures = [];
    function check(name, fn) {
        try { if (fn() !== true) failures.push(name); }
        catch (e) { failures.push(name + ': ' + (e && e.message || e)); }
    }
    function makeRealm() {
        var root = document.documentElement;
        if (!root) root = document.appendChild(document.createElement('html'));
        return root.appendChild(document.createElement('iframe')).contentWindow;
    }
    var other = makeRealm();

    // Proxy made in the other realm, called from this one: the trap's
    // arguments are this realm's array, elements intact.
    var f = other.eval('new Proxy(function() {}, { apply: function(_, __, args) { return args; } })');
    var a = f(1, 2);
    check('cross-realm apply arguments are the caller array', function () {
        return a.constructor === Array && Object.getPrototypeOf(a) === Array.prototype &&
            a.length === 2 && a[0] === 1 && a[1] === 2;
    });

    // The other direction: a proxy made here, called from a function of
    // the other realm, hands the trap the other realm's array.
    var g = new Proxy(function () {}, { apply: function (_, __, args) { return args; } });
    var b = other.eval('(function (h) { return h(4); })')(g);
    check('apply arguments follow the calling realm, not the proxy realm', function () {
        return b.constructor === other.Array && b[0] === 4;
    });

    // Through Function.prototype.apply the caller is still this realm.
    var c = Function.prototype.apply.call(f, null, [5]);
    check('apply through Function.prototype keeps the caller array', function () {
        return c.constructor === Array && c[0] === 5;
    });

    // The construct trap's list was already the caller's; pin it so the
    // pair cannot drift apart again.
    var C = other.eval('new Proxy(function() {}, { construct: function(_, args) { return args; } })');
    var d = new C(3);
    check('construct arguments are the caller array', function () {
        return d.constructor === Array && d[0] === 3;
    });

    // Same-realm proxies are untouched by the stamp.
    var e = g('x');
    check('same-realm apply arguments stay this realm array', function () {
        return e.constructor === Array && e[0] === 'x';
    });
    return failures.join('\n');
})();
)JS");
    const std::string got = result.to_string();
    if (!got.empty()) std::cerr << got << "\n";
    assert(got.empty());
}
