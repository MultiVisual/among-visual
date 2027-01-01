# Builds the light Among Us version of a hero: small textures, 4 bone influences, 10 animations,
# a GLB and the sprite sheet the mod shows in the game. The source .blend is only read.
# blender -b --factory-startup --disable-autoexec blender/pudge.stl.blend -P blender/skins.py -- pudge <temp dir> [clip,clip]
# blender -b --factory-startup --disable-autoexec blender/sf.blend        -P blender/skins.py -- sf    <temp dir> [clip,clip]
# The others come from Sketchfab archives, unpacked anywhere:
# blender -b --factory-startup --disable-autoexec -P blender/skins.py -- terror|marci|agnes|nagant|brood <temp dir> <clips or -> <model.fbx|gltf> <folder with textures>
# Then: python blender/pack.py <temp dir>   (the 256 colour sheets and the cards of the menu)
import bpy, bmesh, math, os, sys, zipfile, numpy as np
from mathutils import Matrix, Vector
args = sys.argv[sys.argv.index('--') + 1:]
HERO, TMP = args[0], args[1]; ONLY = args[2].split(',') if len(args) > 2 and args[2] != '-' else None; PUDGE = HERO == 'pudge'; GUEST = HERO not in ('pudge', 'sf')
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(HERE)
sc = bpy.context.scene
if GUEST:
    for o in list(bpy.data.objects): bpy.data.objects.remove(o)
    (bpy.ops.import_scene.gltf if args[3].endswith('gltf') else bpy.ops.import_scene.fbx)(filepath=args[3])
arm = next(o for o in bpy.data.objects if o.type == 'ARMATURE')
rad = math.radians; pi = math.pi

# ---- 1. Clean: other heroes' textures, the stand, empties, the camera ----
if not GUEST:
    for o in list(bpy.data.objects):
        if o.type in {'EMPTY', 'CAMERA', 'LIGHT'}: bpy.data.objects.remove(o)

def shrink():             # Pudge: his own textures, four times smaller
    used = {}
    for o in bpy.data.objects:
        if o.type == 'MESH':
            for m in o.data.materials:
                for n in m.node_tree.nodes:
                    if n.type == 'TEX_IMAGE' and n.image: used.setdefault(n.image, []).append(n)
    for img, nodes in used.items():
        name = os.path.splitext(os.path.basename(img.filepath.replace('\\', '/')))[0].strip('_')
        side = 512 if name.endswith('color') else 256
        if 'base' in name: side *= 2
        k = side / max(img.size); w, h = max(1, round(img.size[0] * k)), max(1, round(img.size[1] * k))
        small = img.copy(); small.scale(w, h)
        ext = 'png' if name.endswith('normal') else 'jpg'
        path = os.path.join(TMP, name + '.' + ext)
        sc.render.image_settings.file_format = 'PNG' if ext == 'png' else 'JPEG'
        small.filepath_raw = path; small.file_format = 'PNG' if ext == 'png' else 'JPEG'; small.save(quality=88) if ext == 'jpg' else small.save()
        new = bpy.data.images.load(path); new.name = name; new.colorspace_settings.name = 'sRGB' if name.endswith('color') else 'Non-Color'
        new.pack(); new.filepath = '//' + name + '.' + ext
        for n in nodes: n.image = new

def paint():              # Shadow Fiend came without textures: charred skin, lava cracks, glowing claws, horns and eyes, baked to 1024 pixels
    sc.render.engine = 'CYCLES'; sc.cycles.samples = 4; sc.cycles.device = 'CPU'; sc.render.bake.margin = 6; sc.render.bake.use_selected_to_active = False
    for o in [o for o in bpy.data.objects if o.type == 'MESH']:
        me = o.data; part = o.name.split('_')[-1]; o.animation_data_clear()
        heat = me.attributes.new('heat', 'FLOAT', 'POINT'); eye = me.attributes.new('eye', 'FLOAT', 'POINT'); gname = {g.index: g.name for g in o.vertex_groups}
        for v in me.vertices:
            p = o.matrix_world @ v.co; w = {gname[g.group]: g.weight for g in v.groups}; h = e = 0
            if part == 'arms': h = max((p.z < 26) * (26 - p.z) / 13, (abs(p.x) - 38) / 13)
            if part == 'shoulder': h = (p.z - 82) / 20
            if part == 'base': h = (30 - p.z) / 16
            if part == 'head':
                h = (p.z - 91) / 9; e = 1 - math.dist((abs(p.x), p.z), (EYE[0], EYE[1])) / EYE[2] if p.y < EYE[3] else 0
            if part == 'wings':
                h = max((math.dist((abs(p.x), p.y, p.z), (4.9, 18.7, 74.6)) - 32) / 38, (p.z - 103) / 24) * .78
            heat.data[v.index].value = max(0, min(1, h)); eye.data[v.index].value = max(0, min(1, e * 2))
        m = bpy.data.materials.new('SF_' + part); m.use_nodes = True; nt = m.node_tree; N = nt.nodes; L = nt.links.new; N.clear()
        def node(kind, **k):
            n = N.new(kind)
            for a, b in k.items(): setattr(n, a, b)
            return n
        def calc(op, a, b=0.0, clamp=True):
            n = node('ShaderNodeMath', operation=op, use_clamp=clamp)
            for i, x in enumerate((a, b)):
                if isinstance(x, (int, float)): n.inputs[i].default_value = x
                else: L(x, n.inputs[i])
            return n.outputs[0]
        def mix(f, a, b):
            n = node('ShaderNodeMix', data_type='RGBA')
            if isinstance(f, (int, float)): n.inputs[0].default_value = f
            else: L(f, n.inputs[0])
            for i, x in ((6, a), (7, b)):
                if isinstance(x, tuple): n.inputs[i].default_value = (*x, 1)
                else: L(x, n.inputs[i])
            return n.outputs[2]
        geo = node('ShaderNodeNewGeometry'); sep = node('ShaderNodeSeparateXYZ'); L(geo.outputs['Position'], sep.inputs[0])
        com = node('ShaderNodeCombineXYZ'); L(calc('ABSOLUTE', sep.outputs[0], 0, False), com.inputs[0]); L(sep.outputs[1], com.inputs[1]); L(sep.outputs[2], com.inputs[2])   # both halves share the texture
        noise = node('ShaderNodeTexNoise'); noise.inputs['Scale'].default_value = .16; noise.inputs['Detail'].default_value = 5; L(com.outputs[0], noise.inputs['Vector'])
        warp = node('ShaderNodeVectorMath', operation='MULTIPLY_ADD'); L(noise.outputs['Color'], warp.inputs[0]); warp.inputs[1].default_value = (7, 7, 7); L(com.outputs[0], warp.inputs[2])
        vor = node('ShaderNodeTexVoronoi', feature='DISTANCE_TO_EDGE'); vor.inputs['Scale'].default_value = .115; L(warp.outputs[0], vor.inputs['Vector'])
        crack = calc('SUBTRACT', 1, calc('MULTIPLY', vor.outputs['Distance'], 21)); where = calc('MULTIPLY', calc('SUBTRACT', noise.outputs['Fac'], .47), 7)
        crack = calc('MULTIPLY', crack, where)
        ao = node('ShaderNodeAmbientOcclusion', samples=8); ao.inputs['Distance'].default_value = 9
        edge = calc('MULTIPLY', calc('SUBTRACT', geo.outputs['Pointiness'], .515), 9)
        at = node('ShaderNodeAttribute', attribute_name='heat').outputs['Fac']; ey = node('ShaderNodeAttribute', attribute_name='eye').outputs['Fac']
        c = mix(noise.outputs['Fac'], (.012, .007, .018), (.040, .016, .030)); c = mix(edge, c, (.13, .030, .040)); c = mix(calc('SUBTRACT', 1, ao.outputs['AO']), c, (.012, .004, .010))
        c = mix(calc('POWER', at, 1.3), c, (.50, .025, .008)); c = mix(crack, c, (.45, .04, .008)); c = mix(ey, c, (1, .75, .2))
        hot = calc('MULTIPLY', calc('POWER', at, 2.2), .75); hot = calc('MAXIMUM', hot, crack)
        glow = mix(hot, (0, 0, 0), (1, .13, .015)); glow = mix(calc('POWER', hot, 5), glow, (1, .45, .08)); glow = mix(ey, glow, (1, .70, .18))
        em = node('ShaderNodeEmission'); out = node('ShaderNodeOutputMaterial'); L(em.outputs[0], out.inputs[0])
        me.materials.clear(); me.materials.append(m); made = {}
        for kind, src in (('color', c), ('glow', glow)):
            L(src, em.inputs[0]); size = 1024 if kind == 'color' else 512
            im = bpy.data.images.new(f'sf_{part}_{kind}', size, size); t = node('ShaderNodeTexImage', image=im); N.active = t
            bpy.ops.object.select_all(action='DESELECT'); o.select_set(True); bpy.context.view_layer.objects.active = o
            bpy.ops.object.bake(type='EMIT')
            path = os.path.join(TMP, im.name + '.jpg'); im.filepath_raw = path; im.file_format = 'JPEG'; im.save(quality=90)
            made[kind] = bpy.data.images.load(path); made[kind].name = f'sf_{part}_{kind}.jpg'; made[kind].pack(); N.remove(t); bpy.data.images.remove(im)
        N.clear(); bs = node('ShaderNodeBsdfPrincipled'); out = node('ShaderNodeOutputMaterial'); L(bs.outputs[0], out.inputs[0])
        L(node('ShaderNodeTexImage', image=made['color']).outputs[0], bs.inputs['Base Color']); L(node('ShaderNodeTexImage', image=made['glow']).outputs[0], bs.inputs['Emission Color'])
        bs.inputs['Emission Strength'].default_value = 1.9; bs.inputs['Roughness'].default_value = .42
        for a in ('heat', 'eye'): me.attributes.remove(me.attributes[a])
