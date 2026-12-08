// Phase 917, finding 917: a logical inset moves the box, whichever of the
// two spellings was written later, in every writing mode (docs/tasks/
// 873-a-logical-inset-moves-no-box.md). The computed values below were
// measured by the landing session against jsdom 31 and Chromium 158 on
// 7 December 2026 (`main` at 966c74d): `top: 9px; inset-block-start: 2px`
// computes 2px in both references, and in `writing-mode: vertical-rl`
// `inset-block-start: 7px; inset-inline-start: 3px` computes `right: 7px;
// top: 3px`. The placements are the same page laid out: a relative box's
// static position plus the mapped sides, an absolute twin pair against the
// formula, and the `inset` shorthand as the physical control.
TEST(logical_insets_move_the_box_in_cascade_order_and_writing_mode) {
    using namespace litebird;

    // --- Computed values (the declaration path, as suite 789 reads them).
    {
        TestPage page(TestPage::WithUrl{});
        JsInterpreter& js = page.js;
        js.load_page(
            "<!DOCTYPE html><html><head><title>917</title></head><body>"
            "<div id=hor style='inset-block-start:7px;inset-inline-start:3px'></div>"
            "<div id=ord style='top:9px;inset-block-start:2px'></div>"
            "<div id=ord2 style='inset-block-start:2px;top:9px'></div>"
            "<div id=vert style='writing-mode:vertical-rl;inset-block-start:7px;"
            "inset-inline-start:3px'></div>"
            "</body></html>");
        js.notify_document_loaded();
        auto cs = [&](const char* id, const char* property) {
            std::string script = "getComputedStyle(document.getElementById('";
            script += id;
            script += "')).getPropertyValue('";
            script += property;
            script += "')";
            return js.eval(script).to_string();
        };

        // The logical-only horizontal case Phase 789 measured: the logical
        // value keeps its own name and supplies the physical side.
        assert(cs("hor", "inset-block-start") == "7px");
        assert(cs("hor", "inset-inline-start") == "3px");
        assert(cs("hor", "top") == "7px");
        assert(cs("hor", "left") == "3px");

        // The two names are one value: the later declaration wins, both
        // ways round (the landing session's row, jsdom 31 and Chromium 158).
        assert(cs("ord", "top") == "2px");
        assert(cs("ord", "inset-block-start") == "2px");
        assert(cs("ord2", "top") == "9px");

        // A vertical writing mode maps the same way (CSS Writing Modes 3
        // §3.1: block axis right-to-left, inline axis top-to-bottom): the
        // physical sides are `right` and `top`, the logical names keep 7 and
        // 3, and nothing computes to `auto` any more.
        assert(cs("vert", "top") == "3px");
        assert(cs("vert", "right") == "7px");
        assert(cs("vert", "inset-block-start") == "7px");
        assert(cs("vert", "inset-inline-start") == "3px");
    }

    // --- Placement: the same declarations, laid out.
    const std::string page = R"html(
        <!doctype html><html><head><style>
          body { margin: 0; }
          div { display: block; }
        </style></head><body>
          <div id=a style="position:relative;width:100px;height:20px;inset-block-start:7px;inset-inline-start:3px"></div>
          <div id=b style="position:relative;width:100px;height:20px;inset-block:3px 4px;inset-inline:5px 6px"></div>
          <div id=e style="position:relative;width:100px;height:20px;top:9px;inset-block-start:2px"></div>
          <div id=f style="position:relative;width:100px;height:20px;inset-block-start:2px;top:9px"></div>
          <div id=g style="position:relative;width:100px;height:20px;writing-mode:vertical-rl;inset-block-start:7px;inset-inline-start:3px"></div>
          <div id=d style="position:relative;width:100px;height:20px;inset:5px 6px 7px 8px"></div>
          <div id=p style="position:relative;width:400px;height:40px">
            <div id=c style="position:absolute;width:100px;height:20px;inset-inline-end:10px;inset-block-end:5px"></div>
            <div id=ct style="position:absolute;width:100px;height:20px;right:10px;bottom:5px"></div>
          </div>
        </body></html>
    )html";

    auto doc = HtmlParser::parse(page);
    StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, 800.0f, 600.0f);
    auto root = LayoutTree::build(doc, resolver, 800.0f, 600.0f);
    assert(root);

    std::function<std::shared_ptr<LayoutBox>(const std::shared_ptr<LayoutBox>&, const std::string&)>
        find_by_id = [&](const std::shared_ptr<LayoutBox>& b,
                         const std::string& id) -> std::shared_ptr<LayoutBox> {
        if (!b) return nullptr;
        if (b->node && b->node->is_element() &&
            b->node->as_element()->get_attribute("id") == id) {
            return b;
        }
        for (const auto& ch : b->children) {
            if (auto found = find_by_id(ch, id)) return found;
        }
        return nullptr;
    };
    auto at = [&](const char* id) {
        const auto box = find_by_id(root, id);
        assert(box);
        return std::pair<float, float>{box->dimensions.content.x, box->dimensions.content.y};
    };
    auto near = [](float got, float want) { return std::abs(got - want) < 0.01f; };

    // Static positions in flow (body margin 0): a at y0, b at 20, e at 40,
    // f at 60, g at 80, d at 100, p at 120. A relative offset is added to
    // the static position, so each box's content edge reads the mapped
    // sides directly.
    {
        const auto [x, y] = at("a");
        assert(near(x, 3.0f) && near(y, 7.0f));   // block-start → top, inline-start → left
    }
    {
        const auto [x, y] = at("b");
        assert(near(x, 5.0f) && near(y, 23.0f));  // inset-block 3px 4px, inset-inline 5px 6px
    }
    {
        const auto [x, y] = at("e");
        assert(near(x, 0.0f) && near(y, 42.0f));  // top:9 loses to the later inset-block-start:2
    }
    {
        const auto [x, y] = at("f");
        assert(near(x, 0.0f) && near(y, 69.0f));  // the other order: top:9 wins
    }
    {
        const auto [x, y] = at("g");
        assert(near(x, -7.0f) && near(y, 83.0f)); // vertical-rl: block-start → right, inline-start → top
    }
    {
        const auto [x, y] = at("d");
        assert(near(x, 8.0f) && near(y, 105.0f)); // the physical shorthand, unchanged
    }

    // Absolute: the logical twin and the physical twin land on the same
    // pixel, and that pixel is the formula — p's origin plus 400 − 10 − 100
    // across and 40 − 5 − 20 down.
    {
        const auto [px, py] = at("p");
        const auto [cx, cy] = at("c");
        const auto [tx, ty] = at("ct");
        assert(near(cx, tx) && near(cy, ty));
        assert(near(cx, px + 400.0f - 10.0f - 100.0f));
        assert(near(cy, py + 40.0f - 5.0f - 20.0f));
    }
}
