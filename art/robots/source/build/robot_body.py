
exec(open(DIR+"/kit3.py",encoding="utf-8").read())
BONE={"pelvis":"Hips","spine":"Spine1","chest":"Spine2","neck":"Neck","head":"Head","clavicle.L":"LeftShoulder","upper_arm.L":"LeftArm","forearm.L":"LeftForeArm","hand.L":"LeftHand",
 "thigh.L":"LeftUpLeg","shin.L":"LeftLeg","foot.L":"LeftFoot","toes.L":"LeftToeBase"}
for k_ in("index","middle","ring","pinky","thumb"):
    for i_ in(1,2,3): BONE[f"{k_}_{i_}.L"]=f"LeftHand{k_.title()}{i_}"
swap=lambda n:n.replace("Left","\0").replace("Right","Left").replace("\0","Right")
PIST={}
_add=Part.add
def add(s,vs,fs,mat,uv=None,wear=None):
    vs=[V(p) for p in vs]; _add(s,vs,fs,mat)
    if not hasattr(s,"UV"): s.UV=[]; s.WR=[]
    uv=uv or [[(vs[i].x+vs[i].y,vs[i].z) for i in f] for f in fs]; wear=wear or [0.]*len(vs)
    for fl in((False,True) if s.mir else (False,)): s.UV+=[[(-a,b) for a,b in reversed(f)] if fl else f for f in uv]; s.WR+=wear
    wf=getattr(s,"wf",None)
    if not hasattr(s,"W"): s.W=[]
    for fl in((False,True) if s.mir else (False,)):
        for p in vs:
            d=wf(p) if callable(wf) else (wf or {BONE[s.joint]:1.}); s.W.append({(swap(k) if fl and not s.joint.endswith(".L") else k):w for k,w in d.items()})
    return s
Part.add=add; _piston=Part.piston
def piston(s,p0,p1,r,ms,mr,frac=.55,m_end=None,er=1.25,rig=None):
    if not rig: return _piston(s,p0,p1,r,ms,mr,frac,m_end,er)
    tag,A,B=rig; M=J[s.joint][1]; mir,wf=s.mir,getattr(s,"wf",None); s.mir=False; left=s.joint.endswith(".L")
    for fl in((False,True) if mir else (False,)):
        a,b=V(p0),V(p1)
        if fl: a.x*=-1; b.x*=-1
        if left: nm="HLP_Left"+tag+(("B" if fl else "A") if mir else ""); A_,B_=A,B
        else: nm="HLP_"+("Right" if fl else "Left")+tag; A_,B_=(swap(A),swap(B)) if fl else (A,B)
        wa,wb=M@a,M@b; PIST[nm]=(A_,B_,wa,wb)
        if left: PIST[swap(nm)]=(swap(A),swap(B),V((-wa.x,wa.y,wa.z)),V((-wb.x,wb.y,wb.z)))
        q=a.lerp(b,frac); d=(b-a).normalized()
        s.wf={nm+"_sleeve":1.}; s.cyl(a.lerp(b,.04),q,r,ms,16); s.cyl(q-d*r*.9,q+d*r*.25,r*1.18,m_end or ms,16); s.ball(a,r*er,m_end or mr,14)
        s.wf={nm+"_rod":1.}; s.cyl(a.lerp(b,{"ClavBack":.18,"Ankle":.25}.get(tag,.32)),b,r*.58,mr,12); s.ball(b,r*er,m_end or mr,14)
    s.mir,s.wf=mir,wf; return s
Part.piston=piston
def ramp(keys):
    def f(z):
        if z<=keys[0][0]: return {keys[0][1]:1.}
        for (a,n),(b,m) in zip(keys,keys[1:]):
            if z<=b: t=(z-a)/(b-a); return {n:1-t,m:t} if 0<t<1 else {(m if t>=1 else n):1.}
        return {keys[-1][1]:1.}
    return f
WZ=ramp([(.985,"Hips"),(1.055,"Spine"),(1.130,"Spine1"),(1.185,"Spine2")]); WN=ramp([(1.445,"Spine2"),(1.505,"Neck"),(1.570,"Head")])
sc=reset()
root=coll("Robot",sc.collection); cJ=coll("Rig",root); cF=coll("Frame",root); cS=coll("Shell",root); cH=coll("Hands",root)
cX=coll("Swappable",root)
ENVR=90
TILE=.25   # one texture repeat = 25 cm
import numpy as np
NT=1024
def fnoise(seed,su,sv):
    """tileable gaussian noise, su/sv = feature size in pixels across / along"""
    w=np.random.default_rng(seed).standard_normal((NT,NT)); fv=np.fft.fftfreq(NT)[:,None]; fu=np.fft.fftfreq(NT)[None,:]
    h=np.fft.ifft2(np.fft.fft2(w)*np.exp(-((fu*su)**2+(fv*sv)**2)*4)).real; return (h-h.mean())/h.std()
def scratches(seed,n,lmin,lmax,ang=None):
    r=np.random.default_rng(seed); m=np.zeros((NT,NT),np.float32)
    for _ in range(n):
        L=int(r.uniform(lmin,lmax)); a=r.uniform(0,pi) if ang is None else r.normal(pi/2,ang); t=np.arange(L); c=r.uniform(-.0006,.0006); al=a+c*t
        x=(r.uniform(0,NT)+np.cumsum(np.cos(al))).astype(int)%NT; y=(r.uniform(0,NT)+np.cumsum(np.sin(al))).astype(int)%NT
        m[y,x]=np.maximum(m[y,x],r.uniform(.25,1)*np.sin(np.pi*(t+.5)/L))
    return m
def image(name,rgb,data):
    im=bpy.data.images.get(PFX+name)
    if im: bpy.data.images.remove(im)
    im=bpy.data.images.new(PFX+name,NT,NT,alpha=False); im.colorspace_settings.name='Non-Color' if data else 'sRGB'
    a=np.ones((NT,NT,4),np.float32); a[...,:3]=np.clip(rgb,0,1); im.pixels.foreach_set(a.ravel()); im.update(); im.pack(); return im
def normal(name,h,k):
    dx=(np.roll(h,-1,1)-np.roll(h,1,1))*k; dy=(np.roll(h,-1,0)-np.roll(h,1,0))*k; n=np.stack([-dx,-dy,np.ones_like(h)],-1); n/=np.linalg.norm(n,axis=-1,keepdims=True); return image(name,n*.5+.5,True)
cloud=fnoise(1,150,150)*.6+fnoise(2,45,45)*.4; brush=fnoise(3,1.1,260)*.9+fnoise(4,2.6,520)*.3; grain=fnoise(5,2.2,2.2)*.8+fnoise(6,7,7)*.5; fine=fnoise(7,2,2)
scB=scratches(8,90,120,700,.10); scA=scratches(9,130,40,320); scP=scratches(10,260,30,220)
FIN=dict(brushed=(brush,scB,normal("Brushed_Normal",brush*.5-scB*1.6,.026)),blasted=(grain,scA,normal("Blasted_Normal",grain*.6-scA*1.3,.045)),polished=(fine*.3,scP,normal("Polished_Normal",fine*.08-scP*1.0,.030)))
srgb=lambda c:np.where(c<=.0031308,c*12.92,1.055*np.clip(c,1e-9,None)**(1/2.4)-.055)
def metal(name,col,rough,finish,var=.035,rv=.026,edge=None,erough=.22,wear=.8,nstr=1.):
    """fully metallic PBR material: BaseColor + ORM (AO/Roughness/Metallic) + Normal maps, worn edges from the 'Wear' colour attribute"""
    pat,sc_,nm=FIN[finish]; m=bpy.data.materials.get(PFX+name) or bpy.data.materials.new(PFX+name)
    try: m.use_nodes=True
    except Exception: pass
    nt=m.node_tree; nt.nodes.clear(); N=nt.nodes.new; L=nt.links.new
    b=np.array(col)[None,None]*(1+var*(.5*pat+.8*cloud)+.10*sc_)[...,None]
    r=rough+rv*(.7*pat+1.1*cloud)+.10*sc_
    bi=image(name+"_BaseColor",srgb(np.clip(b,0,1)),False); oi=image(name+"_ORM",np.stack([np.ones_like(r),np.clip(r,.05,1),np.ones_like(r)],-1),True)
    out=N("ShaderNodeOutputMaterial"); out.location=(900,0); p=N("ShaderNodeBsdfPrincipled"); p.location=(600,0); L(p.outputs[0],out.inputs[0])
    def tex(im,y): t=N("ShaderNodeTexImage"); t.image=im; t.location=(-500,y); return t
    tb,to,tn=tex(bi,300),tex(oi,0),tex(nm,-300); sp=N("ShaderNodeSeparateColor"); sp.location=(-200,0); L(to.outputs[0],sp.inputs[0]); nn=N("ShaderNodeNormalMap"); nn.location=(300,-300); nn.inputs["Strength"].default_value=nstr; L(tn.outputs[0],nn.inputs["Color"]); L(nn.outputs[0],p.inputs["Normal"]); L(sp.outputs[2],p.inputs["Metallic"])
    at=N("ShaderNodeVertexColor"); at.layer_name="Wear"; at.location=(-500,560); nz=N("ShaderNodeTexNoise"); nz.location=(-500,760); nz.inputs["Scale"].default_value=26.; nz.inputs["Detail"].default_value=5.
    tc=N("ShaderNodeUVMap"); tc.uv_map="UVMap"; tc.location=(-700,760); L(tc.outputs[0],nz.inputs["Vector"])
    ad=N("ShaderNodeMath"); ad.operation='MULTIPLY_ADD'; ad.location=(-250,640); L(nz.outputs[0],ad.inputs[0]); ad.inputs[1].default_value=.55; L(at.outputs[0],ad.inputs[2])
    mr=N("ShaderNodeMapRange"); mr.interpolation_type='SMOOTHSTEP'; mr.location=(-50,640); mr.inputs["From Min"].default_value=1.16; mr.inputs["From Max"].default_value=1.44; mr.inputs["To Max"].default_value=wear; L(ad.outputs[0],mr.inputs["Value"])
    mc=N("ShaderNodeMix"); mc.data_type='RGBA'; mc.location=(300,300); ec=edge or tuple(min(1,c*1.25) for c in col)
    ins=[s for s in mc.inputs if s.type=='RGBA']; L(mr.outputs[0],mc.inputs[0]); L(tb.outputs[0],ins[0]); ins[1].default_value=(*ec,1); L(next(s for s in mc.outputs if s.type=='RGBA'),p.inputs["Base Color"])
    mf=N("ShaderNodeMix"); mf.data_type='FLOAT'; mf.location=(300,60); fi=[s for s in mf.inputs if s.type=='VALUE']; L(mr.outputs[0],fi[0]); L(sp.outputs[1],fi[1]); fi[2].default_value=erough; L(next(s for s in mf.outputs if s.type=='VALUE'),p.inputs["Roughness"])
    m.diffuse_color=(*col,1); m.metallic=1; m.roughness=rough; return m
mats=dict(shell=metal("Shell",(.62,.62,.61),.30,"brushed",edge=(.82,.82,.81),erough=.17,wear=.7),
 shell2=metal("ShellDark",(.135,.143,.158),.37,"blasted",edge=(.50,.50,.50),erough=.26,wear=.85),
 frame=metal("Frame",(.050,.053,.060),.46,"blasted",wear=.0),steel=metal("Steel",(.62,.63,.645),.17,"polished",wear=0.),
 accent=metal("Accent",(.80,.52,.20),.25,"brushed",edge=(.93,.72,.38),erough=.16,wear=.7),hair=metal("Hair",(.055,.056,.068),.33,"brushed",wear=0.),
 rubber=material("Rubber",(.022,.022,.026),0,.6),cable=material("Cable",(.42,.02,.02),0,.42),glow=material("Glow",(.05,.75,1.),0,.3,7),
 eyes=material("Eyes",(.01,.01,.012),0,.3),voice=material("Voice",(.012,.012,.015),0,.35))
# ---------- joints (left side = +X; .R is mirrored) ----------
J={}
def joint(n,parent,pos,rot=None,local=False):
    M=Matrix.Translation(pos)@(rot or Matrix())
    J[n]=(parent,J[parent][1]@M if local else M)
RX=lambda a:Matrix.Rotation(radians(a),4,'X'); RY=lambda a:Matrix.Rotation(radians(a),4,'Y'); RZ=lambda a:Matrix.Rotation(radians(a),4,'Z')
joint("root",None,(0,0,0)); joint("pelvis","root",(0,0,.95)); joint("spine","pelvis",(0,.008,1.055)); joint("chest","spine",(0,.01,1.20))
joint("neck","chest",(0,.02,1.455)); joint("head","neck",(0,0,1.555))
joint("clavicle.L","chest",(.06,.012,1.40)); joint("upper_arm.L","clavicle.L",(.2,.014,1.395),RY(-90))
joint("forearm.L","upper_arm.L",(0,0,-.285),None,True); joint("hand.L","forearm.L",(0,0,-.262),None,True)
joint("thigh.L","pelvis",(.098,.004,.915)); joint("shin.L","thigh.L",(0,0,-.405),None,True)
ax=J["shin.L"][1]@V((0,0,-.415)); joint("foot.L","shin.L",tuple(ax)); joint("toes.L","foot.L",(0,-.082,-.066),None,True)
FING=dict(index=(-.0290,(.040,.027,.022),-4),middle=(-.0098,(.044,.030,.023),-1),ring=(.0096,(.041,.028,.022),2),pinky=(.0285,(.032,.022,.019),6))
for k,(y,L,sp) in FING.items():
    p="hand.L"
    for i in range(3):
        n=f"{k}_{i+1}.L"
        if i==0: joint(n,p,(.001,y,-.100 if k!="pinky" else -.095),RX(-sp*.5),True)
        else: joint(n,p,(0,0,-L[i-1]),None,True)
        p=n