EYE = (2.3, 84.0, 1.7, 3.0)   # x, z, radius, how far back

# The guests. tall: height up to the top of the head or the back; head: the crewmates are all head, so slim heroes get a bigger one
def sides(left, right=None): return {'L': left, 'R': right or left.replace('Left', 'Right').replace('_L', '_R')}
GUESTS = {
 'terror': dict(name='Terrorblade', tall=1.62, top='HeadEnd_JNT', head=1.3, small=dict(LeftWing0_JNT=.78, RightWing0_JNT=.78, LeftAntenna0_JNT=.6, RightAntenna0_JNT=.6), root='Root0_JNT', spine='Spine0_JNT', chest='Spine2_JNT', skull='Head0_JNT', arm=sides('LeftArm1_JNT'), elbow=sides('LeftArm2_JNT'), hand=sides('LeftArm3_JNT'),
    thigh=sides('LeftLeg0_JNT'), knee=sides('LeftLeg1_JNT'), ankle=sides('LeftLeg2_JNT'), drop=()),
 'marci': dict(name='Marci', tall=1.85, top=None, head=1.45, root='pelvis', spine='spine_1', chest='spine_3', skull='head', arm=sides('arm_upper_L'), elbow=sides('arm_lower_L'), hand=sides('hand_L'),
    thigh=sides('leg_upper_L'), knee=sides('leg_lower_L'), ankle=sides('ankle_L'), drop=('marci_meat', 'marci_base_head_eyes_shadow_MSH')),
 'agnes': dict(name='AgnesTachyon', tall=1.85, top=None, head=1, root='Hip', spine='Waist', chest='Chest', skull='Head', arm=sides('Arm_L'), elbow=sides('Elbow_L'), hand=sides('Wrist_L'),
    thigh=sides('Thigh_L'), knee=sides('Knee_L'), ankle=sides('Ankle_L'), drop=('mtl_mbdy1032_00-1',)),
 'nagant': dict(name='LadyNagant', tall=1.90, top=None, head=1.45, root='COG_06', spine='spine_08', chest='chest_09', skull='head_011', arm=sides('L_arm_087', 'R_arm_0114'), elbow=sides('L_elbow_088', 'R_elbow_0115'), hand=sides('L_hand_089', 'R_hand_0116'),
    thigh=sides('L_leg_0148', 'R_leg_0136'), knee=sides('L_knee_0149', 'R_knee_0158'), ankle=sides('L_ankle_0150', 'R_ankle_0159'), drop=('Icosphere', 'Object_21')),
 'brood': dict(name='Broodmother', tall=1.25, top=None, head=1, root='root', drop=()),
}
G = GUESTS.get(HERO)
def texture(name):        # the archives keep the pictures under slightly different names
    base = os.path.basename(name.replace('\\', '/')).lower(); stem = base.split('.')[0]; best = None; rank = 0
    for d, _, fs in os.walk(args[4]):
        for f in fs:
            n = f.lower(); k = 0 if not n.endswith(('.png', '.tga', '.jpg')) else 4 if n == base else 3 if n == base + '.png' else 2 if n.split('.')[0] == stem and n.endswith('.png') else 1 if n.split('.')[0] == stem else 0
            if k > rank: best, rank = os.path.join(d, f), k
    return best
def guest():
    top = [o for o in bpy.data.objects if o.type in ('MESH', 'ARMATURE')]; where = {o: o.matrix_world.copy() for o in top}
    for o in top: o.parent = None; o.matrix_world = where[o]
    for o in list(bpy.data.objects):
        if o.type not in ('MESH', 'ARMATURE') or o.name in G['drop']: bpy.data.objects.remove(o)
    meshes = [o for o in bpy.data.objects if o.type == 'MESH']
    if G['head'] != 1:
        b = arm.pose.bones[G['skull']]; b.matrix_basis = b.matrix_basis @ Matrix.Scale(G['head'], 4)
    for n, f in G.get('small', {}).items(): b = arm.pose.bones[n]; b.matrix_basis = b.matrix_basis @ Matrix.Scale(f, 4)   # the wings have to fit into the cell
    for o in meshes:      # the picture of this moment becomes the rest pose
        if o.data.shape_keys: o.shape_key_clear()
    bpy.context.view_layer.update(); dg = bpy.context.evaluated_depsgraph_get()
    done = {o: bpy.data.meshes.new_from_object(o.evaluated_get(dg), preserve_all_data_layers=True, depsgraph=dg) for o in meshes}
    for o, me in done.items(): o.data = me
    bpy.context.view_layer.objects.active = arm; bpy.ops.object.mode_set(mode='POSE'); bpy.ops.pose.armature_apply(selected=False); bpy.ops.object.mode_set(mode='OBJECT')
    small = {}
    for o in meshes:
        for i, m in enumerate(o.data.materials):
            if m in small.values(): continue
            im = next((n.image for n in m.node_tree.nodes if n.type == 'TEX_IMAGE' and n.image and not any(w in n.image.filepath.lower() for w in ('normal', 'mask', 'metallic', 'exponent', 'fresnel', 'cube', 'warp', 'translu'))), None)
            path = im and texture(im.filepath)
            if not path: print('NO TEXTURE', o.name, m.name, im and im.filepath); continue
            soft = 'cheek' in path or 'mayu' in path; key = (path, soft)
            if key not in small:
                src = bpy.data.images.load(path); k = min(1, 1024 / max(src.size)); src.scale(max(1, round(src.size[0] * k)), max(1, round(src.size[1] * k)))
                name = os.path.splitext(os.path.basename(path).replace('.tga', ''))[0].strip('_').replace('.', '_')
                if HERO == 'terror':      # almost black in the archive, nobody would see it on a dark deck
                    px = np.empty(len(src.pixels), np.float32); src.pixels.foreach_get(px); c = px.reshape(-1, 4); q = c[:, :3] ** .66 * 1.15; g = q.mean(1, keepdims=True); c[:, :3] = np.clip(g + (q - g) * 2.0 + (.02, 0, .05), 0, 1); src.pixels.foreach_set(px); src.update()
                out = os.path.join(TMP, f'{HERO}_{name}.png'); src.filepath_raw = out; src.file_format = 'PNG'; src.save()
                pic = bpy.data.images.load(out); pic.name = name; pic.pack(); pic.filepath = '//' + name + '.png'
                n = bpy.data.materials.new(name); n.use_nodes = True; nt = n.node_tree; bs = next(x for x in nt.nodes if x.type == 'BSDF_PRINCIPLED'); bs.inputs['Roughness'].default_value = .8; bs.inputs['Specular IOR Level'].default_value = .25
                t = nt.nodes.new('ShaderNodeTexImage'); t.image = pic; nt.links.new(t.outputs[0], bs.inputs['Base Color'])
                bump = [f for f in (path.replace('color', 'normal'), path.replace('color1', 'normal').replace('color2', 'normal').replace('color', 'normal')) if f != path and os.path.exists(f)]
                if bump and HERO in ('terror', 'marci', 'brood'):   # Valve's maps have the green channel the other way up
                    nm = bpy.data.images.load(bump[0]); nm.scale(min(1024, nm.size[0]), min(1024, nm.size[1])); px = np.empty(len(nm.pixels), np.float32); nm.pixels.foreach_get(px); px[1::4] = 1 - px[1::4]; px[3::4] = 1; nm.pixels.foreach_set(px); nm.update()
                    out = os.path.join(TMP, f'{HERO}_{name}_n.png'); nm.filepath_raw = out; nm.file_format = 'PNG'; nm.save(); nm = bpy.data.images.load(out); nm.name = name + '_n'; nm.colorspace_settings.name = 'Non-Color'; nm.pack(); nm.filepath = '//' + name + '_n.png'
                    a = nt.nodes.new('ShaderNodeTexImage'); a.image = nm; b = nt.nodes.new('ShaderNodeNormalMap'); nt.links.new(a.outputs[0], b.inputs['Color']); nt.links.new(b.outputs[0], bs.inputs['Normal'])
                if soft: nt.links.new(t.outputs[1], bs.inputs['Alpha']); n.surface_render_method = 'BLENDED'
                small[key] = n
            o.data.materials[i] = small[key]
    bpy.ops.object.select_all(action='DESELECT')
    for o in meshes: o.select_set(True)
    body = meshes[0]; bpy.context.view_layer.objects.active = body; bpy.ops.object.join(); body.name = G['name'] + '_body'
    for uv in list(body.data.uv_layers)[1:]: body.data.uv_layers.remove(uv)
    for m in body.modifiers: m.object = arm
    zs = [(body.matrix_world @ v.co).z for v in body.data.vertices]; low = min(zs)
    high = (arm.matrix_world @ arm.data.bones[G['top']].head_local).z if G['top'] else max(zs)
    k = G['tall'] / (high - low); mid = (arm.matrix_world @ arm.data.bones[G['root']].head_local)
    T = Matrix.Scale(k, 4) @ Matrix.Translation((-mid.x, 0 if HERO == 'brood' else -mid.y, -low))
    for o in (arm, body): o.matrix_world = T @ o.matrix_world
    bpy.context.view_layer.update(); print('GUEST', HERO, 'scale', round(k, 3), 'verts', len(body.data.vertices), 'materials', len(body.data.materials))
