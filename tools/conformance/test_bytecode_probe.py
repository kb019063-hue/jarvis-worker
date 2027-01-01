#!/usr/bin/env python3
"""End-to-end checks for the bytecode oracle's completion and refusal protocol."""

import contextlib
import io
import json
import subprocess
import sys
from unittest.mock import patch
from subprocess import CompletedProcess

import verify_bytecode_agreement as oracle


def main(probe: str, check_node: bool = False) -> int:
    cases = [
        ('undefined', {'ast': 'ok:undefined:undefined', 'vm': 'ok:undefined:undefined'}),
        ('throw undefined', {'ast': 'err:undefined:undefined', 'vm': 'err:undefined:undefined'}),
        ('throw ""', {'ast': 'err:string:', 'vm': 'err:string:'}),
        ('throw "a\\nb"', {'ast': 'err:string:a\nb', 'vm': 'err:string:a\nb'}),
        ('throw "vm value 99"', {'ast': 'err:string:vm value 99', 'vm': 'err:string:vm value 99'}),
        ('throw "not supported by the bytecode compiler"', {
            'ast': 'err:string:not supported by the bytecode compiler',
            'vm': 'err:string:not supported by the bytecode compiler',
        }),
        ('try{throw [1]}catch([a]){{const a=3;a=4}}', {
            'ast': 'err:object:TypeError: Assignment to constant variable.',
            'vm': 'err:object:TypeError: Assignment to constant variable.',
        }),
    ]
    for source, expected in cases:
        actual = oracle.run_probe(probe, source)
        if actual != expected:
            raise AssertionError(f'{source!r}: expected {expected!r}, got {actual!r}')

    # The original string-only oracle collapsed every pair such as number 42
    # and string "42". Check both successful and thrown values independently
    # against Node's type and String(value), including callable and null kinds.
    typed_values = [
        ('undefined', 'undefined', 'undefined'), ('"undefined"', 'string', 'undefined'),
        ('null', 'null', 'null'), ('"null"', 'string', 'null'),
        ('true', 'boolean', 'true'), ('"true"', 'string', 'true'),
        ('42', 'number', '42'), ('"42"', 'string', '42'),
        ('42n', 'bigint', '42'), ('0n', 'bigint', '0'),
        ('9007199254740993n', 'bigint', '9007199254740993'),
        ('NaN', 'number', 'NaN'), ('"NaN"', 'string', 'NaN'),
        ('({toString:function(){return "42"}})', 'object', '42'),
        ('Symbol("token")', 'symbol', 'Symbol(token)'),
        ('"Symbol(token)"', 'string', 'Symbol(token)'),
        ('String', 'function', 'function String() { [native code] }'),
        ('new TypeError("boom")', 'object', 'TypeError: boom'),
        ('"TypeError: boom"', 'string', 'TypeError: boom'),
    ]
    for source, type_name, text in typed_values:
        for completion, prefix in [('value', ''), ('threw', 'throw ')]:
            script = prefix + source
            expected = ('ok:' if completion == 'value' else 'err:') + type_name + ':' + text
            actual = oracle.run_probe(probe, script)
            if actual != {'ast': expected, 'vm': expected}:
                raise AssertionError(f'{script!r}: expected {expected!r}, got {actual!r}')
            if check_node:
                code = ('let value,kind;try{value=(0,eval)(' + json.dumps(script) +
                        ');kind="value"}catch(e){value=e;kind="threw"}'
                        'console.log(JSON.stringify([kind,value===null?"null":typeof value,String(value)]))')
                node = subprocess.run(['node', '-e', code], capture_output=True,
                                      text=True, timeout=10, check=True)
                if json.loads(node.stdout) != [completion, type_name, text]:
                    raise AssertionError(f'{script!r}: unexpected Node result {node.stdout!r}')

    # String(-0) and String(+0) are both "0"; Node's Object.is is an
    # independent sign oracle, including on values that were thrown. Do not
    # confuse the string "-0", a boxed number, or a negative nonzero with -0.
    signed_numbers = [
        ('0', 'number', '0', False), ('-0', 'number-negative-zero', '0', True),
        ('-(-0)', 'number', '0', False), ('-1*0', 'number-negative-zero', '0', True),
        ('0*(-1)', 'number-negative-zero', '0', True),
        ('1/(-Infinity)', 'number-negative-zero', '0', True),
        ('Math.round(-0.1)', 'number-negative-zero', '0', True),
        ('-0.1', 'number', '-0.1', False), ('-Infinity', 'number', '-Infinity', False),
        ('-NaN', 'number', 'NaN', False), ('1/Infinity', 'number', '0', False),
        ('Object(-0)', 'object', '0', False), ('"-0"', 'string', '-0', False),
    ]
    for source, type_name, text, is_negative_zero in signed_numbers:
        for completion, prefix in [('value', ''), ('threw', 'throw ')]:
            script = prefix + source
            expected = ('ok:' if completion == 'value' else 'err:') + type_name + ':' + text
            actual = oracle.run_probe(probe, script)
            if actual != {'ast': expected, 'vm': expected}:
                raise AssertionError(f'{script!r}: expected {expected!r}, got {actual!r}')
            if check_node:
                code = ('let value,kind;try{value=(0,eval)(' + json.dumps(script) +
                        ');kind="value"}catch(e){value=e;kind="threw"}'
                        'console.log(JSON.stringify([kind,typeof value,String(value),Object.is(value,-0)]))')
                node = subprocess.run(['node', '-e', code], capture_output=True,
                                      text=True, timeout=10, check=True)
                js_type = 'number' if type_name == 'number-negative-zero' else type_name
                if json.loads(node.stdout) != [completion, js_type, text, is_negative_zero]:
                    raise AssertionError(f'{script!r}: unexpected Node result {node.stdout!r}')

    # These values previously collided, split Python's lines, or could send
    # terminal controls. Test both completion kinds and the literal escape.
    payloads = [
        '', 'a b', 'a\nb', 'a\rb', 'a\\nb', 'a\\rb', 'a\\x00b',
        '\x00\x01\t\v\f\x1b\x1f\x7f', 'é', '😀', '\u0085', '\u2028', '\u2029',
        'ast value spoof\nvm value spoof', 'é\\n\r\n😀',
    ]
    for value in payloads:
        literal = json.dumps(value, ensure_ascii=True)
        for kind, prefix in [('value', ''), ('threw', 'throw ')]:
            source = prefix + literal
            expected = ('ok:string:' if kind == 'value' else 'err:string:') + value
            actual = oracle.run_probe(probe, source)
            if actual != {'ast': expected, 'vm': expected}:
                raise AssertionError(f'{source!r}: expected {expected!r}, got {actual!r}')
            if check_node:
                code = ('let value;try{value=(0,eval)(' + json.dumps(source) +
                        ')}catch(e){value=e}process.stdout.write(JSON.stringify(value))')
                node = subprocess.run(['node', '-e', code], capture_output=True,
                                      text=True, timeout=10, check=True)
                if json.loads(node.stdout) != value:
                    raise AssertionError(f'{source!r}: unexpected Node output {node.stdout!r}')

    # Exercise every possible byte, including invalid UTF-8, in the parser
    # and diagnostic renderer; these need not arise from valid JS strings.
    for byte in range(256):
        value = bytes([byte]).decode('utf-8', 'surrogateescape')
        encoded = oracle.display_payload(value)
        if oracle.decode_payload(encoded) != value:
            raise AssertionError(f'byte {byte:02X} failed payload round trip')
    if oracle.described('err:string:a\nb') != r'threw string: a\nb':
        raise AssertionError('diagnostic leaked a raw newline')

    # Formatting is not script execution. A failed conversion must not crash,
    # replace a successful completion with a script throw, or recursively
    # stringify the conversion exception (which can itself be unprintable).
    conversion_cases = [
        ('({toString:function(){throw "conversion"}})', 'value', 'conversion'),
        ('throw {toString:function(){throw "conversion"}}', 'threw', 'conversion'),
        ("throw {toString:function(){throw new TypeError('conversion')}}", 'threw', 'TypeError: conversion'),
        ('throw {toString:function(){throw {toString:function(){throw "again"}}}}', 'threw', '[object Object]'),
        ('throw {toString:function(){gc();throw "after gc"}}', 'threw', 'after gc'),
    ]
    for source, kind, diagnostic in conversion_cases:
        expected = f'unprintable:{kind}:{diagnostic}'
        actual = oracle.run_probe(probe, source)
        if actual != {'ast': expected, 'vm': expected}:
            raise AssertionError(f'{source!r}: expected {expected!r}, got {actual!r}')
        if check_node:
            # Do not stringify the conversion error object: it too can throw.
            # Node's independent observation checks the original completion
            # kind and the conversion error, not the engine's diagnostic text.
            code = ('let value,kind;try{value=(0,eval)(' + json.dumps(source) +
                    ');kind="value"}catch(e){value=e;kind="threw"}'
                    'try{String(value);console.log("printable")}catch(e){'
                    'console.log(kind+"-unprintable "+'
                    '(e&&typeof e==="object"?Object.prototype.toString.call(e):String(e)))}')
            node = subprocess.run(['node', '--expose-gc', '-e', code],
                                  capture_output=True, text=True, timeout=10, check=True)
            node_detail = '[object Error]' if diagnostic.startswith('TypeError:') else diagnostic
            if node.stdout.rstrip('\n') != f'{kind}-unprintable {node_detail}':
                raise AssertionError(f'{source!r}: unexpected Node observation {node.stdout!r}')

    # Missing, duplicate, or interrupted output must never pass as agreement.
    for code, stdout in [(0, ''), (0, 'ast value number 1\n'),
                         (0, 'ast value number 1\nast value number 1\nvm value number 1\n'),
                         (1, 'ast value number 1\nvm value number 1\n'),
                         (0, 'ast value 1\nvm value number 1\n'),
                         (0, 'ast value mystery 1\nvm value number 1\n'),
                         (0, 'ast value native 1\nvm value number 1\n'),
                         (0, 'ast value number-negative-zero -0\nvm value number 0\n'),
                         (0, 'ast threw number-negative-zero 1\nvm threw number 0\n'),
                         (0, 'ast value number-negative-zero\nvm value number 0\n'),
                         (0, 'ast value number-negative-zero \nvm value number 0\n'),
                         (0, 'ast threw string\nvm threw string x\n'),
                         (0, 'ast value string \\q\nvm value string ok\n'),
                         (0, 'ast value string \\x0A\nvm value string ok\n'),
                         (0, 'ast value string broken\\\nvm value string ok\n'),
                         (0, 'ast value string a\u2028b\nvm value string ok\n'),
                         (0, 'ast value string a\rb\nvm value string ok\n')]:
        fake = CompletedProcess([], code, stdout, 'probe failed')
        with patch.object(oracle.subprocess, 'run', return_value=fake):
            try:
                oracle.run_probe(probe, '1')
            except RuntimeError:
                pass
            else:
                raise AssertionError(f'invalid probe result was accepted: {code}, {stdout!r}')

    # These former refusals are now early syntax errors on both paths. The
    # AST currently exposes a native parser diagnostic; the VM's preliminary
    # compilation exposes a compile error, so compare each explicit channel.
    for case in oracle.EARLY_ERRORS:
        message = "Identifier 'a' has already been declared (line 1)"
        actual = oracle.run_probe(probe, case.source)
        if actual != {'ast': 'err:native:' + message, 'vm': 'compile:' + message}:
            raise AssertionError(f'{case.source!r}: expected early error, got {actual!r}')
        if check_node:
            code = ('try{new Function(' + json.dumps(case.source) +
                    ');console.log("accepted")}catch(e){console.log(e.name)}')
            node = subprocess.run(['node', '-e', code], capture_output=True,
                                  text=True, timeout=10, check=True)
            if node.stdout != 'SyntaxError\n':
                raise AssertionError(f'{case.source!r}: Node did not report SyntaxError: {node.stdout!r}')

    # These `delete super` programs now execute on both AST and VM; verify
    # that both throw the expected error kind and independently match Node.
    super_delete_cases = [
        ("class A{m(){delete super.x}} new A().m()", "ReferenceError"),
        ("class A{m(){delete super[null.boom]}} new A().m()", "TypeError"),
        ("class A{static m(){delete super.x}} A.m()", "ReferenceError"),
        ("var o={m(){delete super.x}};o.m()", "ReferenceError"),
    ]
    for source, kind in super_delete_cases:
        actual = oracle.run_probe(probe, source)
        if (not actual.get('ast', '').startswith(f'err:object:{kind}:') or
                actual.get('vm') != actual.get('ast')):
            raise AssertionError(f'{source!r}: expected AST/VM {kind} agreement: {actual!r}')
        if check_node:
            code = ('try{(0,eval)(' + json.dumps(source) +
                    ');console.log("accepted")}catch(e){console.log(e.name)}')
            node = subprocess.run(['node', '-e', code], capture_output=True,
                                  text=True, timeout=10, check=True)
            if node.stdout != kind + '\n':
                raise AssertionError(f'{source!r}: Node did not report {kind}: {node.stdout!r}')

    # The expression itself runs once, but its result is not coerced into a
    # property key. Node independently checks the original source and result.
    super_witnesses = [
        ("var n=0;class A{m(){delete super[(n++,'x')]}}try{new A().m()}catch(e){e.name+':'+n}", 'ReferenceError:1'),
        ("var n=0,k={toString:function(){n+=100;throw 42}};class A{m(){delete super[(n++,k)]}}try{new A().m()}catch(e){e.name+':'+n}", 'ReferenceError:1'),
        ("var n=0;function fail(){n++;throw 'key error'}class A{m(){delete super[fail()]}}try{new A().m()}catch(e){e+':'+n}", 'key error:1'),
        ("var n=0;class A extends null{m(){delete super[(n++,'x')]}}try{Object.create(A.prototype).m()}catch(e){e.name+':'+n}", 'ReferenceError:1'),
    ]
    for source, expected in super_witnesses:
        actual = oracle.run_probe(probe, source)
        if actual.get('ast') != 'ok:string:' + expected or actual.get('vm') != actual.get('ast'):
            raise AssertionError(f'{source!r}: unexpected observation {actual!r}')
        if check_node:
            node = subprocess.run(['node', '-e', 'console.log((0,eval)(' + json.dumps(source) + '))'],
                                  capture_output=True, text=True, timeout=10, check=True)
            if node.stdout != expected + '\n':
                raise AssertionError(f'{source!r}: unexpected Node result {node.stdout!r}')

    # A real refusal is marked at compilation, never guessed from a throw.
    refused = oracle.run_probe(probe, 'var x=1;try{throw [2]}catch([x]){eval("x")}')
    if refused.get('ast') != 'ok:number:2' or not oracle.is_refusal(refused.get('vm', '')):
        raise AssertionError(f'compiler refusal not recognised: {refused!r}')
    thrown = cases[5][1]['vm']
    if oracle.is_refusal(thrown):
        raise AssertionError('a runtime throw was mistaken for a compiler refusal')

    # Both host entries complete the script checkpoint before the probe
    # converts the returned object to a string.
    checkpoint = oracle.run_probe(probe,
        'var v=1,o={toString:function(){return String(v)}};'
        'Promise.resolve().then(function(){v=2});o')
    if checkpoint != {'ast': 'ok:object:2', 'vm': 'ok:object:2'}:
        raise AssertionError(f'unexpected checkpoint results: {checkpoint!r}')

    # An uncaught object is stringified after the checkpoint on both paths.
    abrupt = oracle.run_probe(probe,
        'var o={x:1,toString:function(){return String(this.x)}};'
        'queueMicrotask(function(){o.x=7});throw o')
    if abrupt != {'ast': 'err:object:7', 'vm': 'err:object:7'}:
        raise AssertionError(f'unexpected abrupt checkpoint results: {abrupt!r}')

    # The thrown object is not otherwise reachable when the queued gc runs.
    collected = oracle.run_probe(probe,
        'queueMicrotask(function(){gc()});'
        'throw {x:123,toString:function(){return String(this.x)}}')
    if collected != {'ast': 'err:object:123', 'vm': 'err:object:123'}:
        raise AssertionError(f'thrown object did not survive gc: {collected!r}')

    # The old space-normalizing protocol made these different completions
    # identical. Check the actual agreement gate with encoded probe output.
    old_agrees, old_refuses = oracle.AGREES, oracle.REFUSES
    try:
        oracle.AGREES = [oracle.Case('test case', 'newline must differ from space')]
        oracle.REFUSES = []
        fake = CompletedProcess([], 0, r'ast value string a\nb' + '\nvm value string a b\n', '')
        out = io.StringIO()
        with patch.object(oracle.subprocess, 'run', return_value=fake), contextlib.redirect_stdout(out):
            status = oracle.main(['test_bytecode_probe.py', probe])
        if status != 1 or '0/1 agree' not in out.getvalue():
            raise AssertionError(f'different newline and space values agreed: {out.getvalue()}')
    finally:
        oracle.AGREES, oracle.REFUSES = old_agrees, old_refuses

    # Equal-looking text of different types must fail, including throws.
    for completion, ast_type, vm_type, value in [
        ('value', 'number', 'string', '42'),
        ('value', 'bigint', 'number', '42'),
        ('value', 'bigint', 'string', '42'),
        ('value', 'null', 'string', 'null'),
        ('threw', 'object', 'string', 'TypeError: boom'),
        ('value', 'number-negative-zero', 'number', '0'),
        ('value', 'number', 'number-negative-zero', '0'),
        ('threw', 'number-negative-zero', 'number', '0'),
        ('threw', 'number', 'number-negative-zero', '0'),
    ]:
        old_agrees, old_refuses = oracle.AGREES, oracle.REFUSES
        try:
            oracle.AGREES = [oracle.Case('test case', 'types differ')]
            oracle.REFUSES = []
            fake = CompletedProcess([], 0,
                f'ast {completion} {ast_type} {value}\nvm {completion} {vm_type} {value}\n', '')
            out = io.StringIO()
            with patch.object(oracle.subprocess, 'run', return_value=fake), contextlib.redirect_stdout(out):
                status = oracle.main(['test_bytecode_probe.py', probe])
            if status != 1 or '0/1 agree' not in out.getvalue():
                raise AssertionError(f'different completion types agreed: {out.getvalue()}')
        finally:
            oracle.AGREES, oracle.REFUSES = old_agrees, old_refuses

    # Identical conversion failures on both sides must fail the agreement
    # gate, and an AST conversion failure must not be counted as a refusal.
    old_agrees, old_refuses = oracle.AGREES, oracle.REFUSES
    try:
        oracle.AGREES = [oracle.Case(conversion_cases[0][0], 'unprintable result')]
        oracle.REFUSES = [oracle.Case(
            'try{throw []}catch([a=1]){({toString:function(){throw "bad"}})}',
            'unprintable AST result')]
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            status = oracle.main(['test_bytecode_probe.py', probe])
        if (status != 1 or '0/1 agree' not in out.getvalue() or
                '0/1 still refused, 0 no longer refused, 1 inconclusive' not in out.getvalue()):
            raise AssertionError(f'unprintable completions passed a gate: {out.getvalue()}')
    finally:
        oracle.AGREES, oracle.REFUSES = old_agrees, old_refuses

    # Check the *whole* refusal loop with a real user throw containing the
    # compiler's words. It must fail the gate, rather than count that as refused.
    old_agrees, old_refuses = oracle.AGREES, oracle.REFUSES
    try:
        oracle.AGREES = []
        oracle.REFUSES = [oracle.Case('throw "not supported by the bytecode compiler"', 'runtime throw')]
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            status = oracle.main(['test_bytecode_probe.py', probe])
        if status != 1 or '0/1 still refused' not in out.getvalue():
            raise AssertionError(f'runtime throw passed the refusal gate: {out.getvalue()}')
    finally:
        oracle.AGREES, oracle.REFUSES = old_agrees, old_refuses

    print(f'test_bytecode_probe: {len(cases)} completion cases, {len(typed_values) * 2} typed completions, '
          f'{len(signed_numbers) * 2} numeric-sign completions, '
          f'{len(payloads) * 2} lossless payloads, {len(conversion_cases)} conversion failures, '
          f'compiler tag, checkpoint and refusal gate pass' +
          ('; Node checked' if check_node else ''))
    return 0


if __name__ == '__main__':
    if len(sys.argv) not in (2, 3) or (len(sys.argv) == 3 and sys.argv[2] != '--node'):
        raise SystemExit('usage: test_bytecode_probe.py PATH_TO_PROBE [--node]')
    raise SystemExit(main(sys.argv[1], check_node=len(sys.argv) == 3))
