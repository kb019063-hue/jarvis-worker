#!/usr/bin/env python3
"""Take every vendored file that differs upstream at the pin's commit."""
import base64, hashlib, json, os, re, subprocess
NEW="4ad746aa5690"
manifest={}
for line in open("tests/wpt/MANIFEST.txt"):
    line=line.strip()
    if line and not line.startswith("#"):
        b,p=line.split(None,1); manifest[p]=b
dirs=sorted({os.path.dirname(p) or "." for p in manifest})
up={}
for d in dirs:
    ref=f"{NEW}:{d}" if d!="." else NEW
    r=subprocess.run(["gh","api",f"repos/web-platform-tests/wpt/git/trees/{ref}","--jq","."],capture_output=True,text=True)
    if r.returncode: print("ERR tree",d,r.stderr[:60]); continue
    for e in json.loads(r.stdout).get("tree",[]):
        if e["type"]=="blob": up[(f"{d}/"+e["path"]) if d!="." else e["path"]]=e["sha"]
changed=[p for p,b in manifest.items() if p in up and up[p]!=b]
notfound=[p for p in manifest if p not in up]
print(f"manifest {len(manifest)} files | dirs {len(dirs)} | moved: {len(changed)} | not found upstream: {len(notfound)}")
t=open("tests/wpt/MANIFEST.txt").read(); done=[]
for p in sorted(changed):
    r=subprocess.run(["gh","api",f"repos/web-platform-tests/wpt/contents/{p}?ref={NEW}","--jq","."],capture_output=True,text=True)
    if r.returncode: print("ERR fetch",p,r.stderr[:60]); continue
    d=json.loads(r.stdout); data=base64.b64decode(d["content"])
    blob=hashlib.sha1(b"blob %d\0"%len(data)+data).hexdigest()
    if blob!=up[p] or blob!=d["sha"]:
        print("ID MISMATCH",p); continue
    open(os.path.join("tests/wpt",p),"wb").write(data)
    m=re.search(r"^([0-9a-f]{40})(\s+)"+re.escape(p)+r"$",t,re.M); assert m,p
    t=t[:m.start()]+blob+m.group(2)+p+t[m.end():]
    done.append((blob,p)); print(f"  ok {blob[:12]} {len(data):8d}  {p}")
open("tests/wpt/MANIFEST.txt","w").write(t)
assert len(re.findall(r"^[0-9a-f]{40} ",t,re.M))==len(manifest)
print("updated",len(done))
for p in notfound[:10]: print("  MISSING upstream:",p)
