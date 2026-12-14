# Render de control en Blender: blender -b --python render.py -- salida.png vista obj1 [obj2 ...]
# vistas: frente, perfil, tres4, cara, mano, arriba. Varios .obj se ponen en fila (para comparar poses).
import bpy, sys, math, mathutils

argv = sys.argv[sys.argv.index("--") + 1:]
out, view, objs = argv[0], argv[1], argv[2:]

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = "BLENDER_EEVEE" if "BLENDER_EEVEE" in [e.identifier for e in bpy.types.RenderSettings.bl_rna.properties["engine"].enum_items] else "BLENDER_EEVEE_NEXT"
scene.render.resolution_x, scene.render.resolution_y = (1600 if len(objs) > 1 else 900), 900
scene.render.film_transparent = False
world = bpy.data.worlds.new("w"); scene.world = world
world.use_nodes = True
world.node_tree.nodes["Background"].inputs[0].default_value = (0.62, 0.68, 0.74, 1)
world.node_tree.nodes["Background"].inputs[1].default_value = 0.8

# "grilla:N:dx,dy,dz" = cabezas en filas de N, cámara ortográfica desde esa dirección
grid = view.startswith("grilla:")
spacing = 1.2
cols = int(view.split(":")[1]) if grid else len(objs)
rows = (len(objs) + cols - 1) // cols
for i, f in enumerate(objs):
    before = set(bpy.data.objects)
    bpy.ops.wm.obj_import(filepath=f, forward_axis="Y", up_axis="Z")
    for o in set(bpy.data.objects) - before:
        if grid:
            o.location.x += (i % cols - (cols - 1) / 2) * 0.42
            o.location.z -= (i // cols - (rows - 1) / 2) * 0.42
            o.location.y -= (i // cols) * 0.8  # cada fila más adelante: su cabeza tapa el cuerpo de la de arriba
        else:
            o.location.x += (i - (len(objs) - 1) / 2) * spacing
        for p in o.data.polygons: p.use_smooth = True
if grid:
    scene.render.resolution_x, scene.render.resolution_y = 300 * cols, 300 * rows

for m in bpy.data.materials:  # texturas sin filtro raro; colores planos mate
    if m.node_tree:
        b = m.node_tree.nodes.get("Principled BSDF")
        if b: b.inputs["Roughness"].default_value = 0.75

sun = bpy.data.objects.new("sun", bpy.data.lights.new("sun", "SUN")); scene.collection.objects.link(sun)
sun.data.energy = 3.5; sun.rotation_euler = (math.radians(50), math.radians(10), math.radians(-30))
fill = bpy.data.objects.new("fill", bpy.data.lights.new("fill", "SUN")); scene.collection.objects.link(fill)
fill.data.energy = 1.2; fill.rotation_euler = (math.radians(60), 0, math.radians(150))

cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam")); scene.collection.objects.link(cam); scene.camera = cam
w = len(objs) * spacing
views = {  # (objetivo, dirección desde el objetivo, distancia, lente)
    "frente": ((0, 0, 0.95), (0, -1, 0.1), 3.2 + w, 50),
    "perfil": ((0, 0, 0.95), (1, 0, 0.1), 3.2 + w, 50),
    "tres4": ((0, 0, 0.95), (0.7, -1, 0.25), 3.4 + w, 50),
    "espalda": ((0, 0, 0.95), (0, 1, 0.1), 3.2 + w, 50),
    "cara": ((0, -0.15, 1.68), (0.35, -1, 0.05), 0.9 + w * 0.5, 50),
    "caraperfil": ((0, -0.15, 1.68), (1, -0.1, 0.05), 0.9 + w * 0.5, 50),
    "mano": ((-0.4, -0.35, 1.02), (0.9, -0.8, 0.2), 0.7 + w * 0.5, 50),
    "arriba": ((0, 0, 0.6), (0.4, -1, 1.4), 4.5 + w, 50),
}
if grid:
    d = mathutils.Vector(tuple(map(float, view.split(":")[2].split(",")))).normalized()
    cam.data.type = "ORTHO"
    cam.data.ortho_scale = 0.42 * max(cols, rows) * 1.02
    target, dist, lens = (0, -0.1 - (rows - 1) * 0.4, 1.72), 6.0, 50
elif view.startswith("custom:"):  # custom:x,y,z:dx,dy,dz:dist
    _, t, dd, ds = view.split(":")
    target, d, dist, lens = tuple(map(float, t.split(","))), tuple(map(float, dd.split(","))), float(ds), 50
else:
    target, d, dist, lens = views[view]
d = mathutils.Vector(d).normalized()
cam.location = mathutils.Vector(target) + d * dist
cam.rotation_euler = (-d).to_track_quat("-Z", "Y").to_euler()
cam.data.lens = lens
scene.render.filepath = out
bpy.ops.render.render(write_still=True)
