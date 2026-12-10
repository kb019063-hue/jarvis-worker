// Phase 1022, finding 1022: a shadow tree's `:host` and `:host(arg)` rules
// style the host, and so the host's computed style. CSS Shadow 1 §3.1 makes
// them apply to the host; the DOM matcher answers "never" for `:host`, and
// `compute_block` took only the document's sheets for the host, so every
// answer here was black before the fix. CSS Scoping 1 §3.3 orders them: a
// normal shadow `:host` rule loses to the document's declarations whatever
// its specificity, and an !important one beats the document's own.
//
// The answers are those of jsdom and Chromium 158, measured with the probe of
// the phase (`/tmp/p1022/probe.py`, `/tmp/p1022/imp.py`), not the engine's own.
// The shadow's span is not asserted: it inherits from the host through the
// shadow root, which `parent_element_of` does not cross, a defect this phase
// does not own.
namespace {

// The host `<div id=h class="a b">`, a shadow root with `tree_css`, and the
// document sheet `doc_css`. Returns the host's computed `color`.
std::string host_color(const std::string& doc_css, const std::string& tree_css) {
    using namespace litebird;
    TestPage page;
    page.load("<!DOCTYPE html><head><style>" + doc_css + "</style></head>"
              "<body><div id=\"h\" class=\"a b\"></div></body>");
    const std::string script =
        "(function () {"
        "  var h = document.getElementById('h');"
        "  var r = h.attachShadow({mode: 'open'});"
        "  r.innerHTML = '<style>" + tree_css + "</style><span>x</span>';"
        "  return getComputedStyle(h).color;"
        "})()";
    return page.js.eval(script).to_string();
}

} // namespace

TEST(a_shadow_trees_host_rules_reach_the_host_style) {
    // A shadow `:host` rule styles the host: all of its forms.
    assert(host_color("", ":host{color:rgb(7,7,7)}") == "rgb(7, 7, 7)");
    assert(host_color("", ":host(.a){color:rgb(8,8,8)}") == "rgb(8, 8, 8)");
    // The rule written later wins at equal specificity, in either order: the
    // argument's specificity is the one `:host(.a)` adds to `:host`.
    assert(host_color("", ":host{color:rgb(1,1,1)} :host(.a){color:rgb(2,2,2)}") == "rgb(2, 2, 2)");
    assert(host_color("", ":host(.a){color:rgb(2,2,2)} :host{color:rgb(1,1,1)}") == "rgb(2, 2, 2)");
    // A shadow `:host` rule that does not match the host does not style it.
    assert(host_color("", ":host(.zzz){color:rgb(3,3,3)}") == "rgb(0, 0, 0)");
    // A document sheet's `:host` rule matches no host at all.
    assert(host_color(":host{color:rgb(5,5,5)}", "") == "rgb(0, 0, 0)");
    assert(host_color(":host(.a){color:rgb(6,6,6)}", "") == "rgb(0, 0, 0)");

    // Normal: the document's declaration wins, though the shadow's rule has
    // the same or higher specificity (tree context before specificity).
    assert(host_color("#h{color:rgb(9,0,0)}", ":host{color:rgb(1,0,0)}") == "rgb(9, 0, 0)");
    assert(host_color("#h.a{color:rgb(4,0,0)}", ":host(.a.b){color:rgb(1,0,0)}") == "rgb(4, 0, 0)");
    // !important: the shadow's declaration wins over the document's normal and
    // its !important ones.
    assert(host_color("#h{color:rgb(9,0,0)}", ":host{color:rgb(1,0,0)!important}") == "rgb(1, 0, 0)");
    assert(host_color("#h{color:rgb(9,0,0)!important}", ":host{color:rgb(1,0,0)!important}") == "rgb(1, 0, 0)");
}
