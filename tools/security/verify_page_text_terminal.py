#!/usr/bin/env python3
"""Check that a page's own text cannot command the terminal through a dump.

The subprocess output is captured and never printed: on a terminal that read
it, the bytes under test would be the attack, and this tool's job is to say
whether they are there, not to hand them over.

Each case is one field the human tree dump shows — document title, attribute
value, text node, comment — with an instruction in it, run through the real
CLI. `--dump-dom` must contain none of the bytes a terminal acts on: ESC
(0x1b), BEL (0x07), CR (0x0d), the other C0 controls, DEL, or the 8-bit
introductions 0x9b (CSI), 0x9d (OSC), 0x90 (DCS). A newline is the dump
writer's own and is allowed. A page's own UTF-8 text must still be there.

`--dump-dom-webplatform` is deliberately not filtered, and the last case is
why: that dump is the html5lib corpus's data format, compared byte for byte
against `tests/html5lib/tree-construction/`, whose own case for a carriage
return expects the two lines it makes. It is a file bound for a comparing
tool, not a report bound for a person, so it is left exactly as the corpus
has it; the last case pins that, so this tool cannot be made to pass by
filtering the data format.
"""
import argparse
import pathlib
import subprocess
import tempfile

# Every byte a terminal acts on.
FORBIDDEN = set(range(0x20)) - {0x0a} | {0x7f, 0x9b, 0x9d, 0x90}

# The one control sequence `--dump-dom` writes itself: its yellow heading line,
# the CLI's own and not the page's. Like the shell's frame it is checked by its
# exact bytes rather than exempted in general, so an injected SGR cannot hide
# inside one.
HEADING = {b'\x1b[1;33m--- [DOM Tree] ---\x1b[0m\n'}

FIELDS = {
    'title': '<!doctype html><html><head><title>{}</title></head><body></body></html>',
    'attribute': '<!doctype html><html><body><p title="{}"></p></body></html>',
    'text': '<!doctype html><html><body><p>{}</p></body></html>',
    'comment': '<!doctype html><html><body><!--{}--></body></html>',
}

# What a terminal would obey, and what a page might plausibly try. The
# attribute and text forms are the same page text; the introduction differs so
# that a fix to one field alone fails on another.
ATTACKS = {
    'title': 'OK&#27;]0;OWNED&#7;X',
    'attribute': 'x&#27;[2Jy',
    'text': 't&#27;]52;c;OWNED&#7;e',
    'comment': 'c&#155;1;1Hd',
}

# Text that must appear untouched beside the removed instruction: the page's
# word is not lost with its escape.
# Comment data is printed exactly as written, `1;1Hd` with no bracket: the
# 8-bit CSI the page used does not become a 7-bit `[`.
SURVIVES = {'title': 'OWNED', 'attribute': '[2Jy', 'text': 'OWNED', 'comment': '1;1Hd'}


