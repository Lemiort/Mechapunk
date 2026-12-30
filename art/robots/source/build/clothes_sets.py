
# ================= HUDSON SET =================
def folds_arm(P,amp=.004,elbow=.485):
    ax=np.abs(P[:,0]); m=ss(ax,.20,.27); return m*amp*(np.exp(-((ax-elbow)/.07)**2)+.35)*noise3(P,48,13,13,3.)
def folds_trunk(P,amp=.003,seed=1.): return amp*noise3(P+P[:,[2,0,1]]*np.array([.35,0,0]),16,16,26,seed)*ss(-P[:,2],-1.36,-1.15)*ss(P[:,2],.93,1.0)
def push(P,F,h): return P+vnorm(P,F)*h[:,None]
arm_cut=lambda x1:(lambda P:np.minimum(np.abs(P[:,0])-x1,P[:,2]-1.2))
g=Garment("DetectiveShirt")
# shirt
def tucked(cl,k,low=.0035):
    def f(R): b=R.copy(); R=drape(cl,k)(R); t=ss(-ZR,-1.085,-1.040)[:,None]; return R*(1-t)+(b+low)*t
    return f
def hang(R,z0):
    """below z0 the cloth falls straight from the widest point above"""
    i=row(ZR,z0); R[:i+1]=np.maximum.accumulate(R[:i+1][::-1],0)[::-1]; return R
fS=Fit("top",tucked(.010,.66),lambda R:R+.013)
P0,F0=remesh([trunk_blob(fS.T(),.93,(.072,.070))]+arm_blobs(fS.A(),.50),.0092,5); P0=push(P0,F0,folds_arm(P0,.005,.42)+folds_trunk(P0,.002)); shirtS=CS(P0,F0,"trunk")
P1,F1=cut(P0,F0,lambda P:.985-P[:,2]); P1,F1=cut(P1,F1,lambda P:P[:,2]-1.500-.18*(P[:,1]-.016)); P1,F1=cut(P1,F1,arm_cut(.440)); g.cloth(P1,F1,fS,W_top,"h_shirt")
p=GP(one(W_top),True); X_=T((0,CA[0],CA[1]),(1,0,0)); rc=float(fS.A()[row(XR,.43)].max())
p.lathe(X_,[(rc-.006,.418),(rc+.006,.417),(rc+.010,.428),(rc+.011,.455),(rc+.005,.468),(rc-.006,.466)],"h_shirt",44,.004,loop=True); p.lathe(X_,[(rc+.004,.440),(rc+.0125,.441),(rc+.0125,.4445),(rc+.004,.4455)],"h_shirt",44,.001,loop=True)
g.part(p,fS)
COL=Loft([(1.430,0,.012,.122,.118,.108),(1.470,0,.014,.098,.094,.092),(1.500,0,.015,.083,.081,.082),(1.524,0,.016,.074,.073,.074),(1.545,0,.016,.072,.071,.073)],2.,.09)
p=GP(one(W_top),True); p.panel(COL,[(3,1.514),(60,1.523),(181,1.527),(181,1.482),(70,1.478),(44,1.452),(27,1.437),(17,1.462)],"h_shirt",o0=0,o1=.0035,b=.0010,r=.003,step=.010); g.part(p,fS)
add("Detective shirt",("under",),g,("chest","waist","shoulders","upperarms"),.5)
# tie
g=Garment("DetectiveTie")
p=GP({"Spine2":1.}); p.panel(shirtS,[(-6.5,1.490),(6.5,1.490),(4.6,1.462),(-4.6,1.462)],"h_tie",o0=-.002,o1=.0125,b=.0030,r=.003,step=.007)
p.panel(shirtS,[(-3.6,1.466),(3.6,1.466),(9.2,1.30),(9.2,1.255),(0,1.225),(-9.2,1.255),(-9.2,1.30)],"h_tie",o0=-.001,o1=.0052,b=.0016,r=.002,step=.009)
p.panel(shirtS,[(-24,1.432),(24,1.432),(24,1.418),(-24,1.418)],"h_leather",o0=.003,o1=.0085,b=.0012,r=.001,step=.008); p.panel(shirtS,[(-6.6,1.438),(6.6,1.438),(6.6,1.412),(-6.6,1.412)],"brass",[[(-4.2,1.4325),(4.2,1.4325),(4.2,1.4175),(-4.2,1.4175)]],o0=.006,o1=.0118,b=.0010,r=.003,step=.008)
g.part(p,fS)
add("Detective tie",("neck",),g,(),.6)
# waistcoat
g=Garment("DetectiveWaistcoat")
fV=Fit("vest",drape(.019,.75)); PV_,FV_=remesh([trunk_blob(fV.T(),.90,(.090,.086))],.0092,5); PV_=push(PV_,FV_,folds_trunk(PV_,.0022,5.)); vestS=CS(PV_,FV_,"trunk")
def vcut(P):
    x,y,z=P.T; ax=np.abs(x); front=-(y-.02)
    v=np.minimum(.42*(z-1.268)-ax,front*1.); neck=z-1.482-.25*(y-.016); hole=np.minimum(.070-np.hypot(z-CA[1],y-CA[0]),(ax-.112)); hemf=np.where(y<0,.999+.50*np.abs(ax-.050),1.004)-z
    return np.maximum.reduce([v,neck,hole,hemf])
