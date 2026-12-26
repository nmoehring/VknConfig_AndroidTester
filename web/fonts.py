"""Cuts the fonts down to the characters the page uses. Run it again after changing any words.
Needs fonttools and brotli, and the npm packages @fontsource/dotgothic16 and
@fontsource/m-plus-rounded-1c unpacked in the folder given as the argument."""
import glob, os, sys
from fontTools import subset
from fontTools.ttLib import TTFont

here = os.path.dirname(os.path.abspath(__file__))
text = ''.join(open(os.path.join(here, f), encoding='utf8').read() for f in ('index.html', 'calculator.js', 'editor.js', 'recipes.js', 'workshop.js', 'develop.js', 'motions.js', 'import.js'))
text += ''.join(map(chr, range(0x20, 0x7F))) + 'āīūēō“”‘’…·×÷−'
wanted = {ord(c) for c in text if ord(c) >= 0x20}
for name, out in (('dotgothic16-{}-400', 'dot'), ('m-plus-rounded-1c-{}-500', 'round-500'), ('m-plus-rounded-1c-{}-800', 'round-800')):
    left, size = set(wanted), 0
    for part in ('japanese', 'latin', 'latin-ext'):
        found = glob.glob(os.path.join(sys.argv[1], '**', name.format(part) + '-normal.woff2'), recursive=True)
        if not found:
            continue
        font = TTFont(found[0])
        mine = left & set(font.getBestCmap())
        if not mine:
            continue
        options = subset.Options(flavor='woff2', layout_features=['kern', 'palt'], notdef_outline=True)
        cut = subset.Subsetter(options)
        cut.populate(unicodes=mine)
        cut.subset(font)
        path = os.path.join(here, 'fonts', f'{out}-{part}.woff2')
        subset.save_font(font, path, options)
        size += os.path.getsize(path)
        left -= mine
        print(out, part, len(mine), 'characters', os.path.getsize(path), 'bytes')
    print(out, 'without:', ''.join(chr(c) for c in sorted(left)))
