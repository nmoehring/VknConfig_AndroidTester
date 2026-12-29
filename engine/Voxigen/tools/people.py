"""Makes the people: takes MakeHuman's body, which is in the public domain (CC0), and turns it into
small voxels, cut at the joints. Writes include/VoxPeople.hpp.

    git clone --depth 1 https://github.com/makehumancommunity/makehuman
    python3 people.py makehuman/makehuman/data ../include/VoxPeople.hpp

What is done to a body, in order:
  1. Its sliders are set (age, weight, muscle, and so on), by adding their targets.
  2. It stands up straight with its arms down, and its head, hands and feet get larger.
  3. It is filled with voxels. Every voxel goes to the part whose bones move the skin nearest to it.
  4. It is dressed by rules, in the colours that everything here is made of.
"""
import json, sys
import numpy as np
from scipy.spatial import cKDTree
from scipy import ndimage

DATA = sys.argv[1]
FINE = 3            # Voxels to one of the world's
TALL = 26.6         # Of the world's voxels, for a person of average height
PARTS = ['Pelvis', 'Chest', 'Head', 'LeftThigh', 'LeftShin', 'LeftFoot', 'LeftToes', 'RightThigh', 'RightShin', 'RightFoot', 'RightToes', 'LeftArm', 'LeftHand', 'RightArm', 'RightHand']
P = {n: i for i, n in enumerate(PARTS)}
M = {n: i for i, n in enumerate('air amber butter berry rose teal mint cream icing red plate ink matcha chocolate stone paper crystal1 crystal2 crystal3 crystal4 crystal5 crystal6 crystal7 skin hair denim steel wood glass umber bronze leather canvas timber plank shingle brick brass iron white'.split())}

# --- the body
V, groups, g = [], {}, None
for l in open(DATA + '/3dobjs/base.obj'):
    if l.startswith('v '): V.append([float(x) for x in l.split()[1:4]])
    elif l.startswith('g '): g = l.split()[1]
    elif l.startswith('f '): groups.setdefault(g, []).append([int(x.split('/')[0]) - 1 for x in l.split()[1:]])
V = np.array(V)
FACES = groups['body']
TRI = np.array([[f[0], f[i], f[i + 1]] for f in FACES for i in range(1, len(f) - 1)])
SKIN = np.unique(TRI)
bones = json.load(open(DATA + '/rigs/default.mhskel'))['bones']
weights = json.load(open(DATA + '/rigs/default_weights.mhw'))['weights']

def part_of(bone):
    side = 'Left' if bone.endswith('.L') else 'Right'
    for start, part in (('upperleg', 'Thigh'), ('lowerleg', 'Shin'), ('foot', 'Foot'), ('toe', 'Toes'), ('upperarm', 'Arm'), ('lowerarm', 'Hand'), ('wrist', 'Hand'), ('finger', 'Hand'), ('metacarpal', 'Hand')):
        if bone.startswith(start): return side + part
    if bone.startswith(('root', 'pelvis', 'spine05', 'special')) and not bone.startswith(('special01', 'special03', 'special04', 'special05', 'special06')): return 'Pelvis'
    if bone.startswith(('spine', 'clavicle', 'shoulder', 'breast', 'neck01')): return 'Chest'
    return 'Head'
W = np.zeros((len(V), len(PARTS)))
for bone, list_ in weights.items():
    for v, w in list_: W[v, P[part_of(bone)]] += w
W /= np.maximum(W.sum(1, keepdims=True), 1e-9)

def target(name):
    out = np.zeros_like(V)
    for l in open(f'{DATA}/targets/{name}.target'):
        if l.strip() and l[0] != '#':
            i, x, y, z = l.split()
            out[int(i)] = float(x), float(y), float(z)
    return out
