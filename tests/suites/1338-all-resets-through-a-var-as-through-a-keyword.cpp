// Phase 1338: `all` covers its properties through a `var()` as through a
// keyword. CSS Cascade 5 §2 makes `all` a shorthand that resets every
// property but `direction`, `unicode-bidi` and the custom properties, and a
// declaration whose value carries a `var()` is parsed, not refused (CSS
// Variables 1 §3) -- so `all: var(--kw)` erases what it covers where it was
// written, in source order, and the value each property takes is answered at
// the read, after the whole cascade -- an inline `--kw` written after the
// sheet's `all` among them -- is in place. What the read answers is CSS
// Variables 1 §3.1's law, per property: a substituted CSS-wide keyword
// answers as that keyword; a substituted value the property's grammar takes,
// the property has (`--w: 9px` gives margin-top 9px); one it refuses, and a
// var() that cannot be substituted at all -- a name no declaration gives,
// the guaranteed-invalid value `--x: initial` restores, a cycle -- is
// invalid at computed-value time, which is `unset`: inherited properties
// take the parent's, the rest their initial value. A literal `all` that is
// not a CSS-wide keyword (`all: 9px`, `all: red`) is no declaration, and
// nothing it covers moves.
//
// Measured, not guessed: every line below is Chromium 158.0.0's answer
// (`tools/watch/chrome.sh`, 22 December 2026), where jsdom 31.0.0's cssstyle
// agrees with it; before this phase the engine answered "the declaration
// never happened" for every var()-carrying `all`, dropping the whole
// shorthand wherever a var() stood in its value.
TEST(all_resets_through_a_var_as_through_a_keyword) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><body><script></script></body></html>");

    const std::string probe = R"JS(
        (function () {
            var out = [];
            function line(name, value) { out.push(name + '=' + value); }
            function read(id) {
                var cs = getComputedStyle(document.getElementById(id));
                return 'mt=' + cs.marginTop + ' color=' + cs.color + ' display=' + cs.display;
            }
            document.body.parentElement.style.color = 'rgb(10, 20, 30)';

            // The keyword family, unchanged: the sheet's declarations lose to
            // the inline `all`, and what it covers takes the keyword's answer.
            var style = document.createElement('style');
            style.textContent =
                '#a { margin-top: 5px; color: #123456; display: flex; }' +
                '#b { margin-top: 5px; color: #123456; display: flex; }' +
                '#c { margin-top: 5px; color: #123456; display: flex; }' +
                '#d { margin-top: 5px; color: #123456; display: flex; }' +
                '#e { margin-top: 5px; color: #123456; display: flex; all: var(--kw); }' +
                '#f { margin-top: 5px; color: #123456; display: flex; all: var(--kw); }' +
                '#g { margin-top: 5px; color: #123456; display: flex; all: var(--none, initial); }' +
                '#h { margin-top: 5px; color: #123456; display: flex; all: VAR(--KW); }' +
                '#i { margin-top: 5px; color: #123456; display: flex; all: var(--kw); }' +
                '#j { margin-top: 5px; color: #123456; display: flex; all: var(--kw); }' +
                '#k { margin-top: 5px; color: #123456; display: flex; all: var(--kw); }' +
                '#l { margin-top: 5px; color: #123456; display: flex; all: 9px; }' +
                '#m { margin-top: 5px; color: #123456; display: flex; all: red; }' +
                '#n { margin-top: 5px; color: #123456; display: flex; all: var(--kw); }' +
                '.src { --kw: initial; }';
            document.head.appendChild(style);
            function div(id, inline, cls) {
                var el = document.createElement('div');
                el.id = id;
                if (cls) el.className = cls;
                el.setAttribute('style', inline || '');
                document.body.appendChild(el);
                return el;
            }
            div('a', 'all: initial');
            div('b', 'all: unset');
            div('c', 'all: inherit');
            div('d', 'all: revert');
            // The guaranteed-invalid value: `--kw: initial` makes the custom
            // property guaranteed-invalid, so the `all` is invalid at
            // computed-value time -- `unset`, per property, answered at the
            // read where the inline `--kw` is in place.
            div('e', '--kw: initial');
            // Same, with the custom property declared in a sheet rule.
            div('n', '', 'src');
            // The fallback answers where the name is not declared anywhere.
            div('g', '');
            // Case does not matter to the function or to the custom name.
            div('h', '--KW: initial');
            // `inherit` and `unset` on a custom property read the parent's;
            // with none, the name is the guaranteed-invalid value again.
            div('i', '--kw: inherit');
            div('j', '--kw: unset');
            // An empty custom property is a value all the same, and the
            // declaration holding its empty substitution is invalid at
            // computed-value time: `unset`.
            div('k', '--kw: ;');
            // A substituted value is applied per property: where the
            // property's grammar takes it, the property has it; where it
            // refuses, the property is invalid at computed-value time.
            div('f', '--kw: 9px');
            // `--kw: red`: the colour takes it, the rest unset.
            var el = div('y', '--kw: red');
            el.className = 'per-longhand';
            style.textContent += ' .per-longhand { margin-top: 5px; color: #123456; display: flex; all: var(--kw); }';
            // A literal `all` that is not a CSS-wide keyword is no
            // declaration: nothing it covers moves.
            div('l', '');
            div('m', '');

            line('initial', read('a'));
            line('unset', read('b'));
            line('inherit', read('c'));
            line('revert', read('d'));
            line('var-initial', read('e'));
            line('var-sheet-initial', read('n'));
            line('var-fallback', read('g'));
            line('var-uppercase', read('h'));
            line('var-custom-inherit', read('i'));
            line('var-custom-unset', read('j'));
            line('var-custom-empty', read('k'));
            line('var-length', read('f'));
            line('var-colour', read('y'));
            line('literal-length', read('l'));
            line('literal-colour', read('m'));
            return out.join('\n');
        })()
)JS";

    const std::string want =
        "initial=mt=0px color=rgb(0, 0, 0) display=inline\n"
        "unset=mt=0px color=rgb(10, 20, 30) display=inline\n"
        "inherit=mt=8px color=rgb(10, 20, 30) display=block\n"
        "revert=mt=0px color=rgb(10, 20, 30) display=block\n"
        "var-initial=mt=0px color=rgb(10, 20, 30) display=inline\n"
        "var-sheet-initial=mt=0px color=rgb(10, 20, 30) display=inline\n"
        "var-fallback=mt=0px color=rgb(0, 0, 0) display=inline\n"
        "var-uppercase=mt=0px color=rgb(10, 20, 30) display=inline\n"
        "var-custom-inherit=mt=0px color=rgb(10, 20, 30) display=inline\n"
        "var-custom-unset=mt=0px color=rgb(10, 20, 30) display=inline\n"
        "var-custom-empty=mt=0px color=rgb(10, 20, 30) display=inline\n"
        "var-length=mt=9px color=rgb(10, 20, 30) display=inline\n"
        "var-colour=mt=0px color=rgb(255, 0, 0) display=inline\n"
        "literal-length=mt=5px color=rgb(18, 52, 86) display=flex\n"
        "literal-colour=mt=5px color=rgb(18, 52, 86) display=flex";

    const std::string got = page.js.eval(probe).to_string();
    if (got != want) {
        for (std::size_t i = 0; i < std::max(got.size(), want.size()); ++i) {
            if (i >= got.size() || i >= want.size() || got[i] != want[i]) {
                std::cerr << "at offset " << i << " want ... " << want.substr(i, 60) << "\n"
                          << "              got ...  "
                          << (i < got.size() ? got.substr(i, 60) : std::string("<end>")) << "\n";
                break;
            }
        }
    }
    assert(got == want);
}
