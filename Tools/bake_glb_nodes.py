# Bakes every mesh node's own translation into its vertices, so each node sits at the model's origin.
# Why: the game places a model whose layout names parts by node (Data/babylon-<name>.json "assetNames": "node") at the
# identity, but Unreal's glTF import keeps each mesh in its node's local frame - a node with a translation then stands at
# the model's origin. The A320's hinge parts (NoseLegUpper, MainLegUpper_L/R, SideBraceUp/Lo_L/R, NoseDoor_L/R,
# MainBayDoor_L/R) piled up at the nose wheel: the nose gear "in pieces", the main bays open (owner 12-05).
# Only translations (a node with rotation/scale/matrix, or whose vertex data another mesh shares, stops the tool).
#   python Tools/bake_glb_nodes.py <in.glb> <out.glb>
import json, struct, sys

src, dst = sys.argv[1], sys.argv[2]
raw = open(src, 'rb').read()
jl = struct.unpack_from('<I', raw, 12)[0]
js = json.loads(raw[20:20 + jl])
bl = struct.unpack_from('<I', raw, 20 + jl)[0]
bin_ = bytearray(raw[28 + jl:28 + jl + bl])
use = {}
for m in js['meshes']:
    for p in m['primitives']:
        for a in list(p['attributes'].values()) + ([p['indices']] if 'indices' in p else []):
            use[a] = use.get(a, 0) + 1
done = []
for n in js['nodes']:
    if 'mesh' not in n or not any(k in n for k in ('translation', 'rotation', 'scale', 'matrix')):
        continue
    if any(k in n for k in ('rotation', 'scale', 'matrix')) or n.get('children'):
        sys.exit('node %s: rotation/scale/matrix or children - not handled' % n.get('name'))
    t = n.pop('translation')
    for p in js['meshes'][n['mesh']]['primitives']:
        ai = p['attributes']['POSITION']
        if use[ai] > 1:
            sys.exit('node %s: its positions are shared' % n.get('name'))
        a = js['accessors'][ai]; v = js['bufferViews'][a['bufferView']]
        assert a['componentType'] == 5126 and a['type'] == 'VEC3' and not v.get('byteStride', 12) != 12
        off = v.get('byteOffset', 0) + a.get('byteOffset', 0)
        for i in range(a['count']):
            o = off + 12 * i
            x, y, z = struct.unpack_from('<3f', bin_, o)
            struct.pack_into('<3f', bin_, o, x + t[0], y + t[1], z + t[2])
        a['min'] = [a['min'][k] + t[k] for k in range(3)]; a['max'] = [a['max'][k] + t[k] for k in range(3)]
    done.append(n.get('name'))
jb = json.dumps(js, separators=(',', ':')).encode()
jb += b' ' * ((4 - len(jb) % 4) % 4)
out = struct.pack('<III', 0x46546C67, 2, 12 + 8 + len(jb) + 8 + len(bin_)) + struct.pack('<II', len(jb), 0x4E4F534A) + jb \
    + struct.pack('<II', len(bin_), 0x004E4942) + bytes(bin_)
open(dst, 'wb').write(out)
print('BAKED %d nodes: %s' % (len(done), ', '.join(done)))
