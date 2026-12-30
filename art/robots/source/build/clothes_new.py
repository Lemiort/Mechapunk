
# ================= NEW FABRICS =================
def bsdf(m): return next(n for n in m.node_tree.nodes if n.type=="BSDF_PRINCIPLED")
def glow(name,col,e=3.):
    m=fabric(name,col,.4,"weave",4.,.1,0.,.1); b=bsdf(m); b.inputs["Emission Color"].default_value=(*col,1); b.inputs["Emission Strength"].default_value=e; return m
def see(m):
    try: m.surface_render_method='BLENDED'
    except Exception: pass
    m.use_backface_culling=False; return m
def pvc(name,col,alpha):
    m=fabric(name,col,.10,"leather",.7,.1,0.,.12); b=bsdf(m); nt=m.node_tree; L=nt.links.new
    lw=nt.nodes.new("ShaderNodeLayerWeight"); lw.inputs["Blend"].default_value=.32; mr=nt.nodes.new("ShaderNodeMapRange"); mr.inputs["To Min"].default_value=alpha; mr.inputs["To Max"].default_value=min(1.,alpha*3+.30); L(lw.outputs["Facing"],mr.inputs["Value"]); L(mr.outputs[0],b.inputs["Alpha"]); return see(m)
_a=(_U+_Vv)%64; _b=(_U-_Vv)%64; _net=((_a<9)|(_b<9)).astype(float)
def netting(name,col):
    m=fabric(name,col,.6,"weave",5.,.2,0.,.2); nt=m.node_tree; t=nt.nodes.new("ShaderNodeTexImage"); t.image=image("Cloth_Net",np.repeat(_net[...,None],3,-1),True); uv=next(n for n in nt.nodes if n.type=="UVMAP"); nt.links.new(uv.outputs[0],t.inputs[0]); nt.links.new(t.outputs[0],bsdf(m).inputs["Alpha"])
    try: m.surface_render_method='DITHERED'
    except Exception: pass
    return m
mats.update(n_pink=glow("NeonPink",(1.,.035,.30),4.),n_cyan=glow("NeonCyan",(.0,.62,1.),4.),n_violet=glow("NeonViolet",(.33,.04,1.),4.),
 k_black=fabric("LatexBlack",(.010,.010,.013),.24,"leather",1.2,.3,0.,.15),k_syn=fabric("Synthetic",(.016,.013,.026),.38,"weave",3.,.35,.02,.35),k_quilt=fabric("SyntheticPanel",(.030,.024,.048),.45,"weave",2.,.3,.02,.5),k_strap=fabric("Strap",(.012,.011,.012),.55,"twill",5.,.3,.02),
 q_satin=fabric("SatinCrimson",(.215,.003,.018),.30,"weave",6.,.22,.02,.12),q_line=fabric("SatinLining",(.05,.004,.010),.5,"weave",5.,.2,0.),c_pink=fabric("KnitPink",(.60,.055,.20),.80,"knit",5.,.25,.08),
 s_stock=fabric("Stocking",(.011,.010,.013),.55,"knit",9.,.2,.15,.35),s_net=netting("Fishnet",(.010,.010,.012)),p_plaid=fabric("SkirtBlack",(.0075,.0065,.0115),.62,"twill",4.,.25,0.),g_night=fabric("GownNight",(.034,.008,.110),.25,"weave",5.,.55,.03,.30,.60),
 u_suit=fabric("Bodysuit",(.012,.014,.020),.40,"knit",7.,.25,0.,.40),u_panel=fabric("BodysuitPanel",(.040,.043,.055),.34,"leather",1.6,.2,0.,.2),t_tech=fabric("Techwear",(.018,.020,.021),.70,"weave",3.,.35,.03),t_plate=fabric("TechPlate",(.035,.037,.040),.42,"leather",1.6,.2,0.,.2),
 r_pvc=pvc("ClearPVC",(.42,.70,.88),.025),r_edge=glow("RainEdge",(1.,.05,.35),1.6),v_glass=pvc("VisorGlass",(.0,.45,.8),.45),w_boot=fabric("BootLeather",(.013,.012,.014),.30,"leather",1.8,.3,0.,.3),w_sole=fabric("BootSole",(.030,.028,.032),.7,"leather",2.,.2,0.))
b_=bsdf(mats["v_glass"]); b_.inputs["Emission Color"].default_value=(0.,.62,1.,1.); b_.inputs["Emission Strength"].default_value=1.1
# ================= HELPERS =================
F360=list(range(-181,182,4))
def band(S,fz,w,a0=-181,a1=181,st=4):
    """strip along the top line fz(angle), w wide"""
    A=list(np.arange(a0,a1,st))+[a1]; return [(float(a),fz(a)) for a in A]+[(float(a),fz(a)-w) for a in reversed(A)]
def strip(pts,w):
    """polyline (angle, height) to a ribbon; w in degrees of the surface it is drawn on, about 1 deg = 2.2 mm"""
    q=[V((a/57.3*.13,z)) for a,z in pts]; l=[];r=[]
    for i,p in enumerate(q):
        d=(q[min(i+1,len(q)-1)]-q[max(i-1,0)]).normalized(); n=V((-d.y,d.x))*(w*.13/57.3/2); l.append(p+n); r.append(p-n)
    return [(p.x/.13*57.3,p.y) for p in l+r[::-1]]
def star(a,z,r,n=5,k=.45,R=.13): return [(a+(r if i%2==0 else r*k)*sin(pi*i/n)/R*57.3,z+(r if i%2==0 else r*k)*cos(pi*i/n)) for i in range(2*n)]
def body(fit,z0=None,neck=(.080,.078),arms=None,legs=None,vox=.0095,it=5,x0=.12,z1=.905,amp=.0,seed=3.,extra=()):
    bl=list(extra)+([trunk_blob(fit.T(),z0,neck)] if z0 else [])+(arm_blobs(fit.A(),arms,x0) if arms else [])+(leg_blobs(fit.L(),legs,z1) if legs else [])
    P,F=remesh(bl,vox,it); return (push(P,F,folds_trunk(P,amp,seed)) if amp else P),F
def cuts(P,F,*fs):
    for f in fs: P,F=cut(P,F,f)
    return P,F
