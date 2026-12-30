# ================= COURIER JACKET =================
# The hoodie's cut without its hood, so that what fits under the hoodie fits under it.
mats.update(cj_main=fabric("CourierShell",(.62,.105,.008),.62,"weave",4.,.25,.04,.45),cj_dark=fabric("CourierPanel",(.016,.017,.020),.66,"weave",4.,.35,.03,.45),cj_rib=fabric("CourierRib",(.012,.012,.014),.86,"knit",6.,.3,.04,1.),
 cj_tape=glow("CourierTape",(.72,.76,.80),.35),cj_zip=fabric("CourierZip",(.010,.010,.011),.42,"twill",6.,.3,0.),cb_body=fabric("CourierPack",(.019,.020,.024),.58,"weave",3.,.35,.02,.55),cb_lid=fabric("CourierLid",(.60,.100,.008),.55,"weave",3.,.25,.02,.45),
 cb_strap=fabric("CourierStrap",(.013,.013,.015),.72,"twill",5.,.3,.03),cb_glow=glow("CourierLight",(1.,.30,.02),3.))
bsdf(mats["cj_tape"]).inputs["Roughness"].default_value=.3
g=Garment("CourierJacket"); fC=Fit("courier",hoodT,hoodA_)
P0,F0=remesh([trunk_blob(fC.T(),.86,(.088,.084))]+arm_blobs(fC.A(),.755),.0102,6)
P0=push(P0,F0,folds_arm(P0,.0045,.49)+folds_trunk(P0,.0030,33.)); jS,jA=CS(P0,F0,"trunk"),CS(P0,F0,"arm",.055)
P1,F1=cut(P0,F0,lambda P:.925-P[:,2]); P1,F1=cut(P1,F1,lambda P:P[:,2]-1.488); P1,F1=cut(P1,F1,arm_cut(.728)); g.cloth(P1,F1,fC,W_top,"cj_main",None,.0040)
FLAT=dict(o0=-.003,o1=.0026,b=.0008,r=.0006)
p=GP(one(W_top),True)
p.panel(jS,[(0,.966),(181,.966),(181,.919),(0,.919)],"cj_rib",o0=-.005,o1=.0062,b=.0018,r=.0005,step=.0095)            # hem
p.panel(jA,[(-181,.690),(181,.690),(181,.731),(-181,.731)],"cj_rib",o0=-.004,o1=.0050,b=.0014,r=.0005,step=.0085)       # cuffs
p.panel(jA,[(-181,.505),(181,.505),(181,.680),(-181,.680)],"cj_dark",o0=-.004,o1=.0060,b=.0016,r=.0005,step=.0085)      # forearms
p.panel(jA,[(-181,.330),(181,.330),(181,.362),(-181,.362)],"cj_tape",step=.0085,**FLAT)                                # tape on the upper arm
p.panel(jA,[(-181,.468),(181,.468),(181,.494),(-181,.494)],"cj_tape",step=.0085,**FLAT)                                # and above the elbow panel
p.panel(jS,[(4,1.150),(181,1.150),(181,1.116),(4,1.116)],"cj_tape",step=.0095,**FLAT)                                   # tape round the chest
p.panel(jS,[(4,1.100),(181,1.100),(181,.972),(4,.972)],"cj_dark",o0=-.004,o1=.0056,b=.0016,r=.002,step=.0095)           # dark below it
p.panel(jS,[(24,1.080),(30,1.084),(46,.990),(39,.985)],"cj_main",o0=.001,o1=.0082,b=.0012,r=.002,step=.009)           # hand pockets
g.part(p,fC)
p=GP(one(W_top)); p.panel(jS,[(-3.4,1.484),(3.4,1.484),(3.4,.925),(-3.4,.925)],"cj_dark",o0=-.003,o1=.0074,b=.0014,r=.001,step=.011); p.panel(jS,[(-.9,1.482),(.9,1.482),(.9,.930),(-.9,.930)],"cj_tape",o0=.004,o1=.0086,b=.0006,r=.0004,step=.010)
q=jS.at(0,1.440,.007); p.cyl(q+V((0,0,.004)),q+V((0,-.002,-.024)),.0042,"steel",12,.0008)
p.panel(jS,[(14,1.330),(38,1.330),(38,1.316),(26,1.306),(14,1.316)],"cj_dark",o0=-.002,o1=.0056,b=.0016,r=.002,step=.009)  # chest pocket flap
for i in range(2): p.panel(jS,strip([(-34+9*i,1.350),(-26+9*i,1.324),(-34+9*i,1.298)],3.4),"cj_tape",o0=-.002,o1=.0030,b=.0006,r=.0004,step=.008)    # the company's mark: two chevrons
g.part(p,fC)
CB=Loft([(1.440,0,.014,.116,.112,.108),(1.470,0,.015,.106,.102,.100),(1.500,0,.016,.099,.096,.097),(1.548,0,.018,.101,.099,.101)],2.1,.10)
p=GP(one(W_top),True); p.panel(CB,[(1.5,1.468),(181,1.472),(181,1.540),(60,1.540),(12,1.534),(1.5,1.522)],"cj_dark",o0=-.0035,o1=.0035,b=.0018,r=.004,step=.011); p.panel(CB,[(1.5,1.5215),(12,1.5335),(60,1.5395),(181,1.5395),(181,1.5455),(60,1.5455),(11,1.5395),(1.5,1.5275)],"cj_main",o0=-.0038,o1=.0044,b=.0010,r=.0005,step=.009); g.part(p,fC)
add("Courier jacket",("top","outer"),g,("chest","waist","shoulders","upperarms","forearms"),2.4,True,collar=True)
# ================= COURIER BACKPACK =================
class Over:
    """drawing plane over the shoulder: (x in metres, angle in degrees from the front over the top to the back)"""
    R=.17; C=(.010,1.310)
    def __init__(s,P,F): s.P,s.F,s.N=P,F,vnorm(P,F); s.b=BVHTree.FromPolygons([tuple(p) for p in P],F)
    def uv(s,p): return (p[0],radians(p[1])*s.R)
    def at(s,u,v,off,disp=None):
        a=v/s.R; d=V((0,-cos(a),sin(a))); c=V((u,s.C[0],s.C[1])); h,n,i,_=s.b.ray_cast(c+d*.5,-d)
        if h is None: h,n,i,_=s.b.find_nearest(c+d*.13)
        f=s.F[i]; w=[1/((V(s.P[j])-h).length+1e-5) for j in f]; m=sum((V(s.N[j])*k for j,k in zip(f,w)),V((0,0,0))).normalized(); return h+m*off
