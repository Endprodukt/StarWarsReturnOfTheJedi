# Resume

GitHub: private repository Endprodukt/StarWarsReturnOfTheJedi (branch main; film sounds inside: keep it
private). Packages are attached to its releases (vX.Y.Z); videos and builds stay on the PC (.gitignore).

## Layout

- `src/` game code (C99). `sfx.c/.h`: synth bank, music, film-sample bank (`SMP_*`, `sfx_fx`,
  `sfx_vloop`). `common.c`: fireballs (1983 pictures from `fireball_rom.h`), explosions, HUD bits.
  `jedi.c`: ESB's JEDI letters (quota, modes, award animation, Jedi Force timer and its HUD).
  Levels in play order (`LEVELS[]` in `main.c`): `lvl_forest.c` (0 speeder chase, scouts' alarm),
  `lvl_space.c` (1 Battle of Endor), `lvl_walker.c` (2 shield bunker), `lvl_core.c` (3 core run,
  opens with the Death Star approach, ends the round). Ackbar's briefing between 1 and 2 is
  `ST_BRIEF` in `main.c` (portrait `draw_ackbar` in `models.c`).
- `package/` deployable files (`game.ini`, `run.sh`, `sounds/music`, `sounds/sfx`).
- `build-pcw/` Windows build (MinGW, MSYS2) with the runtime files next to `rtj.exe`.
- `tools/convert_music.py` turns `package/sounds/music/*/*.wav` into `.ogg` (removes the WAV);
  new music goes in as WAV, then this. `sfx.c` `MUS_FILE` names the `.ogg` files.
- `tools/convert_sfx.py` builds `sounds/sfx/*.ogg` from the SFX collection ([docs/SOUNDS.md](docs/SOUNDS.md)).
  Run it with `C:/Users/ocare/AppData/Local/Programs/Python/Python310/python.exe` (the only one with
  soundfile and scipy). It rewrites every file; for one new `BANK` entry, import it and process just
  that entry the same way (load, trim_lead, cut, tail_fade, normalize_loud for voices).
- `tools/extract_atst_walk.py` builds `src/atst_walk.h` (the AT-ST walk cycle) from the Maya rig in `F:/_ref/atst/animworks/`.
- `tools/extract_fireball.py` regenerates `src/fireball_rom.h` (fireball pictures and the Death
  Star circle VJBCR2) from the owner's ROM set
  (`D:/Mame/roms/starwars.zip`, merged set with `starwars1`).
- `tools/extract_esb.py` regenerates `src/esb_rom.h` (ESB star shot, Falcon mandibles) from
  `D:/Mame/roms/esb.zip`. To look at ESB itself: MAME 0.289 at `D:/Mame/mame.exe`; a Lua
  `-autoboot_script` can play it (coin pulses must be short, ~4 frames), snapshot and dump
  `:maincpu` program space 0000-3FFF (vector RAM + ROM) for an AVG interpreter.
- Reference: the 1983 game ported to C at `F:/Star Wars New/src/game` (player.c AIM, alien.c,
  aliencpu.c TGPROB, guns.c MOVAM / VWGUN, irq.c animation tables). The 1983 source itself
  (WSCPU.MAC: wave sets TSPWAV, starting places TBG, choreography tables TCH) is in the sister
  project `F:/_ref/star-wars`; `lvl_space.c`'s `CH[]` is that table verbatim (labels `L_*`).
- ESB's own code: the ESB port worktree `F:/Star Wars New/.claude/worktrees/empire-strikes-back-port-c0623b`,
  `build-esbmap/esb_main.lst` (main CPU listing; JEDI letters at R8.1:9561..97DA, quota R6.0:75AC,
  shot protection R8.1:92B4) and `esbmap.md`; its `esbrun` plays the ROMs headless.

## Build (Windows, while CMakeLists.txt is missing)

```
sh tools/build_pc.sh
```

(Git Bash; MSYS2 MinGW in `C:/msys64/mingw64`; also copies `package/sounds/sfx` and `music` to `build-pcw`.)

Cabinet (Raspberry Pi, arm64): `sh tools/build_pi.sh` (clang + lld; sysroot
`F:/Tempest 2000 Port/build/pi-sysroot`, libvectorpie from `F:/Star Wars New/build-pi`), then
`sh tools/deploy.sh` (ssh key `~/.ssh/id_ed25519_vectorpie`, pi@192.168.0.122,
`/persistent/games/rtj`; ends a running copy, starts the new one, prints run.log).

Package (`.vpk`, sdk/docs/07-packages.md): after `sh tools/build_pi.sh` run
`python tools/pack.py OUTDIR` (the SDK's vp-pack.sh loses the executable bit on Windows). The owner's packages go to the Google Drive games
folder: `G:\.shortcut-targets-by-id\1N5vPb5K46OlYJ-xtTOY6IWD4E5GqMYiS\games`. Google Drive for
desktop must be running for `G:`. Bump `version` in game.ini, or INSTALL GAMES won't offer it
over an installed copy.

## Run / test

- `build-pcw/rtj.exe modern` (film SFX) or `rtj.exe 80s`; the sound mode is set in the test menu
  only (TAB, or F2 = the SERVICE MENU function; the attract toggle on the thumb buttons is gone).
- `rtj.ini` keeps the yoke's learned rest (`yoke_center_known/x/y`, as Star Wars Enhanced's
  `swenhanced.ini`; the SDK has no centring of its own); delete the three lines to learn anew.
- ESB pictures to compare with: in WSL, from the ESB worktree, `./build-linux/esbrun --roms
  /mnt/d/Mame/roms --seconds 40 --nosound --play '3 coin 4; 5 fire 4; 7 fire 4; 9 weave 10'
  --png DIR --png-every 4` (a game with the yoke weaving; the shield gauge, transmission box,
  lasers). The 1983 port's `swvideo` finds no ROM set in `D:/Mame/roms` (wants `starwars1`).
- `test_level=N [test_round=R] [test_view=V] snap=DIR [snap_dt=S]`: the autopilot plays level N
  (0 forest, 1 space, 2 walker/bunker, 3 core) with full shields; `test_round` is the wave (waves
  1-5 give the levels rounds 1, 2, 4, 5, 6; space, bunker and core pace with `wave_pace`, one new
  thing a wave - see STATUS.md "Gentler wave ramp"), a PNG every 0.7 s (or every S
  seconds), prints the time when the level
  is won (with the difficulty and the shields the autopilot lost) and quits after the level's finish (banner and fade).
  The line also gives the JEDI count and `lines avg A max M` (segments drawn per frame: the
  cabinet's load; keep a level's max near the space level's ~4200).
- `test_calib=1`: the yoke calibration (`ST_CALIB`) with a made-up yoke (low end at -0.80)
  and scripted presses (`calib_press`): stick, REPEAT, stick, CONFIRM, buttons 2 1 4 3 (2
  pressed twice), test, CONFIRM; prints the ends and the bindings it would set and quits;
  saves nothing. About 24 s of game time: with `rec=DIR` give it a few minutes.
- Comparing with the 1983 game: the sister project's film tool, built with
  `ninja -C "F:/Star Wars New/build-pcw" swvideo` (PATH with C:/msys64/mingw64/bin), run there as
  `./swvideo.exe --roms "D:/Mame/roms/starwars.zip" --attract 2 --seconds 60 --fps 20
  --size 640x480 --every 10 --wav OUT.wav > OUT.rgb` (raw RGB24 frames, 640x480, every 0.5 s;
  the directory form of --roms finds no set).
- Headless (no window, no sound; the user wants tests run this way):
  `SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy ./rtj.exe modern test_level=N ...`; `snap=` still works.
- `test_nofire=1` with `test_level`: the autopilot does not shoot; after 40 s it prints the hits taken
  (the bare threat of a level at a difficulty; compare rounds 1 / 3 / 5).
- `snap_views=DIR`: tour of all levels × views (smoke test).
- `snap=DIR snap_dt=1` without `test_level`: snapshots of the attract cycle for ~98 s.
- `test_brief=1 [snap=DIR snap_dt=1]`: shows Ackbar's briefing alone (with 2 scouts escaped), then quits.
- `test_shuttle=1 [snap=DIR snap_dt=1]`: the Tydirium opening alone, then quits.
- `test_jedi=N` with `test_level`: N JEDI letters lit at the start (3: the level's letter
  completes the set: JEDI bonus, Force timer; 4: the Force runs at once - with `test_nofire=1`
  it prints the shots the Force made explode and the hits during it). The test line's `jedi K/Q`
  is kills / quota.
- `test_level=3` prints when the Death Star goes (for music lengths: + 5.25 s to the level's end,
  + 2.6 + 5.0 s to the next round). `tools/fit_music.py SRC DST SECONDS [FADE]` fits a piece.
- `test_over=1|2|3`: from a death on (no high score / a high score / ESB's higher-wave offer),
  prints each state with its time and music; quits at the attract or the initials (nothing is saved).
- `snap_ui=DIR` ends with the higher-wave offer (ui_14) and the roster with a JEDI KNIGHT (ui_15).
- Trailer: `rec=DIR` saves every frame (1440x1080, steady 1/30 s of game time) plus
  `frames.csv` (frame, state, score, lines); `rec_scene=1` the opening crawl ("ATARI THOUGHT THE
  FUTURE WAS RASTER. THEY THOUGHT WRONG..."), `rec_scene=2` the logo; with `test_level=N
  test_round=R` the autopilot's level. Record into WORK/crawl, WORK/logo and WORK/L<level>r<round>
  (L0r2 L1r1 L1r3 L2r2 L3r1 were used), then `python tools/make_trailer.py WORK
  trailer/rtj_trailer.mp4`: silent crawl, PMATR from the logo on, 1.5 s cuts with kills of
  each level in turn, the space and core ends last; glow added; 1920x1080, 30 fps.
- Beam cost per frame: `rec=DIR rec_vec=1` with `test_level` writes `DIR/frames.vec` (fast, no
  PNGs; per frame `[n, count]` then `count` x `int16 x0 y0 x1 y1, u8 r g b pad`). Sum the lit
  lengths plus the jumps between segments for the cabinet's load (budget ~400k at 50 Hz).
- ESB sound requests can be captured to WAV with the port's sound board (`libswcore.a`); the
  little tool was in the scratchpad (`esbsnd/cap.c`): request byte in, board audio out.
- `test_die=1` with `test_level` (best with `test_nofire=1`): one shield, not refilled; prints
  "shot down after X s" and quits (checks SHIELD GONE, the death, GAME OVER).

## Next

See [STATUS.md](STATUS.md) → Outstanding tasks.

- In 0.3.5, deployed (2026-12-15): boxes under the shield gauge (`gauge_under`, `jedi_y`),
  smaller countdown, no last-TIE bonus, destroyer turrets from the start, ESB-style JEDI award
  rays. On the cabinet; the forest award's first second is 390-446k beam units (see
  STATUS); check it there. Bump `package/game.ini` for the next package.
- Deployed now: 0.3.9 (2026-12-15): AT-ST windows up to 10 shots by range, more mines in
- Not deployed yet, in package 0.3.16 in the Drive games folder (2026-12-20): shorter village ending and AT-ST 500 (lvl_forest.c ride_off, shoot),
  the selection's bonus after the whole wave (main.c diff_bonus_due), the view's next TIE as 1983
  (lvl_space.c aim_view).
- Deployed now: 0.3.15 (2026-12-20; also in the Drive games folder): start wave no longer doubled in game_hard / W.wave
  (main.c), speeder eased (lvl_forest.c tree_p, sig_cap, enemy_fire), destroyer guns and the second
  destroyer by W.wave (lvl_space.c).
- Also new on the cabinet with 0.3.15 (from 0.3.14, which was never deployed): trunk faces per side and trunk bonus (lvl_forest.c
  draw_tunnel, tun_done), louder speeder shots, destroyer guns by the wave
  (lvl_space.c rk_sd; `test_start=W`), AT-ST side lanes and far cap (lvl_walker.c in_side_lane, side_k).
- 0.3.13 (2026-12-18): attract enemy showcase, one of six enemies per round on
  the training-manual page (main.c draw_atst_manual, MAN_*, `test_manual=1`).
- 0.3.12 (2026-12-17): the attract's demo scenes show the attract's
  whole top bar (draw_attract_top), never the game's HUD.
- 0.3.11 (2026-12-17): the attract's GAME OVER / PRESS FIRE TO START at
  the top on every page, the demo's play scenes too (main.c draw_attract_prompt).
- 0.3.10 (2026-12-17): the owner's own speeder shots and engine
  (tools/sfx_own, convert_sfx.py `OWN`, `split`, `len`), tree swishes, start from a stand,
  hollow-trunk tunnels and leaning trunks (lvl_forest.c tun_*, cell_lean), and all of
  STATUS "After 0.3.9".
  the AT-ST level, MEDIUM / HARD start at waves 3 / 5, sliding doors and slots in the
  core run from wave 4, troopers run out from cover. Before it, 0.3.8 (2026-12-15). Since 0.3.6: the yoke ignores the panel's p1_button*
  bindings (0.3.7); AT-ST windows take up to 5 shots by range, the Ewok waves only with no
  signal through, the core run's wall guns gave way to a TIE chase ahead (0.3.8).
- In 0.3.6 (2026-12-15, deployed): the core ends with 1983's exhaust-port shot
  (lvl_core.c `port_*`, `core_blow`, `port_missed`; STATUS has the numbers), no roll in the
  chamber, the music refill stops once a level is done, less ground detail in both forests.
  The AT-ST level is still ~330k beam units on average (budget ~290k): the trunks and cab.
- 1983's trench end in the source: WSMAIN.MAC PHEBS (hit/miss at 0x800 past the port),
  WSLAZR.MAC CLBLZ (the laser square +-0x200), WSGUNS.MAC FRPTGN/MVPTGN (torpedoes),
  WSOBJ.MAC PORT; the C port's base.c, guns.c ~619, laser.c ~291.
- ESB JEDI award reference frames (MAME, Lua poke of 4C80/4C7F/4C81/4C7C/4C82) were made in a
  session scratchpad (`esbjedi/`); the findings are in jedi.c's header comment.
- Headless stills at lower shields: `test_die=1` (one shield; the cap comes from the ini's
  `start_shields`, 6 here).
