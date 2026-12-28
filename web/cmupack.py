"""Packs all recordings of the CMU Graphics Lab Motion Capture Database into cmu/<subject>.bin, small enough to come with the app.
   python3 cmupack.py <folder with .bvh files>
Each file: how long the words are (4 bytes, little end first), words as JSON { joints: [[name, above, x, y, z, how many channels]], ends: { joint: [x, y, z] },
order, rate, degrees, long, motions: [[id, frames, where, bytes]] }, and then the recordings, each channel after the other, as cmupack.c writes them.
Every picture they took is kept, 120 a second, to a quarter of a degree and a twentieth of an inch. Fingers are left out: they were hardly recorded.
See unpacked() in motions.js."""
import ctypes, glob, json, os, re, struct, subprocess, sys, tempfile
from multiprocessing import Pool
import numpy as np
FPS, DEGREES, LONG = 120, 0.25, 0.05
HERE = os.path.dirname(os.path.abspath(__file__))
coder = None
AWAY = re.compile('Thumb|Finger|HandIndex')

def read(path):
    head, tail = open(path, errors='replace').read().split('MOTION', 1)
    joints, ends, stack, away, columns, order = [], {}, [], 0, [], None
    for line in head.split('\n'):
        w = line.split()
        if not w: continue
        if w[0] in ('ROOT', 'JOINT'):
            gone = bool(AWAY.search(w[1])) or (stack and stack[-1] is None)
            if gone: stack.append(None)
            else: joints.append([w[1], next((s for s in reversed(stack) if s is not None and s != 'end'), -1), 0, 0, 0, 0]); stack.append(len(joints) - 1)
        elif w[0] == 'End': stack.append('end' if stack[-1] is not None else None)
        elif w[0] == 'OFFSET':
            at = [round(float(v), 4) for v in w[1:4]]
            if stack[-1] == 'end': ends[next(s for s in reversed(stack) if isinstance(s, int))] = at
            elif stack[-1] is not None: joints[stack[-1]][2:5] = at
        elif w[0] == 'CHANNELS':
            if stack[-1] is not None: joints[stack[-1]][5] = int(w[1]); order = w[2:] if order is None else order
            columns += [stack[-1] is not None] * int(w[1])
        elif w[0] == '}': stack.pop()
    rows = tail.strip().split('\n')
    time = float(rows[1].split()[2])
    data = np.array([[float(v) for v in r.split()] for r in rows[2:] if len(r.split()) == len(columns)])[:, np.array(columns)]
    return joints, ends, order, time, data

def pack(subject):
    paths = subjects[subject]
    words, streams, at = None, [], 0
    for path in paths:
        try: joints, ends, order, time, data = read(path)
        except Exception as error: print(path, error); continue
        if words is None: words = {'joints': joints, 'ends': ends, 'order': order, 'rate': FPS, 'degrees': DEGREES, 'long': LONG, 'motions': []}
        if [j[:2] + j[5:] for j in joints] != [j[:2] + j[5:] for j in words['joints']]: print(path, 'has other bones'); continue
        n = max(2, int(round(len(data) * time * FPS)))
        pick = np.minimum(np.round(np.arange(n) / FPS / time).astype(int), len(data) - 1)
        whole = np.unwrap(data, axis=0, period=360)[pick] / DEGREES
        whole[:, :3] = data[pick][:, :3] / LONG
        q = np.round(whole).astype(np.int64)
        q = np.ascontiguousarray(q.T.astype(np.int32))
        room = np.zeros(q.size * 4 + 1000, np.uint8)
        b = room[:coder.encode(q.ctypes.data_as(ctypes.c_void_p), q.shape[0], q.shape[1], room.ctypes.data_as(ctypes.c_void_p))].tobytes()
        words['motions'].append([os.path.basename(path)[:-4], n, at, len(b)]); streams.append(b); at += len(b)
    if not words: return subject, []
    text = json.dumps(words, separators=(',', ':')).encode()
    with open(os.path.join(out, f'{subject}.bin'), 'wb') as f: f.write(struct.pack('<I', len(text)) + text + b''.join(streams))
    return subject, [(m[0], round(m[1] / FPS, 1)) for m in words['motions']]

subjects = {}
for p in sorted(glob.glob(os.path.join(sys.argv[1], '**/*.bvh'), recursive=True)): subjects.setdefault(os.path.basename(p).split('_')[0], []).append(p)
out = os.path.join(HERE, 'cmu')
if __name__ == '__main__':
    os.makedirs(out, exist_ok=True)
    library = os.path.join(tempfile.mkdtemp(), 'coder.so')
    subprocess.check_call(['cc', '-O2', '-shared', '-fPIC', os.path.join(HERE, 'cmupack.c'), '-o', library])
    coder = ctypes.CDLL(library)
    coder.encode.restype = ctypes.c_size_t
    with Pool(2) as pool: done = pool.map(pack, sorted(subjects), chunksize=1)
    every = [f'{i} {s}' for _, all_ in done for i, s in all_]
    open(os.path.join(out, 'list.txt'), 'w').write('\n'.join(every))
    print(len(every), 'recordings', sum(os.path.getsize(os.path.join(out, f)) for f in os.listdir(out)) / 1e6, 'MB')
