// Phase 1397, finding 1397: `display: flow-root` establishes a block
// formatting context, so its auto height contains its floats. The definite
// height and ordinary block controls must keep their existing answers.
TEST(flow_root_contains_its_floats) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    auto& js = page.load(R"HTML(
<!doctype html><html><head><style>
html,body{margin:0;padding:0}
.f{float:left;width:50px;height:300px}
</style></head><body>
<div id="auto" style="display:flow-root"><div class="f"></div></div>
<div id="definite" style="display:flow-root;height:10px"><div class="f"></div></div>
<div id="plain"><div class="f"></div></div>
<div id="ratio" style="display:flow-root;width:200px;aspect-ratio:16/9"><div class="f"></div></div>
</body></html>
)HTML");
    auto height = [&](const char* id) {
        return js.eval("(function(){var r=document.getElementById('" + std::string(id) +
                       "').getBoundingClientRect();return String(Math.round(r.height*1000)/1000);})()").to_string();
    };
    assert(height("auto") == "300");
    assert(height("definite") == "10");
    assert(height("plain") == "0");
    assert(height("ratio") == "300");
}
