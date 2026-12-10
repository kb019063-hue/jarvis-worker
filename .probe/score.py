import sys
def load(fn):
    d={}
    for l in open(fn):
        l=l.rstrip('\n')
        if ' => ' in l and not l.startswith('@@'):
            q,_,a=l.partition(' => '); d[q.strip()]=a.strip()
    return d
base=sys.argv[1] if len(sys.argv)>1 else '.probe'
for tag,cf,mf,nf in [("D (1232)",base+"/D.chrome.txt",base+"/D.main.txt",base+"/D.try.txt"),
                     ("H (2196)",base+"/H.chrome.txt",base+"/H.main.txt",base+"/H.try.txt")]:
    try:
        C,M,N=load(cf),load(mf),load(nf)
    except FileNotFoundError as e:
        print("missing:", e); continue
    good=sum(1 for q in C if N.get(q)==C[q])
    mend=sum(1 for q in C if M.get(q)!=C[q] and N.get(q)==C[q])
    lost=sum(1 for q in C if M.get(q)==C[q] and N.get(q)!=C[q])
    print(f"{tag}: mine {good}, mended {mend}, LOST {lost}")
