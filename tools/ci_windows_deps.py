#!/usr/bin/env python3
"""What the window's Windows build and the players' package need from
others, fetched for a machine that has none of it (GitHub's runners;
.github/workflows/build.yml), each file held to its SHA-256:

    python3 tools/ci_windows_deps.py [--out build/ci-deps]

  - SDL 2's MinGW package, into build/sdl2-mingw/, where
    tools/port_sdl_build.py looks for it (SDL_MINGW_PLACES);
  - CPython for Windows as an installed folder (python.org's own build,
    as NuGet ships it: the same files as its installer's) with numpy and
    Pillow's Windows wheels unpacked into its site-packages, into
    OUT/python/: what tools/port_prepare_bundle.py puts into the
    package's prepare/ (RB_WINDOWS_PYTHON names it);
  - the learned upscaler's Windows release, into
    OUT/realesrgan-ncnn-vulkan-20220424/ (RB_UPSCALER names it).

The versions are the owner's PC's, whose package is the reference: the
same Python, numpy and Pillow give the same bytes (port_prepare_bundle.py).
It prints the two variables to set, as NAME=VALUE lines. Nothing it
fetches is a secret, and nothing of the game is in any of it. Standard
library only.
"""
import argparse
import hashlib
import io
import os
import sys
import tarfile
import urllib.request
import zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

SDL = ('https://github.com/libsdl-org/SDL/releases/download/release-2.32.10/SDL2-devel-2.32.10-mingw.tar.gz',
       '83a5d74012311edc3c0d40ea6faecbe57ad692aa033fa5dc273cc937e3938ff2')
PYTHON = ('https://www.nuget.org/api/v2/package/python/3.12.8',
          '406856be971d957e0bee7a5cefe20a5ec78d70a495e9e33cd0e53d31faec049d')
WHEELS = [
    ('https://files.pythonhosted.org/packages/cp312/n/numpy/numpy-2.5.4-cp312-cp312-win_amd64.whl',
     'a7b1b6353e36a7e50de2973a38d705c88ee93adcf120673cee7f45a4a3fa223a'),
    ('https://files.pythonhosted.org/packages/cp312/p/pillow/pillow-12.1.1-cp312-cp312-win_amd64.whl',
     '21329ec8c96c6e979cd0dfd29406c40c1d52521a90544463057d2aaa937d66a6'),
]
UPSCALER = ('https://github.com/xinntao/Real-ESRGAN/releases/download/v0.2.5.0/'
            'realesrgan-ncnn-vulkan-20220424-windows.zip',
            'abc02804e17982a3be33675e4d471e91ea374e65b70167abc09e31acb412802d')
UPSCALER_FOLDER = 'realesrgan-ncnn-vulkan-20220424'


def fetch(url, want):
    """The file's bytes, refused unless they are the ones pinned."""
    request = urllib.request.Request(url, headers={'User-Agent': 'rebushido-ci'})
    with urllib.request.urlopen(request, timeout=300) as answer:
        data = answer.read()
    got = hashlib.sha256(data).hexdigest()
    if got != want:
        sys.exit('ci_windows_deps: %s: SHA-256 %s, not the pinned %s' % (url, got, want))
    return data


def inside(folder, name):
    """Where a member of an archive goes under `folder`; refused if it
    would land outside it."""
    path = os.path.normpath(os.path.join(folder, name))
    if not path.startswith(os.path.normpath(folder) + os.sep):
        sys.exit('ci_windows_deps: %s leaves %s' % (name, folder))
    return path


def unzip(data, folder, strip=''):
    """A zip's files whose names begin with `strip`, that taken off, into
    `folder`."""
    with zipfile.ZipFile(io.BytesIO(data)) as z:
        for name in z.namelist():
            if name.endswith('/') or not name.startswith(strip):
                continue
            path = inside(folder, name[len(strip):])
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with open(path, 'wb') as f:
                f.write(z.read(name))


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--out', default=os.path.join(ROOT, 'build', 'ci-deps'))
    args = ap.parse_args()
    out = os.path.abspath(args.out)
    os.makedirs(out, exist_ok=True)

    sdl = os.path.join(ROOT, 'build', 'sdl2-mingw')
    os.makedirs(sdl, exist_ok=True)
    with tarfile.open(fileobj=io.BytesIO(fetch(*SDL)), mode='r:gz') as tar:
        for member in tar.getmembers():
            inside(sdl, member.name)
        tar.extractall(sdl, filter='data')

    python = os.path.join(out, 'python')
    unzip(fetch(*PYTHON), python, 'tools/')
    site = os.path.join(python, 'Lib', 'site-packages')
    for url, want in WHEELS:
        unzip(fetch(url, want), site)

    upscaler = os.path.join(out, UPSCALER_FOLDER)
    unzip(fetch(*UPSCALER), upscaler)

    print('RB_WINDOWS_PYTHON=%s' % python)
    print('RB_UPSCALER=%s' % upscaler)
    return 0


if __name__ == '__main__':
    sys.exit(main())
