# step 5.0/5.25V via L,Rs into C1 || (Rsn+C2), then Rd(ideal diode/body diode) into C3
def run(L,Rs,C1,Rsn,C2,Rd,C3,V=5.25,series=0,Vf=0.0):
    i=v1=v2=v3=0;dt=1e-9;m=0
    for _ in range(100000):
        isn=(v1-v2)/Rsn if C2 else 0
        idd=max(0,(v1-v3-Vf)/Rd)
        i+=dt*(V-i*(Rs+series)-v1)/L; i=i
        v1+=dt*(i-isn-idd)/C1
        if C2:v2+=dt*isn/C2
        v3+=dt*idd/C3; m=max(m,v1)
    return round(m,2)
e=1e-6
for L in(.5e-6,1e-6,2e-6):
  for Rs in(.1,.25):
    print(L,Rs,{n:run(L,Rs,*a) for n,a in {'orig 1u,1R+10u,4.7u':(.7e-6,1,6e-6,.1,3e-6),'0.1u,4.7R+10u,10u':(.1e-6,4.7,6e-6,.1,6e-6),'0.1u,2x4.7+20u?':(.1e-6,2.35,12e-6,.1,3e-6),
     'no snub 10u':(.1e-6,1,0,.1,6e-6),'1R,C3=10':(.1e-6,1,6e-6,.1,6e-6)}.items()}, 'series 0.0/4.7R', run(L,Rs,.1e-6,1,0,.1,6e-6,series=1.0))
print('--- series only')
for L in(.5e-6,1e-6,2e-6):
  for Rs in(.05,.1,.25): print(L,Rs,[run(L,Rs,.1e-6,1,0,.1,6e-6,series=s,V=5.25) for s in(.47,.68,1.0)])