TH=(.036,.031,.025)
d_=V((-.40,-.50,-.77)).normalized(); n_=V((.75,-.62,0)); n_=(n_-d_*n_.dot(d_)).normalized(); y_=-n_; z_=-d_
joint("thumb_1.L","hand.L",(-.008,-.034,-.030),Matrix((y_.cross(z_),y_,z_)).transposed().to_4x4(),True); joint("thumb_2.L","thumb_1.L",(0,0,-TH[0]),None,True); joint("thumb_3.L","thumb_2.L",(0,0,-TH[1]),None,True)
for n in [n for n in J if n.endswith(".L")]:
    p,M=J[n]; J[n[:-1]+"R"]=(p[:-1]+"R" if p.endswith(".L") else p,MX@M@MX)
parts=[]
BODY={k:{} for k in("Torso","Shoulder","Arm","Hips","Leg")}
def bs(slot_,key,label):
    if key not in BODY[slot_]: BODY[slot_][key]=coll(f"{slot_}_{key}_{label}",cX)
    return BODY[slot_][key]
cl=lambda x:max(0,min(1,x))
def spine_blocks(p,LF,z0,dz,n,s=1.):
    for i in range(n):
        z=z0+i*dz; q=LF.raw(pi,z); nn=LF.n_(pi,z); p.oct(T(q-nn*.006,nn,(1,0,0)),[(0,0,0,.017*s,.0135*s),(.012,0,0,.014*s,.0115*s),(.018,0,.002,.008*s,.008*s)],"steel",.35,.002)
def P(name,j,c): p=Part(name,j,c); parts.append(p); return p
g=lambda t,c,s:exp(-((t-c)/s)**2)
X=(1,0,0)
# ================= HEAD =================
HEAD=Loft([(-.022,0,-.060,.029,.030,.028),(-.005,0,-.058,.035,.039,.036),(.015,0,-.045,.043,.056,.055),(.04,0,-.022,.054,.082,.076),
 (.07,0,-.006,.064,.100,.092),(.11,0,0,.073,.108,.104),(.15,0,.002,.077,.106,.108),(.185,0,.003,.073,.096,.101),(.21,0,.003,.061,.078,.085),
 (.228,0,.003,.042,.052,.060),(.240,0,.003,.0005,.0005,.0005)],2.25,.075)
p=P("Skull","head",cF); p.full(HEAD,-.017,.2385,"frame",-.005,30,40,.002)
p.mir=True
p.lathe(T((.060,.010,.106),X),[(0,0),(.026,0),(.026,.014),(0,.014)],"frame")
for i in range(3): p.panel(HEAD,[(50+i*7,.034+i*.012),(54.5+i*7,.036+i*.012),(56+i*7,.066+i*.010),(51.5+i*7,.062+i*.010)],"rubber",o0=-.008,o1=-.002,b=.001,r=.002)
CR=Az((0,.003,.13),(0,.45,.9),HEAD,.1)
crl=[(0,.2045),(14,.204),(28,.200),(43,.187),(54,.170),(63,.154),(76,.146),(90,.147),(103,.143),(112,.118),(117,.08),(135,.056),(155,.046),(180,.044)]
crl=[CR.uvp(HEAD.raw(radians(a),z)) for a,z in crl]; cr=crl+[(-u,v) for u,v in reversed(crl) if abs(u)>1e-6]
p=P("Cranium","head",cS); p.panel(CR,cr,"shell",o0=-.004,o1=.0055,b=.0018,r=.008,step=.0125)
p.panel(CR,[CR.uvp(HEAD.raw(radians(a),z)) for a,z in ((168,.215),(192,.215),(196,.16),(194,.085),(188,.060),(172,.060),(166,.085),(164,.16))],"shell2",o0=.002,o1=.0085,b=.0016,r=.006,step=.0125)
p.panel(HEAD,[(150,.040),(210,.040),(206,.022),(154,.022)],"shell2",o0=-.006,o1=.004)
p=P("Ears","head",cS); p.mir=True
E=T((.071,.010,.106),X)
p.lathe(E,[(0,0),(.031,0),(.031,.013),(.025,.017),(.0225,.0135),(0,.0135)],"shell2",36)
p.lathe(E,[(0,.012),(.0195,.012),(.0195,.0165),(0,.0165)],"steel",32)
p.prism(E@Matrix.Translation((0,0,.0155))@RZ(35),[(-.0165,-.0032),(.0165,-.0032),(.0165,.0032),(-.0165,.0032)],.0024,"rubber",.0006,.002)
p.lathe(T((.058,.006,.062),X),[(0,0),(.0145,0),(.0145,.014),(.010,.017),(0,.017)],"accent",24)
p.lathe(T((.050,.004,.036),X),[(0,0),(.009,0),(.009,.014),(0,.014)],"steel",20)
# blade ears: blades that grow out of the ear discs and sweep back along the head, low enough for any hat brim (shown by the "ears" dropdown)
EARS={"B":coll("Ears_B_Blade",cX)}; p=P("Ears_B_Blade","head",EARS["B"]); p.mir=True
EB=T((.0835,.012,.106),(.21,.90,.36),(0,.36,-.90)); EO=1 if (EB.to_3x3()@V((0,1,0))).x>0 else -1      # local x = down, EO*y = outwards
p.oct(EB,[(-.004,0,0,.0150,.0070),(.018,0,0,.0185,.0085),(.032,0,0,.0165,.0076),(.039,0,0,.0140,.0060)],"shell2",.45,.0014)
p.lathe(T(EB@V((0,EO*.0070,.0165)),EB.to_3x3()@V((0,EO,0))),[(0,0),(.0088,0),(.0088,.0032),(.0060,.0044),(0,.0036)],"accent",24,.0008)
p.oct(EB,[(.030,0,0,.0130,.0050),(.056,-.0010,0,.0166,.0058),(.088,-.0040,0,.0142,.0050),(.116,-.0090,0,.0084,.0035),(.140,-.0150,0,.0012,.0011)],"shell",.55,.0008)
p.oct(EB,[(.044,.0015,EO*.0032,.0038,.0040),(.068,0,EO*.0034,.0050,.0040),(.096,-.0045,EO*.0026,.0038,.0032),(.122,-.0098,EO*.0016,.0010,.0022)],"accent",.4,.0006)
# ---- faces: every mask keeps inside the same border (TOP .. LIP), so any jaw / cranium / hair fits any face
TOP=[(0,.1985),(14,.198),(27,.194),(41,.1815),(52,.164),(60,.149)]; LIP=[(43,.047),(22,.043),(0,.039)]
mir=lambda L:[(-a,z) for a,z in L]
def eye(p,o,m="eyes",a=-.0035,b=.0005,both=True):
    for L in ((o,mir(o)) if both else (o,)): p.panel(HEAD,L,m,o0=a-.003,o1=b,b=.0005,r=-1,step=.008)
