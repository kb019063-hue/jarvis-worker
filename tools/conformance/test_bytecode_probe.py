#!/usr/bin/env python3
"""End-to-end checks for the bytecode oracle's completion and refusal protocol."""

import contextlib
import io
import sys
from unittest.mock import patch
from subprocess import CompletedProcess

import verify_bytecode_agreement as oracle


def main(probe: str) -> int:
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

    print(f'test_bytecode_probe: {len(cases)} completion cases, compiler tag, checkpoint and refusal gate pass')
    return 0


if __name__ == '__main__':
    if len(sys.argv) != 2:
        raise SystemExit('usage: test_bytecode_probe.py PATH_TO_PROBE')
    raise SystemExit(main(sys.argv[1]))