g=Garment("CourierBackpack"); jO=Over(P0,F0)
bk=P0[(np.abs(P0[:,0])<.12)&(P0[:,2]>1.08)&(P0[:,2]<1.42)]; YB=float(bk[:,1].max())+.004
# straps: padded over the shoulders, webbing round the ribs back to the pack
p=GP(one(W_top),True)
p.panel(jO,[(.078,-14),(.120,-14),(.128,40),(.122,95),(.112,150),(.066,150),(.070,95),(.080,40)],"cb_strap",o0=.0005,o1=.0125,b=.0036,r=.008,step=.012)
p.panel(jO,[(.092,-8),(.106,-8),(.113,40),(.106,84),(.092,84),(.098,40)],"cj_tape",o0=.0095,o1=.0142,b=.0007,r=.003,step=.010)
p.panel(jS,strip([(38,1.292),(50,1.215),(72,1.165),(100,1.135),(135,1.120)],9.),"cb_strap",o0=.0005,o1=.0060,b=.0012,r=.001,step=.010)
p.panel(jS,[(33,1.310),(44,1.310),(44,1.286),(33,1.286)],"steel",o0=.004,o1=.0150,b=.0014,r=.002,step=.009)
g.part(p,fC)
p=GP(one(W_top)); p.panel(jS,strip([(-33,1.262),(-15,1.256),(0,1.254),(15,1.256),(33,1.262)],8.),"cb_strap",o0=.0045,o1=.0085,b=.0010,r=.001,step=.010); p.panel(jS,[(-6,1.266),(6,1.266),(6,1.242),(-6,1.242)],"cb_lid",o0=.004,o1=.0135,b=.0016,r=.003,step=.009); g.part(p,fC)      # chest strap and buckle
# the pack itself: rides on the upper spine, whole
D_=.205; yc=YB+D_/2; hw=.172
BX=Loft([(1.020,0,yc,hw*.94,D_*.47,D_*.45),(1.050,0,yc,hw,D_*.5,D_*.5),(1.250,0,yc+.004,hw*1.01,D_*.5,D_*.53),(1.420,0,yc,hw,D_*.5,D_*.5),(1.440,0,yc,hw*.985,D_*.49,D_*.49)],5.5,.155)
LD=Loft([(1.405,0,yc,hw*1.045,D_*.535,D_*.555),(1.470,0,yc,hw*1.045,D_*.535,D_*.55),(1.496,0,yc,hw*.99,D_*.49,D_*.50),(1.508,0,yc,hw*.90,D_*.42,D_*.43)],5.5,.155)
p=GP(lambda q:{"Spine2":1.}); p.full(BX,1.020,1.440,"cb_body",nz=12,nt=64,e=.010); p.full(LD,1.405,1.508,"cb_lid",nz=7,nt=64,e=.008)
p.panel(LD,[(-181,1.421),(181,1.421),(181,1.411),(-181,1.411)],"cb_strap",o0=-.001,o1=.0022,b=.0006,r=.0004,step=.010)
p.panel(BX,[(-181,1.118),(181,1.118),(181,1.088),(-181,1.088)],"cj_tape",o0=-.002,o1=.0022,b=.0007,r=.0004,step=.010)
bx=lambda x:180-degrees(atan2(x,D_*.5))                      # angle on the back face for a place x metres to the side
p.panel(BX,[(bx(.118),1.372),(bx(-.118),1.372),(bx(-.118),1.142),(bx(.118),1.142)],"cb_body",o0=-.002,o1=.0085,b=.0030,r=.010,step=.013)       # front pocket
p.panel(BX,[(bx(.108),1.356),(bx(-.108),1.356),(bx(-.108),1.349),(bx(.108),1.349)],"cj_zip",o0=.006,o1=.0108,b=.0006,r=.0004,step=.010)
for i in range(2):
    x0=-.052+.052*i; L_=[(x0,1.318),(x0+.046,1.252),(x0,1.186),(x0-.026,1.186),(x0+.020,1.252),(x0-.026,1.318)]; p.panel(BX,[(bx(x),z) for x,z in L_],"cj_tape" if i==0 else "cb_glow",o0=.006,o1=.0112,b=.0008,r=.0006,step=.009)