for fn_ in(lambda P:vcut(P),): PV2,FV2=cut(PV_,FV_,fn_)
g.cloth(PV2,FV2,fV,W_top,"h_vest","h_line",.0030)
p=GP(one(W_top)); p.panel(vestS,[(-1.5,1.262),(1.2,1.268),(5.5,1.255),(5.5,1.027),(-1.5,1.027)],"h_vest",o0=-.001,o1=.0022,b=.0006,r=.001,step=.012)
for z in(1.236,1.184,1.132,1.084,1.040):
    q=vestS.at(radians(2)*vestS.R,z,.002); n=(q-vestS.at(radians(2)*vestS.R,z,-.002)).normalized(); p.lathe(T(q,n),[(0,0),(.0068,0),(.0068,.0022),(.0050,.0030),(.0044,.0022),(0,.0022)],"brass",18,.0006)
g.part(p,fV); p=GP(one(W_top),True); p.panel(vestS,[(24,1.098),(47,1.112),(47,1.099),(24,1.085)],"h_vest",o0=-.001,o1=.0030,b=.0009,r=.001,step=.010)
p.panel(vestS,[(30,1.318),(46,1.322),(46,1.309),(30,1.305)],"h_vest",o0=-.001,o1=.0030,b=.0009,r=.001,step=.010); g.part(p,fV)
add("Detective waistcoat",("top",),g,("waist",),1.3)
# trousers
g=Garment("DetectiveTrousers"); gB=Garment("DetectiveBelt")
def straight(cl,k):
    def f(R): R=R+cl; r0=np.maximum(R[row(ZR,.70)],R[row(ZR,.51)]*1.06)[None]; m=ZR<.60; R[m]=np.maximum(R[m],r0*(k[0]+(k[1]-k[0])*((.60-ZR[m])/.5))[:,None]); return R
    return f
def pants(fit,z_hem,z_waist,vox=.0098,crease=0.,fold=.0035,zlow=.07,it=5):
    t=grid_blob(fit.T(),ZR,(.855,1.06),lambda th,z,r:(CT[0]+r*sin(th),CT[1]-r*cos(th),z)); P,F=remesh([t]+leg_blobs(fit.L(),zlow,.905),vox,it)
    ax=np.abs(P[:,0]); th=np.arctan2(ax-CLG[0],-(P[:,1]-CLG[1])); z=P[:,2]; h=fold*noise3(np.column_stack([ax,P[:,1],z]),13,13,34,7.)*(np.exp(-((z-.50)/.07)**2)+.9*np.exp(-((z-.13)/.06)**2)+.7*np.exp(-((z-.87)/.05)**2)+.2)
    if crease: h=h+crease*(np.exp(-(th/.13)**2)+np.exp(-((np.abs(th)-pi)/.13)**2))*ss(-z,-.86,-.78)
    P=push(P,F,h); S1,S2=CS(P,F,"trunk"),CS(P,F,"leg",.08); P,F=cut(P,F,lambda P:P[:,2]-z_waist); P,F=cut(P,F,lambda P:z_hem-.10*(P[:,1]-.0)-P[:,2]); return P,F,S1,S2
fP=Fit("pants",drape(.010),None,straight(.010,(.90,.80)))
P1,F1,trS,trL=pants(fP,.082,1.020,crease=.0045); g.cloth(P1,F1,fP,W_pants,"h_pants")
p=GP(one(W_pants),True); p.panel(trS,[(0,1.014),(181,1.014),(181,.986),(0,.986)],"h_leather",o0=-.001,o1=.0050,b=.0012,r=.0005,step=.012)
gB.part(p,fP); p=GP(one(W_pants),True)
for a in(28,76,150): p.panel(trS,[(a-2.6,1.020),(a+2.6,1.020),(a+2.6,.980),(a-2.6,.980)],"h_pants",o0=.003,o1=.0072,b=.0008,r=.001,step=.010)
p.panel(trS,[(48,.968),(64,.972),(74,.915),(70,.913)],"h_pants",o0=-.001,o1=.0022,b=.0006,r=.001,step=.010); g.part(p,fP)
p=GP(one(W_pants)); p.panel(trS,[(-9,1.014),(9,1.014),(9,.982),(-9,.982)],"brass",[[(-6,1.008),(6,1.008),(6,.988),(-6,.988)]],o0=.004,o1=.0095,b=.0012,r=.003,step=.009); p.panel(trS,[(-1,1.003),(8,1.003),(8,.997),(-1,.997)],"brass",o0=.005,o1=.0090,b=.0008,r=.001,step=.009); gB.part(p,fP)
add("Detective trousers",("bottom",),g,("pelvis","thighs","knees","shins"),1.); add("Detective belt",("waist",),gB,(),1.45)
# shoes
def foot_w(y,g_=0.): return np.interp(y,[-.186,-.180,-.165,-.140,-.100,-.050,0,.050,.080,.090,.096],[0,.027,.0415,.0465,.0485,.0460,.0435,.043,.036,.024,0])+g_
def shoe(top,h,vox=.0055,wid=0.,it=5):
    v=[]; ys=np.linspace(-.183,.093,40); n=28
    for y in ys:
        w=float(foot_w(y,wid)); t=float(h(y))
        for j in range(n): a=2*pi*j/n; c_,s_=cos(a),sin(a); v.append((.101+w*np.sign(c_)*abs(c_)**.8,y,.012+(t-.012)*max(s_,0)**.75 if s_>0 else .012-.002*-s_))
    b=tubes(v,len(ys)); k=[(.101+.050*sin(a),.012-.060*cos(a) if cos(a)>0 else .012-.066*cos(a),z) for z in(.03,.06,.09,.12,.15) for a in TH_[::4]]; k=tubes(k,5)
    P,F=remesh([b,k,([(-x,y,z) for x,y,z in b[0]],b[1]),([(-x,y,z) for x,y,z in k[0]],k[1])],vox,it); full=(P,F); return cut(P,F,lambda P:P[:,2]-top),full