def body(sex, age, muscle, weight, look):
    v = V + target(f'macrodetails/universal-{sex}-{age}-{muscle}muscle-{weight}weight') + target(f'macrodetails/{look}-{sex}-{age}')
    joint = lambda n: v[np.unique(np.concatenate([np.array(f) for f in groups['joint-' + n]]))].mean(0)
    J = {n: joint(n) for n in ('l-shoulder', 'l-elbow', 'l-hand', 'l-upper-leg', 'l-knee', 'l-ankle', 'r-shoulder', 'r-elbow', 'r-hand', 'r-upper-leg', 'r-knee', 'r-ankle', 'l-foot-1', 'r-foot-1', 'spine-3', 'neck', 'l-eye', 'r-eye', 'mouth')
         if 'joint-' + n in groups}
    return v, J

def between(a, b): # The turn that takes one direction to another
    a, b = a / np.linalg.norm(a), b / np.linalg.norm(b)
    c, k = a @ b, np.cross(a, b)
    K = np.array([[0, -k[2], k[1]], [k[2], 0, -k[0]], [-k[1], k[0], 0]])
    return np.eye(3) + K + K @ K / (1 + c)

def pose(v, J, big):
    """Every part turned and made larger about its joint, and joined to the one before it"""
    down = np.array([0, -1, 0.0])
    up = {'Pelvis': None}
    A = {'Pelvis': (np.eye(3), np.zeros(3))} # x -> R x + t
    out = {}
    def put(part, above, at, R, k=1.0):
        Ra, ta = A[above]
        there = Ra @ at + ta
        A[part] = (R * k, there - R * k @ at)
        out[part] = there
    put('Chest', 'Pelvis', J['spine-3'], np.eye(3))
    put('Head', 'Chest', J['neck'], np.eye(3), big[0])
    for s, S in (('l', 'Left'), ('r', 'Right')):
        put(S + 'Thigh', 'Pelvis', J[s + '-upper-leg'], between(J[s + '-knee'] - J[s + '-upper-leg'], down))
        put(S + 'Shin', S + 'Thigh', J[s + '-knee'], between(J[s + '-ankle'] - J[s + '-knee'], down))
        # Feet point ahead
        toe = J[s + '-foot-1'] - J[s + '-ankle']; toe[1] = 0
        R = between(toe, np.array([0, 0, 1.0]))
        put(S + 'Foot', S + 'Shin', J[s + '-ankle'], R, big[2])
        put(S + 'Toes', S + 'Foot', J[s + '-foot-1'], R, big[2])
        out_ = np.array([0.10 if s == 'l' else -0.10, -1, 0.0])
        put(S + 'Arm', 'Chest', J[s + '-shoulder'], between(J[s + '-elbow'] - J[s + '-shoulder'], out_))
        put(S + 'Hand', S + 'Arm', J[s + '-elbow'], between(J[s + '-hand'] - J[s + '-elbow'], down), big[1])
    x = np.zeros_like(v)
    for part, i in P.items():
        R, t = A[part]
        x += W[:, i:i + 1] * (v @ R.T + t)
    for n in ('l-eye', 'r-eye', 'mouth'):
        if n in J: out[n] = A['Head'][0] @ J[n] + A['Head'][1]
    return x, out

def solid(x):
    """The voxels inside the skin, by counting how often a line crosses it, along two axes"""
    lo = np.floor(x[SKIN].min(0)).astype(int) - 12
    size = np.ceil(x[SKIN].max(0)).astype(int) + 12 - lo
    votes = np.zeros(size, int)
    t = x[TRI] - lo
    for axis in range(3):
        u, w = [a for a in range(3) if a != axis]
        flip = np.zeros(size, np.int8)
        for a, b, c in t:
            u0, u1 = int(np.floor(min(a[u], b[u], c[u]) - 0.5)), int(np.ceil(max(a[u], b[u], c[u])))
            w0, w1 = int(np.floor(min(a[w], b[w], c[w]) - 0.5)), int(np.ceil(max(a[w], b[w], c[w])))
            d = (b[u] - a[u]) * (c[w] - a[w]) - (c[u] - a[u]) * (b[w] - a[w])
            if abs(d) < 1e-9: continue
            for i in range(u0, u1 + 1):
                for j in range(w0, w1 + 1):
                    pu, pw = i + 0.5 + 1e-5, j + 0.5 + 2e-5
                    s = ((b[u] - a[u]) * (pw - a[w]) - (pu - a[u]) * (b[w] - a[w])) / d
                    r = ((pu - a[u]) * (c[w] - a[w]) - (c[u] - a[u]) * (pw - a[w])) / d
                    if s >= 0 and r >= 0 and s + r <= 1:
                        h = a[axis] + r * (b[axis] - a[axis]) + s * (c[axis] - a[axis])
                        at = [0, 0, 0]; at[u], at[w], at[axis] = i, j, slice(max(0, int(np.ceil(h - 0.5))), None)
                        flip[tuple(at)] ^= 1
        votes += flip
    return votes >= 2, lo