def sf_add_wings():       # attach the demon wings from the user's archive onto sf.blend's existing wing bones
    zpath = os.path.join(HERE, 'shadow-fiend-the-damned-souls-of-the-abyss.zip')
    if not os.path.exists(zpath): print('NO SF WINGS ZIP'); return
    fbx_dir = os.path.join(TMP, 'sf_wings'); os.makedirs(fbx_dir, exist_ok=True)
    with zipfile.ZipFile(zpath) as zf: zf.extract('source/SF_forRendering.fbx', fbx_dir)
    before = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=os.path.join(fbx_dir, 'source', 'SF_forRendering.fbx'))
    added = [o for o in bpy.data.objects if o not in before]
    src = next((o for o in added if o.type == 'MESH' and o.name.startswith('shadow_fiend_wings')), None)
    for o in added:
        if o != src: bpy.data.objects.remove(o)
    if not src: print('NO SF WINGS MESH'); return
    mw = src.matrix_world.copy(); src.parent = None; src.matrix_world = Matrix()
    bm = bmesh.new(); bm.from_mesh(src.data); uv = bm.loops.layers.uv.active
    for v in bm.verts: v.co = mw @ v.co
    for v in [v for v in bm.verts if v.co.x < 0]: bm.verts.remove(v)
    root_src = sum((v.co for v in sorted(bm.verts, key=lambda v: v.co.x)[:5]), Vector()) / 5
    bone_root = arm.matrix_world @ arm.data.bones['LeftWing0_JNT'].head_local
    R = Matrix.Rotation(rad(-28), 3, 'Z') @ Matrix.Rotation(rad(-8), 3, 'X')
    for v in bm.verts:
        d = v.co - root_src; d.y = -d.y          # flip forward roar sweep -> arch behind SF's back
        v.co = bone_root + R @ (d * 18.5)
    bmesh.ops.reverse_faces(bm, faces=list(bm.faces))
    u0, u1 = min(l[uv].uv.x for f in bm.faces for l in f.loops), max(l[uv].uv.x for f in bm.faces for l in f.loops)
    v0, v1 = min(l[uv].uv.y for f in bm.faces for l in f.loops), max(l[uv].uv.y for f in bm.faces for l in f.loops)
    for f in bm.faces:
        for l in f.loops:
            l[uv].uv.x = .03 + (l[uv].uv.x - u0) / max(u1 - u0, 1e-5) * .44
            l[uv].uv.y = .03 + (l[uv].uv.y - v0) / max(v1 - v0, 1e-5) * .94
    orig_faces = list(bm.faces)
    res = bmesh.ops.duplicate(bm, geom=list(bm.verts) + list(bm.edges) + orig_faces)
    mverts = [g for g in res['geom'] if isinstance(g, bmesh.types.BMVert)]
    mfaces = [g for g in res['geom'] if isinstance(g, bmesh.types.BMFace)]
    for v in mverts: v.co.x = -v.co.x
    bmesh.ops.reverse_faces(bm, faces=mfaces)
    for f in mfaces:
        for l in f.loops: l[uv].uv.x += .50
    bmesh.ops.recalc_face_normals(bm, faces=list(bm.faces))
    me = src.data; bm.to_mesh(me); bm.free(); src.name = 'shadow_fiend_wings'; me.name = 'shadow_fiend_wings'
    me.materials.clear()
    src.parent = arm; src.matrix_parent_inverse = arm.matrix_world.inverted()
    mod = src.modifiers.new('Armature', 'ARMATURE'); mod.object = arm
    # Smooth tent weights along Left/RightWing0..3_JNT based on distance from each wing root
    roots = {s: arm.matrix_world @ arm.data.bones[f'{s}Wing0_JNT'].head_local for s in ('Left', 'Right')}
    maxd = max(math.dist(v.co, roots['Left' if v.co.x >= 0 else 'Right']) for v in me.vertices)
    groups = {f'{s}Wing{i}_JNT': src.vertex_groups.new(name=f'{s}Wing{i}_JNT') for s in ('Left', 'Right') for i in range(4)}
    for v in me.vertices:
        s = 'Left' if v.co.x >= 0 else 'Right'
        u = max(0.0, min(1.0, math.dist(v.co, roots[s]) / max(maxd, 1e-5)))
        ws = [max(0.0, 1.0 - abs(u - c) / .42) for c in (0.0, .33, .67, 1.0)]
        tot = sum(ws) or 1.0
        for i, wt in enumerate(ws):
            if wt > 0.01: groups[f'{s}Wing{i}_JNT'].add([v.index], wt / tot, 'REPLACE')
    bpy.context.view_layer.update()
    xs = [v.co.x for v in me.vertices]; ys = [v.co.y for v in me.vertices]; zs = [v.co.z for v in me.vertices]
    print(f'SF WINGS verts={len(me.vertices)} x=({min(xs):.1f},{max(xs):.1f}) y=({min(ys):.1f},{max(ys):.1f}) z=({min(zs):.1f},{max(zs):.1f})')

if PUDGE: shrink()
elif GUEST: guest()
else:
    sf_add_wings()
    paint()
    arm.matrix_world = Matrix.Translation((0, 0, -.12)) @ Matrix.Scale(.0192, 4) @ arm.matrix_world; bpy.context.view_layer.update()   # as tall as Pudge
for o in bpy.data.objects:
    if o.type != 'MESH': continue
    for v in o.data.vertices:     # game engines take four bones per vertex
        g = sorted(((x.weight, x.group) for x in v.groups), reverse=True)
        keep = [x for x in g[:4] if x[0] > 0.01]; total = sum(x[0] for x in keep)
        for wt, i in g:
            if (wt, i) not in keep: o.vertex_groups[i].remove([v.index])
        for wt, i in keep: o.vertex_groups[i].add([v.index], wt / total, 'REPLACE')
for a in list(bpy.data.actions): bpy.data.actions.remove(a)
arm.name = 'Pudge' if PUDGE else G['name'] if GUEST else 'ShadowFiend'
bpy.data.orphans_purge(do_recursive=True)

# ---- 2. Poses. Rotations are in world axes: X+ leans forward, Y+ tilts to the character's left, Z+ turns to the left ----
A3 = arm.matrix_world.to_3x3().normalized(); inv = arm.matrix_world.inverted()
def turn(name, x=0, y=0, z=0):
    p = arm.pose.bones[name]
    R = Matrix.Rotation(rad(z), 3, 'Z') @ Matrix.Rotation(rad(y), 3, 'Y') @ Matrix.Rotation(rad(x), 3, 'X')
    R = (A3.inverted() @ R @ A3).to_4x4(); h = Matrix.Translation(p.matrix.translation)
    p.matrix = h @ R @ h.inverted() @ p.matrix; bpy.context.view_layer.update()
def shift(name, x=0, y=0, z=0):
    p = arm.pose.bones[name]; m = p.matrix.copy()
    m.translation = inv @ (arm.matrix_world @ m.translation + Vector((x, y, z))); p.matrix = m; bpy.context.view_layer.update()
def reset():
    for p in arm.pose.bones: p.rotation_mode = 'QUATERNION'; p.matrix_basis = Matrix()
    bpy.context.view_layer.update()
legs = bpy.data.objects[G['name'] + '_body'] if GUEST else bpy.data.objects.get('pudge_base_legs')
def lowest():
    e = legs.evaluated_get(bpy.context.evaluated_depsgraph_get()); m = e.to_mesh()
    z = min((legs.matrix_world @ v.co).z for v in m.vertices); e.to_mesh_clear(); return z