def outline(d=0.,y0=-.2,y1=.2):
    ys=[y for y in np.linspace(-.184,.094,26) if y0<=y<=y1]; r=[(.101+float(foot_w(y,d)) ,y) for y in ys]; l=[(.101-float(foot_w(y,d)),y) for y in reversed(ys)]; return r+l
hs_=lambda y:np.interp(y,[-.19,-.17,-.13,-.09,-.05,0,.05,.09],[.018,.036,.050,.058,.078,.100,.100,.085])
g=Garment("DetectiveShoes"); (P1,F1),_=shoe(.116,hs_); g.cloth(P1,F1,NOFIT,W_foot,"h_leather",None,.003)
p=GP(one(W_foot),True); p.prism(Matrix.Translation((0,0,.004)),outline(.0035),.013,"h_sole",.002,.002); p.prism(Matrix.Translation((0,0,-.003)),outline(.003,.030,.2),.010,"brass",.0015,.002); p.prism(Matrix.Translation((0,0,.0)),outline(.003,-.2,-.060),.006,"h_sole",.0015,.002)
g.part(p,NOFIT); shS=BVHTree.FromPolygons([tuple(q) for q in P1],F1); p=GP(one(W_foot),True)
for y,w in((-.052,.020),(-.066,.021),(-.080,.021)):
    pts=[]
    for x in np.linspace(-w,w,7): h_=shS.ray_cast(V((.101+x,y,.3)),V((0,0,-1)))[0]; pts.append(h_+V((0,0,.0012)))
    p.tube(pts,.0022,"h_sole",6,3)
g.part(p,NOFIT); add("Detective shoes",("feet",),g,("feet",),.9)
# trench coat
g=Garment("DetectiveTrench")
def coatR(R):
    R=drape(.030,.84,1.27,.97)(R); R=hang(R,.98); d=np.clip(.98-ZR,0,None)[:,None]
    m=ZR<.98; R[m]=R[m]+.10*d[m]*(1+.35*np.clip(-np.cos(TH_),0,1))[None]; return R
def puff(R): x=XR[:,None]; return R+.024+.008*np.exp(-((x-.33)/.09)**2)
fC=Fit("coat",coatR,puff); P0,F0=remesh([trunk_blob(fC.T(),.34,(.098,.094))]+arm_blobs(fC.A(),.47),.0105,6)
z_=P0[:,2]; th_=np.arctan2(P0[:,0],-(P0[:,1]-.01)); sk=ss(-z_,-1.0,-.45); P0=push(P0,F0,folds_arm(P0,.007,.38)+folds_trunk(P0,.003,9.)+sk*.011*(np.cos(th_*9+1.6*np.sin(z_*7))*.6+noise3(P0,14,14,3.,4.)))
coatS,coatA=CS(P0,F0,"trunk"),CS(P0,F0,"arm",.07)
def copen(P):
    x,y,z=P.T; o=np.interp(z,[.34,.95,1.05,1.30,1.45,1.52],[.135,.088,.080,.072,.066,.064]); return np.minimum(o-np.abs(x),-y-.015)
