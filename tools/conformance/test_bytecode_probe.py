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
        ('undefined', {'ast': 'ok:undefined', 'vm': 'ok:undefined'}),
        ('throw undefined', {'ast': 'err:undefined', 'vm': 'err:undefined'}),
        ('throw ""', {'ast': 'err:', 'vm': 'err:'}),
        ('throw "a\\nb"', {'ast': 'err:a b', 'vm': 'err:a b'}),
        ('throw "vm value 99"', {'ast': 'err:vm value 99', 'vm': 'err:vm value 99'}),
        ('throw "not supported by the bytecode compiler"', {
            'ast': 'err:not supported by the bytecode compiler',
            'vm': 'err:not supported by the bytecode compiler',
        }),
        ('try{throw [1]}catch([a]){{const a=3;a=4}}', {
            'ast': 'err:TypeError: Assignment to constant variable.',
            'vm': 'err:TypeError: Assignment to constant variable.',
        }),
    ]
    for source, expected in cases:
        actual = oracle.run_probe(probe, source)
        if actual != expected:
            raise AssertionError(f'{source!r}: expected {expected!r}, got {actual!r}')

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
    for code, stdout in [(0, ''), (0, 'ast value 1\n'),
                         (0, 'ast value 1\nast value 1\nvm value 1\n'),
                         (1, 'ast value 1\nvm value 1\n')]:
        fake = CompletedProcess([], code, stdout, 'probe failed')
        with patch.object(oracle.subprocess, 'run', return_value=fake):
            try:
                oracle.run_probe(probe, '1')
            except RuntimeError:
                pass
            else:
                raise AssertionError(f'invalid probe result was accepted: {code}, {stdout!r}')

    # A real refusal is marked at compilation, never guessed from a throw.
    refused = oracle.run_probe(probe, 'try{throw []}catch([a=1]){a}')
    if refused.get('ast') != 'ok:1' or not oracle.is_refusal(refused.get('vm', '')):
        raise AssertionError(f'compiler refusal not recognised: {refused!r}')
    thrown = cases[5][1]['vm']
    if oracle.is_refusal(thrown):
        raise AssertionError('a runtime throw was mistaken for a compiler refusal')

    # Both host entries complete the script checkpoint before the probe
    # converts the returned object to a string.
    checkpoint = oracle.run_probe(probe,
        'var v=1,o={toString:function(){return String(v)}};'
        'Promise.resolve().then(function(){v=2});o')
    if checkpoint != {'ast': 'ok:2', 'vm': 'ok:2'}:
        raise AssertionError(f'unexpected checkpoint results: {checkpoint!r}')

    # An uncaught object is stringified after the checkpoint on both paths.
    abrupt = oracle.run_probe(probe,
        'var o={x:1,toString:function(){return String(this.x)}};'
        'queueMicrotask(function(){o.x=7});throw o')
    if abrupt != {'ast': 'err:7', 'vm': 'err:7'}:
        raise AssertionError(f'unexpected abrupt checkpoint results: {abrupt!r}')

    # The thrown object is not otherwise reachable when the queued gc runs.
    collected = oracle.run_probe(probe,
        'queueMicrotask(function(){gc()});'
        'throw {x:123,toString:function(){return String(this.x)}}')
    if collected != {'ast': 'err:123', 'vm': 'err:123'}:
        raise AssertionError(f'thrown object did not survive gc: {collected!r}')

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

    print(f'test_bytecode_probe: {len(cases)} completion cases, {len(conversion_cases)} conversion failures, '
          f'compiler tag, checkpoint and refusal gate pass' + ('; Node checked' if check_node else ''))
    return 0


if __name__ == '__main__':
    if len(sys.argv) not in (2, 3) or (len(sys.argv) == 3 and sys.argv[2] != '--node'):
        raise SystemExit('usage: test_bytecode_probe.py PATH_TO_PROBE [--node]')
    raise SystemExit(main(sys.argv[1], check_node=len(sys.argv) == 3))
