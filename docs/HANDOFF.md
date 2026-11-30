# Handoff, 2026-11-25 (state updated 2026-11-30)

Where ReBushido stands after the session of 2026-11-20 to 25. The
handoff of 2026-11-20 follows; what it says of the VPS, releases and
lessons still holds unless this section says otherwise.

## The state

- **2026-11-30, resume from `tmp/status/RESUME.md`** (not committed: it
  lists eleven agent branches in worktrees, each finished or nearly,
  none yet through a whole gate, their merge order and the steps after
  the owner's restart; the per-branch notes are beside it). `origin/main`
  is `b7d2183c7`; local `main` has the UI spec (`docs/UI.md`) and three
  tool commits on top, unpushed. The owner played this day and reported
  training at 10 FPS, music stutter, flicker, 2v2 targeting and the
  custom UI's look: the branches fix the first four; the UI is the
  next large piece (`docs/UI.md`). A whole-project review is in
  `tmp/review/REVIEW.md`. The owner asked (2026-11-29) for no
  performance tuning, only large regressions caught.
- **The gate builds the provers' programs** (`port-gl`,
  `port-gl-windows`) since `cf2896ad5`: the replays' code sum had broken
  their link unseen, and the baseline store found it.
- **The lobby on the VPS is version 4** (four PCs, 2026-11-25), session
  protocol now 23 (16 the CPU for a leaver, 17 the arenas' sum, 18 the
  partners' picks, 20 the partners' voices; 19 unused; 21 to 23 in
  NETPLAY.md; none needed a lobby change). The ladder's store is schema 2 (the `settled` table),
  migrated on the VPS on 2026-11-26 with a copy kept beside it, and
  `tools/relay/disputes.py` is deployed (0 disputes open); the version 4
  source before it is `/root/rebushido-relay-src.v4-backup`. Versions 1 to 3 are kept on the VPS as
  `/root/rebushido-relay-src.v{1,2,3}-backup`; the ladder's store is
  `/var/lib/private/rebushido-relay` (daily backups). The internet test
  passed on version 4 (82 hashes alike, punch and relay). No release is
  published yet, so nothing older needs serving.

## What the session built (all merged)

- **Match rules**: Crew battle (five fighters and five weapons are the
  lives, all different; wounds kept; the session ends at the main menu;
  a between-rounds report, nothing more in the fight); wounds kept in
  Stock too, not in First to N; the battle type chosen before the first
  character select.
- **Menus**: the online pages and the settings menu in the game's look,
  its music and sounds going on; "Main Menu" and "Character Select";
  the group battle card in Shippori; the match strip replaces WINS 00.
- **Online**: rooms of several, spectators, the rotation of three,
  leaving a fight, the list's ping (ROADMAP 22); the ladder (25:
  Ed25519 identities, ranked play, Glicko-2, disputes by replay); two on
  two (24: four fighters, retargeting, four pads, CPU partners, four
  PCs as a star through the host, and each fighter a character and
  weapon of his own, the partners picked at a second grid; the CPU
  playing on for a guest of four who leaves, NETPLAY.md section 19).
- **Arenas and replays**: the stage select's arenas page in the game's
  look (ROADMAP 18); a replay exported as a film (Square on the Replays
  page, `--replay FILE --export OUT.mp4`: H.264/AAC by Windows' own
  Media Foundation, MJPEG AVI elsewhere; ROADMAP 23).
- **Looks**: the movie cleaned and made larger on the card with nothing
  learned, filling a wide screen (2026-11-30; the learned `movies-hd` is
  `movies = learned` only, not recommended) and the static art (`art`, Real-ESRGAN, the
  upscaler in `prepare/upscaler/`: MIT program, BSD-3 ncnn and weights);
  "Map 2"; Remastered Classic stages (17, both passes: all 38 dressed,
  rain and puddles on 29 and 30, smoke, motes, shafts, spray, water with
  depth, foam and flow; stage 37 by `--fight 37`); the screens no dump
  reached (11); the joints blended by dual quaternions (19, `joints =
  blended`); ROADMAP 10 (music by stage, fighters' texture pages, mod
  weapons on the select).
- **Fixes**: the group battle crash (a loading screen's ordering table
  on the stack); two bench regressions (mod pictures loaded at once for
  every sprite; the fighters' pages rekeyed every frame by writes of the
  same pixels).

## Waiting on the owner