def run(binary, path, mode):
    result = subprocess.run([str(binary), mode, str(path)],
                            capture_output=True, timeout=20)
    return result.returncode, result.stdout


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--binary', default='build/litebird')
    binary = pathlib.Path(parser.parse_args().binary).resolve()
    passed = 0
    total = 0

    def check(label, condition, detail=''):
        nonlocal passed, total
        total += 1
        passed += bool(condition)
        print(('PASS ' if condition else 'FAIL ') + label + ('' if condition else ' ' + detail))

    with tempfile.TemporaryDirectory(prefix='page-text-term-') as directory:
        directory = pathlib.Path(directory)
        for field, template in FIELDS.items():
            page = directory / (field + '.html')
            page.write_text(template.format(ATTACKS[field]), encoding='utf-8')
            for mode in ('--dump-dom',):
                status, out = run(binary, page, mode)
                check(f'{field} in {mode} runs', status == 0, f'exit {status}')
                body = out
                if mode == '--dump-dom':
                    first, _, rest = out.partition(b'\n')
                    check(f'{field} in {mode} writes only its own heading',
                          first + b'\n' in HEADING)
                    body = rest
                bad = sorted({b for b in body if b in FORBIDDEN})
                # Report the offset and the byte class, never the bytes.
                check(f'{field} in {mode} prints no control byte',
                      not bad,
                      'found: ' + ', '.join(f'0x{b:02x} at {body.index(bytes([b]))}' for b in bad))
                check(f'{field} in {mode} keeps the page\'s own text',
                      SURVIVES[field].encode() in body)

        # The opposite side: a page with nothing to hide dumps exactly the bytes
        # it always did. This is what `make wpt` and `make diff-trees` read, and
        # a filter that changed them would break both.
        plain = directory / 'plain.html'
        plain.write_text('<!doctype html><html><head><title>T</title></head>'
                         '<body><p title="v">text</p><!-- c --></body></html>', encoding='utf-8')
        for mode, wanted in (
            ('--dump-dom', b'#document (title: "T")\n'),
            ('--dump-dom-webplatform', b'|       "text"\n'),
        ):
            status, out = run(binary, plain, mode)
            check(f'an ordinary page dumps as before in {mode}',
                  status == 0 and wanted in out and b'\xef\xbf\xbd' not in out)
            if mode == '--dump-dom':
                check('an ordinary page gets only the heading it always got',
                      out.partition(b'\n')[0] + b'\n' in HEADING and
                      not [b for b in out.partition(b'\n')[2] if b in FORBIDDEN])

        # The document title is the human dump's own first line, and it carries
        # a tab and a newline of the page's own: both are written as the two
        # characters `\t`/`\n`, and the page's newline adds no line of its own.
        # A title of the same shape with no control character is the control.
        title_attack = directory / 'title_lines.html'
        title_attack.write_text('<!doctype html><html><head><title>T&#9;X&#10;Y</title></head>'
                                '<body></body></html>', encoding='utf-8')
        title_plain = directory / 'title_plain.html'
        title_plain.write_text('<!doctype html><html><head><title>TXY</title></head>'
                               '<body></body></html>', encoding='utf-8')
        status, attack_out = run(binary, title_attack, '--dump-dom')
        check('a title with a tab and a newline runs', status == 0)
        attack_body = attack_out.partition(b'\n')[2]
        check('a title with a tab and a newline prints no control byte',
              not [b for b in attack_body if b in FORBIDDEN])
        check('the title writes \\t and \\n, not the bytes',
              b'#document (title: "T\\tX\\nY")' in attack_body)
        status, plain_out = run(binary, title_plain, '--dump-dom')
        plain_body = plain_out.partition(b'\n')[2]
        attack_lines = attack_body.count(b'\n')
        plain_lines = plain_body.count(b'\n')
        check('a newline in the title adds no line of the dump',
              attack_lines == plain_lines,
              f'{attack_lines} lines against {plain_lines}')

        # A layout box's id is a field of the layout dump, and it is read a
        # line at a time like the rest.
        layout = directory / 'layout_id.html'
        layout.write_text('<!doctype html><html><body><div id="i&#9;d">x</div></body></html>',
                          encoding='utf-8')
        status, layout_out = run(binary, layout, '--dump-layout')
        check('a layout page runs', status == 0)
        layout_body = layout_out.partition(b'\n')[2]
        check('the layout dump prints no control byte',
              not [b for b in layout_body if b in FORBIDDEN])
        check('a tab in a layout id writes \\t', b'#i\\td' in layout_body)

        # The data format keeps what it always kept, and the corpus is why.
        cr = directory / 'cr.html'
        cr.write_text('<!doctype html><body>FOO&#x000D;ZOO</body>', encoding='utf-8')
        status, out = run(binary, cr, '--dump-dom-webplatform')
        check('the corpus dump keeps a CR, as the corpus expects it',
              status == 0 and b'|     "FOO\rZOO"\n' in out)
        status, out = run(binary, cr, '--dump-dom')
        check('the human dump does not keep it', status == 0 and b'\r' not in out)

    print(f'page text terminal safety: {passed}/{total} checks pass')
    return int(passed != total)


if __name__ == '__main__':
    raise SystemExit(main())