def ground(lift=0): shift(G['root'] if G else 'root', z=lift - lowest())

def arms(rx=0, lx=0, elbow_r=-62, elbow_l=-30):   # X-: the arm swings forward
    elbow_r += 34            # the hook stays below the face
    turn('bicep_R', y=-42); turn('bicep_R', x=rx); turn('elbow_R', x=elbow_r)
    turn('bicep_L', y=42); turn('bicep_L', x=lx); turn('elbow_L', x=elbow_l)
def smooth(a, b, t): t = max(0, min(1, (t - a) / (b - a))); return t * t * (3 - 2 * t)
def lerp(keys, t):        # [(time, value)...] with eased steps
    for (a, x), (b, y) in zip(keys, keys[1:]):
        if t <= b: return x + (y - x) * smooth(a, b, t)
    return keys[-1][1]

def idle(t):
    b = math.sin(2 * pi * t)
    turn('spine1', x=3 + 1.5 * b); shift('stomach1_0', y=-0.02 * b, z=0.012 * b); shift('spine3', z=0.012 * b)
    arms(4 * b, -4 * b, -62 + 3 * b, -28 - 3 * b); turn('head', x=-3 * b, y=2 * math.sin(2 * pi * t + 1)); turn('jaw0_0', x=3 + 3 * b); ground()
def walk(t):
    p = 2 * pi * t; s, c = math.sin(p), math.cos(p)
    turn('root', y=-7 * c, z=-7 * s); shift('root', x=0.05 * -c)
    for side, k in (('L', 1), ('R', -1)):
        th = -36 * k * s; kn = 8 + 52 * max(0, k * c); turn('thigh_' + side, x=th); turn('knee_' + side, x=kn); turn('ankle_' + side, x=-(th + kn) * 0.55)
    turn('spine1', x=9, y=5 * c, z=5 * s); turn('spine3', y=4 * c, z=9 * s)
    shift('stomach1_0', z=0.035 * math.cos(2 * p + 0.6), x=0.02 * c)
    arms(-24 * s, 28 * s, -58 - 8 * s, -36 + 10 * s)
    turn('head', x=-7 + 2 * math.cos(2 * p), y=4 * c, z=-9 * s); turn('jaw0_0', x=5 + 4 * math.cos(2 * p)); ground(0.03 * abs(c))
def kill(t):
    up = lerp([(0, 0), (.32, 1), (.42, 1), (.60, 0), (1, 0)], t); hit = lerp([(0, 0), (.42, 0), (.60, 1), (.74, 1), (1, 0)], t)
    turn('root', x=-8 * up + 13 * hit, z=-16 * up + 16 * hit); shift('root', y=0.10 * up + 0.09 * hit)
    turn('thigh_L', x=-30 * hit + 6 * up); turn('knee_L', x=30 * hit); turn('thigh_R', x=16 * hit - 6 * up); turn('knee_R', x=10 * hit + 14 * up)
    turn('spine1', x=-8 * up + 16 * hit, z=-12 * up + 12 * hit); turn('spine3', x=-6 * up + 8 * hit, z=-12 * up + 12 * hit)
    arms(-88 * up - 30 * hit, 30 * up + 26 * hit, -62 - 50 * up - 8 * hit, -30 - 25 * up); turn('wrist_R', x=78 * hit + 8 * up)
    turn('head', x=8 * up - 24 * hit); turn('jaw0_0', x=26 * max(up, hit)); ground()
def vent(t):
    sq = lerp([(0, 0), (.25, 1), (.42, 0), (1, 0)], t); hop = lerp([(0, 0), (.25, 0), (.5, 1), (1, 1)], t); fall = lerp([(0, 0), (.48, 0), (1, 1)], t)
    for s in 'LR': turn('thigh_' + s, x=-42 * sq - 20 * hop * (1 - fall)); turn('knee_' + s, x=72 * sq + 45 * hop * (1 - fall)); turn('ankle_' + s, x=-28 * sq)
    turn('spine1', x=20 * sq + 4); up = max(hop, 0)
    arms(-10 * sq - 14 * up, -10 * sq - 16 * up, -62 - 30 * up, -30 - 20 * up)
    turn('head', x=-10 * sq + 14 * fall); turn('jaw0_0', x=18 * up)
    ground(0.42 * hop * (1 - fall) - 2.4 * fall * fall)
def ventout(t): vent(1 - t)
def ghost(t):
    b = math.sin(2 * pi * t); d = math.cos(2 * pi * t)
    turn('root', x=12); shift('root', z=0.32 + 0.07 * b)
    for s, k in (('L', 1), ('R', -1)): turn('thigh_' + s, x=26 + 5 * k * d); turn('knee_' + s, x=38 + 5 * d); turn('ankle_' + s, x=34)
    turn('spine1', x=5 + 2 * d); arms(-28 + 5 * d, -34 - 5 * d, -34, -24); turn('head', x=-14, y=4 * d); turn('jaw0_0', x=10 + 4 * b)
def death(t):
    f = lerp([(0, 0), (.18, -.10), (.72, 1.06), (.86, .97), (1, 1)], t); b = lerp([(0, 0), (.3, 1), (.7, .35), (1, 0)], t)
    for s in 'LR': turn('thigh_' + s, x=-26 * b); turn('knee_' + s, x=44 * b)
    turn('spine1', x=-10 * f); arms(-60 * f, -55 * f, -62 + 55 * f, -30 + 20 * f); turn('head', x=-16 * f, z=20 * f); turn('jaw0_0', x=22 * f)
    ground(); turn('root', x=-84 * max(f, 0)); shift('root', z=-0.22 * f, y=0.1 * f)

def climb(t):             # seen from behind, hand over hand
    s = math.sin(2 * pi * t)
    for side, k in (('L', 1), ('R', -1)): turn('thigh_' + side, x=-34 - 26 * k * s); turn('knee_' + side, x=52 + 24 * k * s); turn('ankle_' + side, x=-14)
    turn('spine1', x=6, y=5 * s); turn('bicep_R', y=-20); turn('bicep_R', x=-74 - 14 * s); turn('elbow_R', x=-64 + 12 * s); turn('bicep_L', y=20); turn('bicep_L', x=-74 + 14 * s); turn('elbow_L', x=-64 - 12 * s)
    turn('head', x=-16); shift('root', z=-.30 + .04 * abs(s)); turn('root', z=130)
def win(t):               # jumps and shakes the hook
    u = abs(math.sin(2 * pi * t)); s = math.sin(2 * pi * t)
    for side in 'LR': turn('thigh_' + side, x=-26 * (1 - u)); turn('knee_' + side, x=46 * (1 - u)); turn('ankle_' + side, x=-18 * (1 - u) + 24 * u)
    turn('spine1', x=6 - 14 * u, y=5 * s); arms(-24 - 22 * u, -24 - 22 * u, -82, -62); turn('head', x=-4 - 12 * u); turn('jaw0_0', x=10 + 18 * u); ground(.08 * u)
def fly(t):               # thrown out: everything flaps
    s, c = math.sin(2 * pi * t), math.cos(2 * pi * t)
    for side, k in (('L', 1), ('R', -1)): turn('thigh_' + side, x=-18 + 34 * k * s, y=-12 * k); turn('knee_' + side, x=36 + 20 * k * c)
    turn('spine1', x=-12 + 5 * c); arms(-44 + 26 * s, -50 - 26 * s, -56 + 16 * c, -46 - 16 * c); turn('head', x=-12, z=12 * s); turn('jaw0_0', x=30); shift('root', z=-.04)

# ---- Shadow Fiend: no legs, he hovers on his tail ----
def tail(x=0, y=0, wave=0, phase=0):
    for i in range(4): turn(f'Tail{i}_JNT', x=x / 4 + wave * math.sin(phase - i * 0.9), y=y / 4 + 0.5 * wave * math.cos(phase - i * 0.9))
def claw(side, x=0, y=0, elbow=0, hand=0, grip=0):   # y+ spreads the arm outwards
    k = 1 if side == 'Left' else -1
    turn(side + 'Arm1_JNT', y=-y * k); turn(side + 'Arm1_JNT', x=x); turn(side + 'Arm2_JNT', x=elbow); turn(side + 'Arm3_JNT', x=hand)
    for f in ('MidFng', 'Pinky', 'IndexFng'): turn(f'{side}{f}0_JNT', x=-grip); turn(f'{side}{f}1_JNT', x=-grip)