FACES={}
# A Calm: heavy-lidded, clean brow
def dA(a,z): return .0050*g(a,0,12)*g(z,.088,.034)-.0030*g(abs(a),42,16)*g(z,.078,.024)+.0040*g(abs(a),32,22)*g(z,.1235,.0085)
c=coll("Face_A_Calm",cX); p=P("Face_A_Calm","head",c); FACES["A"]=c
eA=[(13,.1045),(20,.1125),(36,.1165),(52,.1165),(50,.1085),(40,.1015),(24,.0995)]
p.panel(HEAD,sym(TOP+[(67,.128),(68,.106),(55,.074)]+LIP),"shell",[eA,mir(eA)],o0=-.002,o1=.0065,b=.0014,step=.0095,disp=dA)
eye(p,[(9,.096),(50,.097),(56,.110),(55,.121),(12,.118)],"rubber",-.0025,-.0015)
eye(p,[(17,.1055),(28,.1085),(47,.1115),(44,.1062),(36,.1035),(25,.1025)],"eyes",-.001,.0005)
# B Raider: wedge eyes, brow slashes, brass keel, cheek vents
def dB(a,z): return .007*g(a,0,11)*g(z,.085,.045)+.0050*g(abs(a),36,24)*g(z,.123+.00024*abs(a),.010)-.003*g(abs(a),38,14)*g(z,.080,.02)
c=coll("Face_B_Raider",cX); p=P("Face_B_Raider","head",c); FACES["B"]=c
eB=[(10.5,.0945),(28,.1035),(56,.1205),(59,.1135),(44,.0985),(21,.0900)]
sl=[(9.5,.1400),(13.5,.1395),(38,.1705),(33.5,.1745)]
v1=[(31,.0785),(48,.0850),(47,.0803),(30,.0738)]; v2=[(29,.0685),(45,.0740),(44,.0693),(28,.0638)]
p.panel(HEAD,sym(TOP+[(69,.135),(70,.112),(62,.092),(52,.071),(43,.047),(31,.0525),(22,.043),(0,.039)]),"shell",[eB,mir(eB),sl,mir(sl),v1,mir(v1),v2,mir(v2)],o0=-.002,o1=.0068,b=.0013,step=.009,disp=dB)
eye(p,[(7,.089),(20,.086),(46,.0945),(63,.110),(60,.1245),(26,.108)],"rubber",-.0025,-.0015); eye(p,[(15,.0945),(30,.1020),(53,.1155),(54,.1132),(42,.1025),(24,.0938)],"eyes",-.001,.0005)
p.panel(HEAD,sym([(0,.1915),(4.5,.1885),(3.4,.140),(0,.1255)]),"accent",o0=.002,o1=.0105,b=.0016,r=.001,step=.009,disp=dB)
# C Lens: two-tone repaired mask, one camera eye, maker's barcode
def dC(a,z): return .007*g(a,0,13)*g(z,.092,.036)
c=coll("Face_C_Lens",cX); p=P("Face_C_Lens","head",c); FACES["C"]=c
eC=[(-13,.1010),(-14,.1075),(-34,.1125),(-54,.1190),(-55,.1135),(-38,.1040),(-24,.0995)]
p.panel(HEAD,[(5,.1983),(0,.1985)]+mir(TOP[1:])+[(-67,.128),(-68,.106),(-55,.074),(-43,.047),(-22,.043),(0,.039),(22,.043),(43,.047),(55,.074),(62,.0855),(31,.0775),(9,.0905),(5,.118)],"shell",[eC],o0=-.002,o1=.0068,b=.0016,r=.003,step=.0095,disp=dC)
CX,CZ,CR_=radians(31.5),.1165,.0172
ring=[(degrees(CX+CR_*cos(k*pi/12)/HEAD.R),CZ+CR_*sin(k*pi/12)) for k in range(24)]
p.panel(HEAD,[(8.2,.198),(14,.198),(27,.194),(41,.1815),(52,.164),(60,.149),(67,.128),(68,.106),(64,.0890),(31,.0815),(12,.0940),(8.2,.119)],"shell2",[ring],o0=-.002,o1=.0075,b=.0016,r=.003,step=.0095,disp=dC)
eye(p,[(-9,.096),(-24,.095),(-41,.099),(-60,.111),(-59,.124),(-10,.111)],"rubber",-.0025,-.0015,False); eye(p,[(-18,.1035),(-34,.1075),(-51,.1155),(-37,.1062),(-25,.1025)][:4]+[(-24,.1022)],"eyes",-.001,.0005,False)
n_l=(HEAD.n_(CX,CZ)*.55+V((0,-1,0))*.45).normalized(); LM=T(HEAD.raw(CX,CZ)-n_l*.004,n_l)
p.lathe(LM,[(0,0),(.0150,0),(.0150,.0165),(.0128,.0195),(.0112,.0165),(.0112,.0125),(0,.0125)],"steel",36,.0008); p.lathe(LM,[(.0148,.0095),(.0163,.0095),(.0163,.0140),(.0148,.0140)],"accent",36,.0005,loop=True)
p.lathe(LM,[(0,.012),(.0112,.012),(.0085,.0142),(0,.0142)],"rubber",30,.0005); p.lathe(LM,[(0,.0138),(.0058,.0138),(.0045,.0156),(0,.0166)],"eyes",24,.0004)
a0=-14.
for w_ in(1.6,3.2,1.2,1.2,2.6,1.2,3.6,1.4): p.panel(HEAD,[(a0,.1755),(a0-w_,.1755),(a0-w_,.1635),(a0,.1635)],"rubber",o0=.004,o1=.0073,b=.0002,r=-1,step=.02,disp=dC); a0-=w_+1.5
# ---- jaws: whole lower face, from the lip line down
JW={}; UL=[(0,.0325),(21.5,.0365),(41.5,.0405)]
jd=lambda a,z:.0045*g(a,0,20)
slot=lambda a,z0,z1:[(-a,z0),(a,z0),(a,z1),(-a,z1)]
c=coll("Jaw_A_Grille",cX); JW["A"]=c; p=P("Jaw_A_Grille","head",c)
p.panel(HEAD,sym(UL+[(47,.026),(45,.006),(34,-.0165),(0,-.0165)]),"shell2",[slot(17,.0235,.0200),slot(15,.0135,.0100),slot(12,.0035,.0000)],o0=-.003,o1=.0078,b=.0014,r=.003,step=.008,disp=jd)
p.mir=True; p.panel(HEAD,[(51,.028),(55,.046),(62,.058),(69,.056),(66,.038),(57,.022)],"accent",o0=-.003,o1=.0045,b=.0014,r=.002,step=.009)
c=coll("Jaw_B_Tusk",cX); JW["B"]=c; p=P("Jaw_B_Tusk","head",c)
p.panel(HEAD,sym([(0,.0325),(16,.0355),(23,.012),(19,-.0165),(0,-.0165)]),"shell",o0=-.003,o1=.0085,b=.0016,r=.002,step=.008,disp=jd); p.mir=True
p.panel(HEAD,[(20.5,.0362),(41.5,.0405),(55,.066),(68,.092),(75,.087),(68,.058),(56,.026),(44,-.002),(33,-.0165),(23.5,-.0165),(27,.012)],"accent",o0=-.003,o1=.0068,b=.0016,r=.003,step=.009)
c=coll("Jaw_C_Guard",cX); JW["C"]=c; p=P("Jaw_C_Guard","head",c); vv=[[(a,.004+i*.004),(a+4.2,.0055+i*.004),(a+7.5,.0300+i*.004),(a+3.3,.0285+i*.004)] for i,a in enumerate((36,45,54))]
p.panel(HEAD,sym(UL+[(54,.062),(66,.071),(79,.046),(74,.014),(60,-.004),(46,-.0165),(0,-.0165)]),"shell2",vv+[mir(v) for v in vv]+[slot(16,.0268,.0232)],o0=-.003,o1=.0085,b=.0014,r=.003,step=.009,disp=jd)
p.panel(HEAD,sym([(0,.0165),(8,.0165),(6,-.005),(0,-.005)]),"accent",o0=.004,o1=.0105,b=.0012,r=.0015,step=.009,disp=jd)
# ---- voice lights: strips sitting inside the jaw cuts
grow=lambda L,a,z:[(x+(a if x>sum(p_[0] for p_ in L)/len(L) else -a),y+(z if y>sum(p_[1] for p_ in L)/len(L) else -z)) for x,y in L]
def voice(p,L): p.panel(HEAD,L,"voice",o0=-.003,o1=.0032,b=.0004,r=-1,step=.008,disp=jd)
JP={q_.name:q_ for q_ in parts}
for s_ in(slot(17,.0235,.0200),slot(15,.0135,.0100),slot(12,.0035,.0000)): voice(JP["Jaw_A_Grille"],grow(s_,2,.0015))
for v_ in vv: voice(JP["Jaw_C_Guard"],grow(v_,1,.0008)); voice(JP["Jaw_C_Guard"],grow(mir(v_),1,.0008))
voice(JP["Jaw_C_Guard"],grow(slot(16,.0268,.0232),2,.0015))
voice(JP["Jaw_B_Tusk"],[(14.5,.0350),(21.5,.0358),(28.5,.012),(25,-.0155),(17.5,-.0155),(21.5,.012)])
# ================= NECK =================
p=P("Neck","neck",cF)
ax_=V((0,-.018,.135)); M=T((0,.002,-.02),ax_); pr=[(0,0)]
for i in range(8): h=.002+i*.0185; pr+=[(.0235,h),(.0275,h+.004),(.0275,h+.011),(.0235,h+.015)]
p.wf=lambda q:WN(q.z+1.455)
p.lathe(M,pr+[(0,.152)],"rubber",28,.0015)
p.mir=True
p.piston((.027,-.056,-.004),(.041,-.022,.139),.0078,"shell","steel",.6,"shell2",rig=("NeckFront","Spine2","Head")); p.piston((.047,.022,-.004),(.036,.034,.150),.0078,"shell","steel",.6,"shell2",rig=("NeckBack","Spine2","Head"))
p.tube([(.008,-.050,-.01),(.012,-.040,.03),(.007,-.034,.07),(.010,-.045,.11)],.0032,"cable")
# ================= CHEST =================
CH=Loft([(-.055,0,0,.080,.066,.063),(-.01,0,0,.095,.079,.075),(.05,0,0,.119,.094,.088),(.11,0,0,.143,.107,.099),(.165,0,0,.158,.108,.106),(.205,0,0,.144,.093,.099),(.235,0,0,.107,.068,.080),(.255,0,0,.068,.050,.060)],3.0,.115)
p=P("TorsoCore_A","chest",bs("Torso","A","Standard")); p.full(CH,-.052,.252,"frame",-.007,20,44,.006); spine_blocks(p,CH,-.03,.037,7)
p=P("ChestCore","chest",cF)
p.lathe(T((0,.004,.240)),[(.050,0),(.066,.0),(.066,.012),(.060,.020),(.050,.020)],"steel",36,.002,loop=True)
p.mir=True
p.wf={"LeftShoulder":1.}
p.lathe(T((.085,.006,.195),X),[(0,0),(.043,0),(.043,.059),(.036,.066),(0,.066)],"shell2",32,.002)
cl=lambda x:max(0,min(1,x))
dP=lambda a,z:.013*min(cl((abs(a)-6)/24),cl((74-abs(a))/44))*min(cl((z-.02)/.075),cl((.235-z)/.075))
p=P("ChestFront_A","chest",bs("Torso","A","Standard")); p.mir=True
p.panel(CH,[(9.8,.2085),(22,.218),(38,.214),(50,.200),(56,.181),(40,.171),(26,.177),(12.2,.171)],"shell",o1=.0085,b=.0022,r=.005,step=.012,disp=dP)
p.panel(CH,[(12,.165),(26,.171),(41,.165),(57.5,.175),(61,.150),(66,.112),(67,.082),(52,.055),(28,.036),(8.5,.042),(8,.075)],"shell",[[(44,.088),(60,.101),(61,.093),(45,.080)]],o1=.009,b=.0022,r=.006,step=.013,disp=dP,cuts=[[(30,.17),(30,.095),(20,.045)],[(30,.095),(66,.098)]])
p.panel(CH,[(42,.076),(63,.092),(63,.105),(42,.093)],"glow",o0=0,o1=.0025,r=.001,disp=dP)
p.panel(CH,[(8.5,.034),(29,.0275),(53,.046),(67,.072),(71,.045),(66,.012),(50,-.004),(30,-.016),(12,-.012)],"shell2",o1=.0065,b=.002,r=.006,step=.014,disp=lambda a,z:.005*g(a,34,24)*g(z,.06,.05))
p.panel(CH,[(14,-.020),(31,-.024),(51,-.012),(69,.004),(68,-.022),(50,-.040),(16,-.046)],"shell",o1=.006,b=.002,r=.006,step=.014)
p=P("Sternum_A","chest",bs("Torso","A","Standard"))
p.panel(CH,sym([(0,.226),(5.2,.226),(10,.166),(5.8,.050),(0,.050)]),"accent",o0=-.002,o1=.0135,b=.0035,r=.002,step=.014)
p.panel(CH,sym([(0,.212),(3.2,.212),(6.2,.166),(3.4,.080),(0,.080)]),"shell",o0=.010,o1=.0158,b=.0016,r=.002,step=.014)
p=P("ChestBack_A","chest",bs("Torso","A","Standard")); p.mir=True
p.panel(CH,[(112,.196),(128,.215),(164,.222),(168,.150),(167,.085),(140,.060),(113,.082),(109,.130)],"shell",[[(128,.150),(156,.158),(156,.148),(129,.140)],[(128,.128),(156,.136),(156,.126),(129,.118)]],o1=.009,b=.0022,r=.009,step=.014,disp=lambda a,z:.007*g(a,140,22)*g(z,.15,.05))
p.panel(CH,[(108,.072),(140,.051),(167,.075),(167,.018),(150,-.022),(112,-.008)],"shell2",o1=.0065,b=.002,r=.007,step=.014)
# ================= CLAVICLE =================
p=P("Clavicle.L","clavicle.L",cF)
p.piston((-.026,-.088,.012),(.090,-.044,.027),.0085,"steel","steel",.62,"accent",1.7,rig=("ClavFront","Spine2","LeftShoulder")); p.piston((-.012,.082,.030),(.086,.044,.024),.0085,"steel","steel",.5,"accent",1.5,rig=("ClavBack","Spine2","LeftShoulder"))
# ================= WAIST =================
AB=Loft([(-.075,0,0,.070,.060,.055),(-.02,0,0,.062,.056,.050),(.04,0,0,.061,.057,.050),(.10,0,0,.069,.064,.055),(.135,0,0,.076,.066,.058)],2.4,.06)
p=P("WaistCore","spine",cF)
for i in range(9): z=-.075+i*.0225; p.wf=WZ(1.055+z+.010); p.full(AB,z,z+.0205,"rubber" if i%2 else "frame",-.010 if i%2 else -.006,4,32,.004)
for i in range(5): z=-.05+i*.036; p.wf=WZ(1.055+z); q=AB.raw(pi,z); p.oct(T(q+V((0,-.008,0)),(0,1,0),(1,0,0)),[(0,0,0,.015,.0125),(.014,0,0,.011,.0095)],"steel",.35)
p.mir=True
p.piston((.064,-.026,-.062),(.072,-.036,.118),.0082,"shell","steel",.58,"shell2",rig=("WaistFront","Hips","Spine2")); p.piston((.060,.032,-.062),(.066,.040,.115),.0082,"shell","steel",.58,"shell2",rig=("WaistBack","Hips","Spine2"))
p.wf=lambda q:WZ(1.055+q.z)
p.tube([(.050,-.046,-.06),(.058,-.050,-.01),(.055,-.050,.04),(.062,-.052,.10)],.0034,"cable")
p=P("WaistPlates_A","spine",bs("Hips","A","Standard"))
for i,(a,b,w,w2) in enumerate([(.092,.052,37,33),(.047,.007,33,31),(.002,-.040,31,24)]):
    p.wf=WZ(1.055+(a+b)/2)
    p.panel(AB,sym([(0,a),(w-9,a),(w,a-.008),(w2,b+.008),(w2-9,b),(0,b)]),"shell2",o0=-.006,o1=.0065,b=.0022,r=.004,step=.012)
    p.panel(AB,sym([(0,a-.012),(13,a-.012),(10,b+.012),(0,b+.012)]),"shell",o0=.004,o1=.0085,b=.0012,r=.002,step=.012)
