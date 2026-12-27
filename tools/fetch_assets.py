#!/usr/bin/env python3
"""Render the SLOOP 3 screen images used in the manual into assets/sloop/.

SLOOP 3 screens are rendered directly using SLOOP 3's own UI code (app/ui.c,
app/gfx.c, app/vis.c, app/fonts.c) from github.com/isod89/sloop3-fm1 at the
commit pinned in SLOOP_VERSION, plus its transparent 5-sail logo (web/sloop-logo.png).
Images are not committed here, because their licence is SLOOP's to give.

    python tools/fetch_assets.py                          # uses the pinned commit
    python tools/fetch_assets.py --src ~/dev/sloop3-fm1   # use a local SLOOP 3 checkout
"""
import argparse, glob, os, shutil, subprocess, tempfile
from contextlib import nullcontext
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, 'assets', 'sloop')
RENDERER = os.path.join(ROOT, 'tools', 'render_screens.c')
REPO = 'https://github.com/isod89/sloop3-fm1.git'


def pinned():
    with open(os.path.join(ROOT, 'SLOOP_VERSION')) as f:
        vals = dict(line.split('=', 1) for line in f.read().split() if '=' in line)
    return vals['commit'], vals['version']


def checkout(commit, dest):
    run = lambda *a: subprocess.run(['git', *a], cwd=dest, check=True, stdout=subprocess.DEVNULL)
    run('init', '-q')
    run('remote', 'add', 'origin', REPO)
    run('fetch', '-q', '--depth', '1', 'origin', commit)
    run('checkout', '-q', 'FETCH_HEAD')


def render_v3_screens(src):
    cc = os.environ.get('CC') or shutil.which('cc') or shutil.which('gcc') or shutil.which('clang')
    if not cc:
        raise SystemExit('A C compiler (cc/gcc/clang) is needed to render SLOOP 3 screens.')
    n = 0
    with tempfile.TemporaryDirectory() as tmp:
        bin_path = os.path.join(tmp, 'render_screens')
        srcs = [
            RENDERER,
            os.path.join(src, 'app', 'ui.c'),
            os.path.join(src, 'app', 'gfx.c'),
            os.path.join(src, 'app', 'vis.c'),
            os.path.join(src, 'app', 'fonts.c'),
            os.path.join(src, 'engine', 'common.c'),
        ]
        cmd = [cc, '-O2', '-std=c11', '-Wall', '-Wno-unused-parameter', '-I', src, *srcs, '-lm', '-o', bin_path]
        subprocess.run(cmd, check=True)
        subprocess.run([bin_path, tmp], check=True)
        for ppm in sorted(glob.glob(os.path.join(tmp, '*.ppm'))):
            name = os.path.splitext(os.path.basename(ppm))[0]
            im = Image.open(ppm).convert('RGB')
            # Exact 2x integer upscale (240x240 -> 480x480) keeps LCD pixels razor sharp in print
            im = im.resize((480, 480), Image.NEAREST)
            im.save(os.path.join(OUT, name + '.png'))
            n += 1
    return n


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--src', help='a local SLOOP 3 checkout to use instead of fetching')
    a = ap.parse_args()
    commit, version = pinned()
    os.makedirs(OUT, exist_ok=True)
    n = 0
    ctx = nullcontext(os.path.expanduser(a.src)) if a.src else tempfile.TemporaryDirectory()
    with ctx as src:
        if not a.src:
            print(f'Fetching SLOOP {version} ({commit[:7]})…')
            checkout(commit, src)
        n += render_v3_screens(src)
        # SLOOP 3's 5-sail logo already has a transparent background for the dark cover
        logo_path = os.path.join(src, 'web', 'sloop-logo.png')
        if os.path.exists(logo_path):
            Image.open(logo_path).convert('RGBA').save(os.path.join(OUT, 'sloop-logo-t.png'))
            n += 1
    print(f'{n} images -> {os.path.relpath(OUT, ROOT)}/')


if __name__ == '__main__':
    main()
