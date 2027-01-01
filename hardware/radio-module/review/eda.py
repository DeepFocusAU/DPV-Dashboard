import json,urllib.request as u,re,math,sys
UA={"User-Agent":"Mozilla/5.0"}
import os
def get(c):
    f="/tmp/dl/ee/%s.pcb.svg"%c
    if not os.path.exists(f):
        r=json.load(u.urlopen(u.Request("https://wmsc.lcsc.com/ftps/wm/product/detail?productCode=%s"%c,headers=UA),timeout=25))["result"]
        open(f,"wb").write(u.urlopen(u.Request("https:"+r["edaSvgInfo"]["pcbSvg"],headers=UA),timeout=25).read())
    return open(f).read()
if __name__=="__main__":
    t=get("C404329"); i=t.find('</style>'); print(t[i:i+3500])