P1,F1=cut(P0,F0,lambda P:.40-P[:,2]); P1,F1=cut(P1,F1,lambda P:P[:,2]-1.496); P1,F1=cut(P1,F1,arm_cut(.408)); P1,F1=cut(P1,F1,copen); W_coat=lambda P:W_top(P,.96,.025,.45)
g.cloth(P1,F1,fC,W_coat,"h_coat","h_line",.0036)
CO=Loft([(1.455,0,.014,.118,.112,.112),(1.485,0,.016,.101,.098,.100),(1.510,0,.018,.104,.100,.108),(1.555,0,.022,.128,.122,.128),(1.590,0,.024,.146,.140,.142)],2.1,.11)
p=GP(one(W_coat),True); p.panel(CO,[(40,1.476),(90,1.478),(181,1.480),(181,1.548),(110,1.552),(66,1.560),(47,1.545)],"h_coat",o0=-.003,o1=.0025,b=.0016,r=.004,step=.011); p.panel(CO,[(44,1.482),(181,1.486),(181,1.543),(110,1.547),(66,1.553),(50,1.541)],"h_line",o0=-.0045,o1=-.0025,b=.0004,r=.003,step=.012)
p.panel(coatS,[(25,1.478),(40,1.480),(47,1.452),(40,1.436),(46,1.424),(29,1.235),(26,1.225)],"h_coat",o0=-.002,o1=.0060,b=.0018,r=.003,step=.010)
g.part(p,fC)
p=GP({"Spine2":1.},True)   # hard chest plates
p.panel(coatS,[(33,1.448),(52,1.456),(64,1.438),(64,1.352),(54,1.318),(36,1.314),(29,1.345)],"h_plate",[[(42,1.372),(56,1.376),(56,1.346),(44,1.340)]],o0=-.004,o1=.0165,b=.0040,r=.010,step=.010)
p.panel(coatS,[(42,1.372),(56,1.376),(56,1.346),(44,1.340)],"h_sole",o0=-.002,o1=.0100,b=.0008,r=.002,step=.010)
for i in range(3): p.panel(coatS,[(44.2,1.3665-i*.009),(54.6,1.3695-i*.009),(54.6,1.3655-i*.009),(44.2,1.3625-i*.009)],"brass",o0=.006,o1=.0138,b=.0008,r=.0008,step=.010)
p.panel(coatS,[(30.5,1.456),(53,1.464),(67,1.444),(67.5,1.348),(56,1.310),(34,1.306),(26,1.343)],"h_sole",o0=-.004,o1=.0065,b=.0020,r=.010,step=.011)
p.lathe(T(coatS.at(radians(43)*coatS.R,1.425,.0150),(coatS.at(radians(43)*coatS.R,1.425,.02)-coatS.at(radians(43)*coatS.R,1.425,.0)).normalized()),[(0,0),(.0065,0),(.0065,.003),(.0045,.0042),(0,.0035)],"brass",18,.0008)
g.part(p,fC)
p=GP({"LeftArm":1.},True)  # hard shoulder plates
p.panel(coatA,[(-70,.200),(-32,.166),(32,.166),(70,.200),(77,.264),(51,.326),(-51,.326),(-77,.264)],"h_sole",o0=-.004,o1=.0060,b=.0020,r=.010,step=.012)
p.panel(coatA,[(-66,.205),(-30,.172),(30,.172),(66,.205),(72,.262),(48,.318),(-48,.318),(-72,.262)],"h_plate",o0=-.004,o1=.0150,b=.0040,r=.010,step=.011); p.panel(coatA,[(-34,.236),(34,.236),(30,.300),(-30,.300)],"h_plate",o0=.010,o1=.0215,b=.0032,r=.006,step=.011)
p.panel(coatA,[(-20,.262),(20,.262),(20,.270),(-20,.270)],"brass",o0=.018,o1=.0240,b=.0010,r=.001,step=.011); g.part(p,fC)
p=GP(one(W_coat),True)
p.panel(coatS,[(52,.930),(84,.936),(84,.896),(52,.890)],"h_coat",o0=-.003,o1=.0050,b=.0014,r=.004,step=.012); p.panel(coatS,[(112,1.052),(181,1.052),(181,1.018),(112,1.018)],"h_coat",o0=-.004,o1=.0060,b=.0016,r=.002,step=.012)
p.panel(coatS,[(38,1.046),(46,1.046),(44,.862),(41,.852),(38,.862)],"h_leather",o0=-.002,o1=.0060,b=.0012,r=.001,step=.011); p.panel(coatS,[(35.5,.905),(47.5,.905),(47.5,.870),(35.5,.870)],"steel",[[(38,.899),(45,.899),(45,.876),(38,.876)]],o0=.002,o1=.0105,b=.0012,r=.002,step=.010)
q=coatS.at(radians(140)*coatS.R,1.035,.005); n=(q-coatS.at(radians(140)*coatS.R,1.035,.0)).normalized(); p.lathe(T(q,n),[(0,0),(.010,0),(.010,.003),(.0075,.0042),(0,.0030)],"brass",20,.0008)
g.part(p,fC)
rc=float(fC.A()[row(XR,.39)].max()); add("Detective trench coat",("outer",),g,("shoulders","upperarms"),2.5,collar=True)
# fedora
g=Garment("DetectiveFedora"); HM=Matrix.Translation((0,.016,1.744))@RX(4)
def crown(zs,sc_,d=0.,n=72):
    out=[]
    for z,s in zip(zs,sc_):
        r=[]; h=cl(z/.112)
        for j in range(n):
            a=2*pi*j/n; x,y=(.0945+d)*sin(a)*s,-(.1135+d)*cos(a)*s; f=max(0,cos(a)); x*=1-.42*f*h**2; r.append(HM@V((x,y,z-.026*h**4*math_g(x,.020)*(1 if y>-.09 else .5)+.010*h*f)))
        out.append(r)
    return out
