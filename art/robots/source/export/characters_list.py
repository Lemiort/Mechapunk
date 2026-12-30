
# the 64 characters: 15 casual outfits on the 4 full bodies, the Detective, the Diva and two qipao looks
_AC=[g for g in OUTF["Arcade"]]; _NR=OUTF["Netrunner"]; _RR=OUTF["Rain runner"]; _CP=[g for g in OUTF["Corset punk"] if g!="Fishnet stockings"]+["Thigh-high stockings"]
LOOKS=[("Street",OUTF["Street"]),("Arcade",_AC),("Netrunner",_NR),("RainRunner",_RR),("CorsetPunk",_CP),
 ("HoodieSkirt",["Street hoodie","Pleated mini skirt","Thigh-high stockings","Street sneakers"]),
 ("BomberTechwear",["Halter crop top","Neon bomber jacket","Techwear trousers","Street sneakers"]),
 ("Office",["Detective shirt","Detective trousers","Detective belt","Detective shoes"]),
 ("Bartender",["Detective shirt","Detective waistcoat","Detective trousers","Detective belt","Street sneakers"]),
 ("Techwear",["Street hoodie","Techwear trousers","Platform boots","LED mask"]),
 ("Courier",["Netrunner bodysuit","Techwear trousers","Utility belt","Chest harness","Street sneakers"]),
 ("Gym",["Halter crop top","Street joggers","Street sneakers"]),
 ("BomberJoggers",["Halter crop top","Neon bomber jacket","Street joggers","Platform boots","Neon visor"]),
 ("ShirtJoggers",["Detective shirt","Street joggers","Street sneakers","Street beanie"]),
 ("BomberTie",["Detective shirt","Detective tie","Corset","Techwear trousers","Platform boots","Neon bomber jacket"])]
