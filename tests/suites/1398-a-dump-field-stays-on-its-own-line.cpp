// Page-controlled fields must not create extra terminal dump lines.
//
// Phase 1370 gave comment and processing-instruction data `terminal_safe_line`
// and left the other fields of the human dumps on `terminal_safe`, which keeps
// a tab and a newline as itself: a page's own control byte in the document
// title, or in a layout box's id or text, then wrote a line break into a
// report a person reads. The same rule is applied to those fields here. The
// DOM attribute line is #1393's and the CSS and paint lines are #1396's.
TEST(a_dump_field_stays_on_its_own_line) {
    using namespace litebird;

    // The document title: `--dump-dom`'s own first line.
    Document doc;
    doc.set_title("OK\nEvil\tX");
    std::ostringstream title;
    doc.dump(title);
    assert(title.str() == "#document (title: \"OK\\nEvil\\tX\")\n");
    assert(doc.title() == "OK\nEvil\tX");

    // The two text branches of a layout box: the layout dump. Both a box's own
    // text and its first wrapped line go through the same rule.
    auto text_box = LayoutBox::create_text(nullptr, "one\ntwo\tthree", nullptr);
    std::ostringstream text_dump;
    text_box->dump(text_dump);
    assert(text_dump.str().find("text=\"one\\ntwo\\tthree\"\n") != std::string::npos);
    assert(text_dump.str().find("one\n") == std::string::npos);

    auto line_box = LayoutBox::create_block(nullptr, nullptr);
    line_box->lines.push_back("first\nsecond");
    std::ostringstream line_dump;
    line_box->dump(line_dump);
    assert(line_dump.str().find("lines=1 text=\"first\\nsecond\"\n") != std::string::npos);
    assert(line_dump.str().find("first\n") == std::string::npos);

    // An id: the label a layout box carries.
    auto span = std::make_shared<Element>("span");
    span->set_attribute("id", "x\ty");
    auto labelled = LayoutBox::create_inline(span, nullptr);
    std::ostringstream labelled_dump;
    labelled->dump(labelled_dump);
    assert(labelled_dump.str().find("#x\\ty [") != std::string::npos);
    assert(labelled_dump.str().find("#x\ty") == std::string::npos);
    assert(span->get_attribute("id") == "x\ty");

    // What must not change: the page's own data is still there, byte for byte.
    // The dump's escape is a representation, not a change to the tree.
    assert(text_box->text == "one\ntwo\tthree");
    assert(line_box->lines[0] == "first\nsecond");
}
