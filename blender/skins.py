# Builds the light Among Us version of a hero: small textures, 4 bone influences, 7 animations,
# a GLB and the sprite sheet the mod shows in the game. The source .blend is only read.
# blender -b --factory-startup --disable-autoexec blender/pudge.stl.blend -P blender/skins.py -- pudge <temp dir> [clip,clip]
# blender -b --factory-startup --disable-autoexec blender/sf.blend        -P blender/skins.py -- sf    <temp dir> [clip,clip]
import bpy, math, os, sys, numpy as np
from mathutils import Matrix, Vector
args = sys.argv[sys.argv.index('--') + 1:]
HERO, TMP = args[0], args[1]; ONLY = args[2].split(',') if len(args) > 2 else None; PUDGE = HERO == 'pudge'
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(HERE)
sc = bpy.context.scene; arm = next(o for o in bpy.data.objects if o.type == 'ARMATURE')
rad = math.radians; pi = math.pi

# ---- 1. Clean: other heroes' textures, the stand, empties, the camera ----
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

def paint():              # Shadow Fiend came without textures: charred skin, lava cracks, glowing claws, horns and eyes, baked to 512 pixels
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
        crack = calc('SUBTRACT', 1, calc('MULTIPLY', vor.outputs['Distance'], 13)); where = calc('MULTIPLY', calc('SUBTRACT', noise.outputs['Fac'], .40), 6)
        crack = calc('MULTIPLY', crack, where)
        ao = node('ShaderNodeAmbientOcclusion', samples=8); ao.inputs['Distance'].default_value = 9
        edge = calc('MULTIPLY', calc('SUBTRACT', geo.outputs['Pointiness'], .515), 9)
        at = node('ShaderNodeAttribute', attribute_name='heat').outputs['Fac']; ey = node('ShaderNodeAttribute', attribute_name='eye').outputs['Fac']
        c = mix(noise.outputs['Fac'], (.010, .006, .016), (.050, .020, .036)); c = mix(edge, c, (.17, .075, .10)); c = mix(calc('SUBTRACT', 1, ao.outputs['AO']), c, (.012, .004, .010))
        c = mix(calc('POWER', at, 1.3), c, (.50, .025, .008)); c = mix(crack, c, (.45, .04, .008)); c = mix(ey, c, (1, .75, .2))
        hot = calc('MULTIPLY', calc('POWER', at, 2.2), .75); hot = calc('MAXIMUM', hot, crack)
        glow = mix(hot, (0, 0, 0), (1, .13, .015)); glow = mix(calc('POWER', hot, 5), glow, (1, .45, .08)); glow = mix(ey, glow, (1, .70, .18))
        em = node('ShaderNodeEmission'); out = node('ShaderNodeOutputMaterial'); L(em.outputs[0], out.inputs[0])
        me.materials.clear(); me.materials.append(m); made = {}
        for kind, src in (('color', c), ('glow', glow)):
            L(src, em.inputs[0]); size = 512 if kind == 'color' else 256
            im = bpy.data.images.new(f'sf_{part}_{kind}', size, size); t = node('ShaderNodeTexImage', image=im); N.active = t
            bpy.ops.object.select_all(action='DESELECT'); o.select_set(True); bpy.context.view_layer.objects.active = o
            bpy.ops.object.bake(type='EMIT')
            path = os.path.join(TMP, im.name + '.jpg'); im.filepath_raw = path; im.file_format = 'JPEG'; im.save(quality=90)
            made[kind] = bpy.data.images.load(path); made[kind].name = f'sf_{part}_{kind}.jpg'; made[kind].pack(); N.remove(t); bpy.data.images.remove(im)
        N.clear(); bs = node('ShaderNodeBsdfPrincipled'); out = node('ShaderNodeOutputMaterial'); L(bs.outputs[0], out.inputs[0])
        L(node('ShaderNodeTexImage', image=made['color']).outputs[0], bs.inputs['Base Color']); L(node('ShaderNodeTexImage', image=made['glow']).outputs[0], bs.inputs['Emission Color'])
        bs.inputs['Emission Strength'].default_value = 1.6; bs.inputs['Roughness'].default_value = .55
        for a in ('heat', 'eye'): me.attributes.remove(me.attributes[a])