1. **The online test** from a GitHub release (the last one, at
   3035423cd, opened a room nobody joined; the relay's log agrees).
2. **Looks to judge**: the dressing (`tmp/stages17b/`, all 38 stages
   before and after, day and night, and `closeup-*.png`); its third pass
   (`tmp/stages17c/`): the water's reflections now seen (the stream,
   the sea, the river, the floors and puddles), the foliage's shadows,
   gulls over the ship, the dock's bollards and the orange trees' trunks
   as meshes, the shafts held by the fighters. The skies, when their
   agent is merged: `tmp/skies/`. The far edge of the ground (ROADMAP
   3's leftover, `stage_edge`; PORT.md, "The far edge of the ground"):
   the land carried on past the floor on 20 stages, the sea or the river
   carried out on six, before | after in `tmp/stage-edge/` (photo mode's
   camera drawn back, and the fight's own); which stages have land and
   which none (`g_edge_kind`) is a judgement on those pictures. Its
   second pass, `tmp/stage-edge2/`: the land kept level with a higher
   floor beside it before it slopes down (no bank, no teeth), its texture
   mixed across seams instead of changing in straight lines, and the
   stages' grass carried out onto it.
3. **Fighters from the disc for all**, which the blended joints need
   but which changes their shading.
4. **The release zip** with the upscaler (62 MB) or without (29 MB, the
   art then left unenlarged).
5. The modern control layout, and `-O2` for the port.
6. **Smaller calls**: a room's result when a guest of four leaves (the
   match as played; the lobby credits the whole team, leaver too); the
   CPU takeover's wording; the arenas page (`tmp/arenapage/`: names'
   size, the preview cropped to the map's frame); films at 59.826 a
   second, from the fight's first frame, ~21 MB a 16 s fight at 1080p
   (over Discord's free 10 MB; 720p is 9.6 MB; `tmp/replay-export/`);
   four characters in 2v2 (`tmp/2v2-chars/`); the CPU taking over for a
   guest who leaves between fights; the partners' voices
   (`tmp/2v2-voices/`) and mods' pages (`tmp/2v2-mods/`); the Replays
   page (`tmp/replays-page/`); the kanabo's broadsword sounds against
   the katana's, its club lying loose, and its broadsword blow
   (`tmp/modsleft/listen/`); a mod's weapon's own place on the weapon
   scroll, and its own `weapon_id` (MODS.md, "What is not done yet").

## Next, what needs no owner

- The Gengoro freeze (2026-11-29, REBUSHIDO.md, "The Gengoro freeze"):
  fixed on the PlayStation as the sixteenth fix of Bugfixes
  (`RB_FIX_SAMPLES_OVER_PRIMS`), the port's piecewise move now the same
  code, taken there whatever the setting. A player meets it: Gengoro's
  story with the katana, the cursor's weapon, freezes about every other
  time after the last henchman under the lost bridge. Play test
  `gengoro_story_bugfixes` (about three minutes in the emulator).
- Jo's story with the broadsword on the port (2026-11-29, PORT.md, "64
  bits", "What it found"): the SIGSEGV in `snd_PlayAt` from
  `story_HenchmanShout` at fight 15 was the 64-bit port's alone. The
  original reaches the second fighter's place as a number of bytes on
  from the first fighter, which the 64-bit `Fighter` does not keep, so
  every henchman's shout was placed millions away; the port now names
  the member. The emulator and the 32-bit port play the run to its
  ending; all 102 stories (17 fighters, 6 weapons) now reach their
  endings on the 64-bit port. Play test `jo_story` (port, about 15 s).
- The budget and the HD cloth (2026-11-29, PORT.md, "The budget", "What
  was stale, and the cloth's ten milliseconds"): `port_budget.py` failed
  on the cloth with the owner's `fighters` mod, but the cloth's 10 ms was
  Mesa running the card's compute shaders on the processor; on the RTX
  3090 the processor's cloth is 0.03 to 0.11 ms and the card's 0.40. The
  dispatches' time is now `card`, the budget reads the step's thread too
  (its run-ahead rows had read only the window's), holds `run_ahead 1` to
  0 and 2 to 1, and says which mods it read. Left: the card's cloth with
  the fighters' models, 0.40 ms against 0.22 with the old hd mod (a
  distance field of the body a pose would make the walks a few reads).

- ROADMAP 28, the resync (2026-11-27, NETPLAY.md, section 21): done on
  the port, proved on desyncs made on purpose (`port_net.py resync`,
  `port_net_lobby.py` `relay-resync`, `rooms-resync`,
  `rooms-four-resync`, `win-resync`). A controller's press is Select held
  a second while parted (2026-11-28); a fight of four's state, over the
  lobby's 1 MB, goes to its spectators as the difference from the agreed
  frame's state, which they keep (320 KB of 1.06 MB). Left: Select's
  second and the three seconds tried with players. A spectator who comes
  into a fight of four after its resync (2026-11-29) is given, beside the
  difference, the fight's start whole and the fight's earlier
  differences in the lobby's 1 MB (659 KB), watches from the fight's
  start and through the resync (`rooms-four-resync-late`); only a resync
  whose start with the fight's would pass 1 MB leaves him waiting for
  the next fight. Session protocol and lobby 4 unchanged.
- ROADMAP 30, stats (2026-11-27, PORT.md and PLAYING.md, "Stats"): the
  record (`rebushido-stats.txt`) and the settings menu's Stats page are
  in, held by `tests/port/stats.c`, `tools/port_stats.py` and
  `tools/port_net.py session` (both machines' records). Since
  2026-11-29 a fight of two people at one PC keeps a line for each
  player (`player=`, version 3 of the file; the page's Whose record
  row), and a room's tournament is kept on every member's program
  (`room=1`, `you`), held by `tools/port_tournament.py`'s `people` and
  `tools/port_net_lobby.py`'s `rooms-tournament` and
  `rooms-tournament-teams`. Since 2026-11-29 (later) a team's second
  played by the third or fourth pad keeps his own line too (Player 3, 4),
  and every line of two on two is its own fighter's (his kills, the enemy
  beside him): `tools/port_stats.py`'s `teams` and `teams_cpu`. Left:
  the owner's eye on the page (`tmp/stats/`, `tmp/stats2/`, made-up
  records).
- ROADMAP 26, training (2026-11-26, PORT.md and PLAYING.md, "Training"):
  done; since 2026-11-29 the guard looks ahead (the fight run on unseen to
  see whether the blow would reach the dummy) and the hit areas draw every
  sweep and shot as the hit test makes them; and things thrown
  (2026-11-29): their steps and dirt's reach drawn as object.c tests
  them, and the guard looks ahead at a thing's flight and meets one that
  would land with an attack begun as it arrives (PORT.md, "A thing
  thrown"). Left: the owner's eye on `tmp/training/` (the pages, the input
  display, the hit areas), `tmp/training2/`, `tmp/training3/` and
  `tmp/training4/` (the sweeps, the guard's answer, things thrown).
- ROADMAP 27, the CPU's levels (2026-11-26, CPU.md): the study and the
  port's four levels are in (`cpu` setting; against the original 39%,
  47%, 61%, 65% over 288 fights, each level over the one below 67%,
  59%, 62%); the select screens' choice too
  (2026-11-27; the owner's eye on `tmp/cpu-select/`), and the port's CPU
  in two on two and for an online takeover (a memory per fighter; the
  host's level), and walking round the stage's obstacles; committing
  (2026-11-28: no more stand-offs to the clock, CPU.md "Committing"); the
  means from afar and at an edge, and the master's better choices (round
  two); the master timing its guard from the veteran's crouching steps and
  circling given up pressing hard (round three: the master over the
  veteran 64% of 864, 58% before; none of 960 fights on every stage to the
  clock, CPU.md "Round three measured"); the master timing its guard from
  the dash or blow that leads into the next of his strings, by the move
  list and by what it learned, giving it up where he is seen not to go
  on, and guarding a blow once (round four, 2026-11-29: the master over
  the veteran 68% of 864, 64% before; on all 31 stages 61% as before;
  none to the clock, CPU.md "His strings", "Round four measured"); on the
  stages with walls and heights (round five, 2026-11-30, CPU.md "Walls and
  heights", nothing of the CPU changed): the master over the veteran 64% of
  4,608 fights on the 23 stages that are not the bench's open eight, round
  four three points of it there too; the walls and heights seldom come
  between the two, the open eight are lifted by three stages, and none of
  the decisions tried for those stages (aiming at openings, far openings,
  circling, rolling aside, dodging) moved it. Left: levels learned from
  real players' replays; the owner's hands on how each level feels.
- ROADMAP 24's leftovers: four real PCs. (Partners' own voices, mods'
  pages on the second bank, the silent guest and a leave between fights
  are done, 2026-11-25: NETPLAY.md, section 19; MODS.md, "A fighter's
  pages"; the owner's ear on `tmp/2v2-voices/` and eye on
  `tmp/2v2-mods/`. A thrown thing's sounds its thrower's and a room's
  match of several fights left between them, `rooms-four-stock`, done
  2026-11-26: PORT.md, "A thrown thing's sounds"; NETPLAY.md, section
  19.)
- Replays across builds: done (a replay's lead-in from power on;
  PORT.md, "Across builds: the lead-in"), online fights' too since
  2026-11-26 (from the session's power on, *An online fight's*); a run
  begun with a fight chosen (`--fight`, 2026-11-28) and with a mod's
  weapon or arena chosen (`--weapon`, `--arena`, 2026-11-29: the choice
  in the file and held as it plays; *A run begun with a mod's weapon or
  arena chosen*); the settings menu's Bug fixes and a link cable's game
  (2026-11-29, TAKE: *What the game took that is no input*; a link
  cable's fight is now kept, its own replay). Left, by choice: a play
  test's poke ends the lead-in (a write at a blank inside a step, which
  no replay holds).
- 17's leftovers done (2026-11-26, PORT.md, "The dressing", "The fourth
  pass": foliage in the lights' cubes, a mist the fight camera sees, the
  bamboo's culms as meshes); the owner's eye on `tmp/stages17d/`.
- 18's leftovers: more than 32 arenas, arenas larger than their host's
  room, pieces; dispute tooling; the kanabo's window model.
- 10's mod weapons (2026-11-26, MODS.md, "A mod's weapon on the select
  screens", "A move joined to another file's motion"): a weapon's sounds
  and dropped weapon (format 3), its model lying loose, and
  `tools/bbm_join.py` done, the kanabo with them. Since 2026-11-29 a
  weapon's own bank of sounds (`bank =`, format 4, `sounds/KEY.se` read
  in place of the fighter's section of the pair's file;
  `tools/weapon_bank.py`; the kanabo's a stand-in made from the disc by
  `tools/weapon_kanabo.py --sounds`, the broadsword's samples four half
  tones deeper: no recording exists) and the mod's weapon in two on two
  (both of a side's fighters', its own model in each one's hand and where
  each one's lies, a partner's own bank; MODS.md, "A mod's weapon on the
  select screens"). Left: a real recording for the kanabo. With the
  owner: a place of its own on the weapon scroll (room for one more; its
  art), and whether a `weapon_id` of its own is wanted (MODS.md, "What is
  not done yet").
- The fight's first frame: the driver's first-use work moved into the
  load (PORT.md, "The fight's first frame"), ra2's first blank 25 to 13
  ms, held by the bench's `first_blank`; since 2026-11-26 the stage's mesh
  and its dressing are built while the game loads too (the cemetery's
  first blank 24 to 8 ms on a loaded machine); left: the mesh's first draw
  and the HUD's first mod textures. Bench it on a quiet machine.
- Stage 31 at night (PORT.md, "The dressing", "The mist at a sixteenth of
  the pixels"): the mist 0.48 to 0.23 ms; `dress` 95% still about 1.65 to
  1.8 on a loaded machine against the 1.5 budget, its grass alone 1.3 to
  1.36. Since 2026-11-27 the grass is drawn cheaper with its look kept
  (PORT.md, "The grass cheaper, its look kept": the squares in the
  picture alone, nearest first, depth tested before the light, each
  corner once): `dress` median 1.31 to 1.19, 95% 1.78-2.03 to 1.67-1.70
  in an A/B on a loaded machine; still over 1.5 there. What is left would
  change the look (the measured costs are in PORT.md): fewer blades or
  bends in the middle distance, or the slots' targets written less. A
  quiet bench is to say where it stands; before and after in
  `tmp/grass/`. The owner's eye on the mist at a sixteenth (the grain a
  little softer): `port_dressing.py shots --stages 31 --times night`.
- `ra1-stress`'s `settled_p99` (PORT.md, "A mod's pictures, read beside
  the game"): its worst blanks were the fight's end's mod textures and
  page keys, both cut; the 99th centile wants a quiet bench to say.

## Lessons of the session

- **`port-net-windows` under load** (2026-11-29, NETPLAY.md, section
  14, "Under load"): the gate's lost runs were bugs of the program and
  of the test. A room's feed sent a hashed frame's inputs before the
  frame's hash was final, and the hash went nowhere (spectators held 3
  of 21 under load; `rooms-win` asks 5); the feed now waits for it. A session begun from the command line opened
  its window inside the lobby's three seconds of punching and took the
  relay (`win-portmap`, 7 in 8 under load); the window now opens before
  the first hello. A step of many blanks (the boot's, a load) sent
  nothing, and a partner gave up on a slow but living PC 15 s into its
  wait (`win-window`, `win-menu`); a long step now says every 250 ms
  that it goes on (`DETAIL_BUSY`; protocol 23 and lobby 4 unchanged).
  The test started guests half a second after a host that could take
  38 s to open its window (`win-refused`), let SDL try Direct3D for a
  dummy window (18 s with the card busy), and held `win-quiet` to one
  of the host's two wordings. `rooms-four-stock-win`'s one failure (match
  2 never began) was not seen again in many runs; its failure now prints
  what each member said last.
- **`four-silent` was a race** (fixed 2026-11-26): the host's wait gave
  up on the whole session 15 s from the wait's start, the silent guest's
  handover 15 s from his last word; a word come after the wait began
  ended the session for all. The host now leaves it to the handover
  while a guest may be handed over (twice the time at most).
- **A guest of four ended short of the match's end** (fixed 2026-11-26;
  `four-silent`, `rooms-four`): the host's goodbye could come before its
  last inputs (one lost, or overtaken on a network that delays each
  datagram by its own time), and the guest ended a frame or two before
  the match was decided. The host now sends its last inputs as often as
  its goodbye, and a goodbye is taken 250 ms after it comes
  (`NETPLAY_BYE_GRACE_MS`).
- **`win-pages` was its script's race** (fixed 2026-11-26): a guest slow
  to be ready under load had the host's presses meant for the pages after
  the first session land on the lobby's Leave; the host now waits for
  the session's end (`until:message`).
- **The Windows window cases' "lobby server does not answer" was the
  program's** (fixed 2026-11-27; `win-pages`, `rooms-four-win`, `room`,
  `win-pages-four`, `win-lobby-refused` in loaded gates): a guest given
  `--join` opens its window inside its meeting with the lobby (the wait
  hook's first panel, `port_RelayMeet`), and on a loaded machine that
  took 13 to 30 s. The meeting's clock starts at 0 there, so its first
  hello waited for 250 ms of it and went only after the window; then
  `now - heard_at > 10 s` already held, and unless the server answered
  that first hello within one 5 ms poll the guest gave up, 30 ms after
  saying "Reaching" (its hello reached the server just as it left, so
  the host of four waited for it forever; since 2026-11-27 the host lets
  such a seat go after 45 s, below). A player on a busy PC would
  hit it too. Now the first hello goes at once, the give-up also needs
  forty hellos unanswered (a pass held up sends none), and a pass held
  up over a second is logged (`relay: the program was held up N ms`).
  `tools/port_net_lobby.py` waits 90 s (`CODE_SECONDS`) for a room's
  code and a window guest's refusal, as a window's host under load can
  take 30 s to open its window before it reads the code. Found beside
  it: `win-room`'s Escapes (blanks 3,200 and 3,300) came after its first
  fight was over (blank 3,193), and the leave raced the match's end; and
  100 blanks apart they were over the 3 s that make two Escapes a leave
  (`NETPLAY_LEAVE_MS`) where a loaded machine showed 25 blanks a second.
  They are at 2,700 and 2,730 now, in the fight.
- **A host waited for ever for a guest who gave up in the meeting**
  (fixed 2026-11-27; `port_net_lobby.py` `four-gives-up`, failing on
  main, passing now): the lobby had let the guest into a seat and found
  the way, he went before his first hello reached the host, and the host
  waited on, the lobby telling newcomers the room was full and then
  closing it 30 s on as a meeting done. The host now keeps the seat at
  the lobby (its hello every second) and lets it go after 45 s, waiting
  for another as after a leave in the meeting (NETPLAY.md, section 18,
  *A guest who gives up in the meeting*). No protocol change. Not tried:
  a room of several's match whose guest gives up so (its seat waits for
  another, and only he holds the match's ticket).
- **Open, no cause yet**: a gate's
  `port_net four` once found a port of 127.0.0.1 taken by another run
  ("no socket at"), passing again alone; the provers' stage counts are 66
  primitives a stage fewer than stored baselines even on the baseline's
  own code, in agents' worktrees only (the baselines of `e7da37638` and
  `cf2896ad5` have the same counts on every stage; likely the version's
  letters on the options page, `-dirty` or another hash's length).

- **The bench copies the disc-made mods** into `build/bench/mods/`
  instead of linking them (`ca10d3d4f`): on 2026-11-25 `tmp/mods/art`
  was emptied (and `stages-hd` since 11-19) by something deleting
  through a link; both were restored from the root's `mods/`. If one is
  empty, rebuild or copy it back before a bench.
- **Protocol numbers and doc sections collide** between parallel
  branches (two took protocol 10, two took NETPLAY section 17): give
  each agent its number at the brief, or renumber at the merge.
- **The bench's processor figures** catch a per-frame cost a prover
  never will (the fighters' pages): read the ra0 CPU line after any
  change to `gl_draw.c`'s upload path.
- **Agents' worktrees need links** to `cc1`, `.venv`, the disc image
  and the emulator before their gate, or its steps fail for the
  machine's sake; say so in the brief.
- **Windows reserves port ranges** at boot (`netsh int ipv4 show
  excludedportrange`): the gate's port base now passes over them
  (`befebbeb7`). Online window cases can still miss a timed press on a
  loaded machine (`room`'s leave): rerun the one case before doubting
  the change.
- **`--tap-window` took the game's own frame**, not the picture shown:
  with `frame_rate` other than `original` that frame is never shown and
  had no reflection, occlusion or bloom (fixed in this session). Any
  window picture tapped before it, at a frame rate of the display's, is
  missing the post's passes.
- **2560x1440 taps are 15 MB each**: a sweep of a few hundred filled
  the disk once this session (59 GB of raw taps in a worktree's `tmp/`);
  convert and delete as they come.
- The dressing's shots tool read the window's bytes as BGR until
  `6842ba9c3`: pictures of the first pass in `tmp/stages17/` have red
  and blue swapped.

---

# Earlier: the handoff of 2026-11-20

Where ReBushido stood after the session of 2026-11-18 to 20 (lighting,
models, menus, online, match rules, replays, releases). The standing
rules are in [`CLAUDE.md`](../CLAUDE.md) and [`AGENTS.md`](../AGENTS.md);
the plan is [`ROADMAP.md`](ROADMAP.md) (items 14 to 25 are this
session's); how to play is [`PLAYING.md`](PLAYING.md); online play is
[`NETPLAY.md`](NETPLAY.md) (sections 13 to 15); mods are
[`MODS.md`](MODS.md); how each piece works is in [`PORT.md`](PORT.md).

## The state

- `main` is pushed at `ab47df77e`; the gate passed on it (one step,
  port-update, failed on a test's menu path and passed after its fix).
  Every agent branch of the session is merged.
- **The owner's copy** at the root is `ab47df77e`, with `prepare/` (the
  first start rebuilds `mods/art` and `mods/stages-hd` from the disc,
  about 3.5 minutes; the old ones had been emptied by a cleanup on
  2026-11-19 and are gone) and `mods/fighters` (Tatsumi's geometry-only
  model, geo-01; every fighter's since 2026-11-28, made into the main
  checkout's `tmp/mods/fighters/`, for the next `tools/owner_copy.py`).
- **Releases** are the owner's, on GitHub Releases (2026-11-20): players
  and testers get builds from there; no hand-made test zips. None is
  published yet. The lobby on the VPS is version 2 (rooms of several,
  2026-11-20); keep it matching the latest published release.
- **The owner's cfg** still has `time_of_day = day` (the stage pages now
  ignore it and start at the stage's own) and `shadows` as the owner set it.

## Waiting on the owner

1. **The first real online test** with a friend, from a GitHub release
   (steps: PLAYING.md, "Playing online"; the friend needs only the US
   disc image, SLUS-00663, as .cue/.bin). Afterwards, read both
   players' `logs/`: the connection's path (direct, router port, punch,
   relay) and the round trip.
2. **The release key** is made (2026-11-20): the secret in
   `%USERPROFILE%\.rebushido-release-key\`, a copy on the VPS in
   `/root/.rebushido-release-key/` (mode 700/600), the public half in
   `config/release_public_key.txt`. Each release is `python
   tools/release_publish.py --notes NOTES.txt` (BUILD.md). Publishing is
   the owner's. The test zip of `ab47df77e` was built with `none` and
   never updates itself.
3. **Looks to judge in the game**: each time of day's colours
   (PORT.md, "The time of day"), each stage's floor reflections
   (`g_post_floors`), the stage lights placed (`tmp/stagelights/`; is
   the Kabuki eaves' band lanterns?), the font (Shippori Mincho), the
   match strip and cards (`tmp/matchrules/`), the online pages
   (`tmp/online-ui/`).
4. **Tatsumi's shoulders, knees and neck** (geo-01 left them as the
   game has them): a hand rebuild of the joints in Blender, or the
   renderer blending joints by rotation (every fighter at once).

## The VPS (the lobby, rendezvous and relay)

`ssh -i ~/.ssh/id_ed25519 root@135.181.108.74` (Git Bash; PowerShell has
no ssh). Hetzner, Ubuntu 26.04; also runs the owner's PokeBowl, an IPsec
VPN and AdGuard: leave those alone. The service is `rebushido-relay`
(systemd, DynamicUser, `/opt/rebushido-relay/`), UDP 7845, opened in
Hetzner's cloud firewall by the owner. Uninstall:
`bash /root/rebushido-relay-src/deploy.sh uninstall`. The internet test
(`wsl python3 tools/port_net_lobby.py internet --lobby
135.181.108.74:7845`) passed: punch and relay, 82 hashes alike; the
relay's own cost about 290 ms round trip from here (Helsinki).

## What the session built (all merged)

- **Lighting** (ROADMAP 14, 20): sun cascades plus a whole-stage map,
  every standing piece casting, scenery shadows on the game's own
  fighters; stage lights (mods/lights, 26 more, `times =`); fighters lit
  and shadowed by them (a twin shader program); planar floor
  reflections; AO, bloom (depth-tested), tonemap; flames held by depth;
  a time of day per stage (L1/R1 on the stage page) and night's own
  light.
- **Fighters**: the HD and Fable-remade models scrapped (archived in
  `tmp/models/archive-2026-11-19/`); geometry-only passes from the
  game's own texture (`tools/port_models/geometry.py`); the fighters'
  near plane at 16; the model viewer (`tools/model_viewer/serve.py`).
- **Menus**: ReBushido's top menu (Singleplayer, Multiplayer, Options;
  since 2026-11-30 Versus, Online Play and Tournament under Multiplayer,
  Training under Singleplayer), no boot options page, no POV, the settings menu
  grouped (`menu = original` brings the old ones back; tests use it);
  one typeface everywhere; the stage page's panel (Style, Time, Music
  L2/R2, Match Circle/Start, Arenas).
- **Gameplay**: stage select in every mode, `unlock_all`, fight music
  in every mode (`fight_music`), match rules Stock N / First to N.
- **Online**: the lobby with rooms and passwords, the ways between two
  PCs (IPv6, UPnP/NAT-PMP/PCP, punch, relay), setup codes
  (`--check-online`), refusals on screen, sessions begun and ended in
  the running program (no restart), the online pages in the game's look
  (Quick Match, Host, Browse, Join by code or address).
- **Replays**: every fight to `replays/` (~215 KB: the start state,
  inputs, hashes), a Replays page, `--replay`, `--replay-check`.
- **Releases**: `make port-release` (refuses disc-made files), the
  first-start builder of the disc-made mods (a bundled Python, byte-
  identical output), the signed auto-updater (GitHub Releases,
  Ed25519/Monocypher, install on restart with a rollback).
- **Fixes**: the rooftop crash (a call short of an argument; `make port`
  now fails on any such call), the Vs. CPU next-fight hang (a looping
  piece before a read; a hurried load that reads nothing is paced),
  hidden windows never opening the PC's sound device, `cpu_prefer` (the
  step and painters on the larger-cache CCD of an X3D, nothing
  elsewhere), the bench's held measures with 25% slack (the owner: good
  performance in general, not strict).

## Next, in the owner's order

1. Whatever the online test shows.
2. ROADMAP 22: lobbies of more than two, spectators, the rotation of
   three (A+B, B+C, C+A). It builds on the no-restart sessions.
3. ROADMAP 25: a ladder and Elo through the lobby server (replays as the
   check of a result).
4. ROADMAP 24: 2v2 (four fighters in one fight, retargeting): the
   largest; the game's fight logic is for two.
5. Smaller: the room list's ping; leaving an online fight without
   closing the window; the group battle card's names still in the
   game's letters; the game's "WINS 00" beside the match strip.

## Lessons of the session (for agents too)

- **Disk**: an agent's worktree is ~4 GB; remove each after its merge
  with `tmp/cleanup/worktrees.ps1 -Do` (it now skips locked, dirty and
  recent trees: an earlier version removed a running agent's tree). C:
  filled once and made WSL's disk read-only until `wsl --shutdown`.
- **Junctions**: never delete through one (`build/bench/mods/*` point
  at `tmp/mods/*`; something emptied `tmp/mods/art` and `stages-hd`
  that way). Remove a junction alone with `cmd /c rmdir`.
- **Sound**: a Windows run must pass `--hidden` (now forces SDL's dummy
  audio) or `--no-sound`; the environment variable alone did not stop
  the Windows build from opening the real device.
- **Merges**: parallel branches collide in `session.c` (protocol and
  MEET fields), `menu.c` (rows; tests navigate by position), the build
  lists of `tools/port_sdl_build.py`, and `gl_draw.c` (FLAG/INFO bits:
  two branches took the same bit). Check each after a merge.
- **Agents forget `python tools/format.py --check --all`**; the gate's
  format step catches it.
- **Python heredocs through the Bash tool** turn `\\n` inside C string
  literals into newlines: write such scripts with the Write tool.

---

# Earlier: the handoff of 2026-11-18

Where ReBushido stands at the end of the performance run. The standing
rules are in [`CLAUDE.md`](../CLAUDE.md) and [`AGENTS.md`](../AGENTS.md);
the plan is [`ROADMAP.md`](ROADMAP.md); how to play is
[`PLAYING.md`](PLAYING.md); online play is [`NETPLAY.md`](NETPLAY.md);
mods are [`MODS.md`](MODS.md). How each piece below works, with what was
measured and what was tried and dropped, is in [`PORT.md`](PORT.md).

**The next session is the lighting work** (the owner, 2026-11-18):
ROADMAP item 14, shadow maps for the sun first, then lights of a stage's
own that a mod can add, casting on walls, steps and the fighters
themselves. The cast shadow's jitter at rest was left to it on purpose
(item 14 lists the suspects); check it is gone when it lands.

## What there is

- `main` holds everything and is pushed; every agent branch is merged.
- **The gate** is `python tools/gate.py` (about 11 minutes: the eleven
  checks, the port's builds, port-rollback, port-net, port-budget,
  port-bench, port-pause and the 17 play tests). The play tests run with
  `--strict`: a missing emulator or a skipped test fails the gate.
- **The owner's copy** (`rebushido.exe`, `SDL2.dll`, `mods/` at the root)
  is refreshed after every verified merge (`tools/owner_copy.py`).
- **The owner's cfg** now has `vsync = on` and `fighter_models = on` (he
  asked, 2026-11-18); `run_ahead = 2`, `shadows = cast`.

## The performance run, 2026-11-18

The target (the owner): 144 a second at 2560 by 1440 on his RTX 3090 and
Ryzen 9 9950X3D, 6.94 ms a refresh, with headroom for four players online
on a large modded stage with much richer lighting and models.

**Where it ended** (`port_bench.py` at `c212be752`, a quiet machine, ms;
the window's thread draws the pictures, the step's thread runs the game):

| case | window, 95% | window, 99% after 1 s | step, 95% / 99% | picture to picture, 99% | card, 95% |
|---|---|---|---|---|---|
| ra0 | 3.78 | 4.09 | (one thread) | 4.08 | 3.19 |
| ra1 | 0.95 | 1.38 | 3.56 / 3.83 | 4.37 | 3.30 |
| ra2 | 0.79 | 1.15 | 4.66 / 5.07 | 5.51 | 3.54 |
| ra1, four fighters, the ground twice | 1.05 | 1.53 | 3.47 / 4.02 | 4.30 | 4.28 |

At the start of the day ra1 was about 28 ms of processor and 10 ms of
card a frame. No blank after a fight's first second goes over 6.94 ms in
any case; the one slow blank left is the fight's very first (16 to 18 ms,
the card's or the shadows' first use), inside the first second.

**What did it** (each a section of PORT.md):

- The software GPU paints on four threads beside the game ("The software
  GPU beside the game").
- The step itself is the first frame ahead: run-ahead 1 no longer saves
  and loads, run-ahead 2 runs one frame ahead, frames ahead mix no sound.
- The pictures between frames no longer touch video memory or hold the
  painters; the pairing of frames 1.16 to 0.3 ms; a fighter's colour
  tables no longer searched at every primitive ("The tween off video
  memory").
- The step records what the card draws and runs on a thread of its own;
  the window's thread draws the record and the pictures beside it ("The
  step on a thread of its own"). `RB_STEP_THREAD=off` restores the old
  flow.
- The refresh inside a step gets a picture of its own ("The step's
  refresh"); a hidden window keeps Windows' fine timer.
- The HD fighters on the card: two fighters 2.5 to 0.9 ms, four 1.27 ms
  ("The fighters cheap on the card").
- Earlier in the day: only changed video memory uploaded, MSAA for
  supersampling, compute skinning and cloth, state saved by pages
  written, the driver's first-thread-exit stall moved to the load, mod
  textures loaded off the drawing thread, the orange flashes (effects
  near the camera) fixed.

**What the gate holds** (`tools/port_bench.py`): the card's 95% (ra0,
ra1, ra2, stress), the window's 95% and settled 99% (ra1, ra2, stress),
ra0's processor 95%, ra1's worst settled blank, the step's 95% (ra1,
ra2), and no blank over 50 ms after the first second, fail the gate
whatever `--report-only` says. Still reported only: the fight's worst
blank including its first second, the hitches share and the picture to
picture gap. The bench takes the card lock and records the machine's
load; a loaded run warns.

**Fixed along the way:** the pause menu invisible at run_ahead 2 with the
remastered picture (now `port-pause` in the gate); Escape pauses and goes
back and never ends the program (Quit is the settings menu's last row);
the cave railing's shimmer (an in-between camera rounded to whole units);
the port-rollback flake (the build mirror copying old files back); the
quick-boot disc flake (WSL's clock stepping backwards).

**What is left of the performance work**, none of it blocking:

- The picture to picture 99% has the least room (4.4 to 5.5 ms): the
  step's end, its record and the first picture come one after another.
  Interpolating on the card (a persistent vertex buffer, a shader mixing
  two frames) and not drawing the record's own frame under the first
  picture would cut it.
- The fight's first blank: done (PORT.md, "The fight's first frame").
- A heavier made-up scene for the bench: the stress case only doubles
  the ground; four HD fighters on a large modded stage with many lights
  is what the owner's goal needs measured, and the lighting work will
  add to it.
- A backward step of WSL's clock could in principle leave an object
  stale after a source edit (BUILD.md, "Where the build runs").

## The lighting overhaul, 2026-11-18 (ROADMAP 14)

The owner: a total overhaul as a modern game would have it, still Bushido
Blade 2, the Remastered picture alone. How it works: PORT.md, "The
lighting overhaul".

- **a, the sun's shadow maps** (`shadows = map`, built in): three
  cascades of 2,048 along the stage's own shadow direction; the ground,
  the pieces and the fighters' models read them at the pixel; soft
  (PCSS), held still by whole texels and depth steps. The cast shadow's
  jitter at rest is gone with the mask. Four stages under a roof keep
  their ceiling from casting (`g_sun_stage_casts`). Fixed on the way: the
  ground's normal attribute was never enabled, so `smooth_light` never
  reached the ground. 2026-11-19: a fourth map holds the whole stage
  past 16,000 units (before, nothing past it had a sun shadow), every
  standing piece casts whether the frame drew it or not, the nested
  maps blend into each other at their edges, and the fighters drawn from
  the game's own polygons take the sun's shadows too (`FLAG_WORLD`).
  The frame's lights on those polygons came after (b). Still wanting, of
  a modern shadow stack: contact shadows (the fighters' own polygons are not in the kept
  depth), shadows of stage pieces left to the game's primitives, and the
  four roofed stages' sun.
- **b, lights with a place** (`lights = on`): the light list
  (`gl_lights.h`, filled by `gl_light_list.c` from the mods' `lights/` and
  the clash effect) per pixel on the ground, pieces and fighters, sorted
  into a world grid, the strongest four with cube shadows; a remade
  fighter's normal and ORM maps read and lit (GGX highlight from the
  sun). 2026-11-19: the fighters the game draws itself (what the owner
  plays) lit and shadowed by the list too, in a twin of the scene's
  program that only their batches use (PORT.md, "The fighters' own
  polygons"); pictures in the main checkout's `tmp/fighterlights/`.
- **c and d** (2026-11-19, `src/port/gl/gl_post.c`): reflections on the
  screen (`reflections`), ambient occlusion (`ambient_occlusion`), the
  lights' bloom (`bloom`) and a tonemap that rolls off only the light the
  frame's lights add (`tonemap`), all on; the colour buffer's alpha says
  what painted a pixel, the mesh writes its depth beside its slots. About
  0.7 ms of the card at 2560x1440 (PORT.md, "What it costs").
- **The floor's plane mirrored** (2026-11-19, the owner: the dojo's
  reflections "warped and not detailed"): the warp was the normal worked
  out from the depth, 3 to 10 degrees off by tile and in bands (the
  mesh's per-tile depth push, the half floats). Level floors now reflect
  in the stage's floor plane, mirrored on the screen by a compute shader
  at half the size (exact, steady, blurred by roughness and distance);
  the fighters the game draws itself mirrored too, their depth from the
  shadows' casters; the screen's ray kept for what is off the plane.
  The lighting's 95% 1.74 to 1.85 ms against 2.0 (PORT.md, "c.
  Reflections"). Pictures: the main checkout's `tmp/reflections2/`.
- **Left:** the light files' placing (only the parking lot's reach the
  fight in the tour); the normal map's bitangent sign on a remade model
  in a fight; the stage pass 0.2 ms above main's with c and d off; the
  stress case's card over the refresh (main's too).
- **Waits on the owner:** his own cfg says `shadows = cast`, so he sees
  the sun's maps only after setting `shadows = map` (or Shadows: Sun in
  the menu); whether a stage's own geometry should cast at all (the
  shipyard, team 1, the terraced fields and the building rooftop darken
  by a quarter to two fifths in the lower half of the picture, PORT.md);
  pictures in the main checkout's `tmp/lighting/`.

## The time of day, 2026-11-19 (ROADMAP 20)

- **In:** L1 and R1 on a stage page turn a dressed stage's time (its own,
  dawn, day, dusk, night); `time_of_day` in the cfg and the menu for the
  modes with no page; the host's online (`MEET_TIME`, protocol 6). The
  look is `src/port/gl/gl_time.c`: the sun's way and colour (the maps
  along it), the ambient, the fog laid over the mesh, a day sky, the
  game's own fighters and props relit, the bloom, the light files'
  `times` and the stage's lights brighter at night (PORT.md, "The time
  of day"). At the stage's own time nothing changes.
- **Waits on the owner:** his eye on each time's numbers (the table in
  PORT.md is judged on pictures: the main checkout's `tmp/timeofday/`,
  `sheet_stageNN.png` the five times side by side, and
  `stage_page_dusk.png` the strip); the HUD's letters over a day sky.

## What is left, in the order I would take it

1. **The lighting work** (ROADMAP 14), above; give it a budget in
   `port_bench.py` from its first commit.
2. **The owner plays this build**: the HD fighters with vsync on at
   run_ahead 2, the pause, Escape, shadows (the jitter at rest is known).
3. **Online between two real PCs.** The ways through routers are built
   and proved on one PC (NETPLAY.md, section 14: the lobby with rooms
   and passwords, IPv6, the router's mapping, hole punching, the relay;
   Windows sessions, the menu's restart and the refusals on screen, all
   in `port-net-windows`). The lobby runs on the owner's server
   (`tools/relay/README.md`); UDP 7845 still has to be let in by its
   cloud firewall before the internet test (`tools/port_net_lobby.py
   internet --lobby 135.181.108.74:7845`) and a first play with a
   friend. The players' package is `make port-release` (BUILD.md, "The
   port's package").
4. **Input lag** (ROADMAP 15): measured part by part and cut where safe
   on 2026-11-18 (`late_input`; PORT.md, "The press to the screen, part
   by part" and "The input read late"). The paced bench now counts the
   card before a made-up refresh, so its older paced numbers (0.9% of
   refreshes missed at 144) were the processor's alone: with the card,
   `run_ahead 1` at 2560x1440 and 144 a second misses 9 to 16% and its
   first picture is the second refresh after its input. Next cut: not
   drawing the record's own frame under the first picture (the
   renderer's). For the owner's screen: whether `late_input`'s
   one-in-a-hundred late first picture is ever seen, and full screen
   against a window.
5. **Faces and hands** of the HD fighters (ROADMAP 19: the pipeline and
   its checks are in, `tools/port_models/`; every fighter has had the
   geometry-only pass, 2026-11-28, pictures in the main checkout's
   `tmp/hd-fighters/`; a remade pass of the others waits on the owner);
   the chanbara, henchman and practice tints never reached in a fight.
6. **New weapons**, **2D still only upscaled**, and the older items: as
   in ROADMAP.md.

## The owner's decisions

- Release 0.1 (tagging and publishing are the owner's).
- `-O2` for the players' build: 10–35% faster, traces identical.
- Online: the draw distance (NAT and the lobby are built, section 14).
- Which of the original's bugs to fix (REBUSHIDO.md).
- A modern control layout; `READ_BLANKS` (quick loading's hold).

## Picking the work up

- New agents are Opus, in their own worktrees, up to five at once (the
  owner, 2026-11-18). Brief them with the rules of CLAUDE.md, the
  worktree's junctions (`tools\gcc-2.7.2`, `tools\sdl2-mingw`, `.venv`)
  and hardlinks of the disc, `REBUSHIDO_EMULATOR` for play tests, and a
  private `TMPDIR` for WSL builds (WSL's `/tmp` gets wiped). A junction is
  removed alone (`cmd /c rmdir LINK`), never through a recursive delete:
  one wiped the shared `.venv` on 2026-11-18.
- **Provers:** `--gpu card` while iterating (93 to 527 s), llvmpipe once
  on the final commit; compare with `--against main` against the stored
  baseline instead of re-running main.
- **After each verified merge:** `wsl bash tools/build.sh
  port-sdl-windows`, `python tools/owner_copy.py`, push; and
  `python tools/baseline.py --store` (about an hour; `--only bench` six
  minutes) so the next agents have main's numbers. The stored provers'
  records are of `5c0eead12`; the bench's of `c212be752`.
- **Timings:** only a run holding the card lock (`tools/card_lock.py`) on
  a quiet machine is a number; with several agents at work, judge by
  interleaved A/B runs. Five agents at once once put the processors at
  73% and doubled every time.
- An agent's report can go to another agent that messaged it last: ask
  it to report to the coordinator.
- If every `wsl` call fails with `E_UNEXPECTED`, `wsl --shutdown` brings
  it back (it ends every WSL process: tell the agents to rerun).
- One empty folder, `.claude/worktrees/agent-ac424a93b83bf5773`, was held
  open when the session closed; delete it.
