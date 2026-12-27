// Phase 1450, finding 1450: BigInt exact double/two's-complement conversion,
// ToBigInt / [[Construct]] semantics, exact BigInt literal property names,
// and context-aware brace/parenthesis division-vs-RegExp lexing.
//
// All expectations cross-checked against Node v22.22.3 and ECMA-262.
TEST(bigint_exactness_and_division_context) {
    using namespace litebird;
    TestPage page;
    JsInterpreter& js = page.js;

    const std::string script = R"JS(
        (function () {
            const failures = [];
            const eq = (what, got, want) => {
                if (got !== want) {
                    failures.push(what + ': got ' + String(got) + ' want ' + String(want));
                }
            };
            const throwsKind = (what, Ctor, fn) => {
                try {
                    fn();
                    failures.push(what + ': expected ' + Ctor.name + ', returned normally');
                } catch (e) {
                    if (!(e instanceof Ctor)) {
                        failures.push(what + ': expected ' + Ctor.name + ', got ' + (e && e.name) + ': ' + e);
                    }
                }
            };

            // 1. Word-aligned bigint_from_exact_double (shift % 32 == 0) & comparisons
            eq('MAX_SAFE_INTEGER', BigInt(Number.MAX_SAFE_INTEGER), 9007199254740991n);
            eq('-MAX_SAFE_INTEGER', BigInt(-Number.MAX_SAFE_INTEGER), -9007199254740991n);
            eq('MAX_SAFE_INTEGER + 1', BigInt(Number.MAX_SAFE_INTEGER + 1), 9007199254740992n);
            eq('-MAX_SAFE_INTEGER - 1', BigInt(-Number.MAX_SAFE_INTEGER - 1), -9007199254740992n);
            eq('MAX_SAFE_INTEGER + 3', BigInt(Number.MAX_SAFE_INTEGER + 3), 9007199254740994n);
            eq('2 ** 85 (shift 32)', BigInt(2 ** 85), 38685626227668133590597632n);
            eq('-(2 ** 85)', BigInt(-(2 ** 85)), -38685626227668133590597632n);
            eq('2 ** 85 + 2 ** 33', BigInt(2 ** 85 + 2 ** 33), 38685626227668142180532224n);
            eq('loose == MAX_SAFE_INTEGER', 9007199254740991n == Number.MAX_SAFE_INTEGER, true);
            eq('strict === MAX_SAFE_INTEGER', 9007199254740991n === Number.MAX_SAFE_INTEGER, false);
            eq('> MAX_SAFE_INTEGER', (9007199254740991n + 1n) > Number.MAX_SAFE_INTEGER, true);
            eq('< MAX_SAFE_INTEGER', (9007199254740991n - 1n) < Number.MAX_SAFE_INTEGER, true);

            // 2. Two's-complement bitwise carry into word n (from_twos)
            eq('0xffffffffn ^ -1n', 0xffffffffn ^ -1n, -0x100000000n);
            eq('(-0xffffffffn - 1n) ^ 0n', (-0xffffffffn - 1n) ^ 0n, -0x100000000n);
            eq('(-0xffffffffn - 1n) & -1n', (-0xffffffffn - 1n) & -1n, -0x100000000n);
            eq('(2n**64n - 1n) ^ -1n', (2n ** 64n - 1n) ^ -1n, -(2n ** 64n));
            eq('-(2n**64n) ^ 0n', (-(2n ** 64n)) ^ 0n, -(2n ** 64n));
            eq('(2n**96n - 1n) ^ -1n', (2n ** 96n - 1n) ^ -1n, -(2n ** 96n));
            eq('-(2n**96n) & -1n', (-(2n ** 96n)) & -1n, -(2n ** 96n));
            eq('0n ^ -(2n**32n)', 0n ^ -(2n ** 32n), -(2n ** 32n));
            eq('-(2n**64n) | 1n', (-(2n ** 64n)) | 1n, -(2n ** 64n) + 1n);

            // 3. BigInt [[Construct]] and ToBigInt in asIntN / asUintN
            const constructed = Reflect.construct(function () {}, [], BigInt);
            eq('Reflect.construct target BigInt', typeof constructed, 'object');
            eq('Reflect.construct proto', Object.getPrototypeOf(constructed), BigInt.prototype);

            let sideEffect = false;
            throwsKind('new BigInt before ToPrimitive', TypeError, () => {
                new BigInt({ valueOf() { sideEffect = true; return 1; } });
            });
            eq('new BigInt did not call valueOf', sideEffect, false);

            class BigIntSub extends BigInt {}
            throwsKind('class extends BigInt super()', TypeError, () => new BigIntSub());

            for (const bad of [
                0, 1, -1, 1.5, NaN, Infinity,
                Object(0), undefined, null, Symbol('s'),
                { [Symbol.toPrimitive]() { return 0; } },
                { valueOf() { return 0; } },
                { toString() { return 0; } },
            ]) {
                throwsKind('asIntN rejects non-ToBigInt', TypeError, () => BigInt.asIntN(8, bad));
                throwsKind('asUintN rejects non-ToBigInt', TypeError, () => BigInt.asUintN(8, bad));
            }
            throwsKind('asIntN unparseable string', SyntaxError, () => BigInt.asIntN(8, '1n'));
            throwsKind('asUintN unparseable string', SyntaxError, () => BigInt.asUintN(8, '0b2'));
            throwsKind('asIntN bits before bigint', RangeError, () => BigInt.asIntN(-1, 1));
            eq('asIntN string', BigInt.asIntN(8, '255'), -1n);
            eq('asUintN bool', BigInt.asUintN(8, true), 1n);
            eq('asIntN object string', BigInt.asIntN(8, { valueOf() { return '0x80'; } }), -128n);

            // 4. BigInt LiteralPropertyName exact decimal spelling
            const bigObj = {
                999999999999999999n: 'dec',
                0x10n: 'hex',
                0b101n: 'bin',
                0o17n: 'oct',
                1_000n: 'sep',
                0n: 'zero',
                123456789012345678901234567890n() { return 'method'; },
                get 0x20n() { return 'getter'; },
            };
            eq('big key 999999999999999999', bigObj['999999999999999999'], 'dec');
            eq('no rounded key 1000000000000000000', bigObj['1000000000000000000'], undefined);
            eq('hex key', bigObj['16'], 'hex');
            eq('bin key', bigObj['5'], 'bin');
            eq('oct key', bigObj['15'], 'oct');
            eq('sep key', bigObj['1000'], 'sep');
            eq('zero key', bigObj['0'], 'zero');
            eq('huge method key', bigObj['123456789012345678901234567890'](), 'method');
            eq('hex getter key', bigObj['32'], 'getter');

            const { 999999999999999999n: dA, 0x10n: dB } = bigObj;
            eq('binding dstr', dA + ':' + dB, 'dec:hex');
            let aA, aB;
            ({ 999999999999999999n: aA, 0b101n: aB } = bigObj);
            eq('assign dstr', aA + ':' + aB, 'dec:bin');

            class BigKeys {
                999999999999999999n() { return 'cm'; }
                static 0x10n = 42;
                1_000n = 7;
            }
            const bk = new BigKeys();
            eq('class method big key', bk['999999999999999999'](), 'cm');
            eq('class static field big key', BigKeys['16'], 42);
            eq('class instance field big key', bk['1000'], 7);

            // 5. Lexer brace/parenthesis context: division vs RegExp
            eq('obj div', ({ valueOf() { return 4; } }) / 2, 2);
            const objDiv = { valueOf() { return 6; } } / 2;
            eq('assign obj div', objDiv, 3);
            eq('obj method div is NaN', Number.isNaN({ m() {} } / 2), true);
            eq('obj getter div is NaN', Number.isNaN({ get x() { return 1; } } / 2), true);
            eq('nested obj div', ({ a: { valueOf() { return 10; } } / 2 }).a, 5);
            eq('ternary then obj div', (true ? { valueOf() { return 8; } } / 2 : 0), 4);
            eq('ternary else obj div', (false ? 0 : { valueOf() { return 12; } } / 2), 6);
            eq('template expr obj div', `${ { valueOf() { return 14; } } / 2 }`, '7');

            const fnExprDiv = function (a = { x: 1 } / 2) {} / 2;
            eq('fn expr div', Number.isNaN(fnExprDiv), true);
            const afnExprDiv = async function () {} / 2;
            eq('async fn expr div', Number.isNaN(afnExprDiv), true);
            const gfnExprDiv = function* () {} / 2;
            eq('gen fn expr div', Number.isNaN(gfnExprDiv), true);
            const clsExprDiv = class extends function () {} {
                m() {}
                static {}
                x = { valueOf() { return 8; } } / 2;
            } / 2;
            eq('class expr div', Number.isNaN(clsExprDiv), true);

            class FieldDiv {
                x = { valueOf() { return 18; } }
                / 2;
                static {}
            }
            eq('class field newline div', new FieldDiv().x, 9);

            eq('if paren regex', eval('if (true) /a/.test("a")'), true);
            eq('if block regex', eval('if (false) {} /a/.test("a")'), true);
            eq('else regex', eval('if (false) {} else /a/.test("a")'), true);
            eq('while block regex', eval('while (false) {} /a/.test("a")'), true);
            eq('do-while regex', eval('do {} while (false) /a/.test("a")'), true);
            eq('for paren regex', eval('for (let i = 0; i < 1; i++) /a/.test("a")'), true);
            eq('for-of paren regex', eval('for (let x of [1]) /a/.test("a")'), true);
            eq('with paren regex', eval('with ({}) /a/.test("a")'), true);
            eq('labeled block regex', eval('lbl: { let z = 1; } /a/.test("a")'), true);
            eq('switch case block regex', eval('switch (1) { case 1: { let z = 1; } /a/.test("a") }'), true);
            eq('switch case obj div', (() => { switch (1) { case { valueOf() { return 2; } } / 2: return 'ok'; } })(), 'ok');
            eq('fn decl regex', eval('function f() {} /a/.test("a")'), true);
            eq('async fn decl regex', eval('async function f() {} /a/.test("a")'), true);
            eq('class decl static regex', eval('class C { static {} } /a/.test("a")'), true);
            eq('ASI block regex', eval('let x = 1\n{ 2 }\n/a/.test("a")'), true);
            eq('arrow block ASI regex', eval('const f = () => {}\n/a/.test("a")'), true);

            const kwObj = { return: 6, if: 8 };
            eq('member return div', kwObj.return / 2, 3);
            eq('member if div', kwObj.if / 2, 4);
            eq('sloppy yield div', eval('var yield = 6; yield / 2'), 3);
            eq('generator yield regex', eval('function* g() { yield /a/.test("a"); } g().next().value'), true);
            eq('class *m yield regex', eval('class G { static *m() { yield /a/.test("a"); } } G.m().next().value'), true);

            throwsKind('block {} / 2 stays SyntaxError', SyntaxError, () => eval('{ a: 1 } / 2'));
            throwsKind('arrow {} / 2 stays SyntaxError', SyntaxError, () => eval('const f = () => {} / 2'));

            if (failures.length) return failures.join('\n');
            return '';
        })();
    )JS";

    const std::string out = js.eval(script).to_string();
    if (!out.empty()) {
        std::cerr << "1450 failures:\n" << out << "\n";
    }
    assert(out.empty());
}