for sg in(1,-1):
    a=lambda y:sg*degrees(atan2(hw,-y)); p.panel(BX,[(a(-.055),1.235),(a(.060),1.235),(a(.060),1.060),(a(-.055),1.060)],"cb_strap",o0=-.002,o1=.0120,b=.0030,r=.008,step=.012); p.panel(BX,[(a(-.055),1.240),(a(.060),1.240),(a(.060),1.228),(a(-.055),1.228)],"cb_lid",o0=.004,o1=.0140,b=.0010,r=.001,step=.010)      # side pockets
    p.panel(LD,[(a(-.018),1.500),(a(.018),1.500),(a(.018),1.408),(a(-.018),1.408)],"cb_strap",o0=-.002,o1=.0040,b=.0010,r=.001,step=.010)
p.tube([V((-.040,YB+.030,1.500)),V((-.034,YB+.026,1.530)),V((0,YB+.025,1.540)),V((.034,YB+.026,1.530)),V((.040,YB+.030,1.500))],.0062,"cb_strap",10,5)      # handle
# on a broader back the pack sits further out, but keeps its shape
P=np.array([tuple(v) for v in p.v]); DB=fC.D(P0); im=(np.abs(P0[:,0])<.12)&(P0[:,2]>1.08)&(P0[:,2]<1.42)&(P0[:,1]>.05); K_={}
for k_ in "BCF":
    q=P0+sum((d for k,d in DB.items() if k[1]==k_),np.zeros_like(P0)); K_[("torso",k_)]=np.tile((0.,float(np.percentile(q[im,1],97)-np.percentile(P0[im,1],97)),0.),(len(P),1))
print("@@ pack",YB,{k:round(float(v[0][1]),4) for k,v in K_.items()})
g.raw(P,p.f,p.m,p.UV,{"Spine2":np.ones(len(P))},K_)
add("Courier backpack",(),g,(),3.,False)
