// Phase 1025: a scalar times a comparison function in a calc declaration.
TEST(calc_comparison_products_serialize_with_scalar_first) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><body><div id='x'></div></body></html>");
    JsInterpreter& js = page.js;
    js.eval("var x=document.getElementById('x'); "
            "function write(v){x.style.setProperty('margin-left',v); return x.style.marginLeft}");
    assert(js.eval("write('calc(min(10px, 2em) * 2)')").to_string() == "calc(2 * min(10px, 2em))");
    assert(js.eval("write('calc(2 * max(3px, 2em))')").to_string() == "calc(2 * max(3px, 2em))");
    assert(js.eval("write('calc(clamp(1px, 2em, 100px) * 0)')").to_string() == "calc(0 * clamp(1px, 2em, 100px))");
    assert(js.eval("write('calc(min(10px, 2em) * -2)')").to_string() == "calc(-2 * min(10px, 2em))");
    assert(js.eval("write('calc(min(10px, 2em) / -2)')").to_string() == "calc(-0.5 * min(10px, 2em))");
    assert(js.eval("write('calc(min(3px + 7px, 2em) * 2 * 3)')").to_string() == "calc(6 * min(10px, 2em))");
    assert(js.eval("write('calc(3 * (min(10px, 2em) * 2))')").to_string() == "calc(6 * min(10px, 2em))");
    assert(js.eval("write('calc(min(10px, 2em) * 1)')").to_string() == "min(10px, 2em)");
    assert(js.eval("write('calc(min(10px, 20px) * 2)')").to_string() == "calc(20px)");
    // A sum of functions is not one multiplied function: keep it unchanged.
    assert(js.eval("write('calc(min(10px, 2em) * 2 + min(10px, 2em) * 3)')").to_string() ==
           "calc(min(10px, 2em) * 2 + min(10px, 2em) * 3)");
    assert(js.eval("write('calc(1px + min(10px, 2em) * 2)')").to_string() ==
           "calc(1px + min(10px, 2em) * 2)");
    assert(js.eval("write('calc(min(10px, 2em) / 0)')").to_string() == "calc(min(10px, 2em) / 0)");
}
