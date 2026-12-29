#!/bin/sh
# Screenshots for docs/HOW-TO-PLAY.md, rendered by the real UI code on the
# host: docs/screens/<name>.png at 2x (480x480), for the ones the docs show. The
# rest stay in build/ to look at. Needs gcc and Python's Pillow.
set -eu
cd "$(dirname "$0")/.."
mkdir -p build docs/screens docs/art; rm -f build/doc_*.rgba
gcc -O1 -o build/doc_screens host/doc_screens.c engine/vs_engine.c ui/vs_ui.c ui/vs_gfx.c -lm
./build/doc_screens
gcc -O1 -w -o build/page_art host/page_art.c engine/vs_engine.c ui/vs_gfx.c -lm; ./build/page_art
python3 - <<'PY'
import glob, os
docs = open('docs/HOW-TO-PLAY.md').read() + open('README.md').read()
from PIL import Image
for f in sorted(glob.glob('build/doc_*.rgba')):
    name = os.path.basename(f)[4:-5]
    im = Image.frombytes('RGBA', (240, 240), open(f, 'rb').read()).convert('RGB')
    if name == 'card':                      # the firmware hub's picture: 4x, so it stays sharp there
        card = im.resize((960, 960), Image.NEAREST)
        card.paste(im.crop((40, 211, 200, 231)).resize((960, 120), Image.NEAREST), (0, 840))   # the words under the name: 6x
        card.quantize(4).save('docs/hub-card.png', optimize=True); continue
    im.resize((480, 480), Image.NEAREST).save(out := f'docs/screens/{name}.png' if f'screens/{name}.png' in docs else f'build/doc_{name}.png')
    print(out)
for f in sorted(glob.glob('build/art_*.rgba')):      # the README's banners, at 4x
    im = Image.frombytes('RGBA', (240, 240), open(f, 'rb').read()).convert('RGB').crop((0, 0, 240, 30))
    im.resize((960, 120), Image.NEAREST).quantize(4).save('docs/art/%s.png' % os.path.basename(f)[4:-5], optimize=True)
PY
