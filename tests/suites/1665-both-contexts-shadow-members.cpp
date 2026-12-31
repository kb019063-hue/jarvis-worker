// Phase 1665, finding 1665: shadowColor/shadowBlur/shadowOffsetX/
// shadowOffsetY are shared prototype accessors on both context
// interfaces — brand-checked before conversion, colours parsed as CSS
// and serialised as #rrggbb or rgba(...), lengths filtered (negative or
// non-finite blur, non-finite offsets retain) and narrowed through
// float with saturation. A discarded HTML context's fields reset at
// discard; later setters still apply.
TEST(both_contexts_shadow_members) {
  {
    TestPage page;
    auto& js = page.js;
    js.eval(R"JS(
        var che = document.createElement('canvas'), h = che.getContext('2d');
        document.body.appendChild(che);
        var o = new OffscreenCanvas(8, 8).getContext('2d');
        function setRead(c, p, v) { c[p] = v; return String(c[p]); }
        function attempt(c, p, v) {
          try { return setRead(c, p, v); }
          catch (e) { return 'throw ' + e.name + ' :: ' + e.message + ' | ' + String(c[p]); }
        }
        function thrown(c, p, v) {
          try { c[p] = v; return 'no-throw'; }
          catch (e) { return e.name + ' :: ' + e.message; }
        }
        function all(c) {
          return [c.shadowColor, c.shadowBlur, c.shadowOffsetX, c.shadowOffsetY].join('|');
        }
    )JS");
    // Defaults on both interfaces.
    assert(js.eval("all(h)==='rgba(0, 0, 0, 0)|0|0|0'").is_truthy());
    assert(js.eval("all(o)==='rgba(0, 0, 0, 0)|0|0|0'").is_truthy());
    // Colour parse and serialisation; invalid values retain.
    for (const auto& [input, expected] : {std::pair{"'red'", "'#ff0000'"},
            {"'#00ff00'", "'#00ff00'"},
            {"'#0f08'", "'rgba(0, 255, 0, 0.533)'"},
            {"'#01020304'", "'rgba(1, 2, 3, 0.016)'"},
            {"'rgb(1, 2, 3)'", "'#010203'"},
            {"'rgba(1, 2, 3, 0.5)'", "'rgba(1, 2, 3, 0.5)'"},
            {"'rgba(1, 2, 3, 0.25)'", "'rgba(1, 2, 3, 0.25)'"},
            {"'rgba(1, 2, 3, 0.1)'", "'rgba(1, 2, 3, 0.1)'"},
            {"'rgba(1, 2, 3, 0)'", "'rgba(1, 2, 3, 0)'"},
            {"'transparent'", "'rgba(0, 0, 0, 0)'"},
            {"'hsl(120, 50%, 50%)'", "'#40bf40'"},
            {"'hsl(120 50% 50% / 0.5)'", "'rgba(64, 191, 64, 0.5)'"},
            {"'rgb(10% 20% 30%)'", "'#1a334d'"},
            {"'rgb(300, -5, 12)'", "'#ff000c'"},
            {"'currentColor'", "'#000000'"},
            {"'rebeccapurple'", "'#663399'"}}) {
        assert(js.eval(std::string("attempt(h,'shadowColor',") + input + ")===" + expected).is_truthy());
        assert(js.eval(std::string("attempt(o,'shadowColor',") + input + ")===" + expected).is_truthy());
    }
    js.eval("h.shadowColor='#663399';o.shadowColor='#663399';");
    for (const char* retained : {"'bogus'", "''", "'inherit'", "123", "null", "undefined", "true", "{}"}) {
        assert(js.eval(std::string("attempt(h,'shadowColor',") + retained + ")==='#663399'").is_truthy());
        assert(js.eval(std::string("attempt(o,'shadowColor',") + retained + ")==='#663399'").is_truthy());
    }
    assert(js.eval("attempt(h,'shadowColor',{toString:function(){return 'red';}})==='#ff0000'").is_truthy());
    // Blur: negative/non-finite retain; finite values narrow through float.
    js.eval("h.shadowBlur=5;o.shadowBlur=5;");
    for (const char* retained : {"-1", "-0.5", "NaN", "Infinity", "-Infinity", "'abc'", "undefined", "{}"}) {
        assert(js.eval(std::string("attempt(h,'shadowBlur',") + retained + ")==='5'").is_truthy());
    }
    for (const auto& [input, expected] : {std::pair{"2.5", "'2.5'"},
            {"0", "'0'"},
            {"1e308", "'3.4028234663852886e+38'"},
            {"3.5e38", "'3.4028234663852886e+38'"},
            {"1e-300", "'0'"},
            {"0.1", "'0.10000000149011612'"},
            {"16777217", "'16777216'"},
            {"'5'", "'5'"},
            {"null", "'0'"},
            {"true", "'1'"}}) {
        assert(js.eval(std::string("attempt(h,'shadowBlur',") + input + ")===" + expected).is_truthy());
        assert(js.eval(std::string("attempt(o,'shadowBlur',") + input + ")===" + expected).is_truthy());
    }
    assert(js.eval("attempt(h,'shadowBlur',{valueOf:function(){return 7;},toString:function(){return '9';}})==='7'").is_truthy());
    // Offsets: non-finite retain; finite narrow through float with saturation.
    js.eval("h.shadowOffsetX=5;h.shadowOffsetY=5;");
    for (const char* retained : {"NaN", "Infinity", "-Infinity", "'abc'", "undefined"}) {
        assert(js.eval(std::string("attempt(h,'shadowOffsetX',") + retained + ")==='5'").is_truthy());
        assert(js.eval(std::string("attempt(h,'shadowOffsetY',") + retained + ")==='5'").is_truthy());
    }
    for (const auto& [input, expected] : {std::pair{"-5", "'-5'"},
            {"2.5", "'2.5'"},
            {"1e39", "'3.4028234663852886e+38'"},
            {"-1e39", "'-3.4028234663852886e+38'"},
            {"0.1", "'0.10000000149011612'"},
            {"16777217", "'16777216'"}}) {
        assert(js.eval(std::string("attempt(h,'shadowOffsetX',") + input + ")===" + expected).is_truthy());
    }
    // Conversion throws carry the property prefix, per interface.
    assert(js.eval("thrown(h,'shadowBlur',Symbol('s'))===\"TypeError :: Failed to set the 'shadowBlur' property on 'CanvasRenderingContext2D': Cannot convert a Symbol value to a number\"").is_truthy());
    assert(js.eval("thrown(o,'shadowBlur',Symbol('s'))===\"TypeError :: Failed to set the 'shadowBlur' property on 'OffscreenCanvasRenderingContext2D': Cannot convert a Symbol value to a number\"").is_truthy());
    assert(js.eval("thrown(h,'shadowColor',Symbol('s'))===\"TypeError :: Failed to set the 'shadowColor' property on 'CanvasRenderingContext2D': Cannot convert a Symbol value to a string\"").is_truthy());
    assert(js.eval("thrown(h,'shadowOffsetX',10n)===\"TypeError :: Failed to set the 'shadowOffsetX' property on 'CanvasRenderingContext2D': Cannot convert a BigInt value to a number\"").is_truthy());
    assert(js.eval("thrown(h,'shadowBlur',{valueOf:function(){throw new RangeError('boom');}})==='RangeError :: boom'").is_truthy());
    assert(js.eval("thrown(h,'shadowColor',{toString:function(){throw new RangeError('boom');}})==='RangeError :: boom'").is_truthy());
    assert(js.eval("attempt(h,'shadowColor',10n)==='#ff0000'").is_truthy());
    // Brand checks, descriptors, no own properties.
    assert(js.eval(R"JS(
        (function() {
          var d = Object.getOwnPropertyDescriptor(CanvasRenderingContext2D.prototype, 'shadowBlur');
          var e = Object.getOwnPropertyDescriptor(OffscreenCanvasRenderingContext2D.prototype, 'shadowColor');
          function bad(fn) { try { fn(); return 'no-throw'; } catch (x) { return x.name + ' :: ' + x.message; } }
          return d.enumerable === true && d.configurable === true &&
                 typeof d.get === 'function' && typeof d.set === 'function' && !('value' in d) &&
                 e.enumerable === true && e.configurable === true &&
                 bad(function() { d.get.call({}); }) === 'TypeError :: Illegal invocation' &&
                 bad(function() { d.set.call({}, 1); }) === 'TypeError :: Illegal invocation' &&
                 bad(function() { d.set.call(o, 1); }) === 'TypeError :: Illegal invocation' &&
                 bad(function() { e.get.call(h); }) === 'TypeError :: Illegal invocation' &&
                 bad(function() { e.set.call(h, 'red'); }) === 'TypeError :: Illegal invocation';
        })()
    )JS").is_truthy());
    assert(js.eval("h.shadowBlur=3;!Object.prototype.hasOwnProperty.call(h,'shadowBlur')").is_truthy());
    assert(js.eval("o.shadowColor='red';!Object.prototype.hasOwnProperty.call(o,'shadowColor')").is_truthy());
    // Cross-realm saved accessors still apply and brand-check.
    assert(js.eval(R"JS(
        (function() {
          var f = document.createElement('iframe'); document.body.appendChild(f);
          var fh = f.contentWindow.document.createElement('canvas').getContext('2d');
          var savedSet = Object.getOwnPropertyDescriptor(
            Object.getPrototypeOf(fh), 'shadowBlur').set;
          savedSet.call(h, 11);
          var bad = 'none';
          try { savedSet.call({}, 1); } catch (e) { bad = e.name; }
          return h.shadowBlur === 11 && bad === 'TypeError';
        })()
    )JS").is_truthy());
  }
  {
    // Save/restore, reset and resize carry the native fields.
    TestPage page;
    auto& js = page.js;
    js.eval(R"JS(
        var h = document.createElement('canvas').getContext('2d');
        document.body.appendChild(h.canvas);
        var o = new OffscreenCanvas(8, 8).getContext('2d');
        function all(c) {
          return [c.shadowColor, c.shadowBlur, c.shadowOffsetX, c.shadowOffsetY].join('|');
        }
        function stack(c) {
          c.shadowColor = 'red'; c.shadowBlur = 5; c.shadowOffsetX = 3; c.shadowOffsetY = 4;
          c.save();
          c.shadowColor = 'blue'; c.shadowBlur = 9; c.shadowOffsetX = 8;
          c.restore();
          return all(c);
        }
    )JS");
    assert(js.eval("stack(h)==='#ff0000|5|3|4'").is_truthy());
    assert(js.eval("stack(o)==='#ff0000|5|3|4'").is_truthy());
    assert(js.eval("h.shadowBlur=7;h.reset();all(h)==='rgba(0, 0, 0, 0)|0|0|0'").is_truthy());
    assert(js.eval("o.shadowBlur=7;o.reset();all(o)==='rgba(0, 0, 0, 0)|0|0|0'").is_truthy());
    assert(js.eval("h.shadowColor='red';h.shadowBlur=5;h.canvas.width=24;all(h)==='rgba(0, 0, 0, 0)|0|0|0'").is_truthy());
    assert(js.eval("o.shadowColor='red';o.shadowBlur=5;o.canvas.width=24;all(o)==='rgba(0, 0, 0, 0)|0|0|0'").is_truthy());
  }
  {
    // A removed frame's HTML context resets its shadow fields at discard,
    // later setters (saved or local) still apply there, conversions still
    // throw; offscreen retains everything.
    TestPage page;
    auto& js = page.js;
    js.eval(R"JS(
        function removed(kind) {
          var f = document.createElement('iframe'); document.body.appendChild(f);
          var w = f.contentWindow;
          var create = function() {
            return (kind === 'html' ? w.document.createElement('canvas')
                                    : new w.OffscreenCanvas(32, 32)).getContext('2d');
          };
          var x = create(), y = create();
          [x, y].forEach(function(c) {
            c.shadowColor = 'red'; c.shadowBlur = 7; c.shadowOffsetX = 3; c.shadowOffsetY = 4;
          });
          var proto = Object.getPrototypeOf(x);
          var blurSet = Object.getOwnPropertyDescriptor(proto, 'shadowBlur').set;
          var colorSet = Object.getOwnPropertyDescriptor(proto, 'shadowColor').set;
          var colorGet = Object.getOwnPropertyDescriptor(proto, 'shadowColor').get;
          f.remove();
          var thrown = 'none';
          try { blurSet.call(x, Symbol('s')); } catch (e) { thrown = e.name; }
          blurSet.call(x, 9);
          var local = (kind === 'html' ? CanvasRenderingContext2D
                                       : OffscreenCanvasRenderingContext2D).prototype;
          Object.getOwnPropertyDescriptor(local, 'shadowColor').set.call(y, 'rgb(1, 2, 3)');
          var read = function(c) {
            return [colorGet.call(c), c.shadowBlur, c.shadowOffsetX, c.shadowOffsetY].join(',');
          };
          return read(x) + ';' + read(y) + ';' + thrown;
        }
    )JS");
    assert(js.eval("removed('html')==='rgba(0, 0, 0, 0),9,0,0;#010203,0,0,0;TypeError'").is_truthy());
    assert(js.eval("removed('off')==='#ff0000,9,3,4;#010203,7,3,4;TypeError'").is_truthy());
  }
}
