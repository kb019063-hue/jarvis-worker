// Phase 1757, finding 1757: a for-in loop does not visit a property
// deleted before its turn.
//
// §7.4.9's enumeration iterator asks HasProperty at each step:
// collected keys that no longer exist (own, inherited, or array
// indices) are passed over, while a deleted-and-re-added key is
// there again when asked, and a key made non-enumerable mid-loop is
// still visited. Both evaluators snapshotted the keys and visited
// them all. Chromium 158 answers every case here the same way
// (probed differentially; the VM checked through bytecode_probe).
TEST(a_for_in_loop_does_not_visit_a_property_deleted_before_its_turn) {
    using namespace litebird;
    TestPage page;
    JsValue result = page.js.eval(R"JS(
(function () {
    var failures = [];
    function check(name, fn) {
        try { if (fn() !== true) failures.push(name); }
        catch (e) { failures.push(name + ': ' + (e && e.message || e)); }
    }

    check('deleted own key is skipped', function () {
        var o = {aa: 1, ba: 2, ca: 3}, a = '';
        for (var k in o) { if (k === 'aa') delete o.ba; a += k + o[k] + ';'; }
        return a === 'aa1;ca3;';
    });
    check('nested loop deletes the enumerated object keys', function () {
        var o = {aa: 1, ba: 2, ca: 3}, a = '';
        for (var k in o) {
            for (var k2 in o) { if (k2.charAt(0) === 'b') delete o[k2]; }
            a += k + o[k];
        }
        return a === 'aa1ca3' || a === 'ca3aa1';
    });
    check('deleted prototype key is skipped', function () {
        var p = {ba: 2, ca: 3}, o = Object.create(p); o.aa = 1;
        var a = '';
        for (var k in o) { if (k === 'aa') delete p.ba; a += k + o[k] + ';'; }
        return a === 'aa1;ca3;';
    });
    check('deleted own key with prototype key is visited from there', function () {
        var p = {ba: 'proto'}, o = Object.create(p); o.aa = 1; o.ba = 2; o.ca = 3;
        var a = '';
        for (var k in o) { if (k === 'aa') delete o.ba; a += k + o[k] + ';'; }
        return a === 'aa1;baproto;ca3;';
    });
    check('deleted and re-added key is visited with the new value', function () {
        var o = {aa: 1, ba: 2, ca: 3}, a = '';
        for (var k in o) { if (k === 'aa') { delete o.ba; o.ba = 99; } a += k + o[k] + ';'; }
        return a === 'aa1;ba99;ca3;';
    });
    check('key made non-enumerable mid-loop is still visited', function () {
        var o = {aa: 1, ba: 2, ca: 3}, a = '';
        for (var k in o) { if (k === 'aa') Object.defineProperty(o, 'ba', {enumerable: false}); a += k + o[k] + ';'; }
        return a === 'aa1;ba2;ca3;';
    });
    check('deleted array index is skipped', function () {
        var arr = [1, 2, 3], a = '';
        for (var k in arr) { if (k === '0') delete arr[1]; a += k + arr[k] + ';'; }
        return a === '01;23;';
    });
    check('prototype key added mid-loop is not visited', function () {
        var p = {}, o = Object.create(p); o.aa = 1; o.ca = 3;
        var a = '';
        for (var k in o) { if (k === 'aa') p.ba = 2; a += k + o[k] + ';'; }
        return a === 'aa1;ca3;';
    });
    check('ordinary enumeration unchanged', function () {
        var o = {aa: 1, ba: 2}, a = '';
        for (var k in o) a += k + o[k] + ';';
        return a === 'aa1;ba2;';
    });
    if (failures.length) return failures.join('; ');
    return 'ok';
})()
)JS");
    assert(result.to_string() == "ok");
}
