
# different cloth colours per character: every fabric keeps its colour in one constant
_T0={}
def tint(settings):
    """settings: {fabric name: linear rgb}; fabrics that are not named go back to their own colour"""
    for m in bpy.data.materials:
        if not m.name.startswith("MP_Cloth_") or not m.node_tree: continue
        b=next(n for n in m.node_tree.nodes if n.type=="BSDF_PRINCIPLED"); i=b.inputs["Base Color"]; q=i.links[0].from_node.inputs[0] if i.is_linked and i.links[0].from_node.type=="VECT_MATH" else None; e=b.inputs["Emission Color"]; glow=b.inputs["Emission Strength"].default_value>0
        if m.name not in _T0: _T0[m.name]=(tuple(q.default_value) if q else None,tuple(e.default_value))
        k=m.name[9:].removesuffix(" 2s"); c=settings.get(k); c0,e0=_T0[m.name]
        if q: q.default_value=c or c0
        if glow: e.default_value=(*c,1) if c else e0
