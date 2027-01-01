import math
C=4.7e-9;R=10+.3
def I(L,esr,f,V=4.8):
    w=2*math.pi*f;z=complex(R+esr,w*L-1/(w*C));return 4/math.pi*V/abs(z),z
for dl in(-.05,0,.05):
  L=345e-6*(1+dl);f0=1/(2*math.pi*math.sqrt(L*C))
  for esr in(1.5,4):
    i,z=I(L,esr,125e3);i0,_=I(L,esr,f0); P=i*i/2*(R+esr)
    print(f"dL {dl:+.0%} esr {esr} f0 {f0/1e3:.1f}k  Ipk {i:.2f} supply on {P/4.8:.3f} A burst avg {P/9.6:.3f}  Vant {i*2*math.pi*125e3*L:.0f} V | retuned Ipk {i0:.2f} burst avg {i0*i0/2*(R+esr)/9.6:.3f}  P_R2 on {i0*i0/2*10:.2f} W")