def sf_wings(spread=0, lift=0, curl=0, wave=0, phase=0, fold=0):   # Left/RightWing0..3_JNT around SF's back
    for s, k in (('Left', 1), ('Right', -1)):
        turn(f'{s}Wing0_JNT', x=lift * .25, y=(-lift * .4 + fold * .35 + wave * math.sin(phase)) * k, z=(-spread + fold * .85) * k)
        turn(f'{s}Wing1_JNT', y=(fold * .35 + wave * .8 * math.sin(phase - .7)) * k, z=(curl * .5 + fold * .45) * k)
        turn(f'{s}Wing2_JNT', y=(fold * .3 + wave * .9 * math.sin(phase - 1.4)) * k, z=(curl * .5) * k)
        turn(f'{s}Wing3_JNT', y=(wave * 1.1 * math.sin(phase - 2.1)) * k)
def sf_idle(t):
    p = 2 * pi * t; b, d = math.sin(p), math.cos(p)
    shift('Root0_JNT', z=.05 * b); turn('Spine0_JNT', x=4 + 2 * d); turn('Spine2_JNT', x=2 * d); tail(14, 0, 7, p)
    claw('Right', -12 + 4 * d, 4 + 2 * b, -22 - 5 * d, 0, 8 + 6 * b); claw('Left', -20 - 4 * d, 4 + 2 * b, -26 + 5 * d, 0, 8 - 6 * b); turn('Head0_JNT', x=-4 - 3 * d, y=2 * b)
    sf_wings(spread=4 + 4 * b, lift=3 * b, wave=5, phase=p)
def sf_walk(t):
    p = 2 * pi * t; s, c = math.sin(p), math.cos(p)
    turn('Root0_JNT', x=20, z=-7 * s, y=4 * c); shift('Root0_JNT', z=.05 * math.cos(2 * p)); turn('Spine0_JNT', x=6, z=-6 * s); turn('Spine2_JNT', x=4, z=-6 * s)
    tail(42, 0, 10, 2 * p); claw('Right', 8 - 34 * s, 6, -30 - 14 * s, 0, 14); claw('Left', 8 + 34 * s, 6, -30 + 14 * s, 0, 14); turn('Head0_JNT', x=-24, z=14 * s)
    sf_wings(spread=-8, lift=-6, curl=8, wave=9, phase=2 * p, fold=14)
def sf_kill(t):
    up = lerp([(0, 0), (.32, 1), (.42, 1), (.60, 0), (1, 0)], t); hit = lerp([(0, 0), (.42, 0), (.60, 1), (.74, 1), (1, 0)], t)
    turn('Root0_JNT', x=-10 * up + 24 * hit, z=-10 * up + 12 * hit); shift('Root0_JNT', y=.12 * up - .22 * hit, z=.12 * up - .02 * hit)
    turn('Spine0_JNT', x=-10 * up + 12 * hit); turn('Spine2_JNT', x=-8 * up + 10 * hit); tail(14 - 10 * up + 40 * hit, 0, 4, 6 * t)
    claw('Right', -12 - 88 * up - 44 * hit, 4 + 14 * up, -22 - 34 * up - 12 * hit, 0, 8 + 14 * hit); claw('Left', -20 - 78 * up - 40 * hit, 4 + 14 * up, -26 - 34 * up - 8 * hit, 0, 8 + 14 * hit)
    turn('Head0_JNT', x=10 * up - 26 * hit)
    sf_wings(spread=18 * up - 14 * hit, lift=18 * up - 10 * hit, curl=-12 * up + 16 * hit, wave=6, phase=6 * t, fold=10 * hit)
def sf_vent(t):
    sq = lerp([(0, 0), (.25, 1), (.42, 0), (1, 0)], t); hop = lerp([(0, 0), (.25, 0), (.5, 1), (1, 1)], t); fall = lerp([(0, 0), (.48, 0), (1, 1)], t)
    shift('Root0_JNT', z=-.10 * sq + .30 * hop * (1 - fall) - 2.3 * fall * fall); turn('Spine0_JNT', x=16 * sq + 4); tail(14 + 40 * sq, 0, 6, 7 * t)
    claw('Right', -12 + 24 * sq - 30 * hop, 4 - 6 * hop, -22 - 50 * hop, 0, 10); claw('Left', -20 + 24 * sq - 30 * hop, 4 - 6 * hop, -26 - 50 * hop, 0, 10); turn('Head0_JNT', x=-10 * sq + 14 * fall)
    sf_wings(lift=-12 * hop, fold=16 * sq + 44 * hop, wave=3, phase=7 * t)
def sf_ventout(t): sf_vent(1 - t)
def sf_ghost(t):
    p = 2 * pi * t; b, d = math.sin(p), math.cos(p)
    turn('Root0_JNT', x=14); shift('Root0_JNT', z=.22 + .07 * b); tail(46, 0, 9, p); turn('Spine0_JNT', x=8 + 2 * d)
    claw('Right', -30 + 6 * d, 6, -20 - 6 * d, 0, 4); claw('Left', -34 - 6 * d, 6, -20 + 6 * d, 0, 4); turn('Head0_JNT', x=-16, y=5 * d)
    sf_wings(spread=6 + 5 * b, lift=4 * d, wave=9, phase=p, fold=8)
def sf_death(t):
    f = lerp([(0, 0), (.18, -.10), (.72, 1.05), (.86, .97), (1, 1)], t)
    turn('Root0_JNT', x=-78 * max(f, 0)); shift('Root0_JNT', z=-.28 * max(f, 0), y=.1 * f); tail(14 + 30 * f, 20 * f, 4 * (1 - t), 6 * t)
    claw('Right', -12 - 10 * f, 4 + 34 * f, -22 + 14 * f, 0, 10); claw('Left', -20 - 10 * f, 4 + 34 * f, -26 + 14 * f, 0, 10); turn('Head0_JNT', x=-10 * f, z=24 * f)
    sf_wings(lift=-16 * f, curl=14 * f, fold=34 * f)
def sf_climb(t):
    s = math.sin(2 * pi * t); turn('Spine0_JNT', x=8, y=5 * s); tail(10, 0, 9, 2 * pi * t)
    claw('Right', -128 - 24 * s, 4, -26 + 16 * s, 0, 18); claw('Left', -128 + 24 * s, 4, -26 - 16 * s, 0, 18); turn('Head0_JNT', x=-18); shift('Root0_JNT', z=.06 + .05 * abs(s)); turn('Root0_JNT', z=130)
    sf_wings(spread=14, lift=4, wave=6, phase=2 * pi * t, fold=8)
def sf_win(t):            # both claws up, souls for everybody
    p = 2 * pi * t; u = abs(math.sin(p)); s = math.sin(p)
    shift('Root0_JNT', z=.02 + .14 * u); turn('Spine0_JNT', x=-4 - 12 * u, y=5 * s); tail(16 + 14 * u, 0, 8, 2 * p)
    claw('Right', -74 - 30 * u, 16, -34, 0, -6 + 16 * u); claw('Left', -78 - 30 * u, 16, -34, 0, -6 + 16 * u); turn('Head0_JNT', x=-6 - 14 * u)
    sf_wings(spread=18 * u, lift=12 * u - 4, wave=12, phase=2 * p)
def sf_fly(t):
    p = 2 * pi * t; s, c = math.sin(p), math.cos(p)
    turn('Spine0_JNT', x=-14 + 5 * c); tail(30, 0, 18, 2 * p); claw('Right', -60 + 40 * s, 26, -20 + 20 * c, 0, -8); claw('Left', -66 - 40 * s, 26, -20 - 20 * c, 0, -8); turn('Head0_JNT', x=-10, z=14 * s); shift('Root0_JNT', z=.1)
    sf_wings(spread=12 + 10 * s, lift=10 * c, wave=18, phase=2 * p, fold=12)

# ---- Guests with arms and legs. Arms are aimed, so a T pose and an A pose end up the same: fwd 0 hangs down, 90 points forward, 180 up ----
def delta(name):          # how far a bone has turned from its rest, in world axes
    p = arm.pose.bones[name]; d = p.matrix.to_3x3().normalized() @ p.bone.matrix_local.to_3x3().normalized().inverted(); return A3 @ d @ A3.inverted()
def aim(bone, child, v):
    p, c = arm.pose.bones[bone], arm.pose.bones[child]; now = A3 @ (c.matrix.translation - p.matrix.translation); q = now.rotation_difference(v)
    R = (A3.inverted() @ q.to_matrix() @ A3).to_4x4(); h = Matrix.Translation(p.matrix.translation); p.matrix = h @ R @ h.inverted() @ p.matrix; bpy.context.view_layer.update()
def reach(side, fwd, out=10, bend=20, inn=0):   # bend: the forearm goes further forward, inn: and towards the middle
    k = 1 if side == 'L' else -1; D = delta(G['chest'])
    v = lambda f, o: D @ Vector((k * math.sin(rad(o)), -math.sin(rad(f)) * math.cos(rad(o)), -math.cos(rad(f)) * math.cos(rad(o))))
    aim(G['arm'][side], G['elbow'][side], v(fwd, out)); aim(G['elbow'][side], G['hand'][side], v(fwd + bend, out - inn))
