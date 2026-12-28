// Finding 940: an out-of-flow (or floated) `display: inline` element is
// blockified. CSS 2.1 §9.7 and §9.5.1, CSS Display 3 §2.7: `inline`
// computes to `block`, `inline-block` to `block`, so the span generates a
// real block box instead of staying an `InlineNode` that a block child
// splits out of the tree. Chromium 158 measured on this page
// (tools/watch/chrome.sh, 8 December 2026):
//
//   s1 (position:absolute, block child, padding 5, border 3):
//     display=block rect=0,0,96,26 -- content box (8,8,80,10);
//   s2 (same with display:inline-block): display=block rect=0,60,96,26;
//   s3 (absolute, inline content only):  display=block rect=0,110,*,20;
//   f1 (float:left span):                display=block rect=0,140,*,36;
//   c1 (static control):                 display=inline.
// The engine used to answer `inline`/`inline-block` for the first four,
// report no box for s3 and f1 at all, and hand s1 a rect of 80x10 at
// (0,0) -- the split-out inner block, with the span's own padding and
// border missing. Text widths (the `*`) are font-measured, so the suite
// asserts them positive, not equal.
TEST(out_of_flow_inline_boxes_are_blockified) {
    using namespace litebird;

    // --- The computed value the read path answers (Chromium says `block`
    // for all four, `inline` for the static control).
    {
        TestPage page(TestPage::WithUrl{});
        JsInterpreter& js = page.js;
        js.load_page(
            "<!DOCTYPE html><html><head><title>940</title></head><body>"
            "<div class=rel style='position:relative;width:300px'>"
            "<span id=s1 style='position:absolute;left:0;top:0;padding:5px;"
            "border:3px solid #000'><div style='width:80px;height:10px'></div></span>"
            "<span id=s2 style='position:absolute;left:0;top:60px;display:inline-block'>x</span>"
            "<span id=s3 style='position:absolute;left:0;top:110px'>inline content</span>"
            "</div>"
            "<span id=f1 style='float:left'>floated</span>"
            "<span id=c1>static control</span>"
            "</body></html>");
        js.notify_document_loaded();
        auto display = [&](const char* id) {
            std::string script = "getComputedStyle(document.getElementById('";
            script += id;
            script += "')).display";
            return js.eval(script).to_string();
        };
        assert(display("s1") == "block");
        assert(display("s2") == "block");
        assert(display("s3") == "block");
        assert(display("f1") == "block");
        assert(display("c1") == "inline");
    }

    // --- The same page laid out: the boxes the spans never used to have.
    const std::string page = R"html(
        <!doctype html><html><head><style>
          body { margin: 0; font: 16px/20px sans-serif; }
          .rel { position: relative; width: 300px; height: 140px; margin: 0; }
        </style></head><body>
          <div class="rel">
            <span id="s1" style="position:absolute;left:0;top:0;padding:5px;border:3px solid #000"><div style="width:80px;height:10px"></div></span>
            <span id="s2" style="position:absolute;left:0;top:60px;display:inline-block;padding:5px;border:3px solid #000"><div style="width:80px;height:10px"></div></span>
            <span id="s3" style="position:absolute;left:0;top:110px">inline content</span>
          </div>
          <div class="rel" id="frel">
            <span id="f1" style="float:left;padding:5px;border:3px solid #000">floated</span>
          </div>
          <span id="c1">static control</span>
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
    auto near = [](float got, float want) { return std::abs(got - want) < 0.01f; };

    // The first `.rel` (no id) is the origin everything else is read from:
    // body margin 0 puts it at (0,0), but the suite measures rather than
    // assumes it.
    std::shared_ptr<LayoutBox> rel_box;
    std::function<void(const std::shared_ptr<LayoutBox>&)> first_div =
        [&](const std::shared_ptr<LayoutBox>& b) {
            if (!b || rel_box) return;
            if (b->node && b->node->is_element() &&
                b->node->as_element()->tag_name() == "div") {
                rel_box = b;
                return;
            }
            for (const auto& ch : b->children) first_div(ch);
        };
    first_div(root);
    assert(rel_box);
    const float ox = rel_box->dimensions.content.x;
    const float oy = rel_box->dimensions.content.y;

    // s1: the blockified abspos span, with its own padding and border
    // paying on all four edges -- Chromium's (8,8,80,10) content box.
    {
        const auto box = find_by_id(root, "s1");
        assert(box);
        assert(box->box_type == BoxType::BlockNode);
        assert(near(box->dimensions.content.x, ox + 8.0f));
        assert(near(box->dimensions.content.y, oy + 8.0f));
        assert(near(box->dimensions.content.width, 80.0f));
        assert(near(box->dimensions.content.height, 10.0f));
    }

    // s2: the inline-block control blockifies on the read path too, and
    // keeps the box it already had.
    {
        const auto box = find_by_id(root, "s2");
        assert(box);
        assert(near(box->dimensions.content.x, ox + 8.0f));
        assert(near(box->dimensions.content.y, oy + 68.0f));
        assert(near(box->dimensions.content.width, 80.0f));
        assert(near(box->dimensions.content.height, 10.0f));
    }

    // s3: an abspos span with only inline content -- it used to have no
    // box at all (the split found no block to lift); now it is a block at
    // its `top: 110px`, one 20px line tall, text width font-measured.
    {
        const auto box = find_by_id(root, "s3");
        assert(box);
        assert(box->box_type == BoxType::BlockNode);
        assert(near(box->dimensions.border_box().x, ox));
        assert(near(box->dimensions.border_box().y, oy + 110.0f));
        assert(box->dimensions.content.width > 0.0f);
        assert(near(box->dimensions.content.height, 20.0f));
    }

    // f1: the floated span, blockified the same way (§9.5.1) -- a block
    // box at the top of the second `.rel` (y 140), width shrink-to-fit
    // around its text, height line 20 + padding 10 + border 6 = 36.
    {
        const auto box = find_by_id(root, "f1");
        assert(box);
        assert(box->box_type == BoxType::BlockNode);
        assert(near(box->dimensions.border_box().x, 0.0f));
        assert(near(box->dimensions.border_box().y, 140.0f));
        assert(box->dimensions.content.width > 0.0f);
        assert(near(box->dimensions.border_box().height, 36.0f));
    }

    // The static control stays an inline box: blockification touches only
    // out-of-flow and floated boxes.
    {
        const auto box = find_by_id(root, "c1");
        assert(box);
        assert(box->box_type == BoxType::InlineNode);
    }
}
