// Phase 1360: signDisplay is selected after rounding, with -0 and NaN
// distinct from negative finite numbers. These answers are Chromium/Node's.
TEST(intl_number_format_selects_sign_after_rounding) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><body></body></html>");
    auto ask = [&](const std::string& body) {
        return page.js.eval("(function(){" + body + "})()").to_string();
    };
    assert(ask(R"JS(
        var modes=['auto','always','never','exceptZero','negative'], out=[];
        var values=[-Infinity,-2,-0.49,-0,0,0.49,2,Infinity,NaN];
        for(var i=0;i<modes.length;i++) {
            var f=new Intl.NumberFormat('en-US',{signDisplay:modes[i],maximumFractionDigits:0});
            var r=[f.resolvedOptions().signDisplay];
            for(var j=0;j<values.length;j++) r.push(f.format(values[j]));
            out.push(r.join(','));
        }
        return out.join('|');
    )JS") == "auto,-∞,-2,-0,-0,0,0,2,∞,NaN|"
             "always,-∞,-2,-0,-0,+0,+0,+2,+∞,+NaN|"
             "never,∞,2,0,0,0,0,2,∞,NaN|"
             "exceptZero,-∞,-2,0,0,0,0,+2,+∞,NaN|"
             "negative,-∞,-2,0,0,0,0,2,∞,NaN");
    assert(ask(R"JS(
        var out=[];
        for(var mode of ['auto','always','never','exceptZero','negative']) {
            var p=new Intl.NumberFormat('en-US',{style:'percent',signDisplay:mode});
            var c=new Intl.NumberFormat('fr-FR',{style:'currency',currency:'EUR',signDisplay:mode});
            out.push([p.format(-0),p.format(0.004),p.format(NaN),p.format(Infinity),
                      c.format(-0),c.format(1),c.format(NaN),c.format(-Infinity)].join(','));
        }
        return out.join('|');
    )JS") == "-0%,0%,NaN%,∞%,-0,00 €,1,00 €,NaN €,-∞ €|"
             "-0%,+0%,+NaN%,+∞%,-0,00 €,+1,00 €,+NaN €,-∞ €|"
             "0%,0%,NaN%,∞%,0,00 €,1,00 €,NaN €,∞ €|"
             "0%,0%,NaN%,+∞%,0,00 €,+1,00 €,NaN €,-∞ €|"
             "0%,0%,NaN%,∞%,0,00 €,1,00 €,NaN €,-∞ €");
    assert(ask(R"JS(
        var values=[undefined,'auto','always','never','exceptZero','negative',
                    null,false,1,'','Auto','accounting',{},Symbol('x')], out=[];
        for(var i=0;i<values.length;i++) try {
            out.push(new Intl.NumberFormat('en-US',{signDisplay:values[i]}).resolvedOptions().signDisplay);
        } catch(e) {out.push(e.name);}
        return out.join('|');
    )JS") == "auto|auto|always|never|exceptZero|negative|RangeError|RangeError|RangeError|"
             "RangeError|RangeError|RangeError|RangeError|TypeError");
    assert(ask(R"JS(
        var calls=[];
        var options={get signDisplay(){calls.push('get');return {
            toString:function(){calls.push('string');return 'always';}}}};
        var f=new Intl.NumberFormat('en-US',options);
        return calls.join(',')+'|'+f.format(1)+'|'+f.resolvedOptions().signDisplay;
    )JS") == "get,string|+1|always");
}