def leg(side, fwd, bend=8, out=0, toe=None):
    k = 1 if side == 'L' else -1; turn(G['thigh'][side], x=-fwd, y=-out * k); turn(G['knee'][side], x=bend); turn(G['ankle'][side], x=(fwd - bend) * .6 if toe is None else toe)
def body(lean=0, side=0, z=0, head=0, hz=0):
    turn(G['spine'], x=lean * .5, y=side * .5, z=z * .5); turn(G['chest'], x=lean * .5, y=side * .5, z=z * .5); turn(G['skull'], x=head, z=hz)
def chain(names, x=0, wave=0, phase=0, y=0):
    for i, n in enumerate(names): turn(n, x=x + wave * math.sin(phase - i * .8), y=y)
def loose(p, wind=0, wave=4, l=0, r=0):         # hair, cloth, tail and wings. wind: how hard they stream back, l and r: where the thighs are
    if HERO == 'marci':
        chain(['Ponytail_0', 'Ponytail_1', 'Ponytail_2'], wind * 5, wave, p)
        for n in ('CapeA_%d_L', 'CapeB_%d', 'CapeA_%d_R'): chain([n % i for i in range(4)], wind * 11, wave, p + (.5 if 'B' in n else 0))
    if HERO == 'agnes':
        chain(['Sp_Hi_Tail0_B_00', 'Sp_Hi_Tail0_B_01', 'Sp_Hi_Tail0_B_02'], wind * 12, wave * 2, p)
        for s, th in (('L', l), ('R', r)):
            a = s * 2; turn(f'Sp_Hi_CSkirt0_F{a}_00', x=-max(0, th) * .8 + wind * 3); turn(f'Sp_Hi_CSkirt0_{s}_00', x=-th * .4 + wind * 5); turn(f'Sp_Hi_CSkirt0_B{s}_00', x=max(0, -th) * .8 + wind * 7)
            chain([f'Sp_Hi_CSkirt0_B{s}_0{i}' for i in (1, 2)], wind * 7, wave, p); turn(f'Sp_He_Ear0_{s}_00', x=wind * 6 + wave * .6 * math.sin(p * 2))
            chain([f'Sp_He_Hair5_{s}_00', f'Sp_He_Hair4_R_0{0 if s == "R" else 1}'], wind * 4, wave * .5, p)
    if HERO == 'nagant':
        chain(HAIR, wind * 5, wave, p)
    if HERO == 'terror':
        for s, k in (('Left', 1), ('Right', -1)): turn(s + 'Wing0_JNT', y=(-18 + wave * 2.2 * math.sin(p)) * -k, x=wind * 5); turn(s + 'Wing1_JNT', y=wave * 1.6 * math.sin(p - .8) * k); turn(s + 'Antenna0_JNT', x=wave * .8 * math.sin(p))
HAIR = ['AC_C_hair_A_079', 'AC_C_hair_B_080', 'AC_C_hair_C_081', 'AC_C_hair_D_082']
CALM = dict(terror=(14, 24, 26), marci=(4, 14, 22), agnes=(6, 20, 14), nagant=(4, 12, 16)).get(HERO, (0, 0, 0))   # arms at rest: forward, outwards, bend
def h_idle(t):
    p = 2 * pi * t; b = math.sin(p); f, o, e = CALM
    body(3 + 1.5 * b, 0, 0, -2 * b, 3 * math.sin(p + 1))
    if HERO == 'nagant': shift(G['root'], x=.012 * b); leg('L', 4, 6, 6); leg('R', -3, 4, 4); reach('L', -14, 30, 62, 50); reach('R', f + 3 * b, o, e)   # a hand on the hip
    elif HERO == 'marci': leg('L', 6, 8, 4); leg('R', -6, 8, 4); reach('L', 34 + 3 * b, 16, 84, 22); reach('R', 24 - 3 * b, 16, 88, 22)                # fists ready
    elif HERO == 'terror': leg('L', 4, 6, 5); leg('R', -4, 6, 5); reach('L', f + 4 * b, o, e); reach('R', f - 4 * b, o, e)
    else: reach('L', f + 4 * b, o, e); reach('R', f - 4 * b, o, e)
    loose(p); ground()
def h_walk(t):            # a run
    p = 2 * pi * t; s, c = math.sin(p), math.cos(p); w = dict(terror=40, marci=46, agnes=40, nagant=44)[HERO]
    turn(G['root'], x=5, z=-6 * s, y=-3 * c); th = {}
    for side, k in (('L', 1), ('R', -1)): th[side] = w * k * s + 8; leg(side, th[side], 14 + 66 * max(0, k * c))
    body(12 if HERO != 'agnes' else 8, 3 * c, 12 * s, -12, -8 * s)
    if HERO == 'agnes': reach('L', -34 - 12 * s, 26, 6); reach('R', -34 + 12 * s, 26, 6)                                                                     # sleeves stream behind
    else: q = 92 if HERO != 'terror' else 56; reach('L', -46 * s, 14, q, 10); reach('R', 46 * s, 14, q, 10)
    loose(2 * p, 2.6, 5, th['L'], th['R']); ground(.07 * abs(c))
def h_kill(t):
    up = lerp([(0, 0), (.30, 1), (.40, 1), (.58, 0), (1, 0)], t); hit = lerp([(0, 0), (.40, 0), (.56, 1), (.74, 1), (1, 0)], t); f, o, e = CALM
    if HERO == 'nagant':   # the arm is the rifle
        lift = lerp([(0, 0), (.38, 1), (.78, 1), (1, 0)], t); kick = lerp([(0, 0), (.48, 0), (.56, 1), (.80, 0), (1, 0)], t)
        leg('L', 16 * lift, 14 * lift, 4); leg('R', -16 * lift, 8, 4); body(4 - 9 * kick, 0, 16 * lift, 0, -14 * lift); reach('R', 88 * lift + 12 * kick, 10 - 6 * lift, 16 - 14 * lift); reach('L', 62 * lift, 18, 42 * lift + 16, 46 * lift); loose(6 * t, -1 * kick)
    elif HERO == 'terror':
        turn(G['root'], x=-8 * up + 14 * hit); leg('L', 30 * hit - 6 * up, 24 * hit + 6, 4); leg('R', -22 * hit, 10 + 12 * up, 4); body(-10 * up + 18 * hit, 0, 0, 8 * up - 20 * hit)
        for s in 'LR': reach(s, f + 130 * up + 62 * hit, o + 14 * up - 16 * hit, e + 20 * up)
        loose(3 * t, 0, 5 + 8 * up)
    elif HERO == 'marci':  # a straight right with a step
        turn(G['root'], x=6 * hit); leg('L', 34 * hit + 6, 26 * hit + 8, 3); leg('R', -30 * hit - 6, 10 + 18 * up, 3); body(-5 * up + 10 * hit, 0, -34 * up + 40 * hit, -4, 24 * up - 30 * hit)
        reach('R', -40 * up + 24 + 70 * hit, 16 - 14 * hit, 88 + 10 * up - 92 * hit, 22 - 20 * hit); reach('L', 50 * up + 34 - 50 * hit, 16, 84 + 10 * hit, 22); loose(6 * t, 2 * hit, 4)
    else:                  # jumps and slaps with the long sleeves
        turn(G['root'], x=-8 * up + 16 * hit); leg('L', 26 * hit, 20 * hit + 10 * up, 4); leg('R', -24 * hit, 12 + 16 * up, 4); body(-10 * up + 16 * hit, 0, 0, 6 * up - 14 * hit)
        for s in 'LR': reach(s, f + 158 * up + 78 * hit, o - 6 * hit, e - 8 * up)
        loose(5 * t, 1.5 * hit, 5, 26 * hit, -24 * hit)
    ground(.16 * max(0, math.sin(pi * smooth(.3, .6, t))) if HERO in ('terror', 'agnes') else 0)
def h_vent(t):
    sq = lerp([(0, 0), (.25, 1), (.42, 0), (1, 0)], t); hop = lerp([(0, 0), (.25, 0), (.5, 1), (1, 1)], t); fall = lerp([(0, 0), (.48, 0), (1, 1)], t); q = hop * (1 - fall); f, o, e = CALM
    th = 48 * sq + 34 * q; body(22 * sq + 4, 0, 0, -10 * sq + 14 * fall)
    for s in 'LR': leg(s, th, 82 * sq + 62 * q + 6, 3); reach(s, f * (1 - hop) - 30 * sq + 168 * hop, o * (1 - hop) + 9, e * (1 - hop) + 6)
    if HERO == 'terror':   # the wings have to fit into the hole
        for s, k in (('Left', 1), ('Right', -1)): turn(s + 'Wing0_JNT', y=-46 * hop * k)
    loose(6 * t, -1.6 * fall, 4, th, th); ground(.42 * hop * (1 - fall) - 2.9 * fall * fall)
