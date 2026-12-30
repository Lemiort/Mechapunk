
# ================= DIVA: stage outfit =================
_x,_y=_U/NT*2,_Vv/NT*2; _dm=np.zeros_like(_x)
for ox_,oy_,fl in((.5,.5,1),(0.,0.,-1)):
    X_=((_x+ox_)%1)-.5; Y_=((_y+oy_)%1)-.5; r_=np.hypot(X_,Y_); t_=np.arctan2(X_,Y_); soft=lambda v,w:.5+.5*np.tanh(v/w)
    for m_ in(soft(.075+.028*np.cos(5*t_)-r_,.008),soft(.016-np.abs(r_-(.185+.050*np.cos(6*t_+fl*9*r_))),.005),soft(.013-np.abs(r_-(.285+.055*np.cos(3*t_-fl*6*r_))),.005),soft(.030-np.hypot(np.abs(X_)-.17,Y_-.17*fl),.006)): _dm=np.maximum(_dm,m_)
_dmi=image("Cloth_Damask",np.repeat((.40+.34*_dm)[...,None],3,-1),True)
mats.update(d_cream=fabric("DivaBrocade",(.56,.43,.31),.50,"weave",5.,.42,.10,.25),d_blue=fabric("DivaBlue",(.026,.038,.165),.45,"weave",5.,.25,.10,.2),d_rose=fabric("DivaRose",(.70,.30,.17),.30,"leather",1.2,.25,0.,.08,1.),d_line=fabric("DivaLining",(.060,.030,.024),.6,"weave",5.,.2,.02),
 d_feather=fabric("DivaFeather",(.58,.55,.62),.62,"twill",9.,.25,.20,.5),d_gem=fabric("DivaGem",(.80,.18,.14),.10,"leather",1.,.2,0.,.02))
for n_ in mats["d_cream"].node_tree.nodes:
    if n_.type=="TEX_IMAGE" and n_.image==_mott: n_.image=_dmi
