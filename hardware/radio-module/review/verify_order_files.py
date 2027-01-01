import sys,csv,json,math,re,zipfile,glob; sys.path.insert(0,'/tmp')
import eda
from gerbonara import LayerStack
G=open('/tmp/gerbdir').read().strip()
pads=json.load(open('/opt/k9/tmp/abs.json'))
bom={r:row['LCSC Part #'] for row in csv.DictReader(open('jlc/radio-module-BOM.csv')) for r in row['Designator'].split(',')}
from gerbonara import GerberFile
pm=GerberFile.open(G+'/radio-module-F_Mask.gbr'); ob=[]
for o in pm.objects:
    (a,b),(c,d)=o.bounding_box('mm'); ob.append(((a+c)/2,(b+d)/2,c-a,d-b))
print('mask openings',len(ob)); bad=0
for r in csv.DictReader(open('jlc/radio-module-CPL.csv')):
    ref=r['Designator'];x0,y0=float(r['Mid X'][:-2]),float(r['Mid Y'][:-2]);a=math.radians(int(r['Rotation']))
    e=[(m[1],*[float(v)*.254 for v in m[0].split(',')]) for m in re.findall(r'c_partid="part_pad"[^>]*?c_origin="([^"]+)"[^>]*?number="([^"]*)"',eda.get(bom[ref]))]
    ex=(min(p[1] for p in e)+max(p[1] for p in e))/2;ey=(min(p[2] for p in e)+max(p[2] for p in e))/2;w=0
    for n,x,y in e:
        x-=ex;y=-(y-ey);X=x0+x*math.cos(a)-y*math.sin(a);Y=y0+x*math.sin(a)+y*math.cos(a)
        k=min((math.hypot(X-p[2],Y-p[3]),p[1]) for p in pads if p[0]==ref)
        g=min(math.hypot(X-o[0],Y-o[1]) for o in ob); w=max(w,k[0],g)
        if k[1]!=n: bad+=1;print('PIN MISMATCH',ref,n,k)
    print(ref,bom[ref],'rot',r['Rotation'],'pads',len(e),'max offset mm',round(w,3))
print('mismatches',bad)
for f in sorted(glob.glob(G+'/*.gbr')): print(f.split('-')[-1],[[round(v,2) for v in q] for q in GerberFile.open(f).bounding_box('mm')])
import gerbonara
from gerbonara import ExcellonFile
d=ExcellonFile.open(G+'/radio-module-PTH.drl'); import collections
print('drills',collections.Counter(round(o.aperture.diameter,2) for o in d.objects))
print(zipfile.ZipFile('jlc/radio-module-gerbers.zip').testzip(), len(zipfile.ZipFile('jlc/radio-module-gerbers.zip').namelist()))