def h_ghost(t):
    p = 2 * pi * t; b, d = math.sin(p), math.cos(p); turn(G['root'], x=14); ground(.30 + .07 * b)
    for s, k in (('L', 1), ('R', -1)): leg(s, -20 + 6 * k * d, 34 + 5 * d, 0, 30); reach(s, 46 + 6 * k * d, 12, 26, 6)
    body(4 + 2 * d, 0, 0, -14, 4 * d); loose(p, 1.8, 6, -20, -20)
def h_climb(t):
    s = math.sin(2 * pi * t); body(4, 4 * s, 0, -16)
    for side, k in (('L', 1), ('R', -1)): leg(side, 42 + 26 * k * s, 66 + 26 * k * s, 6); reach(side, 146 - 26 * k * s, 12, 10 + 18 * k * s, 8)
    loose(2 * pi * t, .4, 4, 30, 30); ground(.06 + .05 * abs(s)); turn(G['root'], z=130)
def h_win(t):
    p = 2 * pi * t; u = abs(math.sin(p)); s = math.sin(p); n = 1 - u; leg('L', 30 * n + 22 * u, 52 * n + 40 * u, 4); leg('R', 30 * n - 10 * u, 52 * n + 30 * u, 4); body(6 - 12 * u, 6 * s, 0, -4 - 10 * u)
    if HERO == 'nagant': reach('R', 172, 8 + 4 * s, 4); reach('L', -14, 30, 62, 50)
    else:
        for side, k in (('L', 1), ('R', -1)): reach(side, 128 + 40 * u, 22 + 6 * k * s, 22)
    loose(2 * p, -.6 * u, 7, 30 * n, 30 * n); ground((.16 if HERO == 'nagant' else .28) * u)
def h_fly(t):
    p = 2 * pi * t; s, c = math.sin(p), math.cos(p)
    for side, k in (('L', 1), ('R', -1)): leg(side, 20 + 38 * k * s, 40 + 24 * k * c, 12); reach(side, 104 + 46 * k * s, 34, 22 + 20 * k * c)
    body(-12 + 5 * c, 0, 0, -10, 14 * s); loose(2 * p, -1, 4 if HERO == 'terror' else 9, 30 * s, -30 * s)
    if HERO == 'terror':
        for s_, k in (('Left', 1), ('Right', -1)): turn(s_ + 'Wing0_JNT', y=-22 * k)
    ground(.25)
def h_death(t):
    f = max(-.12, lerp([(0, 0), (.18, -.10), (.72, 1.05), (.86, .97), (1, 1)], t)); b = lerp([(0, 0), (.3, 1), (.7, .35), (1, 0)], t); g = max(f, 0); a, o, e = CALM
    for side, k in (('L', 1), ('R', -1)): leg(side, 26 * b + (14 if k > 0 else 4) * g, 44 * b + (26 if k > 0 else 6) * g, 8 * g); reach(side, a + 40 * b - 6 * g, o + 42 * g, e)
    body(-8 * f, 0, 0, -12 * f, 24 * g); loose(5 * t, 1 * b * (1 - g), 4 * (1 - g))
    if HERO == 'terror':
        for s, k in (('Left', 1), ('Right', -1)): turn(s + 'Wing0_JNT', x=-50 * g, y=-38 * g * k)
    turn(G['root'], x=-84 * g); ground(); shift(G['root'], y=(.22 if HERO == 'terror' else -.15 if HERO == 'agnes' else .55) * g)

# ---- Broodmother: eight legs, each one lifted, swung and put down ----
LEGS = [(tag, side, i) for side in 'LR' for i, tag in enumerate(('_C', '_B', '_A', ''))]   # from the front to the back
def spider(lift=lambda i, k: 0, swing=lambda i, k: 0, fold=lambda i, k: 0):
    for tag, side, i in LEGS:
        k = 1 if side == 'L' else -1; n = lambda j: f'SimpleBugLeg_{j}{tag}_{side}'
        turn(n(0), z=swing(i, k) * -k); turn(n(0), y=-lift(i, k) * k); turn(n(2), y=fold(i, k) * k)
def b_rest(breath=0, bite=0):
    turn('butt_start', x=-4 + 3 * breath); turn('head', x=-2 * breath); turn('jaw', x=bite); turn('big_teeth2_0_A_L', z=-bite); turn('big_teeth3_0_A_R', z=bite)
def b_idle(t):
    p = 2 * pi * t; b = math.sin(p); shift('root', z=.03 * b); spider(lambda i, k: (7 * max(0, math.sin(p + i * 2 + k)) if i == 0 else 0) - 1.5 * b, lambda i, k: 0); b_rest(b, 5 + 5 * b)
def b_walk(t):            # alternating fours
    p = 2 * pi * t; ph = lambda i, k: p + (pi if (i + (k > 0)) % 2 else 0)
    spider(lambda i, k: 20 * max(0, math.cos(ph(i, k))), lambda i, k: 20 * math.sin(ph(i, k))); shift('root', z=.03 * math.cos(2 * p)); turn('root', x=3, z=2 * math.sin(p)); b_rest(math.sin(2 * p), 6)
def b_kill(t):
    up = lerp([(0, 0), (.32, 1), (.42, 1), (.60, 0), (1, 0)], t); hit = lerp([(0, 0), (.42, 0), (.58, 1), (.74, 1), (1, 0)], t)
    spider(lambda i, k: (46 * up - 6 * hit, 16 * up, 0, -4 * up)[i], lambda i, k: (-10 * hit, -6 * hit, 0, 0)[i]); b_rest(0, 30 * up + 4 * hit); turn('spine1', x=-14 * up + 10 * hit); shift('root', y=.16 * up - .20 * hit, z=.10 * up); turn('root', x=-16 * up + 9 * hit)
def b_vent(t):
    sq = lerp([(0, 0), (.25, 1), (.42, 0), (1, 0)], t); hop = lerp([(0, 0), (.25, 0), (.5, 1), (1, 1)], t); fall = lerp([(0, 0), (.48, 0), (1, 1)], t)
    spider(lambda i, k: -16 * sq + 30 * hop, lambda i, k: 0, lambda i, k: 62 * hop); b_rest(0, 10 * hop); shift('root', z=-.06 * sq + .42 * hop * (1 - fall) - 2.6 * fall * fall); turn('root', x=30 * fall); arm.pose.bones['root'].scale = (1 - .28 * hop,) * 3; bpy.context.view_layer.update()
def b_ghost(t):
    p = 2 * pi * t; b = math.sin(p); shift('root', z=.34 + .07 * b); spider(lambda i, k: -12 + 7 * math.sin(p - i * .7), lambda i, k: 6 * math.cos(p - i * .7), lambda i, k: 14); b_rest(b, 8)
def b_climb(t):           # straight up, belly to the ladder
    b_walk(t); turn('root', x=-62); shift('root', z=.75); turn('root', z=130)
def b_win(t):
    p = 2 * pi * t; u = abs(math.sin(p)); spider(lambda i, k: (52 + 16 * k * math.sin(p), 10 * u, 0, -4)[i], lambda i, k: (8 * math.sin(p), 0, 0, 0)[i]); b_rest(math.sin(p), 14 + 14 * u); turn('spine1', x=-12); shift('root', z=.10 + .14 * u); turn('root', x=-14)
def b_fly(t):
    p = 2 * pi * t; spider(lambda i, k: 24 + 24 * math.sin(p + i * 1.7 + k), lambda i, k: 16 * math.cos(p + i * 1.7), lambda i, k: 20); b_rest(math.sin(p), 26); shift('root', z=.4)
def b_death(t):           # on the back with the legs pulled in
    f = max(0, lerp([(0, 0), (.15, 0), (.66, 1.05), (.82, .97), (1, 1)], t)); j = math.sin(pi * smooth(0, .7, t))
    spider(lambda i, k: 20 * j + 26 * f, lambda i, k: (14, 6, -6, -14)[i] * f, lambda i, k: 58 * f); b_rest(0, 20 * j); turn('root', y=172 * f); ground(.35 * j)
if HERO == 'sf': idle, walk, kill, vent, ghost, climb, win, fly, death = sf_idle, sf_walk, sf_kill, sf_vent, sf_ghost, sf_climb, sf_win, sf_fly, sf_death
elif HERO == 'brood': idle, walk, kill, vent, ghost, climb, win, fly, death = b_idle, b_walk, b_kill, b_vent, b_ghost, b_climb, b_win, b_fly, b_death
elif GUEST: idle, walk, kill, vent, ghost, climb, win, fly, death = h_idle, h_walk, h_kill, h_vent, h_ghost, h_climb, h_win, h_fly, h_death
def ventout(t): vent(1 - t)
# name, function, frames, frames per second, loops
CLIPS = [('Idle', idle, 8, 8, True), ('Walk', walk, 12, 16, True), ('Kill', kill, 10, 15, False), ('VentIn', vent, 8, 16, False), ('Ghost', ghost, 8, 8, True),
         ('Climb', climb, 8, 10, True), ('Win', win, 8, 10, True), ('Fly', fly, 8, 10, True), ('Death', death, 10, 12, False), ('VentOut', ventout, 8, 16, False)]