rf=lambda f,z:float(f.T()[row(ZR,z)][NT_//2])
def loops(P,F):
    """open edges of a cloth sheet as ordered loops of points"""
    E={(a,b) for f in F for a,b in zip(f,f[1:]+f[:1])}; nx={a:b for a,b in E if (b,a) not in E}; out=[]
    while nx:
        a,b=nx.popitem(); l=[a]
        while b!=a and b in nx: l.append(b); b=nx.pop(b)
        out.append(P[l])
    return [l for l in out if len(l)>12]
def piping(p,l,r_,mat,it=10,flat=.7,step=2):
    q=np.array(l)
    for _ in range(it): q=.5*q+.25*(np.roll(q,1,0)+np.roll(q,-1,0))
    q=q[::step]; q=np.vstack([q,q[:1]]); p.tube([tuple(x) for x in q],r_,mat,10,2)
# ---- pleated skirt
g=Garment("DivaSkirt")
def dsk(R): R=hang(R+.0085,.945); m=ZR<.95; d=.95-ZR[m]; R[m]=R[m]+(.215*d-.30*d*d)[:,None]; return R
f_=Fit("dskirt",dsk); v,_=grid_blob(f_.T(),ZR,(.45,1.06),lambda th,z,r:(CT[0]+r*sin(th),CT[1]-r*cos(th),z)); P0,F0=remesh([tubes(v,len(v)//NT_)],.0084,3)
th_=np.arctan2(P0[:,0],-(P0[:,1]-CT[1])); P0=push(P0,F0,ss(-P0[:,2],-1.0,-.80)*.0115*(np.cos(th_*28)-.5)); S_=CS(P0,F0,"trunk"); W_ds=lambda P:W_top(P,.90,.05,.2)
P1,F1=cuts(P0,F0,lambda P:np.maximum(.500-P[:,2],P[:,2]-1.036)); g.cloth(P1,F1,f_,W_ds,"d_blue","d_line",.0028); p=GP(one(W_ds)); p.panel(S_,band(S_,lambda a:1.036,.022),"d_rose",o0=-.002,o1=.0036,b=.0010,r=.0005,step=.010); g.part(p,f_); add("Diva pleated skirt",("bottom",),g,("pelvis",),1.15,False,("pelvis","waist"))
# ---- petal overskirt: two rows of pointed petals
g=Garment("DivaPetals"); NP=6
def petal(shift,zt,zj):
    def f(a):
        t=np.abs(((np.asarray(a,float)/360*NP+shift+.5)%1)-.5)*2; return zt+.050*t+(zj-zt-.050)*t**4.5
    return f
def pet(o_,fl):
    def f(R): R=hang(R+o_,.945); m=ZR<.95; d=(.95-ZR[m]); R[m]=R[m]+(fl*d-1.35*fl*d**2)[:,None]; return R
    return f
for i,(o_,fl,h_) in enumerate(((.0235,.35,petal(0.,.622,.850)),(.0165,.31,petal(.5,.640,.800)))):
    f_=Fit("dpetal%d"%i,pet(o_,fl)); v,_=grid_blob(f_.T(),ZR,(.52,1.07),lambda th,z,r:(CT[0]+r*sin(th),CT[1]-r*cos(th),z)); P0,F0=remesh([tubes(v,len(v)//NT_)],.0088,4); S_=CS(P0,F0,"trunk")
    P1,F1=cuts(P0,F0,lambda P:np.maximum(h_(ang(P))-P[:,2],P[:,2]-(1.050-.006*i))); g.cloth(P1,F1,f_,W_ds,"d_cream","d_line",.0026); p=GP(one(W_ds))
    # the wide rose border follows the pointed hem
    for k in range(NP):
        c0=(k-(.5 if i else 0.))*360/NP; hw=180/NP; A_=list(np.linspace(c0-hw+.7,c0+hw-.7,31)); wd=lambda a:.017+.010*abs((a-c0)/hw)**4
        p.panel(S_,[(a,float(h_(a))+wd(a)) for a in A_]+[(a,float(h_(a))-.0010) for a in reversed(A_)],"d_rose",o0=-.0036,o1=.0024,b=.0008,r=.0004,step=.0075); p.panel(S_,[(a,float(h_(a))+wd(a)+.0040) for a in A_]+[(a,float(h_(a))+wd(a)+.0002) for a in reversed(A_)],"brass",o0=-.002,o1=.0032,b=.0006,r=.0002,step=.007)
    g.part(p,f_)
add("Diva petal overskirt",("waist",),g,(),1.28,False,("pelvis","waist"))
# ---- bodice: V neck, bare arms, pointed golden waistline
g=Garment("DivaBodice"); f_=Fit("dbod",lambda R:R+.0100+(.0215*ss(-ZR,-1.120,-1.035))[:,None]); P0,F0=body(f_,.93,(.080,.079),amp=.0012,seed=61.); S_=CS(P0,F0,"trunk")
VB,VK=1.352,.50; bot=lambda a:1.028-.062*np.exp(-(np.asarray(a,float)/24.)**2)-.020*np.exp(-((np.abs(a)-180)/30.)**2)
def dbc(P):
    x,y,z=P.T; ax=np.abs(x); v_=np.where(y<.012,(z-VB)*.80-ax,-1.); nk=(1-np.hypot(ax/.086,(np.maximum(z,1.39)-1.500)/np.where(y<.012,.075,.090)))*.05
    lim=.122-.10*np.clip(1.42-z,0,.09)+.0*z+2.2*np.maximum(0,1.330-z)**1.0; arm=np.where(z>1.27,ax-lim,-1.); return np.maximum.reduce([bot(ang(P))-z,arm,nk,v_])
P1,F1=cuts(P0,F0,dbc); g.cloth(P1,F1,f_,W_top,"d_cream","d_line",.0030); p=GP(one(W_top))
p.panel(S_,band(S_,lambda a:float(bot(a))+.0235,.0225),"brass",o0=-.002,o1=.0046,b=.0014,r=.0006,step=.009); p.panel(S_,band(S_,lambda a:float(bot(a))+.0285,.0030),"d_rose",o0=-.002,o1=.0036,b=.0006,r=.0002,step=.008)
p.panel(S_,strip([(-112,1.232),(-80,1.196),(-42,1.128),(0,1.058),(42,1.128),(80,1.196),(112,1.232)],4.8),"brass",o0=-.002,o1=.0040,b=.0012,r=.0008,step=.008)
for l_ in loops(P1,F1):
    if l_[:,2].mean()>1.15: piping(p,l_,.0036,"brass")
g.part(p,f_)
add("Diva bodice",("top",),g,("chest",),1.36,False,("chest","waist"))
BS=S_; BF=f_
# ---- brooch: an Art Deco fan of brass rays on blue enamel, a half-round stone and one drop
g=Garment("DivaBrooch"); p=GP(one(lambda P:{"Spine2":np.ones(len(np.asarray(P).reshape(-1,3)))})); q=BS.at(0,1.306,.0050); nb=V((0,-1,.12)).normalized(); BM=T(q,nb,(1,0,0))
_o=(0.,-.014); fan=lambda r_,a: (_o[0]+r_*sin(radians(a)),_o[1]+r_*cos(radians(a)))
p.prism(BM,[fan(.0085,-82)]+[fan(.0355,a) for a in range(-82,83,6)]+[fan(.0085,82)],.0022,"d_blue",.0005,-1)
p.tube([BM@V((*fan(r_,a),.0018)) for r_,a in [(.0085,-84),(.0220,-84)]+[(.0365,a) for a in range(-84,85,7)]+[(.0220,84),(.0085,84)]],.0014,"brass",8,2)
for a_,r1,w_ in((-64,.0300,.0026),(-43,.0325,.0028),(-21.5,.0325,.0030),(0,.0345,.0034),(21.5,.0325,.0030),(43,.0325,.0028),(64,.0300,.0026)):
    c_,s_=cos(radians(a_)),sin(radians(a_)); R2=lambda x,y:(_o[0]+x*c_+y*s_,_o[1]-x*s_+y*c_); p.prism(BM,[R2(-.0008,.0090),R2(.0008,.0090),R2(w_,r1-.0035),R2(0,r1),R2(-w_,r1-.0035)],.0042,"brass",.0007,-1)
p.lathe(BM@Matrix.Translation((*_o,0)),[(0,0),(.0118,0),(.0118,.0040),(.0098,.0056),(0,.0050)],"brass",32,.0006)
p.lathe(BM@Matrix.Translation((*_o,.0045)),[(0,0),(.0090,0),(.0082,.0034),(.0058,.0060),(.0026,.0072),(0,.0075)],"d_gem",32,.0003)
a=BM@V((0,_o[1]-.0112,.0020)); p.ball(a,.0022,"brass",12); p.tube([a+V((0,0,-.0020)),a+V((0,-.0006,-.0110))],.0009,"brass",8,2); p.lathe(T(a+V((0,-.0006,-.0105)),(0,0,-1)),[(0,0),(.0030,0),(.0030,.0030),(0,.0030)],"brass",16,.0006)
p.lathe(T(a+V((0,-.0006,-.0130)),(0,0,-1)),[(0,0),(.0020,.0004),(.0052,.0130),(.0058,.0190),(.0040,.0245),(0,.0270)],"d_gem",20,.0008)
g.part(p,BF); add("Diva brooch",(),g,(),1.9)
# ---- feather pin
g=Garment("DivaFeatherPin"); p=GP({"Head":1.}); HZ=V((0,0,1.555)); sc_=lambda a,r_,o_:G_SC(a,r_,o_)+HZ
class Blade:
    def __init__(s,o,up,side,n,L,curl,lean): s.o,s.u,s.s,s.n,s.L,s.c,s.l=o,up,side,n,L,curl,lean
    def uv(s,q): return q
    def at(s,u,v,off,disp=None): t=v/s.L; return s.o+s.u*(v*(1-.10*t))+s.s*(u+s.l*t*t)+s.n*(off+s.c*t*t-6.*u*u)
q=sc_(52,43,.046); n_=G_OW(q-HZ); up=(V((.10,.16,1))-n_*V((.10,.16,1)).dot(n_)).normalized(); sd=n_.cross(up).normalized()
for i,(L_,w_,an,cu,le) in enumerate(((.150,.0215,6,.046,-.036),(.132,.0205,-22,.050,.026),(.098,.0190,-54,.040,.034))):
    a=radians(an); u_=(up*cos(a)+sd*sin(a)).normalized(); s_=n_.cross(u_).normalized(); B_=Blade(q+n_*(.003+.0035*i),u_,s_,n_,L_,cu,le); m=11
    prof=lambda t:w_*(sin(pi*min(1,t*1.02)**.72)**.75)*(1-.25*t); R_=[]; Lf=[]
    for k in range(m+1):
        t=k/m; R_+=[(prof(t)+.0006,L_*t)]+([(prof(t)*.90,L_*(t+.012))] if k in(4,7,9) else [])
        Lf+=[(-prof(t)-.0006,L_*t)]+([(-prof(t)*.88,L_*(t+.013))] if k in(3,6,8) else [])
    p.panel(B_,R_+Lf[::-1],"d_feather",o0=-.0006,o1=.0006,b=.0002,r=-1,step=.0065); p.tube([B_.at(0,L_*t,.0010) for t in np.linspace(-.04,.93,12)],lambda t:.0016*(1-.7*t),"d_rose",6,2)
DM=T(q+n_*.002,n_,sd); sq=lambda a:[(-a,-a),(a,-a),(a,a),(-a,a)]
p.prism(DM@RZ(12),sq(.0165),.0085,"brass",.0016,.0015,[sq(.0112)]); p.prism(DM@RZ(12),sq(.0118),.0060,"d_rose",.0008,.001); p.prism(DM@RZ(12),sq(.0070),.0098,"brass",.0012,.001,[sq(.0040)]); p.prism(DM@RZ(12),sq(.0043),.0078,"glow",.0006,.0006)
g.part(p,NOFIT); add("Diva feather pin",("head",),g,(),9)
# ---- heeled shoes: the whole foot is replaced, so it can stand on a raised heel
g=Garment("DivaHeels")
def W_heel(P):
    x,y,z=np.asarray(P,float).reshape(-1,3).T; t=ss(-y,.062,.096)*(z<.075); d={}
    for n,m in(("Left",x>=0),("Right",x<0)): d[n+"ToeBase"]=t*m; d[n+"Foot"]=(1-t)*m
    return d
p=GP(one(W_heel),True); FX=.100
from numpy import interp
YS=[.050,.040,.020,-.010,-.040,-.070,-.095,-.120,-.145,-.168,-.184,-.192]
ZB=[.060,.056,.054,.050,.040,.024,.011,.007,.006,.0065,.008,.010]; ZT=[.092,.100,.092,.077,.064,.056,.051,.045,.037,.028,.020,.015]; HW=[.012,.021,.0265,.0275,.0285,.0335,.0365,.0350,.0290,.0195,.0100,.0030]
yy=np.concatenate([[YS[0]],np.linspace(.046,-.186,34),[YS[-1]]]); f3=lambda T_:(lambda y:float(interp(-y,[-q_ for q_ in YS],T_)))
zb,zt,hw=f3(ZB),f3(ZT),f3(HW)
def sweep(ys,bot_,top_,wid,mat,n=26,e_=2.6,cx=lambda y:FX+.004*ss(-y,.05,.15)-.010*ss(-y,.13,.19)):
    R=[]
    for y in ys:
        b_,t_,w_=bot_(y),top_(y),wid(y); c_=(b_+t_)/2; h=(t_-b_)/2
        R.append([V((float(cx(y))+w_*np.sign(cos(a))*abs(cos(a))**(2/e_),y,c_+h*np.sign(sin(a))*abs(sin(a))**(2/e_))) for a in [2*pi*j/n for j in range(n)]])
    p.rings(R,mat)
sweep(yy,zb,zt,hw,"shell")                                                                                         # the pump
sweep(np.linspace(.044,-.188,36),lambda y:zb(y)-.0060,lambda y:zb(y)+.0020,lambda y:hw(y)+.0014,"accent")            # sole
sweep(np.linspace(-.143,-.1925,12),lambda y:zb(y)-.0006,lambda y:zt(y)+.0016,lambda y:hw(y)+.0016,"accent")          # toe cap
sweep(np.linspace(.030,-.082,20),lambda y:zb(y)+.004,lambda y:float(interp(-y,[-.03,-.01,.02,.05,.082],[.100,.112,.100,.080,.060])),lambda y:float(interp(-y,[-.03,0,.04,.082],[.017,.0215,.0215,.0230])),"shell2",22,2.2)   # instep
sweep(np.linspace(.004,-.040,9),lambda y:.080-.35*max(0.,-y-.01),lambda y:float(interp(-y,[-.004,.02,.04],[.1135,.1035,.0895])),lambda y:.0105,"glow",16,3.)
p.oct(T((FX,.034,0)),[(0,0,.002,.0100,.0105),(.012,0,.002,.0100,.0105),(.036,0,.0005,.0140,.0150),(.062,0,-.002,.0205,.0190)],"shell",.45,.0016); p.oct(T((FX,.036,0)),[(-.0002,0,0,.0106,.0111),(.0060,0,0,.0106,.0111)],"accent",.45,.001)
p.ball((.098,.004,.095),.0250,"frame",28); p.cyl((.098,.004,.095),(.098,.004,.122),.0190,"steel",24)
SR=T((.098,.003,.1080),(0,.22,1)); p.lathe(SR,[(.0270,-.0055),(.0325,-.0055),(.0335,0),(.0325,.0055),(.0270,.0055)],"accent",40,.0012,loop=True)
for s in(-1,1): p.lathe(T((.098+s*.0270,.004,.095),(s,0,0)),[(0,0),(.0180,0),(.0180,.0070),(.0145,.0100),(0,.0085)],"accent",32,.0014); p.lathe(T((.098+s*.0350,.004,.095),(s,0,0)),[(0,0),(.0100,0),(.0100,.0030),(0,.0030)],"shell2",24,.0008)
g.part(p,NOFIT); add("Diva heels",("feet",),g,("feet",),1.1,True)
OUTFITS["Diva"]=["Diva bodice","Diva petal overskirt","Diva pleated skirt","Diva brooch","Diva heels","Diva feather pin"]
