#!/usr/bin/env python3
"""The window's builds of another commit, kept, for the gate's timed steps
to be held to it rather than to fixed numbers (BUILD.md, "The bench
against the last push"):

    python tools/bench_ref.py REV [--windows] [--linux]

REV (`origin/main`, the last push, as the gate gives it; the commit
before it where this checkout is REV itself, unchanged) is written out
once, as git keeps it (`git archive`: no worktree, nothing of git's own),
into build/ref/<commit>/, given the main checkout's toolchain as the
agents' worktrees are (.venv, tools/gcc-2.7.2, tools/sdl2-mingw, linked
in WSL), and its window's builds made there: the Windows one
(build/port-sdl/windows/, `make port-sdl-windows`, for
tools/bench_ab.py) and the Linux one (build/port-sdl/linux/, `make
port-sdl`, for tools/budget_ab.py). A commit's builds are made once and
kept, a stamp beside each saying they were; another commit's copy is let
go first (only build/ref/'s own: its links removed in WSL as links, then
the folder), so there is one at a time. From Windows or in WSL (where the
gate's port-budget runs; git is Windows' git.exe there when the checkout
is a worktree WSL's git cannot read).

It prints the copy's path last. Exit 0 with the builds made, 1 if one
could not be.
"""
import argparse
import io
import os
import shutil
import subprocess
import sys
import tarfile

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REF_DIR = os.path.join(REPO, 'build', 'ref')
# what a copy is given of the checkout's toolchain, by links
LINKED = ('.venv', 'tools/gcc-2.7.2', 'tools/sdl2-mingw')
TARGETS = {'windows': ('port-sdl-windows', 'build/port-sdl/windows/rebushido.exe'),
           'linux': ('port-sdl', 'build/port-sdl/linux/rebushido')}


def git_cmd():
    """git as it can read this checkout: WSL's own, or Windows' git.exe
    for a worktree whose pointer to its repository is a Windows path."""
    if os.name != 'nt' and shutil.which('git.exe'):
        if subprocess.run(['git', 'rev-parse', 'HEAD'], cwd=REPO, capture_output=True).returncode != 0:
            return ['git.exe']
    return ['git']


def git(*args, binary=False):
    out = subprocess.run(git_cmd() + list(args), cwd=REPO, capture_output=True)
    return out.stdout if binary else out.stdout.decode('utf-8', 'replace').strip()


def main_checkout():
    """The checkout whose toolchain a copy links to: the main one."""
    common = git('rev-parse', '--path-format=absolute', '--git-common-dir').replace('\\', '/')
    if os.name != 'nt' and len(common) > 2 and common[1] == ':':
        common = '/mnt/%s%s' % (common[0].lower(), common[2:])
    return os.path.dirname(common) if common else REPO


def wsl_path(path):
    path = os.path.abspath(path).replace('\\', '/')
    return '/mnt/%s%s' % (path[0].lower(), path[2:]) if os.name == 'nt' and path[1] == ':' else path


def in_wsl(cmd):
    """A command to run in WSL: through `wsl` from Windows, as it is in
    WSL itself."""
    return ['wsl'] + cmd if os.name == 'nt' else cmd


def let_go(folder):
    """A copy of build/ref/ removed: its links first, in WSL, as links
    alone (never followed), then the folder."""
    if os.path.dirname(os.path.abspath(folder)) != os.path.abspath(REF_DIR):
        return
    for name in LINKED:
        path = wsl_path(os.path.join(folder, name))
        subprocess.run(in_wsl(['bash', '-c', '[ -L "%s" ] && rm "%s"; true' % (path, path)]), check=False)
    for name in LINKED:
        if os.path.lexists(os.path.join(folder, name)):
            print('bench_ref: %s is still there after its link was removed: %s kept' % (name, folder))
            return
    shutil.rmtree(folder)


def link(folder, main):
    """The main checkout's toolchain given to the copy, in WSL (where the
    build reads it): symbolic links."""
    for name in LINKED:
        if os.path.lexists(os.path.join(folder, name)) or not os.path.exists(os.path.join(main, name)):
            continue
        subprocess.run(in_wsl(['ln', '-s', wsl_path(os.path.join(main, name)),
                               wsl_path(os.path.join(folder, name))]), check=False)


def reference(rev):
    """What to measure against: `rev`, or, where this checkout is `rev`
    itself with nothing changed (a gate run again after its push), the
    commit before it."""
    if git('rev-parse', 'HEAD') == git('rev-parse', '--verify', rev + '^{commit}') and \
            not git('status', '--porcelain', '--untracked-files=no'):
        return rev + '~1'
    return rev


def ensure(rev, targets):
    """The copy of `rev` with `targets` built: its path, or None."""
    commit = git('rev-parse', '--verify', rev + '^{commit}')
    if not commit:
        print('bench_ref: no commit %s' % rev)
        return None
    folder = os.path.join(REF_DIR, commit[:12])
    os.makedirs(REF_DIR, exist_ok=True)
    for name in os.listdir(REF_DIR):
        other = os.path.join(REF_DIR, name)
        if other != folder and os.path.isdir(other):
            let_go(other)
    marker = os.path.join(folder, 'build', 'ref-written.stamp')
    if not os.path.exists(marker):
        if os.path.isdir(folder):
            let_go(folder)
        data = git('archive', '--format=tar', commit, binary=True)
        if not data:
            print('bench_ref: %s could not be written out' % commit[:9])
            return None
        with tarfile.open(fileobj=io.BytesIO(data)) as tar:
            tar.extractall(folder, filter="data")
        os.makedirs(os.path.dirname(marker), exist_ok=True)
        with open(marker, 'w') as f:
            f.write(commit + '\n')
    link(folder, main_checkout())
    for target in targets:
        make, built = TARGETS[target]
        stamp = os.path.join(folder, 'build', 'ref-%s.stamp' % target)
        if os.path.exists(stamp) and os.path.exists(os.path.join(folder, built)):
            continue
        print('bench_ref: %s of %s: make %s' % (target, commit[:9], make), flush=True)
        # the copy has no git: the build is told its commit
        env = dict(os.environ, MSYS_NO_PATHCONV='1', RB_GIT_HASH=commit[:9])
        if os.name == 'nt':
            env['WSLENV'] = (env.get('WSLENV', '') + ':RB_GIT_HASH').lstrip(':')
        out = subprocess.run(in_wsl(['bash', 'tools/build.sh', make]), cwd=folder, env=env,
                             capture_output=True, text=True)
        if out.returncode != 0 or not os.path.exists(os.path.join(folder, built)):
            print('bench_ref: %s of %s did not build:\n%s' % (target, commit[:9],
                                                            (out.stdout + out.stderr)[-2000:]))
            return None
        with open(stamp, 'w') as f:
            f.write(commit + '\n')
    return folder


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('rev')
    ap.add_argument('--windows', action='store_true')
    ap.add_argument('--linux', action='store_true')
    args = ap.parse_args(argv[1:])
    targets = [t for t, on in (('windows', args.windows), ('linux', args.linux)) if on] or ['windows', 'linux']
    folder = ensure(reference(args.rev), targets)
    if folder is None:
        return 1
    print(folder)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