# ================= PELVIS =================
PV=Loft([(-.085,0,0,.026,.040,.040),(-.055,0,0,.040,.058,.056),(-.02,0,0,.074,.074,.074),(.02,0,0,.094,.079,.082),(.05,0,0,.090,.074,.074),(.066,0,0,.076,.064,.062)],2.5,.08)
p=P("PelvisCore","pelvis",cF); p.full(PV,-.082,.064,"frame",-.004,14,40,.006)
p.mir=True; p.lathe(T((.030,.004,-.035),X),[(0,0),(.036,0),(.036,.030),(0,.030)],"steel",28,.002)
p=P("PelvisPlates_A","pelvis",bs("Hips","A","Standard"))
p.panel(PV,sym([(0,.046),(24,.050),(34,.036),(29,.004),(25,-.040),(18,-.076),(0,-.082)]),"shell",o1=.0085,b=.0024,r=.006,step=.012,disp=lambda a,z:.006*g(a,0,14))
p.panel(PV,sym([(0,.030),(12,.030),(9,-.018),(0,-.030)]),"accent",o0=.006,o1=.0115,b=.0014,r=.002,step=.012,disp=lambda a,z:.006*g(a,0,14))
p.panel(PV,[(156,.046),(204,.046),(198,-.040),(188,-.074),(172,-.074),(162,-.040)],"shell2",o1=.007,b=.002,r=.005,step=.012)
p.mir=True
p.panel(PV,[(40,.040),(58,.054),(90,.060),(122,.056),(150,.046),(150,.012),(122,.004),(104,.018),(90,.020),(72,.016),(54,-.002),(38,.004)],"shell",o1=.0105,b=.0024,r=.007,step=.012,disp=lambda a,z:.006*g(a,90,40)*g(z,.02,.03))
# ================= ARM =================
UA=Loft([(-.045,0,0,.036,.040,.040),(-.09,0,0,.041,.046,.046),(-.16,0,0,.039,.043,.043),(-.225,0,0,.034,.036,.036),(-.25,0,0,.032,.033,.033)],3.,.04)
p=P("UpperArmCore.L","upper_arm.L",cF); p.ball((0,0,0),.043,"steel",32); p.cyl((0,0,-.03),(0,0,-.262),.018,"steel")
p.oct(T((0,0,-.285)),[(.060,0,0,.017,.027),(.030,0,0,.015,.024),(-.010,0,0,.0145,.022)],"steel",.35)
p=P("UpperArmCore_A.L","upper_arm.L",bs("Arm","A","Standard")); p.full(UA,-.225,-.055,"frame",-.007,10,32,.005)
p.tube([(-.018,-.034,-.06),(-.012,-.040,-.12),(-.016,-.036,-.18),(-.010,-.028,-.235)],.0042,"cable"); p.tube([(-.026,-.030,-.06),(-.022,-.036,-.12),(-.024,-.032,-.18),(-.016,-.024,-.235)],.0036,"rubber")
p=P("UpperArmShell_A.L","upper_arm.L",bs("Arm","A","Standard"))
p.panel(UA,[(8,-.060),(90,-.052),(172,-.060),(174,-.150),(160,-.196),(128,-.228),(90,-.234),(48,-.226),(18,-.190),(6,-.130)],"shell",[[(76,-.120),(104,-.120),(104,-.200),(76,-.200)]],o1=.0065,b=.002,r=.007,step=.011)
p.panel(UA,[(74,-.118),(106,-.118),(106,-.202),(74,-.202)],"accent",o0=-.004,o1=.003,b=.001,r=.002)
p.panel(UA,[(196,-.070),(300,-.070),(306,-.120),(296,-.190),(200,-.190)],"shell2",o1=.005,b=.0018,r=.006,step=.011)
p=P("Shoulder_A.L","upper_arm.L",bs("Shoulder","A","Cap"))
DS=Az((0,0,0),(.88,0,.42),lambda d:1/sqrt((d.x/.058)**2+(d.y/.060)**2+(d.z/.060)**2),.055)
ds=[DS.uvp(V(q)) for q in [(-.18,0,1),(-.22,-.62,.75),(-.12,-1,.15),(.18,-1,-.62),(.60,-.60,-.95),(.85,0,-1.0),(.60,.60,-.95),(.18,1,-.62),(-.12,1,.15),(-.22,.62,.75)]]
p.panel(DS,ds,"shell",o0=-.004,o1=.005,b=.0022,r=.012,step=.011)
p.lathe(T((.054,0,.003),X),[(0,0),(.0215,0),(.0215,.0125),(.017,.0155),(.0145,.012),(0,.012)],"shell2",30); p.lathe(T((.064,0,.003),X),[(0,0),(.0115,0),(.0115,.0045),(0,.0045)],"accent",24)
FA=Loft([(-.030,0,0,.034,.036,.036),(-.075,0,0,.043,.044,.044),(-.14,0,0,.038,.039,.039),(-.20,0,0,.029,.031,.031),(-.24,0,0,.026,.028,.028)],3.,.04)
p=P("ForearmCore.L","forearm.L",cF)
p.cyl((-.0365,0,0),(.0365,0,0),.0275,"frame",32,.003)
for s in(-1,1): p.lathe(T((s*.0345,0,0),(s,0,0)),[(0,0),(.0235,0),(.0235,.006),(.018,.0095),(0,.0095)],"steel",30); p.lathe(T((s*.043,0,0),(s,0,0)),[(0,0),(.0115,0),(.0115,.0040),(0,.0040)],"accent",20)
p=P("ForearmCore_A.L","forearm.L",bs("Arm","A","Standard")); p.full(FA,-.236,-.034,"frame",-.0075,12,32,.005)
for k,(a,m) in enumerate([(46,"cable"),(55,"cable"),(64,"cable"),(51,"rubber")]): p.tube([FA.raw(radians(a+5*sin(i*1.7+k)),-.070-i*.022,-.004+(.0015 if k==3 else 0)) for i in range(7)],.0033,m)
p=P("Wrist.L","forearm.L",cF); p.cyl((0,0,-.200),(0,0,-.255),.0165,"steel",24); p.ball((0,0,-.262),.0175,"frame",24)
p=P("ForearmShell_A.L","forearm.L",bs("Arm","A","Standard"))
hole=[(41,-.084),(70,-.084),(74,-.172),(40,-.172)]
p.panel(FA,[(-32,-.050),(0,-.044),(30,-.056),(90,-.060),(146,-.050),(148,-.150),(138,-.196),(-28,-.196),(-36,-.140)],"shell",[hole],o1=.0065,b=.002,r=.007,step=.011)
p.panel(FA,[(158,-.056),(180,-.046),(250,-.050),(316,-.056),(316,-.140),(320,-.196),(150,-.196),(158,-.150)],"shell2",o1=.0055,b=.002,r=.006,step=.011)
p=P("Cuff_A.L","forearm.L",bs("Arm","A","Standard"))
p.lathe(T((0,0,-.236)),[(.0155,.004),(.026,.004),(.028,0),(.0365,0),(.0365,.007),(.0345,.009),(.0345,.012),(.0375,.014),(.0375,.021),(.0355,.023),(.0355,.026),(.0385,.028),(.0385,.036),(.027,.036)],"shell2",36,.001,loop=True)
for h,r in((.0095,.0360),(.0235,.0370)): p.lathe(T((0,0,-.236)),[(.030,h-.001),(r,h-.001),(r,h+.0035),(.030,h+.0035)],"accent",36,.0006,loop=True)
# ================= HAND =================
I=Matrix()
p=P("Palm.L","hand.L",cH)
p.oct(I,[(-.012,0,0,.0125,.019),(-.030,0,-.002,.0145,.033),(-.060,0,-.001,.0145,.0375),(-.088,.001,0,.0125,.0375),(-.097,.001,0,.0105,.036)],"frame",.4,.002)
p.oct(T((-.010,-.024,-.040),(.1,.25,-1)),[(-.016,0,0,.008,.010),(.010,0,0,.0105,.0145),(.030,0,.004,.007,.010)],"rubber",.4)
p=P("HandPlate.L","hand.L",cH)
M=Matrix(((0,0,1,.0125),(1,0,0,0),(0,1,0,0),(0,0,0,1)))
p.prism(M,[(-.019,-.020),(.019,-.020),(.034,-.040),(.0355,-.082),(.027,-.0885),(-.028,-.091),(-.0365,-.084),(-.035,-.040)],.0065,"shell",.002,.004)
p.prism(M@Matrix.Translation((0,0,.0055)),[(-.010,-.030),(.010,-.030),(.014,-.060),(0,-.070),(-.014,-.060)],.0032,"shell2",.0012,.002)
for k,(y,L,sp) in list(FING.items())+[("thumb",(0,TH,0))]:
    th=k=="thumb"; w0=.0086 if th else (.0072 if k=="pinky" else .0079)
    for i in range(3):
        w=w0*(1-.07*i); l=L[i]; p=P(f"{k.title()}{i+1}.L",f"{k}_{i+1}.L",cH); axx=X if th else (0,1,0); a=V(axx)
        p.lathe(T(-a*w*.98,axx),[(0,0),(w*.98,0),(w*.98,w*1.96),(0,w*1.96)],"steel",18,.001)
        e=l-w*.75 if i<2 else l; hx,hy=(w*.92,w*.96)
        p.oct(I,[(-w*.55,0,0,hx*.86,hy*.9),(-e*.35,0,0,hx,hy),(-e*.8,0,0,hx*.92,hy*.94),(-e,0,0,hx*(.8 if i<2 else .6),hy*(.84 if i<2 else .66))],"frame",.42,.0012)
        # back-of-finger plate
        o=(0,-1,0) if th else (1,0,0); hh=(hy if th else hx)
        MM=T(V(o)*(hh*.80),o,(0,0,1)); s2=w*.72
        p.prism(MM,[(-w*.95,-s2),(-e*.88,-s2*.78),(-e*.88,s2*.78),(-w*.95,s2)],hh*.42,"accent" if i==1 else "shell",.0009,.0018)
# ================= LEG =================
TG=Loft([(-.020,0,0,.050,.056,.052),(-.07,0,0,.061,.067,.062),(-.15,0,0,.062,.070,.066),(-.25,0,0,.053,.060,.055),(-.33,0,0,.045,.049,.046),(-.365,0,0,.042,.045,.043)],2.7,.058)
p=P("ThighCore.L","thigh.L",cF); p.ball((0,0,0),.046,"steel",32); p.oct(T((0,0,-.405)),[(.110,0,0,.023,.030),(.040,0,0,.021,.028),(-.012,0,0,.020,.026)],"steel",.35)
for k_,l_ in(("A","Standard"),("C","Runner")): p=P(f"ThighPiston_{k_}.L","thigh.L",bs("Leg",k_,l_)); p.piston((-.006,.056,-.10),(-.004,.044,-.335),.0085,"steel","steel",.55,"accent")
p=P("ThighShell_A.L","thigh.L",bs("Leg","A","Standard")); p.full(TG,-.335,-.035,"frame",-.009,16,36,.007)
dT=lambda a,z:.0085*max(0,1-abs(a-4)/58)*min(1,cl((-.02-z)/.08))
p.panel(TG,[(-52,-.082),(-20,-.052),(20,-.034),(60,-.030),(66,-.10),(61,-.205),(34,-.232),(4,-.262),(-26,-.232),(-57,-.205),(-58,-.13)],"shell",o1=.008,b=.0024,r=.007,step=.013,disp=dT,cuts=[[(4,-.03),(4,-.26)]])
p.panel(TG,[(60,-.213),(34,-.240),(4,-.270),(-26,-.240),(-56,-.213),(-48,-.314),(-22,-.337),(22,-.337),(50,-.318)],"shell",o1=.0072,b=.0022,r=.006,step=.013,disp=dT,cuts=[[(4,-.27),(4,-.335)]])
p.panel(TG,[(73,-.050),(100,-.046),(150,-.066),(160,-.16),(146,-.275),(112,-.322),(64,-.322),(70,-.22),(76,-.12)],"shell2",[[(98,-.130),(122,-.130),(116,-.240),(96,-.240)]],o1=.0075,b=.0024,r=.010,step=.0145)
p.panel(TG,[(94,-.126),(126,-.126),(120,-.244),(92,-.244)],"accent",o0=-.006,o1=.002,b=.001,r=.002,step=.0145)
p.panel(TG,[(202,-.090),(246,-.080),(290,-.094),(296,-.20),(302,-.312),(248,-.322),(212,-.285),(198,-.18)],"shell2",o1=.0065,b=.0024,r=.010,step=.0145)
HP=P("HipDisc.L","thigh.L",cS); HP.lathe(T((.040,0,-.004),X),[(0,0),(.034,0),(.034,.022),(.028,.027),(.024,.023),(0,.023)],"shell2",36,.002); HP.lathe(T((.060,0,-.004),X),[(0,0),(.018,0),(.018,.007),(0,.007)],"accent",28)
SN=Loft([(-.030,0,0,.039,.044,.040),(-.09,0,.002,.047,.050,.058),(-.15,0,.003,.047,.048,.064),(-.24,0,.002,.040,.043,.050),(-.33,0,0,.031,.036,.034),(-.38,0,0,.029,.033,.031)],2.6,.045)
p=P("ShinCore.L","shin.L",cF); p.cyl((-.042,0,0),(.042,0,0),.036,"frame",36,.003); p.cyl((0,-.002,-.28),(0,0,-.405),.019,"steel",24)
for s in(-1,1): p.lathe(T((s*.040,0,0),(s,0,0)),[(0,0),(.031,0),(.031,.007),(.025,.011),(0,.011)],"steel",34,.002); p.lathe(T((s*.050,0,0),(s,0,0)),[(0,0),(.0155,0),(.0155,.0045),(0,.0045)],"accent",24)
p.mir=True; p.piston((.017,.044,-.235),(.016,.036,-.400),.0072,"steel","steel",.5,"accent",1.3,rig=("Ankle","LeftLeg","LeftFoot")); p.mir=False
p=P("ShinShell_A.L","shin.L",bs("Leg","A","Standard")); p.full(SN,-.374,-.040,"frame",-.0085,14,34,.007)
dS=lambda a,z:.0105*max(0,1-abs(a)/62)
p.panel(SN,[(-40,-.052),(0,-.060),(40,-.052),(68,-.085),(71,-.17),(40,-.196),(20,-.262),(-20,-.262),(-40,-.196),(-71,-.17),(-68,-.085)],"shell",o1=.0078,b=.0024,r=.006,step=.0125,disp=dS,cuts=[[(0,-.055),(0,-.262)]])
p.panel(SN,[(71,-.178),(43,-.203),(23,-.269),(-23,-.269),(-43,-.203),(-71,-.178),(-66,-.29),(-58,-.349),(58,-.349),(66,-.29)],"shell",o1=.0068,b=.0022,r=.006,step=.0125,disp=dS,cuts=[[(0,-.268),(0,-.35)]])
p.panel(SN,[(82,-.070),(130,-.056),(180,-.052),(230,-.056),(278,-.070),(280,-.18),(262,-.262),(214,-.292),(180,-.276),(146,-.292),(98,-.262),(80,-.18)],"shell2",[[(172,-.10),(188,-.10),(187,-.215),(173,-.215)]],o1=.0075,b=.0024,r=.009,step=.013)
p.panel(SN,sym([(0,-.352),(44,-.352),(50,-.372),(0,-.377)]),"accent",o0=-.004,o1=.0095,b=.0015,r=.002,step=.012,disp=lambda a,z:.0075*max(0,1-abs(a)/62),cuts=[[(0,-.35),(0,-.38)]])
p=P("Knee_A.L","shin.L",bs("Leg","A","Standard"))
KN=Loft([(-.055,0,0,.040,.047,.04),(-.02,0,0,.042,.050,.04),(.02,0,0,.041,.047,.04),(.05,0,0,.034,.036,.04)],2.6,.045)
p.panel(KN,sym([(0,.044),(17,.044),(46,.012),(46,-.016),(22,-.050),(0,-.050)]),"shell",o0=-.004,o1=.008,b=.0026,r=.003,step=.010,disp=lambda a,z:.009*min(cl((48-abs(a))/28),cl((.05-z)/.035),cl((z+.056)/.035)),cuts=[[(-20,.012),(20,.012),(20,-.02),(-20,-.02),(-20,.012)]])
p.panel(KN,sym([(0,.009),(12,.009),(12,-.017),(0,-.017)]),"accent",o0=.012,o1=.0185,b=.0012,r=.002,step=.01)
# foot : sweeps run along -Y (toe direction)
p=P("FootCore.L","foot.L",cF); p.ball((0,0,0),.027,"frame",28); p.cyl((-.031,0,0),(.031,0,0),.0175,"steel",26,.002)
FM=T((0,0,0),(0,-1,0),(1,0,0)) # local z=-Y ; x=X ; y=Z*?
sg=1 if (FM@V((0,1,0))).z>0 else -1
def sw(p,secs,m,ch=.35,e=.002): p.oct(FM,[(a,cx,sg*cz,hx,hz) for a,cx,cz,hx,hz in secs],m,ch,e)
sw(p,[(-.066,0,-.084,.024,.0095),(-.045,0,-.085,.030,.0095),(.02,.002,-.085,.031,.0095),(.080,.003,-.085,.039,.0095)],"rubber")
sw(p,[(-.050,0,-.062,.020,.014),(-.030,0,-.050,.023,.026),(.020,0,-.050,.023,.026),(.060,.002,-.062,.030,.015),(.080,.003,-.068,.034,.010)],"frame")
p=P("FootShell.L","foot.L",cS)
sw(p,[(-.074,0,-.060,.019,.016),(-.050,0,-.053,.028,.023),(-.022,0,-.054,.0305,.021),(-.016,0,-.056,.030,.018)],"shell",.45,.003)
sw(p,[(.012,.001,-.044,.0285,.028),(.030,.001,-.051,.031,.023),(.060,.002,-.060,.0365,.0165),(.077,.003,-.064,.039,.0125)],"shell",.45,.003)
sw(p,[(.018,.001,-.018,.013,.004),(.034,.001,-.027,.014,.004),(.064,.002,-.0405,.016,.004)],"accent",.3,.0012)
p=P("Toes.L","toes.L",cF); p.cyl((-.034,0,0),(.040,0,0),.0105,"steel",20)
for cx,h,L in((-.017,.0185,.085),(.0215,.0180,.074)):
    sw(p,[(.004,cx,-.0185,h*.98,.0085),(L*.6,cx,-.0185,h*1.0,.0085),(L*.98,cx,-.0175,h*.74,.0075)],"rubber")
    sw(p,[(.006,cx,-.003,h*.95,.0115),(L*.45,cx,-.004,h,.0105),(L*.8,cx,-.007,h*.92,.0075),(L,cx,-.011,h*.68,.005)],"shell",.5,.003)
