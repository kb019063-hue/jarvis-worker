// Phase 1348: an EUC-JP handler can restore an ASCII byte before a fatal
// error. The byte survives a streaming throw, but unread input does not.
TEST(euc_jp_restores_ascii_after_fatal_stream_error) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><body></body></html>");
    auto ask = [&](const std::string& body) {
        return page.js.eval("(function(){" + body + "})()").to_string();
    };
    assert(ask(R"JS(
        var out = [];
        for (var n=0; n<128; n++) {
            var d = new TextDecoder('euc-jp', {fatal:true});
            try { d.decode(new Uint8Array([0x8f,0xa2,n,0x58]), {stream:true}); }
            catch(e) { if (e.name !== 'TypeError') return 'wrong error'; }
            var s = d.decode(new Uint8Array([0xa1,0xa1]));
            if (s.length !== 2 || s.charCodeAt(0) !== n || s.charCodeAt(1) !== 0x3000)
                return 'wrong byte ' + n;
            if (d.decode() !== '') return 'byte returned twice';
        }
        return 'ok';
    )JS") == "ok");
    assert(ask(R"JS(
        var inputs = [[0xa1,0x20,0x58],[0x8e,0x20,0x58],
                      [0x8f,0x20,0x58], [0x8f,0xa2,0x20,0xa1]];
        var result = [];
        for (var i=0; i<inputs.length; i++) {
            var d = new TextDecoder('euc-jp', {fatal:true});
            try { d.decode(new Uint8Array(inputs[i]), {stream:true}); }
            catch(e) { result.push(e.name); }
            try { result.push(JSON.stringify(d.decode(new Uint8Array([0x41]), {stream:true}))); }
            catch(e) { result.push(e.name); }
            result.push(JSON.stringify(d.decode()));
        }
        return result.join('|');
    )JS") == "TypeError|\" A\"|\"\"|TypeError|\" A\"|\"\"|"
             "TypeError|\" A\"|\"\"|TypeError|\" A\"|\"\"");
    assert(ask(R"JS(
        var d = new TextDecoder('euc-jp', {fatal:true}), out=[];
        try { d.decode(new Uint8Array([0x8f,0xa2]), {stream:true}); out.push('pending'); }
        catch(e) { out.push(e.name); }
        try { d.decode(new Uint8Array([0x20,0x58]), {stream:true}); }
        catch(e) { out.push(e.name); }
        out.push(JSON.stringify(d.decode()));
        try { d.decode(new Uint8Array([0x8f,0xa2,0x21,0x59])); }
        catch(e) { out.push(e.name); }
        out.push(JSON.stringify(d.decode(new Uint8Array([0x5a]))));
        try { d.decode(new Uint8Array([0xff,0x41]), {stream:true}); }
        catch(e) { out.push(e.name); }
        out.push(JSON.stringify(d.decode()));
        return out.join('|');
    )JS") == "pending|TypeError|\" \"|TypeError|\"Z\"|TypeError|\"\"");
    assert(ask(R"JS(
        var d = new TextDecoder('euc-jp', {fatal:true}), out=[];
        try { d.decode(new Uint8Array([0xa1,0x20,0x58]), {stream:true}); }
        catch(e) { out.push(e.name); }
        try { d.decode(new Uint8Array([0x8e,0x21,0x59]), {stream:true}); }
        catch(e) { out.push(e.name); }
        out.push(JSON.stringify(d.decode(new Uint8Array([0x5a]))));
        out.push(JSON.stringify(d.decode()));
        return out.join('|');
    )JS") == "TypeError|TypeError|\"!Z\"|\"\"");
    assert(ask(R"JS(
        var d = new TextDecoder('euc-jp'), out=[];
        out.push(d.decode(new Uint8Array([0x8f,0xa2,0x20,0x41]), {stream:true}));
        out.push(d.decode(new Uint8Array([0xa1,0xa1])));
        return out.join('|');
    )JS") == "\xEF\xBF\xBD A|\xE3\x80\x80");
}