EYE = (2.3, 84.0, 1.7, 3.0)   # x, z, radius, how far back
if PUDGE: shrink()
else:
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
arm.name = 'Pudge' if PUDGE else 'ShadowFiend'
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
legs = bpy.data.objects.get('pudge_base_legs')
def lowest():
    e = legs.evaluated_get(bpy.context.evaluated_depsgraph_get()); m = e.to_mesh()
    z = min((legs.matrix_world @ v.co).z for v in m.vertices); e.to_mesh_clear(); return z
def ground(lift=0): shift('root', z=lift - lowest())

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

# ---- Shadow Fiend: no legs, he hovers on his tail ----
def tail(x=0, y=0, wave=0, phase=0):
    for i in range(4): turn(f'Tail{i}_JNT', x=x / 4 + wave * math.sin(phase - i * 0.9), y=y / 4 + 0.5 * wave * math.cos(phase - i * 0.9))
def claw(side, x=0, y=0, elbow=0, hand=0, grip=0):   # y+ spreads the arm outwards
    k = 1 if side == 'Left' else -1
    turn(side + 'Arm1_JNT', y=-y * k); turn(side + 'Arm1_JNT', x=x); turn(side + 'Arm2_JNT', x=elbow); turn(side + 'Arm3_JNT', x=hand)
    for f in ('MidFng', 'Pinky', 'IndexFng'): turn(f'{side}{f}0_JNT', x=-grip); turn(f'{side}{f}1_JNT', x=-grip)
def sf_idle(t):
    p = 2 * pi * t; b, d = math.sin(p), math.cos(p)
    shift('Root0_JNT', z=.05 * b); turn('Spine0_JNT', x=4 + 2 * d); turn('Spine2_JNT', x=2 * d); tail(14, 0, 7, p)
    claw('Right', -12 + 4 * d, 4 + 2 * b, -22 - 5 * d, 0, 8 + 6 * b); claw('Left', -20 - 4 * d, 4 + 2 * b, -26 + 5 * d, 0, 8 - 6 * b); turn('Head0_JNT', x=-4 - 3 * d, y=2 * b)
def sf_walk(t):
    p = 2 * pi * t; s, c = math.sin(p), math.cos(p)
    turn('Root0_JNT', x=20, z=-7 * s, y=4 * c); shift('Root0_JNT', z=.05 * math.cos(2 * p)); turn('Spine0_JNT', x=6, z=-6 * s); turn('Spine2_JNT', x=4, z=-6 * s)
    tail(42, 0, 10, 2 * p); claw('Right', 8 - 34 * s, 6, -30 - 14 * s, 0, 14); claw('Left', 8 + 34 * s, 6, -30 + 14 * s, 0, 14); turn('Head0_JNT', x=-24, z=14 * s)
def sf_kill(t):
    up = lerp([(0, 0), (.32, 1), (.42, 1), (.60, 0), (1, 0)], t); hit = lerp([(0, 0), (.42, 0), (.60, 1), (.74, 1), (1, 0)], t)
    turn('Root0_JNT', x=-10 * up + 24 * hit, z=-10 * up + 12 * hit); shift('Root0_JNT', y=.12 * up - .22 * hit, z=.12 * up - .02 * hit)
    turn('Spine0_JNT', x=-10 * up + 12 * hit); turn('Spine2_JNT', x=-8 * up + 10 * hit); tail(14 - 10 * up + 40 * hit, 0, 4, 6 * t)
    claw('Right', -12 - 88 * up - 44 * hit, 4 + 14 * up, -22 - 34 * up - 12 * hit, 0, 8 + 14 * hit); claw('Left', -20 - 78 * up - 40 * hit, 4 + 14 * up, -26 - 34 * up - 8 * hit, 0, 8 + 14 * hit)
    turn('Head0_JNT', x=10 * up - 26 * hit)
def sf_vent(t):
    sq = lerp([(0, 0), (.25, 1), (.42, 0), (1, 0)], t); hop = lerp([(0, 0), (.25, 0), (.5, 1), (1, 1)], t); fall = lerp([(0, 0), (.48, 0), (1, 1)], t)
    shift('Root0_JNT', z=-.10 * sq + .30 * hop * (1 - fall) - 2.3 * fall * fall); turn('Spine0_JNT', x=16 * sq + 4); tail(14 + 40 * sq, 0, 6, 7 * t)
    claw('Right', -12 + 24 * sq - 30 * hop, 4 - 6 * hop, -22 - 50 * hop, 0, 10); claw('Left', -20 + 24 * sq - 30 * hop, 4 - 6 * hop, -26 - 50 * hop, 0, 10); turn('Head0_JNT', x=-10 * sq + 14 * fall)
