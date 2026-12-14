# Exporta la escena de Blender al formato ASE que lee el juego (src/loaders/aseloader.cpp).
#
#   blender -b tools/blender/bombonera_gf.blend -P tools/blender/ase_export.py -- data/media/objects/stadiums/bombonera/bombonera.ase
#
# Coordenadas: las de Blender tal cual (X a lo largo de la cancha, Y a lo ancho, Z arriba), en metros.
# Cada material necesita la propiedad "gf_diffuse" (ruta de la textura desde data/, p. ej. "media/textures/x.png");
# opcionales: "gf_bump" (mapa normal), "gf_specular", "gf_selfillum" (0..1), "gf_shine", "gf_shinestrength".
# Los objetos con la propiedad "gf_skip" (referencias, cámaras) no se exportan. El juego usa un material por
# GEOMOBJECT, así que sale uno por cada par objeto/material; las normales son planas (por cara). Los objetos con
# "gf_ase" van a ese archivo aparte, en la misma carpeta (la manga del túnel, que el juego mueve).

import bpy, os, sys


def _map(kind, subno, path):
    return ('\t\t*%s {\n\t\t\t*MAP_NAME "%s"\n\t\t\t*MAP_CLASS "Bitmap"\n\t\t\t*MAP_SUBNO %d\n\t\t\t*MAP_AMOUNT 1.0000\n'
            '\t\t\t*BITMAP "%s"\n\t\t\t*MAP_TYPE Screen\n\t\t}\n' % (kind, kind, subno, path))


