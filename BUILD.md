# Building Bushido Blade 2

From a clean checkout to a byte-identical `SLUS_006.63`. The build ends with

```
build/bb2.exe: OK
OK: bb2 matches!
```

when the executable it produced has the original's SHA1
(`62efab4f73f992798c43e8c730aa43baa10bb4fa`). That line is the test of the
bytes; the checks beside it are under [What is checked](#what-is-checked).

## What you need

- Linux, or Windows 10/11 with WSL 2. Ubuntu 24.04 is what the project is
  built on; the cross binutils of another release may assemble differently.
- About 300 MB of disk for the compiler and the build.
- Internet access once, to fetch the compiler's source.
- **No game files.** The build compiles the source in this repository and
  compares a SHA1. The disc image is only needed for the asset tools (below).

## Setting up

On Windows, install WSL with Ubuntu 24.04 first (`wsl --install -d
Ubuntu-24.04` from an administrator PowerShell, then create the user it asks
for), open the Ubuntu shell and go to the checkout under `/mnt/c/...`.

```bash
bash tools/setup_wsl.sh
```

It installs `build-essential`, `binutils-mipsel-linux-gnu`,
`cpp-mipsel-linux-gnu`, `python3-venv` and `git` with apt, makes a Python
virtualenv in `.venv/` with the packages in `requirements.txt`, and builds the
compiler with `tools/build_cc1.sh` (GCC 2.7.2 at a pinned commit, into
`tools/gcc-2.7.2/`; a couple of minutes). On a distribution without apt,
install the equivalents by hand and run `tools/build_cc1.sh` yourself; the
Makefile expects the binutils to be named `mipsel-linux-gnu-*`.

The assembler stand-in, maspsx, is in the repository (`tools/maspsx/`, a
modified copy) and needs nothing installed.

## Building

```bash
bash tools/build.sh check         # build what changed, check the SHA1
bash tools/build.sh clean-check   # from scratch (about a minute)
bash tools/build.sh movovl        # the movie overlay, from scratch
```

`tools/build.sh` activates the virtualenv and runs `make -j8` with the
arguments you give it, hiding the assembler's noise. From a Windows shell,
prefix the same commands with `wsl`: `wsl bash tools/build.sh check`. Inside
WSL with the virtualenv active you can also call `make` directly:

| Target | What it does |
|---|---|
| `make`, `make check` | Build what changed and compare the SHA1 with `config/bb2.sha1` |
| `make clean-check` | `make clean`, then `make check` |
| `make movovl` | Clean build of `movovl/` and its own SHA1 check (`OK: movovl matches!`) |
| `make shift` | Relink with padding inserted and fail if anything depends on where code or data is (`tools/shift_test.py`); does not touch the matching build |
| `make modern` | The game's C through the host's modern `gcc` for its warnings and analyser; fails on a serious finding that is new (`tools/modern/check.py`) |
| `make test` | Host tests of what the game's C computes ([`tests/README.md`](tests/README.md)) |
| `make checks` | Every check below, in order, with a summary (`tools/checks.sh`) |
| `make clean` | Delete `build/` (but not `build/play/`, the disc images) |
| `make rebushido`, `rebushido-disc`, `rebushido-test`, `rebushido-modern` | The ReBushido build, into `build/rebushido/`, its disc and its checks ([`docs/REBUSHIDO.md`](docs/REBUSHIDO.md)); they leave the matching build alone |
| `make quickboot`, `quickboot-disc` | A ReBushido build that boots straight into a chosen fight, into `build/quickboot/`, and its disc: a developer's tool ([`docs/REBUSHIDO.md`](docs/REBUSHIDO.md), "Booting straight into a fight") |
| `make port` | The native port without a window, `build/port/rebushido`: one of the checks ([`docs/PORT.md`](docs/PORT.md)) |
| `make port-sdl`, `port-sdl-windows` | The native port with a window, for this host and for Windows, into `build/port-sdl/linux/` and `build/port-sdl/windows/`. Not one of the checks: it needs SDL 2 ("The port with a window", below) |
| `make playtest` | The play tests: the game run by script in an emulator with no window ([`tests/play/README.md`](tests/play/README.md)). Not one of the checks: it needs your retail image and PCSX-Redux, and says what it skipped without them |

`tools/build.sh` exits with `make`'s status, so a script can rely on it.
The overlay builds 43 of Sony's library modules from `src/main/psxsdk/`, so
a change there has to pass both byte checks.

### Where the build runs

A checkout on the Windows drive (`/mnt/c/...`) builds three to five times
slower than one on WSL's own disk: every compile reads its source and its
headers through the drive's file server. So `tools/build.sh` and
`tools/gate.py`'s builds run in a copy of the sources on WSL's disk,
`~/.cache/rebushido-build/<checkout>-<hash>/`, one per checkout and
worktree (`tools/mirror.sh`), and bring `build/` back when they end. The
commands are the same and the outputs land in `build/` as before:

- in: the sources, by what changed since the last build (rsync, about two
  seconds with nothing changed; a file deleted here is deleted there);
  the virtualenv, `tools/sdl2-mingw/` and your disc image are links, the
  compiler (`tools/gcc-2.7.2/build/cc1`) a copy;
- out: what the copy built that is newer than what is here; never the
  compilers' objects, lists of inputs and dumps (`*.o`, `*.d`, `*.gimple`,
  `*.ssa`), which only the build reads, and nothing is deleted here. The
  play tests' discs (`build/play/`) are made here directly through a link,
  as large as the disc as they are;