# ================= HEAVY BUILD =================
circ=lambda LF,a0,z0,r_,n=28:[(a0+degrees(r_*cos(2*pi*k/n)/LF.R),z0+r_*sin(2*pi*k/n)) for k in range(n)]
CHB=Loft([(-.055,0,0,.090,.078,.072),(-.01,0,0,.110,.100,.090),(.05,0,0,.136,.120,.107),(.11,0,0,.154,.131,.117),(.165,0,0,.160,.127,.119),(.205,0,0,.146,.106,.107),(.235,0,0,.110,.074,.084),(.255,0,0,.068,.050,.060)],3.4,.125)
p=P("Torso_B","chest",bs("Torso","B","Heavy")); p.full(CHB,-.052,.252,"frame",-.007,20,48,.006)
dHB=lambda a,z:.012*min(cl((76-abs(a))/38),cl((z-.035)/.045),cl((.232-z)/.05))
p.panel(CHB,sym([(0,.202),(15,.212),(38,.206),(52,.190),(59,.150),(63,.106),(57,.080),(30,.062),(14,.054),(0,.054)]),"shell",[circ(CHB,0,.128,.0315)],o1=.011,b=.003,r=.007,step=.013,disp=dHB,cuts=[[(38,.19),(38,.08)],[(-38,.19),(-38,.08)]])
nr=V((0,-1,0)); RM=T(V((0,-.131,.128)),nr)
p.lathe(RM,[(0,-.004),(.0305,-.004),(.0305,.024),(.0255,.029),(.0225,.022),(0,.022)],"steel",40,.0015); p.lathe(RM,[(.0225,.021),(.0195,.021),(.0195,.026),(.0225,.026)],"accent",40,.0006,loop=True); p.lathe(RM,[(0,.020),(.0150,.020),(.0135,.0245),(0,.0255)],"glow",32,.0005)
for k in range(3): p.prism(RM@Matrix.Translation((0,0,.0225))@RZ(60*k),[(-.0205,-.0014),(.0205,-.0014),(.0205,.0014),(-.0205,.0014)],.0045,"frame",.0005,.0005)
p.panel(CHB,sym([(0,.044),(14,.044),(31,.052),(58,.069),(66,.060),(64,.022),(34,.006),(0,.004)]),"shell2",o1=.010,b=.0026,r=.005,step=.014)
p.panel(CHB,sym([(0,-.006),(34,-.004),(63,.012),(65,-.020),(48,-.040),(0,-.045)]),"shell",o1=.009,b=.0024,r=.005,step=.014)
p.mir=True
p.panel(CHB,[(73,.096),(88,.102),(105,.096),(105,.006),(88,-.016),(73,.002)],"shell2",[[(80,.070),(98,.070),(98,.062),(80,.062)],[(80,.052),(98,.052),(98,.044),(80,.044)],[(80,.034),(98,.034),(98,.026),(80,.026)]],o1=.008,b=.002,r=.005,step=.013)
GG=Loft([(.225,0,.002,.100,.084,.088),(.262,0,.004,.090,.080,.082),(.302,0,.006,.095,.088,.088)],2.2,.09)
p.panel(GG,[(22,.246),(60,.243),(100,.243),(148,.246),(148,.266),(104,.286),(62,.292),(30,.276)],"shell",o0=0,o1=.0075,b=.0024,r=.007,step=.011)
p.panel(GG,[(40,.262),(100,.262),(100,.268),(40,.268)],"accent",o0=.004,o1=.0095,b=.001,r=.001,step=.011)
p.panel(CHB,[(111,.196),(126,.214),(152,.218),(150,.040),(130,.020),(111,.030)],"shell",o1=.010,b=.0026,r=.008,step=.014)
p.cyl((.060,.158,.012),(.060,.158,.176),.0165,"steel",28,.003); p.cyl((.060,.158,.166),(.060,.158,.182),.0190,"accent",28,.002); p.cyl((.060,.158,.004),(.060,.158,.020),.0190,"shell2",28,.002); p.cyl((.060,.158,.181),(.060,.158,.1835),.0125,"rubber",24,.0005)
p.mir=False
p.oct(T((0,.134,0)),[(-.012,0,-.006,.040,.018),(.018,0,0,.056,.034),(.140,0,0,.056,.034),(.170,0,-.008,.042,.022)],"shell2",.4,.003)
BP=Matrix(((-1,0,0,0),(0,0,1,.1665),(0,1,0,0),(0,0,0,1)))
p.prism(BP,[(-.036,.030),(.036,.030),(.036,.128),(-.036,.128)],.005,"shell",.0018,.006,[[(-.026,z),(.026,z),(.026,z+.0075),(-.026,z+.0075)] for z in(.044,.060,.076,.092,.108)])
# pauldrons
sp=lambda ax,ay,az_:(lambda d:1/sqrt((d.x/ax)**2+(d.y/ay)**2+(d.z/az_)**2))
SB=Az((0,0,.002),(.80,0,.60),sp(.074,.078,.076),.075); sb=lambda L:[SB.uvp(V((0,0,.002))+V(q)) for q in L]
p=P("Shoulder_B.L","upper_arm.L",bs("Shoulder","B","Pauldron"))
p.panel(SB,sb([(-.12,0,1),(-.04,-.62,.78),(.12,-1,.22),(.30,-1,-.48),(.62,-.62,-.86),(.80,0,-.96),(.62,.62,-.86),(.30,1,-.48),(.12,1,.22),(-.04,.62,.78)]),"shell2",o0=-.004,o1=.004,b=.002,r=.010,step=.013)
p.panel(SB,sb([(.02,0,1),(.10,-.55,.82),(.34,-.90,.34),(.62,-.80,-.18),(.90,-.42,-.42),(1,0,-.46),(.90,.42,-.42),(.62,.80,-.18),(.34,.90,.34),(.10,.55,.82)]),"shell",o0=.002,o1=.0125,b=.003,r=.012,step=.013)
p.panel(SB,sb([(.26,-.09,.96),(.96,-.10,-.10),(1,0,-.20),(.96,.10,-.10),(.26,.09,.96),(.22,0,1)]),"accent",o0=.010,o1=.0165,b=.0016,r=.003,step=.013)
# arms
p=P("UpperArm_B.L","upper_arm.L",bs("Arm","B","Gauntlet"))
UB=Loft([(-.045,.003,0,.042,.047,.047),(-.09,.004,0,.048,.054,.054),(-.16,.004,0,.048,.053,.053),(-.225,.002,0,.043,.046,.046),(-.25,0,0,.038,.040,.040)],3.4,.047)
p.full(UB,-.232,-.055,"frame",-.007,10,32,.005)
p.panel(UB,[(-20,-.066),(90,-.054),(200,-.066),(204,-.150),(172,-.208),(90,-.236),(8,-.208),(-24,-.150)],"shell",o1=.008,b=.0024,r=.007,step=.012)
for z in(-.125,-.150,-.175): p.panel(UB,[(66,z),(90,z-.013),(114,z),(114,z-.010),(90,z-.023),(66,z-.010)],"accent",o0=.004,o1=.0100,b=.0012,r=.001,step=.012)
p.panel(UB,[(216,-.080),(324,-.080),(320,-.195),(220,-.195)],"shell2",o1=.006,b=.002,r=.006,step=.012)
p=P("Forearm_B.L","forearm.L",bs("Arm","B","Gauntlet"))
FB=Loft([(-.030,0,0,.039,.041,.041),(-.075,.002,0,.054,.056,.056),(-.14,.002,0,.055,.056,.056),(-.20,0,0,.047,.049,.049),(-.24,0,0,.043,.045,.045)],3.8,.052)
p.full(FB,-.236,-.036,"frame",-.0075,12,36,.005)
p.panel(FB,[(26,-.060),(90,-.048),(154,-.060),(154,-.200),(90,-.222),(26,-.200)],"shell",[[(64,z),(116,z),(116,z-.008),(64,z-.008)] for z in(-.084,-.100,-.116)],o1=.009,b=.0024,r=.006,step=.012)
p.panel(FB,[(82,-.140),(98,-.140),(98,-.208),(90,-.214),(82,-.208)],"accent",o0=.005,o1=.0135,b=.0018,r=.002,step=.012)
p.panel(FB,[(-60,-.066),(16,-.060),(16,-.202),(-60,-.202)],"shell2",o1=.008,b=.0024,r=.006,step=.012); p.panel(FB,[(164,-.060),(240,-.066),(240,-.202),(164,-.202)],"shell2",o1=.008,b=.0024,r=.006,step=.012)
p.lathe(T((0,0,-.243)),[(.0155,.004),(.031,.004),(.033,0),(.047,0),(.0525,.006),(.0525,.024),(.047,.030),(.0155,.030)],"shell2",40,.0018,loop=True); p.lathe(T((0,0,-.243)),[(.045,.0115),(.0540,.0115),(.0540,.0180),(.045,.0180)],"accent",40,.0008,loop=True)
# hips
PB=Loft([(-.085,0,0,.029,.046,.045),(-.055,0,0,.043,.065,.062),(-.02,0,0,.076,.082,.081),(.02,0,0,.098,.088,.090),(.05,0,0,.096,.084,.083),(.068,0,0,.084,.072,.070)],3.0,.086)
p=P("Pelvis_B","pelvis",bs("Hips","B","Belt")); p.full(PB,.012,.062,"frame",-.003,6,44,.005)
p.panel(PB,sym([(0,.060),(26,.060),(32,.050),(32,.030),(26,.020),(0,.020)]),"shell",o1=.013,b=.003,r=.003,step=.012); p.panel(PB,sym([(0,.050),(16,.050),(16,.030),(0,.030)]),"accent",o0=.010,o1=.0165,b=.0016,r=.002,step=.012)
p.panel(PB,sym([(0,.013),(28,.013),(33,-.004),(23,-.058),(11,-.083),(0,-.083)]),"shell2",o1=.0105,b=.0026,r=.005,step=.012,disp=lambda a,z:.006*g(a,0,14))
p.panel(PB,[(154,.056),(206,.056),(200,-.030),(188,-.070),(172,-.070),(160,-.030)],"shell2",o1=.009,b=.0024,r=.006,step=.012)
p.mir=True; p.panel(PB,[(37,.057),(150,.057),(150,.023),(37,.023)],"shell2",o1=.0065,b=.002,r=.003,step=.013)
for a in(46,72,108): p.panel(PB,[(a,.060),(a+20,.060),(a+20,.016),(a+17,.012),(a+3,.012),(a,.016)],"shell",o0=.003,o1=.0215,b=.004,r=.003,step=.012); p.panel(PB,[(a,.046),(a+20,.046),(a+20,.040),(a,.040)],"accent",o0=.018,o1=.0232,b=.0008,r=.001,step=.012)
p=P("Waist_B","spine",bs("Hips","B","Belt"))
for a,b,m in((.092,.052,"shell"),(.046,.006,"shell2"),(.000,-.040,"shell")):
    p.wf=WZ(1.055+(a+b)/2); p.panel(AB,sym([(0,a),(38,a),(50,a-.010),(50,b+.010),(38,b),(0,b)]),m,o0=-.006,o1=.013,b=.0034,r=.004,step=.012)
