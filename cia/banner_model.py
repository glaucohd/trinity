"""The HOME Menu banner: the pixel art handheld in relief, turning around.

  python cia/banner_art.py                                                        (needs pillow)
  blender -b --factory-startup -P cia/banner_model.py -- out.glb [preview.png]
  python main.py out.glb cia/banner.cgfx     (github.com/skyfloogle/pycgfx, commit 6c2e0cd, with gltflib and pillow)

Units are those of the menu's camera, which shows about 40 x 24 around (0, 1). Blender's -Y faces the player.
Everything is made of steps of one pixel of the art, as deep as they are wide.
"""
import math
import sys
from pathlib import Path

import bmesh
import bpy

ROOT = Path(__file__).resolve().parent.parent
args = sys.argv[sys.argv.index("--") + 1:]
for item in list(bpy.data.objects):
    bpy.data.objects.remove(item)
scene = bpy.context.scene
scene.render.fps = 30

art = bpy.data.images.load(str(ROOT / "assets/branding/gba-trinity.png"))
W, H = art.size
flat_art = list(art.pixels)  # rows from the bottom
PIXEL = 22 / W
FRONT, BACK = 11, 10  # from the seam to each face


def color(x, y):  # from the top left corner
    at = ((H - 1 - y) * W + x) * 4
    return flat_art[at:at + 4]


grid = [(x, y) for y in range(H) for x in range(W)]
solid = {p for p in grid if color(*p)[3] > 0.9}
grey = {p for p in solid if max(color(*p)[:3]) - min(color(*p)[:3]) < 14 / 255}
plastic = {(x, y) for x, y in grey if x < 6 or x > W - 7 or (y < 17 and not 34 < x < W - 35)}
shell = solid - plastic
AROUND = ((1, 0), (-1, 0), (0, 1), (0, -1))


def from_edge(shape, most):
    """How many pixels each one is from the outside of the shape, up to `most`."""
    away, ring = {}, shape
    for distance in range(most):
        edge = {(x, y) for x, y in ring if any((x + a, y + b) not in ring for a, b in AROUND)}
        away.update(dict.fromkeys(edge, distance))
        ring = ring - edge
    away.update(dict.fromkeys(ring, most))
    return away


def islands(shape):
    left = set(shape)
    while left:
        island, queue = set(), [left.pop()]
        while queue:
            x, y = queue.pop()
            island.add((x, y))
            for a, b in AROUND:
                if (x + a, y + b) in left:
                    left.remove((x + a, y + b))
                    queue.append((x + a, y + b))
        yield island


bevel, clear = from_edge(shell, 2), from_edge(plastic, 1)

# Heights over each face, in pixels.
front = {p: 2 * bevel[p] - 4 for p in shell} | {p: clear[p] - 6 for p in plastic}
light = {p for p in grey - plastic if min(color(*p)[:3]) > 0.62}
buttons = set()
for island in islands(light):
    xs, ys = [x for x, _ in island], [y for _, y in island]
    if len(island) >= 6 and max(ys) - min(ys) >= 2 and not W * 0.3 < min(xs) < W * 0.7:
        buttons |= island
        rim = from_edge(island, 1)
        front.update({p: 2 + rim[p] for p in island})
lens = {(x, y) for x, y in grey - plastic - buttons if 35 < x < 120 and 11 < y < 81}
glass = {(x, y) for x, y in lens if 44 <= x < 112 and 20 <= y < 65}
front.update(dict.fromkeys(lens, -1))
front.update(dict.fromkeys(glass, -3))
for x, y in shell:
    if 122 < x < 142 and 54 < y < 76 and max(color(x, y)[:3]) < 0.35:
        front[x, y] = -2  # speaker

