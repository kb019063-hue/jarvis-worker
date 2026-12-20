// CSSOM excludes ::part() and ::slotted() from getComputedStyle.
TEST(shadow_pseudo_computed_style_is_empty) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    page.load(R"HTML(<!doctype html><style>
      #x { color:rgb(9,9,9); --foo:bar }
      #x::before { content:"hi"; color:rgb(1,1,1) }
    </style><p id=x>hello</p>)HTML");
    page.js.eval(R"JS(
        var x = document.getElementById('x'), failures = [];
        function eq(label, a, b) { if (a !== b) failures.push(label + ': ' + a + ' != ' + b); }
        function empty(label, s) {
            eq(label + ' color', s.color, '');
            eq(label + ' content', s.content, '');
            eq(label + ' display', s.display, '');
            eq(label + ' custom', s.getPropertyValue('--foo'), '');
            eq(label + ' length', s.length, 0);
            eq(label + ' item', s.item(0), '');
            eq(label + ' text', s.cssText, '');
            eq(label + ' priority', s.getPropertyPriority('color'), '');
        }
        var forms = ['::part(x)', '::PART(x)', '::part()', '::part(foo bar)',
            '::part(x) ', '::part(x)::before', '::slotted(p)', '::SLOTTED(*)',
            '::slotted()', '::slotted(div span)', '::slotted(.a)'];
        for (var i = 0; i < forms.length; i++) empty(forms[i], getComputedStyle(x, forms[i]));
        var held = getComputedStyle(x, '::part(x)');
        x.style.color = 'red'; x.style.setProperty('--foo', 'new');
        empty('mutated', held);
        x.remove(); empty('removed', held);
        document.body.appendChild(x); empty('reconnected', held);
        var error = '';
        try { held.setProperty('color', 'red'); } catch (e) { error = e.name; }
        eq('read only', error, 'NoModificationAllowedError');
        eq('element unaffected', getComputedStyle(x).color, 'rgb(255, 0, 0)');
        eq('before unaffected', getComputedStyle(x, '::before').color, 'rgb(1, 1, 1)');
    )JS");
    const auto failures = page.js.eval("failures.join('; ')").to_string();
    if (!failures.empty()) std::fprintf(stderr, "FAILURES: %s\n", failures.c_str());
    assert(failures.empty());
}