# legs
p=P("Thigh_B.L","thigh.L",bs("Leg","B","Armoured"))
TB=Loft([(-.020,.004,0,.053,.061,.055),(-.07,.007,0,.067,.076,.069),(-.15,.007,0,.069,.080,.074),(-.25,.005,0,.062,.071,.064),(-.33,.002,0,.053,.060,.054),(-.365,0,0,.047,.052,.048)],3.2,.066)
dTB=lambda a,z:.010*max(0,1-abs(a-2)/60)*min(1,cl((-.02-z)/.08))
p.full(TB,-.340,-.035,"frame",-.009,16,40,.007)
p.panel(TB,[(-50,-.088),(-20,-.056),(20,-.040),(58,-.036),(64,-.12),(60,-.216),(2,-.246),(-52,-.216),(-58,-.13)],"shell",o1=.009,b=.0028,r=.008,step=.014,disp=dTB)
p.panel(TB,[(-24,-.112),(2,-.094),(28,-.108),(26,-.176),(2,-.196),(-22,-.176)],"shell2",o0=.006,o1=.0155,b=.0026,r=.004,step=.013,disp=dTB)
p.panel(TB,[(60,-.226),(2,-.257),(-52,-.226),(-46,-.328),(-20,-.342),(22,-.342),(52,-.332)],"shell",o1=.0085,b=.0026,r=.007,step=.014,disp=dTB)
p.panel(TB,[(72,-.056),(116,-.054),(152,-.080),(152,-.290),(118,-.326),(72,-.326)],"shell2",o1=.0095,b=.0028,r=.009,step=.014); p.panel(TB,[(86,-.110),(130,-.110),(130,-.122),(86,-.122)],"accent",o0=.006,o1=.0118,b=.0012,r=.001,step=.014); p.panel(TB,[(86,-.134),(130,-.134),(130,-.146),(86,-.146)],"accent",o0=.006,o1=.0118,b=.0012,r=.001,step=.014)
p.panel(TB,[(166,-.090),(294,-.092),(298,-.200),(296,-.316),(220,-.320),(166,-.290)],"shell2",o1=.0075,b=.0026,r=.010,step=.014)
p=P("Shin_B.L","shin.L",bs("Leg","B","Armoured"))
SB_=Loft([(-.030,0,0,.043,.049,.046),(-.09,0,.002,.055,.059,.066),(-.16,0,.003,.057,.060,.071),(-.25,0,.002,.053,.057,.061),(-.32,0,0,.050,.054,.053),(-.374,0,0,.054,.059,.055)],3.0,.055)
dSB=lambda a,z:.010*max(0,1-abs(a)/60)
p.full(SB_,-.370,-.040,"frame",-.0085,14,40,.007)
p.panel(SB_,sym([(0,-.062),(36,-.054),(66,-.086),(70,-.196),(58,-.238),(0,-.262)]),"shell",o1=.009,b=.0028,r=.007,step=.013,disp=dSB,cuts=[[(0,-.06),(0,-.26)]])
p.panel(SB_,sym([(0,-.273),(58,-.248),(84,-.246),(84,-.367),(0,-.367)]),"shell2",o1=.0105,b=.003,r=.005,step=.013,disp=dSB,cuts=[[(0,-.27),(0,-.366)]]); p.panel(SB_,[(94,-.246),(266,-.246),(266,-.365),(94,-.365)],"shell2",o1=.0100,b=.003,r=.005,step=.014)
p.panel(SB_,sym([(0,-.300),(54,-.278),(54,-.290),(0,-.313)]),"accent",o0=.005,o1=.0128,b=.0012,r=.001,step=.013,disp=dSB)
p.panel(SB_,[(82,-.074),(130,-.058),(230,-.058),(278,-.074),(280,-.200),(264,-.236),(96,-.236),(80,-.200)],"shell",[[(150,z),(210,z),(210,z-.009),(150,z-.009)] for z in(-.110,-.130,-.150)],o1=.009,b=.0026,r=.009,step=.014)
p=P("Knee_B.L","shin.L",bs("Leg","B","Armoured"))
KB=Loft([(-.066,0,0,.046,.054,.045),(-.02,0,0,.050,.060,.045),(.02,0,0,.050,.058,.045),(.064,0,0,.040,.044,.045)],2.9,.052)
p.panel(KB,sym([(0,.057),(22,.053),(52,.018),(52,-.022),(26,-.054),(0,-.060)]),"shell",o0=-.006,o1=.010,b=.0032,r=.004,step=.011,disp=lambda a,z:.012*min(cl((54-abs(a))/30),cl((.062-z)/.04),cl((z+.064)/.04)))
p.panel(KB,sym([(0,.022),(15,.016),(15,-.018),(0,-.026)]),"shell2",o0=.016,o1=.0255,b=.002,r=.002,step=.011)
# ================= LIGHT BUILD =================
CHC=Loft([(-.055,0,0,.080,.063,.061),(-.01,0,0,.085,.070,.068),(.05,0,0,.093,.077,.074),(.11,0,0,.106,.085,.082),(.165,0,0,.119,.089,.088),(.205,0,0,.117,.085,.088),(.235,0,0,.097,.066,.078),(.255,0,0,.068,.050,.060)],2.3,.10)
p=P("Torso_C","chest",bs("Torso","C","Ribs")); p.full(CHC,-.052,.252,"frame",-.006,20,44,.006); spine_blocks(p,CHC,-.040,.032,9,1.05)
p.panel(CHC,sym([(0,.224),(5.5,.224),(8.5,.170),(7.5,.020),(4.5,-.047),(0,-.047)]),"accent",o1=.0115,b=.0026,r=.002,step=.013); p.panel(CHC,[(-2.2,.150),(2.2,.150),(1.7,.020),(-1.7,.020)],"glow",o0=.006,o1=.0132,b=.0008,r=.001,step=.013)
p.mir=True
for i in range(4):
    z=-.043+i*.045; p.panel(CHC,[(11.5,z+.001),(40,z-.005),(80,z+.006),(120,z+.017),(157,z+.019),(157,z+.036),(120,z+.036),(80,z+.027),(40,z+.016),(11.5,z+.021)],"shell",o1=.0095,b=.0026,r=.005,step=.012)
p.panel(CHC,[(12,.147),(40,.139),(66,.152),(64,.190),(40,.212),(22,.218),(12,.210)],"shell2",o1=.0085,b=.0024,r=.007,step=.012); p.panel(CHC,[(114,.176),(136,.170),(158,.172),(160,.214),(136,.212),(116,.198)],"shell2",o1=.0085,b=.0024,r=.007,step=.012)
p=P("Shoulder_C.L","upper_arm.L",bs("Shoulder","C","Disc"))
p.lathe(T((.026,0,0),X),[(0,0),(.036,0),(.036,.011),(.030,.0185),(.0225,.0145),(0,.0145)],"shell2",36,.0018); p.lathe(T((.026,0,0),X),[(0,.012),(.0145,.012),(.0145,.0200),(0,.0200)],"accent",28,.0014)
SC=Az((0,0,0),(.2,0,1),lambda d:.0425,.045)
p.panel(SC,[SC.uvp(V(q)) for q in [(-.16,-1,.10),(-.16,-.6,.8),(-.16,0,1),(-.16,.6,.8),(-.16,1,.10),(.26,1,.10),(.26,.6,.8),(.26,0,1),(.26,-.6,.8),(.26,-1,.10)]],"shell",o0=-.002,o1=.0060,b=.002,r=.004,step=.010)
p=P("UpperArm_C.L","upper_arm.L",bs("Arm","C","Blade"))
UC=Loft([(-.045,0,0,.026,.028,.028),(-.09,0,0,.030,.032,.032),(-.16,0,0,.028,.030,.030),(-.225,0,0,.025,.027,.027),(-.25,0,0,.024,.026,.026)],2.4,.031)
p.full(UC,-.235,-.050,"frame",-.004,10,28,.004)
p.panel(UC,[(36,-.066),(90,-.050),(144,-.066),(136,-.150),(90,-.236),(44,-.150)],"shell",o1=.0075,b=.0022,r=.005,step=.010); p.panel(UC,[(78,-.092),(102,-.092),(98,-.160),(90,-.176),(82,-.160)],"accent",o0=.004,o1=.0095,b=.0012,r=.001,step=.010)
p.tube([(-.010,-.027,-.052),(-.006,-.033,-.10),(-.010,-.032,-.16),(-.004,-.025,-.235)],.0038,"cable"); p.tube([(-.018,-.022,-.052),(-.016,-.028,-.10),(-.018,-.026,-.16),(-.012,-.020,-.235)],.0034,"rubber")
p.piston((-.004,.036,-.066),(-.002,.030,-.232),.0066,"steel","steel",.55,"accent",1.35)
p=P("Forearm_C.L","forearm.L",bs("Arm","C","Blade"))
FC=Loft([(-.030,0,0,.029,.031,.031),(-.075,0,0,.032,.034,.034),(-.14,0,0,.027,.029,.029),(-.20,0,0,.023,.024,.024),(-.24,0,0,.022,.023,.023)],2.4,.032)
p.full(FC,-.232,-.034,"frame",-.004,12,28,.004)
p.panel(FC,[(34,-.052),(90,-.040),(146,-.052),(138,-.145),(116,-.214),(64,-.214),(42,-.145)],"shell",[[(80,-.082),(100,-.082),(98,-.172),(82,-.172)]],o1=.0080,b=.0022,r=.005,step=.010); p.panel(FC,[(76,-.078),(104,-.078),(102,-.176),(78,-.176)],"cable",o0=-.003,o1=.002,b=.0008,r=.001,step=.010)
p.panel(FC,[(226,-.070),(314,-.070),(304,-.170),(236,-.170)],"shell2",o1=.0060,b=.0018,r=.005,step=.010)
for s in(-1,1): p.piston((-.002,s*.037,-.062),(-.001,s*.028,-.222),.0056,"steel","steel",.55,"accent",1.3)
p.lathe(T((0,0,-.243)),[(.0155,.003),(.027,.003),(.0295,.006),(.0295,.015),(.027,.018),(.0155,.018)],"accent",32,.0012,loop=True)
p=P("Pelvis_C","pelvis",bs("Hips","C","Wing"))
p.panel(PV,sym([(0,.044),(15,.048),(20,.022),(12,-.062),(0,-.081)]),"shell",o1=.0080,b=.0024,r=.004,step=.011,disp=lambda a,z:.006*g(a,0,12)); p.panel(PV,sym([(0,.026),(6,.026),(3.5,-.030),(0,-.040)]),"accent",o0=.006,o1=.0115,b=.0012,r=.001,step=.011,disp=lambda a,z:.006*g(a,0,12))
p.panel(PV,[(168,.048),(192,.048),(188,-.052),(172,-.052)],"shell2",o1=.0075,b=.002,r=.004,step=.012)
p.mir=True; p.panel(PV,[(38,.020),(62,.046),(92,.061),(150,.050),(140,.034),(100,.040),(74,.022),(52,-.004)],"shell",o1=.0095,b=.0024,r=.005,step=.011)
p=P("Waist_C","spine",bs("Hips","C","Wing"))
for i in range(4):
    z=.078-i*.034; p.wf=WZ(1.055+z); p.panel(AB,sym([(0,z+.013),(13,z+.004),(13,z-.004),(0,z-.013)]),"shell",o0=-.006,o1=.0065,b=.0018,r=.002,step=.010)
p=P("Thigh_C.L","thigh.L",bs("Leg","C","Runner"))
TC=Loft([(-.020,0,0,.041,.045,.041),(-.07,0,0,.047,.052,.046),(-.15,0,0,.045,.052,.046),(-.25,0,0,.038,.044,.039),(-.33,0,0,.033,.037,.034),(-.365,0,0,.031,.035,.033)],2.4,.047)
dTC=lambda a,z:.009*max(0,1-abs(a)/44)*min(1,cl((-.03-z)/.06))
p.full(TC,-.340,-.030,"frame",-.005,16,34,.006)
p.panel(TC,[(-36,-.088),(0,-.058),(40,-.048),(46,-.140),(28,-.280),(0,-.338),(-26,-.280),(-44,-.150)],"shell",o1=.0080,b=.0026,r=.006,step=.012,disp=dTC,cuts=[[(0,-.06),(0,-.335)]])
p.panel(TC,[(60,-.062),(94,-.050),(130,-.076),(124,-.190),(94,-.310),(66,-.190)],"shell2",[[(84,-.100),(106,-.100),(102,-.200),(88,-.200)]],o1=.0080,b=.0024,r=.006,step=.012); p.panel(TC,[(80,-.096),(110,-.096),(106,-.204),(84,-.204)],"accent",o0=-.003,o1=.0025,b=.001,r=.001,step=.012)
p.panel(TC,[(232,-.096),(292,-.100),(290,-.190),(262,-.280),(238,-.190)],"shell2",o1=.0065,b=.0022,r=.006,step=.012)
p=P("Shin_C.L","shin.L",bs("Leg","C","Runner"))
SC_=Loft([(-.030,0,0,.033,.037,.033),(-.09,0,.001,.036,.040,.044),(-.15,0,.002,.034,.038,.046),(-.24,0,.001,.028,.032,.036),(-.33,0,0,.024,.028,.027),(-.38,0,0,.024,.027,.026)],2.4,.037)
p.full(SC_,-.374,-.038,"frame",-.004,14,32,.005)
p.panel(SC_,sym([(0,-.058),(28,-.062),(50,-.105),(42,-.230),(24,-.345),(0,-.362)]),"shell",o1=.0080,b=.0024,r=.005,step=.011,disp=lambda a,z:.010*max(0,1-abs(a)/48),cuts=[[(0,-.06),(0,-.36)]])
for s in(1,-1): p.panel(SC_,[(s*108,-.080),(s*150,-.062),(s*170,-.072),(s*170,-.190),(s*150,-.260),(s*122,-.180)],"shell2",o1=.0075,b=.0022,r=.006,step=.011)
p=P("Knee_C.L","shin.L",bs("Leg","C","Runner"))
p.lathe(T((0,-.026,0),(0,-1,0)),[(0,0),(.0265,0),(.0265,.014),(.020,.021),(0,.021)],"shell",34,.002); p.lathe(T((0,-.026,0),(0,-1,0)),[(0,.018),(.0115,.018),(.0115,.0245),(0,.0245)],"accent",26,.0012)
# ================= HAIR =================
HC=V((0,.004,.13)); ow=lambda p:(p-V((0,.004,min(p.z,.13)))).normalized()
AH=Az(HC,(0,0,1),HEAD,.1)
def scalp(az,rho,off):
    a=radians(az); r=radians(rho); d=V((sin(a)*sin(r),-cos(a)*sin(r),cos(r))); q=AH.hit(d); return q+(q-HC).normalized()*off