def sf_ventout(t): sf_vent(1 - t)
def sf_ghost(t):
    p = 2 * pi * t; b, d = math.sin(p), math.cos(p)
    turn('Root0_JNT', x=14); shift('Root0_JNT', z=.22 + .07 * b); tail(46, 0, 9, p); turn('Spine0_JNT', x=8 + 2 * d)
    claw('Right', -30 + 6 * d, 6, -20 - 6 * d, 0, 4); claw('Left', -34 - 6 * d, 6, -20 + 6 * d, 0, 4); turn('Head0_JNT', x=-16, y=5 * d)
def sf_death(t):
    f = lerp([(0, 0), (.18, -.10), (.72, 1.05), (.86, .97), (1, 1)], t)
    turn('Root0_JNT', x=-78 * max(f, 0)); shift('Root0_JNT', z=-.72 * max(f, 0), y=.1 * f); tail(14 + 30 * f, 20 * f, 4 * (1 - t), 6 * t)
    claw('Right', -12 - 10 * f, 4 + 34 * f, -22 + 14 * f, 0, 10); claw('Left', -20 - 10 * f, 4 + 34 * f, -26 + 14 * f, 0, 10); turn('Head0_JNT', x=-10 * f, z=24 * f)
if not PUDGE: idle, walk, kill, vent, ventout, ghost, death = sf_idle, sf_walk, sf_kill, sf_vent, sf_ventout, sf_ghost, sf_death
# name, function, frames, frames per second, loops
CLIPS = [('Idle', idle, 8, 8, True), ('Walk', walk, 12, 16, True), ('Kill', kill, 10, 15, False), ('VentIn', vent, 8, 16, False),
         ('Ghost', ghost, 8, 8, True), ('VentOut', ventout, 8, 16, False), ('Death', death, 14, 16, False)]
SHEET = CLIPS[:5]          # VentOut is VentIn backwards; the body on the floor belongs to the game

sc.render.fps = 24
arm.animation_data_create(); acts = {}
for name, fn, n, fps, loop in CLIPS:
    act = bpy.data.actions.new(name); act.use_fake_user = True; arm.animation_data.action = act
    count = n + 1 if loop else n
    for i in range(count):
        reset(); fn((i % n) / n if loop else i / (n - 1)); fr = 1 + i * 24 / fps
        for p in arm.pose.bones:
            p.keyframe_insert('rotation_quaternion', frame=fr); 
            if p.name in ('root', 'stomach1_0', 'spine3', 'Root0_JNT'): p.keyframe_insert('location', frame=fr)
    acts[name] = act; print('CLIP', name, count)
def use(name):
    arm.animation_data.action = acts[name]; arm.animation_data.action_slot = acts[name].slots[0]

# ---- 3. Files ----
use('Idle'); sc.frame_start = 1; sc.frame_end = 25; sc.frame_set(1)
if not ONLY:
    bpy.ops.export_scene.gltf(filepath=os.path.join(HERE, HERO + '_among.glb'), export_format='GLB', export_animation_mode='ACTIONS', export_image_format='AUTO', export_yup=True)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(HERE, HERO + '_among.blend'), compress=True, copy=True)

# ---- 4. The sprite sheet: 8 x 6 cells of 256, the character looks to the right ----
CELL, SS, COLS, ROWS = 256, 2, 8, 6
sc.render.engine = 'BLENDER_EEVEE'; sc.render.film_transparent = True; sc.view_settings.view_transform = 'Standard'
sc.render.resolution_x = sc.render.resolution_y = CELL * SS; sc.render.resolution_percentage = 100
sc.render.image_settings.file_format = 'PNG'; sc.render.image_settings.color_mode = 'RGBA'
w = bpy.data.worlds.new('w'); sc.world = w; w.use_nodes = True
bg = next(n for n in w.node_tree.nodes if n.type == 'BACKGROUND'); bg.inputs[0].default_value = (.75, .8, 1, 1); bg.inputs[1].default_value = 1.1
def sun(d, e, c):
    l = bpy.data.lights.new('s', 'SUN'); l.energy = e; l.color = c; l.angle = .2; o = bpy.data.objects.new('s', l); sc.collection.objects.link(o); o.rotation_euler = Vector(d).to_track_quat('-Z', 'Y').to_euler()
