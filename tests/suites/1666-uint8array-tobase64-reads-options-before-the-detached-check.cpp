// Phase 1666, finding 1666: Uint8Array.prototype.toBase64 reads its
// options before the detached check.
//
// require_view threw on a detached/out-of-bounds view before the
// alphabet/omitPadding reads, so a counting alphabet getter on a
// detached receiver stayed 0 and an invalid alphabet on one reported
// the detachment. §23.2.3.34 validates the slot and element type,
// reads and validates the options, and only then checks detachment.
// Chromium 158 answers each case here the same way (probed);
// setFromBase64 is the mirror image — its early detached check is
// correct there (getter stays 0) and is pinned unchanged below.
TEST(uint8array_tobase64_reads_options_before_the_detached_check) {
    using namespace litebird;
    TestPage page;
    JsValue result = page.js.eval(R"JS(
(function () {
    var failures = [];
    function check(name, fn) {
        try { if (fn() !== true) failures.push(name); }
        catch (e) { failures.push(name + ': ' + (e && e.message || e)); }
    }
    function thrownName(fn) {
        try { fn(); } catch (e) { return e && e.name; }
        return 'no-throw';
    }
    function detached() {
        var a = new Uint8Array([65, 66]);
        a.buffer.transfer();
        return a;
    }

    // Already detached: the alphabet getter still fires once, then the
    // detached TypeError.
    var aCalls = 0;
    var aOpts = {};
    Object.defineProperty(aOpts, 'alphabet', { get: function () { aCalls++; return 'base64'; } });
    check('detached receiver still reads alphabet once', function () {
        return thrownName(function () { detached().toBase64(aOpts); }) === 'TypeError' && aCalls === 1;
    });

    // Detached by the getter itself: same single read, same throw.
    var bCalls = 0;
    var bArr = new Uint8Array([65, 66]);
    var bOpts = {};
    Object.defineProperty(bOpts, 'alphabet', {
        get: function () { bCalls++; bArr.buffer.transfer(); return 'base64'; }
    });
    check('detach-in-getter reads once and throws TypeError', function () {
        return thrownName(function () { bArr.toBase64(bOpts); }) === 'TypeError' && bCalls === 1;
    });

    // The second options read (omitPadding) also precedes the check.
    var cCalls = 0;
    var cOpts = {};
    Object.defineProperty(cOpts, 'omitPadding', { get: function () { cCalls++; return true; } });
    check('detached receiver still reads omitPadding', function () {
        return thrownName(function () { detached().toBase64(cOpts); }) === 'TypeError' && cCalls === 1;
    });

    // An invalid alphabet on a detached receiver reports the alphabet,
    // not the detachment: both are TypeErrors, told apart by message.
    check('invalid alphabet beats the detached check', function () {
        var msg = '';
        try { detached().toBase64({ alphabet: 'nope' }); } catch (e) { msg = e.message; }
        return /alphabet/.test(msg) && !/detached/.test(msg);
    });

    // A non-Uint8Array receiver still refuses before any options read.
    var dCalls = 0;
    var dOpts = {};
    Object.defineProperty(dOpts, 'alphabet', { get: function () { dCalls++; return 'base64'; } });
    check('wrong receiver reads no options', function () {
        return thrownName(function () {
            Uint8Array.prototype.toBase64.call({}, dOpts);
        }) === 'TypeError' && dCalls === 0;
    });

    // setFromBase64 keeps its early detached check: no options read.
    var eCalls = 0;
    var eOpts = {};
    Object.defineProperty(eOpts, 'alphabet', { get: function () { eCalls++; return 'base64'; } });
    check('setFromBase64 still checks detached first', function () {
        return thrownName(function () { detached().setFromBase64('QUI=', eOpts); }) === 'TypeError' && eCalls === 0;
    });

    // And an ordinary call is byte-for-byte what it was.
    check('ordinary toBase64 unchanged', function () {
        return new Uint8Array([65, 66]).toBase64() === 'QUI=' &&
            new Uint8Array([65, 66]).toBase64({ alphabet: 'base64url', omitPadding: true }) === 'QUI';
    });
    return failures.join('\n');
})();
)JS");
    const std::string got = result.to_string();
    if (!got.empty()) std::cerr << got << "\n";
    assert(got.empty());
}