HR={}
c=coll("Hair_A_Slick",cX); HR["A"]=c; p=P("Hair_A_Slick","head",c)
cap=lambda L:[AH.uvp(scalp(a,r,0)) for a,r in L]+[AH.uvp(scalp(-a,r,0)) for a,r in reversed(L) if a not in(0,180)]
p.panel(AH,cap([(0,49),(25,50),(48,55),(66,64),(86,68),(108,76),(135,88),(160,96),(180,98)]),"hair",o0=.002,o1=.0125,b=.004,r=.012,step=.013)
for lay,(xs,w,lift) in enumerate([([-1,-.72,-.44,-.15,.15,.44,.72,1],.0165,0),([-.8,-.52,-.26,0,.26,.52,.8],.0155,.009)]):
    for x in xs:
        k=1-abs(x)**1.8; ax=abs(x); s=.92 if lay else 1
        pts=[scalp(x*52,50+3*ax,.006),V((x*.056*s,-.082+.020*ax,.216+.016*k-.014*ax+lift)),V((x*.064*s,-.040+.010*ax,.243+.018*k-.034*ax+lift)),V((x*.069*s,.025,.247+.014*k-.052*ax+lift)),
             V((x*.067*s,.090,.222+.010*k-.058*ax+lift)),V((x*.056*s,.127,.178+.008*k-.050*ax+lift)),V((x*.040*s,.143+.008*k,.130+.010*k-.030*ax+lift))]
        p.tube(pts,lambda t:w*(min(1,.6+t*3)*(1-max(0,t-.62)/.38*.80)),"hair",10,5,ow,.55)
c=coll("Hair_B_Cables",cX); HR["B"]=c; p=P("Hair_B_Cables","head",c)
import random; rg=random.Random(4)
for ring,(rho,n,span) in enumerate([(8,7,140),(27,11,148),(46,13,122),(64,13,104)]):
    for i in range(n):
        d0=span*(2*i/(n-1)-1); back=abs(d0)/span; r0=.0068+.0012*rg.random(); off=.009+.0055*(3-ring); jit=rg.uniform(-2.5,2.5)
        azf=lambda a:180+d0*(1-.34*max(0,min(1,(a-rho)/(84-rho)))*(1 if abs(d0)>70 else .3))
        pts=[scalp(azf(rho),rho,.001),scalp(azf(rho+6),rho+6,.007),scalp(azf(rho+15)+jit*.5,rho+15,off)]; a=rho+30
        while a<97: pts.append(scalp(azf(a)+jit,a,off)); a+=15
        q=pts[-1]; out=V((q.x,q.y,0)).normalized(); L=(.23 if back<.6 else .15)+rg.uniform(-.03,.02)
        for k in range(1,5): pts.append(q+V((0,0,-L*k/4))+out*(.008*sin(k*.8))+V((rg.uniform(-.003,.003),rg.uniform(-.002,.003)+.002*k,0)))
        p.tube(pts,lambda t,r0=r0:r0*(1 if t<.93 else .8),"hair",8,3)
        if i%2==0:
            d=(pts[-2]-pts[-3]).normalized(); p.cyl(pts[-2]-d*.007,pts[-2]+d*.007,r0*1.35,"accent",12)
p.panel(AH,cap([(0,46),(28,48),(50,54),(75,64),(105,74),(140,84),(180,88)]),"shell2",o0=.002,o1=.0115,b=.003,r=.012,step=.013)
p.panel(AH,[(.022*cos(k*pi/4),.022*sin(k*pi/4)) for k in range(8)],"accent",o0=.004,o1=.0165,b=.003,r=.004,step=.012)
c=coll("Hair_C_Panels",cX); HR["C"]=c; p=P("Hair_C_Panels","head",c)
def lock(az,rho,L,w,off,end=1.):
    pts=[scalp(az*.9,rho,off*.6),scalp(az,rho+18,off)]; a=rho+36
    while a<92: pts.append(scalp(az,a,off)); a+=18
    q=pts[-1]; out=V((q.x,q.y,0)).normalized()
    if L>0:
        for k in range(1,5): pts.append(q+V((0,0,-L*k/4))+out*(.004*sin(k*.9)-.004*k*k/4))
    p.tube(pts,lambda t:w*(min(1,.5+t*2.2))*(1 if t<.8 else 1-(t-.8)*1.6*end),"hair",10,4,ow,.26)
for i in range(9): az=180+(i-4)*27; lock(az,10,.135+.02*(i%2),.0235,.012+.004*(i%2))
for i in range(8): az=180+(i-3.5)*27; lock(az,16,.115,.022,.0225)
for s in(-1,1): lock(s*62,14,.150,.0165,.0155); lock(s*50,12,0,.013,.012)
for a,r in((-37,.0135),(-19,.0135),(0,.0140),(19,.0135),(37,.0135)):
    p.tube([scalp(a*.7,6,.010),scalp(a*.85,24,.013),scalp(a*.95,42,.014),scalp(a,56,.013),scalp(a,66,.012)],lambda t:r*min(1,.6+t*1.6)*(1 if t<.85 else .92),"hair",10,4,ow,.3)
exec(compile(open(DIR+"/fem_body.py",encoding="utf-8").read(),"fem_body.py","exec"),globals())
# ---------- build objects ----------
MIX="mixamorig:"
def pos(n): return J[n][1].translation.copy()
B={}  # name:(parent,head,tail,z axis)
UP,FW,BK,DN=V((0,0,1)),V((0,-1,0)),V((0,1,0)),V((0,0,-1))
B["root"]=(None,V((0,0,0)),V((0,0,.2)),FW)
spn=[("Hips",(0,0,.95)),("Spine",(0,.006,1.03)),("Spine1",(0,.009,1.115)),("Spine2",(0,.01,1.20)),("Neck",(0,.02,1.455)),("Head",(0,0,1.555)),("HeadTop_End",(0,0,1.797)),(None,(0,0,1.847))]
for i in range(7): B[spn[i][0]]=(spn[i-1][0] if i else "root",V(spn[i][1]),V(spn[i+1][1]),FW)
def chain(par,names,pts,z):
    for i,n in enumerate(names):
        t=pts[i+1] if i+1<len(pts) else pts[i]+(pts[i]-pts[i-1]).normalized()*.02
        B[n]=(par,pts[i],t,z); par=n
chain("Spine2",["LeftShoulder","LeftArm","LeftForeArm","LeftHand"],[pos("clavicle.L"),pos("upper_arm.L"),pos("forearm.L"),pos("hand.L"),pos("middle_1.L")],BK)
LEN={k:L[2] for k,(y,L,s_) in FING.items()}; LEN["thumb"]=TH[2]
for k in LEN:
    q=[pos(f"{k}_{i}.L") for i in(1,2,3)]; chain("LeftHand",[f"LeftHand{k.title()}{i}" for i in(1,2,3,4)],q+[J[f"{k}_3.L"][1]@V((0,0,-LEN[k]))],BK)
chain("Hips",["LeftUpLeg","LeftLeg","LeftFoot"],[pos("thigh.L"),pos("shin.L"),pos("foot.L"),pos("toes.L")],BK)
chain("LeftFoot",["LeftToeBase","LeftToe_End"],[pos("toes.L"),pos("toes.L")+V((0,-.085,0))],DN); p_,h_,t_,z_=B["LeftFoot"]; B["LeftFoot"]=(p_,h_,t_,DN)
mx=lambda v:V((-v.x,v.y,v.z))
for n in [n for n in B if n.startswith("Left")]:
    p_,h_,t_,z_=B[n]; arm=not any(k in n for k in("Leg","Foot","Toe")); B[swap(n)]=(swap(p_),mx(h_),mx(t_),-z_ if arm else z_)
BN=lambda n:n if n=="root" or n.startswith("HLP_") else MIX+n
ad=bpy.data.armatures.new(PFX+"Rig"); rig=bpy.data.objects.new(PFX+"Rig",ad); cJ.objects.link(rig); ad.display_type='STICK'; rig.show_in_front=True
vl=sc.view_layers[0]; win=bpy.data.window_managers[0].windows[0]
with bpy.context.temp_override(window=win,scene=sc,view_layer=vl,active_object=rig,object=rig,selected_objects=[rig]):
    vl.objects.active=rig; rig.select_set(True); bpy.ops.object.mode_set(mode='EDIT')
    eb=ad.edit_bones
    for n,(p_,h,t,z) in B.items(): e=eb.new(BN(n)); e.head,e.tail=h,t; e.align_roll(z); e.parent=eb[BN(p_)] if p_ else None
    for n,(A,C,a,b) in PIST.items():
        d=(b-a).normalized(); z=UP if abs(d.z)<.7 else FW
        for sfx,h,t,par in(("_anchor",b,b+d*.015,BN(C)),("_sleeve",a,a.lerp(b,.5),BN(A)),("_rod",b,b+d*.02,n+"_sleeve")):
            e=eb.new(n+sfx); e.head,e.tail=h,t; e.align_roll(z); e.parent=eb[par]
    bpy.ops.object.mode_set(mode='OBJECT')
cm,ch=ad.collections.new("Skeleton"),ad.collections.new("Piston helpers")
for b in ad.bones: (ch if b.name.startswith("HLP_") else cm).assign(b); b.use_deform=not b.name.endswith("_anchor") and b.name!="root"
ch.is_visible=False
for n in PIST:
    c=rig.pose.bones[n+"_sleeve"].constraints.new('DAMPED_TRACK'); c.target=rig; c.subtarget=n+"_anchor"; c.track_axis='TRACK_Y'
    c=rig.pose.bones[n+"_rod"].constraints.new('COPY_LOCATION'); c.target=rig; c.subtarget=n+"_anchor"
# ---- face lights, driven from two properties on the rig
MOODS=[("CALM","Calm",(.0,.75,.62)),("HAPPY","Happy",(1.,.50,.01)),("CURIOUS","Curious",(.16,1.,.02)),("SAD","Sad",(.01,.07,1.)),("SCARED","Scared",(.42,.02,1.)),("ANGRY","Angry",(1.,.012,.008)),("ASLEEP","Asleep",(0,0,0))]
rig["mood"]=0; rig.id_properties_ui("mood").update(items=[(i,n,"Eye colour",j) for j,(i,n,c_) in enumerate(MOODS)],default=0,description="Mood shown by the eyes")
rig["voice"]=0.; rig.id_properties_ui("voice").update(min=0.,max=1.,soft_min=0.,soft_max=1.,default=0.,description="Jaw light level while talking")
def drive(sock,prop,expr):
    d=sock.driver_add("default_value").driver; d.type='SCRIPTED'; v=d.variables.new(); v.name="v"; v.type='SINGLE_PROP'; v.targets[0].id=rig; v.targets[0].data_path=f'["{prop}"]'; d.expression=expr
def facelight(m,prop,expr):
    nt=m.node_tree
    for n in [n for n in nt.nodes if n.type in("VALTORGB","VALUE")]: nt.nodes.remove(n)
    if nt.animation_data: nt.animation_data_clear()
    b=next(n for n in nt.nodes if n.type=="BSDF_PRINCIPLED"); r_=nt.nodes.new("ShaderNodeValToRGB"); r_.location=(b.location.x-320,b.location.y-300); r_.label="Mood colours"; cr_=r_.color_ramp; cr_.interpolation='CONSTANT'; k=len(MOODS)
    while len(cr_.elements)<k: cr_.elements.new(.99)
    for i,(_,_,c_) in enumerate(MOODS): cr_.elements[i].position=i/k; cr_.elements[i].color=(*c_,1)
    f_=nt.nodes.new("ShaderNodeValue"); f_.location=(r_.location.x-200,r_.location.y); f_.label="mood"; drive(f_.outputs[0],"mood",f"(v+0.5)/{k}")
    nt.links.new(f_.outputs[0],r_.inputs[0]); nt.links.new(r_.outputs[0],b.inputs["Emission Color"]); st_=b.inputs["Emission Strength"]
    if prop: drive(st_,prop,expr)
    else: st_.default_value=EYE
EYE=3.2
facelight(mats["eyes"],None,None); facelight(mats["voice"],"voice","v*3.2")
# ================= COLOUR SCHEMES =================
SCHEMES=[("STEEL","Steel"),("COPPER","Copper"),("BLACK","Blackened"),("GOLD","Gold"),("COBALT","Cobalt"),("CRIMSON","Crimson"),("HAZARD","Hazard"),("OLIVE","Olive")]
# per material and scheme: colour, worn-edge colour, roughness, paint (0 = bare or anodised metal, 1 = paint over metal)
_br=(.93,.72,.38); _st=(.82,.82,.81); _dk=(.50,.50,.50)
SCH=dict(
 shell=[((.62,.62,.61),_st,.30,0),((.78,.36,.21),(.96,.62,.45),.27,0),((.040,.042,.048),(.55,.55,.56),.34,0),((.90,.62,.24),(1.,.84,.50),.23,0),((.035,.13,.42),(.60,.68,.80),.27,0),((.36,.022,.030),(.85,.55,.50),.27,0),((.47,.165,.0015),(.60,.60,.60),.40,1),((.070,.088,.030),(.55,.55,.54),.50,1)],
 shell2=[((.135,.143,.158),_dk,.37,0),((.150,.075,.048),(.72,.42,.28),.40,0),((.016,.016,.019),(.36,.36,.37),.42,0),((.040,.036,.034),(.62,.46,.22),.36,0),((.110,.125,.155),(.50,.53,.58),.36,0),((.050,.046,.050),_dk,.38,0),((.045,.046,.050),(.48,.48,.48),.46,1),((.050,.055,.040),(.46,.46,.45),.55,1)],
 accent=[((.80,.52,.20),_br,.25,0),((.16,.42,.34),(.78,.46,.30),.42,0),((.52,.035,.030),(.85,.50,.45),.27,0),((.62,.62,.63),_st,.22,0),((.80,.80,.82),(.92,.92,.93),.20,0),((.88,.60,.24),(.98,.80,.46),.23,0),((.62,.62,.61),_st,.28,0),((.62,.17,.030),(.60,.58,.55),.45,1)],
 steel=[((.62,.63,.645),_st,.17,0),((.66,.56,.50),_st,.18,0),((.20,.205,.22),_st,.20,0),((.60,.60,.61),_st,.17,0),((.62,.64,.68),_st,.16,0),((.50,.50,.52),_st,.17,0),((.50,.50,.51),_st,.22,0),((.36,.36,.36),_st,.26,0)],
 cable=[(.42,.02,.02),(.02,.22,.20),(.42,.02,.02),(.03,.03,.035),(.62,.17,.01),(.04,.04,.045),(.03,.03,.035),(.45,.13,.01)])