math_g=lambda x,s:exp(-(x/s)**2)
p=GP({"Head":1.}); zs=[-.004,.012,.030,.055,.080,.098,.108,.112,.113,.112]; p.rings(crown(zs,[1.,.997,.985,.965,.93,.875,.79,.64,.40,.12]),"h_coat",caps=(False,True))
def brim(o,dz,n=72):
    r=[]
    for j in range(n): a=2*pi*j/n; k=o/.060; sd=abs(sin(a)); fr=cos(a); r.append(HM@V(((.0945+o)*sin(a),-(.1135+o*(1.06 if fr>0 else .95))*cos(a),dz+k*k*(.016*sd**2-.013*max(fr,0)**2+.008*max(-fr,0)))))
    return r
p.rings([brim(o,.0024) for o in(-.012,.0,.015,.030,.046,.057)]+[brim(.060,.0012),brim(.060,-.0004)]+[brim(o,-.0016) for o in(.057,.046,.030,.015,0,-.012)],"h_coat",caps=(False,False))
p.rings([[HM@((HM.inverted()@q)) for q in r] for r in crown([.0015,.003,.024,.0265],[.985,1.022,1.012,.98],0.)],"h_band",caps=(False,False))
p.oct(T(HM@V((.050,-.0995,.0145)),(.45,-.89,.05),(.89,.45,0)),[(-.003,0,0,.0105,.0125),(.0035,0,0,.0095,.0115)],"brass",.25,.0012); p.oct(T(HM@V((.050,-.0995,.0145)),(.45,-.89,.05),(.89,.45,0)),[(.002,0,0,.0060,.0075),(.0055,0,0,.0052,.0066)],"h_band",.25,.0008)
g.part(p,NOFIT); add("Detective fedora",("head",),g,("hair",),9)

# ================= STREET SET =================
g=Garment("StreetHoodie")
def hoodA(R):
    R=R+.017; x=XR[:,None]; t=ss(x,.62,.69); w=R[row(XR,.70)].mean()*0+.055; return R*(1-t)+np.maximum(w,EA("A","A")[row(XR,.70)][None]+.006)*t+.006*np.exp(-((x-.63)/.035)**2)
def hoodA_(R): x=XR[:,None]; t=ss(x,.60,.70); return R+.017*(1-t)+.006*t+.007*np.exp(-((x-.625)/.035)**2)
def hoodT(R):
    R=drape(.021,.93,1.27,.93)(R); m=ZR<.99; q=ss(-ZR[m],-.99,-.955)[:,None]; R[m]=R[m]*(1-.05*q); return R+.006*np.exp(-((ZR-1.0)/.025)**2)[:,None]
fH=Fit("hood",hoodT,hoodA_); P0,F0=remesh([trunk_blob(fH.T(),.86,(.088,.084))]+arm_blobs(fH.A(),.755),.0102,6)
P0=push(P0,F0,folds_arm(P0,.0055,.49)+.0035*ss(np.abs(P0[:,0]),.20,.30)*noise3(P0,20,9,9,17.)+folds_trunk(P0,.0045,12.)); hS,hA=CS(P0,F0,"trunk"),CS(P0,F0,"arm",.055)
P1,F1=cut(P0,F0,lambda P:.925-P[:,2]); P1,F1=cut(P1,F1,lambda P:P[:,2]-1.496-.12*(P[:,1]-.016)); P1,F1=cut(P1,F1,arm_cut(.728)); g.cloth(P1,F1,fH,W_top,"s_hood",None,.0040)
p=GP(one(W_top),True); p.panel(hS,[(0,.966),(181,.966),(181,.921),(0,.921)],"s_rib",o0=-.004,o1=.0030,b=.0014,r=.0005,step=.012); p.panel(hA,[(-181,.690),(181,.690),(181,.731),(-181,.731)],"s_rib",o0=-.003,o1=.0028,b=.0012,r=.0005,step=.011)
p.panel(hA,[(-14,.262),(14,.262),(14,.440),(-14,.440)],"s_neon",o0=-.003,o1=.0022,b=.0006,r=.002,step=.0065); p.panel(hA,[(-21,.262),(-16.5,.262),(-16.5,.440),(-21,.440)],"s_white",o0=-.003,o1=.0022,b=.0006,r=.0005,step=.0065); g.part(p,fH)
p=GP(one(W_top)); p.panel(hS,sym([(0,1.118),(17,1.118),(37,1.045),(39,.978),(0,.978)]),"s_hood",o0=-.004,o1=.0058,b=.0022,r=.004,step=.011)
# chest print: a circuit tree
for L_ in([(-1.0,1.350),(1.0,1.350),(1.0,1.215),(-1.0,1.215)],[(1,1.262),(9,1.290),(9,1.326),(7.2,1.326),(7.2,1.296),(1,1.274)],[(-1,1.240),(-10,1.272),(-10,1.312),(-8.2,1.312),(-8.2,1.278),(-1,1.252)],[(1,1.226),(14.5,1.258),(14.5,1.284),(12.7,1.284),(12.7,1.266),(1,1.238)]): p.panel(hS,L_,"s_neon",o0=-.002,o1=.0012,b=.0004,r=.0006,step=.010)
for a,z in((0,1.357),(8.1,1.333),(-9.1,1.319),(13.6,1.291)): p.panel(hS,[(a+2.7*cos(t*pi/6),z+.0062*sin(t*pi/6)) for t in range(12)],"s_neon",[[(a+1.2*cos(t*pi/4),z+.0028*sin(t*pi/4)) for t in range(8)]],o0=-.002,o1=.0012,b=.0003,r=.0,step=.010)
g.part(p,fH)
# hood lying on the back
hv=[]; ns=44
for i in range(ns+1):
    a=-pi+2*pi*i/ns; k=ss(-cos(a),-.2,.9); rr=.102+.020*k; c_=V((rr*sin(a),.020-rr*1.02*cos(a),1.478+.010*k-.022*max(cos(a),0)**2)); t_=.0175+.017*k; hh=.024+.020*k
    d=V((sin(a),-cos(a),0)); hv.append([c_+d*(t_*cos(b))+V((0,0,1))*(hh*sin(b))-d*.25*hh*sin(b)*-1 for b in np.arange(16)*pi/8])
