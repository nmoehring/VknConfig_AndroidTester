"""Writes cmu.js: some recordings from the CMU Graphics Lab Motion Capture Database, converted, and what all of them are.
   python3 cmu.py <folder of converted .txt> <cmu-mocap-index-text.txt>"""
import json, pathlib, re, sys
NICE = {'103_07': 'Casual walk', '104_19': 'Relaxed walk', '105_29': 'Normal walk', '111_23': 'Run', '127_04': 'Walk to run', '127_05': 'Run to quick stop', '111_26': 'Walk sideways', '111_01': 'Walk backwards', '111_03': 'Crawl',
        '111_06': 'Get up from the floor', '113_08': 'Lie down and get up', '104_13': 'Stumble', '105_09': 'Drunk walk', '105_24': 'Hurt leg', '111_36': 'Walk and carry', '70_03': 'Carry a suitcase', '49_18': 'Balance on one leg',
        '105_62': 'Walk a figure 8', '105_46': 'Jump and turn', '111_28': 'Stand still'}
names = {}
for line in open(sys.argv[2], encoding='latin-1'):
    m = re.match(r'(\d+_\d+)\t(.+)', line.strip())
    if m: names[m[1]] = m[2].strip().replace(', ', ' · ').replace(' / ', '/')
all_ = {}
for f in sorted(pathlib.Path(sys.argv[1]).glob('*.txt')):
    all_[f.stem] = re.sub(r'^motion .*', f'motion {NICE[f.stem]} {f.stem}', f.read_text(), count=1)
order = [k for k in NICE if k in all_]
out = '// Written by cmu.py. The data used in this project was obtained from mocap.cs.cmu.edu. The database was created with funding from\n// NSF EIA-0196217. It may be copied, changed and passed on, but not sold as motions, converted or not.\n'
out += 'const CMU = {\n  motions: ' + json.dumps([all_[k] for k in order]) + ',\n  names: ' + json.dumps('\n'.join(f'{k} {v}' for k, v in names.items()), ensure_ascii=False) + '\n};\n'
pathlib.Path(__file__).with_name('cmu.js').write_text(out)
print(len(order), len(names), len(out))
