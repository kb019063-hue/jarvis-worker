// Phase 1003, finding 1003: a value of `transform`, `transition` or `animation`
// is checked against the grammar both references hold it to, and the accepted
// ones read back the way both references write them.
//
// Not graded here, because jsdom 31.0.0 and Chromium 158.0 disagree on them:
// the accepted `animation` shorthand's text and its `length` (jsdom writes one
// entry per longhand with the name first, Chromium eleven characters of fully
// spelled single-animation and counts ten longhands), `transition-property:
// all, none` (jsdom takes it, Chromium refuses), a string `animation-name`
// (jsdom writes the string, Chromium the escaped identifier), the
// `step-start` keyword (jsdom rewrites it `steps(1, start)`), `linear(0, 1)`
// (Chromium writes `linear(0 0%, 1 100%)`), and how many entries one comma
// item of `animation-delay` counts — that one is graded on its value alone.
TEST(a_transition_animation_or_transform_value_is_checked_against_its_grammar) {
    TestPage page;
    JsInterpreter& js = page.js;
    page.load("<!doctype html><html><body><div id='d'></div></body></html>");
    js.eval(R"JS(
        var d = document.getElementById('d');
        function w(prop, value) {
            d.style.cssText = '';
            d.style.setProperty(prop, value);
            return d.style.getPropertyValue(prop);
        }
        function len() { return String(d.style.length); }
    )JS");

    // `transform` is a `<transform-function>` list or `none` (CSS Transforms 1
    // §3): a function of the standard table with the right number of arguments
    // of the right kinds. Both references refuse what is not.
    {
        assert(js.eval("w('transform', '7px')").to_string() == "");
        assert(js.eval("len()").to_string() == "0");
        assert(js.eval("w('transform', 'translate()')").to_string() == "");
        assert(js.eval("w('transform', 'bogus(1px)')").to_string() == "");
        assert(js.eval("w('transform', 'translate(10px) 7px')").to_string() == "");
        assert(js.eval("w('transform', 'calc(2px)')").to_string() == "");
        assert(js.eval("w('transform', 'matrix(1, 0, 0, 1, 0)')").to_string() == "");
        assert(js.eval("w('transform', 'translate(10px 5px)')").to_string() == "");
        assert(js.eval("w('transform', 'none')").to_string() == "none");
        assert(js.eval("len()").to_string() == "1");
        assert(js.eval("w('transform', 'translate(10px, 5px)')").to_string() == "translate(10px, 5px)");
        assert(js.eval("w('transform', 'translateX(10px)')").to_string() == "translateX(10px)");
        assert(js.eval("w('transform', 'rotate(45deg)')").to_string() == "rotate(45deg)");
        assert(js.eval("w('transform', 'rotate(0.5turn)')").to_string() == "rotate(0.5turn)");
        assert(js.eval("w('transform', 'scale(2)')").to_string() == "scale(2)");
        assert(js.eval("w('transform', 'scale(2, 3)')").to_string() == "scale(2, 3)");
        assert(js.eval("w('transform', 'matrix(1, 0, 0, 1, 0, 0)')").to_string() == "matrix(1, 0, 0, 1, 0, 0)");
        assert(js.eval("w('transform', 'translate(10px, 5px) rotate(45deg)')").to_string() ==
               "translate(10px, 5px) rotate(45deg)");
        assert(js.eval("w('transform', 'translate(50%)')").to_string() == "translate(50%)");
        assert(js.eval("w('transform', 'skew(10deg, 5deg)')").to_string() == "skew(10deg, 5deg)");
        assert(js.eval("w('transform', 'perspective(500px)')").to_string() == "perspective(500px)");
        assert(js.eval("w('transform', 'rotateX(10deg)')").to_string() == "rotateX(10deg)");
        assert(js.eval("w('transform', 'translate3d(1px, 2px, 3px)')").to_string() == "translate3d(1px, 2px, 3px)");
        assert(js.eval("w('transform', 'var(--x)')").to_string() == "var(--x)");
        assert(js.eval("w('transform', 'translate(var(--x))')").to_string() == "translate(var(--x))");
    }

    // `transition` is a `<single-transition>` list (CSS Transitions 1 §2), and
    // a list is taken now: one set of longhands per item, each slot joined.
    {
        assert(js.eval("w('transition', '7px')").to_string() == "");
        assert(js.eval("len()").to_string() == "0");
        assert(js.eval("w('transition', '1s 2s 3s')").to_string() == "");
        assert(js.eval("w('transition', 'all 1s bogus')").to_string() == "");
        assert(js.eval("w('transition', 'all 1s all 2s')").to_string() == "");
        assert(js.eval("w('transition', 'all 1s')").to_string() == "1s");
        assert(js.eval("len()").to_string() == "5");
        assert(js.eval("w('transition', '1s')").to_string() == "1s");
        assert(js.eval("w('transition', '100ms')").to_string() == "100ms");
        assert(js.eval("w('transition', 'all 1s ease 0s')").to_string() == "1s");
        assert(js.eval("w('transition', 'color 1s, opacity 2s')").to_string() == "color 1s, opacity 2s");
        assert(js.eval("len()").to_string() == "5");
        assert(js.eval("w('transition', 'none 1s')").to_string() == "none 1s");
        assert(js.eval("w('transition', 'all')").to_string() == "all");
        assert(js.eval("w('transition', 'all 1s -2s')").to_string() == "1s -2s");
        assert(js.eval("w('transition', 'all 1s ease-in-out')").to_string() == "1s ease-in-out");
        assert(js.eval("w('transition', 'all 1s steps(3, end)')").to_string() == "1s steps(3)");
        assert(js.eval("w('transition', 'all 1s allow-discrete')").to_string() == "1s allow-discrete");
        assert(js.eval("w('transition', 'color')").to_string() == "color");
        assert(js.eval("w('transition', 'all 1s 2s')").to_string() == "1s 2s");
        assert(js.eval("w('transition', 'all -1s')").to_string() == "-1s");
    }

    // One token routes to its own slot: an easing keyword is the easing (and
    // `ease`, being the default, reads `all`), `normal` is the behavior, and
    // only what none of them takes is the property name.
    {
        assert(js.eval("w('transition', 'ease')").to_string() == "all");
        assert(js.eval("len()").to_string() == "5");
        assert(js.eval("d.style.cssText").to_string() == "transition: all;");
        assert(js.eval("w('transition', 'normal')").to_string() == "all");
        assert(js.eval("w('transition', 'linear')").to_string() == "linear");
        assert(js.eval("w('transition', 'ease-in')").to_string() == "ease-in");
        assert(js.eval("w('transition', 'allow-discrete')").to_string() == "allow-discrete");
        assert(js.eval("w('transition', 'steps(2)')").to_string() == "steps(2)");
        assert(js.eval("w('transition', 'ease 1s')").to_string() == "1s");
        assert(js.eval("w('transition', '1s ease')").to_string() == "1s");
        assert(js.eval("w('transition', 'color')").to_string() == "color");
        assert(js.eval("w('transition', 'bogus')").to_string() == "bogus");
        assert(js.eval("w('transition', 'auto')").to_string() == "auto");
        assert(js.eval("w('transition', 'inherit')").to_string() == "inherit");
    }

    // The five longhands of the transition family.
    {
        assert(js.eval("w('transition-property', 'all')").to_string() == "all");
        assert(js.eval("w('transition-property', 'none')").to_string() == "none");
        assert(js.eval("w('transition-property', 'color')").to_string() == "color");
        assert(js.eval("w('transition-property', 'color, opacity')").to_string() == "color, opacity");
        assert(js.eval("w('transition-property', 'bogus')").to_string() == "bogus");
        assert(js.eval("w('transition-property', '--x')").to_string() == "--x");
        assert(js.eval("w('transition-property', 'auto')").to_string() == "auto");
        assert(js.eval("w('transition-property', '7px')").to_string() == "");
        assert(js.eval("w('transition-duration', '1s')").to_string() == "1s");
        assert(js.eval("w('transition-duration', '0s')").to_string() == "0s");
        assert(js.eval("w('transition-duration', '500ms')").to_string() == "500ms");
        assert(js.eval("w('transition-duration', '2.5s')").to_string() == "2.5s");
        assert(js.eval("w('transition-duration', '1S')").to_string() == "1s");
        assert(js.eval("w('transition-duration', '-1s')").to_string() == "");
        assert(js.eval("w('transition-duration', '7px')").to_string() == "");
        assert(js.eval("w('transition-duration', '1')").to_string() == "");
        assert(js.eval("w('transition-delay', '1s')").to_string() == "1s");
        assert(js.eval("w('transition-delay', '-1s')").to_string() == "-1s");
        assert(js.eval("w('transition-delay', '0s')").to_string() == "0s");
        assert(js.eval("w('transition-delay', '7px')").to_string() == "");
        assert(js.eval("w('transition-delay', '1')").to_string() == "");
        assert(js.eval("w('transition-timing-function', 'ease')").to_string() == "ease");
        assert(js.eval("w('transition-timing-function', 'linear')").to_string() == "linear");
        assert(js.eval("w('transition-timing-function', 'steps(2)')").to_string() == "steps(2)");
        assert(js.eval("w('transition-timing-function', 'steps(2, start)')").to_string() == "steps(2, start)");
        assert(js.eval("w('transition-timing-function', 'steps(2, end)')").to_string() == "steps(2)");
        assert(js.eval("w('transition-timing-function', 'cubic-bezier(0.1, 0.2, 0.3, 0.4)')").to_string() ==
               "cubic-bezier(0.1, 0.2, 0.3, 0.4)");
        assert(js.eval("w('transition-timing-function', 'ease-in-out')").to_string() == "ease-in-out");
        assert(js.eval("w('transition-timing-function', 'frames(2)')").to_string() == "");
        assert(js.eval("w('transition-timing-function', 'cubic-bezier(0.1, 0.2, 0.3)')").to_string() == "");
        assert(js.eval("w('transition-timing-function', 'bogus')").to_string() == "");
        assert(js.eval("w('transition-timing-function', '7px')").to_string() == "");
        assert(js.eval("w('transition-timing-function', 'auto')").to_string() == "");
        assert(js.eval("w('transition-behavior', 'normal')").to_string() == "normal");
        assert(js.eval("w('transition-behavior', 'allow-discrete')").to_string() == "allow-discrete");
        assert(js.eval("w('transition-behavior', '7px')").to_string() == "");
        assert(js.eval("w('transition-behavior', 'bogus')").to_string() == "");
    }

    // `animation` is a `<single-animation>` list (CSS Animations 1 §3). Only
    // the verdicts are graded: what an accepted shorthand reads back as is one
    // the two references answer differently.
    {
        assert(js.eval("w('animation', '7px')").to_string() == "");
        assert(js.eval("len()").to_string() == "0");
        assert(js.eval("w('animation', 'spin 1s 2s 3s 4s 5s 6s 7s')").to_string() == "");
        assert(js.eval("w('animation', 'spin 1s 2s 3s 4s 5s 6s')").to_string() == "");
        assert(js.eval("w('animation', '7px spin')").to_string() == "");
        assert(js.eval("w('animation', 'spin 1s bogus')").to_string() == "");
    }

    // The animation longhands: the name, the times, the easing list, the
    // iteration count and the three keyword lists.
    {
        assert(js.eval("w('animation-name', 'none')").to_string() == "none");
        assert(js.eval("w('animation-name', 'spin')").to_string() == "spin");
        assert(js.eval("w('animation-name', 'bogus')").to_string() == "bogus");
        assert(js.eval("w('animation-name', '--x')").to_string() == "--x");
        assert(js.eval("w('animation-name', 'none, spin')").to_string() == "none, spin");
        assert(js.eval("w('animation-name', 'auto')").to_string() == "auto");
        assert(js.eval("w('animation-name', 'bogus()')").to_string() == "");
        assert(js.eval("w('animation-name', '7px')").to_string() == "");
        assert(js.eval("w('animation-duration', '1s')").to_string() == "1s");
        assert(js.eval("w('animation-duration', '0s')").to_string() == "0s");
        assert(js.eval("w('animation-duration', 'auto')").to_string() == "auto");
        assert(js.eval("d.style.cssText").to_string() == "animation-duration: auto;");
        assert(js.eval("w('animation-duration', 'auto, 1s')").to_string() == "auto, 1s");
        assert(js.eval("w('animation-duration', '1s auto')").to_string() == "");
        assert(js.eval("w('animation-duration', '7px')").to_string() == "");
        assert(js.eval("w('animation-duration', '-1s')").to_string() == "");
        assert(js.eval("w('animation-duration', '1')").to_string() == "");
        assert(js.eval("w('animation-delay', '1s')").to_string() == "1s");
        assert(js.eval("w('animation-delay', '-1s')").to_string() == "-1s");
        assert(js.eval("w('animation-delay', 'auto')").to_string() == "");
        assert(js.eval("w('animation-delay', '7px')").to_string() == "");
        assert(js.eval("w('animation-delay', '1')").to_string() == "");
        assert(js.eval("w('animation-timing-function', 'ease')").to_string() == "ease");
        assert(js.eval("w('animation-timing-function', 'steps(2, end)')").to_string() == "steps(2)");
        assert(js.eval("w('animation-timing-function', 'bogus')").to_string() == "");
        assert(js.eval("w('animation-iteration-count', 'infinite')").to_string() == "infinite");
        assert(js.eval("w('animation-iteration-count', '3')").to_string() == "3");
        assert(js.eval("w('animation-iteration-count', '2.5')").to_string() == "2.5");
        assert(js.eval("w('animation-iteration-count', '0')").to_string() == "0");
        assert(js.eval("w('animation-iteration-count', '1e3')").to_string() == "1000");
        assert(js.eval("w('animation-iteration-count', '-1')").to_string() == "");
        assert(js.eval("w('animation-iteration-count', '7px')").to_string() == "");
        assert(js.eval("w('animation-direction', 'normal')").to_string() == "normal");
        assert(js.eval("w('animation-direction', 'reverse')").to_string() == "reverse");
        assert(js.eval("w('animation-direction', 'alternate')").to_string() == "alternate");
        assert(js.eval("w('animation-direction', 'alternate-reverse')").to_string() == "alternate-reverse");
        assert(js.eval("w('animation-direction', 'bogus')").to_string() == "");
        assert(js.eval("w('animation-fill-mode', 'none')").to_string() == "none");
        assert(js.eval("w('animation-fill-mode', 'forwards')").to_string() == "forwards");
        assert(js.eval("w('animation-fill-mode', 'backwards')").to_string() == "backwards");
        assert(js.eval("w('animation-fill-mode', 'both')").to_string() == "both");
        assert(js.eval("w('animation-fill-mode', 'bogus')").to_string() == "");
        assert(js.eval("w('animation-play-state', 'running')").to_string() == "running");
        assert(js.eval("w('animation-play-state', 'paused')").to_string() == "paused");
        assert(js.eval("w('animation-play-state', 'bogus')").to_string() == "");
    }

    // A routed `-webkit-` spelling fails and reads exactly as its base name
    // does (Phase 962's promise).
    {
        assert(js.eval("w('-webkit-transform', '7px')").to_string() == "");
        assert(js.eval("len()").to_string() == "0");
        assert(js.eval("w('-webkit-transition', '7px')").to_string() == "");
        assert(js.eval("w('-webkit-animation', '7px')").to_string() == "");
        assert(js.eval("w('-webkit-transition-duration', '7px')").to_string() == "");
        assert(js.eval("w('-webkit-animation-name', '7px')").to_string() == "");
        assert(js.eval("w('-webkit-transform', 'none')").to_string() == "none");
        assert(js.eval("w('-webkit-transition', 'all 1s')").to_string() == "1s");
        assert(js.eval("len()").to_string() == "5");
    }

    // A value with a var() in it is kept whole under the shorthand's name and
    // its longhands read `''`; both references list the covered longhands for
    // it anyway (length 5) and write the shorthand in cssText.
    {
        js.eval(R"JS(
            d.style.cssText = '';
            d.style.setProperty('transition', '1s var(--x)');
        )JS");
        assert(js.eval("d.style.getPropertyValue('transition')").to_string() == "1s var(--x)");
        assert(js.eval("len()").to_string() == "5");
        assert(js.eval("d.style.getPropertyValue('transition-duration')").to_string() == "");
        assert(js.eval("d.style.cssText").to_string() == "transition: 1s var(--x);");
        js.eval("d.style.cssText = ''; d.style.setProperty('transition', 'var(--x)')");
        assert(js.eval("d.style.getPropertyValue('transition')").to_string() == "var(--x)");
        assert(js.eval("len()").to_string() == "5");
    }

    // Every write path answers the same.
    {
        js.eval(R"JS(
            function paths(prop, value) {
                var texts = [];
                for (var i = 0; i < 4; i++) {
                    var el = document.createElement('div');
                    document.body.appendChild(el);
                    if (i === 0) el.style.setProperty(prop, value);
                    else if (i === 1) el.style.cssText = prop + ': ' + value;
                    else if (i === 2) el.setAttribute('style', prop + ': ' + value);
                    else el.style[prop.replace(/-(.)/g, function (m, c) { return c.toUpperCase(); })] = value;
                    texts.push(el.style.getPropertyValue(prop) + '/' + el.style.length);
                }
                return texts.join(' ');
            }
        )JS");
        assert(js.eval("paths('transition', 'all 1s')").to_string() ==
               "1s/5 1s/5 1s/5 1s/5");
        assert(js.eval("paths('transition', 'color 1s, opacity 2s')").to_string() ==
               "color 1s, opacity 2s/5 color 1s, opacity 2s/5 color 1s, opacity 2s/5 color 1s, opacity 2s/5");
        assert(js.eval("paths('transition', 'all 1s steps(3, end)')").to_string() ==
               "1s steps(3)/5 1s steps(3)/5 1s steps(3)/5 1s steps(3)/5");
        assert(js.eval("paths('transform', 'translate(10px 5px)')").to_string() ==
               "/0 /0 /0 /0");
    }

    // A declaration the grammar accepts is kept -- the priority question a
    // review of Chromium 158 against main asks at every door, naming four
    // declarations this grammar used to drop (a bare zero angle, a math
    // time, a string keyframes name). The bare zero reads `0deg` and a bare
    // zero length `0px` in a transform; a math time folds the way both
    // references write it; a string name keeps its content (its text is the
    // REFSDIFF above, so only its priority and the empty string's refusal
    // are pinned).
    {
        js.eval(R"JS(
            function pri(prop, value) {
                d.style.cssText = '';
                d.style.setProperty(prop, value, 'important');
                return d.style.getPropertyPriority(prop) + '/' + d.style.getPropertyValue(prop);
            }
        )JS");
        assert(js.eval("pri('transform', 'rotate(0)')").to_string() == "important/rotate(0deg)");
        assert(js.eval("pri('transform', 'rotate(-0)')").to_string() == "important/rotate(0deg)");
        assert(js.eval("pri('transform', 'rotate(0.0)')").to_string() == "important/rotate(0deg)");
        assert(js.eval("pri('transform', 'skew(0)')").to_string() == "important/skew(0deg)");
        assert(js.eval("pri('transform', 'skewX(0)')").to_string() == "important/skewX(0deg)");
        assert(js.eval("pri('transform', 'rotate3d(0, 0, 1, 0)')").to_string() ==
               "important/rotate3d(0, 0, 1, 0deg)");
        assert(js.eval("pri('transform', 'rotate(0) translate(0)')").to_string() ==
               "important/rotate(0deg) translate(0px)");
        assert(js.eval("pri('transform', 'translate(0)')").to_string() == "important/translate(0px)");
        assert(js.eval("pri('transform', 'rotate(0.5)')").to_string() == "/");
        assert(js.eval("pri('transition-duration', 'calc(1s + 1s)')").to_string() ==
               "important/calc(2s)");
        assert(js.eval("pri('transition-duration', 'min(1s, 2s)')").to_string() ==
               "important/calc(1s)");
        assert(js.eval("pri('transition-duration', 'max(1s, 2s)')").to_string() ==
               "important/calc(2s)");
        assert(js.eval("pri('transition-duration', 'clamp(1s, 2s, 3s)')").to_string() ==
               "important/calc(2s)");
        assert(js.eval("pri('animation-duration', 'calc(2s + 1s)')").to_string() ==
               "important/calc(3s)");
        assert(js.eval("pri('animation-delay', 'calc(1s)')").to_string() == "important/calc(1s)");
        assert(js.eval("pri('transition-delay', 'calc(1s)')").to_string() == "important/calc(1s)");
        assert(js.eval("pri('transition', 'calc(1s + 1s) all')").to_string() == "important/calc(2s)");
        assert(js.eval("pri('transition', 'all calc(1s)')").to_string() == "important/calc(1s)");
        assert(js.eval("pri('transition-duration', 'calc(2px)')").to_string() == "/");
        assert(js.eval("pri('transition-duration', 'calc(1s + 1px)')").to_string() == "/");
        assert(js.eval("pri('animation-name', '\"a b\"').split('/')[0]").to_string() == "important");
        assert(js.eval("pri('animation-name', '\"\"')").to_string() == "/");
        assert(js.eval("pri('transition-property', '\"x\"')").to_string() == "/");

        // What the review notes named next: a perspective length is not
        // negative (while its calc() is taken on trust like every length
        // calc), an angle slot takes the math functions its dimension folds
        // (`calc(1rad)` reads `calc(57.2958deg)`), a comma only separates
        // min()/max()/clamp() arguments, and a math value must carry its
        // dimension at all.
        assert(js.eval("pri('transform', 'perspective(-1px)')").to_string() == "/");
        assert(js.eval("pri('transform', 'perspective(calc(-1px))')").to_string() ==
               "important/perspective(calc(-1px))");
        assert(js.eval("pri('transform', 'perspective(0px)')").to_string() ==
               "important/perspective(0px)");
        assert(js.eval("pri('transform', 'rotate(calc(2deg))')").to_string() ==
               "important/rotate(calc(2deg))");
        assert(js.eval("pri('transform', 'rotate(calc(2deg + 2deg))')").to_string() ==
               "important/rotate(calc(4deg))");
        assert(js.eval("pri('transform', 'rotate(calc(1rad))')").to_string() ==
               "important/rotate(calc(57.2958deg))");
        assert(js.eval("pri('transform', 'rotate(min(1deg, 2deg))')").to_string() ==
               "important/rotate(calc(1deg))");
        assert(js.eval("pri('transform', 'rotate(calc(2deg, 3deg))')").to_string() == "/");
        assert(js.eval("pri('transform', 'rotate(calc(2))')").to_string() == "/");
        assert(js.eval("pri('transition-duration', 'calc(1500ms)')").to_string() ==
               "important/calc(1.5s)");
        assert(js.eval("pri('transition-duration', 'min(500ms, 1s)')").to_string() ==
               "important/calc(0.5s)");
        assert(js.eval("pri('transition-duration', 'calc(2)')").to_string() == "/");
        assert(js.eval("pri('transition-duration', 'calc(1s, 2s)')").to_string() == "/");
        assert(js.eval("pri('transform', 'translate(calc(2px + 5%))')").to_string() ==
               "important/translate(calc(5% + 2px))");
        assert(js.eval("pri('transform', 'translate(calc(2px + 2px))')").to_string() ==
               "important/translate(calc(4px))");
        // A string name's text is the REFSDIFF above, but its escape resolves
        // to the content it spells and its priority is graded.
        assert(js.eval("pri('animation-name', '\"a\\\\31 b\"').split('/')[0]").to_string() ==
               "important");
        assert(js.eval("pri('animation-name', \"'it\\\\'s'\").split('/')[0]").to_string() ==
               "important");
    }
}