tor=([q for r in hv[:-1] for q in r],[((i*16+j),(i*16+(j+1)%16),((i+1)%ns)*16+(j+1)%16,((i+1)%ns)*16+j) for i in range(ns) for j in range(16)])
bag=[(.098*sin(a)*s_*(1-.25*max(0,-h)),.142+.030*cos(a)*s_-.030*h,1.405+.085*h) for h,s_ in((-1,.25),(-.93,.55),(-.7,.82),(-.3,1.),(.2,1.),(.6,.9),(.9,.6),(1,.3)) for a in np.arange(24)*pi/12]
P2,F2=remesh([tor,tubes(bag,8)],.0088,5); P2=push(P2,F2,.0055*noise3(P2,20,20,38,2.)); W_neck=lambda P:{"Spine2":np.ones(len(P))}; g.cloth(P2,F2,fH,W_neck,"s_hood",closed=True)
p=GP(one(W_top),True); a_=17; pts=[hS.at(radians(a_)*hS.R,z,.006) for z in(1.452,1.42,1.38,1.335)]; p.tube(pts,.0027,"s_white",8,5); q=pts[-1]; p.cyl(q+V((0,0,.004)),q+V((0,-.001,-.020)),.0036,"steel",12,.0008); g.part(p,fH)
add("Street hoodie",("top",),g,("chest","waist","shoulders","upperarms","forearms"),1.6,hood=True)
g=Garment("StreetJoggers")
def jog(R):
    z=ZR[:,None]; R=R+.019; m=ZR<.60; R[m]=np.maximum(R[m],np.maximum(R[row(ZR,.70)],R[row(ZR,.51)]*1.06)[None]*(.96-.10*((.60-ZR[m])/.5))[:,None]); t=ss(-z,-.215,-.135); return R*(1-t)+np.maximum(.052,EL("A")[row(ZR,.13)][None]*.0+.054)*t+.010*np.exp(-((z-.20)/.03)**2)
fJ=Fit("jog",drape(.015),None,jog); P1,F1,jS,jL=pants(fJ,.098,1.012,fold=.0062,zlow=.08)
g.cloth(P1,F1,fJ,W_pants,"s_jog",None,.0036); p=GP(one(W_pants),True)
p.panel(jL,[(-181,.146),(181,.146),(181,.092),(-181,.092)],"s_rib",o0=-.005,o1=.0046,b=.0014,r=.0005,step=.008); p.panel(jS,[(0,1.016),(181,1.016),(181,.978),(0,.978)],"s_jog",o0=-.003,o1=.0036,b=.0014,r=.0005,step=.012)
p.panel(jL,[(83,.850),(101,.850),(101,.190),(83,.190)],"s_neon",o0=-.003,o1=.0024,b=.0006,r=.0006,step=.0075); p.panel(jL,[(104,.850),(109,.850),(109,.190),(104,.190)],"s_white",o0=-.003,o1=.0024,b=.0006,r=.0006,step=.0075)
p.panel(jL,[(48,.735),(106,.735),(106,.610),(48,.610)],"s_jog",o0=-.004,o1=.0100,b=.0030,r=.006,step=.013); p.panel(jL,[(46,.742),(108,.742),(108,.700),(46,.700)],"s_jog",o0=.004,o1=.0135,b=.0018,r=.004,step=.013); p.panel(jL,[(74,.716),(80,.716),(80,.694),(74,.694)],"s_neon",o0=.010,o1=.0152,b=.0006,r=.001,step=.013); g.part(p,fJ)
add("Street joggers",("bottom",),g,("pelvis","thighs","knees","shins"),1.)
g=Garment("StreetSneakers"); (P1,F1),_=shoe(.128,lambda y:np.interp(y,[-.19,-.17,-.13,-.09,-.05,0,.05,.09],[.034,.050,.060,.070,.094,.118,.118,.100]),wid=.004); g.cloth(P1,F1,NOFIT,W_foot,"s_shoe",None,.0045); sB=BVHTree.FromPolygons([tuple(q) for q in P1],F1)
p=GP(one(W_foot),True); p.prism(Matrix.Translation((0,0,-.004)),outline(.0095),.030,"s_white",.0045,.002); p.prism(Matrix.Translation((0,0,.008)),outline(.0105),.0045,"s_neon",.0008,.002); p.prism(Matrix.Translation((0,0,-.0055)),outline(.0075),.004,"s_shoe",.0008,.002)
class Side:   # draw on the outer / inner side of the shoe: (y, z)
    def __init__(s,sg): s.sg=sg
    def uv(s,p): return p
    def at(s,u,v,off,disp=None):
        h,n,i,_=sB.ray_cast(V((.101+s.sg*.2,u,v)),V((-s.sg,0,0)))
        if h is None: h,n,i,_=sB.find_nearest(V((.101+s.sg*.05,u,v)))
        return h+n*off
