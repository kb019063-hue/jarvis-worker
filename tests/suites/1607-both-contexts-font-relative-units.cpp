// Phase 1607, finding 1607: the font shorthand resolves viewport units,
// ch/ex/cap/ic/lh and their root variants, and calc()/min()/max()/clamp()
// sizes, against the owner element's font (connected), a 10px surrogate
// (detached HTML), documents' captured root metrics (detached rem &
// friends), or fixed references (offscreen).
static std::string js_quoted(const std::string& text) {
    std::string out="'";
    for(const char c : text) { if(c=='\\'||c=='\'') out+='\\'; out+=c; }
    return out+"'";
}
TEST(both_contexts_font_relative_units) {
  {
    TestPage page;
    auto& js=page.js;
    js.eval(R"JS(
        function attempt(x,v){x.font='16px serif';try{x.font=v;}catch(e){return 'throw '+e.name+' :: '+e.message+' | '+x.font;}return x.font;}
        document.documentElement.style.cssText='font-size:40px;font-family:serif;line-height:50px;';
        document.body.style.cssText='font-family:monospace;font-size:20px;line-height:30px;';
        var che=document.createElement('canvas'),conn=che.getContext('2d');
        document.body.appendChild(che);
        var det=document.createElement('canvas').getContext('2d');
        var off=new OffscreenCanvas(8,8).getContext('2d');
        function scenario(style){
          var div=document.createElement('div');div.style.cssText=style;document.body.appendChild(div);
          var c=document.createElement('canvas').getContext('2d');div.appendChild(c.canvas);return c;
        }
    )JS");
    // Connected: the element's font (body 20px monospace, line-height 30px)
    // is the determinant, whatever the shorthand names.
    for(const auto& [input,expected] : {std::pair{"'1ch serif'","'12.041px serif'"},
            {"'1ch monospace'","'12.041px monospace'"},
            {"'1ex serif'","'11px serif'"},
            {"'1ic serif'","'20px serif'"},
            {"'1lh serif'","'30px serif'"},
            {"'1rem serif'","'40px serif'"},
            {"'1rlh serif'","'50px serif'"},
            {"'1rch serif'","'25.4492px serif'"},
            {"'1ric serif'","'40px serif'"},
            {"'2ch serif'","'24.082px serif'"},
            {"'150% serif'","'30px serif'"},
            {"'larger serif'","'24px serif'"},
            {"'smaller serif'","'16.6667px serif'"}}) {
        assert(js.eval(std::string("attempt(conn,")+input+")==="+expected).is_truthy());
    }
    // Viewport units track the window (asserted as ratios so the suite
    // does not depend on the harness viewport size).
    js.eval("conn.font='1vw serif';var vw=parseFloat(conn.font);conn.font='10vw serif';var vw10=parseFloat(conn.font);"
            "conn.font='1vh serif';var vh=parseFloat(conn.font);conn.font='10vmin serif';var vmin=parseFloat(conn.font);"
            "conn.font='10vi serif';var vi=parseFloat(conn.font);conn.font='10vb serif';var vb=parseFloat(conn.font);");
    assert(js.eval("vw10===vw*10&&vw>0&&Math.abs(vw*100-window.innerWidth)<0.01").is_truthy());
    assert(js.eval("vh>0&&Math.abs(vh*100-window.innerHeight)<0.01").is_truthy());
    assert(js.eval("vmin===Math.min(vw10,vh*10)").is_truthy());
    assert(js.eval("vi===vw10&&vb===vh*10").is_truthy());
    // Element scenarios: serif sizes where the x-height/cap agree, the
    // italic raw-ink values, bold ch, and the unset/nonexistent-family
    // raw default-sans metrics.
    assert(js.eval("var s=scenario('font-family:serif;font-size:16px;');"
                   "attempt(s,'1ex serif')==='9px serif'&&attempt(s,'1cap serif')==='12px serif'").is_truthy());
    assert(js.eval("var s=scenario('font-family:serif;font-size:40px;font-style:italic;');"
                   "attempt(s,'1ex serif')==='20.7656px serif'&&attempt(s,'1cap serif')==='29.1563px serif'").is_truthy());
    assert(js.eval("var s=scenario('font-family:serif;font-size:20px;font-weight:700;');"
                   "attempt(s,'1ch serif')==='13.916px serif'").is_truthy());
    // No family of its own: inherits the body's monospace (the raw
    // default-sans metrics are the nonexistent-family case below).
    assert(js.eval("var s=scenario('font-size:40px;');"
                   "attempt(s,'1ex serif')==='22px serif'&&attempt(s,'1cap serif')==='30px serif'"
                   "&&attempt(s,'1ch serif')==='24.082px serif'&&attempt(s,'1lh serif')==='30px serif'").is_truthy());
    assert(js.eval("var s=scenario('font-family:ZZNonexistentZZ;font-size:40px;');"
                   "attempt(s,'1ex serif')==='21.875px serif'").is_truthy());
    // Root-relative units at a 20px root (fresh canvas after the change).
    js.eval("document.documentElement.style.cssText='font-size:20px;font-family:serif;line-height:50px;';"
            "var rc=document.createElement('canvas').getContext('2d');document.body.appendChild(rc.canvas);");
    assert(js.eval("attempt(rc,'1rex serif')==='11px serif'&&attempt(rc,'1rcap serif')==='15px serif'").is_truthy());
    js.eval("document.documentElement.style.cssText='font-size:40px;font-family:serif;line-height:50px;';rc.canvas.remove();");
    // Detached (after the connected assignments above captured the root):
    // surrogate element units, snapshot root units, lone-monospace split.
    for(const auto& [input,expected] : {std::pair{"'1em serif'","'10px serif'"},
            {"'1ch serif'","'6.3623px serif'"},
            {"'1ex serif'","'5.46875px serif'"},
            {"'1cap serif'","'7.29688px serif'"},
            {"'1lh serif'","'11px serif'"},
            {"'1ic serif'","'10px serif'"},
            {"'bold 1ch serif'","'bold 6.3623px serif'"},
            {"'1rem serif'","'40px serif'"},
            {"'1rlh serif'","'50px serif'"},
            {"'1rch serif'","'25.4492px serif'"},
            {"'calc(1rem) serif'","'40px serif'"},
            {"'1em monospace'","'8.125px monospace'"},
            {"'1ch monospace'","'5.16937px monospace'"},
            {"'calc(1em) monospace'","'10px monospace'"},
            {"'calc(1ch) monospace'","'6.3623px monospace'"},
            {"'calc(100%) monospace'","'8.125px monospace'"},
            {"'calc(50% + 1em) monospace'","'15px monospace'"},
            {"'min(50%, 30px) monospace'","'5px monospace'"},
            {"'1rlh monospace'","'40.625px monospace'"},
            {"'calc(1rlh) monospace'","'50px monospace'"},
            {"'10vw serif'","'102.4px serif'"}}) {
        assert(js.eval(std::string("attempt(det,")+input+")==="+expected).is_truthy());
    }
    // A detached subtree still uses the surrogate, not the div's font.
    js.eval("var dv=document.createElement('div');dv.style.cssText='font-family:monospace;font-size:30px;line-height:33px;';"
            "var sc=document.createElement('canvas').getContext('2d');dv.appendChild(sc.canvas);");
    assert(js.eval("attempt(sc,'1em serif')==='10px serif'&&attempt(sc,'1lh serif')==='11px serif'").is_truthy());
    // Offscreen: fixed references.
    for(const auto& [input,expected] : {std::pair{"'1em serif'","'10px serif'"},
            {"'1rem serif'","'10px serif'"},
            {"'1ic serif'","'10px serif'"},
            {"'1ric serif'","'10px serif'"},
            {"'1ex serif'","'5px serif'"},
            {"'1rex serif'","'5px serif'"},
            {"'1ch serif'","'0px serif'"},
            {"'1cap serif'","'0px serif'"},
            {"'1lh serif'","'0px serif'"},
            {"'1rch serif'","'0px serif'"},
            {"'1rlh serif'","'0px serif'"},
            {"'100% serif'","'0px serif'"},
            {"'larger serif'","'0px serif'"},
            {"'10vw serif'","'0px serif'"},
            {"'calc(1em + 1rem) serif'","'20px serif'"}}) {
        assert(js.eval(std::string("attempt(off,")+input+")==="+expected).is_truthy());
    }
  }
  {
    // A detached root-relative resolution first captures the phantom
    // 16px default root for the document's life.
    TestPage page;
    auto& js=page.js;
    js.eval(R"JS(
        function attempt(x,v){x.font='16px serif';try{x.font=v;}catch(e){return 'throw '+e.name+' :: '+e.message+' | '+x.font;}return x.font;}
        document.documentElement.style.cssText='font-size:40px;font-family:serif;line-height:50px;';
        document.body.style.cssText='font-family:monospace;font-size:20px;line-height:30px;';
        var det=document.createElement('canvas').getContext('2d');
    )JS");
    assert(js.eval("attempt(det,'1rem serif')==='16px serif'").is_truthy());
    assert(js.eval("attempt(det,'1rlh serif')==='19px serif'").is_truthy());
    assert(js.eval("attempt(det,'calc(1rem) serif')==='16px serif'").is_truthy());
    // A later connected assignment does not unlock it; connected reads
    // themselves stay live.
    js.eval("var che=document.createElement('canvas'),conn=che.getContext('2d');document.body.appendChild(che);conn.font='20px serif';");
    assert(js.eval("attempt(det,'1rem serif')==='16px serif'").is_truthy());
    assert(js.eval("attempt(conn,'1rem serif')==='40px serif'").is_truthy());
  }
  {
    // A connected assignment first captures the live root; detached
    // reads use that snapshot even after the root changes size.
    TestPage page;
    auto& js=page.js;
    js.eval(R"JS(
        function attempt(x,v){x.font='16px serif';try{x.font=v;}catch(e){return 'throw '+e.name+' :: '+e.message+' | '+x.font;}return x.font;}
        document.documentElement.style.cssText='font-size:40px;font-family:serif;line-height:50px;';
        document.body.style.cssText='font-family:monospace;font-size:20px;line-height:30px;';
        var che=document.createElement('canvas'),conn=che.getContext('2d');
        document.body.appendChild(che);
        conn.font='20px serif';
        var det=document.createElement('canvas').getContext('2d');
    )JS");
    assert(js.eval("attempt(det,'1rem serif')==='40px serif'").is_truthy());
    assert(js.eval("attempt(det,'1rlh serif')==='50px serif'").is_truthy());
    js.eval("document.documentElement.style.cssText='font-size:24px;font-family:serif;line-height:50px;';");
    assert(js.eval("attempt(det,'1rem serif')==='40px serif'").is_truthy());
    js.eval("var che2=document.createElement('canvas'),conn2=che2.getContext('2d');document.body.appendChild(che2);");
    assert(js.eval("attempt(conn2,'1rem serif')==='24px serif'").is_truthy());
  }
  {
    TestPage page;
    auto& js=page.js;
    js.eval(R"JS(
        function attempt(x,v){x.font='16px serif';try{x.font=v;}catch(e){return 'throw '+e.name+' :: '+e.message+' | '+x.font;}return x.font;}
        document.documentElement.style.cssText='font-size:40px;font-family:serif;line-height:50px;';
        document.body.style.cssText='font-family:monospace;font-size:20px;line-height:30px;';
        var che=document.createElement('canvas'),conn=che.getContext('2d');
        document.body.appendChild(che);
        var off=new OffscreenCanvas(8,8).getContext('2d');
    )JS");
    // Arithmetic, precedence, functions and saturation (connected:
    // element 20px, root 40px, viewport the harness window).
    for(const auto& [input,expected] : {std::pair{"'calc(20px) serif'","'20px serif'"},
            {"'calc(1em + 5px) serif'","'25px serif'"},
            {"'calc(2 * 10px) serif'","'20px serif'"},
            {"'calc(10px / 2 / 5) serif'","'1px serif'"},
            {"'calc(10px + 5px * 2) serif'","'20px serif'"},
            {"'calc(100% / 2) serif'","'10px serif'"},
            {"'calc(10px + 50%) serif'","'20px serif'"},
            {"'calc(1ch + 1ex) serif'","'23.041px serif'"},
            {"'calc((10px + 5px) * 2) serif'","'30px serif'"},
            {"'CALC(20PX) serif'","'20px serif'"},
            {"'calc(1e2px) serif'","'100px serif'"},
            {"'min(30px, 1em) serif'","'20px serif'"},
            {"'max(30px, 1em) serif'","'30px serif'"},
            {"'min(20px) serif'","'20px serif'"},
            {"'clamp(5px, 1em, 15px) serif'","'15px serif'"},
            {"'clamp(5px, 100px, 15px) serif'","'15px serif'"},
            {"'clamp(50px, 100px, 15px) serif'","'50px serif'"},
            {"'calc(min(30px, 1em) + 2px) serif'","'22px serif'"},
            {"'min(calc(10px), calc(20px)) serif'","'10px serif'"},
            {"'min(calc(1px * infinity), 5px) serif'","'5px serif'"},
            {"'calc(1px * infinity) serif'","'10000px serif'"},
            {"'calc(10px / 0) serif'","'10000px serif'"},
            {"'calc(1px * NaN) serif'","'0px serif'"},
            {"'max(calc(1px * NaN), 5px) serif'","'0px serif'"},
            {"'calc(-5px) serif'","'0px serif'"},
            {"'calc(5px - 10px) serif'","'0px serif'"},
            {"'calc(infinity * 0px) serif'","'0px serif'"},
            {"'calc(-infinity * 1px) serif'","'0px serif'"}}) {
        assert(js.eval(std::string("attempt(conn,")+input+")==="+expected).is_truthy());
    }
    // Invalid calc()s retain the preset font.
    for(const char* input : {"'calc(1em+5px) serif'","'calc(1em +5px) serif'","'calc(-(5px)) serif'",
            "'clamp(1px, 2px) serif'","'calc(2 * 3) serif'","'calc(20) serif'","'calc(1px + 2) serif'",
            "'calc(10px + (2 * 3px)) serif'","'calc() serif'","'calc(10px +) serif'","'calc(10px 5px) serif'",
            "'calc(var(--x)) serif'","'calc(small) serif'","'calc(10px * 2px) serif'","'calc(10px / 2px) serif'",
            "'-5px serif'","'75% 20px serif'","'calc(75%) calc(20px) serif'"}) {
        assert(js.eval(std::string("attempt(conn,")+input+")==='16px serif'").is_truthy());
    }
    // Weights: quarter-floored serialisation, calc() clamping to 1..1000.
    for(const auto& [input,expected] : {std::pair{"'700.9 20px serif'","'700 20px serif'"},
            {"'700.1 20px serif'","'bold 20px serif'"},
            {"'700.24 20px serif'","'bold 20px serif'"},
            {"'700.25 20px serif'","'700 20px serif'"},
            {"'400.24 20px serif'","'20px serif'"},
            {"'400.26 20px serif'","'400 20px serif'"},
            {"'calc(700) 20px serif'","'bold 20px serif'"},
            {"'calc(700.9) 20px serif'","'700 20px serif'"},
            {"'calc(0) 20px serif'","'1 20px serif'"},
            {"'calc(1001) 20px serif'","'1000 20px serif'"},
            {"'calc(NaN) 20px serif'","'1 20px serif'"},
            {"'calc(infinity) 20px serif'","'1000 20px serif'"},
            {"'calc(700) calc(20px) serif'","'bold 20px serif'"},
            {"'oblique calc(20deg) 20px serif'","'20px serif'"},
            {"'oblique calc(14deg) 20px serif'","'italic 20px serif'"},
            {"'oblique calc(20px) serif'","'italic 20px serif'"},
            {"'20px/calc(1.5) serif'","'20px serif'"},
            {"'20px/1rlh serif'","'20px serif'"}}) {
        assert(js.eval(std::string("attempt(conn,")+input+")==="+expected).is_truthy());
    }
    for(const char* input : {"'0.5 20px serif'","'1001 20px serif'","'bold calc(700) 20px serif'",
            "'oblique 100deg 20px serif'","'20px/calc(14deg) serif'"}) {
        assert(js.eval(std::string("attempt(conn,")+input+")==='16px serif'").is_truthy());
    }
    // A bare length line-height is validated and dropped, like calc().
    assert(js.eval("attempt(conn,'20px/30px serif')==='20px serif'").is_truthy());
    // Offscreen calc() resolves against the fixed references.
    for(const auto& [input,expected] : {std::pair{"'calc(1em + 1rem) serif'","'20px serif'"},
            {"'calc(100%) serif'","'0px serif'"},
            {"'calc(1ex + 1rex) serif'","'10px serif'"},
            {"'min(20px, 1em) serif'","'10px serif'"},
            {"'calc(700) 20px serif'","'bold 20px serif'"}}) {
        assert(js.eval(std::string("attempt(off,")+input+")==="+expected).is_truthy());
    }
  }
}