- `make clean` through `build.sh` cleans both; a release
  (`RB_RELEASE=1`) builds in place, as it asks git whether the tree is
  clean and the copy has no `.git` (the commit's hash is given to the
  copy's build as `RB_GIT_HASH`);
- `RB_BUILD_IN_PLACE=1` builds in the checkout as before, and so does a
  checkout that is not on `/mnt/`. The gate's steps that only run what was
  built (`port-rollback`, `port-stage-select`, `port-net`,
  `port-budget`) run in place, and so do `build.sh port-rollback` and
  `build.sh port-net`. What they write (`build/rollback/`,
  `stage-select/`, `net/`, `budget/`, `bench/`, and the gate's
  `build/gate/`) is never brought back from the copy: a copy's old
  `build/rollback/` brought back by a build step that ended mid-run
  replaced the files `port-rollback` was comparing, and failed the gate
  now and then (docs/NETPLAY.md, "What failed in the gate").

WSL's wall clock steps back by itself, by tenths of a second and more,
many times a day (the Hyper-V time sync and `systemd-timesyncd` both set
it; `journalctl | grep "Time jumped backwards"`). make decides by the
files' times, so a file written just after such a step is older than one
written just before it. Where the build is told something by a file it
writes only when that changes (the commit for `version.o`, the list of
objects for the link script, quick boot's fight for `quickboot.o`), a
change removes the object and the program as well (`RB_LINKED` in the
`Makefile`), which no step of the clock can leave in place. Before this a
gate failed in the play tests on a QuickBoot-bugfixes disc made of the
QuickBoot-bugs disc's program, built a few seconds before: make had
compiled and linked nothing. `make quickboot-disc` now reads the fight
back from the disc it made (`tools/quickboot.py verify`) and fails if it
is not the one asked for.

Measured on the owner's machine (2026-11-18, other builds running beside):

| | on `/mnt/c` | in the copy, with the copying |
|---|---|---|
| `port` from nothing | 80 s | 14 s (and 2 s to copy in) |
| `port`, nothing changed | 68 s before, 23 s now* | 16 s |
| `port`, one file changed | 68 s before, 31 s now* | 14–16 s |
| `port-sdl-windows` from nothing / one file | 46 s / 53–57 s | 11 s / 8–9 s |
| `check` from nothing / one file | 14 s / 6 s | 3 s / 3 s |

\* `make port`'s checks `port_casts` and `port_order` keep gcc's dump of
each file and read it again where none of its inputs changed, and a port
build that compiled nothing links nothing and writes nothing
(`tools/port_build.py`): on the drive itself that took a no-op from 68 s
to 23 s.

## The port with a window

`make port` needs nothing more than the checks do. The port a person can
play ([`docs/PLAYING.md`](docs/PLAYING.md); [`docs/PORT.md`](docs/PORT.md),
"The window") needs SDL 2 and a C library, which nothing else here does
and no check uses. It needs **nothing of OpenGL at build time**, though
it draws the remastered picture with it: the backend looks every GL
function up through SDL as it starts ("Remastered in the window"), and
where the machine has no OpenGL 4.5 the window shows the console's own
picture and says so in its log. Both programs have 64-bit pointers; `PORT_BITS=32`
builds the 32-bit one beside each, into `build/port-sdl/linux32/` or
`windows32/`.

For Linux (and WSL), the program `build/port-sdl/linux/rebushido`:

```bash
sudo apt install libsdl2-dev
bash tools/build.sh port-sdl
```

For the 32-bit program as well:

```bash
sudo dpkg --add-architecture i386 && sudo apt update
sudo apt install lib32gcc-13-dev libsdl2-dev:i386
PORT_BITS=32 bash tools/build.sh port-sdl
```

**Do not install `gcc-multilib` for it:** on Ubuntu 24.04 it removes
`gcc-mipsel-linux-gnu`. `lib32gcc-13-dev` is the part of it that is
needed. Those two packages bring some three hundred others with them, the
32-bit libraries SDL stands on, and update a few that are installed in
both sizes.

For Windows, built with MinGW in WSL or on Linux,
`build/port-sdl/windows/rebushido.exe` with `SDL2.dll` beside it:

```bash
sudo apt install gcc-mingw-w64-x86-64 gcc-mingw-w64-i686
mkdir -p tools/sdl2-mingw
curl -L -o /tmp/SDL2-mingw.tar.gz \
    https://github.com/libsdl-org/SDL/releases/download/release-2.32.10/SDL2-devel-2.32.10-mingw.tar.gz
tar -xzf /tmp/SDL2-mingw.tar.gz -C tools/sdl2-mingw
bash tools/build.sh port-sdl-windows
```

That file is SDL's own development package for MinGW, from the SDL
project's releases: 13,892,870 bytes, SHA-256
`83a5d74012311edc3c0d40ea6faecbe57ad692aa033fa5dc273cc937e3938ff2`. It
holds a half for each size, `x86_64-w64-mingw32/` and
`i686-w64-mingw32/`, and each build takes its own. Any
SDL 2 from 2.0.18 on will do (SDL 3 is another library). `tools/sdl2-mingw/`
is ignored by git; `SDL2_MINGW=/path/to/SDL2-2.x.y` names another place, and
`build/sdl2-mingw/` is looked in as well (`make clean` empties that one).
Nothing of SDL is in this repository.

`python3 tools/port_sdl_build.py --host [--windows] [--bits N]` says
whether the machine can build it, and what is missing if not.

### The port's package

What a player on Windows is given, a zip of the program with nothing of
the game in it:

```bash
bash tools/build.sh port-release                 # a trial
bash tools/build.sh port-release RB_RELEASE=1    # a release: a clean tree, no -dev
```

`make port-release` (`tools/port_release.py`) builds `port-sdl-windows`
and writes `build/release/ReBushido-PC-<version>-<commit>.zip` and its
`.sha256`; `<version>` is `RB_VERSION_NUMBER` of `include/rebushido.h`.
The zip's one folder of that name holds `rebushido.exe`, `SDL2.dll`,
`rebushido.exe.sym`, `mods/` (the shipped mods: `english`, `ui`,
`lights`, `arena-courtyard`), `README.txt` for players (from
`tools/port_release_readme.txt`, whose online part is one block between
rules, to be revised as online play grows), `LICENSE.txt`, `NOTICE.txt`
and `licenses/` (SDL 2's, the fonts' OFL, stb's), and `prepare/`, what
makes the mods of the player's own disc at the first start
([`docs/MODS.md`](docs/MODS.md), "Made from your disc"):
`tools/port_prepare_bundle.py` takes CPython, numpy and Pillow from
Windows' own Python as it is installed here (WSL runs `python.exe` to
find it, or `RB_WINDOWS_PYTHON=FOLDER` names it; it must import numpy and
Pillow, the versions the developer tools' `build` steps run on), with
their licences in `prepare/licenses/`, and the tools from the
repository; the packager writes `prepare/plans/` from the program's
`.sym` (`tools/port_prepare.py`, `plans`). It is about 18 MB of the zip's
28.

The proof that a package makes the same bytes as the developer tools, on
Windows with the disc, the GL prover built from the same commit
(`python3 tools/port_gl_build.py` in WSL) and a package made of it:

```
python tools/port_prepare_prove.py      # the newest zip of build/release/
```

It unpacks the zip into `build/prepare-prove/`, runs its `rebushido.exe
--prepare-only` with SDL's dummy drivers and no Python on PATH, makes the
three mods again with the developer tools, and compares every file.

It refuses a stale build (`build/port-sdl/windows/git_hash.txt` not
HEAD, or a program that does not say that commit), a program that asks
for a DLL a player's Windows has not, and anything disc-derived or not
its own: every file of `mods/` must be the bytes of `src/port/mods/` (as
git tracks it) or of the arena compiled from `tools/arenas/`; a mod
folder made from a disc (`art`, `stages-hd`, `hd`, anything of
`tmp/mods/`), a disc image, card, `rebushido.cfg`, log or screenshot is
refused, and so is any file it did not write itself (a mod or a dump left
in `prepare/`, a `prepare-work/`).
`python3 tools/port_release.py --self-test` (and the test
`rebushido/port_release`) plants each of those in a copy of a package
and checks that it is refused. Nothing of `build/release/` is committed;
publishing is the owner's.

The zip also holds `package-files.txt` (every other file's SHA-256, size
and path: what the updater takes away when a newer version no longer has
a file) and `licenses/Monocypher-LICENCE.txt`.

### Publishing a release

The program updates itself from the repository's GitHub releases
([`docs/PORT.md`](docs/PORT.md), "Updates"): it holds each release's
`update-manifest.txt` to a signature made with the **release key**, an
Ed25519 key whose public half is built into it from
`config/release_public_key.txt`. Until that file has a key (it says
`none`) the program never updates itself and `make port-release
RB_RELEASE=1` refuses to make a release.

Once, on the owner's PC (Windows' own Python):

```
python tools/release_sign.py --generate
```

It makes the key pair in `%USERPROFILE%\.rebushido-release-key\`
(`--key-dir` for another place outside the repository; it refuses one
inside it and never writes over a key): `secret.txt` and `public.txt`.
Put the public half it prints into `config/release_public_key.txt` in
place of `none` and commit that file; keep a private copy of the folder
(a password manager, a USB stick). The secret half is never committed or
copied into the repository. Lose it and the programs already out can no
longer be updated by themselves (the players download the next release
by hand); a new key means a new `config/release_public_key.txt`, which
only programs built after it trust.

Each release, from a clean tree at the commit to release, with the
notes the players see before they update, a line each (120 bytes at
most):

```
python tools/release_publish.py --notes NOTES.txt [--beta]
```

It builds `make port-release RB_RELEASE=1`, writes
`build/release/update-manifest.txt` (the version, the commit, the zip's
size and SHA-256, every file's, the notes, the updater version the
program must have) and its signature `update-manifest.txt.sig`, checks
the signature with the key of the config, and runs `gh release create
v<version>` with the zip, its `.sha256`, the manifest and the signature
(`--beta`: a prerelease, which only `update_channel = beta` takes). Bump
`RB_VERSION_NUMBER` first: the program installs only a version after its
own. `--dry-run` does all but `gh` and prints the command; `--dry-run
--trial` packs a trial and signs it with a key made for the run alone
(`build/release/dry-run-key/`), for trying the whole of it anywhere.

`python tools/release_sign.py --verify build/release/update-manifest.txt`
holds a manifest to the config's key; `--self-test` holds the signing to
RFC 8032's cases.

The updater's own tests, on Windows after `make port-sdl-windows`, with
the disc and no network (a server of the test's on 127.0.0.1 and a key
of its own, which only a trial build takes):

```
python tools/port_update_test.py         # about three minutes
```

Its cases: up to date; a newer release downloaded, checked, put in place
and started with the player's files intact; a bad signature, a bad zip
hash, a bad file hash and a truncated download refused; no server and a
server that never answers (the game plays as ever); a new program that
cannot start rolled back; `updates = off` asking nothing.

## The remastered renderer, with nothing shown

The port's remastered picture ([`docs/PORT.md`](docs/PORT.md),
"Remastered") is drawn by a graphics card, and it is proved by a
program that uses no window and no display at all: it takes an OpenGL
4.5 core context from EGL's surfaceless platform and draws into a
framebuffer object, so a machine with no card draws it with Mesa's
software driver. Built for Windows it takes its context from SDL on a
window never shown, and draws on the card (below).

```bash
python3 tools/port_gl_build.py                  # build/port-gl/rebushido-gl
python3 tools/port_gl_prove.py --image "Bushido Blade 2 (USA).cue"
# the pictures it draws between the game's frames (docs/PORT.md,
# "More pictures a second"), into build/fps/
python3 tools/port_fps_prove.py --image "Bushido Blade 2 (USA).cue"
# the stage's ground drawn as one mesh, against the game's own tiles,
# stage by stage (docs/PORT.md, "The ground as one mesh"), into
# build/stagemesh/: the verdict a stage keeps the mesh by is
# build/stagemesh/verdict.txt
python3 tools/port_stage_prove.py --image "Bushido Blade 2 (USA).cue"
```

On Ubuntu it needs `lib32gcc-13-dev` and 32-bit EGL (`libegl-dev:i386`),
which the window's own packages bring; `mesa-libgallium` is the software
driver. No check uses it, and nothing of it is in `make port` or in the
build with a window. `python3 tools/port_gl_build.py --host` says
whether the machine can build it. Run in Linux, the provers set
`LIBGL_ALWAYS_SOFTWARE=1` for the program themselves.

The same provers run on Windows on the machine's own graphics card, with
a window that is never shown and no sound (`--gpu card`, the default
when they are run by Windows' Python): the prover built for Windows with
SDL's context in place of EGL's, from what the window's Windows build
needs (MinGW, SDL 2's MinGW package).

```bash
wsl bash tools/build.sh port-gl-windows         # build/port-gl/windows/rebushido-gl.exe
python tools/port_gl_prove.py                    # on the card (Windows' Python)
python tools/port_fps_prove.py
python tools/port_stage_prove.py
python3 tools/port_gl_prove.py --gpu card        # the same from WSL
```

They are several times faster there; what may legitimately differ from
llvmpipe, and why the provers hold it all the same, is in
[`docs/PORT.md`](docs/PORT.md), "The provers on a graphics card".
llvmpipe stays the reference wherever a number has to be exact and the
same on every machine.

### A stored baseline

Running the provers on `main` only to have something to compare with
costs 15 minutes on the card and an hour on llvmpipe. After each
verified merge into `main`, the coordinator stores main's measurements
once, from Windows' Python in the main checkout:

```bash
python tools/baseline.py --store     # every prover on llvmpipe and on the card, and the bench
python tools/baseline.py --list      # what is stored
```

It builds both provers and the window, runs the bench alone, then the
llvmpipe provers (in WSL) beside the card's (about an hour, the
llvmpipe stage prover being most of it), each lane's runs in a folder of
its own (`build/baseline-runs/<gpu>/`: two provers side by side with the
same `--out` would write over each other's pictures and logs, which
holds for any two runs at once), and keeps what each measured --
its numbers, its verdicts, a hash of each trace and of each picture it
wrote -- in the main checkout's `build/baseline/<commit>/<prover>-<gpu>.json`
with each run's log beside it; the bench keeps its numbers in
`build/bench/<commit>/` as before. Any checkout then holds a run to it:

```bash
python tools/port_gl_prove.py --against main              # on the card
python3 tools/port_fps_prove.py --gpu llvmpipe --against main --quick
python tools/port_stage_prove.py --stages 3,9 --against main
python tools/port_bench.py --case ra1 --against main
```

`--against REV` takes REV's record or that of its nearest ancestor that
has one, and says which. Before anything runs it stops with 2 if the
prover's own code (each module of `tools/` it imports but
`playtest.py`, `card_lock.py` and `baseline.py`, and the plans'
`tests/play/*.toml` it runs) is not what
measured the baseline, or if the run is asked for with other options
(scale, phases, effects...): a stale baseline is never trusted, and the
answer is to store it again or to run both commits. After the run it
prints each measure that differs, plan by plan or stage by stage, or
`no difference`; the times are not compared. Fewer plans or stages, or
`--quick`, compare what was run. What differs does not change the
prover's own exit status. A change to the measuring code in
`src/port/gl/` shows as a difference, not as a stale baseline.
(The stage prover's `--against tiles|nodepth` is now `--other`; the old
spelling is still taken.)

## What is checked

GitHub Actions runs eleven checks on every push and pull request
(`.github/workflows/build.yml`), each a step of its own, and one that fails
does not stop the rest: `decomp`'s seven, on the source with every switch of
ReBushido off, three for the ReBushido build, and one for the native port.
All of them locally, in the same order, with a summary at the end (about
three and a half minutes):

```bash
bash tools/build.sh checks        # or `make checks`; from Windows, `wsl bash tools/build.sh checks`
```

| Check | Command | Fails when |
|---|---|---|
| Counts | `python3 tools/count.py --check` | a `FAKE` note or a `goto` in the source and its row in `docs/FAKES.md` disagree |
| Lint | `python3 tools/lint.py --check` | a file has more of something on `docs/STYLE.md`'s checklist than `tools/lint_baseline.tsv` |
| Modern | `make modern` | the host's `gcc` reports something of a serious kind (a read of something never set, an index past an array) that `tools/modern/baseline.tsv` does not have |
| Tests | `make test` | a function of the game's no longer computes what it did ([`tests/README.md`](tests/README.md)) |
| The game | `make check` | the executable's SHA1 is not the original's |
| The overlay | `make movovl` | the movie overlay's SHA1 is not the original's |
| Shift | `make shift` | something depends on where code or data is |
| ReBushido, the build | `make rebushido` | the ReBushido build does not compile, link or fit ([`docs/REBUSHIDO.md`](docs/REBUSHIDO.md)) |
| ReBushido, tests | `make rebushido-test` | a host test fails with ReBushido's master switch on; the native port's C is built and tested in this run ([`docs/PORT.md`](docs/PORT.md)) |
| ReBushido, modern | `make rebushido-modern` | the host's `gcc` finds something serious and new with the master switch on, the port's C included |
| The port | `make port` | the native port does not link, with 64-bit pointers or with 32-bit ones: a name the game's C uses is defined nowhere, one of the port's own files has a warning, or a number is made a pointer without `ADDR()`; or a structure is laid out otherwise in one of the two programs or on the PlayStation and `config/port_layout.txt` does not name it; or the port has a place where the order an expression is evaluated in may matter that `config/port_order.txt` does not have, or a call that leaves out an argument the function is defined with ([`docs/PORT.md`](docs/PORT.md), "64 bits", "What the PlayStation's compiler decided") |

The first four and the last three need no build of the game and nothing but `python3` and the
host's `gcc`: no virtualenv, no 32-bit packages (`-m32` is used, but nothing
is linked against a library). CI has no disc, so there two of the thirteen
tests are skipped, saying so, and two more do the part that needs none; with
the disc in the checkout all thirteen run. `make modern`'s baseline is gcc
13.3's (Ubuntu 24.04's, which CI runs on too); under another gcc it says so,
since another analyser finds other things. `make rebushido-modern` reads
the window's and the renderer's files too (`src/port/window/`,
`src/port/gl/`), as the host's 64-bit C with SDL 2's and EGL's headers
(`libsdl2-dev`, `libegl-dev`). Not checked by CI: anything that
needs the game running, and the source's layout
(`python tools/format.py --check --all`, which needs clang-format from
`requirements.txt`).

After the eleven, CI builds what players run, none of it run there (no
disc, no card): the window's program for Linux (`make port-sdl`) and for
Windows (`make port-sdl-windows`), the renderer's prover for both
(`tools/port_gl_build.py`, `make port-gl-windows`), and the players'
package (`tools/port_release.py --no-build`), kept as the run's artifact
`rebushido-pc`. What the Windows build and the package take from others
(SDL 2's MinGW package, CPython for Windows with numpy and Pillow, the
upscaler) `tools/ci_windows_deps.py` fetches, each held to its SHA-256,
at the versions of the owner's PC. Run by hand from the Actions page
with `release` ticked, the package is a release's (`RB_RELEASE=1`). It
is never signed there: the release key stays on the owner's PC, and
`tools/release_publish.py` signs what is published ("Publishing a
release"). These builds are not checks of `tools/checks.sh`: the gate
makes them as steps of its own.

## The gate

What a change to `main` passes before it is pushed: the eleven checks,
the window's two builds, the play tests' discs, the layout, the port's
rollback self-test, ReBushido's main menu walked (`tools/port_top_tour.py`:
its pages, every row, and where each way back lands; docs/PORT.md,
"ReBushido's main menu"), `port-net` (`tools/port_net.py all`; and from
Windows `port-net-windows`, below), the renderer's prover
(`tools/port_gl_prove.py --quick`: port_game, on the card from Windows
and on llvmpipe elsewhere; it fails on the traces, the share of the
picture at scale 1 over its ceiling, the flat screens' blocks and the
fighters), the window's pages and their sound (`tools/port_menus_test.py`:
the settings menu and the online pages beside the running game, the
game's music and menu sounds held by the WAV, and a paused fight's
replay with them; docs/PORT.md, "The window's pages in the game's
look"), the window's budget
(`tools/port_budget.py`: a fight's processor time, both threads', with
`run_ahead` 0, 1 and 2, with the owner's mods and the fighters' models;
docs/PORT.md, "The budget"), the bench on the graphics card (`tools/bench_ab.py`, over
`tools/port_bench.py`: the Windows build at 2560 by 1440 on the PC's own card,
the processor's and the card's time of a fight held to 144 pictures a
second; docs/PORT.md, "Measuring on the card"; in the gate both it and
the budget are held to the last push measured beside them, "The bench
against the last push", and skip themselves where there is no card, as
in CI), the pause menu on the card at every run-ahead
(`tools/port_pause_prove.py`; docs/PORT.md, "The pause and the frames
ahead"; it skips itself where there is no card) and the play tests. One
command runs
it all, from Windows or inside WSL, each step as soon as the steps whose
outputs it reads have passed and side by side with the others:

```bash
python tools/gate.py                 # every step, and a summary
python tools/gate.py --owner --push  # then the owner's copy (tools/owner_copy.py) and git push
python tools/gate.py --changed main  # only the play tests the change reaches (tests/play/README.md)
python tools/gate.py --list          # the steps and what each waits for
```

A step that could test nothing on this machine (no disc, no card, not
Windows: `port-bench`, `port-pause`, `port-budget`, `port-update`,
`port-rollback`, `port-net` and its lobby cases) says `skipped: ...` and
exits 3, which the summary shows as `skipped` (`by itself: it tested
nothing here`), never `ok`, and counts (`24 ok, 3 skipped`); a step left
out with `--skip` is `skipped` too. With `--owner` a skipped step fails
the gate, and no owner's copy is made: that comes only from a gate that
ran every step.

`port-net` plays every case on the 64-bit program and on the 32-bit
one only rollback and the first session (`BOTH_SIZES` of
`tools/port_net.py`), where a size's mistake in the game's state would
show as hashes that differ; `make port` already holds the two sizes'
layouts, casts and orders to each other. `tools/port_net.py all
--all-sizes` (`make port-net PORT_NET_SIZES=--all-sizes`) plays every
case on both, for a change to the port's state or to its pointers.

The checks are read from `tools/checks.sh`, so the list is CI's. What
each step waits for is `WAITS` in `tools/gate.py`: a step waits for the
steps it reads and for any that write where it writes (the relink and
the GTE probe for the matching build; the quick-boot discs for
`make rebushido`, which compiles into `build/quickboot/` too; the
ReBushido host tests for the probe, which builds three of them). The
headers several builds write (`build/modern/include/`,
`build/port/include/`) are written whole and only when they change, so
that builds side by side never read one half written. `port-net` takes
144 UDP ports of 127.0.0.1 from a base chosen by the checkout's path (one
of forty-five, 400 apart (the lobby's Windows cases take about 350), passing over one whose ports, or port-net-windows'
and the lobby cases' below it, meet a range Windows has reserved:
`netsh int ipv4 show excludedportrange`, where a bind fails with
WinError 10013)
(`--net-base`), so that two checkouts' gates do not meet, and its lobby
cases (`tools/port_net_lobby.py headless`: the lobby server of
`tools/relay/` run here, and two programs meeting through it by every
way, docs/NETPLAY.md, section 14) 80 more, 20000 below that base;
`port-net-windows` (`python tools/port_net_lobby.py windows`, from
Windows' Python alone, after `port-sdl-windows`) runs the same between
the Windows programs, with the window's: a session, the Play online
page's restart by `_spawnv`, a room hosted and browsed from the page,
the router's port mapped by a fake router, and every refusal said on the
screen, about a minute and a half, 38000 below the base (9000 to 26999
over the forty-five bases: under the lobby cases' 27000 to 44999, and
under Windows' dynamic ports, 49152 up, which any program's socket of the
moment may hold; a precaution, not a proven cause of the room cases'
flakes of 2026-12-03, which ran 10000 below). Every window
program these start has `--hidden` (SDL's dummy sound device whatever
the environment says), SDL's dummy video and every controller backend
off; the harnesses refuse to start one otherwise and fail a run whose
log names another sound driver; the play tests
run four at once (`-j`) and with `--strict`: a checkout with no emulator
or disc, or a test skipped, fails the gate rather than passing it with no
play test run (`REBUSHIDO_EMULATOR` names the emulator from a worktree). The builds and checks run in the copy on WSL's
disk ("Where the build runs"), each bringing `build/` back as it ends, so
the play tests and the steps that run the programs (`IN_PLACE`) find them
here. The sources are copied into that copy once, by the gate's first
step (`mirror`, `tools/mirror.sh in`), and every step that builds waits
for it and builds there without copying them again
(`RB_MIRROR_SYNCED=1`): one copying a step had the steps queue behind
one another's on the copy's lock, a pure Python check three minutes in
the gate. Each step's output is `build/gate/<step>.log`
and the summary `build/gate/summary.txt`; after the first failure no step
is started, those running finish, and the summary says which were not
run. `port-budget`, `port-bench` and `port-pause` run last, one after
the other, with nothing beside them (`ALONE`).

`ALONE` keeps one gate's steps apart; other checkouts' runs are kept
off the machine by **the lock on the card** (`tools/card_lock.py`), which
every checkout shares: the file `rebushido-card.lock` in the main
checkout's git folder, opened by Windows (from WSL by a Windows
PowerShell the run keeps alive), so that it is let go of however a run
ends, a crash too. `port_bench.py` and `port_budget.py` hold it alone
for the whole of their timing; the picture provers (`port_gl_prove.py`,
`port_fps_prove.py`, `port_stage_prove.py`, either `--gpu`: llvmpipe
keeps every processor busy) hold it beside one another. A run that has
to wait prints `card-lock: ... waits for the graphics card` and starts
when it is free; `python tools/card_lock.py` says who would wait now.
What takes no lock (play tests, builds, an agent's own window) still
loads the machine: the bench keeps, beside each case's numbers, the
programs of ours it saw running in Windows and in WSL and the share of
the processors busy while it ran (`load` in `results.json`), and warns
that the numbers are not to be trusted when another was running or more
than `LOAD_BUSY_MAX` per cent were busy. A bench that failed with that
warning is run again on a quiet machine before it is believed.

The bench alone, from Windows' Python on the PC with the card, after
`wsl bash tools/build.sh port-sdl-windows`:

```bash
python tools/port_bench.py                      # every case, a report
python tools/port_bench.py --case ra1           # one case (ra0 ra1 ra2 ra1-plain ra1-stress)
python tools/port_bench.py --budget             # the gate's cases against the limits
python tools/port_bench.py --case ra1 --against main   # and against main's numbers
```

Its runs are in `build/bench/runs/<case>/` (each with `profile.txt`,
which `tools/port_profile.py` reads), and every result is kept by commit
in the main checkout's `build/bench/<commit>/results.json`, so that a
worktree compares itself to `main` without running `main` again. With
`--budget`, a blank of a fight over 50 ms after its first second (a
stall), and a measure that is met (`MET_LIMITS`: the card's 95th centile
with `run_ahead` 0, 1 and 2), fail even with `--report-only`
(docs/PORT.md, "Measuring on the card"). `RB_PROFILE_CPU=1` counts the
window's thread's own processor time (on Windows its cycles, read at the
time-stamp counter's rate: for comparing two runs, not the clock), which
other programs taking the processor do not lengthen.

The stall hunter, the same way: long sessions through the menus and
fights on six stages, every blank over 25 ms named with the functions
the window's thread was in (docs/PORT.md, "Stalls"):

```bash
python tools/port_stalls.py                     # every session; build/stalls/report.txt
python tools/port_stalls.py --session game      # one (--list: the sessions)
python tools/port_stalls.py --reuse             # the runs already made, read again
```

### The bench against the last push

The owner's PC is never quiet (the owner plays while agents work), and on
it the bench's absolute limits (`LIMITS`, `MET_LIMITS` of
`tools/port_bench.py`) and the budget's (`tools/port_budget.py`) are over
whatever the code: the paced run's missed refreshes at 20 to 29 per cent
against 15, and `run_ahead 1 over 0` at 2.33 ms against 2.0, on a commit
the last push measured the same beside it. So the gate's `port-bench`
and `port-budget` hold this checkout's window to the last push's,
measured in the same run on the same machine, turn about, and fail only
where it is worse past the noise measured on one program against
itself; the absolute limits are printed as warnings, which fail nothing.

- `bench-ref` (`tools/bench_ref.py origin/main`, from the gate's start,
  beside the other steps) writes the last push out of git (`git
  archive`) into `build/ref/<commit>/`, links the main checkout's
  toolchain into it, and builds its window there, Windows' and Linux's,
  once a commit (stamps beside them; another commit's copy is removed
  first). Where the checkout is `origin/main` itself, unchanged (a gate
  run again after its push), it is held to the commit before.
- `port-bench` (`tools/bench_ab.py origin/main`) runs every case of the
  budget with both programs, one after the other, the order turned
  about each case and each round (ABBA), three rounds: 54 runs, about
  35 minutes. A load only adds time, so each side's measure is its
  least of three. The verdict is held on the measures that stay put
  under load: the medians of the step's thread, the window's thread and
  the card, and the step's 95th centile (`VERDICT`). A measure fails
  where this checkout's least over the last push's, all the cases
  together (their ratios' geometric mean), is over x1.10 (the card
  x1.15), or in one case over x1.35 (the window's thread x1.40, the
  card x1.45) and by more than a floor in milliseconds; and the gate
  fails where this checkout has more than two runs more with a stall
  over 50 ms. Training's card is left out (it moved by 48 per cent on
  one program). The tails (95th and 99th centiles, the worst blanks,
  the hitches, the paced run's lag and missed refreshes) are printed
  beside the last push's and not held: on one program they moved by
  half again to six times. Two guards keep stutter one can feel a
  failure (the owner's rule: it is a regression). On a loaded machine,
  a gross stutter against the last push in the same run: a case's
  `step_p99` over x1.60 and 1.5 ms more, or the paced run's missed
  refreshes over x1.75 and 10 points more (`TAIL_GUARD`; on one
  program the least of three within x1.09 and x1.03, single runs within
  x1.36 and, on 2026-12-03, x1.72). On a quiet machine (every run under
  6 per cent of the processors busy and nothing else of ours running,
  `QUIET_BUSY`), the budget's met limits and stalls fail as `port_bench.py
  --budget --report-only` failed them before (`MET_LIMITS` past
  `MET_SLACK`, `HARD_LIMITS`), on the median of this checkout's three
  runs. Every run's numbers are kept in
  `build/bench/ab-runs/<time>.json`.
- `port-budget` (`tools/budget_ab.py origin/main`, in WSL) runs the
  budget, `run_ahead` 0, 1 and 2, for both programs turn about, three
  rounds, and holds the mean of each time check to the last push's plus
  the larger of a fifth of it and 1 ms (0.10 for the ratio); the counts
  (the cloth kept out a frame, the colour tables), which the load does
  not move, keep their limits.

The margins were set on 2026-12-03, 8 to 15 per cent of the processors
busy with the owner's game on the card: `--self` measures this
checkout's program against itself (all the bench's cases together
within 5 per cent, the card 8; one case within 17, the card 22; the
budget's means within 0.5 ms, its single runs of `run_ahead 1 over 0`
from 0.92 to 2.30 ms). Proved the same night: the pushed 0dea1d7a1
against ea6e630f2 passes (every measure all together within x0.98 to
x1.01), and the same build with a 1 ms sleep in the step's thread fails
(the step x1.41 all together, and in six cases alone); the budget of
0dea1d7a1 against ea6e630f2 passes (within 0.4 ms), and a Linux build
with a 1 ms busy wait in each step fails it (`run_ahead 1 over 0` 2.22
against 1.13 ms, `run_ahead 2 / 0` 1.53 against 1.39; a sleep does not
move the budget, which counts processor time, and is the bench's to
find). A regression of
the step of a third of a millisecond fails; the bench's tails do not
fail the gate any more, so a stall or a slow card is seen in the
warnings and the printed tails, and a regression of the tails alone
(not of the medians) by the eye on them.

```bash
python tools/bench_ab.py                         # this checkout against origin/main
python tools/bench_ab.py ea6e630f2 --case ra1    # against a commit, one case
python tools/bench_ab.py --self --rounds 3       # against itself: the noise
python3 tools/budget_ab.py --self                # the budget's, in WSL
python tools/bench_ref.py origin/main            # the reference's builds alone
```

## How a file is built

```
src/**/*.c  ->  mipsel-linux-gnu-cpp  ->  cc1 (GCC 2.7.2)  ->  maspsx  ->  mipsel-linux-gnu-as  ->  .o
```

- **cc1** is the compiler proper, built from source
  ([`docs/COMPILER.md`](docs/COMPILER.md)). The flags are in the `Makefile`;
  `-mel` and `-msoft-float` must stay.
- **maspsx** rewrites the compiler's assembly the way Sony's assembler, ASPSX
  2.34, would have assembled it (how `div`, `lb` and loads from a symbol
  expand, what is reached through `$gp`).
- Every file of the game is compiled with a small-data threshold of 8
  (`-G8`). A handful of files need different flags, and the `Makefile` lists
  them by name: `PSYQ_LIBRARY_FILES` (Sony's library code, no small data),
  `DATA_ONLY_NO_SDATA_FILES` (the game's data files, the same), `ASM_FILES`
  (the three files of hand-written assembly), `NOWARN_FILES`. A file that is renamed or split
  must take its entries along; the build stops if a list names a file that is
  not there.
- Functions that were assembly in the original are included from
  `asm/funcs/<name>.s` by `INCLUDE_ASM` in the C file that owns them.
- `asm/header.s` is assembled as it is.
- A global with no initialiser gets a section of its own in its object,
  `.gnu.linkonce.b.<name>` (maspsx `--comm-own-sections`), and `bb2.ld` lists
  those sections in the original's order. **A new one needs a line there**;
  without it the link fails with "defined in discarded section". The order
  is the original linker's, which goes by the variable's name, and the
  section's alignment is that linker's too, by the variable's size
  (`docs/FAKES.md`, "The zeroed variables").
- A string constant of eight bytes or fewer is small data too (maspsx moves
  it there, as Sony's compiler did), and at `-G8` the compiler writes all of
  a file's other strings before its jump tables. So a string in the code is
  written as a literal where it is used.
- A `static` with no initialiser needs no line: it is in its file's `.sbss`
  (eight bytes or fewer) or `.bss`, in the order the file declares it. So the
  order in which a file declares its `static`s is part of the match.

The objects are linked with `mipsel-linux-gnu-ld -T bb2.ld -T config/named_syms.txt`.
`bb2.ld` lists every object once per section, in the original's order, and is
maintained by hand: adding, renaming or splitting a source file means editing
it; no tool writes it, and nothing regenerates the listings in `asm/funcs/`.
(The ReBushido build links by a script written from `bb2.ld`, and a file of
`src/rebushido/` needs no line in either: [`docs/REBUSHIDO.md`](docs/REBUSHIDO.md),
"How it links".)
`objcopy` takes the image out of the ELF and `tools/make_psexe.py` puts the
0x800-byte PS-X EXE header in front of it.

## Line endings

Every build file (`*.c`, `*.h`, `*.s`, `Makefile`, `*.ld`, the `.txt` files
the build reads, `*.sh`) must have LF line endings. The GNU tools do not
complain about CRLF; they produce wrong output or strange errors.
`.gitattributes` keeps a checkout right (`config/` included), but a Windows editor or a Windows
Python script writing in text mode will put CRLF back. `python3
tools/normalize_lf.py <file>...` repairs a file.

## The disc, for the asset tools

The inspectors and repackers in `tools/` (see
[`docs/formats/README.md`](docs/formats/README.md)) work on the files of the
disc. With your own image of the North American release (`Bushido Blade 2
(USA).bin` and `.cue`, one MODE2/2352 track) in the checkout:

```bash
python3 tools/extract_iso.py "Bushido Blade 2 (USA).bin" disc
```

writes the disc's files under `disc/`: `SLUS_006.63`, `STR/MOVOVL.EXE` and the
asset folders. `disc/SLUS_006.63` should have the SHA1 above. Everything under
`disc/`, and any `*.bin` / `*.cue`, is ignored by git. `tools/repack_tim.py`
and `tools/inspect_tim.py --png` also need Pillow (in `requirements.txt`).

`tools/build_disc.py` goes the other way: the original image plus a rebuilt
executable and replaced files makes a new image.

## When it does not work

| What you see | Why | What to do |
|---|---|---|
| `MISMATCH: bb2 does not match` on an untouched checkout | A different binutils release, or a compiler not built by `tools/build_cc1.sh` | Check `mipsel-linux-gnu-as --version` (2.42 on Ubuntu 24.04); move `tools/gcc-2.7.2` away and rebuild it with `tools/build_cc1.sh` |
| `MISMATCH` after an edit | The edit changed the generated code | `python3 tools/objdiff.py <old>.o <new>.o` names the functions whose code changed, against a copy of the object kept from a matching build; [`docs/MATCHING.md`](docs/MATCHING.md), "The loop" |
| `tools/gcc-2.7.2/build/cc1: No such file` | The compiler is not built | `bash tools/build_cc1.sh` |
| `mipsel-linux-gnu-as: not found` | The cross binutils are not installed | `sudo apt-get install binutils-mipsel-linux-gnu cpp-mipsel-linux-gnu` |
| `.venv/bin/activate: No such file` | No virtualenv | `python3 -m venv .venv && .venv/bin/pip install -r requirements.txt` |
| Odd assembler errors, or wrong bytes, after editing from Windows | CRLF line endings | `python3 tools/normalize_lf.py <file>` |
| `Failed to start the systemd user session` from `wsl` | Nothing; WSL prints it | Ignore it |
| A `.sh` fails with `required file not found` | CRLF in the script | `python3 tools/normalize_lf.py tools/*.sh` |
