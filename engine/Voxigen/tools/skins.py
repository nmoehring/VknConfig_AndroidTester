"""Heads and hands of the people in finer voxels, for whoever is near: heads twice as fine as the rest of them, and hands four times,
with five fingers each. Takes the same body as people.py, and writes include/VoxSkins.hpp.

    python3 skins.py makehuman/makehuman/data ../include/VoxSkins.hpp
"""
import sys
import numpy as np
from scipy import ndimage
from scipy.spatial import cKDTree
import people as p

HEAD, HAND = 2, 4 # How much finer
FINGERS = [f'{n}-{k}' for n in range(1, 6) for k in (1, 2, 3)]
finger_weight = {}
for f in FINGERS:
    for s in 'LR':
        w = np.zeros(len(p.V))
        for v, k in p.weights.get(f'finger{f}.{s}', []): w[v] += k
        finger_weight[f, s] = w

def about(axis, angle):
    k = axis / np.linalg.norm(axis); K = np.array([[0, -k[2], k[1]], [k[2], 0, -k[0]], [-k[1], k[0], 0]])
    return np.eye(3) + np.sin(angle) * K + (1 - np.cos(angle)) * K @ K

def curl(v):
    """Hands that have nothing to do hang with their fingers a little bent, the little one most"""
    v = v.copy()
    joint = lambda s, n: v0[np.unique(np.concatenate([np.array(f) for f in p.groups[f'joint-{s}-{n}']]))].mean(0)
    v0 = v.copy()
    for s, S in (('l', 'L'), ('r', 'R')):
        wrist, index, little = joint(s, 'hand'), joint(s, 'finger-2-1'), joint(s, 'finger-5-1')
        palm = np.cross(index - wrist, little - wrist) * (1 if s == 'l' else -1); palm /= np.linalg.norm(palm)
        for n in range(1, 6):
            at = [joint(s, f'finger-{n}-{k}') for k in (1, 2, 3, 4)]
            if n == 1: bend = np.radians([4, 10, 12])
            else: bend = np.radians([14 + 4 * (n - 2), 22 + 4 * (n - 2), 14 + 2 * (n - 2)])
            along = at[1] - at[0]
            axis = np.cross(along, palm)
            A = [(np.eye(3), np.zeros(3))]
            for k in range(3): # Each bends about its own joint, after those before it
                R0, t0 = A[-1]; R = R0 @ about(axis, SIGN * bend[k]); there = R0 @ at[k] + t0
                A.append((R, there - R @ at[k]))
            w = np.stack([finger_weight[f'{n}-{k}', S] for k in (1, 2, 3)], 1); rest = 1 - w.sum(1, keepdims=True)
            some = w.sum(1) > 0
            moved = rest[some] * v0[some] + sum(w[some, k:k + 1] * (v0[some] @ A[k + 1][0].T + A[k + 1][1]) for k in range(3))
            v[some] += moved - v0[some]
    return v
SIGN = -0.35 # The body they come from has them bent a little already

def make(name):
    kind, big, tall = p.PEOPLE[name]
    v, J = p.body(*kind)
    x, J = p.pose(curl(v), J, big)
    straight, _ = p.pose(v, J_ := p.body(*kind)[1], big)
    turn = lambda a: np.stack([a[..., 2], a[..., 1], -a[..., 0]], -1)
    x, straight = turn(x), turn(straight); J = {k: turn(a) for k, a in J.items()}
    k = p.TALL * p.FINE * tall / (straight[p.SKIN, 1].max() - straight[p.SKIN, 1].min()) # As large as they are without fingers that bend
    x *= k; J = {n: a * k for n, a in J.items()}
    # The same middle as people.py has
    mat, part, J0 = p.make(name)
    ys = np.argwhere(mat > 0)[:, 1].min(); zero = np.round(np.array([(J0['LeftThigh'][0] + J0['RightThigh'][0]) / 2, ys, (J0['LeftThigh'][2] + J0['RightThigh'][2]) / 2]))
    shift = J0['Head'] - J['Head'] - zero
    x += shift; J = {n: a + shift for n, a in J.items()}; J0 = {n: a - zero for n, a in J0.items()}
    coarse = (mat, part, zero.astype(int))
    return x, J, coarse