# --- the clothes. All of these look at a voxel's place in the body: up from the soles, next to the joints.
def dress(name, full, part, J, S):
    """full: which voxels are filled. part: whose they are. Gives the material of each, and may add some."""
    X, Y, Z = np.meshgrid(*[np.arange(n) for n in full.shape], indexing='ij')
    mat = np.where(full, M['skin'], 0)
    is_ = lambda *n: np.isin(part, [P[k] for k in n]) & full
    legs = is_('LeftThigh', 'LeftShin', 'RightThigh', 'RightShin', 'Pelvis')
    j = lambda n: J[n]
    hem = j('LeftShin')[1]; waist = j('Chest')[1]; neck = j('Head')[1]; ankle = j('LeftFoot')[1]; elbow = j('LeftHand')[1]; shoulder = j('LeftArm')[1]
    mid = (j('l-eye')[2] + j('r-eye')[2]) / 2
    head = is_('Head'); hx = X[head]; hy = Y[head]; hz = Z[head]
    top = hy.max(); front = hx.max(); eye = int(round((j('l-eye')[1] + j('r-eye')[1]) / 2)); chin = int(round(neck + (eye - neck) * 0.12))
    skull = head & (Y > eye - 2)
    cx = (X[skull].min() + X[skull].max()) / 2; cz = (Z[skull].min() + Z[skull].max()) / 2
    rx = (X[skull].max() - X[skull].min() + 1) / 2; rz = (Z[skull].max() - Z[skull].min() + 1) / 2
    edge = full & ~ndimage.binary_erosion(full)
    def add(where, material, who): # Voxels that aren't body: a brim, a belt, a holster
        new = where & ~full
        mat[new] = M[material]; part[new] = P[who]
    def wrap(where, material, thick=1): # One more layer around a piece of the body, of the same part
        for _ in range(thick):
            grown = ndimage.binary_dilation(where) & (mat == 0)
            near = ndimage.distance_transform_edt(~where, return_distances=False, return_indices=True)
            part[grown] = part[tuple(n[grown] for n in near)]
            mat[grown] = M[material]
            where = where | grown
    # Hair and a face, for everyone
    skin = {'manager': 'skin', 'trucker': 'bronze', 'student': 'umber', 'cowboy': 'bronze'}[name]
    mat[full] = M[skin]
    hair = {'manager': 'stone', 'trucker': 'hair', 'student': 'ink', 'cowboy': 'chocolate'}[name]
    r = ((X - cx) / rx) ** 2 + ((Z - cz) / rz) ** 2
    scalp = head & ((Y > eye + (top - eye) * 0.52) | ((X < cx - rx * 0.05) & (Y > eye - (3 if name != 'student' else 9))))
    mat[scalp] = M[hair]
    if name == 'student': # A short bob
        wrap(scalp & (Y > eye - 8), 'ink')
    for e in ('l-eye', 'r-eye'):
        ez = int(round(j(e)[2])); ex = X[head & (Y == eye) & (Z == ez)].max()
        out = 1 if ez > cz else -1
        for dz in (0, out):
            for dy in range(-1, 3):
                col = head & (Y == eye + dy) & (Z == ez + dz)
                if col.any(): mat[X[col].max(), eye + dy, ez + dz] = M['white'] if dy == 2 and dz == 0 else M['ink']
            col = head & (Y == eye + 4) & (Z == ez + dz) # A brow
            if col.any(): mat[X[col].max(), eye + 3, ez + dz] = M[hair]
    jaw = Y[head & (X > cx + rx * 0.55)].min(); mouth = int(round(eye - (eye - jaw) * 0.62))
    for z in range(int(cz) - 1, int(cz) + 3):
        col = head & (Y == mouth) & (Z == z)
        if col.any(): mat[X[col].max(), mouth, z] = M['berry'] if name != 'manager' else M[hair]
    if name in ('manager', 'cowboy'): # A proud moustache
        for z in range(int(cz) - 3, int(cz) + 5):
            for dy in (1, 2):
                col = (mat != 0) & (part == P['Head']) & (Y == mouth + dy) & (Z == z)
                if col.any() and not (dy == 2 and abs(z - cz - 0.5) > 2.6):
                    x = X[col].max(); mat[x, mouth + dy, z] = M[hair]; add((X == x + 1) & (Y == mouth + dy) & (Z == z), hair, 'Head'); mat[min(x + 1, mat.shape[0] - 1), mouth + dy, z] = M[hair]; part[min(x + 1, mat.shape[0] - 1), mouth + dy, z] = P['Head']

    shirt = is_('Chest', 'Pelvis') & (Y < neck - 1)
    sleeve = is_('LeftArm', 'RightArm')
    fore = is_('LeftHand', 'RightHand')
    shoe = is_('LeftFoot', 'RightFoot', 'LeftToes', 'RightToes')
    side = np.abs(Z - cz)
    chestfront = X > cx + 1
    def belt(material, buckle):
        b = is_('Pelvis', 'Chest') & (Y >= waist - 4) & (Y < waist - 1)
        part[b] = P['Pelvis']
        wrap(b & edge, material); mat[b & edge] = M[material]
        for y in range(waist - 4, waist - 1):
            for z in range(int(cz) - 1, int(cz) + 3):
                col = (mat != 0) & (Y == y) & (Z == z) & (part == P['Pelvis'])
                if col.any(): mat[X[col].max(), y, z] = M[buckle]
    def ring(y0, y1, r0, r1, material, squash=1.0): # Around the head
        q = np.sqrt((X - cx) ** 2 / (rx * squash) ** 2 + (Z - cz) ** 2 / rz ** 2)
        add((Y >= y0) & (Y < y1) & (q >= r0) & (q < r1), material, 'Head')

    if name == 'manager': # White shirt, red tie, an apron, and a paper hat
        mat[shirt | (sleeve & (Y > elbow + (shoulder - elbow) * 0.35))] = M['white']
        mat[legs & (Y < waist - 3)] = M['ink']
        belt('ink', 'brass')
        apron = is_('Pelvis', 'LeftThigh', 'RightThigh') & chestfront & (Y < waist - 3) & (Y > hem + 6) & (side < rz * 1.6)
        mat[apron & edge] = M['cream']; mat[apron & edge & ((Y - hem) % 9 == 0)] = M['red']
        tie = shirt & chestfront & edge & (Y > waist) & (side < 1.6 + (Y < waist + 9) * 0.8)
        mat[tie] = M['red']
        mat[shirt & edge & (Y >= neck - 4)] = M['white']
        for s in (-1, 1): mat[sleeve & edge & (Y == int(elbow + (shoulder - elbow) * 0.35) + 2)] = M['red']
        ring(top - 1, top + 6, 0.0, 1.02, 'white'); ring(top + 1, top + 3, 0.95, 1.10, 'red')
    if name == 'trucker': # A hauler's suit, with stripes that say fast
        suit = shirt | sleeve | legs | (fore & (Y > j('LeftHand')[1] - (elbow - Y[fore].min()) * 0.55))
        mat[suit] = M['crystal3']
        mat[suit & edge & is_('Chest') & (np.abs(Y - (neck - 14)) < 1.5)] = M['cream']; mat[suit & edge & is_('Chest') & (Y == neck - 17)] = M['teal']
        stripe = is_('LeftThigh', 'LeftShin', 'RightThigh', 'RightShin', 'LeftArm', 'RightArm', 'LeftHand', 'RightHand') & edge & suit
        outer = np.zeros_like(full)
        for p in ('LeftThigh', 'LeftShin', 'RightThigh', 'RightShin', 'LeftArm', 'RightArm'):
            k = part == P[p]; c = X[k & full].mean(); far = side[k & full].max(); outer |= k & (np.abs(X - c) < 1.6) & (side > far - 3.5)
        mat[stripe & outer] = M['cream']
        belt('chocolate', 'steel')
        badge = shirt & chestfront & edge & (np.abs(Y - (neck - 8)) < 2) & (np.abs(Z - cz + 5) < 2); mat[badge] = M['butter']
        ring(top - 3, top + 2, 0.0, 1.09, 'teal'); mat[head & (Y >= top - 3)] = M['teal']; ring(top + 2, top + 3, 0.0, 0.8, 'teal')
        q = ((X - cx - rx * 0.9) / (rx * 0.95)) ** 2 + ((Z - cz) / rz) ** 2
        add((Y >= top - 3) & (Y < top - 2) & (X > cx) & (q < 1.3), 'teal', 'Head')
        ring(top - 2, top, 1.0, 1.17, 'cream')
        mat[head & (Y < mouth + 3) & edge & (X > cx + rx * 0.0) & (Y != mouth) & (mat == M[skin])] = M['hair'] # A short beard
    if name == 'student': # A tunic with a collar from tomorrow, and an antenna
        mat[shirt | sleeve] = M['mint']
        mat[legs & (Y < waist - 3)] = M['white']
        wrap(is_('Pelvis', 'LeftThigh', 'RightThigh') & edge & (Y < waist - 2) & (Y > hem + (waist - hem) * 0.45), 'mint')
        dart = shirt & chestfront & edge & (np.abs((neck - 3 - Y) * 0.55 - side) < 1.0) & (Y > neck - 22); mat[dart] = M['berry']
        mat[shirt & chestfront & edge & (side < 1.1) & (Y < neck - 18)] = M['berry']
        belt('berry', 'butter')
        mat[sleeve & edge & (Y < elbow + 5)] = M['white']
        q = np.sqrt((X - cx + 1) ** 2 + (Z - cz) ** 2)
        add((Y >= neck - 4) & (Y < neck - 1) & (q > rz * 0.8) & (q < rz * 1.45), 'white', 'Chest')
        ring(int(eye + (top - eye) * 0.78), int(eye + (top - eye) * 0.78) + 2, 0.95, 1.22, 'butter')
        zz = int(cz + rz * 1.2)
        add((np.abs(X - int(cx)) < 1) & (Z == zz) & (Y > eye) & (Y < top + 6), 'steel', 'Head')
        add((X - int(cx)) ** 2 + (Z - zz) ** 2 + (Y - top - 7) ** 2 < 4.5, 'red', 'Head')
    if name == 'cowboy': # A hat, a waistcoat, a bandana, and something at his hip that hums
        mat[shirt | sleeve | (fore & (Y > elbow - (elbow - Y[fore].min()) * 0.55))] = M['canvas']
        mat[legs & (Y < waist - 3)] = M['denim']
        vest = shirt & edge & ((~chestfront) | (side > 2.6)) & (Y > waist - 5) & is_('Chest')
        wrap(vest, 'leather'); mat[vest] = M['leather']
        belt('chocolate', 'brass')
        q = np.sqrt((X - cx + 1) ** 2 + (Z - cz) ** 2)
        band = full & (Y >= neck - 3) & (Y < neck + 2) & edge & is_('Chest', 'Head'); mat[band] = M['berry']; wrap(band, 'berry')
        add((X > cx) & (np.abs(Z - cz) < np.maximum(0, (Y - neck + 9) * 0.55)) & (Y < neck - 1) & (Y > neck - 9) & ndimage.binary_dilation(full), 'berry', 'Chest')
        # The hat: a brim that curls up at the sides, and a creased crown, hollow
        w = np.abs(Z - cz) / rz; q = np.sqrt(((X - cx) / (rx * 1.75)) ** 2 + ((Z - cz) / (rz * 2.05)) ** 2); base = int(eye + (top - eye) * 0.86)
        lift = np.round(np.maximum(0, w - 1.1) ** 2 * 4.5)
        add((Y == base + lift) & (q < 1), 'rose', 'Head')
        q = np.sqrt(((X - cx) / (rx * 1.12)) ** 2 + ((Z - cz) / (rz * 1.12)) ** 2)
        crown = top + 8 - np.round(np.maximum(0, 1 - np.abs(Z - cz) / 2.4) * 3) - np.round(np.maximum(0, q - 0.6) * 5)
        add((Y > base) & (Y <= crown) & (q < 1.02) & ((q > 0.86) | (Y > crown - 2)), 'rose', 'Head')
        hatband = (mat == M['rose']) & (Y > base) & (Y <= base + 2) & (q > 0.8) & (q < 1.02); mat[hatband] = M['cream']
        zr = Z[is_('RightThigh')].max(); hip = j('RightThigh')
        hol = (np.abs(X - hip[0]) < 3) & (Z > zr - 1) & (Z <= zr + 2) & (Y < waist - 4) & (Y > waist - 16); add(hol, 'leather', 'RightThigh')
        add((np.abs(X - hip[0] - 1) < 1.6) & (Z == zr + 1) & (Y >= waist - 4) & (Y < waist - 1), 'steel', 'RightThigh')
        add((np.abs(X - hip[0] - 1) < 2.6) & (np.abs(Z - zr - 1) < 1.6) & (Y == waist - 5), 'mint', 'RightThigh')
    boot = {'manager': ('ink', 0.0), 'trucker': ('steel', 0.45), 'student': ('white', 0.55), 'cowboy': ('leather', 0.62)}[name]
    mat[shoe] = M[boot[0]]
    if boot[1]:
        shaft = is_('LeftShin', 'RightShin') & (Y < ankle + (hem - ankle) * boot[1]); mat[shaft] = M[boot[0]]; wrap(shaft & edge, boot[0])
        rim = (mat == M[boot[0]]) & np.isin(part, [P['LeftShin'], P['RightShin']]) & (Y >= int(ankle + (hem - ankle) * boot[1]) - 1); mat[rim] = M[{'trucker': 'red', 'student': 'berry', 'cowboy': 'butter'}[name]]
    sole = (mat != 0) & np.isin(part, [P['LeftFoot'], P['RightFoot'], P['LeftToes'], P['RightToes']]) & (Y == Y[shoe].min())
    mat[sole] = M['ink' if name != 'student' else 'berry']
    # Inside, where nobody sees, everyone weighs what a body weighs
    inner = ndimage.binary_erosion(mat != 0, iterations=2)
    mat[inner] = M['skin']
    return mat, part