back = {}  # x as seen from behind: the outline is the same
SCREWS = ((39, 6), (116, 6), (28, 19), (127, 19), (10, 66), (145, 66))
for x, y in solid:
    if (x, y) in plastic:
        back[x, y] = clear[x, y] - 6
        continue
    height = 0
    if 38 <= x <= 117 and 8 <= y <= 42:
        height = 1
    if y >= 43:  # the battery box and its slopes
        reach = 2 + (y - 44) // 4
        height = 3 if 44 <= x <= 111 else 2 if 43 - reach // 2 <= x <= 112 + reach // 2 else 1 if 43 - reach <= x <= 112 + reach else 0
    if 71 <= x <= 84 and 39 <= y <= 48:
        height = 2 if 73 <= x <= 82 and 45 <= y <= 47 else 0
    if any((x - a) ** 2 + (y - b) ** 2 <= 6 for a, b in SCREWS) or (147 <= x <= 150 and 57 <= y <= 61):
        height = -2
    back[x, y] = height + 2 * bevel[x, y] - 4



def soften(shape):
    """Where the corners of the outline go, so that its stairs become slopes. Everything inside stays on the grid."""
    follow = {}
    for x, y in shape:  # walks with the shape on its right
        for (a, b), start, end in (((0, -1), (x, y), (x + 1, y)), ((1, 0), (x + 1, y), (x + 1, y + 1)),
                                   ((0, 1), (x + 1, y + 1), (x, y + 1)), ((-1, 0), (x, y + 1), (x, y))):
            if (x + a, y + b) not in shape:
                follow[start] = end
    moved, left = {}, dict(follow)
    while left:
        first = next(iter(left))
        loop, at = [], first
        while at in left:
            loop.append(at)
            at = left.pop(at)
        size = len(loop)
        weights = {step: math.exp(-(step / SOFT) ** 2 / 2) for step in range(-6, 7)}
        total = sum(weights.values())
        for i, (x, y) in enumerate(loop):
            before, after = loop[i - 1], loop[(i + 1) % size]
            if before[0] == after[0] or before[1] == after[1]:
                continue
            moved[x, y] = tuple(sum(loop[(i + step) % size][axis] * weight for step, weight in weights.items()) / total for axis in (0, 1))
    return moved


SOFT = 1.8
moved = soften(solid)
for x, y in moved:  # the narrow light plastic loses its shape when softened
    if plastic & {(x - 1, y - 1), (x, y - 1), (x - 1, y), (x, y)}:
        moved[x, y] = (x, y)
corners, faces, places = [], [], []


def bend(x, y):
    """A corner of the grid after softening. Those along a straight piece of the outline stay on the line between its ends."""
    if (x, y) in moved:
        return moved[x, y]
    for a, b in ((1, 0), (0, 1)):
        ends = []
        for way in (-1, 1):
            i, j = x, y
            while (i, j) not in moved:
                k, l = (i + a * way, j + b * way)
                # the piece between both points belongs to the outline when only one of its sides is solid
                sides = ((min(i, k), j - 1), (min(i, k), j)) if a else ((i - 1, min(j, l)), (i, min(j, l)))
                if (sides[0] in solid) == (sides[1] in solid):
                    break
                i, j = k, l
            else:
                ends.append((i, j))
        if len(ends) == 2:
            (i, j), (k, l) = ends
            part = (x - i + y - j) / (k - i + l - j)
            return tuple(u + (v - u) * part for u, v in zip(moved[i, j], moved[k, l]))
    return x, y


def quad(points, spots, outside):
    """Points and the direction the quad looks at, in pixels: right, down, toward the back."""
    (ax, ay, az), (bx, by, bz), (cx, cy, cz) = points[:3]
    ux, uy, uz, vx, vy, vz = bx - ax, by - ay, bz - az, cx - bx, cy - by, cz - bz
    normal = (uy * vz - uz * vy, uz * vx - ux * vz, ux * vy - uy * vx)
    if sum(n * o for n, o in zip(normal, outside)) < 0:
        points, spots = points[::-1], spots[::-1]
    faces.append(tuple(range(len(corners), len(corners) + 4)))
    for x, y, z in points:
        x, y = bend(x, y)
        corners.append(((x - W / 2) * PIXEL, (H / 2 - y) * PIXEL, -z * PIXEL))
    places.extend((u / 256, 1 - v / 256) for u, v in spots)