HATS=("Street beanie","Neon kasa hat","Detective fedora"); LONG=("Neon bomber jacket","Clear raincoat","Street hoodie","Detective trench coat")
CH=[]; seen=set(); k=0
for bi,(bn,b) in enumerate((("Standard","A"),("Heavy","B"),("Light","C"),("Feminine","F"))):
    for li,(ln,w) in enumerate(LOOKS):
        k+=1; i=bi*15+li; hat=any(x in HATS for x in w); head=("Cat-ear headset" in w)
        if b=="F": face=(3,3,0,3,2)[li%5]; jaw=3 if face==3 else (0,1)[li%2]; hairs=(4,3,1,2,4,1,3)
        elif b=="C": face=(0,2,3,1)[(li+1)%4]; jaw=3 if face==3 else (1,0,2)[li%3]; hairs=(1,3,0,2,4)
        else: face=(0,1,2)[(li+bi)%3]; jaw=(0,1,2)[(li//3+li+bi)%3]; hairs=(0,1,2,0,1,3) if b=="A" else (0,1,0,3)
        hair=0 if hat else hairs[(li+bi)%len(hairs)]
        if hair==2 and (b=="B" or any(x in LONG for x in w)): hair=1
        if head and hair==4: hair=3
        ears=0 if head else int((li*2+bi)%5 in(0,3)); sch=(li*4+bi*2+li//3)%9
        parts={}
        if i%9==4: a="L" if i%2 else "R"; parts={f"MP_{n}{s}.{a}":1+(sch+3)%9 for s in({"A":"","B":"_B","C":"_C","F":"_F"}[b],) for n in("Forearm","UpperArm") if bpy.data.objects.get(f"MP_{n}{s}.{a}")}      # a replaced arm in another metal
        CH.append(dict(name=f"Robot_{k:02d}_{bn}_{ln}",body=b*5,face=face,jaw=jaw,hair=hair,ears=ears,scheme=sch,wear=list(w),parts=parts))
CH.append(dict(name="Robot_61_Standard_Detective",body="AAAAA",face=0,jaw=1,hair=0,ears=1,scheme=2,wear=OUTF["Detective"],parts={"MP_Jaw_B_Tusk":4,"MP_Ears_B_Blade":4}))
CH.append(dict(name="Robot_62_Feminine_Diva",body="FFFFF",face=3,jaw=3,hair=4,ears=0,scheme=8,wear=OUTF["Diva"]))
CH.append(dict(name="Robot_63_Feminine_QipaoBomber",body="FFFFF",face=0,jaw=3,hair=3,ears=0,scheme=3,wear=["Neon qipao","Neon bomber jacket","Street sneakers"]))
CH.append(dict(name="Robot_64_Light_Qipao",body="CCCCC",face=2,jaw=0,hair=1,ears=1,scheme=5,wear=OUTF["Neon qipao"]))
exec(open(os.path.join(os.path.dirname(os.path.abspath(LIST)),"tint.py"),encoding="utf-8").read())
_H=[(.012,.085,.095),(.36,.17,.012),(.13,.010,.018),(.055,.070,.018),(.060,.025,.16),(.50,.49,.45),(.030,.032,.036),(.45,.085,.010),(.012,.025,.090),(.50,.10,.20),(.010,.070,.030),(.10,.25,.45)]
_K=[(.60,.055,.20),(.020,.35,.45),(.60,.60,.57),(.30,.50,.030),(.55,.12,.012),(.015,.015,.018),(.20,.05,.50),(.42,.010,.015)]
_J=[(.016,.013,.026),(.10,.008,.012),(.035,.045,.015),(.010,.018,.060),(.30,.31,.33),(.28,.060,.008),(.012,.012,.013),(.008,.060,.060)]
_S=[(.62,.61,.58),(.30,.42,.62),(.020,.020,.023),(.60,.50,.34),(.30,.40,.27),(.42,.34,.60),(.62,.36,.36)]
_P=[(.009,.009,.012),(.012,.018,.050),(.050,.026,.012),(.080,.082,.088),(.24,.16,.080),(.030,.036,.014)]
_W=[(.018,.020,.021),(.11,.090,.045),(.070,.075,.080),(.012,.020,.055),(.045,.055,.022)]
_Q=[(.007,.007,.012),(.12,.005,.012),(.012,.020,.080),(.050,.012,.11),(.006,.060,.055),(.45,.45,.44)]
_B=[(.012,.014,.020),(.008,.020,.070),(.060,.004,.012),(.006,.035,.020),(.22,.23,.25)]
_C=[(.018,.018,.022),(.55,.55,.53),(.32,.012,.014),(.012,.050,.22),(.40,.19,.012)]
_N=dict(pink=(1.,.035,.30),cyan=(0.,.62,1.),lime=(.35,1.,.03),violet=(.33,.04,1.),orange=(1.,.20,.01),red=(1.,.03,.02),amber=(1.,.50,.03),mint=(.03,1.,.45)); _NP=[("pink","cyan"),("orange","cyan"),("lime","pink"),("cyan","violet"),("red","amber"),("mint","violet"),("amber","cyan"),("violet","mint")]
for i,c in enumerate(CH[:60]):
    x=lambda L,s,o=0: L[(i*s+o+i//15)%len(L)]; mul=lambda v,f: tuple(min(1,q*f) for q in v); h=x(_H,5); a,d=(_N[q] for q in x(_NP,3)); j=x(_J,3); v=x(_B,2,1)
    c["tint"]=dict(StreetHoodie=h,StreetRib=mul(h,.6),KnitPink=x(_K,3),Synthetic=j,SyntheticPanel=mul(j,1.7),DetectiveShirt=x(_S,3),DetectiveTrousers=x(_P,1),DetectiveVest=x(_P,5,2),StreetJoggers=x(_P,1,3),Techwear=x(_W,2),SkirtBlack=x(_Q,1),Bodysuit=v,BodysuitPanel=mul(v,2.6),StreetShoe=x(_C,3),NeonPink=a,RainEdge=a,NeonCyan=d,NeonViolet=a,StreetNeon=mul(a,.9),DetectiveTie=x(_J,1,1))
CH[62]["tint"]=dict(SatinCrimson=(.004,.085,.075),SatinLining=(.004,.03,.03),NeonPink=_N["amber"],NeonCyan=_N["amber"],Synthetic=(.012,.012,.013))
assert len(CH)==64 and len({c["name"] for c in CH})==64 and len({json.dumps([c[x] for x in("body","face","jaw","hair","ears","scheme","wear")]) for c in CH})==64
# ROBOT_ONLY=01,16,62 in the environment exports just those numbers (export_all.py --only does this)
ALL_CH=CH
if os.environ.get("ROBOT_ONLY"): CH=[c for c in CH if c["name"][6:8] in os.environ["ROBOT_ONLY"].split(",")]