def solid(x, fine, lo, hi, of=slice(None)):
    """What is inside the skin between two corners, in voxels that are so much finer"""
    size = ((hi - lo) * fine).astype(int)
    votes = np.zeros(size, int)
    for axis in (0, 1, 2):
        u, w = [a for a in range(3) if a != axis]
        flip = np.zeros(size, np.int8)
        T = (x[p.TRI[of]] - lo) * fine
        T = T[(T[:, :, u].max(1) > 0) & (T[:, :, u].min(1) < size[u]) & (T[:, :, w].max(1) > 0) & (T[:, :, w].min(1) < size[w])]
        for a, b, c in T:
            u0, u1 = max(0, int(np.floor(min(a[u], b[u], c[u]) - 0.5))), min(size[u] - 1, int(np.ceil(max(a[u], b[u], c[u]))))
            w0, w1 = max(0, int(np.floor(min(a[w], b[w], c[w]) - 0.5))), min(size[w] - 1, int(np.ceil(max(a[w], b[w], c[w]))))
            d = (b[u] - a[u]) * (c[w] - a[w]) - (c[u] - a[u]) * (b[w] - a[w])
            if abs(d) < 1e-9: continue
            for i in range(u0, u1 + 1):
                for j in range(w0, w1 + 1):
                    pu, pw = i + 0.5 + 1e-5, j + 0.5 + 2e-5
                    s = ((b[u] - a[u]) * (pw - a[w]) - (pu - a[u]) * (b[w] - a[w])) / d
                    r = ((pu - a[u]) * (c[w] - a[w]) - (c[u] - a[u]) * (pw - a[w])) / d
                    if s >= 0 and r >= 0 and s + r <= 1:
                        h = a[axis] + r * (b[axis] - a[axis]) + s * (c[axis] - a[axis])
                        at = [0, 0, 0]; at[u], at[w], at[axis] = i, j, slice(min(size[axis], max(0, int(np.ceil(h - 0.5)))), None)
                        flip[tuple(at)] ^= 1
        votes += flip
    return votes >= 2

def hand(x, J, coarse, side):
    """From the wrist down, on a line between two of the larger voxels"""
    mat, part, zero = coarse
    P = p.P[side + 'Hand']; s = side[0].lower()
    wrist = [x[np.unique(np.concatenate([np.array(f) for f in p.groups[f'joint-{s}-hand']]))].mean(0)][0]
    cut = int(round(wrist[1])) + 1
    mine = p.W[p.SKIN, P] > 0.5; skin = x[p.SKIN][mine]
    lo, hi = np.floor(skin.min(0)) - 1, np.ceil(skin.max(0)) + 1; hi[1] = cut
    full = solid(x, HAND, lo, hi, (p.W[p.TRI, P] > 0.3).all(1)) # Not with the thigh, which it may lie in
    lab, n = ndimage.label(full)
    if n > 1: full = lab == np.argmax(np.bincount(lab.ravel())[1:]) + 1
    return full, lo, cut

