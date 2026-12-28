#!/usr/bin/env python3
"""Take the moved files at the new pin, verifying each blob id locally."""
import base64, hashlib, json, os, re, subprocess
NEW="9af3c02fff5c848c059e5377c911b5480f4da2b1"
d=json.load(open("/tmp/delta.json")); up=d["up"]
manifest={}
for line in open("tests/wpt/MANIFEST.txt"):
    line=line.strip()
    if line and not line.startswith("#"):
        b,p=line.split(None,1); manifest[p]=b
t=open("tests/wpt/MANIFEST.txt").read(); done=[]
for p in sorted(d["changed"]):
    r=subprocess.run(["gh","api",f"repos/web-platform-tests/wpt/contents/{p}?ref={NEW}","--jq","."],capture_output=True,text=True)
    if r.returncode: print("ERR fetch",p,r.stderr[:70]); continue
    j=json.loads(r.stdout); data=base64.b64decode(j["content"])
    blob=hashlib.sha1(b"blob %d\0"%len(data)+data).hexdigest()
    if blob!=up[p] or blob!=j["sha"]: print("ID MISMATCH",p); continue
    open(os.path.join("tests/wpt",p),"wb").write(data)
    m=re.search(r"^([0-9a-f]{40})(\s+)"+re.escape(p)+r"$",t,re.M); assert m,p
    t=t[:m.start()]+blob+m.group(2)+p+t[m.end():]
    done.append((blob,p)); print(f"  ok {blob[:12]} {len(data):8d}  {p}")
# the pin header
full=NEW
t=t.replace("# web-platform-tests/wpt at f2b7b7add021b5f40e30c65dd348135058996249:", f"# web-platform-tests/wpt at {full}:")
t=t.replace("# pin: f2b7b7add021b5f40e30c65dd348135058996249 2026-11-14", f"# pin: {full} 2026-12-28")
open("tests/wpt/MANIFEST.txt","w").write(t)
print("updated",len(done),"files; manifest entries", len(re.findall(r"^[0-9a-f]{40} ",t,re.M)))