ang=lambda P:np.degrees(np.arctan2(P[:,0]-CT[0],-(P[:,1]-CT[1])))
EDGE=dict(o0=-.002,o1=.0026,b=.0007,r=.0005)
# ================= CROP TOP =================
g=Garment("CropTop"); f_=Fit("crop",lambda R:R+.0075); P0,F0=body(f_,1.02,(.077,.076)); S_=CS(P0,F0,"trunk")
def crop(P):
    x,y,z=P.T; ax=np.abs(x); key=np.where(y<0,.02*(1-np.hypot(x/.024,(z-1.372)/.036)),-1.); return np.maximum.reduce([1.150-z,z-1.500,np.where(z>1.245,ax-(.068+.115*ss(-z,-1.400,-1.250)**1.4),-1.),key])
P1,F1=cuts(P0,F0,crop); g.cloth(P1,F1,f_,W_top,"c_pink","k_syn",.0026); p=GP(one(W_top))
p.panel(S_,band(S_,lambda a:1.168,.017),"k_syn",step=.010,**EDGE); p.panel(S_,band(S_,lambda a:1.178,.0045),"n_cyan",step=.009,**EDGE); g.part(p,f_)
p=GP(one(W_top)); p.panel(COL,[(a,1.500) for a in F360]+[(a,1.474) for a in reversed(F360)],"k_syn",o0=.000,o1=.0040,b=.0010,r=.0005,step=.010); g.part(p,f_)
add("Halter crop top",("under",),g,("chest",),.5,False,("chest","waist"))
# ================= CORSET =================
g=Garment("Corset"); f_=Fit("corset",lambda R:R+.0135); P0,F0=body(f_,.93,(.09,.09)); S_=CS(P0,F0,"trunk")
ctop=lambda a:1.238+.022*np.exp(-((np.abs(a)-30)/22.)**2)-.012*np.clip((np.abs(a)-90)/90,0,1); cbot=lambda a:1.016-.038*np.exp(-(np.asarray(a)/18.)**2)-.006*np.clip((np.abs(a)-120)/60,0,1)
P1,F1=cuts(P0,F0,lambda P:np.maximum(P[:,2]-ctop(ang(P)),cbot(ang(P))-P[:,2])); g.cloth(P1,F1,f_,W_top,"k_black","q_line",.0036)
p=GP(one(W_top),True)
for a in(24,46,70,95,122,148): p.panel(S_,[(a-1.5,float(ctop(a))-.012),(a+1.5,float(ctop(a))-.012),(a*.96+1.5,float(cbot(a))+.012),(a*.96-1.5,float(cbot(a))+.012)],"k_strap",o0=-.001,o1=.0036,b=.0012,r=.001,step=.010)
g.part(p,f_); p=GP(one(W_top)); p.panel(S_,band(S_,ctop,.0065),"q_satin",step=.009,**EDGE); p.panel(S_,[(a,z+.0065) for a,z in band(S_,cbot,.0065)],"q_satin",step=.009,**EDGE)
p.panel(S_,[(-4.5,1.222),(4.5,1.222),(4.0,1.000),(-4.0,1.000)],"k_strap",o0=-.001,o1=.0042,b=.0010,r=.002,step=.010)
for z in(1.205,1.160,1.115,1.070,1.025): p.panel(S_,[(-7.5,z+.006),(7.5,z+.006),(7.5,z-.006),(-7.5,z-.006)],"brass",[[(-2.2,z+.0025),(2.2,z+.0025),(2.2,z-.0025),(-2.2,z-.0025)]],o0=.002,o1=.0078,b=.0010,r=.002,step=.008)
zz=np.linspace(1.215,1.025,9)
for sg in(1,-1): p.tube([S_.at(radians(180+sg*(9 if i%2 else -9))*S_.R,float(z),.0046) for i,z in enumerate(zz)],.0019,"q_satin",6,3)
g.part(p,f_); add("Corset",("waist",),g,("waist",),1.4,False,("chest","waist"))
# ================= PLEATED SKIRT =================
g=Garment("PleatedSkirt")
def mini(R): R=hang(R+.0105,.945); m=ZR<.95; R[m]=R[m]+.40*(.95-ZR[m])[:,None]; return R
f_=Fit("mini",mini); v,_=grid_blob(f_.T(),ZR,(.66,1.06),lambda th,z,r:(CT[0]+r*sin(th),CT[1]-r*cos(th),z)); P0,F0=remesh([tubes(v,len(v)//NT_)],.0088,3)
th_=np.arctan2(P0[:,0],-(P0[:,1]-CT[1])); sw=.5+.5*np.cos(th_*20); P0=push(P0,F0,ss(-P0[:,2],-1.0,-.82)*.021*(sw-.40)); S_=CS(P0,F0,"trunk"); W_mini=lambda P:W_top(P,.88,.06)
P1,F1=cuts(P0,F0,lambda P:np.maximum(.745-P[:,2],P[:,2]-1.036)); g.cloth(P1,F1,f_,W_mini,"p_plaid","q_line",.0028)
p=GP(one(W_mini)); p.panel(S_,band(S_,lambda a:1.036,.026),"k_strap",o0=-.002,o1=.0040,b=.0010,r=.0005,step=.010); p.panel(S_,band(S_,lambda a:.776,.0060,st=2),"n_pink",o0=-.003,o1=.0024,b=.0006,r=.0002,step=.0065); p.panel(S_,band(S_,lambda a:.764,.0025,st=2),"n_pink",o0=-.003,o1=.0022,b=.0004,r=.0002,step=.0065); g.part(p,f_)
add("Pleated mini skirt",("bottom",),g,("pelvis",),1.2,False,("pelvis","waist"))
# ================= STOCKINGS =================
f_=Fit("stk",None,None,lambda R:R+.0055); PL,FL=body(f_,legs=.07,z1=.80,vox=.0088,it=4); L_=CS(PL,FL,"leg",.075); P1,F1=cuts(PL,FL,lambda P:np.maximum(P[:,2]-.742,.100-P[:,2]))
g=Garment("Stockings"); g.cloth(P1,F1,f_,W_pants,"s_stock",None,.0022); p=GP(one(W_pants),True); p.panel(L_,band(L_,lambda a:.744,.030),"k_syn",o0=-.003,o1=.0030,b=.0010,r=.0005,step=.010)
p.panel(L_,band(L_,lambda a:.708,.0042),"n_pink",o0=-.003,o1=.0024,b=.0006,r=.0002,step=.008); p.panel(L_,band(L_,lambda a:.700,.0042),"n_pink",o0=-.003,o1=.0024,b=.0006,r=.0002,step=.008); g.part(p,f_)
add("Thigh-high stockings",("legs",),g,("knees","shins"),.4,True)
def leguv(q):
    a=[atan2(abs(v[0])-CLG[0],-(v[1]-CLG[1])) for v in q]; 
    if max(a)-min(a)>pi: a=[x+2*pi if x<0 else x for x in a]
    return [(x*.0796,v[2]) for x,v in zip(a,q)]
g=Garment("Fishnets"); f2=Fit("net",None,None,lambda R:R+.0040); P2,F2=body(f2,legs=.07,z1=.80,vox=.0088,it=4); P2,F2=cuts(P2,F2,lambda P:np.maximum(P[:,2]-.760,.100-P[:,2])); g.cloth(P2,F2,f2,W_pants,"s_net",None,.0014,hem=False,uvf=leguv)
p=GP(one(W_pants),True); p.panel(L_,band(L_,lambda a:.764,.016),"k_black",o0=-.004,o1=.0014,b=.0008,r=.0005,step=.010); g.part(p,f2); add("Fishnet stockings",("legs",),g,("knees","shins"),.35,False,("thighs","knees","shins"))
# ================= QIPAO =================
g=Garment("NeonQipao")
f_=Fit("qipao",lambda R:hang(R+.0090,.945)); P0,F0=body(f_,.40,(.076,.075),vox=.0098,amp=.0018,seed=31.); S_=CS(P0,F0,"trunk"); slit=lambda z:np.clip((.800-z)*.17,0,1)
def qcut(P):
    x,y,z=P.T; ax=np.abs(x); return np.maximum.reduce([.470-z,z-1.500,np.minimum(.076-np.hypot(z-CA[1],y-CA[0]),ax-.106),np.minimum(slit(z)-np.abs(y-CT[1]),ax-.07)])
P1,F1=cuts(P0,F0,qcut); g.cloth(P1,F1,f_,W_skirt,"q_satin","q_line",.0030); p=GP(one(W_skirt),True)
sa=lambda z:degrees(asin(min(.95,float(slit(z))/.176)))
for c0,s0 in((90,-1),(90,1)):
    zs=list(np.linspace(.482,.795,16)); p.panel(S_,[(c0+s0*(sa(z)+1.0),z) for z in zs]+[(c0+s0*(sa(z)+3.4),z) for z in reversed(zs)],"n_cyan",o0=-.002,o1=.0026,b=.0007,r=.0002,step=.009)
e_=90-sa(.48)-1.0; p.panel(S_,band(S_,lambda a:.4830,.0070,0,e_),"n_cyan",step=.009,**EDGE); p.panel(S_,band(S_,lambda a:.4830,.0070,180-e_,181),"n_cyan",step=.009,**EDGE)
p.panel(COL,[(5,1.474),(181,1.476),(181,1.533),(24,1.530),(9,1.516)],"q_satin",o0=0,o1=.0038,b=.0012,r=.004,step=.010); p.panel(COL,[(9,1.5165),(24,1.5305),(181,1.5335),(181,1.5290),(25,1.5260),(11,1.5125)],"n_cyan",o0=.001,o1=.0054,b=.0008,r=.0005,step=.009); g.part(p,f_)
p=GP(one(W_skirt)); D_=[(1.,1.482),(8.,1.440),(24.,1.400),(42.,1.372),(58.,1.335),(72.,1.290)]; p.panel(S_,strip(D_,3.),"n_cyan",step=.008,**EDGE)
for a,z in((4.5,1.462),(24.,1.400),(50.,1.353)): p.panel(S_,[(a-7,z+.004),(a+7,z+.004),(a+7,z-.004),(a-7,z-.004)],"brass",o0=.001,o1=.0056,b=.0014,r=.003,step=.008); q=S_.at(radians(a)*S_.R,z,.0062); p.ball(q,.0062,"brass",16)
# circuit blossom climbing from the hem to the chest
for L__ in([(-30,.520),(-30,.640),(-16,.690),(-16,.800),(-34,.860),(-34,.985)],[(-16,.745),(-2,.795),(-2,.860)],[(-30,.590),(-44,.630),(-44,.700)],[(-34,.925),(-20,.965),(-20,1.05),(-30,1.09),(-30,1.18)],[(-30,1.13),(-46,1.175),(-46,1.24)]): p.panel(S_,strip(L__,1.5),"brass",o0=-.002,o1=.0018,b=.0005,r=.0003,step=.009)
for a,z,r_ in((-2,.876,.021),(-44,.716,.018),(-34,1.004,.0),(-30,1.200,.020),(-46,1.258,.015),(-30,.508,.012)):
    if r_: p.panel(S_,star(a,z,r_,6,.52),"n_pink",[[(a+r_*.22*cos(t*pi/4)/.13*57.3,z+r_*.22*sin(t*pi/4)) for t in range(8)]],o0=-.002,o1=.0026,b=.0006,r=.001,step=.007)
g.part(p,f_); add("Neon qipao",("top","neck","bottom"),g,("chest","waist","pelvis"),1.2,True,("shoulders",))
# ================= EVENING GOWN =================
g=Garment("EveningGown")
def gown(R): R=hang(R+.0090,.945); m=ZR<.62; R[m]=R[m]+.95*(.62-ZR[m])[:,None]**1.7; return R
f_=Fit("gown",gown); P0,F0=body(f_,.06,(.085,.082),vox=.0108,amp=.0015,seed=41.); th_=np.arctan2(P0[:,0],-(P0[:,1]-CT[1])); k_=ss(-P0[:,2],-.62,-.20); P0=push(P0,F0,k_*(.011*np.cos(th_*11+1.2*np.sin(P0[:,2]*6))+.006*np.cos(th_*6+1))); S_=CS(P0,F0,"trunk")
gtop=lambda a:1.205+(.125+.026*np.exp(-((np.abs(a)-32)/20.)**2))*ss(np.cos(np.radians(a)),-.35,.35)
def gcut(P):
    z=P[:,2]; a=ang(P); return np.maximum.reduce([z-gtop(a),.090-z,(np.clip((.745-z)*34,0,24)-np.abs(a-34))*.003])
P1,F1=cuts(P0,F0,gcut); g.cloth(P1,F1,f_,W_skirt,"g_night","q_line",.0030); p=GP(one(W_skirt)); p.panel(S_,band(S_,gtop,.0075),"brass",step=.009,**EDGE)
p.panel(S_,strip([(-62,1.120),(-30,1.085),(0,1.062),(34,1.030),(62,.985)],7.),"brass",o0=-.002,o1=.0040,b=.0012,r=.001,step=.009); p.panel(S_,star(34,1.030,.026,8,.55),"brass",o0=.002,o1=.0085,b=.0016,r=.001,step=.008); p.panel(S_,[(34+.009*cos(t*pi/6)/.13*57.3,1.030+.009*sin(t*pi/6)) for t in range(12)],"n_violet",o0=.006,o1=.0115,b=.0014,r=.0,step=.008)
for s0 in(-1,1):
    zs=list(np.linspace(.098,.735,22)); h_=lambda z:min(24,(.745-z)*34); p.panel(S_,[(34+s0*(h_(z)+1.),z) for z in zs]+[(34+s0*(h_(z)+2.6),z) for z in reversed(zs)],"brass",o0=-.002,o1=.0026,b=.0007,r=.0002,step=.009)
g.part(p,f_); add("Evening gown",("under","top","bottom"),g,("pelvis",),1.3,False,("chest","waist","pelvis"))
# ================= OPERA GLOVES, CHOKER =================
g=Garment("OperaGloves"); f_=Fit("glove",None,lambda R:R+.0058); P0,F0=body(f_,arms=.755,x0=.28,vox=.0078,it=4); P0=push(P0,F0,.0028*noise3(P0,50,14,14,51.)*(np.exp(-((np.abs(P0[:,0])-.485)/.05)**2)+.25)); A_=CS(P0,F0,"arm",.052)
P1,F1=cuts(P0,F0,lambda P:np.maximum(.340-np.abs(P[:,0]),np.abs(P[:,0])-.732)); g.cloth(P1,F1,f_,W_top,"k_black",None,.0020); p=GP(one(W_top),True)
p.panel(A_,[(a,.346) for a in F360]+[(a,.339) for a in reversed(F360)],"n_pink",o0=-.002,o1=.0026,b=.0007,r=.0002,step=.008); p.panel(A_,[(-1.6,.715),(1.6,.715),(1.6,.500),(-1.6,.500)],"n_pink",o0=-.002,o1=.0020,b=.0005,r=.0008,step=.008); g.part(p,f_)
add("Opera gloves",("gloves",),g,("forearms",),.4,True)
g=Garment("Choker"); CK=Loft([(1.49,0,.012,.0685,.066,.068),(1.55,0,.012,.0665,.064,.066)],2.,.07); p=GP({"Neck":1.}); p.panel(CK,[(a,1.531) for a in F360]+[(a,1.512) for a in reversed(F360)],"k_black",o0=-.0012,o1=.0022,b=.0008,r=.0003,step=.009)
p.panel(CK,[(10*sin(t*pi/3),1.5195+.0135*cos(t*pi/3)) for t in range(6)],"steel",[[(6.2*sin(t*pi/3),1.5195+.0084*cos(t*pi/3)) for t in range(6)]],o0=.001,o1=.0060,b=.0010,r=.0006,step=.008); p.panel(CK,[(5.8*sin(t*pi/3),1.5195+.0080*cos(t*pi/3)) for t in range(6)],"n_pink",o0=.001,o1=.0040,b=.0008,r=.0004,step=.008); g.part(p,NOFIT)
add("Glow choker",("neck",),g,(),.6)
# ================= PLATFORM BOOTS =================
g=Garment("PlatformBoots"); f_=Fit("boot",None,None,lambda R:np.maximum(R+.0105,.060)); hb=lambda y:np.interp(y,[-.19,-.17,-.13,-.09,-.05,0,.05,.09],[.052,.068,.076,.084,.105,.125,.125,.108])
v=[]; ys=np.linspace(-.183,.093,40)
for y in ys:
    w=float(foot_w(y,.005)); t=float(hb(y))
    for j in range(28): a=2*pi*j/28; c_,s_=cos(a),sin(a); v.append((.101+w*np.sign(c_)*abs(c_)**.8,y,.014+(t-.014)*s_**.75 if s_>0 else .014+.004*s_))
b=tubes(v,40); P0,F0=remesh([b,([(-x,y,z) for x,y,z in b[0]],b[1])]+leg_blobs(f_.L(),.07,.47),.0068,5); P0=push(P0,F0,.0030*noise3(P0,14,14,40,61.)*np.exp(-((P0[:,2]-.150)/.045)**2)); B_=CS(P0,F0,"leg",.068); bB=BVHTree.FromPolygons([tuple(q) for q in P0],F0)
def W_boot(P):
    x,y,z=np.asarray(P,float).reshape(-1,3).T; t=ss(-y,.060,.100)*(z<.09); l=ss(z,.090,.165); d={}
    for n,m in(("Left",x>=0),("Right",x<0)): d[n+"ToeBase"]=t*m; d[n+"Leg"]=l*(1-t)*m; d[n+"Foot"]=(1-t)*(1-l)*m
    return d
P1,F1=cuts(P0,F0,lambda P:P[:,2]-.425-.02*np.clip(-P[:,1]/.06,-1,1)); g.cloth(P1,F1,f_,W_boot,"w_boot","q_line",.0036); p=GP(one(W_boot),True)
p.prism(Matrix.Translation((0,0,-.002)),outline(.0100),.044,"w_sole",.0040,.002); p.prism(Matrix.Translation((0,0,.017)),outline(.0112),.0070,"n_pink",.0010,.002); p.prism(Matrix.Translation((0,0,-.003)),outline(.0125,-.2,-.05),.012,"k_strap",.0012,.002); p.prism(Matrix.Translation((0,0,-.003)),outline(.0125,.020,.2),.012,"k_strap",.0012,.002)
for z in(.185,.262,.339):
    p.panel(B_,band(B_,lambda a:z+.009,.018),"k_strap",o0=-.003,o1=.0046,b=.0012,r=.0004,step=.010); p.panel(B_,[(38,z+.014),(66,z+.014),(66,z-.014),(38,z-.014)],"steel",[[(45,z+.008),(59,z+.008),(59,z-.008),(45,z-.008)]],o0=.002,o1=.0090,b=.0014,r=.003,step=.008)
p.panel(B_,[(-3.5,.415),(3.5,.415),(3.5,.150),(-3.5,.150)],"k_syn",o0=-.002,o1=.0022,b=.0008,r=.001,step=.010)
for y,w in((-.050,.022),(-.066,.023),(-.082,.024)): p.tube([bB.ray_cast(V((.101+x,y,.3)),V((0,0,-1)))[0]+V((0,0,.0016)) for x in np.linspace(-w,w,7)],.0027,"k_strap",6,3)
g.part(p,f_); add("Platform boots",("feet",),g,("feet",),1.1,True)
# ================= NEON BOMBER =================
g=Garment("NeonBomber")
def bom(R): R=drape(.034,.90)(R); k=ss(-ZR,-1.150,-1.105)[:,None]; return R*(1-.13*k)
def bomA(R): x=XR[:,None]; return R+.022+.010*np.exp(-((x-.36)/.10)**2)+.012*np.exp(-((x-.60)/.06)**2)-.012*ss(x,.63,.70)
f_=Fit("bomber",bom,bomA); P0,F0=body(f_,1.02,(.098,.094),arms=.735,vox=.0102,it=6); P0=push(P0,F0,folds_arm(P0,.0065,.485)+folds_trunk(P0,.003,71.)); S_,A_=CS(P0,F0,"trunk"),CS(P0,F0,"arm",.07)
opn=lambda P:np.minimum(np.interp(P[:,2],[1.05,1.30,1.45,1.52],[.075,.072,.068,.066])-np.abs(P[:,0]),-P[:,1]-.015)
P1,F1=cuts(P0,F0,lambda P:1.085-P[:,2],lambda P:P[:,2]-1.496,arm_cut(.700),opn); g.cloth(P1,F1,f_,W_top,"k_syn","k_strap",.0040); p=GP(one(W_top),True)
za=lambda z:degrees(asin(min(.9,.079/max(.08,float(np.interp(z,[1.09,1.2,1.3,1.4],[.125,.150,.165,.165]))))))
p.panel(S_,band(S_,lambda a:1.128,.041,za(1.1),181),"k_strap",o0=-.003,o1=.0040,b=.0016,r=.001,step=.010); p.panel(S_,band(S_,lambda a:1.138,.0050,za(1.13),181),"n_cyan",step=.009,**EDGE)
p.panel(A_,[(a,.655) for a in F360]+[(a,.698) for a in reversed(F360)],"k_strap",o0=-.003,o1=.0038,b=.0014,r=.0005,step=.010); p.panel(A_,[(a,.644) for a in F360]+[(a,.649) for a in reversed(F360)],"n_cyan",o0=-.002,o1=.0026,b=.0007,r=.0002,step=.008)
p.panel(A_,[(-3.,.215),(3.,.215),(3.,.625),(-3.,.625)],"n_pink",o0=-.003,o1=.0030,b=.0008,r=.0006,step=.0075)
p.panel(A_,[(-66,.190),(66,.190),(60,.300),(-60,.300)],"k_quilt",[[(-9,.196),(9,.196),(9,.294),(-9,.294)]],o0=-.003,o1=.0062,b=.0022,r=.008,step=.011)
for i in range(3): p.panel(A_,[(28,.345+.030*i),(74,.345+.030*i),(74,.363+.030*i),(28,.363+.030*i)],"k_quilt",o0=-.003,o1=.0056,b=.0022,r=.005,step=.010)
p.panel(S_,[(42,1.262),(66,1.284),(66,1.272),(42,1.250)],"steel",o0=-.002,o1=.0040,b=.0010,r=.001,step=.009)
BC=Loft([(1.455,0,.014,.118,.112,.112),(1.485,0,.016,.103,.100,.102),(1.520,0,.018,.108,.106,.112),(1.575,0,.022,.122,.122,.126),(1.610,0,.024,.128,.130,.132)],2.1,.11)
p.panel(BC,[(38,1.474),(90,1.476),(181,1.478),(181,1.572),(110,1.576),(62,1.578),(42,1.560)],"k_syn",o0=-.003,o1=.0035,b=.0018,r=.006,step=.011); p.panel(BC,[(44,1.486),(181,1.488),(181,1.564),(110,1.568),(63,1.570),(47,1.554)],"n_cyan",o0=-.0046,o1=-.0024,b=.0006,r=.004,step=.012)
p.panel(BC,[(42.5,1.5565),(62,1.5745),(110,1.5725),(181,1.5685),(181,1.5735),(110,1.5775),(62,1.5795),(41,1.5600)],"n_cyan",o0=-.0035,o1=.0045,b=.0008,r=.0005,step=.009); g.part(p,f_)
p=GP(one(W_top)); hx=lambda r:[(180+r*sin(t*pi/3)/.13*57.3,1.300+r*cos(t*pi/3)) for t in range(6)]; p.panel(S_,hx(.066),"n_pink",[hx(.059)],o0=-.003,o1=.0032,b=.0008,r=.001,step=.009); p.panel(S_,hx(.052),"k_quilt",o0=-.003,o1=.0050,b=.0018,r=.002,step=.010)
for L__ in([(180,1.262),(180,1.338)],[(180,1.300),(191,1.320),(191,1.332)],[(180,1.290),(169,1.310),(169,1.332)],[(172,1.262),(188,1.262)]): p.panel(S_,strip(L__,2.2),"n_cyan",o0=.002,o1=.0066,b=.0006,r=.0004,step=.008)
g.part(p,f_); add("Neon bomber jacket",("outer",),g,("shoulders","upperarms","forearms"),2.4,True,collar=True)
# ================= CLEAR RAINCOAT =================
g=Garment("ClearRaincoat")
def rain(R): R=hang(drape(.046,.92,1.27,.97)(R),.98); d=np.clip(.98-ZR,0,None)[:,None]; m=ZR<.98; R[m]=R[m]+.16*d[m]; return R
f_=Fit("rain",rain,lambda R:R+.034); P0,F0=body(f_,.44,(.104,.100),arms=.720,vox=.0118,it=7); z_=P0[:,2]; th_=np.arctan2(P0[:,0],-(P0[:,1]-.01)); P0=push(P0,F0,folds_arm(P0,.007,.48)+folds_trunk(P0,.003,81.)+ss(-z_,-1.,-.5)*.008*np.cos(th_*8+2*np.sin(z_*6))); S_,A_=CS(P0,F0,"trunk"),CS(P0,F0,"arm",.08)
ro=lambda z:np.interp(z,[.44,.95,1.30,1.45,1.52],[.105,.060,.050,.060,.064]); P1,F1=cuts(P0,F0,lambda P:.510-P[:,2],lambda P:P[:,2]-1.496,arm_cut(.680),lambda P:np.minimum(ro(P[:,2])-np.abs(P[:,0]),-P[:,1]-.015)); W_rain=lambda P:W_top(P,.90,.03,.3)
g.cloth(P1,F1,f_,W_rain,"r_pvc",None,.0016,hem=False); p=GP(one(W_rain),True)
rr=lambda z:float((f_.T()[row(ZR,z)])[NT_//2]); a0=lambda z:degrees(asin(min(.9,(float(ro(z))+.004)/max(rr(z),.09)))); p.panel(S_,band(S_,lambda a:.522,.012,a0(.52),181),"r_edge",step=.011,**EDGE)
zs=list(np.linspace(.525,1.440,34)); p.panel(S_,[(a0(z),z) for z in zs]+[(a0(z)+3.2,z) for z in reversed(zs)],"r_edge",o0=-.003,o1=.0030,b=.0007,r=.0002,step=.010); p.panel(A_,[(a,.668) for a in F360]+[(a,.680) for a in reversed(F360)],"r_edge",o0=-.003,o1=.0028,b=.0008,r=.0003,step=.010)
p.panel(BC,[(40,1.474),(90,1.476),(181,1.478),(181,1.552),(110,1.556),(62,1.556),(44,1.540)],"r_pvc",o0=.004,o1=.0062,b=.0010,r=.006,step=.012); p.panel(BC,[(43,1.538),(62,1.554),(110,1.554),(181,1.550),(181,1.556),(110,1.560),(61,1.560),(41,1.543)],"r_edge",o0=.003,o1=.0072,b=.0008,r=.0005,step=.010)
g.part(p,f_); add("Clear raincoat",("outer",),g,(),3.,False,collar=True)
# ================= TECHWEAR TROUSERS =================
g=Garment("TechTrousers"); f_=Fit("tech",drape(.0115),None,straight(.0125,(.95,.72))); P1,F1,tS,tL=pants(f_,.110,1.020,fold=.0040); g.cloth(P1,F1,f_,W_pants,"t_tech",None,.0034); p=GP(one(W_pants),True)
p.panel(tS,[(0,1.022),(181,1.022),(181,.988),(0,.988)],"k_strap",o0=-.003,o1=.0042,b=.0012,r=.0005,step=.011); p.panel(tL,[(-42,.590),(42,.590),(48,.520),(34,.430),(-34,.430),(-48,.520)],"t_plate",[[(-20,.548),(20,.548),(16,.500),(-16,.500)]],o0=-.004,o1=.0080,b=.0030,r=.008,step=.011); p.panel(tL,[(-19,.546),(19,.546),(15,.502),(-15,.502)],"k_strap",o0=-.003,o1=.0040,b=.0010,r=.004,step=.010)
p.panel(tL,[(52,.800),(112,.800),(112,.650),(52,.650)],"t_tech",o0=-.004,o1=.0120,b=.0032,r=.006,step=.012); p.panel(tL,[(50,.806),(114,.806),(114,.762),(50,.762)],"t_plate",o0=.004,o1=.0155,b=.0020,r=.005,step=.012); p.panel(tL,[(78,.782),(86,.782),(86,.744),(78,.744)],"n_cyan",o0=.010,o1=.0178,b=.0008,r=.001,step=.010)
for z in(.625,.345,.215): p.panel(tL,band(tL,lambda a:z+.008,.016),"k_strap",o0=-.004,o1=.0050,b=.0012,r=.0004,step=.010)
p.panel(tL,[(88,.405),(92,.405),(92,.130),(88,.130)],"n_cyan",o0=-.003,o1=.0056,b=.0007,r=.0006,step=.009)
q0=tS.at(radians(62)*tS.R,1.000,.008); p.tube([q0,q0+V((.012,-.018,-.110)),q0+V((.030,-.020,-.200)),q0+V((.034,.010,-.235)),q0+V((.030,.045,-.200)),tS.at(radians(118)*tS.R,1.000,.008)+V((.018,.008,-.100)),tS.at(radians(118)*tS.R,1.000,.008)],.0068,"k_strap",8,5,flat=.28,nrm=lambda p_:V((1,0,.05)))
g.part(p,f_); add("Techwear trousers",("bottom",),g,("pelvis","thighs","knees","shins"),1.,True)
# ================= BODYSUIT (a real one-piece) =================
g=Garment("NetrunnerSuit"); u=lambda R:R+.0070; f_=Fit("suit",u,u,u); P0,F0=body(f_,.855,(.074,.073),arms=.755,legs=.07,vox=.0106,it=4); S_,A_,L_=CS(P0,F0,"trunk"),CS(P0,F0,"arm",.055),CS(P0,F0,"leg",.075)
def W_suit(P):
    P=np.asarray(P,float).reshape(-1,3); a,b=W_top(P),W_pants(P); k=(P[:,2]>1.08)*1.; return {n:a.get(n,0*k)*k+b.get(n,0*k)*(1-k) for n in set(a)|set(b)}
P1,F1=cuts(P0,F0,lambda P:P[:,2]-1.505,lambda P:np.abs(P[:,0])-.730,lambda P:.102-P[:,2]); g.cloth(P1,F1,f_,W_suit,"u_suit",None,.0026); p=GP(one(W_suit),True); N_=dict(o0=-.003,o1=.0024,b=.0006,r=.0005,step=.0085)
p.panel(COL,[(0,1.472),(181,1.476),(181,1.530),(30,1.528),(0,1.518)],"u_panel",o0=-.001,o1=.0036,b=.0012,r=.0008,step=.010)
p.panel(S_,strip([(20,1.450),(30,1.370),(52,1.300),(58,1.200),(40,1.110),(40,1.030)],2.0),"n_violet",**N_); p.panel(S_,strip([(150,1.440),(140,1.300),(128,1.180),(140,1.060)],2.0),"n_violet",**N_)
p.panel(S_,[(6,1.400),(26,1.345),(44,1.290),(44,1.215),(20,1.190),(6,1.205)],"u_panel",o0=-.004,o1=.0044,b=.0022,r=.006,step=.011); p.panel(S_,[(66,1.180),(112,1.180),(104,1.060),(74,1.060)],"u_panel",o0=-.004,o1=.0040,b=.0020,r=.008,step=.011)
p.panel(A_,[(-2.2,.210),(2.2,.210),(2.2,.705),(-2.2,.705)],"n_violet",**N_); p.panel(A_,[(-62,.520),(-14,.520),(-14,.660),(-50,.690)],"u_panel",o0=-.004,o1=.0040,b=.0018,r=.006,step=.010); p.panel(A_,[(14,.520),(62,.520),(50,.690),(14,.660)],"u_panel",o0=-.004,o1=.0040,b=.0018,r=.006,step=.010)
p.panel(L_,strip([(88,.840),(88,.640),(60,.560),(60,.450),(88,.380),(88,.140)],3.2),"n_violet",**N_); p.panel(L_,[(-30,.575),(30,.575),(38,.510),(26,.440),(-26,.440),(-38,.510)],"u_panel",o0=-.004,o1=.0050,b=.0022,r=.008,step=.011); p.panel(L_,[(-24,.360),(24,.360),(16,.160),(-16,.160)],"u_panel",o0=-.004,o1=.0040,b=.0018,r=.008,step=.011); g.part(p,f_)
p=GP(one(W_suit))
for i in range(9): z=1.430-.043*i; p.panel(S_,[(176,z),(184,z),(182.5,z-.028),(177.5,z-.028)],"n_violet",o0=-.003,o1=.0036,b=.0010,r=.002,step=.009)
g.part(p,f_); add("Netrunner bodysuit",("under","legs"),g,("chest","waist","shoulders","upperarms","forearms","pelvis","thighs","knees","shins"),.5,True)
# ================= ACCESSORIES =================
g=Garment("ChestHarness"); f_=Fit("harness",lambda R:R+.0140); P0,F0=body(f_,1.00,(.062,.060),it=6); S_=CS(P0,F0,"trunk"); p=GP(one(W_top)); p.panel(S_,band(S_,lambda a:1.214,.020),"k_strap",o0=-.001,o1=.0028,b=.0009,r=.0004,step=.010); g.part(p,f_)
p=GP(one(W_top),True); up_=lambda x,y:S_.b.ray_cast(V((x,y,1.75)),V((0,0,-1)))[0]+V((0,0,.0015)); nr=lambda p_:S_.b.find_nearest(p_)[1]
fr=[S_.at(radians(a)*S_.R,z,.0015) for a,z in((36,1.210),(36,1.270),(37,1.340),(39,1.400))]; bk=[S_.at(radians(a)*S_.R,z,.0015) for a,z in((146,1.400),(150,1.340),(156,1.270),(160,1.210))]; p.tube(fr+[up_(.094,y) for y in(-.050,-.015,.020,.055)]+bk,.0098,"k_strap",8,5,nrm=nr,flat=.18)
for a in(36,): p.panel(S_,[(a-8,1.300),(a+8,1.300),(a+8,1.274),(a-8,1.274)],"steel",[[(a-5,1.295),(a+5,1.295),(a+5,1.279),(a-5,1.279)]],o0=.001,o1=.0068,b=.0010,r=.003,step=.008)
g.part(p,f_); p=GP({"Spine2":1.}); q=S_.at(0,1.204,.0045); p.lathe(T(q,(0,-1,.05)),[(.0165,-.002),(.0215,-.002),(.0215,.002),(.0165,.002)],"steel",28,.0009,loop=True); p.tube([S_.at(0,z,.0015) for z in(1.186,1.140,1.090,1.040)],.0085,"k_strap",8,4,nrm=nr,flat=.18); p.panel(S_,[(-4,1.128),(4,1.128),(4,1.096),(-4,1.096)],"n_pink",o0=.001,o1=.0050,b=.0010,r=.002,step=.008)
g.part(p,f_); add("Chest harness",(),g,(),1.9)
g=Garment("ThighHolster"); f_=Fit("holster",None,None,lambda R:R+.0165); P0,F0=body(f_,legs=.45,z1=.86,vox=.0095,it=4); L_=CS(P0,F0,"leg",.095); p=GP(one(W_pants))
for z in(.735,.655): p.panel(L_,band(L_,lambda a:z,.018),"k_strap",o0=-.001,o1=.0032,b=.0010,r=.0004,step=.010)
p.panel(L_,[(66,.752),(112,.752),(112,.628),(66,.628)],"t_plate",o0=.001,o1=.0230,b=.0036,r=.008,step=.011); p.panel(L_,[(64,.758),(114,.758),(114,.722),(64,.722)],"k_black",o0=.012,o1=.0262,b=.0020,r=.005,step=.011); p.panel(L_,[(86,.700),(92,.700),(92,.645),(86,.645)],"n_cyan",o0=.018,o1=.0250,b=.0008,r=.001,step=.009); g.part(p,f_)
add("Thigh holster",(),g,(),1.6)
g=Garment("UtilityBelt"); f_=Fit("ubelt",lambda R:R+.0190); P0,F0=body(f_,.88,(.09,.09)); S_=CS(P0,F0,"trunk"); fz=lambda a:1.020+.012*sin(radians(a)); p=GP(one(W_top)); p.panel(S_,band(S_,fz,.030),"k_strap",o0=-.002,o1=.0036,b=.0012,r=.0004,step=.010)
for a,w_,h_ in((62,13,.055),(98,14,.070),(-70,16,.060),(-118,13,.050),(146,12,.050)): z=fz(a)+.004; p.panel(S_,[(a-w_,z),(a+w_,z),(a+w_,z-h_),(a-w_,z-h_)],"t_tech",o0=.001,o1=.0260,b=.0040,r=.006,step=.011); p.panel(S_,[(a-w_-1,z+.003),(a+w_+1,z+.003),(a+w_+1,z-h_*.42),(a-w_-1,z-h_*.42)],"t_plate",o0=.010,o1=.0290,b=.0022,r=.005,step=.011)
p.panel(S_,[(-12,1.026),(12,1.026),(12,.984),(-12,.984)],"steel",[[(-7.5,1.018),(7.5,1.018),(7.5,.992),(-7.5,.992)]],o0=.002,o1=.0095,b=.0016,r=.004,step=.009); p.panel(S_,[(-7,1.0170),(7,1.0170),(7,.9930),(-7,.9930)],"n_cyan",o0=.002,o1=.0066,b=.0010,r=.002,step=.009); g.part(p,f_)
add("Utility belt",("waist",),g,(),1.8)
g=Garment("NeonVisor"); VS=Loft([(1.62,0,0,.092,.1300,.10),(1.665,0,0,.094,.1345,.10),(1.71,0,0,.092,.1300,.10)],2.3,.10); p=GP({"Head":1.},True); p.panel(VS,[(0,1.686),(50,1.688),(74,1.680),(78,1.664),(70,1.650),(40,1.643),(12,1.638),(0,1.648)],"v_glass",o0=-.0012,o1=.0016,b=.0008,r=.004,step=.009)
p.panel(VS,[(0,1.692),(50,1.694),(78,1.685),(78,1.679),(50,1.6875),(0,1.6855)],"k_black",o0=-.0025,o1=.0032,b=.0010,r=.0008,step=.009); p.panel(VS,[(72,1.688),(92,1.680),(92,1.652),(72,1.648)],"k_black",o0=-.004,o1=.0050,b=.0016,r=.004,step=.009); p.panel(VS,[(77,1.674),(88,1.671),(88,1.666),(77,1.667)],"n_cyan",o0=.002,o1=.0064,b=.0007,r=.001,step=.008)
g.part(p,NOFIT); add("Neon visor",("eyes",),g,(),9)
g=Garment("LedMask"); MK=Loft([(1.528,0,0,.066,.1190,.09),(1.560,0,0,.077,.1270,.09),(1.590,0,0,.086,.1310,.10),(1.625,0,0,.090,.1320,.10)],2.2,.10); p=GP({"Head":1.},True); p.panel(MK,[(0,1.626),(18,1.614),(48,1.606),(80,1.618),(84,1.590),(62,1.552),(28,1.532),(0,1.530)],"k_syn",o0=-.0010,o1=.0040,b=.0016,r=.004,step=.009)
p.panel(MK,[(40,1.598),(62,1.602),(66,1.574),(46,1.560)],"t_plate",o0=.002,o1=.0090,b=.0026,r=.006,step=.009); q=MK.at(radians(53)*MK.R,1.582,.008); n=(q-MK.at(radians(53)*MK.R,1.582,.0)).normalized(); p.lathe(T(q,n),[(0,0),(.0130,0),(.0130,.010),(.0105,.013),(0,.0120)],"k_black",24,.001); p.lathe(T(q+n*.0118,n),[(.0060,0),(.0088,0),(.0088,.0018),(.0060,.0018)],"n_pink",24,.0004,loop=True)
for a,h_ in((3.2,.012),(9.6,.016),(16.,.012),(22.4,.007)): p.panel(MK,[(a-2.0,1.575+h_/2),(a+2.0,1.575+h_/2),(a+2.0,1.575-h_/2),(a-2.0,1.575-h_/2)],"voice",o0=.002,o1=.0056,b=.0007,r=.001,step=.008)
p.panel(MK,[(0,1.6305),(18,1.6185),(48,1.6105),(80,1.6225),(81,1.6185),(48,1.6055),(18,1.6135),(0,1.6255)],"n_pink",o0=-.001,o1=.0052,b=.0007,r=.0005,step=.008); g.part(p,NOFIT); add("LED mask",("face",),g,(),9)
g=Garment("NeonKasa"); p=GP({"Head":1.}); KT=T((0,.012,1.716),(0,.05,1.)); p.lathe(KT,[(0,.137),(.040,.122),(.130,.066),(.232,.000),(.236,-.005),(.231,-.0065),(.130,.059),(.040,.115),(0,.129)],"k_syn",72,.002); p.lathe(KT,[(.2335,-.0085),(.2400,-.0045),(.2375,.0015),(.2310,.0015)],"n_cyan",72,.0008,loop=True)
for r_,h_ in((.190,.0275),(.110,.0790)): p.lathe(KT,[(r_-.0022,h_+.0002),(r_+.0022,h_-.0024),(r_+.0030,h_+.0008),(r_-.0014,h_+.0034)],"n_cyan",72,.0004,loop=True)
for i in range(12): a=2*pi*i/12; e=lambda r,h:KT@V((r*cos(a),r*sin(a),h)); p.tube([e(.030,.1275),e(.130,.0670),e(.231,.0015)],.0022,"t_plate",6,3)
p.lathe(KT,[(0,.150),(.010,.148),(.016,.138),(.022,.130),(0,.128)],"steel",24,.001); g.part(p,NOFIT); add("Neon kasa hat",("head",),g,("hair",),9)
g=Garment("CatHeadset"); p=GP({"Head":1.}); arc=[V((.0985*sin(t),.012,1.664+.158*cos(t))) for t in np.linspace(-1.50,1.50,15)]; p.tube(arc,.0105,"k_black",10,4,nrm=lambda q:V((q.x,0,(q.z-1.664)*.4)).normalized(),flat=.42); g.part(p,NOFIT); p=GP({"Head":1.},True); CT_=T((.0885,.010,1.661),(1,0,0)); p.lathe(CT_,[(0,0),(.0365,0),(.0385,.010),(.0330,.020),(0,.0215)],"k_syn",36,.003); p.lathe(CT_,[(.0205,.0190),(.0265,.0190),(.0265,.0228),(.0205,.0228)],"n_pink",36,.0007,loop=True)
KE=T((.0600,.012,1.7840),(0,-1,0),(1,0,-.48)); p.prism(KE@Matrix.Translation((0,0,-.007)),[(-.032,-.006),(.032,-.006),(.006,.066)],.014,"k_syn",.0030,.005); p.prism(KE@Matrix.Translation((0,0,.0065)),[(-.019,.004),(.019,.004),(.0035,.046)],.0022,"n_pink",.0008,.003); g.part(p,NOFIT); add("Cat-ear headset",("head",),g,(),9)
# ================= OUTFITS =================
OUTFITS.update({"Detective":["Detective shirt","Detective tie","Detective waistcoat","Detective trousers","Detective belt","Detective shoes","Detective trench coat","Detective fedora"],"Street":["Street hoodie","Street joggers","Street sneakers","Street beanie"],"Monk":["Monk wrap","Monk cowl","Monk skirt","Monk rope belt"],
 "Neon qipao":["Neon qipao","Opera gloves","Thigh-high stockings","Platform boots"],"Arcade":["Halter crop top","Pleated mini skirt","Thigh-high stockings","Platform boots","Glow choker","Cat-ear headset","Opera gloves"],"Gala":["Evening gown","Opera gloves","Glow choker"],
 "Netrunner":["Netrunner bodysuit","Neon bomber jacket","Utility belt","Platform boots","Neon visor"],"Rain runner":["Halter crop top","Techwear trousers","Clear raincoat","Chest harness","Platform boots","LED mask","Neon kasa hat"],"Corset punk":["Detective shirt","Corset","Pleated mini skirt","Fishnet stockings","Platform boots","Thigh holster","Glow choker"]})
