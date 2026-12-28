// Phase 1292, finding 1292: BigInt exists — the `n`-suffix literals, the
// BigInt function and prototype, arithmetic and shift and bitwise and
// comparison semantics, the conversions that accept a BigInt and the ones
// that refuse it, wrapper objects, object keys and Map/Set value equality.
// Every message and every boundary here was read off Node.js (V8).
TEST(bigint_exists) {
    using namespace litebird;

    // ------------------------------------------------------------------
    // 1. Literals, typeof, arithmetic, division and remainder signs
    // ------------------------------------------------------------------
    {
        TestPage page;
        JsInterpreter& js = page.js;
        js.eval(R"JS(
            var failures = [];
            function check(label, fn) {
                try {
                    if (fn() !== true) failures.push(label + ': returned non-true');
                } catch (e) {
                    failures.push(label + ': unexpected ' + (e && e.name ? e.name + ': ' + e.message : e));
                }
            }
            function throwsKind(Ctor, fn) {
                try { fn(); return false; } catch (e) { return e instanceof Ctor; }
            }
            function throwsMsg(fn, name, msg) {
                try { fn(); return false; } catch (e) { return e.name === name && e.message === msg; }
            }

            check('literal spellings and typeof', () =>
                typeof 1n === 'bigint' && typeof 0n === 'bigint' &&
                0x10n === 16n && 0X10n === 16n && 0b101n === 5n &&
                0B101n === 5n && 0o17n === 15n && 0O17n === 15n &&
                1_0n === 10n && 1_000_000n === 1000000n && 0n === 0n);
            check('String and template spell the digits', () =>
                String(1n) === '1' && String(-1n) === '-1' &&
                String(2n ** 64n) === '18446744073709551616' &&
                `${2n ** 64n}` === '18446744073709551616' &&
                String(1n).length === 1);
            check('arithmetic is exact', () =>
                1n + 2n === 3n && 1n - 2n === -1n && 3n * 4n === 12n &&
                2n ** 10n === 1024n && 2n ** 0n === 1n && 0n ** 0n === 1n &&
                (-7n) ** 2n === 49n);
            check('division truncates toward zero, remainder keeps the dividend', () =>
                7n / 2n === 3n && -7n / 2n === -3n && 7n / -2n === -3n &&
                -7n / -2n === 3n &&
                7n % 3n === 1n && -7n % 3n === -1n &&
                7n % -3n === 1n && -7n % -3n === -1n);
            check('division by zero and negative exponent refuse', () =>
                throwsMsg(() => 1n / 0n, 'RangeError', 'Division by zero') &&
                throwsMsg(() => 1n % 0n, 'RangeError', 'Division by zero') &&
                throwsKind(RangeError, () => 2n ** -1n));
            check('a digit shift result', () =>
                1n << 10n === 1024n && 1024n >> 10n === 1n &&
                -8n >> 1n === -4n && 1n << -2n === 0n && -1n >> -2n === -4n &&
                -1n << -2n === -1n);
            check('bitwise works on negatives', () =>
                ~0n === -1n && ~1n === -2n && (6n & 3n) === 2n &&
                (4n | 3n) === 7n && (5n ^ 3n) === 6n && (-1n & 0xffn) === 255n &&
                (-1n | 0n) === -1n && (-2n ^ 1n) === -1n && (~0n) === -1n);
            check('unsigned right shift refuses in V8 words', () =>
                throwsMsg(() => 1n >>> 0n, 'TypeError',
                          'BigInts have no unsigned right shift, use >> instead'));
            check('mixed arithmetic refuses in V8 words', () =>
                throwsMsg(() => 1n + 2, 'TypeError', 'Cannot mix BigInt and other types, use explicit conversions') &&
                throwsMsg(() => 2 - 1n, 'TypeError', 'Cannot mix BigInt and other types, use explicit conversions') &&
                throwsMsg(() => 1n * 2, 'TypeError', 'Cannot mix BigInt and other types, use explicit conversions') &&
                throwsMsg(() => 1n / 2, 'TypeError', 'Cannot mix BigInt and other types, use explicit conversions') &&
                throwsMsg(() => 1n % 2, 'TypeError', 'Cannot mix BigInt and other types, use explicit conversions') &&
                throwsMsg(() => 1n ** 2, 'TypeError', 'Cannot mix BigInt and other types, use explicit conversions') &&
                throwsMsg(() => 1n << 2, 'TypeError', 'Cannot mix BigInt and other types, use explicit conversions') &&
                throwsMsg(() => 6n & 3, 'TypeError', 'Cannot mix BigInt and other types, use explicit conversions'));
            check('a valueOf giving a BigInt is converted once, then branches', () =>
                ({ valueOf: () => 2n } ** 2n) === 4n &&
                ({ valueOf: () => 1n } + 2n) === 3n);
            check('string add comes before the mix refusal', () =>
                'a' + 1n === 'a1' && 1n + 'a' === '1a');
        )JS");
        const std::string failed = js.eval("failures.join('\\n')").to_string();
        if (!failed.empty()) std::cerr << "1292 literals/arithmetic failures:\n" << failed << "\n";
        assert(failed.empty());
    }

    // ------------------------------------------------------------------
    // 2. Comparison, equality, conversions that accept and refuse
    // ------------------------------------------------------------------
    {
        TestPage page;
        JsInterpreter& js = page.js;
        js.eval(R"JS(
            var failures = [];
            function check(label, fn) {
                try {
                    if (fn() !== true) failures.push(label + ': returned non-true');
                } catch (e) {
                    failures.push(label + ': unexpected ' + (e && e.name ? e.name + ': ' + e.message : e));
                }
            }
            function throwsKind(Ctor, fn) {
                try { fn(); return false; } catch (e) { return e instanceof Ctor; }
            }
            function throwsMsg(fn, name, msg) {
                try { fn(); return false; } catch (e) { return e.name === name && e.message === msg; }
            }

            check('strict equality is by value', () =>
                1n === 1n && !(1n === 1) && !(1n === Object(1n)) &&
                Object(1n) === Object(1n) === false &&
                Object.is(1n, 1n) && Object.is(-0n, -0n) &&
                Object.is(-0n, 0n) && -0n === 0n &&
                2n ** 53n + 1n === 2n ** 53n + 1n);
            check('loose equality across primitives', () =>
                1n == 1 && 1n == 1.0 && 1n == '1' && 1n == true &&
                0n == false && 0n == null === false && 1n == '1.0' === false);
            check('loose equality reads a valueOf BigInt', () =>
                1n == { valueOf: () => 1 } &&
                { valueOf: () => 1n } == 1 &&
                { valueOf: () => 1n } == '1');
            check('StringToBigInt decides a string comparison', () =>
                '1e0' == 1n === false && '1.0' == 1n === false &&
                ' 1 ' == 1n === true && '0x1' == 1n === true &&
                'abc' == 1n === false && 1n == 'abc' === false);
            check('relational comparison is numeric and exact', () =>
                1n < 2n && 2n <= 2n && 3n > 2n && 3n >= 3n &&
                !(2n < 1n) && 1n < 1.5 && 2n > 1.5 && !(2n < 1.5) &&
                9007199254740993n > 9007199254740992 &&
                !(9007199254740993n == 9007199254740992) &&
                '2' <= 1n === false && true > 0n && null >= 0n &&
                undefined < 1n === false && undefined > 1n === false &&
                (1n < { valueOf: () => 2 }) === true);
            check('switch compares with strict equality', () => {
                var hits = [];
                switch (1n) { case 1: hits.push('num'); break; case 1n: hits.push('big'); break; default: hits.push('def'); }
                switch (2n) { case 1: hits.push('num'); break; default: hits.push('def'); }
                return hits.join() === 'big,def';
            });
            check('Number() converts exactly, unary + refuses', () =>
                Number(1n) === 1 && Number(0n) === 0 && Number(-1n) === -1 &&
                Number(2n ** 53n + 1n) === 9007199254740992 &&
                Number(2n ** 1024n) === Infinity &&
                throwsMsg(() => +1n, 'TypeError', 'Cannot convert a BigInt value to a number') &&
                throwsMsg(() => Math.max(1n, 2), 'TypeError', 'Cannot convert a BigInt value to a number') &&
                throwsMsg(() => Math.pow(2n, 2), 'TypeError', 'Cannot convert a BigInt value to a number'));
            check('parseInt reads the digits in the given radix', () =>
                parseInt((255n).toString(16), 16) === 255 && parseInt('42') === 42);
            check('an exact value survives a round trip', () => {
                var big = 2n ** 100n;
                return big.toString() === '1267650600228229401496703205376' &&
                    big.toString(16) === '10000000000000000000000000' &&
                    big.toString(16).length === 26 &&
                    big.toString(8) === '2000000000000000000000000000000000' &&
                    (2n ** 64n).toString(2).length === 65;
            });
        )JS");
        const std::string failed = js.eval("failures.join('\\n')").to_string();
        if (!failed.empty()) std::cerr << "1292 comparison/conversion failures:\n" << failed << "\n";
        assert(failed.empty());
    }

    // ------------------------------------------------------------------
    // 3. toString, the prototype, the constructor, asIntN/asUintN
    // ------------------------------------------------------------------
    {
        TestPage page;
        JsInterpreter& js = page.js;
        js.eval(R"JS(
            var failures = [];
            function check(label, fn) {
                try {
                    if (fn() !== true) failures.push(label + ': returned non-true');
                } catch (e) {
                    failures.push(label + ': unexpected ' + (e && e.name ? e.name + ': ' + e.message : e));
                }
            }
            function throwsKind(Ctor, fn) {
                try { fn(); return false; } catch (e) { return e instanceof Ctor; }
            }
            function throwsMsg(fn, name, msg) {
                try { fn(); return false; } catch (e) { return e.name === name && e.message === msg; }
            }

            check('toString takes a radix and refuses the range', () =>
                (255n).toString() === '255' && (255n).toString(16) === 'ff' &&
                (255n).toString(2) === '11111111' && (1234567890n).toString(36) === 'kf12oi' &&
                (123n).toString('16') === '7b' &&
                throwsMsg(() => (123n).toString(1.5), 'RangeError',
                          'toString() radix argument must be between 2 and 36') &&
                throwsMsg(() => (123n).toString(null), 'RangeError',
                          'toString() radix argument must be between 2 and 36') &&
                throwsMsg(() => (123n).toString(37), 'RangeError',
                          'toString() radix argument must be between 2 and 36') &&
                throwsMsg(() => (123n).toString(NaN), 'RangeError',
                          'toString() radix argument must be between 2 and 36'));
            check('the prototype methods check their this', () =>
                throwsMsg(() => BigInt.prototype.toString.call({}), 'TypeError',
                          "BigInt.prototype.toString requires that 'this' be a BigInt") &&
                throwsKind(TypeError, () => BigInt.prototype.toString.call(1)) &&
                throwsKind(TypeError, () => BigInt.prototype.valueOf.call({})) &&
                BigInt.prototype.toLocaleString.call(Object(999n)) === '999');
            check('the own keys of the prototype and the function', () =>
                Object.getOwnPropertyNames(BigInt.prototype).join() ===
                    'constructor,toLocaleString,toString,valueOf' &&
                Object.getOwnPropertyNames(BigInt).join() ===
                    'length,name,prototype,asUintN,asIntN');
            check('the method descriptors V8 has', () => {
                var t = Object.getOwnPropertyDescriptor(BigInt.prototype, 'toString');
                var v = Object.getOwnPropertyDescriptor(BigInt.prototype, 'valueOf');
                var l = Object.getOwnPropertyDescriptor(BigInt.prototype, 'toLocaleString');
                var c = Object.getOwnPropertyDescriptor(BigInt.prototype, 'constructor');
                var p = Object.getOwnPropertyDescriptor(BigInt, 'prototype');
                return t.writable === true && t.enumerable === false && t.configurable === true &&
                    v.writable === true && v.enumerable === false && v.configurable === true &&
                    l.writable === true && l.enumerable === false && l.configurable === true &&
                    c.writable === true && c.enumerable === false && c.configurable === true &&
                    p.writable === false && p.enumerable === false && p.configurable === false;
            });
            check('the method lengths', () =>
                BigInt.length === 1 && BigInt.prototype.toString.length === 0 &&
                BigInt.prototype.valueOf.length === 0 &&
                BigInt.prototype.toLocaleString.length === 0 &&
                BigInt.asUintN.length === 2 && BigInt.asIntN.length === 2);
            check('asUintN and asIntN wrap to the bit width', () =>
                BigInt.asUintN(8, 256n) === 0n && BigInt.asUintN(8, 255n) === 255n &&
                BigInt.asUintN(4, -1n) === 15n && BigInt.asUintN(32, -1n) === 4294967295n &&
                BigInt.asIntN(4, 8n) === -8n && BigInt.asIntN(8, -1n) === -1n &&
                BigInt.asIntN(4, 7n) === 7n && BigInt.asIntN(2, 2n) === -2n &&
                BigInt.asUintN(0, 5n) === 0n && BigInt.asIntN(0, -5n) === 0n);
            check('asUintN/asIntN follow ToIndex and refuse the rest', () =>
                BigInt.asUintN(1.5, -1n) === 1n && BigInt.asUintN(undefined, -1n) === 0n &&
                BigInt.asUintN(NaN, 7n) === 0n && BigInt.asIntN(undefined, 5n) === 0n &&
                throwsMsg(() => BigInt.asUintN(-1, 1n), 'RangeError',
                          'Invalid value: not (convertible to) a safe integer') &&
                throwsMsg(() => BigInt.asUintN(2 ** 53, -1n), 'RangeError',
                          'Invalid value: not (convertible to) a safe integer') &&
                throwsMsg(() => BigInt.asUintN(2 ** 32, -1n), 'RangeError',
                          'Maximum BigInt size exceeded') &&
                throwsMsg(() => BigInt.asIntN(Infinity, 1n), 'RangeError',
                          'Invalid value: not (convertible to) a safe integer') &&
                throwsMsg(() => BigInt.asUintN(8), 'TypeError',
                          'Cannot convert undefined to a BigInt') &&
                throwsMsg(() => BigInt.asUintN(8, null), 'TypeError',
                          'Cannot convert null to a BigInt'));
            check('the constructor converts as ToBigInt says', () =>
                BigInt(true) === 1n && BigInt(false) === 0n &&
                BigInt(5) === 5n && BigInt(-5) === -5n && BigInt(-0) === 0n &&
                BigInt('12') === 12n && BigInt(' -7 ') === -7n && BigInt('  ') === 0n &&
                BigInt(2 ** 53) === 9007199254740992n &&
                BigInt({ valueOf: () => 9 }) === 9n &&
                BigInt({ toString: () => '0x1f' }) === 31n &&
                throwsMsg(() => BigInt(), 'TypeError', 'Cannot convert undefined to a BigInt') &&
                throwsMsg(() => BigInt(undefined), 'TypeError', 'Cannot convert undefined to a BigInt') &&
                throwsMsg(() => BigInt(null), 'TypeError', 'Cannot convert null to a BigInt') &&
                throwsMsg(() => BigInt(1.5), 'RangeError',
                          'The number 1.5 cannot be converted to a BigInt because it is not an integer') &&
                throwsKind(RangeError, () => BigInt(NaN)) &&
                throwsKind(RangeError, () => BigInt(Infinity)) &&
                throwsMsg(() => BigInt('abc'), 'SyntaxError', 'Cannot convert abc to a BigInt') &&
                throwsMsg(() => BigInt('1.5'), 'SyntaxError', 'Cannot convert 1.5 to a BigInt'));
            // The refusal itself; the engine's wording for every
            // non-constructor native is Phase 621's open item, so only the
            // kind is held here.
            check('new BigInt is refused', () =>
                throwsKind(TypeError, () => new BigInt(1)));
        )JS");
        const std::string failed = js.eval("failures.join('\\n')").to_string();
        if (!failed.empty()) std::cerr << "1292 prototype/constructor failures:\n" << failed << "\n";
        assert(failed.empty());
    }

    // ------------------------------------------------------------------
    // 4. Literal syntax errors, keys, Map/Set, JSON, wrappers, iteration
    // ------------------------------------------------------------------
    {
        TestPage page;
        JsInterpreter& js = page.js;
        js.eval(R"JS(
            var failures = [];
            function check(label, fn) {
                try {
                    if (fn() !== true) failures.push(label + ': returned non-true');
                } catch (e) {
                    failures.push(label + ': unexpected ' + (e && e.name ? e.name + ': ' + e.message : e));
                }
            }
            function throwsKind(Ctor, fn) {
                try { fn(); return false; } catch (e) { return e instanceof Ctor; }
            }
            function throwsMsg(fn, name, msg) {
                try { fn(); return false; } catch (e) { return e.name === name && e.message === msg; }
            }

            check('a literal that is not an integer literal is a SyntaxError', () =>
                throwsKind(SyntaxError, () => eval('1.0n')) &&
                throwsKind(SyntaxError, () => eval('1e3n')) &&
                throwsKind(SyntaxError, () => eval('1E3n')) &&
                throwsKind(SyntaxError, () => eval('08n')) &&
                throwsKind(SyntaxError, () => eval('09n')) &&
                throwsKind(SyntaxError, () => eval('018n')) &&
                throwsKind(SyntaxError, () => eval('07n')) &&
                throwsKind(SyntaxError, () => eval('1n2')) &&
                throwsKind(SyntaxError, () => eval('0n8')) &&
                throwsKind(SyntaxError, () => eval('0x1.5n')) &&
                throwsKind(SyntaxError, () => eval('0x_1n')) &&
                throwsKind(SyntaxError, () => eval('1n++')));
            check('an object key spells itself', () => {
                var o = {};
                o[1n] = 5;
                var read = o['1'] + o[1n];
                var had = 1n in o && '1' in o;
                var del = delete o[1n];
                return read === 10 && had && del && o['1'] === undefined;
            });
            check('Map and Set compare BigInt values by value', () => {
                var m = new Map();
                m.set(1n, 'a'); m.set(1, 'b'); m.set('1', 'c');
                var s = new Set([1n, 1, '1', 1n]);
                return m.size === 3 && m.get(1n) === 'a' && m.get(1) === 'b' &&
                    m.get('1') === 'c' && s.size === 3 && s.has(1n) && s.has(1) &&
                    m.delete(1n) && !m.has(1n) && m.get(1) === 'b';
            });
            check('JSON refuses unless toJSON answers first', () => {
                if (!throwsKind(TypeError, () => JSON.stringify(1n))) return false;
                if (!throwsKind(TypeError, () => JSON.stringify({ x: 1n }))) return false;
                if (!throwsKind(TypeError, () => JSON.stringify(Object(1n)))) return false;
                // A primitive cannot hold an own toJSON; the prototype can,
                // and it runs before the serialization refusal.
                BigInt.prototype.toJSON = () => 'big';
                var both = JSON.stringify(1n) === '"big"' &&
                    JSON.stringify({ x: 1n }) === '{"x":"big"}' &&
                    JSON.stringify({ x: Object(1n) }) === '{"x":"big"}';
                delete BigInt.prototype.toJSON;
                return both && throwsKind(TypeError, () => JSON.stringify(1n));
            });
            check('the wrapper behaves like a BigInt object', () =>
                typeof Object(1n) === 'object' &&
                String(Object(1n)) === '1' &&
                Object(1n).toString() === '1' &&
                Object(1n).valueOf() === 1n &&
                Object(1n).toLocaleString() === '1' &&
                (1n).toString() === '1' &&
                Object.prototype.toString.call(1n) === '[object BigInt]' &&
                Object.prototype.toString.call(Object(1n)) === '[object BigInt]' &&
                Object.getPrototypeOf(Object(1n)) === BigInt.prototype &&
                (1n).constructor === BigInt);
            check('a BigInt does not iterate', () =>
                throwsKind(TypeError, () => [...1n]) &&
                Array.from(1n).length === 0 &&
                (() => { try { for (var x of 1n) {} return false; } catch (e) { return e instanceof TypeError; } })() &&
                [...[1n]].length === 1);
            check('the ordinary array methods carry BigInt values', () =>
                [1n, 2n].join('-') === '1-2' &&
                [1n].toString() === '1' &&
                [2n, 1n, 10n].sort().join() === '1,10,2' &&
                [1n, 2n, 3n].reduce((a, b) => a + b) === 6n &&
                [1n, 2n].includes(1n) && [1n, 2n].indexOf(2n) === 1 &&
                [1n, 2n].indexOf(2) === -1 &&
                [1n].fill(9n)[0] === 9n);
            check('a refused write says what it is', () => {
                if (!throwsKind(TypeError, () => Object.defineProperty(1n, 'a', { value: 1 }))) return false;
                if (!throwsKind(TypeError, () => Object.freeze(1n))) return true;
                return false;
            });
            check('the BigInt own keys', () =>
                Object.getOwnPropertyNames(BigInt).indexOf('asIntN') !== -1 &&
                Object.getOwnPropertyDescriptor(BigInt, 'prototype').writable === false &&
                typeof BigInt.asUintN === 'function' && typeof BigInt.asIntN === 'function');
        )JS");
        const std::string failed = js.eval("failures.join('\\n')").to_string();
        if (!failed.empty()) std::cerr << "1292 syntax/keys/wrappers failures:\n" << failed << "\n";
        assert(failed.empty());
    }

    // ------------------------------------------------------------------
    // 5. Size ceiling, GC survival, and the whole surface in one loop
    // ------------------------------------------------------------------
    {
        TestPage page;
        JsInterpreter& js = page.js;
        js.eval(R"JS(
            var failures = [];
            function check(label, fn) {
                try {
                    if (fn() !== true) failures.push(label + ': returned non-true');
                } catch (e) {
                    failures.push(label + ': unexpected ' + (e && e.name ? e.name + ': ' + e.message : e));
                }
            }
            function throwsKind(Ctor, fn) {
                try { fn(); return false; } catch (e) { return e instanceof Ctor; }
            }

            check('a shift past the ceiling refuses before allocating', () =>
                throwsKind(RangeError, () => 1n << (2n ** 30n)) &&
                throwsKind(RangeError, () => 1n << (2n ** 40n)) &&
                0n << (2n ** 40n) === 0n &&
                throwsKind(RangeError, () => 2n ** (2n ** 30n)) &&
                throwsKind(RangeError, () => BigInt.asUintN(2 ** 31, -1n)) &&
                BigInt.asUintN(4096, -1n) === (1n << 4096n) - 1n &&
                BigInt.asUintN(64, -1n) === 0xffffffffffffffffn);
            check('a thousand shifts and powers keep working', () => {
                var x = 1n;
                for (var i = 0; i < 1000; i++) x = x * 3n + 1n;
                var y = 1n;
                for (var j = 0; j < 1000; j++) y = y << 1n;
                return x > 0n && y === 2n ** 1000n && (x >> 100n) * 1024n <= x + 1024n;
            });
            check('bigints survive the garbage collector', () => {
                var keep = [];
                for (var i = 0; i < 500; i++) keep.push(BigInt(i) * 1234567890123456789n);
                var sum = 0n;
                for (var j = 0; j < 500; j++) sum += keep[j];
                return sum === keep.reduce((a, b) => a + b, 0n) && keep[499] === 499n * 1234567890123456789n;
            });
            check('the decimal and hex spellings parse large values', () =>
                123456789012345678901234567890n.toString() === '123456789012345678901234567890' &&
                0xdeadbeefcafebaben > 0xdeadbeefn &&
                0b1111111111111111111111111111111111111111111111111111111111111111n === 2n ** 64n - 1n);
        )JS");
        const std::string failed = js.eval("failures.join('\\n')").to_string();
        if (!failed.empty()) std::cerr << "1292 ceiling/GC failures:\n" << failed << "\n";
        assert(failed.empty());
    }
}