def straight(xa, ya, xb, yb):
    """Whether a line of the grid is still one line after softening. If not, faces that share a part of it would leave a gap."""
    size = abs(xb - xa) + abs(yb - ya)
    (ua, va), (ub, vb) = bend(xa, ya), bend(xb, yb)
    for step in range(1, size):
        part = step / size
        u, v = bend(xa + (xb - xa) * step // size, ya + (yb - ya) * step // size)
        if abs(u - ua - (ub - ua) * part) + abs(v - va - (vb - va) * part) > 1e-6:
            return False
    return True


def whole(x0, y0, x1, y1):
    return straight(x0, y0, x1, y0) and straight(x0, y1, x1, y1) and straight(x0, y0, x0, y1) and straight(x1, y0, x1, y1)


def rectangles(height):
    rest = set(height)
    for x, y in sorted(height, key=lambda p: (p[1], p[0])):
        if (x, y) not in rest:
            continue
        level, right, bottom = height[x, y], x, y
        while (right + 1, y) in rest and height[right + 1, y] == level and whole(x, y, right + 2, y + 1):
            right += 1
        while all((i, bottom + 1) in rest and height[i, bottom + 1] == level for i in range(x, right + 1)) and whole(x, y, right + 1, bottom + 2):
            bottom += 1
        rest -= {(i, j) for i in range(x, right + 1) for j in range(y, bottom + 1)}
        yield x, y, right + 1, bottom + 1, level


def small_wall(p, behind):
    """The spot with the color of a step that belongs to the pixel p."""
    if not behind and p in buttons or p in plastic:
        return 166, 62
    if not behind and p in lens:
        return 170, 62
    return 162, 62


def face(height, place, row, behind):
    """One side of the console. `place` gives the position of a corner: x, y and height."""
    for x0, y0, x1, y1, level in rectangles(height):
        quad([place(x0, y0, level), place(x1, y0, level), place(x1, y1, level), place(x0, y1, level)],
             [(x0, row + y0), (x1, row + y0), (x1, row + y1), (x0, row + y1)], (0, 0, 1 if behind else -1))
    for a, b in AROUND:  # steps between neighbors, joined while they are alike
        lines = {}
        for (x, y), high in height.items():
            low = height.get((x + a, y + b))
            if low is not None and low < high:
                key = (x, low, high, small_wall((x, y), behind)) if a else (y, low, high, small_wall((x, y), behind))
                lines.setdefault(key, []).append(y if a else x)
        for (fixed, low, high, spot), run in lines.items():
            run.sort()
            while run:
                size = 1
                side = fixed + (1 if a + b > 0 else 0)
                while size < len(run) and run[size] == run[0] + size and (straight(side, run[0], side, run[size] + 1) if a else straight(run[0], side, run[size] + 1, side)):
                    size += 1
                start, end, run = run[0], run[0] + size, run[size:]
                spots = [(side, start), (side, end)] if a else [(start, side), (end, side)]
                (xa, ya), (xb, yb) = spots
                quad([place(xa, ya, low), place(xb, yb, low), place(xb, yb, high), place(xa, ya, high)], [spot] * 4, (-a if behind else a, b, 0))


face(front, lambda x, y, h: (x, y, -FRONT - h), 0, False)
face(back, lambda x, y, h: (W - x, y, BACK + h), 90, True)

STRIPS = {(0, -1): (0, 180), (0, 1): (0, 204), (-1, 0): (160, 0), (1, 0): (160, 24)}
for (a, b), (left, top) in STRIPS.items():  # the outside, between both faces
    lines = {}
    for x, y in solid:
        if (x + a, y + b) not in solid:
            near, far = -FRONT - front[x, y], BACK + back[W - 1 - x, y]
            lines.setdefault((x if a else y, near, far), []).append(y if a else x)
    for (fixed, near, far), run in lines.items():
        run.sort()
        while run:
            size = 1
            while size < len(run) and run[size] == run[0] + size:
                size += 1
            start, end, run = run[0], run[0] + size, run[size:]
            side = fixed + (1 if a + b > 0 else 0)
            ends = [(side, start), (side, end)] if a else [(start, side), (end, side)]
            (xa, ya), (xb, yb) = ends
            quad([(xa, ya, near), (xb, yb, near), (xb, yb, far), (xa, ya, far)],
                 [(left + start, top + near + FRONT), (left + end, top + near + FRONT), (left + end, top + far + FRONT), (left + start, top + far + FRONT)], (a, b, 0))

texture = bpy.data.images.load(str(ROOT / "cia/banner_art.png"))
texture.pack()
paint = bpy.data.materials.new("Handheld")
paint.use_nodes = True
paint.use_backface_culling = True  # otherwise pycgfx stores every face twice
nodes = paint.node_tree.nodes
picture = nodes.new("ShaderNodeTexImage")
picture.image, picture.interpolation = texture, "Closest"
paint.node_tree.links.new(picture.outputs["Color"], nodes["Principled BSDF"].inputs["Base Color"])
nodes["Principled BSDF"].inputs["Roughness"].default_value = 0.8

mesh = bpy.data.meshes.new("Handheld")
mesh.from_pydata(corners, [], faces)
layer = mesh.uv_layers.new(name="UVMap")
for loop in mesh.loops:
    layer.data[loop.index].uv = places[loop.vertex_index]
mesh.materials.append(paint)
joined = bmesh.new()  # corners that touch become one: the exporter then stores those that look alike once
joined.from_mesh(mesh)
bmesh.ops.remove_doubles(joined, verts=joined.verts, dist=PIXEL / 100)
joined.to_mesh(mesh)
joined.free()
handheld = bpy.data.objects.new("Handheld", mesh)
frame = bpy.data.objects.new("Frame", None)
spin = bpy.data.objects.new("Spin", None)
for item in (handheld, frame, spin):
    scene.collection.objects.link(item)
handheld.parent, spin.parent = spin, frame

# The mesh is built lying down and `frame` stands it up: turning around is then a turn over the last axis of the
# console's angles, the only one that can go all the way without the other two jumping.
LENGTH = 360


def turn_at(part):
    """Degrees at a part of the loop, from 0 to 1: one turn that never stops, slow in front and quicker behind."""
    return 360 * part - 0.8 * 360 / math.tau * math.sin(math.tau * part)


for number in range(LENGTH + 1):  # a key on every frame: between keys the menu goes in a straight line
    phase = math.tau * number / LENGTH
    frame.rotation_euler = (math.radians(90 + 4 * math.sin(phase * 2)), 0, 0)
    frame.location = (0, 0, 1 + 0.25 * math.sin(phase * 2))
    spin.rotation_euler = (0, math.radians(turn_at(number / LENGTH)), 0)
    frame.keyframe_insert("rotation_euler", frame=number)
    frame.keyframe_insert("location", frame=number)
    spin.keyframe_insert("rotation_euler", frame=number)
for item in (frame, spin):
    for layer in item.animation_data.action.layers:  # pycgfx has no curves for rotations
        for strip in layer.strips:
            for bag in strip.channelbags:
                for line in bag.fcurves:
                    for key in line.keyframe_points:
                        key.interpolation = "LINEAR"
scene.frame_start, scene.frame_end = 0, LENGTH

bpy.ops.export_scene.gltf(filepath=args[0], export_format="GLB", export_yup=True, export_apply=True, export_animations=True,
                          export_force_sampling=False, export_animation_mode="ACTIVE_ACTIONS", export_cameras=False, export_lights=False, export_normals=True)
print("triangles", len(faces) * 2)

if len(args) > 1:
    camera = bpy.data.objects.new("Camera", bpy.data.cameras.new("Camera"))
    camera.location, camera.rotation_euler = (0, -44.786, 1), (math.pi / 2, 0, 0)
    camera.data.sensor_fit, camera.data.angle = "VERTICAL", 0.523599
    scene.collection.objects.link(camera)
    scene.camera = camera
    sun = bpy.data.objects.new("Sun", bpy.data.lights.new("Sun", "SUN"))
    sun.data.energy, sun.rotation_euler = 2.2, (math.radians(50), 0, math.radians(20))
    scene.collection.objects.link(sun)
    scene.world = bpy.data.worlds.new("World")
    scene.world.use_nodes = True
    scene.world.node_tree.nodes["Background"].inputs[0].default_value = (0.5, 0.5, 0.6, 1)
    scene.view_settings.view_transform = "Standard"
    scene.render.resolution_x, scene.render.resolution_y = 800, 480
    for number in (0, 60, 120, 180, 240, 300):
        scene.frame_set(number)
        scene.render.filepath = args[1].replace(".png", f"-{number}.png")
        bpy.ops.render.render(write_still=True)
