#!/usr/bin/env python3
"""mknote.py OUT HEAD.md [SUMMARY::LANG::FILE[,LANG=FILE...]]...

Puts a note together: the text of HEAD.md, then one <details> for each further argument, with every
FILE in a code fence (LANG=FILE gives one file its own language). A note with a page in it is written
this way and not by the shell, which breaks on backticks.
"""
import sys
F = '`' * 3
out, head = sys.argv[1], open(sys.argv[2]).read().rstrip('\n') + '\n'
for a in sys.argv[3:]:
    summary, lang, files = a.split('::')
    head += '\n<details><summary>' + summary + '</summary>\n'
    for f in files.split(','):
        l = lang if '=' not in f else f.split('=')[0]
        f = f if '=' not in f else f.split('=')[1]
        head += '\n' + F + l + '\n' + open(f).read().rstrip('\n') + '\n' + F + '\n'
    head += '\n</details>\n'
open(out, 'w').write(head)
print(out, len(head))