PEOPLE = { # sex, age, muscle, weight, look; how much larger the head, hands and feet; how tall
    'manager': (('male', 'old', 'average', 'max', 'caucasian'), (1.42, 1.32, 1.25), 0.97),
    'trucker': (('male', 'young', 'max', 'average', 'asian'), (1.36, 1.35, 1.27), 1.03),
    'student': (('female', 'young', 'average', 'average', 'african'), (1.46, 1.28, 1.25), 0.96),
    'cowboy': (('male', 'young', 'average', 'min', 'caucasian'), (1.38, 1.35, 1.27), 1.02),
}
def make(name):
    kind, big, tall = PEOPLE[name]
    v, J = body(*kind)
    x, J = pose(v, J, big)
    turn = lambda a: np.stack([a[..., 2], a[..., 1], -a[..., 0]], -1) # They face along x
    x = turn(x); J = {k: turn(a) for k, a in J.items()}
    k = TALL * FINE * tall / (x[SKIN, 1].max() - x[SKIN, 1].min())
    x *= k; J = {n: a * k for n, a in J.items()}
    J['Pelvis'] = (J['LeftThigh'] + J['RightThigh']) / 2
    full, lo = solid(x)
    lab, n = ndimage.label(full)
    if n > 1: full = lab == np.argmax(np.bincount(lab.ravel())[1:]) + 1
    at = np.argwhere(np.ones_like(full)) + 0.5 + lo
    part = np.argmax(W[SKIN], 1)[cKDTree(x[SKIN]).query(at)[1]].reshape(full.shape)
    J = {n: a - lo for n, a in J.items()}
    mat, part = dress(name, full.copy(), part.copy(), {n: (int(round(a[0])), int(round(a[1])), int(round(a[2]))) for n, a in J.items()}, k)
    return mat, part, J