SHEET = CLIPS[:9]          # VentOut is VentIn backwards

sc.render.fps = 24
arm.animation_data_create(); acts = {}
for name, fn, n, fps, loop in CLIPS:
    act = bpy.data.actions.new(name); act.use_fake_user = True; arm.animation_data.action = act
    count = n + 1 if loop else n
    for i in range(count):
        reset(); fn((i % n) / n if loop else i / (n - 1)); fr = 1 + i * 24 / fps
        for p in arm.pose.bones:
            p.keyframe_insert('rotation_quaternion', frame=fr); 
            if p.name in ('root', 'stomach1_0', 'spine3', 'Root0_JNT') or G and p.name == G['root']: p.keyframe_insert('location', frame=fr)
            if HERO == 'brood' and p.name == 'root': p.keyframe_insert('scale', frame=fr)
    acts[name] = act; print('CLIP', name, count)
def use(name):
    arm.animation_data.action = acts[name]; arm.animation_data.action_slot = acts[name].slots[0]

# ---- 3. Files ----
use('Idle'); sc.frame_start = 1; sc.frame_end = 25; sc.frame_set(1)
if not ONLY:
    bpy.ops.export_scene.gltf(filepath=os.path.join(HERE, HERO + '_among.glb'), export_format='GLB', export_animation_mode='ACTIONS', export_image_format='AUTO', export_yup=True)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(HERE, HERO + '_among.blend'), compress=True, copy=True)

# ---- 4. The sprite sheet: 8 x 10 cells of 384, the character looks to the right ----
CELL, SS, COLS, ROWS = 384, 2, 8, 10
sc.render.engine = 'BLENDER_EEVEE'; sc.render.film_transparent = True; sc.view_settings.view_transform = 'Standard'
sc.render.resolution_x = sc.render.resolution_y = CELL * SS; sc.render.resolution_percentage = 100
sc.render.image_settings.file_format = 'PNG'; sc.render.image_settings.color_mode = 'RGBA'
w = bpy.data.worlds.new('w'); sc.world = w; w.use_nodes = True
bg = next(n for n in w.node_tree.nodes if n.type == 'BACKGROUND'); bg.inputs[0].default_value = (.75, .8, 1, 1); bg.inputs[1].default_value = .22 if HERO == 'sf' else .42
def sun(d, e, c):
    l = bpy.data.lights.new('s', 'SUN'); l.energy = e; l.color = c; l.angle = .2; o = bpy.data.objects.new('s', l); sc.collection.objects.link(o); o.rotation_euler = Vector(d).to_track_quat('-Z', 'Y').to_euler()
k = dict(sf=.72, terror=1.2, brood=1.25, agnes=.78, nagant=.95).get(HERO, 1)   # the dark ones need more light on a dark deck
# One strong light from above and in front leaves the back in shadow, two rims cut the figure out of the background: that is what makes a small picture look solid
sun((.45, .95, -1.1), 4.6 * k, (1, .95, .86)); sun((-.45, -1, -.45), (7.5 if HERO == 'sf' else 4.2) * k, (1, .22, .30) if HERO == 'sf' else (.55, .72, 1)); sun((-1, .55, -.7), 2.4 * k, (.8, .45, 1) if HERO == 'sf' else (.75, .85, 1)); sun((1, .6, .15), .7 * k, (.8, .85, 1))
for m in {m for o in bpy.data.objects if o.type == 'MESH' for m in o.data.materials if m and m.use_nodes}:   # dark folds and joints
    nt = m.node_tree; b = next((n for n in nt.nodes if n.type == 'BSDF_PRINCIPLED'), None)
    if not b: continue
    ao = nt.nodes.new('ShaderNodeAmbientOcclusion'); ao.samples = 12; ao.inputs['Distance'].default_value = .22; c = b.inputs['Base Color']
    pw = nt.nodes.new('ShaderNodeMath'); pw.operation = 'POWER'; pw.inputs[1].default_value = 1.5; nt.links.new(ao.outputs['AO'], pw.inputs[0])
    mul = nt.nodes.new('ShaderNodeMix'); mul.data_type = 'RGBA'; mul.blend_type = 'MULTIPLY'; mul.inputs[0].default_value = 1
    if c.links: nt.links.new(c.links[0].from_socket, mul.inputs[6])
    else: mul.inputs[6].default_value = c.default_value
    nt.links.new(pw.outputs[0], mul.inputs[7]); nt.links.new(mul.outputs[2], c)
cam = bpy.data.objects.new('c', bpy.data.cameras.new('c')); sc.collection.objects.link(cam); sc.camera = cam
cam.data.type = 'ORTHO'; cam.data.ortho_scale = 3.2   # skin.h knows this number and the floor line
d = Vector((-1, -.85, .20)).normalized(); cam.location = Vector((0, 0, 1.08)) + d * 10; cam.rotation_euler = (-d).to_track_quat('-Z', 'Y').to_euler()
# The hole of the vent: whatever sinks below the floor is cut out of the picture.
mat = bpy.data.materials.new('hole'); mat.use_nodes = True; nt = mat.node_tree; nt.nodes.clear()
o1 = nt.nodes.new('ShaderNodeOutputMaterial'); h = nt.nodes.new('ShaderNodeHoldout'); nt.links.new(h.outputs[0], o1.inputs[0])
bpy.ops.mesh.primitive_cylinder_add(vertices=48, radius=1.15, depth=4, end_fill_type='NOTHING', location=(0, 0, -2)); hole = bpy.context.object; hole.data.materials.append(mat)

def crisp(c, a):          # the small picture gets its edges back after the scaling
    w = np.maximum(a, 1e-4); q = c * a; blur = sum(np.roll(q, d, (0, 1)) for d in ((0, 1), (0, -1), (1, 0), (-1, 0), (0, 0))) / np.maximum(sum(np.roll(a, d, (0, 1)) for d in ((0, 1), (0, -1), (1, 0), (-1, 0), (0, 0))), 1e-4)
    return np.where(a > .5, np.clip(c + (c - blur) * .75, 0, 1), c)
def grow(a, r):           # soft dilation by a disc, without wrapping across the cell border
    h, w = a.shape; pad = np.pad(a, r); out = a.copy()
    for y in range(-r, r + 1):
        for x in range(-r, r + 1):
            if x * x + y * y <= r * r + 1: out = np.maximum(out, pad[r - y:r - y + h, r - x:r - x + w])
    return out
sheet = np.zeros((ROWS * CELL, COLS * CELL, 4), np.float32); at = 0
for name, fn, n, fps, loop in SHEET:
    use(name); hole.hide_render = name != 'VentIn'
    for i in range(n):
        if (not ONLY or name in ONLY) and i < int(os.environ.get('SKIN_FRAMES', 99)):
            f = 1 + i * 24 / fps; sc.frame_set(int(f), subframe=f - int(f))
            path = os.path.join(TMP, f'f{at:02d}.png'); sc.render.filepath = path; bpy.ops.render.render(write_still=True)
            im = bpy.data.images.load(path); px = np.empty(im.size[0] * im.size[1] * 4, np.float32); im.pixels.foreach_get(px); bpy.data.images.remove(im)
            px = px.reshape(CELL * SS, CELL * SS, 4)[::-1]; a = px[..., 3:4]; rgb = np.clip(px[..., :3], 0, 1)
            if name == 'Ghost': g = rgb.mean(-1, keepdims=True); rgb = np.clip((g * .75 + rgb * .25) * np.array([.86, 1.0, 1.16]) + .12, 0, 1)
            edge = grow(a[..., 0], 5)[..., None]
            pre = rgb * a + np.array([.05, .04, .07]) * (edge * (1 - a)); al = np.maximum(edge, a)
            pre = pre.reshape(CELL, SS, CELL, SS, 3).mean((1, 3)); al = al.reshape(CELL, SS, CELL, SS, 1).mean((1, 3))
            if al[0].max() + al[-1].max() + al[:, 0].max() + al[:, -1].max() > 0: print('TOUCHES THE EDGE', name, i)
            y, x = at // COLS * CELL, at % COLS * CELL
            sheet[y:y + CELL, x:x + CELL] = np.concatenate([crisp(pre / np.maximum(al, 1e-4), al), al], -1)
        at += 1
out = bpy.data.images.new('sheet', COLS * CELL, ROWS * CELL, alpha=True); out.pixels.foreach_set(sheet[::-1].ravel())
out.filepath_raw = os.path.join(TMP, HERO + '_sheet.png'); out.file_format = 'PNG'; out.save()
print('SHEET', at, 'frames', out.filepath_raw)
