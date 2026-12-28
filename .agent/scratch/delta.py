#!/usr/bin/env python3
"""Which vendored files differ from upstream at a given commit? (read-only)"""
import json, os, subprocess, sys
NEW=sys.argv[1] if len(sys.argv)>1 else "4ad746aa5690"
manifest={}
for line in open("tests/wpt/MANIFEST.txt"):
    line=line.strip()
    if line and not line.startswith("#"):
        b,p=line.split(None,1); manifest[p]=b
dirs=sorted({os.path.dirname(p) or "." for p in manifest})
up={}; errs=0
for d in dirs:
    ref=f"{NEW}:{d}" if d!="." else NEW
    r=subprocess.run(["gh","api",f"repos/web-platform-tests/wpt/git/trees/{ref}","--jq","."],capture_output=True,text=True)
    if r.returncode: errs+=1; print("ERR",d,r.stderr[:70]); continue
    for e in json.loads(r.stdout).get("tree",[]):
        if e["type"]=="blob": up[(f"{d}/"+e["path"]) if d!="." else e["path"]]=e["sha"]
changed=[p for p,b in manifest.items() if p in up and up[p]!=b]
notfound=[p for p in manifest if p not in up]
import collections
print(f"manifest {len(manifest)} files | dirs {len(dirs)} | api errors {errs}")
print(f"MOVED at {NEW[:7]}: {len(changed)}")
print("by area:", dict(collections.Counter("/".join(p.split('/')[:2]) for p in changed)))
print(f"NOT FOUND upstream: {len(notfound)}")
for p in notfound[:12]: print("   ?",p)
json.dump({"changed":changed,"notfound":notfound,"up":up}, open("/tmp/delta.json","w"))