for sg in(1,-1): p.panel(Side(sg),[(.050,.092),(.030,.092),(-.050,.040),(-.062,.030),(-.040,.030),(.020,.060)],"s_neon",o0=-.002,o1=.0016,b=.0005,r=.001,step=.008); p.panel(Side(sg),[(.078,.080),(.060,.084),(.052,.030),(.080,.030)],"s_white",o0=-.002,o1=.0020,b=.0006,r=.002,step=.008)
for y,w in((-.044,.022),(-.058,.023),(-.072,.024),(-.086,.024)): p.tube([sB.ray_cast(V((.101+x,y,.3)),V((0,0,-1)))[0]+V((0,0,.0016)) for x in np.linspace(-w,w,7)],.0029,"s_white",6,3)
g.part(p,NOFIT); add("Street sneakers",("feet",),g,("feet",),.9)
g=Garment("StreetBeanie"); BM_=Matrix.Translation((0,.011,1.724))@RX(-7)
def bean(z,s,d=0.,n=144): return [BM_@V(((.0890+d+.0016*cos(j*36*2*pi/n))*sin(2*pi*j/n)*s,-(.1175+d+.0016*cos(j*36*2*pi/n))*cos(2*pi*j/n)*s,z)) for j in range(n)]
p=GP({"Head":1.}); p.rings([bean(z,s) for z,s in((.004,1.),(.030,1.),(.055,.975),(.078,.90),(.096,.77),(.108,.58),(.114,.34),(.116,.10))],"s_hood",caps=(False,True)); p.rings([bean(z,1.,d) for z,d in((.004,-.004),(-.004,.002),(-.002,.0062),(.010,.0078),(.030,.0078),(.040,.0060),(.0405,.0010),(.038,-.003))],"s_rib",caps=(False,False))
p.oct(T(BM_@V((.030,-.1215,.019)),(.26,-.96,.0),(.96,.26,0)),[(-.002,0,0,.0125,.0095),(.0022,0,0,.0120,.0090)],"s_neon",.2,.0006); g.part(p,NOFIT); add("Street beanie",("head",),g,("hair",),9)
# ================= MONK SET =================
g=Garment("MonkWrap"); fM=Fit("monk",tucked(.013,.72,.006)); P0,F0=remesh([trunk_blob(fM.T(),.88,(.080,.078))],.0098,5); P0=push(P0,F0,folds_trunk(P0,.004,21.)); mS=CS(P0,F0,"trunk")
P1,F1=cut(P0,F0,lambda P:np.maximum.reduce([.930-P[:,2],P[:,2]-1.475,np.minimum(.066-np.hypot(P[:,2]-CA[1],P[:,1]-CA[0]),np.abs(P[:,0])-.118)])); g.cloth(P1,F1,fM,W_top,"m_under",None,.0032)
p=GP(one(W_top)); p.panel(mS,[(-34,1.400),(-14,1.420),(26,1.225),(62,1.095),(62,1.035),(-62,1.035),(-62,1.180)],"m_robe",o0=-.004,o1=.0050,b=.0018,r=.004,step=.012); p.panel(mS,[(-19,1.414),(-13,1.422),(27.5,1.226),(62,1.098),(62,1.078),(24,1.214)],"m_trim",o0=-.001,o1=.0076,b=.0012,r=.001,step=.010); g.part(p,fM)
add("Monk wrap",("top",),g,("chest","waist"),1.2); g=Garment("MonkCowl")
fMc=Fit("cowl",drape(.034,.95),lambda R:R+.026); P0,F0=remesh([trunk_blob(fMc.T(),1.10,(.108,.104))]+arm_blobs(fMc.A(),.32),.0102,7)
th_=np.arctan2(P0[:,0],-(P0[:,1]-.01)); P0=push(P0,F0,.0065*noise3(P0+P0[:,[2,2,0]]*np.array([.6,0,.9]),15,15,30,30.)+.004*np.cos(th_*11)*ss(-P0[:,2],-1.40,-1.28)); cS_,cA_=CS(P0,F0,"trunk"),CS(P0,F0,"arm",.07)
def cowlcut(P):
    x,y,z=P.T; ax=np.abs(x); fr=y<.0; h=np.where(fr,1.318-.105*np.exp(-(x/.055)**2),1.300-.085*np.exp(-(x/.07)**2)); return np.maximum.reduce([np.where(ax<.17,h-z,(h-z)*(1-ss(ax,.17,.19))-ss(ax,.17,.19)*.01),ax-.268,np.minimum(z-1.484,.115-ax)])
