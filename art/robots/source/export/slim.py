
# under a closed skirt the hidden part of the thigh is made slimmer, so it does not cut through the cloth when the leg lifts
import numpy as np
SKIRTS={"Pleated mini skirt":.38,"Diva pleated skirt":.30,"Diva petal overskirt":.30,"Neon qipao":.24}
def skirt_hem(WD,rig,vl,bpy):
    """height of the hem of the longest closed skirt in the rest pose, and how much to slim"""
    L=[o for o in WD["garments"]() if WD["worn"](o) and o["label"] in SKIRTS]
    if not L: return None
    old=rig.data.pose_position; rig.data.pose_position='REST'; vl.update(); dg=bpy.context.evaluated_depsgraph_get(); z=[]
    for o in L:
        e=o.evaluated_get(dg); m=e.to_mesh(); P=np.empty(len(m.vertices)*3); m.vertices.foreach_get("co",P); z.append(np.percentile(P.reshape(-1,3)[:,2],3)); e.to_mesh_clear()
    rig.data.pose_position=old; vl.update(); return float(min(z)),min(SKIRTS[o["label"]] for o in L)
def slim(P,leg,hem,amt):
    """P: rest coordinates in the skeleton's space, leg: weight of the thigh and knee bones per vertex"""
    t=np.clip((P[:,2]-hem-.015)/.07,0,1); t=t*t*(3-2*t)*np.clip((leg-.3)/.5,0,1); ax=np.stack([np.sign(P[:,0])*.098,np.full(len(P),.004)],1); Q=P.copy(); Q[:,:2]=ax+(P[:,:2]-ax)*(1-amt*t)[:,None]; return Q
def leg_weight(o):
    gi={g.index for g in o.vertex_groups if g.name.endswith(("UpLeg","LeftLeg","RightLeg"))}
    return np.array([sum(g.weight for g in v.groups if g.group in gi) for v in o.data.vertices]) if gi else None
