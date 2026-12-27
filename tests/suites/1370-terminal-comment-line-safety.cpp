// Page-controlled comments must not create extra terminal dump lines.
TEST(terminal_comment_line_safety) {
    using namespace litebird;
    const std::string replacement = "\xef\xbf\xbd";
    Comment comment("safe\n#document\tforged\x1b");
    std::ostringstream out;
    comment.dump(out);
    assert(out.str() == "<!-- safe\\n#document\\tforged" + replacement + " -->\n");
    assert(comment.data() == "safe\n#document\tforged\x1b");

    Comment unicode("caf\xc3\xa9");
    std::ostringstream unicode_out;
    unicode.dump(unicode_out);
    assert(unicode_out.str() == "<!-- caf\xc3\xa9 -->\n");
}