P1,F1=cut(P0,F0,cowlcut); g.cloth(P1,F1,fMc,W_top,"m_cowl","m_under",.0042)
fr_=[]
for i,(z,r) in enumerate(((1.462,.106),(1.474,.112),(1.487,.106),(1.498,.111),(1.510,.103),(1.521,.108),(1.528,.103),(1.522,.094),(1.500,.089),(1.470,.090))):
    fr_.append([V(((r+.0022*sin(3*a+i*1.7))*sin(a),.018-(r+.0022*sin(2*a+i))*cos(a),z-.020*max(cos(a),0)**2+.0035*sin(2*a+i*1.1))) for a in TH_])
p=GP({"Spine2":1.}); p.rings(fr_,"m_cowl",caps=(False,False)); g.part(p,fMc); p=GP(one(W_top),True); p.panel(cA_,[(-62,.246),(62,.246),(62,.256),(-62,.256)],"m_trim",o0=-.004,o1=.0032,b=.0008,r=.0005,step=.0065)
p.panel(cS_,[(26,1.408),(42,1.408),(42,1.399),(26,1.399)],"m_trim",o0=-.004,o1=.0036,b=.0009,r=.0008,step=.0065); p.panel(cS_,[(30,1.392),(38,1.392),(38,1.340),(34,1.332),(30,1.340)],"m_trim",o0=-.004,o1=.0036,b=.0009,r=.0008,step=.0065); g.part(p,fMc)
p=GP(one(W_top)); p.panel(cS_,[(8*sin(t*pi/3),1.352+.017*cos(t*pi/3)) for t in range(6)],"m_trim",o0=-.002,o1=.0050,b=.0014,r=.001,step=.009); g.part(p,fMc)
add("Monk cowl",("neck",),g,("shoulders",),2.1,hood=True)
g=Garment("MonkSkirt")
def skR(R):
    R=R+.024; R=hang(R,.95); m=ZR<.92; R[m]=R[m]+.075*np.clip(.92-ZR[m],0,None)[:,None]; w=(ZR>=.96); R[w]=R[w]-.004; return R
fK=Fit("skirt",skR); v,_=grid_blob(fK.T(),ZR,(.14,1.05),lambda th,z,r:(CT[0]+r*sin(th),CT[1]-r*cos(th),z)); P0,F0=remesh([tubes(v,len(v)//NT_)],.0105,5); th_=np.arctan2(P0[:,0],-(P0[:,1]-.01)); k_=ss(-P0[:,2],-.98,-.45)
P0=push(P0,F0,k_*(.0125*np.cos(th_*13+1.4*np.sin(P0[:,2]*5+th_))+.007*np.cos(th_*7+2)+.005*noise3(P0,12,12,3.,8.))); kS=CS(P0,F0,"trunk"); W_sk=W_skirt
P1,F1=cut(P0,F0,lambda P:np.maximum(.185-P[:,2],P[:,2]-1.030)); g.cloth(P1,F1,fK,W_sk,"m_robe","m_under",.0040)
p=GP(one(W_sk)); p.panel(kS,[(-17,1.020),(17,1.020),(15,.300),(0,.262),(-15,.300)],"m_under",o0=-.006,o1=.0085,b=.0024,r=.002,step=.014); p.panel(kS,[(-14.6,.352),(14.6,.352),(14.4,.336),(-14.4,.336)],"m_trim",o0=.004,o1=.0105,b=.0008,r=.0006,step=.012)
p.panel(kS,[(5.5*sin(t*pi/3),.420+.024*cos(t*pi/3)) for t in range(6)],"m_trim",[[(3.6*sin(t*pi/3),.420+.0155*cos(t*pi/3)) for t in range(6)]],o0=.004,o1=.0105,b=.0008,r=.0004,step=.012); g.part(p,fK)
add("Monk skirt",("bottom",),g,("pelvis","thighs","knees"),1.25); g=Garment("MonkRope")
# rope belt with tassels
p=GP(one(W_sk))
for ph in(0,pi):
    for zc,dz in((1.012,0),):
        pts=[]
        for i in range(145):
            a=2*pi*i/144; q=kS.at(a*kS.R if a<=pi else (a-2*pi)*kS.R,zc,.0095); d=V((q.x,q.y-.01,0)).normalized(); b_=a*26+ph; pts.append(q+d*(.0052*cos(b_))+V((0,0,.0052*sin(b_)+.006*cos(a))))
        p.tube(pts,.0056,"m_rope",7,1,smooth=False)
for a,l in((22,.250),(30,.200)):
    c=kS.at(radians(a)*kS.R,1.010,.018); e=[kS.at(radians(a)*kS.R,1.010-l*t,.0135+.003*(1-t)) for t in(0,.25,.5,.75,1)]; p.tube([c]+e[1:],.0050,"m_rope",8,4); q=e[-1]; p.lathe(T(q+V((0,0,.004)),(0,0,-1)),[(0,0),(.0085,.002),(.0095,.010),(.0068,.016),(.0105,.028),(.0125,.066),(0,.064)],"m_trim",16,.002)
q=kS.at(radians(26)*kS.R,1.012,.018); p.ball(q,.0145,"m_rope",16); g.part(p,fK)
add("Monk rope belt",("waist",),g,(),1.4)
