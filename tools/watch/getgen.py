#!/usr/bin/env python3
"""The generators a note carries, out of the note:  tools/watch/getgen.py COMMENT-ID DIR
The comment's python blocks become DIR/gen_blockK.py, its html and js blocks DIR/blockK.html and DIR/blockK.js (K counts
all of them in their order), the note itself DIR/note_ID.md. The list of which comment carries which page is in the
landing session's notes; a generator stands alone, `python3 gen_blockK.py` in DIR writes NAME.html and NAME.js."""
import os, re, subprocess, sys
cid, d = sys.argv[1], sys.argv[2]; os.makedirs(d, exist_ok=True)
repo = subprocess.run(['gh', 'repo', 'view', '--json', 'nameWithOwner', '--jq', '.nameWithOwner'], capture_output=True, text=True).stdout.strip()
b = subprocess.run(['gh', 'api', 'repos/%s/issues/comments/%s' % (repo, cid), '--jq', '.body'], capture_output=True, text=True).stdout
if not b.strip(): sys.exit('getgen: no comment %s' % cid)
open('%s/note_%s.md' % (d, cid), 'w').write(b)
k = 0
for m in re.finditer(r'^```(python|html|js|javascript)[ \t]*\n(.*?)^```', b, re.S | re.M):
    f = {'python': 'gen_block%d.py', 'html': 'block%d.html'}.get(m.group(1), 'block%d.js') % k
    open(os.path.join(d, f), 'w').write(m.group(2)); k += 1
print(cid, len(b), 'characters;', k, 'block(s);', b[:44].replace('\n', ' '))