if __name__ == '__main__':
    out = ['// Made by tools/people.py from MakeHuman\'s body, which is in the public domain (CC0).',
           '// Each part: its size, the place of its corner, and of its joint with the part before it, both in small voxels from',
           '// the middle between the soles, and then its voxels as runs: how many, and of what. x is the fastest, then y.',
           '#pragma once', '', '#include <cstdint>', '', 'namespace voxigen', '{', f'    constexpr int PEOPLE_FINE = {FINE};', '    struct PersonPart', '    {', '        int size[3], corner[3];', '        double joint[3];', '        const uint8_t *runs;', '    };']
    table = []
    for who in PEOPLE:
        mat, part, J = make(who)
        np.savez(f'/tmp/{who}.npz', mat=mat, part=part, **{f'J_{k}': v for k, v in J.items()})
        ys = np.argwhere(mat > 0)[:, 1].min()
        zero = np.array([J['Pelvis'][0], ys, J['Pelvis'][2]])
        zero = np.round(zero * 1)
        rows, total = [], 0
        for i, name in enumerate(PARTS):
            here = (mat > 0) & (part == i)
            a, b = np.argwhere(here).min(0), np.argwhere(here).max(0) + 1
            box = np.where(here, mat, 0)[a[0]:b[0], a[1]:b[1], a[2]:b[2]].transpose(2, 1, 0).ravel()
            cuts = np.flatnonzero(np.diff(box)) + 1
            runs = []
            for s, e in zip(np.r_[0, cuts], np.r_[cuts, len(box)]):
                while e - s > 255: runs += [255, box[s]]; s += 255
                runs += [e - s, box[s]]
            total += len(runs)
            out.append(f'    constexpr uint8_t {who.upper()}_{name.upper()}[]{{{",".join(map(str, runs))}}};')
            c = a - zero; jn = J[name] - zero
            assert max(b - a) <= 64, (who, name, b - a)
            rows.append(f'{{{{{b[0]-a[0]}, {b[1]-a[1]}, {b[2]-a[2]}}}, {{{int(c[0])}, {int(c[1])}, {int(c[2])}}}, {{{jn[0]:.2f}, {jn[1]:.2f}, {jn[2]:.2f}}}, {who.upper()}_{name.upper()}}}')
        table.append('        {' + ',\n         '.join(rows) + '}')
        print(who, mat.shape, 'filled', int((mat > 0).sum()), 'bytes', total, {n: tuple((J[n] - zero).round(1)) for n in ('LeftThigh', 'LeftShin', 'LeftFoot', 'LeftToes', 'Chest', 'Head', 'LeftArm', 'LeftHand')})
    out += ['    constexpr PersonPart PEOPLE[][15]{', ',\n'.join(table), '    };', '}', '']
    open(sys.argv[2], 'w').write('\n'.join(out))
