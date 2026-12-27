// Phase 1414, finding 1414: a `break` that exits a `switch` through nested
// `try`/`finally` blocks left the tree-walker's completion `undefined`,
// where Node v22.22.3 and the bytecode VM both answer the value the abrupt
// statement carried. `exec_switch` counted only statements that ended
// normally when it decided what the clause left; the statement that left
// abruptly wrote the slot too, and the slot is the question §14.12.11 asks.
// Every expected answer below was read from Node v22.22.3 first; the three
// row cases are the ones Phase 1369's differential run found and could not
// touch, because PR #1323 held `src/js/JsEval.cpp` then.

TEST(a_switch_break_through_nested_finally_keeps_its_completion) {
    using namespace litebird;
    EventLoop::default_loop().run_until_idle(std::chrono::seconds(1));

    auto doc = std::make_shared<Document>();
    doc->set_url("https://switch-break-1414.test/");
    JsInterpreter js(doc);
    js.load_page("<!doctype html><html><body></body></html>", true);
    js.notify_document_loaded();
    EventLoop::default_loop().run_until_idle(std::chrono::seconds(1));

    // The three cases of the row, in the row's order. The first has no
    // statement of its own after the try, so the old count of Normal
    // statements was zero and the 10 the try left was overwritten.
    assert(js.eval("switch(1){case 1:try{10;break}finally{try{20}finally{30}}}")
               .to_string() == "10");
    assert(js.eval("switch(1){case 1:try{10;break}finally{try{20;break}finally{30}}}")
               .to_string() == "20");
    assert(js.eval("switch(1){case 1:try{10;throw 2}finally{try{20;break}finally{30}}}")
               .to_string() == "20");

    // The neighbours that already agreed, so the fix cannot trade one
    // answer for another: a value before the try, an empty clause, a
    // declaration before the break, a plain value clause, the labelled
    // block's `2; switch …` whose switch writes `undefined` as a value,
    // the single-level `try` the row measured as correct on all three
    // engines, and a break whose try leaves nothing.
    assert(js.eval("switch(1){case 1:7;try{2;break}finally{3}}").to_string() == "2");
    assert(js.eval("switch(1){case 1: break;}").to_string() == "undefined");
    assert(js.eval("switch(1){case 1: var x; break;}").to_string() == "undefined");
    assert(js.eval("switch(1){case 1:10;break}").to_string() == "10");
    assert(js.eval("label:{2; switch(1){case 1: break;}}").to_string() == "undefined");
    assert(js.eval("1;switch(1){case 1:try{2}finally{3};break}").to_string() == "2");
    assert(js.eval("switch(1){case 1:try{break}finally{}}").to_string() == "undefined");

    // The same three through an `eval` nested in the program: the inner
    // eval's completion is read the way the differential oracle reads the
    // outer one, two completion slots deep.
    assert(js.eval("eval('switch(1){case 1:try{10;break}finally{try{20}finally{30}}}')")
               .to_string() == "10");
    assert(js.eval("eval('switch(1){case 1:try{10;break}finally{try{20;break}finally{30}}}')")
               .to_string() == "20");
}
