// Phase 1143: CSSOM writes must reach the layout as well as computed style.
// Independent Chromium probes: tests/dom/1143-cssom-{layout,neighbours,import}.
TEST(stylesheet_cssom_writes_reflow_the_document) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.load(
        "<!doctype html><style id=s>#host { width: 300px }"
        ".a { width: 10px; display: block } .b { width: 20px; display: block }"
        ".c { width: 30px; display: block } @media screen { .m {width: 50px;display:block} }"
        "</style><div id=host><div class=a></div><div class=b></div><div class=c></div>"
        "<div class=m></div><div class=e></div></div>");
    js.eval(R"JS(
        var errors=[];
        function eq(k,a,b) { if(String(a)!==String(b)) errors.push(k+': '+a+' != '+b); }
        var style=document.getElementById('s'), sheet=style.sheet, text=style.textContent;
        var a=document.querySelector('.a'),b=document.querySelector('.b'),c=document.querySelector('.c');
        var m=document.querySelector('.m'),e=document.querySelector('.e');
        eq('initial',a.offsetWidth,10); eq('b initial',b.offsetWidth,20);
        sheet.deleteRule(1); eq('delete',a.offsetWidth,300);
        sheet.insertRule('.e{width:70px;display:block}',0); eq('insert',e.offsetWidth,70);
        sheet.cssRules[3].style.width='33px'; eq('declaration',c.offsetWidth,33);
        sheet.cssRules[2].selectorText='.other'; eq('selector',b.offsetWidth,300);
        sheet.cssRules[4].cssRules[0].style.width='55px'; eq('nested',m.offsetWidth,55);
        eq('DOM text unchanged',style.textContent,text);
        sheet.disabled=true; eq('disabled e',e.offsetWidth,1008); eq('disabled m',m.offsetWidth,1008);
        sheet.disabled=false; eq('enabled e',e.offsetWidth,70); eq('enabled m',m.offsetWidth,55);
        sheet.cssRules[4].media.mediaText='print'; eq('nested media print',m.offsetWidth,300);
        sheet.cssRules[4].media.mediaText='screen'; eq('nested media screen',m.offsetWidth,55);
        var oldSourceSheet=sheet;
        style.textContent='#host{width:300px}.a{width:81px;display:block}';
        eq('new source',a.offsetWidth,81);
        eq('new sheet rule count',style.sheet.cssRules.length,2);
        eq('inserted rule gone',e.offsetWidth,300);
        oldSourceSheet.insertRule('.a{width:99px}',oldSourceSheet.cssRules.length);
        eq('old source sheet does not apply',a.offsetWidth,81);
        var old=style.sheet; style.remove(); eq('detached',a.offsetWidth,1008);
        document.head.appendChild(style); eq('reattached',a.offsetWidth,81);
        old.insertRule('.a{width:99px}',old.cssRules.length); eq('old sheet is detached',a.offsetWidth,81);
        var fresh=style.sheet; fresh.insertRule('.a{width:83px}',fresh.cssRules.length);
        eq('fresh sheet insertion',a.offsetWidth,83); style.firstChild.data=style.firstChild.data;
        eq('same character data resets sheet',a.offsetWidth,81);
        eq('character data creates new sheet',fresh===style.sheet,false);
        var round=style.sheet; round.insertRule('.a{width:84px}',round.cssRules.length);
        var original=style.textContent; style.textContent=original;
        eq('same text keeps sheet',style.sheet===round,true); eq('same text keeps CSSOM edits',a.offsetWidth,84);
        style.textContent='.a{width:85px}'; style.textContent=original;
        eq('source round trip resets',a.offsetWidth,81); eq('source round trip new sheet',style.sheet===round,false);
        var again=style.sheet; again.insertRule('.a{width:86px}',again.cssRules.length);
        var extra=document.createTextNode(' '); style.appendChild(extra); style.removeChild(extra);
        eq('child round trip resets',a.offsetWidth,81); eq('child round trip new sheet',style.sheet===again,false);
        var adopted=new CSSStyleSheet(); adopted.replaceSync('.a{width:91px}');
        document.adoptedStyleSheets=[adopted]; eq('adopted',a.offsetWidth,91);
        adopted.disabled=true; eq('adopted disabled',a.offsetWidth,81);
        adopted.disabled=false; eq('adopted re-enabled',a.offsetWidth,91);
        adopted.media.mediaText='print'; eq('adopted print',a.offsetWidth,81);
        adopted.media.mediaText='screen'; eq('adopted screen',a.offsetWidth,91);
        adopted.cssRules[0].style.width='92px'; eq('adopted edit',a.offsetWidth,92);
        adopted.deleteRule(0); eq('adopted delete',a.offsetWidth,81);
        document.adoptedStyleSheets=[]; eq('adopted remove',a.offsetWidth,81);
        var frame=document.createElement('iframe'); document.body.appendChild(frame);
        var fd=frame.contentDocument, fs=fd.createElement('style');
        fs.textContent='.frame-target{display:block;width:41px}'; fd.head.appendChild(fs);
        var fe=fd.createElement('div'); fe.className='frame-target'; fd.body.appendChild(fe);
        var childSheet=fs.sheet; eq('child before',fe.offsetWidth,41);
        childSheet.cssRules[0].style.width='43px'; eq('child declaration',fe.offsetWidth,43);
        childSheet.insertRule('.frame-target{width:45px}',1); eq('child insertion',fe.offsetWidth,45);
    )JS");
    auto errors = js.eval("errors.join('; ')").to_string();
    if (!errors.empty()) std::fprintf(stderr, "FAILURES: %s\n", errors.c_str());
    assert(errors.empty());

    TestPage imported(TestPage::WithUrl{});
    JsInterpreter& css = imported.load(
        "<!doctype html><style id=s>@import url('data:text/css,.imported%7Bwidth%3A37px%3Bdisplay%3Ablock%7D');"
        ".edited{width:19px;display:block}</style><div class=imported></div><div class=edited></div>");
    assert(css.eval("document.querySelector('.imported').offsetWidth").to_string() == "37");
    css.eval("document.getElementById('s').sheet.cssRules[1].style.width='21px'");
    assert(css.eval("document.querySelector('.imported').offsetWidth").to_string() == "37");
    assert(css.eval("document.querySelector('.edited').offsetWidth").to_string() == "21");
}