M = p.M
def head(name, x, J, coarse):
    """A head with a face and whatever is worn on it. All lengths are in the larger voxels."""
    P = p.P['Head']
    of = np.argmax(p.W[p.SKIN], 1) == P; skin = x[p.SKIN][of]
    lo, hi = np.floor(skin.min(0)) - 9, np.ceil(skin.max(0)) + 13
    full = solid(x, HEAD, lo, hi)
    at = np.argwhere(np.ones_like(full)); at = (at + 0.5) / HEAD + lo
    full &= of[cKDTree(x[p.SKIN]).query(at)[1]].reshape(full.shape)
    lab, n = ndimage.label(full)
    if n > 1: full = lab == np.argmax(np.bincount(lab.ravel())[1:]) + 1
    X, Y, Z = (at[:, i].reshape(full.shape) for i in range(3))
    mat = np.where(full, M[{'manager': 'skin', 'trucker': 'bronze', 'student': 'umber', 'cowboy': 'bronze'}[name]], 0)
    hair = M[{'manager': 'stone', 'trucker': 'hair', 'student': 'ink', 'cowboy': 'chocolate'}[name]]
    u = 1 / HEAD
    eyes = [J['l-eye'], J['r-eye']]; ey = (eyes[0][1] + eyes[1][1]) / 2; neck = J['Head'][1]
    top = Y[full].max() + u / 2
    skull = full & (Y > ey - 2)
    cx, cz = (X[skull].min() + X[skull].max()) / 2, (Z[skull].min() + Z[skull].max()) / 2
    rx, rz = (X[skull].max() - X[skull].min() + u) / 2, (Z[skull].max() - Z[skull].min() + u) / 2
    front = np.where(full.any(0), full.shape[0] - 1 - full[::-1].argmax(0), -1) # Of every line from the back to the front
    ys, zs = Y[0], Z[0]
    def paint(where, material, out=0): # On the skin as seen from the front, or that many layers in front of it
        for y, z in np.argwhere(where & (front >= 0)):
            f = front[y, z]
            if X[f, y, z] < cx: continue
            for k in range(0, out + 1): mat[f + k, y, z] = material
    # Hair: a line that is lower at the sides and in the neck, and a layer that stands off the skin
    low = np.where(X < cx - rx * 0.05, ey - (3 if name != 'student' else 9), ey + (top - ey) * 0.5 + np.maximum(0, 1 - np.abs(Z - cz) / rz) * 0.8)
    scalp = full & (Y > low)
    ears = full & (np.abs(Z - cz) > rz * 0.86) & (np.abs(Y - ey + 0.6) < 2.2) & (np.abs(X - cx) < rx * 0.4)
    scalp &= ~ears
    mat[scalp] = hair
    grown = ndimage.binary_dilation(scalp, iterations=2 if name == 'student' else 1) & (mat == 0) & (Y > low - (0 if name != 'student' else 1)); mat[grown] = hair
    if name == 'student': # A bob, that goes down beside the face
        q = np.sqrt(((X - cx + 0.6) / (rx * 1.1)) ** 2 + ((Z - cz) / (rz * 1.14)) ** 2)
        mat[(q < 1) & (mat == 0) & (Y > ey - 6.5) & (Y < ey + 4) & (X < cx + rx * 0.38)] = hair
    # Eyes are balls, and are drawn as such. Here are only the holes that they lie in: nothing may be in front of a ball
    balls = []
    for e in eyes:
        s = np.sign(e[2] - cz); mid, high, R = e[2] + s * 0.25, ey + 0.1, 1.72
        d = np.sqrt(((zs - mid) / 1.62) ** 2 + ((ys - high) / 1.42) ** 2)
        there = (d < 0.8) & (front >= 0); face = np.percentile([X[front[y, z], y, z] + u / 2 for y, z in np.argwhere(there)], 45)
        ball = face - R - 0.12
        for y, z in np.argwhere((d < 1) & (front >= 0)):
            deep = ball + np.sqrt(max(0, R * R - (zs[y, z] - mid) ** 2 - (ys[y, z] - high) ** 2)) - 0.45
            mat[(X[:, y, z] > max(deep, cx)) & (mat[:, y, z] > 0), y, z] = 0
        balls.append((ball, high, mid, R))
        paint((d >= 1) & (d < 1.32) & (ys > high + 0.75), M['ink'] if name == 'student' else M['chocolate']) # Lashes
        brow = ey + 3.1 - np.abs(zs - mid) * 0.22 + (0.25 if name == 'student' else 0)
        paint((np.abs(ys - brow) < (0.3 if name == 'student' else 0.5)) & (np.abs(zs - mid) < 1.7), hair, 0 if name == 'student' else 1)
    jaw = Y[full & (X > cx + rx * 0.55)].min(); my = ey - (ey - jaw) * 0.62
    whiskers = name in ('manager', 'cowboy')
    if whiskers: my -= 0.4
    paint((np.abs(ys - my + (0.5 if whiskers else 0) - ((zs - cz) / 2.6) ** 2 * 0.45) < 0.3) & (np.abs(zs - cz) < (1.1 if whiskers else 1.9)), M['berry'])
    if name == 'student': paint((np.abs(ys - my + 0.5) < 0.3) & (np.abs(zs - cz) < 1.0), M['berry'])
    if name in ('manager', 'cowboy'): # A proud moustache, that turns up at its ends
        w = np.abs(zs - cz); bend = my + 1.45 - 0.10 * w + np.maximum(0, w - 2.4) * 0.75
        paint((np.abs(ys - bend) < 0.85 - w * 0.13) & (w < 3.7) & (w > 0.2), hair, 2)
    if name == 'trucker': # A short beard
        mat[full & (Y < my + 1.6) & (Y > neck + 1.2) & (X > cx - rx * 0.1) & ~((np.abs(Y - my) < 1.1) & (np.abs(Z - cz) < 2.3)) & ~ndimage.binary_erosion(full)] = M['hair']
        paint((np.abs(ys - my - 1.5) < 0.45) & (np.abs(zs - cz) < 2.6), M['hair'])
    def ring(y0, y1, r0, r1, material):
        q = np.sqrt((X - cx) ** 2 / rx ** 2 + (Z - cz) ** 2 / rz ** 2)
        mat[(Y >= y0) & (Y < y1) & (q >= r0) & (q < r1) & ~(full & (r0 > 0.5))] = M[material]
    if name == 'manager': ring(top - 1.5, top + 6, 0.0, 1.03, 'white'); ring(top + 0.5, top + 2.5, 0.9, 1.08, 'red')
    if name == 'trucker': # A cap with a peak
        q = np.sqrt(((X - cx) / (rx * 1.1)) ** 2 + ((Z - cz) / (rz * 1.1)) ** 2 + (np.maximum(0, Y - top + 3) / 6.2) ** 2)
        mat[(Y >= top - 3) & (q < 1)] = M['teal']; mat[(Y >= top - 3) & (Y < top - 1.5) & (q < 1) & (q > 0.86)] = M['cream']
        q = ((X - cx - rx * 0.9) / (rx * 0.98)) ** 2 + ((Z - cz) / rz) ** 2
        mat[(np.abs(Y - top + 2.75 + np.abs(Z - cz) ** 2 * 0.02) < 0.5) & (X > cx) & (q < 1.25) & (mat == 0)] = M['teal']
        mat[(np.abs(Y - top - 0.2) < 1.3) & (np.abs(Z - cz) < 1.6) & (X > cx) & (mat == M['teal']) & ndimage.binary_dilation(mat == 0, iterations=1)] = M['butter'] # A badge
    if name == 'student':
        h = ey + (top - ey) * 0.72; ring(h, h + 1.5, 0.95, 1.24, 'butter')
        zz = cz + rz * 1.2
        mat[(np.hypot(X - cx, Z - zz) < 0.6) & (Y > ey) & (Y < top + 6)] = M['steel']; mat[(X - cx) ** 2 + (Z - zz) ** 2 + (Y - top - 7) ** 2 < 4.2] = M['red']
        mat[((X - cx) ** 2 + (Y - ey) ** 2 < 3.4) & (np.abs(Z - zz) < 0.8)] = M['butter'] # And what it comes out of, over her ear
    if name == 'cowboy':
        band = full & (Y < neck + 2.2); mat[ndimage.binary_dilation(band, iterations=2) & ((mat == 0) | band) & (Y < neck + 2.2) & (Y > neck - 3)] = M['berry']
        w = np.abs(Z - cz) / rz; q = np.sqrt(((X - cx) / (rx * 1.75)) ** 2 + ((Z - cz) / (rz * 2.05)) ** 2); base = ey + (top - ey) * 0.86
        lift = np.maximum(0, w - 1.1) ** 2 * 4.5 - np.maximum(0, np.abs(X - cx) / rx - 1.1) * 0.8
        mat[(np.abs(Y - base - lift) < 0.51) & (q < 1) & ~full] = M['rose']
        q = np.sqrt(((X - cx) / (rx * 1.12)) ** 2 + ((Z - cz) / (rz * 1.12)) ** 2)
        crown = top + 8 - np.maximum(0, 1 - np.abs(Z - cz) / 2.4) * 3 - np.maximum(0, q - 0.6) * 5
        mat[(Y > base) & (Y <= crown) & (q < 1.02) & ((q > 0.86) | (Y > crown - 1.5))] = M['rose']
        mat[(mat == M['rose']) & (Y > base + 0.3) & (Y <= base + 2) & (q > 0.8) & (q < 1.03)] = M['cream']
    return mat, lo, balls

