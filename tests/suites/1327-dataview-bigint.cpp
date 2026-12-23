// Phase 1327, finding 1327: DataView reads and writes exact BigInt64 and
// BigUint64 values with ToBigInt and post-conversion bounds checks.
TEST(dataview_reads_and_writes_exact_bigints) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><body></body></html>");
    auto ask = [&](const std::string& body) {
        return page.js.eval("(function(){" + body + "})()").to_string();
    };
    // These numbers straddle 2^53, the signed boundary, 2^64, and include
    // higher limbs; neither conversion nor wrapping may go through double.
    assert(ask(R"JS(
        var a = [0n, 1n, -1n, 9223372036854775807n, 9223372036854775808n,
                 18446744073709551615n, 18446744073709551616n,
                 -9223372036854775808n, -9223372036854775809n,
                 90144042682896311822508713865n];
        var d = new DataView(new ArrayBuffer(8)), out = [];
        for (var i=0;i<a.length;i++) {
            d.setBigUint64(0,a[i]);
            out.push(d.getBigInt64(0).toString() + '/' + d.getBigUint64(0).toString());
        }
        return out.join('|');
    )JS") == "0/0|1/1|-1/18446744073709551615|9223372036854775807/9223372036854775807|"
             "-9223372036854775808/9223372036854775808|-1/18446744073709551615|0/0|"
             "-9223372036854775808/9223372036854775808|9223372036854775807/9223372036854775807|"
             "-6066930334832433271/12379813738877118345");
    assert(ask(R"JS(
        var b = new ArrayBuffer(13), d = new DataView(b, 2, 9), out=[];
        d.setBigInt64(1, 72623859790382856n, false);
        var all = new DataView(b); for (var i=0;i<13;i++) out.push(all.getUint8(i));
        out.push(d.getBigUint64(1, true).toString());
        d.setBigUint64(1, 72623859790382856n, true);
        for (var i=3;i<11;i++) out.push(all.getUint8(i));
        out.push(d.getBigUint64(1, true).toString()); return out.join(',');
    )JS") == "0,0,0,1,2,3,4,5,6,7,8,0,0,578437695752307201,8,7,6,5,4,3,2,1,72623859790382856");
    // ToBigInt takes booleans, integer strings, wrappers and object primitive
    // conversion, rejects Numbers (even 1), and lets SyntaxError propagate.
    assert(ask(R"JS(
        var d=new DataView(new ArrayBuffer(8)), out=[];
        var a=[true,false,'42','-42','',0,1,null,undefined,'bad',
               {valueOf:function(){return 7n;}}, Object(9n)];
        for(var i=0;i<a.length;i++) try {d.setBigInt64(0,a[i]);out.push(d.getBigInt64(0).toString());}
        catch(e){out.push(e.name);} return out.join('|');
    )JS") == "1|0|42|-42|0|TypeError|TypeError|TypeError|TypeError|SyntaxError|7|9");
    assert(ask(R"JS(
        var d=new DataView(new ArrayBuffer(8)), out=[];
        for (var m of ['getBigInt64','getBigUint64','setBigInt64','setBigUint64']) {
            var f=DataView.prototype[m]; out.push(f.name+':'+f.length);
            try { f.call({},0,0n); } catch(e) {out.push(e.name);}
            try { new f(); } catch(e) {out.push(e.name);}
        } return out.join('|');
    )JS") == "getBigInt64:1|TypeError|TypeError|getBigUint64:1|TypeError|TypeError|"
             "setBigInt64:2|TypeError|TypeError|setBigUint64:2|TypeError|TypeError");
    assert(ask(R"JS(
        var d=new DataView(new ArrayBuffer(8)), out=[];
        try { d.setBigInt64({valueOf:function(){out.push('offset');return -1;}},
                            {valueOf:function(){out.push('value');return 1n;}}); }
        catch(e){out.push(e.name);}
        try { d.setBigUint64(1,{valueOf:function(){out.push('second');return 1n;}}); }
        catch(e){out.push(e.name);}
        return out.join('|');
    )JS") == "offset|RangeError|second|RangeError");
    assert(ask(R"JS(
        var b=new ArrayBuffer(8),d=new DataView(b),out=[];b.transfer();
        try {d.setBigInt64({valueOf:function(){out.push('offset');return 0;}},
                           {valueOf:function(){out.push('value');return 1n;}});}
        catch(e){out.push(e.name);}
        try {d.getBigUint64(0);} catch(e){out.push(e.name);}
        var c=new ArrayBuffer(8,{maxByteLength:16}),v=new DataView(c);
        try {v.getBigInt64({valueOf:function(){c.resize(4);return 0;}});}
        catch(e){out.push(e.name);} return out.join('|');
    )JS") == "offset|value|TypeError|TypeError|RangeError");
}