k = 1 if PUDGE else 1.35   # the dark one needs more light on a dark deck
sun((.7, .5, -.9), 4.0 * k, (1, .95, .86)); sun((-.5, .9, .1), 1.6 * k, (.6, .75, 1) if PUDGE else (.75, .45, 1))
cam = bpy.data.objects.new('c', bpy.data.cameras.new('c')); sc.collection.objects.link(cam); sc.camera = cam
cam.data.type = 'ORTHO'; cam.data.ortho_scale = 3.2   # skin.h knows this number and the floor line
d = Vector((-1, -.85, .20)).normalized(); cam.location = Vector((0, 0, 1.08)) + d * 10; cam.rotation_euler = (-d).to_track_quat('-Z', 'Y').to_euler()
# The hole of the vent: whatever sinks below the floor is cut out of the picture.
mat = bpy.data.materials.new('hole'); mat.use_nodes = True; nt = mat.node_tree; nt.nodes.clear()
o1 = nt.nodes.new('ShaderNodeOutputMaterial'); h = nt.nodes.new('ShaderNodeHoldout'); nt.links.new(h.outputs[0], o1.inputs[0])
bpy.ops.mesh.primitive_cylinder_add(vertices=48, radius=1.15, depth=4, end_fill_type='NOTHING', location=(0, 0, -2)); hole = bpy.context.object; hole.data.materials.append(mat)

def grow(a, r):           # soft dilation by a disc
    out = a.copy()
    for y in range(-r, r + 1):
        for x in range(-r, r + 1):
            if x * x + y * y <= r * r + 1: out = np.maximum(out, np.roll(a, (y, x), (0, 1)))
    return out
sheet = np.zeros((ROWS * CELL, COLS * CELL, 4), np.float32); at = 0
for name, fn, n, fps, loop in SHEET:
    use(name); hole.hide_render = name != 'VentIn'
    for i in range(n):
        if not ONLY or name in ONLY:
            f = 1 + i * 24 / fps; sc.frame_set(int(f), subframe=f - int(f))
            path = os.path.join(TMP, f'f{at:02d}.png'); sc.render.filepath = path; bpy.ops.render.render(write_still=True)
            im = bpy.data.images.load(path); px = np.empty(im.size[0] * im.size[1] * 4, np.float32); im.pixels.foreach_get(px); bpy.data.images.remove(im)
            px = px.reshape(CELL * SS, CELL * SS, 4)[::-1]; a = px[..., 3:4]; rgb = np.clip(px[..., :3], 0, 1)
            if name == 'Ghost': g = rgb.mean(-1, keepdims=True); rgb = np.clip((g * .75 + rgb * .25) * np.array([.86, 1.0, 1.16]) + .12, 0, 1)
            edge = grow(a[..., 0], 5)[..., None]
            if a[0].max() + a[-1].max() + a[:, 0].max() + a[:, -1].max() > 0: print('TOUCHES THE EDGE', name, i)
            pre = rgb * a + np.array([.05, .04, .07]) * (edge * (1 - a)); al = np.maximum(edge, a)
            pre = pre.reshape(CELL, SS, CELL, SS, 3).mean((1, 3)); al = al.reshape(CELL, SS, CELL, SS, 1).mean((1, 3))
            y, x = at // COLS * CELL, at % COLS * CELL
            sheet[y:y + CELL, x:x + CELL] = np.concatenate([pre / np.maximum(al, 1e-4), al], -1)
        at += 1
out = bpy.data.images.new('sheet', COLS * CELL, ROWS * CELL, alpha=True); out.pixels.foreach_set(sheet[::-1].ravel())
out.filepath_raw = os.path.join(TMP if ONLY else os.path.join(ROOT, 'models'), HERO + '_sheet.png'); out.file_format = 'PNG'; out.save()
print('SHEET', at, 'frames', out.filepath_raw)