def export(path, objects=None):
    objects = [o for o in (objects or bpy.context.scene.objects) if o.type == 'MESH' and not o.get("gf_skip")]
    materials = []
    for o in objects:
        for i in sorted({p.material_index for p in o.data.polygons}):
            m = o.material_slots[i].material if i < len(o.material_slots) else None
            if m and m not in materials:
                materials.append(m)

    out = ['*3DSMAX_ASCIIEXPORT\t200\n*COMMENT "ManagerCreadores ase_export.py"\n*SCENE {\n\t*SCENE_FILENAME "%s"\n'
           '\t*SCENE_FIRSTFRAME 0\n\t*SCENE_LASTFRAME 100\n\t*SCENE_FRAMESPEED 30\n\t*SCENE_TICKSPERFRAME 160\n}\n'
           % bpy.path.basename(bpy.data.filepath or "escena.blend"),
           '*MATERIAL_LIST {\n\t*MATERIAL_COUNT %d\n' % len(materials)]
    for i, m in enumerate(materials):
        if not m.get("gf_diffuse"):
            raise RuntimeError('el material "%s" no tiene gf_diffuse' % m.name)
        out.append('\t*MATERIAL %d {\n\t\t*MATERIAL_NAME "%s"\n\t\t*MATERIAL_CLASS "Standard"\n'
                   '\t\t*MATERIAL_SHINE %.4f\n\t\t*MATERIAL_SHINESTRENGTH %.4f\n\t\t*MATERIAL_SELFILLUM %.4f\n'
                   % (i, m.name, m.get("gf_shine", 0.1), m.get("gf_shinestrength", 0.05), m.get("gf_selfillum", 0.0)))
        out.append(_map("MAP_DIFFUSE", 1, m["gf_diffuse"]))
        if m.get("gf_specular"):
            out.append(_map("MAP_SHINE", 3, m["gf_specular"]))
        if m.get("gf_bump"):
            out.append(_map("MAP_BUMP", 8, m["gf_bump"]))
        out.append('\t}\n')
    out.append('}\n')

    depsgraph = bpy.context.evaluated_depsgraph_get()
    count = 0
    for o in objects:
        mw = o.matrix_world
        rot = mw.to_3x3().normalized()
        mesh = o.evaluated_get(depsgraph).to_mesh()
        mesh.calc_loop_triangles()
        uv = mesh.uv_layers.active.data if mesh.uv_layers.active else None
        by_mat = {}
        for tri in mesh.loop_triangles:
            by_mat.setdefault(tri.material_index, []).append(tri)
        for mi, tris in sorted(by_mat.items()):
            m = o.material_slots[mi].material if mi < len(o.material_slots) else None
            if m is None:
                continue
            remap, verts = {}, []
            for tri in tris:
                for v in tri.vertices:
                    if v not in remap:
                        remap[v] = len(verts)
                        verts.append(mw @ mesh.vertices[v].co)
            name = "%s_%s" % (o.name, m.name)
            s = ['*GEOMOBJECT {\n\t*NODE_NAME "%s"\n\t*NODE_TM {\n\t\t*NODE_NAME "%s"\n\t\t*INHERIT_POS 0 0 0\n'
                 '\t\t*INHERIT_ROT 0 0 0\n\t\t*INHERIT_SCL 0 0 0\n\t\t*TM_ROW0 1.0000\t0.0000\t0.0000\n'
                 '\t\t*TM_ROW1 0.0000\t1.0000\t0.0000\n\t\t*TM_ROW2 0.0000\t0.0000\t1.0000\n\t\t*TM_ROW3 0.0000\t0.0000\t0.0000\n'
                 '\t\t*TM_POS 0.0000\t0.0000\t0.0000\n\t}\n' % (name, name),
                 '\t*MESH {\n\t\t*TIMEVALUE 0\n\t\t*MESH_NUMVERTEX %d\n\t\t*MESH_NUMFACES %d\n\t\t*MESH_VERTEX_LIST {\n'
                 % (len(verts), len(tris))]
            s += ['\t\t\t*MESH_VERTEX %d\t%.4f\t%.4f\t%.4f\n' % (i, c.x, c.y, c.z) for i, c in enumerate(verts)]
            s.append('\t\t}\n\t\t*MESH_FACE_LIST {\n')
            s += ['\t\t\t*MESH_FACE %d:    A: %d B: %d C: %d AB: 1 BC: 1 CA: 1\t *MESH_SMOOTHING 1 \t*MESH_MTLID 0\n'
                  % (i, remap[t.vertices[0]], remap[t.vertices[1]], remap[t.vertices[2]]) for i, t in enumerate(tris)]
            s.append('\t\t}\n\t\t*MESH_NUMTVERTEX %d\n\t\t*MESH_TVERTLIST {\n' % (3 * len(tris)))
            for i, t in enumerate(tris):
                for k, l in enumerate(t.loops):
                    u, v = (uv[l].uv if uv else (0.0, 0.0))
                    s.append('\t\t\t*MESH_TVERT %d\t%.4f\t%.4f\t0.0000\n' % (3 * i + k, u, v))
            s.append('\t\t}\n\t\t*MESH_NUMTVFACES %d\n\t\t*MESH_TFACELIST {\n' % len(tris))
            s += ['\t\t\t*MESH_TFACE %d\t%d\t%d\t%d\n' % (i, 3 * i, 3 * i + 1, 3 * i + 2) for i in range(len(tris))]
            s.append('\t\t}\n\t\t*MESH_NORMALS {\n')
            for i, t in enumerate(tris):
                n = (rot @ t.normal).normalized()
                nn = '%.4f\t%.4f\t%.4f' % (n.x, n.y, n.z)
                s.append('\t\t\t*MESH_FACENORMAL %d\t%s\n' % (i, nn))
                s += ['\t\t\t\t*MESH_VERTEXNORMAL %d\t%s\n' % (remap[v], nn) for v in t.vertices]
            s.append('\t\t}\n\t}\n\t*PROP_MOTIONBLUR 0\n\t*PROP_CASTSHADOW 1\n\t*PROP_RECVSHADOW 1\n\t*MATERIAL_REF %d\n}\n'
                     % materials.index(m))
            out += s
            count += len(tris)
        o.evaluated_get(depsgraph).to_mesh_clear()

    with open(path, "w", encoding="latin-1", newline="\n") as fh:
        fh.write("".join(out))
    print("ASE: %s · %d materiales · %d triángulos" % (path, len(materials), count))


def export_all(path):
    """Todo a <path>, salvo los objetos con la propiedad "gf_ase" (p. ej. la manga), que van a ese archivo al lado."""
    folder = os.path.dirname(path)
    objects = [o for o in bpy.context.scene.objects if o.type == 'MESH' and not o.get("gf_skip")]
    export(path, [o for o in objects if not o.get("gf_ase")])
    for name in sorted({o["gf_ase"] for o in objects if o.get("gf_ase")}):
        export(os.path.join(folder, name), [o for o in objects if o.get("gf_ase") == name])


if __name__ == "__main__" and "--" in sys.argv and bpy.data.filepath:
    export_all(sys.argv[sys.argv.index("--") + 1])