if __name__ == '__main__':
    out = ['// Made by tools/skins.py from MakeHuman\'s body, which is in the public domain (CC0).',
           '// What is seen of the people from near by: heads and hands in finer voxels. Each: which part it belongs to, how much finer it is, its size, the',
           '// place of its corner in the larger voxels, where that part ends for it (its own voxels below are left out, or all of them), and voxels as in VoxPeople.hpp.',
           '#pragma once', '', '#include <cstdint>', '', 'namespace voxigen', '{', '    struct PersonSkin', '    {', '        int part, finer, size[3], corner[3], cut;', '        const uint8_t *runs;', '    };']
    table, eyes = [], []
    for name in p.PEOPLE:
        x, J, coarse = make(name)
        rows = []
        colour = M[{'manager': 'skin', 'trucker': 'bronze', 'student': 'umber', 'cowboy': 'bronze'}[name]]
        for which in ('Head', 'LeftHand', 'RightHand'):
            if which == 'Head': (m, lo, balls), finer, cut = head(name, x, J, coarse), HEAD, 9999
            else: (full, lo, cut), finer = hand(x, J, coarse, which[:-4]), HAND; m = np.where(full, colour, 0)
            a, b = np.argwhere(m > 0).min(0) // finer * finer, np.argwhere(m > 0).max(0) + 1
            box = m[a[0]:b[0], a[1]:b[1], a[2]:b[2]]
            assert max(box.shape) <= 128
            corner = (lo + a // finer).astype(int)
            if which == 'Head': eyes.append('        {' + ', '.join('{' + ', '.join(f'{v:.2f}f' for v in [*((np.array(b[:3]) - corner) * finer), b[3] * finer]) + '}' for b in balls) + '}')
            flat = box.transpose(2, 1, 0).ravel(); cuts = np.flatnonzero(np.diff(flat)) + 1; runs = []
            for s, e in zip(np.r_[0, cuts], np.r_[cuts, len(flat)]):
                while e - s > 255: runs += [255, flat[s]]; s += 255
                runs += [e - s, flat[s]]
            out.append(f'    constexpr uint8_t {name.upper()}_{which.upper()}_SKIN[]{{{",".join(map(str, runs))}}};')
            rows.append(f'{{{p.P[which]}, {finer}, {{{box.shape[0]}, {box.shape[1]}, {box.shape[2]}}}, {{{corner[0]}, {corner[1]}, {corner[2]}}}, {cut}, {name.upper()}_{which.upper()}_SKIN}}')
            print(name, which, box.shape, len(runs), 'bytes')
        table.append('        {' + ',\n         '.join(rows) + '}')
    out += [f'    constexpr PersonSkin SKINS[][3]{{', ',\n'.join(table), '    };', '    /// The middle of both eyes in the finer voxels of the head, and how large they are', '    constexpr float EYES[][2][4]{', ',\n'.join(eyes), '    };', '}', '']
    open(sys.argv[2], 'w').write('\n'.join(out))
