import sys,json,math; sys.path.insert(0,'/tmp')
import eda,re
fp=json.load(open('/opt/k9/tmp/fp.json'));seen={};out={}
for ref,d in sorted(fp.items()):
    if d['lcsc'] in seen: out[ref]=seen[d['lcsc']];continue
    try: q=eda.get(d['lcsc'])
    except Exception as e: print(ref,d['lcsc'],'ERR',e);continue
    e={}
    s=q if isinstance(q,str) else json.dumps(q)
    pads=q if not isinstance(q,str) else [(m[1],*[float(v)*.254 for v in m[0].split(',')]) for m in re.findall(r'c_partid="part_pad"[^>]*?c_origin="([^"]+)"[^>]*?number="([^"]*)"',q)]
    for n,x,y in pads: e.setdefault(str(n),[]).append((x,y))
    k={}
    for n,x,y in d['pads']: k.setdefault(n,[]).append((x,y))
    com=[n for n in k if n in e and len(k[n])==len(e[n])==1]
    if len(com)<2: print(ref,d['lcsc'],'few common',list(k),list(e));continue
    cx=sum(e[n][0][0] for n in com)/len(com);cy=sum(e[n][0][1] for n in com)/len(com)
    kx=sum(k[n][0][0] for n in com)/len(com);ky=sum(k[n][0][1] for n in com)/len(com)
    best=[]
    for r in(0,90,180,270):
        a=math.radians(r);m=0
        for n in com:
            x,y=e[n][0][0]-cx,e[n][0][1]-cy; X=x*math.cos(a)+y*math.sin(a);Y=-x*math.sin(a)+y*math.cos(a)  # CCW, y down
            m=max(m,math.hypot(X-(k[n][0][0]-kx),Y-(k[n][0][1]-ky)))
        best.append((round(m,3),r))
    best.sort();seen[d['lcsc']]=out[ref]=best[0][1]
    print(ref,d['lcsc'],d['val'],'offset',best[0][1],'max pad err',best[0][0],'next',best[1][0],'missing',set(k)-set(e),set(e)-set(k))
json.dump(out,open('/tmp/off.json','w'))
