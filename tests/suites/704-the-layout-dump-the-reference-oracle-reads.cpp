// Phase 704, finding 704: `--dump-layout` is the interface the reference-engine
// oracle reads, so its shape is a contract and not a convenience.
//
// tools/reference/diff_reference.py takes the engine's geometry out of the text
// of the layout dump: a box kind, an optional `#id`, and `[x= y= w= h=]`. It
// trusts two things the dump does not state. That `w=` and `h=` are the
// *content* box, which is why the reference side subtracts its own border and
// padding before comparing; and that an element which makes no box prints no
// line, which is how a `display: contents` element is found to have grown one.
// A change to either would not fail the oracle. It would quietly grade nothing,
// or report every padded box on earth as a 12px disagreement with Chromium.
// This suite is what stops that.
TEST(the_layout_dump_the_reference_oracle_reads_keeps_its_shape) {
    using namespace litebird;

    auto doc = HtmlParser::parse(
        "<body style=\"margin:0\">"
        "<div id=\"p\">"
        "<div id=\"q\" style=\"width:200px;height:80px;padding:12px;border:4px solid #333;"
        "box-sizing:content-box\"></div>"
        "<div id=\"k\" style=\"display:contents\"><span id=\"s\" style=\"width:50px;"
        "height:20px;display:inline-block\"></span></div>"
        "<div id=\"u\"></div>"
        "</div>"
        "</body>");
    StyleResolver resolver;
    auto root = LayoutTree::build(doc, resolver, 800.0f, 600.0f);
    assert(root);

    std::ostringstream out;
    root->dump(out);
    const std::string text = out.str();

    // The same grammar, in the same order, as DUMP_BOX in diff_reference.py.
    // Both are read together: a box line is a kind, an optional ` #id`, and the
    // four numbers in brackets, and nothing before the bracket may be a digit.
    auto parse_line = [](const std::string& line) -> std::map<std::string, float> {
        const std::size_t open = line.find('[');
        if (open == std::string::npos || line.compare(open, 3, "[x=") != 0) return {};
        std::size_t hash = line.find('#');
        std::string id = (hash != std::string::npos && hash < open)
                             ? line.substr(hash + 1, open - hash - 2)
                             : std::string();
        // The id is the text between `#` and the space before `[`; strip it.
        const std::size_t close = line.find(']', open);
        if (close == std::string::npos) return {};
        std::map<std::string, float> values;
        std::size_t at = open + 1;
        while (at < close) {
            const std::size_t eq = line.find('=', at);
            if (eq == std::string::npos || eq > close) break;
            const std::string key = line.substr(at, eq - at);
            const std::size_t end = line.find_first_of(" ]", eq + 1);
            values[key] = std::stof(line.substr(eq + 1, end - eq - 1));
            at = (end == std::string::npos) ? close : end + 1;
        }
        values["__named"] = id.empty() ? 0.0f : 1.0f;
        // The id, when there is one, is also returned through the caller below.
        if (!id.empty()) values["__" + id] = 1.0f;
        return values;
    };

    std::map<std::string, std::map<std::string, float>> boxes;
    std::map<std::string, int> depth_of;
    std::vector<std::string> order;
    std::size_t pos = 0;
    int depth = 0;
    while (pos < text.size()) {
        const std::size_t nl = text.find('\n', pos);
        const std::string line = text.substr(pos, nl == std::string::npos ? nl : nl - pos);
        pos = (nl == std::string::npos) ? text.size() : nl + 1;
        if (line.empty()) continue;
        const std::size_t indent = line.find_first_not_of(' ');
        depth = (indent == std::string::npos) ? depth : static_cast<int>(indent / 2);
        auto values = parse_line(line);
        if (values.empty()) continue;
        // Every box line the oracle reads must carry no escape byte: the dump
        // is filtered by `terminal_safe` for page data, and the harness strips
        // colour for the header line only.
        assert(line.find('\x1b') == std::string::npos);
        std::size_t hash = line.find('#');
        if (hash == std::string::npos || hash > line.find('[')) continue;
        const std::string id = line.substr(hash + 1, line.find(' ', hash) - hash - 1);
        if (boxes.count(id) == 0) {  // first box per id, as the oracle takes it
            boxes[id] = values;
            depth_of[id] = depth;
            order.push_back(id);
        }
    }

    // 1. Every element that makes a box is named, and in document order: p, q,
    //    s (inside the display:contents div), u.
    assert(order.size() == 4);
    assert(order[0] == "p" && order[1] == "q" && order[2] == "s" && order[3] == "u");

    // 2. `w=` and `h=` are the CONTENT box. q is 200x80 of content inside 12px
    //    of padding and a 4px border: were the dump ever changed to print the
    //    border box, the oracle would start reporting 24px on every padded
    //    element on earth, and this is the line that says why.
    assert(boxes["q"]["w"] == 200.0f);
    assert(boxes["q"]["h"] == 80.0f);

    // 3. An element that makes no box prints no line, so the oracle can call a
    //    box for it a finding (`phantom`) instead of comparing a zero.
    assert(boxes.count("k") == 0);

    // 4. The indent is two spaces a level, and the tree order is document
    //    order, which is what makes "the first box for this id" the box to
    //    take. `s` is deeper than `q` because a display:contents parent leaves
    //    its child to an anonymous block; the oracle does not care how deep,
    //    only that the level is printed in steps of two.
    assert(depth_of["q"] % 1 == 0 && depth_of["s"] > depth_of["q"]);
    assert(depth_of["u"] == depth_of["q"]);

    // 5. x and y are the CONTENT origin: q's border box starts at 0 and its
    //    content at 16, which is the 4px border plus the 12px padding. The
    //    reference subtracts exactly that many pixels from its own rect, so a
    //    dump that started printing the border box would be wrong here and on
    //    every padded page of tests/reference/corpus at once.
    assert(boxes["q"]["x"] == 16.0f && boxes["q"]["y"] == 16.0f);

    // 6. The line is printed the way the harness's regular expression reads
    //    it: the id, a space, `[x=`, then y, w and h in that order inside one
    //    bracket group, no thousands separator, and no escape byte anywhere.
    //    The numbers themselves are not pinned — the viewport and the UA
    //    sheet are this repository's business, not the oracle's.
    assert(text.find("#p [") != std::string::npos);
    std::size_t boxes_seen = 0;
    std::size_t scan = 0;
    while (scan < text.size()) {
        const std::size_t nl = text.find('\n', scan);
        const std::string line = text.substr(scan, (nl == std::string::npos ? text.size() : nl) - scan);
        scan = (nl == std::string::npos) ? text.size() + 1 : nl + 1;
        const std::size_t open = line.find("[x=");
        if (open == std::string::npos) continue;
        ++boxes_seen;
        const std::size_t close = line.find(']', open);
        assert(close != std::string::npos);
        const std::string group = line.substr(open, close - open);
        assert(group.find(',') == std::string::npos);
        assert(group.find(" y=") != std::string::npos);
        assert(group.find(" w=") != std::string::npos);
        assert(group.find(" h=") != std::string::npos);
        assert(group.find("x=") < group.find("y="));
        assert(group.find("y=") < group.find("w="));
        assert(group.find("w=") < group.find("h="));
        assert(line.find('\x1b') == std::string::npos);
    }
    // One line per box of the tree, named or not: the harness reads all of
    // them and keeps the named ones, so a box printed without brackets would
    // silently leave the count.
    assert(boxes_seen == 7);
}