_g=bpy.data.node_groups.get(PFX+"SchemeIndex")
if _g: bpy.data.node_groups.remove(_g)
SG=bpy.data.node_groups.new(PFX+"SchemeIndex","ShaderNodeTree"); SG.interface.new_socket(name="Index",in_out="OUTPUT",socket_type="NodeSocketFloat")
rig["scheme"]=0; rig.id_properties_ui("scheme").update(items=[(i,n,"Metal colour scheme",j) for j,(i,n) in enumerate(SCHEMES)],default=0,description="Metal colours of the whole robot")
def _sg():
    N=SG.nodes.new; L=SG.links.new; v=N("ShaderNodeValue"); v.label="robot scheme"; v.location=(-400,0)
    d=v.outputs[0].driver_add("default_value").driver; d.type='SCRIPTED'; w=d.variables.new(); w.name="v"; w.targets[0].id=rig; w.targets[0].data_path='["scheme"]'; d.expression="v"
    a=N("ShaderNodeAttribute"); a.attribute_type='OBJECT'; a.attribute_name="part_scheme"; a.label="part override"; a.location=(-400,-200)
    def M(op,x,y=None,z=None):
        n=N("ShaderNodeMath"); n.operation=op
        for i,s in enumerate((x,y,z)):
            if s is None: continue
            if isinstance(s,(int,float)): n.inputs[i].default_value=s
            else: L(s,n.inputs[i])
        return n.outputs[0]
    f=a.outputs["Fac"] if "Fac" in a.outputs else a.outputs["Factor"]; own=M('GREATER_THAN',f,.5)
    idx=M('ADD',M('MULTIPLY',own,M('SUBTRACT',f,1.)),M('MULTIPLY',M('SUBTRACT',1.,own),v.outputs[0]))
    o=N("NodeGroupOutput"); o.location=(600,0); L(M('DIVIDE',M('ADD',idx,.5),float(len(SCHEMES))),o.inputs[0])
_sg()
def scheme_mat(m,rows,base=None,rough0=None):
    nt=m.node_tree; N=nt.nodes.new; L=nt.links.new; by=lambda t:next(n for n in nt.nodes if n.type==t)
    ix=N("ShaderNodeGroup"); ix.node_tree=SG; ix.location=(-1100,300)
    def ramp(cols,y,label):
        r=N("ShaderNodeValToRGB"); r.location=(-850,y); r.label=label; cr=r.color_ramp; cr.interpolation='CONSTANT'
        while len(cr.elements)>1: cr.elements.remove(cr.elements[-1])
        cr.elements[0].position=0.; cr.elements[0].color=(*cols[0],1)
        for j,c in enumerate(cols[1:],1): cr.elements.new(j/len(cols)).color=(*c,1)
        L(ix.outputs[0],r.inputs[0]); return r.outputs[0]
    p=by("BSDF_PRINCIPLED")
    if base is None: L(ramp(rows,300,"scheme colour"),p.inputs["Base Color"]); return
    def M(op,*a,clamp=False):
        n=N("ShaderNodeMath"); n.operation=op; n.use_clamp=clamp
        for i,s in enumerate(a):
            if isinstance(s,(int,float)): n.inputs[i].default_value=s
            else: L(s,n.inputs[i])
        return n.outputs[0]
    mc=next(n for n in nt.nodes if n.type=="MIX" and n.data_type=="RGBA"); mf=next(n for n in nt.nodes if n.type=="MIX" and n.data_type=="FLOAT"); mr=by("MAP_RANGE")
    ci=[s for s in mc.inputs if s.type=='RGBA']; fi=[s for s in mf.inputs if s.type=='VALUE']; tb=ci[0].links[0].from_socket; rg=fi[1].links[0].from_socket; wearsum=mr.inputs["Value"].links[0].from_socket
    col=ramp([r[0] for r in rows],500,"scheme colour"); edge=ramp([r[1] for r in rows],250,"worn edge"); par=ramp([(r[2],r[3],0) for r in rows],0,"roughness, paint")
    sp=N("ShaderNodeSeparateColor"); L(par,sp.inputs[0]); ro,paint=sp.outputs[0],sp.outputs[1]
    dv=N("ShaderNodeVectorMath"); dv.operation='DIVIDE'; L(tb,dv.inputs[0]); dv.inputs[1].default_value=base
    fl=N("ShaderNodeMix"); fl.data_type='RGBA'; f2=[s for s in fl.inputs if s.type=='RGBA']; L(M('MULTIPLY',paint,.35),fl.inputs[0]); L(dv.outputs[0],f2[0]); f2[1].default_value=(1,1,1,1)
    ml=N("ShaderNodeVectorMath"); ml.operation='MULTIPLY'; L(next(s for s in fl.outputs if s.type=='RGBA'),ml.inputs[0]); L(col,ml.inputs[1]); L(ml.outputs[0],ci[0]); L(edge,ci[1])
    L(M('ADD',M('SUBTRACT',rg,rough0),ro),fi[1])
    # paint chips: hard-edged, along the edges plus a few on open surfaces
    uv=by("UVMAP"); nz=N("ShaderNodeTexNoise"); nz.inputs["Scale"].default_value=17.; nz.inputs["Detail"].default_value=7.; nz.inputs["Roughness"].default_value=.62; L(uv.outputs[0],nz.inputs["Vector"])
    ch=M('MAXIMUM',M('MULTIPLY',M('SUBTRACT',wearsum,.98),22.,clamp=True),M('MULTIPLY',M('SUBTRACT',nz.outputs[0],.655),40.,clamp=True))
    mask=M('ADD',M('MULTIPLY',mr.outputs[0],M('SUBTRACT',1.,paint)),M('MULTIPLY',ch,paint)); L(mask,mc.inputs[0]); L(mask,fi[0])
    L(M('MAXIMUM',M('SUBTRACT',1.,paint),mask),p.inputs["Metallic"])
    nn=by("NORMAL_MAP"); s0=nn.inputs["Strength"].default_value; L(M('MULTIPLY',M('SUBTRACT',1.,M('MULTIPLY',paint,.65)),s0),nn.inputs["Strength"])
BASE=dict(shell=((.62,.62,.61),.30),shell2=((.135,.143,.158),.37),accent=((.80,.52,.20),.25),steel=((.62,.63,.645),.17))
for k_,(c_,r_) in BASE.items(): scheme_mat(mats[k_],SCH[k_],c_,r_)
scheme_mat(mats["cable"],SCH["cable"])
def make(q,flip):
    side=lambda s_:s_[:-1]+"R" if flip else s_
    name,jn=side(q.name),side(q.joint); M=J[jn][1].to_3x3(); me=bpy.data.meshes.new(PFX+name); used=list(dict.fromkeys(q.m))
    me.from_pydata([M@V((-x if flip else x,y,z)) for x,y,z in q.v],[],q.f)
    for m in used: me.materials.append(mats[m])
    me.polygons.foreach_set("material_index",[used.index(m) for m in q.m])
    import zlib
    hs=zlib.crc32(name.encode()); ox,oy=(hs&1023)/1024,((hs>>10)&1023)/1024; sx=-1 if flip else 1
    me.uv_layers.new(name="UVMap").uv.foreach_set("vector",[c for f in q.UV for a,b in f for c in(sx*a/TILE+ox,b/TILE+oy)])
    me.color_attributes.new("Wear",'BYTE_COLOR','POINT').data.foreach_set("color",[c for w_ in q.WR for c in(w_,w_,w_,1.)])
    o=bpy.data.objects.new(PFX+name,me); q.coll.objects.link(o); groups={}
    for i,d in enumerate(q.W):
        for k,w in d.items(): groups.setdefault((BN(swap(k) if flip else k),round(w,4)),[]).append(i)
    for (k,w),idx in groups.items(): (o.vertex_groups.get(k) or o.vertex_groups.new(name=k)).add(idx,w,'REPLACE')
    bm=bmesh.new(); bm.from_mesh(me)
    bmesh.ops.dissolve_degenerate(bm,dist=1e-6,edges=bm.edges)
    bmesh.ops.join_triangles(bm,faces=[f for f in bm.faces if len(f.verts)==3],angle_face_threshold=radians(14),angle_shape_threshold=radians(50))
    bmesh.ops.recalc_face_normals(bm,faces=bm.faces)
    for f in bm.faces: f.smooth=True
    for e in bm.edges: e.smooth=not(len(e.link_faces)==2 and e.calc_face_angle(0)>radians(50))
    bm.to_mesh(me); bm.free()
    o.location=J[jn][1].translation; w=o.modifiers.new("WN","WEIGHTED_NORMAL"); w.keep_sharp=True; w.weight=60; return o
OB=[]
for q in parts:
    OB.append(make(q,False))
    if q.name.endswith(".L"): OB.append(make(q,True))
vl.update(); dg=vl.depsgraph; dg.update()
new=[bpy.data.meshes.new_from_object(o.evaluated_get(dg),preserve_all_data_layers=True,depsgraph=dg) for o in OB]
for o,m in zip(OB,new):
    old=o.data; o.modifiers.clear(); o.data=m; nm=old.name; bpy.data.meshes.remove(old); m.name=nm
    o.parent=rig; a=o.modifiers.new("Armature","ARMATURE"); a.object=rig
def show(c,on): c.hide_viewport=not on; c.hide_render=not on
def pick(face="A",jaw="A",hair=None,body="AAAAA"):
    """body = one letter per slot: Torso, Shoulder, Arm, Hips, Leg"""
    for d,k in((FACES,face),(JW,jaw),(HR,hair),*zip(BODY.values(),body)):
        for a,c in d.items(): show(c,a==k)
pick()
# ---------- studio ----------
ENV,ENVROT=1.7,ENVR
st=coll("Studio",sc.collection)
def aim(o,t): o.rotation_euler=(V(t)-o.location).to_track_quat('-Z','Y').to_euler()
def light(n,loc,e,col,size,t=(0,0,1.1)):
    d=bpy.data.lights.new(PFX+n,"AREA"); d.energy=e; d.color=col; d.size=size; o=bpy.data.objects.new(PFX+n,d); st.objects.link(o); o.location=loc; aim(o,t)
light("Key",(2.2,-3.2,3.),130,(1,.95,.88),1.6); light("Fill",(-3,-2.4,1.6),55,(.75,.86,1),2.5); light("RimA",(-1.8,2.6,2.6),130,(.6,.85,1),1.2); light("RimB",(2.4,2.4,1.8),90,(1,.75,.55),1.2)
w=bpy.data.worlds.get("MP_World") or bpy.data.worlds.new("MP_World"); sc.world=w
try: w.use_nodes=True
except Exception: pass
bg=next(n for n in w.node_tree.nodes if n.type=="BACKGROUND"); 
import os
nt=w.node_tree; nt.nodes.clear(); N=nt.nodes.new; L=nt.links.new
hp=os.path.join(bpy.utils.resource_path('LOCAL'),"datafiles","studiolights","world","studio.exr"); hi=bpy.data.images.load(hp,check_existing=True); hi.name=PFX+"StudioHDRI"
if not hi.packed_file: hi.pack()
et=N("ShaderNodeTexEnvironment"); et.image=hi; mp=N("ShaderNodeMapping"); mp.inputs["Rotation"].default_value[2]=radians(ENVROT); tc=N("ShaderNodeTexCoord"); L(tc.outputs["Generated"],mp.inputs[0]); L(mp.outputs[0],et.inputs[0])
b1=N("ShaderNodeBackground"); b1.inputs[1].default_value=ENV; L(et.outputs[0],b1.inputs[0]); b2=N("ShaderNodeBackground"); b2.inputs[0].default_value=(.045,.05,.06,1)
lp=N("ShaderNodeLightPath"); mxs=N("ShaderNodeMixShader"); wo=N("ShaderNodeOutputWorld"); L(lp.outputs["Is Camera Ray"],mxs.inputs[0]); L(b1.outputs[0],mxs.inputs[1]); L(b2.outputs[0],mxs.inputs[2]); L(mxs.outputs[0],wo.inputs[0])
try: sc.eevee.use_raytracing=True
except Exception: pass
rig["mood"]=0
cd=bpy.data.cameras.new(PFX+"Cam"); cam=bpy.data.objects.new(PFX+"Cam",cd); st.objects.link(cam); cd.lens=88; cam.location=(1.5,-5.4,1.3); aim(cam,(0,0,.92)); sc.camera=cam
sc.render.resolution_x=1400; sc.render.fps=30; sc.render.resolution_y=1400
bpy.context.view_layer.update()
tr=sum(sum(len(f.vertices)-2 for f in o.data.polygons) for o in OB); print("objects",len(OB),"tris all variants",tr)

rig["scheme"]=0
for o_ in OB:
    o_["part_scheme"]=0; o_.id_properties_ui("part_scheme").update(min=0,max=len(SCHEMES),soft_min=0,soft_max=len(SCHEMES),default=0,description="Metal colours of this part only. 0 = same as robot, "+", ".join(f"{j+1} = {n}" for j,(i,n) in enumerate(SCHEMES)))  # plain int: materials cannot read enum properties per object
def scheme(n,**slots):
    """scheme(2, Arm=1): whole robot in scheme 2, arm parts in scheme 1"""
    rig["scheme"]=n; rig.update_tag()
    for s_,d_ in BODY.items():
        for c_ in d_.values():
            for o_ in c_.objects: o_["part_scheme"]=slots[s_]+1 if s_ in slots else 0; o_.update_tag()
    bpy.context.view_layer.update()
