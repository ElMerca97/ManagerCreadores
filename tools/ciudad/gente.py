# Vecinos de la ciudad: 6 personas de Microsoft Rocketbox (MIT) aligeradas, con el paso ya deformado en 16 cuadros (y uno parado).
#   blender -b --factory-startup -P gente.py -- <carpeta de MiJuego> <salida>
# gente.bin: 'GEN1', personas, cuadros; por persona: duración del paso (s), vértices, índices, uv (u16 x2), índices (u16) y por cuadro posición (mm, i16 x3) y normal (i8 x3 + 0)
import bpy, sys, struct, numpy as np
MJ, OUT = sys.argv[sys.argv.index('--') + 1:][:2]
N, TRI = 16, 1900
W, H = 2048, 1280
lam = np.zeros((H, W, 4), 'f'); lam[..., 3] = 1
def leer(f, l):
    try: i = bpy.data.images.load(f'{MJ}/texturas/{f}')
    except RuntimeError: return None
    i.colorspace_settings.name = 'Non-Color'; i.alpha_mode = 'STRAIGHT'; i.scale(l, l); a = np.empty(l * l * 4, 'f'); i.pixels.foreach_get(a); return a.reshape(l, l, 4)[::-1]
def cuarto(k): return (1024 + k % 4 * 256, 512 + k // 4 * 256) if k < 8 else ((k - 8) * 256, 1024) # recuadros de 256
partes = []
for k in range(6):
    bpy.ops.wm.read_factory_settings(use_empty=True); bpy.context.scene.render.fps = 30
    LUG = {'body': (k % 4 * 512, k // 4 * 512, 512), 'head': (*cuarto(k), 256), 'opacity': (*cuarto(6 + k), 256)}
    for n, f in (('body', f'gente_{k}_body_color.jpg'), ('head', f'gente_{k}_head_color.jpg'), ('opacity', f'gente_{k}_opacity.png')):
        x, y, l = LUG[n]; a = leer(f, l)
        if a is not None: lam[y:y + l, x:x + l] = a
    bpy.ops.import_scene.gltf(filepath=f'{MJ}/modelos/gente_{k}.glb')
    arm = next(o for o in bpy.data.objects if o.type == 'ARMATURE'); mallas = [o for o in bpy.data.objects if o.type == 'MESH' and o.find_armature()]
    total = sum(len(o.data.polygons) for o in mallas)
    arm.data.pose_position = 'REST'
    for o in mallas:
        m = o.modifiers.new('liviana', 'DECIMATE'); m.ratio = min(1, TRI / total * (1.6 if 'head' in o.name else 1)); m.use_collapse_triangulate = True
        bpy.context.view_layer.objects.active = o; o.modifiers.move(len(o.modifiers) - 1, 0); bpy.ops.object.modifier_apply(modifier='liviana')
    arm.data.pose_position = 'POSE'
    for t in arm.animation_data.nla_tracks: t.mute = True
    acc = {a.name.split('_')[0].split('.')[0]: a for a in bpy.data.actions}; print('##', k, list(acc), [(o.name, len(o.data.polygons)) for o in mallas])
    def cuadro(a, q):
        arm.animation_data.action = a
        if a.slots: arm.animation_data.action_slot = a.slots[0]
        bpy.context.scene.frame_set(int(q), subframe=q % 1); dg = bpy.context.evaluated_depsgraph_get(); P, No = [], []
        for o in mallas:
            e = o.evaluated_get(dg); me = e.to_mesh(); mw = np.array(o.matrix_world); v = np.empty(len(me.vertices) * 3, 'f'); me.vertices.foreach_get('co', v); v = v.reshape(-1, 3) @ mw[:3, :3].T + mw[:3, 3]
            li = np.empty(len(me.loops), 'i'); me.loops.foreach_get('vertex_index', li); n = np.empty(len(me.loops) * 3, 'f'); me.corner_normals.foreach_get('vector', n); n = n.reshape(-1, 3) @ np.linalg.inv(mw[:3, :3]); n /= np.linalg.norm(n, axis=1)[:, None] + 1e-9
            P.append(v[li]); No.append(n); e.to_mesh_clear()
        return np.concatenate(P), np.concatenate(No)
    U = []
    for o in mallas:
        n = next(p for p in LUG if p in o.data.materials[0].name); x, y, l = LUG[n]; u = np.empty(len(o.data.loops) * 2, 'f'); o.data.uv_layers.active.data.foreach_get('uv', u); u = np.clip(u.reshape(-1, 2), .004, .996); U.append(np.stack([(x + u[:, 0] * l) / W, (y + (1 - u[:, 1]) * l) / H], 1))
    U = np.concatenate(U); c = acc['camina']; f0, f1 = c.frame_range
    cs = [cuadro(c, f0 + (f1 - f0) * i / N) for i in range(N)] + [cuadro(acc['quieto'], acc['quieto'].frame_range[0])]
    P = np.stack([a for a, _ in cs]); No = np.stack([b for _, b in cs]); z = P[N][:, 2].min(); P[..., 2] -= z
    clave = np.concatenate([np.round(P[N] * 1000), np.round(U * 65535), np.round(No[N] * 20)], 1).astype('i4'); _, ix, inv = np.unique(clave, axis=0, return_index=True, return_inverse=True); inv = inv.reshape(-1)
    b = struct.pack('<fII', (f1 - f0) / 30, len(ix), len(inv)) + np.round(U[ix] * 65535).astype('<u2').tobytes() + inv.astype('<u2').tobytes()
    for q in range(N + 1):
        a = np.zeros(len(ix), dtype=[('p', '<i2', 3), ('n', 'i1', 4)]); a['p'] = np.clip(np.round(P[q][ix] * 1000), -32767, 32767); a['n'][:, :3] = np.round(No[q][ix] * 127); b += a.tobytes()
    partes.append(b); print('##', k, 'vértices', len(ix), 'triángulos', len(inv) // 3, 'alto', round(float(P[N][:, 2].max()), 2), 'caja', P[N].min(0).round(2), P[N].max(0).round(2), 'paso', round((f1 - f0) / 30, 2))
open(OUT + '/gente.bin', 'wb').write(struct.pack('<4sII', b'GEN1', 6, N) + b''.join(partes))
i = bpy.data.images.new('g', W, H, alpha=True); i.colorspace_settings.name = 'Non-Color'; i.alpha_mode = 'STRAIGHT'; i.pixels.foreach_set(np.ascontiguousarray(lam[::-1], 'f').reshape(-1)); i.filepath_raw = OUT + '/gente.png'; i.file_format = 'PNG'; i.save()
