# Status

Star Wars: Return of the Jedi in Atari color-vector style, for the VectorPie SDK. Four waves in the
film's order: Endor speeder chase (74-Z bike), Battle of Endor (Falcon), then Admiral Ackbar's
briefing, the shield bunker (captured AT-ST), and the Death Star core run (Falcon), whose Death
Star explosion ends a round.
Three views (ORIGINAL / COCKPIT / EXTERIOR), two sound modes (80s synth / modern).

## Current state

- Gameplay, views and music work.
- **Modern sound mode uses film sound effects**: 100 OGG samples in `sounds/sfx/` (guns, enemy fire,
  engines interior/exterior by view, walker footfalls, fly-bys, explosions, hits).
  See [docs/SOUNDS.md](docs/SOUNDS.md). The 80s mode is unchanged.
- **Music** about 10 dB quieter and no longer clipping (per-track gains measured, `MUS_GAIN_*` in
  `src/sfx.c`). `rtj.ini` has `music_volume` / `effects_volume` (0-100); the cabinet menu's MUSIC /
  SOUND VOLUME are applied on top by the SDK. 2026-12-03: all music a further ~7.5 dB down
  (`MUS_LEVEL` 0.42 then; "far too loud" by the user; since raised step by step, 1.20 on 2026-12-10). No silence in a level any
  more: when a track ends during play, the level's opening track and its mid jingle take turns
  (`G.level_track`, `G.refill_n` in `main.c`); the mid jingle also starts early if the opening one
  ended first. Not checked by ear.
- **Mix levelled** (2026-12-03, user: voices unintelligible in the speeder level, far too loud in
  space; "same level and same ratio in every mission"). Measured, not judged by ear:
  - Voices and creature calls: `tools/convert_sfx.py` now brings every take to the same loudness
    (-18 dB, 90th percentile of 0.2 s RMS, soft-limited) instead of the same peak; before they lay
    10 dB apart (Lando -6.5, Luke/Leia -16). All spoken ids have gain 1.00 in `SMP_DEF`, creatures
    0.80; `VOICE_LEVEL` in `sfx.c` moves them all at once.
  - Music: every modern track's loud passages at about -22 dB before `MUS_LEVEL`. The speeder chase
    cut was 10 dB over that by a wrong measurement (gain 1.93 -> 0.55): that drowned the voices.
  - The music ducks to 40 % while a voice plays (`sfx_duck_update`, every frame).
  - Speeder engine loop 0.35 -> 0.28, as the other vehicles'.
- **Briefing / difficulty-select music** (modern mode; user WAVs, 2.5 s fade-out at the end):
  `MUS_BRIEF` = `PMBRF.wav` (25 s) through Ackbar's briefing and the fleet's jump; `MUS_SELECT` = `PMSEL.wav` (18 s, looped) on the difficulty select. The 80s mode keeps its
  jingles. A new track fades the old one out over 0.6 s.
- **Bonus sounds** (modern mode): R2-D2 instead of the coin/tick synth - `r2_tick` blips for the
  bonus count (every 0.16 s), `r2_bonus` chatter for a bonus won (no-escape, all turrets, all
  turbolasers, difficulty bonus, extra shield). Takes picked by length, not by ear - swap in
  `BANK` if one sounds wrong. Coin-in and menu sounds are unchanged.
- **Fireballs are the 1983 ones** (all levels): the pictures come from the original ROM
  (`src/fireball_rom.h`, made by `tools/extract_fireball.py`): six red jagged rays in four frames,
  tip fuses in cycling colors, purple burst when shot, white glow on the shields when hit.
- **Wave 2 (Battle of Endor) rebuilt after the 1983 space wave** (`src/lvl_space.c`, from the
  Star Wars Enhanced port's `player.c`, `alien.c`, `aliencpu.c`, `guns.c`):
  ship not steered, view turns by itself to the first live TIE (AIM), yoke only moves the sight,
  hit rolls the ship; three enemies at a time.
  **TIEs and Darth Vader are the 1983 drones since 2026-12-06** (user: "the green ones exactly as
  in the first game, the red one exactly as Darth Vader"; TIEs were much too close / behaved
  differently). From WSCPU.MAC (sister project `F:/_ref/star-wars`) and the port's `aliencpu.c`:
  the wave sets (TSPWAV A1-A6 by wave, groups 1A-1D / 2A-2D / RTH / 2Z, the last group repeats),
  starting places 248 m ahead in 8 m steps facing us, the choreography tables (CT / UNTIL / IF /
  GOTO / GOSUB SPLIT, exact CHOPDO semantics, CT timers, flags AS AV AG PN PM PS PV AH R1 R2),
  twirls 4.48 deg and moves 2 / 4 m per 1983 frame, T0 chase with roll, T9, the clamp to +-250 m,
  TGPROB firing exactly (frame mask, random byte vs. prob, shots in flight; not glowing, not T9,
  over 32 m, on our screen and within the sight's reach). Logic runs at 15 Hz (`T83`), drawn
  interpolated. The red one (`kind 2`, interceptor model) flies Vader's program but, unlike
  1983's Vader, is shot down like the others (owner, 2026-12-06), 200 points; TIEs burst into
  pieces of their own color (green / red).
  The AIM now follows the TIE all round, as 1983 (was: only within ~30 deg of the route), since
  the TIEs break past and turn back; PH_TURN waits up to 6 s for the view to come round.
  Headless: TIEs 30-130 m off, the tracked one on the screen almost all the TIE fight.
  Size on the screen checked against the 1983 math box (2026-12-06, user: still too far off):
  1983 PERS is screen = 512 Y/X (90 deg across), the 1983 TIE 936 units high = 7.3 m, so
  U83 = 1/128 is right; but our view was ~100 deg across and the 1983 picture (1020 x 1212 words
  on a 4:3 tube) is stretched 1.58x sideways. Now the TIE fight uses focal 2740 (`FOCAL_TIES`,
  90 deg; easing back to 2300 as the view turns ahead) and the TIE / Vader models are drawn
  1.25x (`TIE_SC` 1.75, `INT_SC` 1.9; hit radii likewise) for the 1983 stretch.
  Flight re-audited 1:1 (2026-12-06, user: TIEs "flew out of me"): the routes were right, 1983
  flies them through the player too, but S2VW only draws (and lets you hit) a ship whose centre
  is 0.25 m or more in front of the eye and inside the 90 deg cone (|Y| < X, |Z| < X): `seen83`
  (draw, `s_shoot`, `s_target`, PV). PV and the fire test now from the Falcon's eye (`eye_cam`),
  not the external view's camera; T9 aims 32 m in front (sign was wrong); NWASHP runs the first
  CHOPDO at once and one slot a frame is filled after the ships move; CPURET exact (to the middle
  only while a high byte is >= 9, gone when X runs out and centred); clamp -0x7D00 / 0x7CFF;
  AIM proportional as 1983 (R = 96 Y/X to 127 per axis, 4.99 deg/frame at 156, full inside 8 m,
  still capped at `AIM_RATE`); the fight lasts 420 frames (28 s), the first wave 25.4 s.
  Kept by choice: the TIE models 1.25x, so a close pass sweeps more of the screen.
  In the external view ships still pass through the Falcon model (1983 has no such view).
  Not ported: Vader's speech ("I have you now", no samples).
  Firing by the TGPROB table (shots in flight 1,1,2,3,4,5,6 by wave); fireballs relative to the
  ship, 1/8 nearer per game frame. Then the view turns ahead and the Falcon runs along an
  Imperial-II Star Destroyer (to scale, 1,600 m) ~60 m over its deck; turrets turn, elevate,
  charge and fire. Two destroyers from wave 2. At the end, as in 1983, the view turns to the
  World in meters, all ships to scale. The cockpit/mandible overlay follows only the sight,
  smoothly. The wave ends after the last destroyer; the Death Star approach now opens the core run.
- **Explosions** (all enemies, `boom_*` in `common.c`): core flash, jagged fireball glowing white →
  yellow → orange → own color, 2-4 delayed secondary blasts, spark streaks, tumbling plates,
  shockwave from size 3.
- **Speeder chase: scouts report, as ESB's probots** (`lvl_forest.c`): a scout bike that is not shot
  down within 12 s (8.8 s at the top difficulty) breaks away, weaving, with a red beacon blinking
  over it; if it reaches the fog it has radioed the Empire. As in ESB's first wave: a transmission
  bar of 4 segments in the HUD band fills one per escape, with ESB-style messages ("PARTIAL
  TRANSMISSION SENT TO EMPIRE", "IMPERIAL PATROLS SEARCHING FOR REBELS", "SHIELD BUNKER GARRISON
  ALERTED", "FULL TRANSMISSION SENT TO EMPIRE"), and "SHOOT N SCOUTS FOR BONUS" shows while none
  got away. None escaped: bonus 5000 × round at the end. Escapes are kept in `W.alarm` and put more
  troops at the shield bunker (squads, waves, walkers) and a warning into Ackbar's briefing.
- **Speeder chase ending**: when the wave is done nothing spawns, fires or hurts any more; bikes
  behind fall back, bikes ahead turn off into the trees; the view rolls to a halt while our bike
  speeds up and swerves off to the right out of the picture (every view shows it as a 3D model),
  then the banner. (The bunker ending of the speeder chase is gone; the bunker is level 3 now.)
- **Fleet hyperspace intro voices** (`step_fleet` in `main.c`): from 0 s a quiet bed of engines
  (`fleet_eng`, 30 %: Falcon, X-wing, Y-wing and GR-75 engines layered by `convert_sfx.py`'s
  `mix` option, 4.9 s, faded in and out), Ackbar "May the Force be with us."
  at 1.2 s (over before the jump at 4.2 s); the jump sound `hyper_in` (Hyperspace Enter 1F)
  from 2.55 s, its peak on the fleet's jump, `hyper_out` (Exit 3A) on the cut to Endor at 6.2 s;
  the Falcon / X-wing flyby whooshes that stood in for the jump are gone. Wedge at 6.55 s, Ackbar "It's a trap!" at 8.25 s
  (ends just before 9.6 s). Lando's "All wings, report in" no longer plays here; it opens the
  space battle (it played twice before). Not yet listened to in the game; other takes in
  `Vehicles/Hyperspace` (Enter 1A-3C, Exit 1-7, Start) can replace them in `convert_sfx.py`.
- **Fleet drops out of lightspeed as in the film** (`fleet_emerge` in `main.c`): at Endor each ship
  appears on its own (the three capital ships from 6.25 s, the Falcon 6.50 s, the fighters from
  6.56 s), comes in fast from behind along its course and brakes hard onto its place, while its
  cyan-white light streak brakes slower and is drawn in after it (0.55 s); a white flash where it
  drops out. Checked on still frames only, not in motion.
- **AT-ST walk cycle** (`draw_walker` in `models.c`, table `src/atst_walk.h`): the motion of
  every AT-ST (enemies, ours in the bunker level, the manual pages) comes from the walk scene of
  the Maya rig "Star Wars AT-ST Rig" (Animworks, `F:/_ref/atst/animworks/`), read without Maya
  by `tools/extract_atst_walk.py` (IFF FOR8 parser, Hermite curves): a 60-frame cycle (2 s at
  30 fps) - each foot's place along the course relative to the body (the rig walks on a
  treadmill: the foot control less ctl_SRT's travel), its lift and toe dip, the body's bob,
  sideways sway over the standing foot, roll and pitch. Our ESB-style legs and model stay; only
  the motion is taken, scaled by the track width (rig feet +-387, ours +-0.96): stride -1.03..
  +1.56, lift 0.48, bob 0.34, sway +-0.4 (before: stride +-0.8, lift 0.3, bob 0.12). Roll and
  pitch at 60 % (stiffer). Re-phased so ph = 0 / pi are the footfalls, as the levels' step sounds.
- **Admiral Ackbar's briefing** (`ST_BRIEF` in `main.c`, `draw_ackbar` in `models.c`): after the
  space battle's tally, as ESB shows Darth Vader between waves: Ackbar as a vector portrait (our
  own drawing: domed Mon Calamari head, bulging eyes that blink, a mouth that moves while he
  speaks, white admiral's tunic) on a viewscreen, his film lines ("The Death Star does have a
  strong defense...", "The forest moon of Endor."), the orders typed in below (shield, Endor,
  take the AT-ST to the bunker and destroy its generators), and a red warning if scouts got away.
  10.5 s, fire skips after 2 s. Then the bunker level's intro.
- **Level 3: the shield bunker** (`lvl_walker.c`, rebuilt): the captured AT-ST walks a forest trail
  (300 m, +30 m a step of difficulty); enemy AT-STs are the main foes (red gun port = one shot,
  body 3-5 hits, as in the speeder chase), squads of stormtroopers (`draw_trooper`: heavy rifle or
  an E-Web on its tripod, kneeling) wait along the trail and fire, a few bikes race past. At the
  end a clearing with the Endor bunker and three shield generator towers (`draw_shield_gen`: pylon,
  dish, blue beam into the sky; flickers and sparks as it is shot up; 5-8 hits): waves of troopers
  run out of the bunker's gate and spread out, walkers step out of the trees and hold at range.
  The third tower down: the bunker blows up (several blasts, shock rings, troops caught in it,
  ruin) and Ackbar's "The shield is down!", then the level's end.
- **Core run opens with the Death Star approach** (moved from the space wave): stars rushing past,
  the DS-II growing until it fills the view, a shaft's mouth opening on its surface, then into the
  shaft (4.6 s, no firing).
- A scout trooper's bike shot down: 1 in 5 a Wilhelm scream (modern mode).
- **Falcon ORIGINAL view** (`draw_falcon_view` in `models.c`): The Empire Strikes Back's own
  mandibles, from its vector ROM (34A4 left, 34FA right; found in a vector RAM dump of ESB running
  in MAME during its TIE fighter wave), placed as ESB places them, plus some extra detail in the
  same style (panel ribs, plating seam, tip faces, raised boxes, deck vents). Cockpit view's
  peeking tips are hull grey.
- **AT-ST shots are ESB's star shot** (forest and walker waves): the six-pointed star in three turning
  pictures from the ESB vector ROM (3A28/3A82/3AE4, `src/esb_rom.h` by `tools/extract_esb.py`),
  **red** as ESB colors it in play (COLOR 64FF before the call, seen in vector RAM dumps of ESB
  running in MAME: the walkers fire it). Shot down: six stars in a turning hexagon (3B3E..3BB0),
  purple, fading; on the shields the same in white. Any fireball fired with `SMP_ATST_GUN` flies as one.
- All ROM pictures (fireballs, star shots) now keep the original screen's proportions (255 x 303
  units, factor 303/255 across); before, the fireballs were drawn ~37 % too narrow.
- **Difficulty over the waves, as the 1983 game does it** (`game_hard`, `level_round` in `main.c`):
  wave difficulty `W.hard` = wave number + game difficulty, at most 15; the game difficulty grows
  after each wave by a bump that itself grows 1, 2, 3, 4 (only below wave 5, against "ringers").
  From wave 1: 0, 2, 5, 9, 14, 15... The three start planets are the 1983 starting waves 1, 3, 5.
  The space wave reads `W.hard` for the TGPROB row itself; the other levels get a round 1..6 from
  it (aggression: fire rates, enemy counts, flight times) while amounts (kills needed, shaft and
  trail length, reactor/generator hits) grow only a little and are capped. Enemy shots in flight
  at once are limited by the difficulty (`W.fb_max`: 2, 2, 3, 4, 5, 6, 7...), as the 1983 game's
  "guns allowed". TIEs fire when the player sees them (C_PV), whichever way they fly, as in 1983 (C_AS, their
  sights, steers only their aim; corrected 2026-12-05).
- **Speeder chase AT-STs**: a shot into the red gun port destroys one at once (ESB's training page:
  "destroy AT-ST walker by shooting laser at gun port"); elsewhere it takes 3 hits (4 / 5 at higher
  difficulty). How many body hits ESB itself needs could not be pinned down (MAME RAM forensics
  inconclusive); 3-5 is our choice. The autopilot aims at the gun port.
- **Wave 4 (core run)** (`src/lvl_core.c`): the thumb buttons (button 2 / 3: left Alt / Space)
  roll the Falcon about its axis; in ORIGINAL/COCKPIT the view rolls with it, in EXTERIOR the model
  does; the yoke stays screen-relative. Collision uses the Falcon's rolled outline (4 m span,
  0.9 m thick). New blockades: slots at 0 / 90 / ±45 degrees (no longer turning, owner 2026-12-07) passable only
  rolled to their angle, cross-shaped openings, tubes (entry and exit walls, fly centered). Walls
  with holes occlude exactly (ray-split quads). The autopilot rolls too.
- **Core run finale**: chamber blows up, then from outside our Death Star II model shrinks as in
  the 1983 DX1 phase, and the **1983 Death Star explosion** plays exactly (WSXPLD: its four parts,
  counts and AVG scale arithmetic, the ROM circle VJBCR2 in `fireball_rom.h`, 20.5 frames/s),
  with the film's DS-II explosion sound; then the Millennium Falcon flies out of it toward us
  (flyby sound), and only then the level's finish.
  2026-12-12 (owner: the Falcon's flight a little longer, just past us when the points come;
  NOT DEPLOYED): `FAL_TIME` 3.4 -> 5.0 s; the level is cleared `FAL_PASS` 1.6 s before it is
  past (the blast is over at 2.85 s), so it goes by in ST_FINISH just as the picture fades
  (full to 1.35 s, out by 2.5 s) and the tally comes at 2.6 s. The tally now starts 0.3 s
  earlier after the blast than before (cleared at 3.4 s instead of 3.7 s); PMDSX not heard.
  Stills: the Falcon large going by, then about 1 s of fade to the tally.
- **Attract mode** after the 1983 game and ESB (`PAGES[]` in `main.c`): roster (fades) → logo flying
  in from far away (ESB) + green perspective story crawl (own wording) → demo → REBEL SCORING (ESB
  list, rows come up one by one, a star marks enemies that shoot back) → demo → FLIGHT INSTRUCTIONS
  (red title, green numbered lines typed in as in 1983) → demo → yoke manual → AT-ST gun-port page →
  demo. Text pages fade in and out (`page_fade`, `color2_scale`). Boot shows the logo first, game
  over and initials go to the roster. The AT-ST page's old 3D scoring half was dropped (the scoring
  page replaces it).
- **Character voices** (2026-12-03, modern sound mode only): `sfx_say` in `sfx.c` plays one line at
  a time with a pause after it. Speeder: Luke and Leia; space and core: Lando, Nien Nunb, Wedge;
  AT-ST: Chewbacca and the Ewoks (horns, war cries, whoops, cheering after the bunker blows), Lando's
  "The shield is still up!" at the bunker. The full table is in `docs/SOUNDS.md`. The collection has
  no Return of the Jedi speeder-chase lines from Luke, so his lines are general ones.
  Also: Wedge on TIE kills; on a hit (40 %) Lando / Ackbar / Red Four in the Falcon, Luke / Leia
  on the bike, Chewie in the AT-ST; C-3PO / the Emperor on game over with a high score, the
  Emperor / Vader / Han without one (`ST_OVER` now 5.6 s so the line finishes). Two Emperor
  lines ("You will be destroyed.", "Young fool… Only now, at the end…") come as WAVs cut by the
  user, saved in the collection's `Film Quotes/Sith/Emperor Palpatine/`; loudness within the others'.
- **Speeder chase music** (2026-12-03, modern sound mode): `MUS_CHASE` =
  `sounds/music/modern/PMSPD.wav`, the film score's chase cue cut from a user-supplied MP3 at its
  loud entry (44.22 s) to the end (40 s, 1.5 s fade-out), gain 1.93 to match PM4TH. It plays for
  the whole level (no mid-wave jingle there). The level lasts at most 32 s (`FOREST_TIME`) + 7 s
  village ending = 39 s, so the music just covers it. The 80s mode keeps PM4TH + mid jingle.
- **Ewok village** (2026-12-03): the speeder chase ends in a clearing of tree houses
  (`draw_village` in `lvl_forest.c`: five great trees, ring platforms with round huts, rope
  bridges, ladders, lamps, a camp fire). The camera glides to a stop (`cam_v` decays at 0.55/s),
  looks up, Ewok horns and cheers; the ending is 7 s, so the level takes ~3 s longer (28 → 31 s).
  No forest trees inside the clearing (`VIL_R`), no enemy walkers drawn there.

- **2026-12-04 round of fixes (user list)**, built and tested headless; deployed to the
  cabinet 2026-12-05:
  - Speeder level, step from wave 1 to 2 softer: fire/spawn pace uses `rk` (wave 2 counts 1.4),
    wave 2 keeps two scouts at once and two walkers, `NT[]` turrets 2 in wave 2.
  - Ewok village ending: no tree (or bush) ever between camera and village: a widening lane from
    the camera's spot at the ride's end (`vil_cz0`) to the clearing (`cell_tree`, `cell_scrub`).
  - Green horizon strip no longer shows through the trees: `MAX_CUTS` in `v3d.c` 64 -> 256 (a
    line crossing more trunks/crowns than that let the rest through).
  - Speeder undergrowth: bushes and scrub (`cell_scrub`, kinds 2/3) besides the ferns; from
    wave 2 fallen trunks lie across the way (`cell_log`, kind 4; hit when flying under 2.1 m,
    pull up or steer round; denser each wave, none on the last 40 m).
  - Space: Star Destroyer LOD (`M_CRUISER_LO`: silhouette, tiers, bridge, domes; full plating
    and `M_CRUISER_DETAIL` only nearer than 440 model units x scale); 150 stars instead of 90.
    Lines per frame avg 2440 -> ~2100, max 4168 -> ~3400.
  - Core run: Falcon engine louder (0.30 -> 0.48) and a little higher.
  - Bunker: time 25 s (-1.5 s a wave, min 19), a big countdown over the view ("SECONDS TO BLOW
    THE BUNKER", red and blinking under 10), TIME BONUS 250 per second left when the last
    generator falls.
  - AT-ST trail: a solid hedge of bushes beyond the trees on both sides (|x| 52-56, 93-97 at the
    bunker clearing), small bushes among the trees (`draw_bush` in `models.c`, shared with the
    speeder level).

- **Attract crawl** (2026-12-04, user): the story lines rise in from under the bottom edge as in
  the film (`CRAWL_IN`, twice as fast until in) instead of appearing out of nothing, in the
  film's yellow; the title page is 528 banner frames (25.8 s) so the last line still leaves.
- **Ground dots** (speeder and AT-ST) strewn like stars instead of a grid (`ground_dots_ex(..., 1)` in
  `common.c`: per-cell jitter fixed to the ground, a quarter of the cells empty, brightness
  varied); the AT-ST trail the same.

- **No mission card any more** (2026-12-04, user: built as ESB): the "WAVE n-m / title / goal"
  screen (`ST_INTRO`, `draw_mission_intro`, the intro jingles) is gone. After the difficulty
  select, after Ackbar, after the fleet's jump and after a wave's tally the wave starts at once
  (`start_mission()` in `main.c`); the instructions are in the difficulty select's manuals.

- **JEDI letters exactly as ESB** (2026-12-04, `src/jedi.c`; worked out from the ESB main CPU
  listing in the ESB port's `build-esbmap/esb_main.lst`, the ROM's message and score tables and
  emulator runs; notes and frames in the session scratchpad, not kept):
  - Each level has a quota of its targets (forest scouts and AT-STs, space TIEs, bunker
    troopers, scouts and AT-STs): shot down, 5,000 and a letter. Quota set once per game from
    the starting wave (1: 6, 2: 8, 3: 10, later wave + 8), +1 for a level each time its letter
    is won. The core is ESB's asteroid field: the letter for coming through (at the reactor).
  - After the quota the starred enemies score 10 X for the rest of that level only.
  - Operator option GAME OPTIONS > JEDI LETTERS (`jedi_letters` in the ini; ESB's 10D):
    LEVEL ONLY / LEVEL (letter fixed: forest J, space E, bunker D, core I; a lit letter still
    pays) / INCREMENT ONLY / INCREMENT (next letter in order; the factory default).
  - Sounds (ESB R8.1:95AF, requests captured from the emulated sound board, 2026-12-05): the
    third letter plays request 14, a 3.6 s speech line - Vader's "The Force is with you, young
    Skywalker, but you are not a Jedi yet" by length and place (`vader_force`, 3.7 s); any other
    letter request 07, a 1 s line not identified (R2's bonus plays); all four also request 2A, a
    6 s POKEY tune (R2's bonus a little higher plays). Reference captures (not kept in the
    project): scratchpad `esbsnd/esb_07.wav`, `esb_14.wav`, `esb_2A.wav`.
  - All four: JEDI BONUS 20,000 and (not the ONLY modes) the Jedi Force timer: 448 units, 1.75 / 2.0 / 2.25 a frame for the 1st / 2nd /
    3rd+ set at ESB_FPS 13 (about 20 / 17 / 15 s). While it runs, and during a letter's
    animation, enemy shots that reach us explode on their own (3, star shot 7). Collisions
    (trees, walls, mines, friendly fire) still hurt. The letters then go out, a new set begins.
  - Display: the four letters in ESB's outline font in the top-right corner instead of the
    wave once one is lit (lit ones cycling colours, the rest dim blue); the targets left under
    them and the status line "SHOOT n SCOUTS FOR BONUS" / "SURVIVE TO EARN NEXT JEDI LETTER" /
    "5,000 POINTS AND JEDI LETTER AWARDED"; a letter: the word JEDI big in the middle, the new
    letter shrinking into its slot along dim rays from the corner (48 frames, 3.7 s), the award
    in yellow under the score; the Force: a big JEDI in a box at the top instead of the shield
    gauge, its top and bottom edges the timer, blinking (and an alarm) near the end, the Shield
    Deactivate sound at the end. `test_jedi=N` starts a test with N letters lit (4: the Force).
  - Lasers: cycling colours while the Force or a letter's animation runs (RA.0:B7A5).
  - The Force's timer waits through cut scenes and a level's coast-out (`W.cinematic`,
    `W.finishing`), 2026-12-05: the set is mostly completed at the core's reactor, and the
    finale (9.9 s) and coast-out (2.6 s) used 12.5 of its 19.7 s before; now it carries whole
    into the next round's speeder chase. ESB too gives one letter per phase (R8.0:9037 etc.:
    the phase's quota counts down, at 0 one letter), four phases a wave, the asteroid field
    (our core) last, so its set is also mostly done at a wave's end and the Force covers the
    next wave's start; ESB has no cut scene there.
  - Shot protection tested (`test_jedi=4 test_nofire=1`, rounds 3, levels 0-2): 19.7 s of Force,
    6 / 14 / 27 shots exploded, 0 hits during it.
  - Higher start waves (ESB R6.0:72B1, 7468, 69B0..6B55; `game_end`, `ST_CONTINUE` in main.c): a
    round's end notes the next round and the score; at the game's end, if the JEDI bonus was won,
    that is the offer. An offer of wave 4+ shows "YOU MAY START YOUR NEXT GAME ON WAVE n /
    BONUS x" for 19.7 s (256 ESB frames); aim at the rank plaque and fire (a credit) to start
    there; the bonus (the score then) comes at the first tally ("BONUS FOR CONTINUED PLAY").
    The offer stays from game to game until a countdown runs out; a game without the JEDI bonus
    cannot raise it ("YOU MUST EARN JEDI BONUS TO START AT HIGHER WAVES"; died in its first
    round: "YOU MUST COMPLETE ADVANCED WAVE AND EARN JEDI BONUS ..."). Kept in memory only, as
    ESB. Our "wave" is a round of four levels; ESB gives the bonus after the whole start wave,
    here (as the difficulty bonus already did) at the first level's tally.
  - JEDI KNIGHT: a high score made in a game with the JEDI bonus gets ESB's badge (slanted blue
    plate, cyan hatching) before its rank, legend "JEDI KNIGHT" under the roster (ESB marks bit 7
    of the first initial, RA.1:E363). Stored in `save/jedi_knights.txt` beside the SDK's table
    (name and score); RESET HIGH SCORES clears both.
  - Changing JEDI LETTERS in the menu resets the high scores when the menu is closed (ESB resets
    them on a change of its options 4-6, which include this mode: R6.1:787A -> RA.1:E3E8); a
    message says so. ESB also resets on its difficulty options - not done here.
  - `test_over=1/2/3` (no high score / a high score / the higher-wave offer) prints the states
    after the death with times: death 2.0 s, Obi-Wan, Ben's theme at 5.9 s, attract 13.3 s;
    initials at 5.9 s; offer screen 13.3 s to 33.0 s.
  - ESB's frame rate varies with load, so the seconds are approximate.

- **Opening: the shuttle Tydirium through the blockade** (`ST_SHUTTLE`, `begin_shuttle` /
  `step_shuttle` / `draw_shuttle_scene` in `main.c`, 11.5 s, Fire skips after 2 s): after the
  difficulty select, before the speeder chase. The Executor (`draw_executor`, `models.c`) lies
  diagonally below, the stolen shuttle (`draw_shuttle`) flies at Endor with the Death Star and the
  dashed shield around the moon. Han "I got a bad feeling about this", Piett "Shuttle Tydirium,
  what is your cargo and destination?" (red brackets lock on), the clearance code goes out (bar),
  Han "Fly casual"; at 8.4 s CODE ACCEPTED, the shield flickers out (Shield Deactivate), the shuttle
  banks off toward Endor (Shuttle Flyby). Modern: no music; 80s: the descent music, text only.

- **Shot down as in 1983** (2026-12-04, checked in the 1983 source, DO1GAS / PHES0D / VWMOVR): the
  hit that takes the last shield does not kill; you fly on at 0 with a flashing red "SHIELD GONE"
  in place of the gauge, and only the next hit kills (`W.shields` goes to -1; before this the game
  ended at 0 at once). Hits within 0.8 s of the last count as one (`HIT_GRACE`, `common.c`; the
  1983 game ignores hits while the gauge animates). Then `ST_DEAD` (4.6 s since 2026-12-05, was
  2 s as 1983's 40 frames: "far too fast"): destruction streaks burst from the middle for 1.7 s
  (`draw_death_streaks`), the world fades out slowly, GAME OVER grows over 3.2 s; the game-over
  page then fades in (`OVER_FADE`). The world stands still
  (`W.dying`), the TIEs are gone in space, the view rolls (space), the big explosion, and a red
  GAME OVER grows from a quarter to full size in 32 frames (1.56 s) as VWMOVR. No voice in the
  2 s death itself; as 1983 (PHIEGM/PHEEGM) Obi-Wan's "Remember... the Force will be with you,
  always" comes when it ends, then the initials (high score) or Ben's theme under GAME OVER
  (`OBI_LEN`, `ST_OVER` in `main.c`). The old C-3PO / Emperor / Vader game-over lines are out
  (user: "wie original"). In the 80s mode and the demo no voice: Ben's theme at once. The
  ST_OVER timing is not covered by a headless test (`test_die` quits after the death). `test_die=1` with `test_level`: one
  shield, not refilled; prints when the autopilot is shot down.

- **Falcon gun** now the "Falcon Laser 9B/E/F/G" takes (the 11 series sounded dull, boomy, with a
  hiss tail). Chosen by analysis, not by ear.

- **2026-12-14, after the owner's cabinet photos:**
  - **Ewok village slimmer** (it flickered on the cabinet): huts six-sided, without the wall's top
    ring and posts (21 lines, were 39); one hut a platform (the second ones are gone); platforms
    10-sided, no inner ring (30 lines, were 44); bridges 6 spans (were 8); ladder rungs every 2 m.
    Measured with `rec_vec=1`: at the village up to 1300 lines and about 265k beam units (lit + blank)
    a frame, were 1660 lines and 285k; now below the chase before it (about 1000 lines, 300-330k).
    The chase itself peaks at 455k in one frame (frame 800 of L0r1): over the 400k budget, untouched.
  - **Count under the score clear of the shield gauge** (`draw_hud`): the line and its bracket end
    70 units short of the gauge's left wing at the most shields this game can show
    (`shield_cap()`, or more). A longer line gets narrower letters (`vp_text_fit`). Checked at 9
    shields with "2 GENERATORS".
  - **Stormtroopers run properly** (`draw_trooper`, `st_leg` in `models.c`): a run cycle (40 %
    stance, 60 % swing, heel kick), the knee by two-bone IK bent forward, the hips dipping, the body
    leaning into the run. Legs go the way the trooper runs (the new `head` argument, world heading)
    while the flat body still faces the player. Same line count as before. Standing, kneeling and
    the rocket launcher unchanged. Hand-made, not from Mixamo (needs an Adobe login and an FBX
    importer). Looked at in large stills; not yet on the cabinet.
  - **More Chewbacca in the AT-ST** (`lvl_walker.c`): growls or roars every 8-14 s along the trail
    and at the bunker, moans at 80 % of the hits (was 40 %), roars when the bunker comes in sight and
    when it blows, moans at "5 SECONDS LEFT", growls at some bike and trooper kills, more often at
    mines and walkers. All through `sfx_say` (one line at a time). Not checked by ear.
  - **The TIE Interceptor (Vader's) magenta** (255, 60, 255), was red like the warnings and the
    turrets: the model, its pieces when shot, its line on the instructions page. Seen in a wave-4
    still; not yet on the cabinet.
- **2026-12-15, start and skipping:**
  - Every button starts a game with credits too (was START only; free play already took all):
    START, `p1_button1`, fire as bound, the thumbs. "PRESS START" is "PRESS FIRE TO START"
    everywhere (attract top bar, start hint). The wave select, its manual pages and the
    continue offer take any button too (`skip_pressed`).
  - Scenes skip after 0.3 s (`SKIP_AFTER`, was 2 s): briefing, Tydirium, fleet jump; their voices
    are cut at once (0.15 s fade). Only these cinematic scenes: the bonus tally after a level
    (`ST_CLEAR`) is not skippable (owner). The scenes run to their end as before when nothing is pressed (`test_brief`, `test_shuttle`,
    `test_fleet`); the presses themselves are not tested headless.

## Known issues / limitations

- **`CMakeLists.txt` is missing from the project root.** Build with `sh tools/build_pc.sh`
  (see [RESUME.md](RESUME.md)).
- Wave 2 so far only checked with the autopilot (`test_level=1`) and screenshots, all three views,
  waves 1 and 2; not yet played by hand. (The TIE notes below up to 2026-12-05 - Bezier passes,
  6-7 at a time, interceptor hunters, the 30 deg AIM cone - are superseded by the 1983 drones,
  2026-12-06, see Current state.) Autopilot space waves 1 / 2 / 3 / 5 / 8 after the port: hits
  0 / 1 / 10 / 17 / 9 - from wave 3 the 1983 TGPROB is hard for the autopilot; check by hand.
- The original's TIE count per wave (its TSPWAV tables) is not used. Since 2026-12-03 (user: too few
  enemies, also next to the 1983 game) 6 TIEs at a time (7 from round 3; `MAX_EN 8`), a new one
  every 0.4-0.9 s, 14 / 16 / 18 / 20 kills (rounds 1-4+) or 34 s (`TIES_TIME`); along the
  destroyer 2 / 3 / 4. Autopilot rounds 1-4: 54 / 69 / 68 / 69 s, hits taken 0 / 2 / 17 / 35
  (round 4 with the old 3 at a time: 20) - round 4+ is clearly harder; tune by hand if too much.
- Space, 2026-12-03 (user: TIEs vanish in the distance, everything too far away, the destroyer must
  always be in sight, the flight to it is boring; Endor missing):
  - TIE passes start 380-520 m out (was ~1 km), swing round within 280 m (700), 140 m/s (215); they
    no longer drop out of sight between passes (`wait = 0`).
  - The first destroyer is there from the start, 2.8 km ahead, steaming to 1.3 km during the fight
    (`SD_FAR0`, `SD_NEAR0`); its bow gap is 400 m (900), the second one shows 2.9 km out (6.9).
  - The view follows only TIEs within ~37 deg of the way to the destroyer (`aim_view`), so
    destroyer, Death Star and moon stay on the screen; passes are framed round that way too.
  - The forest moon behind the Death Star (`draw_endor2d`, models.c), over 4x its radius; only in
    the space level, not in the mission intro or the core run's end.
  - Autopilot after this: rounds 1 / 2 / 4: 47 / 62 / 61 s, hits 2 / 2 / 29.
- **Space is a rail shooter** (2026-12-03, later; user: "fixed routes, no kill quota, what is
  missed is fewer points"; the destroyer stood at one distance, no feeling of speed). Supersedes
  the kill counts and the destroyer distances above:
  - The Falcon flies at `V_RAIL` straight at the first destroyer from the first moment; the TIE
    fight is that flight (`TIES_TIME` 24 s, 3.6 km), then straight on along the deck. No `need`,
    no closing-up of the first destroyer; the HUD counts RANGE to its bow instead of TIES.
  - TIEs beyond the destroyer run's slots leave when their pass ends.
  - Death Star and moon keep one size wherever they stand on the screen (they were sized by view
    depth and swelled toward the screen's edge - the "zooming"). They still shift when the view
    turns to a TIE (at most ~30 deg off the route).
  - The moon redrawn as a globe (`endor_pt`: latitude cloud bands, seas and shores projected on a
    tipped sphere, night side dimmed); radius 4.2x the station's, the station in front of it.
  - Autopilot rounds 1 / 2 / 4: 38 / 50 / 49 s (fixed length: +11 s for the second destroyer), hits 2 / 2 / 35 - round 4 is too hard for the autopilot, check by hand.
- Sky bodies, 2026-12-03 (last): the Death Star is grey (red dish and details as before), the moon
  has green continents and a polar cap instead of cloud bands. Both lie far behind every ship now
  (`W_STATION`, `W_STATION_DISC`, `W_MOON` in models.c): at the old 2.5 km depth the station's
  lines showed through destroyers further off and its disc hid the far fleet - the "occlusion
  problems" reported for the destroyer. If the user meant something else on the destroyer itself
  (deck run, turrets), that is still open.
- Destroyer flyover, "I can still see through under the tower": the two stepped deck tiers under
  the tower were lines only (no occluders), and the tower was a thin stem (x +-6) under the wide
  bridge (x +-16), leaving open space down to the deck that the close pass looks into. Now the
  tiers have occluders (top, sides, back, down into the hull) and the stem is a broad base on the
  upper tier, narrowing to the bridge (x +-12 at the deck to +-10 under the bridge; `M_CRUISER`
  and `draw_star_destroyer` in models.c). Checked on still frames of the autopilot's pass; what
  remains open is only the bridge's small ledge (6 units each side) over the base.
- Destroyer flyover after the tier occluders ("flies through the destroyer", "the guns on the
  left can no longer be seen"): the lane (x 13.5-15) ran level with the tier-2 sponsons and the
  flight height followed only the flat deck; turrets stood at deck height, inside the now solid
  tiers. Now `top_y` (lvl_space.c, same tier and plinth figures as the occluders) gives the top of
  the superstructure: turrets stand on it, the lane is x 16.5-17.5, the height is that top + 5
  (looking 12 units ahead, capped at 18 under the bridge wings), and turrets across the ridge
  stay within x 10 (on the tiers, seen over them). Stills: clear of the tiers, far-side turrets
  shot. Space wave 5: the autopilot takes 27-29 hits with the old lane and the new (pre-existing).
- "The shield is still up!" (Lando) now comes over the last destroyer at the end of the space
  level, no longer at the bunker. Explosions about 4 dB down (`SMP_DEF`), the bike fly-by 0.75 -> 0.40.
- **Speeder chase is a fixed ride too** (2026-12-03, user: too short, turrets only at the edges,
  "like level 2 of the first game, also its length", no enemy in sight at the village). Supersedes
  the "8 scouts or 32 s" notes: `FOREST_TIME` 45 s, no kill count (`need` is gone; the no-escape
  bonus only asks that none escaped), HUD shows RANGE to the village. 12-20 turrets (was 6-16)
  anywhere across the 112 m wide lap, every third near the start line; they are run into if not
  shot or dodged. From `end_z - 10` on no turret exists (`turret_world`), no walker is spawned
  that would still stand there, scouts ahead break off 3.5 s before the end. The chase music
  (40 s) restarts for the last seconds. The 45 s is an estimate of the 1983 towers phase, not
  measured in MAME. Autopilot rounds 1 / 3 / 5: 52 s each, hits 1 / 11 / 31; not firing, round 1:
  9 hits in 40 s - rounds 3+ may be too hard now, check by hand.
- Service menu (Tab; `src/menu.c`, looks and pages as Star Wars Enhanced's `platform/menu.c`):
  GAME OPTIONS (price free play / 1 coin, starting shields 6-9, difficulty easy..hardest added to
  the wave's hardness as the 1983 GM_DIF, bonus shields per wave 0-3, attract music, start view),
  SOUND (film sounds, music, effects, sound test: every sample id, music test, stop), CONTROLS
  (stick up/down, mouse on/off and speed, functions `fire`, `roll_left`, `roll_right`, `menu` via
  `vp_input_define` / `vp_capture`, saved in `save/controls.ini`; input test), SCREEN (test
  pattern for a vector tube: edge, corner dots, centre cross, 4:3 circle, one stroke per colour,
  eight white brightness steps - few lines, as the colour vector games' own test screens), reset
  high scores (fire twice), save and exit. Backspace goes back (Esc ends the program in `vp_run`).
  `snap_ui=DIR` shoots ui_07..ui_13 = main, options, sound, controls, screen, pattern, input. Laying out controls and
  the sound test not tried by hand. The local SDK copy is 29 commits behind GitHub (only docs and
  screensaver changes; no menu code there either).
- **Fixed waves, chance as in 1983** (owner's rule: practice makes perfect; later "chance as in
  the first game"). The waves are fixed, chance only in the details. `rng_level`
  (`common.c`, called in `begin_level`) starts the level's sequence `frnd` the same for every
  level and wave; only the route and the clock draw from it (core obstacles, pursuer timing,
  destroyer and forest-turret layout, forest trees). Everything a shot can change has its own
  stream: each TIE / scout / walker / trooper / turret gets `rs` from its spawn number
  (`rng_seed`, `prnd`), trees and trail obstacles theirs from where they stand, fireball spread
  from where the shot starts. Chance as in 1983 (P_RND1) only through `crnd` (`common.c`, never
  reset per wave): whether a TIE fires on its TGPROB beat, how a TIE turns (its `rs` is its fixed
  seed xor chance; where it comes in stays fixed), the re-fire jitter of every gun, scout and
  walker, and the fireball spread. Explosions, shake, voices, scenery draw from `fxrnd`.
  Checked: a level where the autopilot takes no hit runs the same twice; with hits the details
  vary (speeder wave 2: 2 vs. 3 hits).
  Left as is: what comes next still waits for a free slot (shoot faster, the next one comes
  sooner), as in the 1983 game's ADASHP; the n-th enemy is the same either way.
  The 1983 source for comparison: tower maps fixed per wave (random only from wave 21, WSGRND
  ZGDPTR), trenches predefined (random past the table, WSBASE TPIE/RPIE); chance only in TIE
  flight details (RND8), bunker/tower guns (50 % shots), fireball roll direction. ESB: no
  source here, not checked.
- **Wave 1 easy, then climbing as 1983** (1983: wave 1 no towers and only easy trench dividers,
  wave 2 bunkers only, towers from wave 3; hardness 0, 2, 5, 9, 14, 15 already in `game_hard`).
  Forest turrets 0 / 4 / 9 / 12 / 15 / 18 by round (`NT`, no turret counter in wave 1). Bunker
  trail: no fallen trees in wave 1, 30 % in wave 2, then 50 %; mines one at a time in wave 1.
  Core shaft: no turrets in wave 1 (`W1`).
- **Core shaft climbs over six waves** (user: "too tight, only luck"; 2026-12-04). Openness
  `OPEN[]` 1 / 0.75 / 0.5 / 0.38 / 0.26 / 0.1 by level round (waves 1-5 play rounds 1, 2, 3,
  5, 6 via `level_round`; round 4 never comes). Fully open vs. tightest (loosened again after
  "too tight, pure luck even if you know the course"): door opening half 4.6 x 3.9 vs.
  3.4 x 3.0; slot and cross half width 2.0 vs. 1.35 (Falcon half thickness 0.45); tube radius
  4.05 vs. 3.15 (Falcon half span 2.0); beams 35 % thinner in wave 1. Slots: wave 1
  level only (no roll needed), wave 2 also upright, diagonals from wave 3, spinning from round 4.
  Spacing 58 m in round 1, 3.5 m less each round. **No TIEs in wave 1.** Autopilot hits by
  wave 1-5: 0, 2, 0, 0, 1.
- **Shaft TIEs: green TIE fighters that fly the course** (`next_opening`, `opening_point`): each
  steers through the next opening (rolled to a slot, between a rotor's arms, the wider side of a
  beam). At each obstacle a 7 % chance (`TIE_MISS`, `crnd`) that it misjudges: it veers off and
  explodes on the wall (no points). Not yet seen crashing on screen.
- **Forest harder** (2026-12-04): trees denser (43 % of cells in wave 1, +2 % a wave; was 36 %
  +4.5 %), trunks thicker (r 1.0-2.5, was 0.85-2.2). Scout bikes weave faster and jink hard to
  the side about once a second (size and moment from `crnd`, follow rate 2.6 while attacking).
  Later waves ramp gently (trees +2 % a wave, jinks barely larger).
  Autopilot wave 1 unchanged (0 hits). The autopilot takes ~20 hits from wave 4 also with the
  old trees and no jinks (pre-existing, it is a poor pilot there). Cabinet: more trees = more
  vectors, check frame rate there.
- **Bunker time limit** (user: endless trooper waves let one farm points): 40 s at the bunker,
  2 s less a round (min 32), shown as "3 GENERATORS  TIME 39"; "10 SECONDS LEFT" banner. Time up:
  the strike team blows the bunker (same blast, no 25,000 bonus, alert). Checked headless with
  a 0.5 s limit: level ends at 41.5 s without the bonus.
- **No score numbers over hit enemies** (user: needless lines): `score_pop_spawn` does nothing;
  the score still counts, bonus banners stay.
- **Modern sound is the default** (`load_settings`); the cabinet's saved rtj.ini set to modern.
- **All music is Ogg Vorbis** (`tools/convert_music.py`, quality 0.6, writes in blocks:
  libsndfile's encoder died silently on one big write): 64 MB of WAV -> 9 MB.
- **The owner's music** (modern sound mode; 80s keeps the old tracks): space battle `PMSFT.wav`
  (from spacefight.wav), core shaft `PMTUN.wav` (tunnelrun.wav), the Death Star going
  `PMDSX.wav` (death star destroyed.wav, starts with `W.ds_blown`, the victory jingle waits for
  it), high scores `PMEWK.wav` (ewokshighscore.wav) wherever the Cantina band played. In modern
  the forest, space and core tracks run on (no mid-wave jingle). Gains set from loudness
  (`MUS_GAIN_MOD`); not listened to (tests run headless).
- **Yoke**: read directly when a joystick's name says "yoke" (the cabinet's "BL flight yoke"),
  with Star Wars Enhanced's rest-is-middle centering (learned at the first reading and while it
  lies still on the attract pages) and a 3 % dead zone. The digital ways (p1_left ...) count only
  while the stick/yoke rests: on the cabinet they are the yoke's own axes past half and made the
  sight jump. The yoke read directly needs its Y the other way round from a stick (user on the
  cabinet: "y axe ist invertiert"; fixed). Buttons with a yoke (`FN_STANDARD_YOKE`, menu.c), as
  the cabinet's yoke is wired (the owner's own controls.ini there): yoke buttons 1 + 2 (front
  triggers) fire, 4 / 3 (thumbs) roll left / right. **All four buttons fire** except in the core
  shaft, where the thumbs roll (`thumbs_fire`, main.c; user: "Das ist im Klassiker auch so").
  advmame.rc gives all four to p1_button1, so the yoke standard does not use p1_button1. A
  player's own controls.ini overrides the standard (the thumbs still fire through roll).
- **View**: every game starts in the settings' view (`G.play_view` from `view_mode`, default
  ORIGINAL; user: "Die Standardansicht sollte original sein"). START switches it for this game
  only and no longer saves it.
- **Firing on the cabinet** (user: "sehr langsam und Einzelfeuer"): still one shot per press (no
  autofire), but a 0.07 s cooldown (PC held fire stays 0.2 s) and up to two presses kept while
  it runs (`fire_queue`), so quick tapping fires every press; four laser slots allow ~15/s
  (a new shot takes the oldest slot when all are busy).
- **Own laser faster** (user: "Das muss genauso schnell sein" as 1983, where the hit comes on the
  frame of the pull): the converging beams keep their four steps toward the sight but take
  0.06 s (`LZ_STEP` 0.015, was 0.025: 0.1 s), about one 1983 game frame; the hit is judged when
  they arrive, then the splash (0.16 s). Tried first: 1983's picture (the whole beam at once,
  8 frames standing) - the user disliked it ("sieht total scheiße aus"), so the old look is back.
- **Cabinet build and deploy**: `sh tools/build_pi.sh` (clang/lld, Tempest 2000 port's sysroot,
  Star Wars Enhanced's Pi libvectorpie), `sh tools/deploy.sh` to /persistent/games/rtj.
  Menu entry: the menu skipped the package ("':' OR '|' IN name": "Star Wars: Return of the
  Jedi"); now id `rtj` (= the folder), name "Return Of The Jedi" (the owner's wish), group Atari,
  the owner's marquee (`package/marquee.png`, 2000 x 373, from their picture), version 0.3.1.
  The menu reads the packages when it starts again (after the game is left): not yet seen there. First
  deploy 2026-12-04 (version 0.3.0): runs on the board at 34-40 fps, ~920 vectors.
- **No autofire on the cabinet**: non-Windows builds fire one shot per press (`fire_wanted`,
  `vp_input_pressed`); the PC keeps fire-while-held.
- **Scoring: ESB's points and JEDI letters** (user, 2026-12-04: "auf ESB Punkte"; the 1983 scale
  summed up too high). ESB values (MAME's listing; no Atari source): probot 25 -> scout bike and
  stormtrooper 25, AT-ST 50, AT-AT 75 -> shield generator 75, TIE 100 (Darth 200), letter 5,000,
  JEDI bonus 20,000, flying bonus progressive from 5,000 (5,000 x wave), wave completed 2,500 ->
  bunker and reactor, start bonus 100,000 / 250,000. Ours without an ESB value: 1983's / 10
  (turret 20, core turret 10, panel 5, fireball 3, mine 7, 500 per remaining shield). Starred
  enemies score x10 after the level's JEDI bonus (`add_score_star`, see the JEDI letters below).
  The bonus tasks (no scout escaped, all turbolasers) still give the flying bonus.
  Score numbers over hit enemies are off (see below). Scoring page updated, not looked at on screen.
- AT-ST gait calmer, as ESB's walkers look in MAME (long, nearly straight legs, short steps,
  little bob: `draw_walker` stride 0.80, lift 0.30, bob 0.12). Judged by eye from frame grabs,
  not taken from ESB's data.
- Title logo (`draw_rotj_logo`, `models.c`) laid out after the user's logo picture: one line
  RETURN, OF over THE, JEDI (yellow) between two long bars, small STAR WARS on the upper bar
  (bars and STAR WARS red; STAR WARS: the game's own STAR WARS letters of draw_starwars_logo, set in one line via sw_letters), the J's shaft
  through a gap in the lower bar into its hook.
- Difficulty select: the three planets are now Rebel rank plaques after the user's rank chart
  (light plate, red dots): LIEUTENANT 1 dot (wave 1), COMMANDER 3 (wave 2), GENERAL 5 (wave 3).
- Attract timed as the 1983 banner (`draw_title_crawl`, 20.5 frames/s): logo stands 64 frames
  while it brightens, then shrinks evenly toward a point high above the middle until frame 248;
  eight story lines (own words) recede one linear step a frame from frame 64 (20 frames apart),
  stand frames 224-352, then leave one after another at four steps a frame; page 25 s. The TSPMAL
  start times are ROM data, not in the C port: the 20-frame spacing is mine. Attract pages use the
  1983 star field (`stars_1983`: 50 same white dots, 0x80 units a frame, per page: forward+up,
  sideways, up, forward). Replacement as WSSTAR's STARNW (2026-12-04): a star out of the 45 degree
  view, nearer than 0x100 or further than 0xFFF is replaced by a new one at a random depth and
  spread on the side opposite to where it left. Before, a star at the edge was mirrored and
  flipped from edge to edge every frame: the stars gathered in the corners (user: top left and
  right by WAVE).
- Attract yoke (`draw_yoke_3d`) goes through v3d with solid faces: box, cones, grips and buttons
  hide what is behind them. Training pages' points match the scoring (fireballs 3, walkers 50,
  TIE 100, interceptor 200). The yoke page (PG_MANUAL) is out of the attract cycle (user: not in
  the 1983 game, and its texts were wrong); the select screen's manual still shows the yoke.
- **Space fight closer, as 1983** (user, 2026-12-04): measured on the 1983 game with the sister
  project's `swvideo` (film of a played wave, TIE widths on the screen): its TIEs stay mostly
  40-100 m off and pass at 10-20 m; ours were 200-500 m off. Passes now start 130-250 m out
  (were 380-520), the loop back 150 m (was 280), TIE speed 80 m/s (was 95), fire from 30-260 m
  (was 35-700). Often three fly together, as 1983's first three: a leader and two wingmen on its
  pass (`spawn_trio`, `follow_lead`; the first three always, later 45 % when three slots are
  free); a wingman whose leader is shot flies on alone. Colors: TIE fighters all green, the
  interceptor hunter all red. Enemy shots: drawn twice (brighter on the vector monitor), never
  hidden behind ships, and strike at 9 m (was 12; user: in 1983 they come nearer first).
  Autopilot space rounds 1 / 3 / 5: hits 0 / 2 / 14 (round 5 is hard now; not tuned yet).
- Destroyer run: lane at 20-21 model units off the ridge (was 16.5, 3 m beside the bridge's
  wings) and 14-18 up (was 7-18), so the deck and the turrets across the ridge stay in sight.
- AT-ST all green but the gun port (red, flashing yellow when it fires).
- **Bunker level frame budget** (user: dropouts on the cabinet): the troopers (335 lines each)
  are now always a plain flat outline figure of ~45 lines (helmet, torso, arms and legs as closed
  outlines, no stick legs; user: they are tiny, no detail limit needed), turned to the player;
  the AT-STs (502) draw without detail pods, joint drums, pistons and claws past 26 m. Headless lines per frame, wave 1:
  avg 2250 / max 5321 -> 1576 / 2812; round 3 max 4366 -> 3973 (space level: max 3874). Tests
  print `lines avg A max M` (line2 + v3d segments per drawn frame, `v3d_segs`). Not yet watched
  on the cabinet.
- Space calmer: at most 4 TIEs (5 from round 3, was 6/7), one every 1.1-2 s, 95 m/s passes of at
  least 3 s (was 140, 1.4 s), softer banking, the view keeps one TIE until it is gone and turns at
  most 0.7 rad/s (was 1.15). The 1983 paths themselves are ROM tables (0x9070) the C port lacks.
- Speeder: AT-STs only fall to a shot into the cockpit window (body hits spark); a fleeing scout
  gets away 150 m ahead (was 235) and speeds off faster; 6 turrets in wave 1 (+3 a round, max 18).
  No CLEARED banner at a level's end. C-3PO's "'Hello,' I think" when the difficulty select opens
  (`SMP_HELLO`, modern only).
- Death Star approach once only: it ran three times (bunker tally, mission intro, the core run's
  opening). The tally shows none now, the intro a small still station; the one flight is
  `draw_approach` in `lvl_core.c`, redone (5.4 s): Endor behind, the station grows steadily, the
  mouth swings to dead ahead, plating in six nested rings round it, two X-wings go in ahead.
  Seen in snapshots only, not in motion.
- Forests (speeder, bunker): sight 165 -> 250 m / 220 -> 300 m (`VIEW_FAR`), lines fade in from
  nothing (`camera.fog_fade`, 32 steps) instead of popping in at 20 %; crowns on every tree (they
  popped in at 110 m). About three times the trees drawn in the speeder level: check the USB-DVG
  copes on the cabinet.
- No shooting through trees: a shot that meets a trunk (`trunk_covers` in `common.c`,
  `trunk_block` in both forest levels) ends there in splinters; nothing behind it is hit. The
  speeder autopilot skips hidden targets. Fireballs behind a trunk can still be shot (`fb_shoot`
  runs first). Autopilot: speeder rounds 1 / 3: 1 / 8 hits, bunker 45 s, core 49 s.
- The level's last picture shows the banner only; score and stage points come once, in the tally.
- Mouse on the PC (`mouse = 1` in the settings file, default on Windows, off elsewhere; `mouse=0/1`
  on the command line): it moves the crosshair like a pointer, no spring to the middle
  (`read_aim` in `main.c`, `MOUSE_SENS`), left button fires, right / middle are buttons 2 / 3
  (view, roll in the core). Stick or keys take the crosshair back. The mouse is captured outside
  the attract pages. Built and started, not yet played by hand with a mouse.
- Music louder still: `MUS_LEVEL` 0.60 -> 0.85, `MUS_DUCK` 0.30 -> 0.21, so under a voice the
  music is as low as before. Peaks measured: at most 0.59 of full scale, no clipping. Not heard.
- Music up again: `MUS_LEVEL` 0.42 -> 0.60 (user: too quiet). Moon: no outer ring, continents
  larger (`LAND_LAT`, `LAND_LON`), clouds as calm banks of level strokes.
- Voices raised again (user: they drowned): converter target -14 dB (was -18), `VOICE_LEVEL` 1.25,
  music ducks to 30 %. Briefing music only with Ackbar and the fleet's jump.
- Film-sample mix (`SMP_DEF` gains) not tuned by ear.
- Speeder bike and AT-ST have no true interior/exterior engine recordings in the collection.
- Ackbar's portrait is our own vector drawing (no arcade original exists); his voice plays only
  in the modern sound mode. The scout escape time, trooper fire rates and generator hits are set by
  autopilot tests only, not yet by hand.
- Bunker level, busier since 2026-12-03: walkers every 3-8 s (sometimes a pair, max 8), squads of
  3-4 every 2.5-6.5 s nearer the trail (85-130 m ahead), 2-4 bikes, bunker waves of 4-7 troopers
  (max 10 standing) and at most 4 walkers there; each of them fires less to compensate. Threat
  (autopilot not firing, 40 s; rounds 1 / 3 / 5): 20 / 48 / 83 hits (before 17 / 46 / 75). Autopilot
  hits it even with troopers in front on the screen.
- Bunker level (2026-12-03): the yoke now also steps the walker across the trail (`px`, up to
  7.5 m/s, eased in via `pvx`, range +-7.2 m). Dodging tuned so it really works: tree gap 6.5-8.5 m
  wide, collision margins tree 0.8 m / mine 1.3 m, trunk radius 0.8 m and brighter, mines larger.
  The autopilot only dodging (test_nofire, reacting at 22 m) walks into 0 / 0 / 1 obstacles.
  Fallen trees (across part of the trail, one side open; can't be shot since 2026-12-03, only
  stepped round; off the scoring page) and mines (1 shot, 250 pts) lie on the trail every 30-48 m; walked into they cost a shield. At the bunker only the
  three generators matter (3 hits, 4 from round 4), but the bunker is defended: waves of 4-6
  troopers (+alarm) every 4.5-7.5 s (max 9-10 alive, +alarm), one AT-ST from the start, a second
  from round 3 or on alarm 2+, a third on alarm 4+; a fresh one keeps coming if all are down.
  Autopilot: 44 / 41 / 47 s (rounds 1 / 3 / 5); not firing 19 / 45 / 58 hits in
  40 s. Obstacles are small from afar (trunk radius 0.65 m) - check their visibility by hand.
- Level lengths follow the originals (measured in MAME, wave 1, not firing; ESB with its shield
  byte 0x4860 held: probots ~30 s, AT-ATs ~23 s, TIEs ~32 s, asteroids ~17 s, all timed, wave 2
  shorter; 1983 space ~39 s timed). The levels no longer grow with the round: forest ends after 8
  scouts or 32 s (`FOREST_TIME`; the no-escape bonus needs all 8), space's TIE fight after 8 kills
  or 24 s (`TIES_TIME`), the bunker trail is 300 m every round, the core run grows only 50 m a round. Autopilot (rounds 1 / 3 / 5): forest 28 / 26 /
  34 s, space 44 / 58 / 57 s, bunker 44 / 44 / 46 s, core 48 / 46 / 46 s.
- Space: TIE passes start about 1 km out and break past at 3-25 m (were ~450 m and 10-40 m),
  faster (215 / 260 m/s). Along the destroyer TIE fighters now come in every wave: 1 at a time in
  wave 1, 2 in waves 2-3, 3 from wave 4, from near the view's direction.
- Space fireballs strike at 12 m (`FB_NEAR`), not the 1983 0x310 units (27 m by our scale): in
  MAME the 1983 shot is a quarter of the screen across when it strikes, about twice our size at
  27 m, so our unit/scale mapping is off by ~2 somewhere; the nearer strike matches the look. Wave 5
  space (autopilot firing) dropped from 68 to 27 hits with it. The destroyer now comes up from
  6 km further off (`SD_FAR`) instead of appearing 1.8 km ahead.
- `lvl_space.c` still has the unused `PH_DS` approach branches (the approach lives in `lvl_core.c`).
- Sound effects are not positional, except enemy AT-ST footfalls.
- Ackbar's briefing uses the film quotes "The Death Star does have a strong defense..." and "The
  forest moon of Endor." (bunker end: "The shield is down!"); the collection has no line spoken
  to the pilot directly - a better sample from the owner can replace `SMP_ACKBAR_DEFENSE`/`_ENDOR`.
- Attract: no credits page (ESB has one; there is no real team to credit). Scoring page values
  are copied by hand from the levels' `add_score` calls - keep them in step.

- **Fire buttons, input test, Death Star music** (2026-12-05):
  - The SDK reports "fire" pressed only when none of its buttons was held: one trigger held,
    the other's taps were lost (the triggers "cancelled each other"). Each button of fire and
    the rolls is now an action of its own (`fire_part0..`, `menu_fire_parts` in menu.c, after
    the controls load and when the menu closes); every press of any counts
    (`menu_fire_presses`); a button in two functions (the cabinet binds the thumbs to fire and
    roll) counts once.
  - Input test: with a yoke, its buttons each on their own line (the cabinet's advmame.rc gives
    all four to P1 BUTTON1, which lit for any); the raw yoke axes; the cross is the game's own
    sight (`menu_aim_hook` -> `read_aim`, recentred, no lag) instead of the stick integrated as
    a speed.
  - PMDSX (the owner's new "death star destroyed", 16.7 s) fitted to 12.85 s, the time from the
    Death Star's explosion to the next round's start, pitch kept, the last 2 s faded:
    `tools/fit_music.py` (WSOLA). Source: the owner's Desktop `death star destroyed.wav`.

- **Owner's list of 2026-12-05** (all in, headless tests won every level in rounds 1 and 3;
  not yet on the cabinet: it was off, the deploy is due):
  - Game over: see "Shot down" above (4.6 s death, streaks, slow fade; attract after 15.9 s,
    initials after 8.5 s, `test_over`).
  - Yoke centre: the SDK has no centring function (checked every copy of `vp_controls.h`); as
    Star Wars Enhanced (`swenhanced.ini`) the learned rest is kept in `rtj.ini`
    (`yoke_center_known/x/y`) and used from the start, saved when it moves by more than 0.01,
    only with a yoke.
  - The music switch on the thumb buttons in the attract mode is gone (test menu only); the
    instructions page row now explains the roll in the core run.
  - Service menu: TAB always, the SERVICE MENU function is F2 by standard and can be laid out
    (its standard was "none", so left/right changed nothing).
  - The high-score music runs on into the roster (`G.keep_music`).
  - Initials sight: with a yoke resting in its middle the sight stayed where it began (aimy 0.45);
    the yoke now always sets it (`read_aim`).
  - Each round starts with the Tydirium again. Ackbar's "the shield is down" is now in the Death
    Star approach, then Lando's "here goes nothing" (not at the bunker any more).
  - Speeder chase: one new thing a wave (wave 2: fallen trunks and a third scout; wave 3: turrets
    and a second walker), speeds 48/50/55/61/66. Scouts count as escaped at 100 ahead (was 150).
    Scouts steer round the trunks (`bike_avoid`; a trunk right at one is a crash, never seen in
    tests). AT-STs walk across the way and back, stop and turn to fire; the gun port counts only
    from in front and only as big as it is seen (`walker_port_hit`, `screen_hit_true`, common.c).
    View range 205 (was 250): trees come in later.
  - Bunker: the walk ends 48 before the bunker (was 72, `CLOSE_IN`); troopers out of the gate
    stand nearer it; the AT-STs there walk to and fro; same port rule.
  - Space: Endor at 0.50 brightness (was 0.80); friendly fire in wave 1 costs nothing, a warning
    "FROM THE NEXT WAVE IT COSTS A SHIELD".
  - HUD: the shield gauge as ESB's (seen in esbrun: a box, a roof from its lower corners to the
    top's middle, each shield a full line down to the roof, from the outside in), red, white on a
    hit. The transmission box as wide as the gauge, under the JEDI line as ESB's; the speeder
    chase moves its alerts under it (`alert_y`). Alerts 136 high (were 108), two lines when too
    long; JEDI line 76 (was 64). Lasers in pure colours (blue to cyan, ESB; red to yellow for
    bike and walker).
  - Detail: scout riders ~72 strokes (were ~310); AT-ST details fade between 22 and 40 instead of
    switching at 26. Speeder lines per frame avg 1743 -> 1465 (round 1).
  - Core run: tube seams start where the tube is on the screen (they ran out into the corners);
    no panels over the shaft's mouth in the approach; the view's bank with the sideways speed is
    smoothed (the shaft wobbled with a trembling yoke). Whether these were the blue stray lines
    the owner saw on the monitor is not proven: check on the cabinet.
  - Later (owner: still short dark blue flickers at the bulkheads with cut-outs): a bulkhead's
    occluders (`wall_hole` wedges, the door and cross panels) shared their edges exactly, and a
    line behind it running along such an edge (floor line, rails) slipped between both in the
    hidden-line test. Each piece is now grown by 0.03 units (`occlude_quad_grown`), so they
    overlap. The flicker itself cannot be seen headless: check on the cabinet.
- **Gentler wave ramp in space, bunker and core run** (owner: the curve was too steep). The 1983
  code (`F:/Star Wars New/src/game`) changes from wave to wave mostly the fire (TGPROB, guns
  allowed), the amounts hardly; new things come one a wave (towers from wave 2). Here, wave 2
  changed five to ten things at once. Now `wave_pace(round)` (common.c: 1, 1.3, 2, 3, 3.8 for
  waves 1-5) drives fire rates, spawn times and speeds in the three levels, and each wave adds one
  thing: space - wave 2 turrets take two hits, wave 3 a second destroyer, wave 4 two hunters,
  wave 5 a fifth TIE, tougher hunters and turrets, 8 turrets (were up to 14). Bunker - wave 2
  fallen trees, wave 3 second walker and mines in pairs, wave 4 tougher walkers and generators,
  a third bike, more trees, wave 5 more troopers. Core run - wave 2 guns and rotors, wave 3
  upright slots and fighters from behind, wave 4 diagonal slots (no turning slots); openings
  narrow less (OPEN 1 .. 0.3, was 1 .. 0.1), reactor 8/8/10/12/12 hits. Wave 1 is unchanged.
  The space wave's TIE fire stays the 1983 TGPROB row. ESB's own ramp could not be read: its
  port has only an address map of the code, no meaning.
- **No stars through the Death Star or Endor** (owner saw stars through the station in the
  attract's approach): the bodies are 2D outlines, the stars were drawn under them unhidden.
  `stars_hide_disc(cx, cy, r)` (common.c) masks a disc for the next `stars_draw` /
  `stars_draw_cam`; set in the core approach and finale, the shuttle scene, the fleet's Endor
  phase and the space battle. Checked in headless pictures of the approach.
- **Level end: out to black, then in** (owner): ST_FINISH no longer pops the starfield in over
  the dimming level; the level's 2D parts (the speeder's transmission box) fade with it
  (`color2_scale`). ST_CLEAR's stars fade in and out with its page, the HUD goes out with it at
  the end; the briefing's and the fleet's stars fade with their scenes; a level's start fades its
  2D parts and the HUD in with the world. ST_CLEAR has no test mode: checked in the code only.
- **Owner, 2026-12-05 (later)**: speeder speed a little up each wave (since replaced: our own
  craft has one speed in every wave, see below), the core shaft too; turrets in the shaft from
  wave 2 (already so). TIE fire as 1983: no "facing" condition any more, so shot follows shot on
  the beat while guns are free (1 in wave 1, 2 in wave 2, up to 5 every 0.5 s from wave 3) - the
  autopilot now takes 8 hits in wave 3 (was 2), 0 in waves 1-2. Victory fanfare PMEND: a third,
  then 10 % faster were too fast (owner), so now from the originals in `music_orig/` at their
  own speed with the start cut (modern 2.5 s, 80s 2.0 s) and faded in over 1.2 s, crossfading
  with the level's music (which fades out over 1.5 s under it), the last note faded out at the
  end, 12.2 s in all (`fit_music.py SRC DST 12.2 1.5 1.0 2.5 1.2`); the tally
  after the speeder, space and bunker levels lasts 9.6 s (`clear_len`, was 5.0; after the Death
  Star still 5.0). Not yet heard on the cabinet.

- **Speeder chase AT-STs face us to fire** (owner, 2026-12-05: they kept turning away). They
  walked almost side-on (`atan2(dir, -0.35)`), turned at 1.6 rad/s from 0.9 s before a shot and
  fired whether facing us or not, then turned away at once. Now: they stride slanted our way
  (`atan2(dir, -0.9)`), stop 0.7 s before a shot and turn on us at 2.6 rad/s, fire only once
  within 0.3 rad of us, hold 0.25 s, then walk on; at least 1.6 s between shots (was 0.95) so
  they still walk between them. Autopilot: wave 1 3 hits, 2 0, 3 1, 5 15. Look on the cabinet.

- **Our own craft has one speed in every wave** (owner, 2026-12-05: faster felt hectic; the waves
  get harder by what comes, not by our pace): speeder 48, core shaft 42 (length 1400 every wave),
  bunker approach 8.
- **No space hits from off the screen** (owner, 2026-12-05). As 1983's VWGUN: a shot strikes only
  where the sight can reach (`in_sight_reach`, the sight's +-1700 / +-1400 board units; it used to
  be anywhere on the board, under the HUD and at the very edge too); out there it flies past. TIEs
  (C_PV) and Star Destroyer turrets fire only when they are themselves within that area (the
  turrets had no screen test at all, only "in front").

- **Bunker approach: no more shooting everything from far off** (owner, 2026-12-05). The chin
  gun reaches 80 m (`GUN_RANGE`; since 2026-12-09 the view distance, lock included): beyond it nothing is hit and the sight does not lock (the lock
  is `w_target`, now in range only); walkers fire from 200, troopers from 125, so the far ones
  have to be borne (their shots can be shot down). Rifle troopers of the trail squads stand
  behind a trunk (`take_cover`: a tree on their line to where we pass them) and step out to look
  (0.9 s every 4 s) and to fire (hold 0.6 s); hidden, the trunk takes the shot. E-Webs stand free.
  Troopers stand further off the trail (TRAIL + 3, 2.6 apart).
- **Speeder chase**: flying into an AT-ST costs a shield (once a walker, |dx| < 2.2, |dz| < 1.6);
  the bike sinks back by itself (1.6 m/s + 0.6 /s of the height above FLY_LO; full yoke still
  climbs to the top). And with the yoke held: above 2.6 m for 1.8 s it comes down (4 m/s) whatever
  the yoke does and climbs again only once low (`high_t`, `sinking`; owner, 2026-12-06).
- All of the above deployed 2026-12-06.

- **Enemy AT-STs walk visibly** (owner, 2026-12-06: no walk animation). Their walk cycle ran at
  0.9 + 0.42 v rad/s, a third of their stride (feet sliding, legs barely moving), and shuffled
  on at 0.5-0.6 rad/s standing. Now (both levels) 2 v rad/s (a cycle is two steps of ~1.55 m,
  the feet stay put) plus 1.5 x the turn (stepping round on the spot); standing still. Speeder
  chase walkers also stand less (turn from 0.7 s before a shot, hold 0.25 s).

- **Game over as 1983** (owner, 2026-12-06). PHES0D / PHIEGM / PHEEGM: shot down, 2.4 s (1983
  2 s) of the world standing still with GAME OVER growing (1.6 s, VWMOVR's 32 frames); then no
  page of its own (the old ST_OVER page with score and THE FORCE WILL BE WITH YOU is gone):
  Obi-Wan's "Remember..." (modern, as a voice: the music ducks under it) and at once either the
  initials with the high-score music (PHSENT, 1983 the Cantina), then the roster, or Ben's theme
  and the attract's banner (title page), the theme playing on under it (`keep_music`: a kept
  track plays on into any first page instead of the page's own). ESB's higher-wave offer still
  comes between and then goes to that same page (`game_end(page)`). `test_over=N` prints the
  states with the music now.

## Outstanding tasks

- **Later, once the game is finished (owner, 2026-12-06): record the owner's own play** for a
  trailer and for the attract demos. Plan: `record=1` (also on the cabinet) saves each game's
  inputs per 60 Hz step (the logic runs fixed steps; inputs are read once a step, RNGs are
  seeded, not timed) plus a checkpoint at each level start (score, shields, wave, JEDI, RNG
  states) and a checksum a second; `play=FILE` replays it (desync shows on the checksum);
  trailer: PC replay with a frame per picture -> ffmpeg (+ WAV), or the cabinet replaying
  while filmed; attract: 20-30 s per level from the recordings, the autopilot when a recording
  no longer matches. Waits because any later change to the play breaks old recordings.
  Watch: `sfx_say` and the music checks read the audio thread (voices only, not play).

- 2026-12-06, later (deployed 2026-12-06, check on the cabinet):
  - High score entry exactly as 1983 (WSMAIN.MAC PHIENT / PHEENT, TCHSCR.MAC VWHSCR / GETINT,
    TCMES.MAC messages): no stars; MESSAGE FROM REBEL COMMAND POST (yellow), YOU ARE A TRUE
    REBEL PILOT (purple), THE FORCE IS WITH YOU (flashing), SHOOT YOUR INITIALS (blue),
    PRINCESS LEIA'S REBEL FORCE (flashing) at their 1983 places; the table low (THSY1) in
    blue, the player's line white, the initial being entered flashing every frame; the
    alphabet round the table (TINTXY: A-I down the left, J-U along the bottom, V-Z up the
    right, then _ RUB END), RUB / END smaller and dimmer; GETINT's octagon hit test in 1983
    units; starts on the underline; 30 s limit, not shown (as 1983). Texts centered on the
    1983 places (our font is narrower). Kept: the knight badges, the blank-name fallback.
  - No shock rings behind the Death Star's tally (`draw_mission_clear`).
  - Gauge numeral and SHIELD text size 92 (was 72).
  - TIE flight re-audited 1:1 (see Current state): no more ships drawn behind or beside the
    eye; T9, spawn order, CPURET, proportional AIM, 28 s / 25.4 s fight.
  - TIE firing re-audited (WSCPU.MAC 620-665, WSGUNS.MAC): fires anywhere it is seen (was: only
    within the sight's reach, about a third of 1983's area; now on the board), "too close" is
    0x800 = 16 m (was 32 m), the view's AIM at 1983's rate (`AIM_RATE` 1.06 rad/s, `AIM_EASE` 6;
    was 0.70 / 0.9, the TIE slid off the screen and fell silent). Not changed, owner to decide:
    `game_hard` is wave + dif + difficulty - 1, one row of TGPROB below 1983 at "moderate"
    (1983 WV.HRD = GM.WAV + GM.DIF; the 1983 DIP default not checked); fireball timing is set
    for 16.7 Hz (FB_CREEP 2.23 / FB_LIFE 3.83 s vs 2.00 / 4.27 at 15 Hz), FB_NEAR 9 m vs ~6.1 m.
  - Difficulty raised to 1983 (owner): `game_hard` = wave + dif + difficulty (the "- 1" gone);
    at moderate waves 1-5 now play rounds 1, 2, 4, 5, 6 (was 1, 2, 3, 5, 6). Headless: speeder
    wave 3 now hard for the autopilot (13 hits, score 330; was 6 hits). Bunker / core waves 3 and
    5 checked afterwards: all won (bunker 3/5: 1 / 3 hits; core 1-5: 0, 0, 8, 6, 5 hits).
  - "5,000 POINTS AND JEDI LETTER AWARDED" goes after 4 s (`won_t`, `AWARD_SHOW` in jedi.c; it
    stood to the level's end).
  - Bunker countdown redone (owner: hard to read): during PH_BUNKER the scene stops at
    `BK_CLIP` (y 2930) and the band under the gauge holds a white-blue box (no forest line has
    that color) with the seconds big (size 170), a bar running out, "SECONDS TO BLOW THE
    BUNKER" under it; red with the box blinking in the last 5 s, the number never blinks; the
    alerts move under the box (`alert_y` 2650).
  - Core run's waves by round (owner: "in wave 2 first learn to roll, then roll with guns"):
    wave 1 nothing to roll for, no guns; wave 2 mostly slots (65 % upright) and crosses, no
    guns, no wall turrets, no pursuers, and once "ROLL WITH THE THUMB BUTTONS TO FIT THROUGH" at
    the first upright slot or cross (not in the demo); round 3 guns, wall turrets and pursuers
    on top; round 4 diagonal slots and rotors; round 6 turning slots. Then tied to the wave
    itself (owner): `stg` = W.round (wave 5 on: 6), so wave 2 roll, wave 3 roll + guns,
    wave 4 diagonals + rotors (turning slots removed 2026-12-07, owner: far too hard), whatever the difficulty; the openings'
    tightness and the pace still go by the difficulty's round. Headless waves 1-5 all won
    (hits 0, 0, 7, 6, 5).
  - Core run and the settings' difficulty as 1983 (owner, 2026-12-07; WSBASE.MAC: the trench
    by BS.WAV alone, the guns by WV.HRD): the whole shaft now goes by the wave - what comes,
    how tight (OPEN), how close (gap), the rotors' speed, the wall turrets' count and the
    reactor's hits all by `wrd` (wave 1-5 as rounds 1, 2, 4, 5, 6). The difficulty (W.hard,
    0-7) only sets the guns: the wall turrets try to fire every 1 s (0-3) / 0.5 s (4-5) /
    0.25 s (6-7) at 50 / 62 / 75 / 87 % (TGPROB), shots in flight TGNBS 1,1,2,2,3,3,3,4
    (`W.fb_max`, the fighters from behind share them), at 0 the turret shots go wide (1983: to the trench side, not at us);
    the fighters from behind come and fire by the difficulty's round (`hk`). Not as 1983:
    TGPROB is one try for some gun, here each turret tries; the 1983 repeat pass (harder
    by GM.BMP, no Force) has no counterpart since our run does not repeat. New test arg
    `test_dif=N` (0-3, not saved).
    Headless (autopilot, shields kept, it does not shoot the fireballs): difficulty 0 / 1 / 3,
    waves 1 / 3 / 5: hits 0,7,14 / 0,7,14 / 0,8,14, all won. Consequence, as 1983: W.hard
    already reaches 5-8 by wave 3 and waves 1-2 have no guns, so the setting barely shows in
    the shaft; wave 5 is harder than before (14 hits, was 6), since the turrets now fire
    every 0.25 s at 87 %.
    Then changed (owner, 2026-12-07): the guns' hardness gh is no longer W.hard but
    2 x the settings' difficulty (`W.dif`) + 0/1/2 for waves 3/4/5 on (easy 0-2, moderate
    2-4, hard 4-6, hardest 6-7); the fighters from behind by it too (`hk`). Headless hits,
    waves 3 / 5: easy 0 / 5, moderate 7 / 7, hardest 7 / 14, all won.
  - Falcon gun: the last shot of "Falcon Laser Multi 1A.wav" (from 0.6017 s, 2.13 s with its
    ring-out; convert_sfx.py's new `start=` option), one take; `fire_laser` stops the
    previous Falcon shot (0.03 s fade), so only a single shot rings out (owner, 2026-12-07).
    The old takes (Falcon Laser 9B/E/F/G, 0.4 s) are gone from package/sounds/sfx.
  - Attract and voices (owner, 2026-12-08): the owner's main melody (attractmainmelody.wav,
    26.9 s) as MUS_ATTRACT / PMATR.ogg (gain 1.10, -21.4 dB loud passages) under the Star Wars
    logo page (PG_TITLE, 25.8 s; its last second runs into the demo's fade), modern only, 80s
    still PMTH5. Ackbar's briefing shorter: 7.5 s (was 10.5), only "The Death Star does have a
    strong defense..." (at 0.8 s; "the forest moon of Endor" dropped), the four text lines typed
    in faster. Game over: in place of Obi-Wan's "Remember... always" Ackbar's "May the Force be
    with us" and Luke's "The Force is strong in my family" (new `luke_family`, cut to its first sentence, 1.9 s, as the owner wants), by turns.
    Headless briefing test passed (text complete).
  - Beam budget, space and forest (owner, 2026-12-08: space still drops frames, the speeder
    forest flickers a little; "everything a little less", no sorting). Measured headless with
    VP_STATS (lit + blank per frame, averaged per stats interval; budget ~400k at 50 Hz):
    * TIEs: a far model (`M_TIE_LO` / `M_INT_LO`: ball as two rings, pylons as lines, wing
      outline - about a fifth of the ~250 lines) when the wing reaches under 140 of 4096 on
      the screen (`TIE_LOD_PX`, `v3d_size`). Stars 150 -> 120 (`NSTARS`).
      Space round 5: opening fleet 500-570k -> 420-460k, the fight ~300k average with
      intervals up to 410-440k; round 1 average 219k.
    * Forest: what costs (wave 3, before): trees 224k of 553k, ground dots 68k, ferns 13k,
      scrub 8k; HUD, transmission box, logs and the walkers' star shots ~200k (HUD left as
      1983). Changes: a tree's foot square only near (TREE_DETAIL), one fixed way round each
      tree (left side up, crown, branches tip-in, right side down - a fixed order in the
      object, nothing sorted between frames), ground dots every 8 m (was 7; forest only),
      trees 0.37 (was 0.43, wider ways), ferns 0.46 (0.55), scrub 0.38 (0.45).
      Speeder waves 1 / 3 / 5: 417k / 470k / 516k (wave 3 was 553k); bunker wave 3 520k,
      worst interval 746k (the bunker phase; the walker level gets only the tree changes).
      Still over the ~400k estimate: the cabinet has to show whether the flicker is gone.
    Then the foot square removed altogether (owner: "the tree needs no root, just the two
    sides"): speeder wave 3 459k, bunker wave 3 505k. Measured too: all crowns together
    ~50k, a crown's bottom line ~9k - joining the crowns would not save much (the beam
    jumps between the trees' feet, not their crowns); the trunks and the jumps are ~3/4 of
    the trees. Counted: ~77 trees in view per frame, ~55 of them past 110 m; the trunks'
    two sides ~110k of line a frame. Far trees (past TREE_DETAIL, 110 m) now have one
    centre line as trunk (owner: yes): speeder wave 3 446k, bunker wave 3 497k.
    View distance shorter (owner: "reduce a bit and fade in"; the fade out of the dark was
    already there, 25 m .. VIEW_FAR): speeder 205 -> 170 m, wave 3 446k -> 417k, wave 5
    457k; walker 300 -> 260 m saves only ~5k (493k at wave 3, its load is not the far forest).
    Measured 205/180/160: forest 449k/431k/410k, walker 498k/493k/488k.
  - Shuttle approach: the owner's own dialogue take (Desktop shuttle.wav, 11 s, copied to the
    SFX library as Film Quotes/Own/Shuttle Tydirium approach.wav) is now one voice sample
    SMP_TYD_SCENE ("tyd_scene", lead kept so its timing stays), played at 0.3 s; the three
    single lines (bad feeling / Piett / fly casual) stay in the bank but are not played.
    Lines in the take at 0.2-1.0, 1.9-4.0, 4.45-5.65, 6.8-9.05, 10.0-10.5 s; the shield
    drops at 8.4 s as before - check on the cabinet that it fits.
  - Speeder chase voices (owner's takes, copied to the SFX library Film Quotes/Own/):
    "Wait, Leia!" (SMP_LUKE_WAIT, luke_wait) at 0.3 s, before Luke's "go"; "jam their
    comlink" (SMP_LEIA_JAM, leia_jam) when a scout escapes (was Luke's "do").
  - Scout radio and the jammer (owner 2026-12-08), remade after ESB seen in MAME (wave 1,
    "SHOOT PROBOTS AND THEIR TRANSMISSIONS"): a scout sends as soon as it is 12 m ahead
    (0.2-0.5 s, no settling; owner: "much earlier"), then again 1.2-1.8 s (minus 0.12 s a wave,
    at least 0.5 s) after each signal is gone (one in the
    air per scout, up to MAX_SIG 6). A signal is ESB's: four short bars stacked, narrower
    upward, colours turning (white, yellow, magenta, red, cyan), drawn on the screen over the
    trees, at least 220 units wide (3.6 m at the scout's distance); it keeps the scout's
    distance and rises straight up the screen (380 units/s, +8 % a wave, +260/s each second)
    into the transmission box: there it is through, a segment of the bar; the bar's next
    segment fills while it rises. Shooting the scout does not stop it.
    The thumb buttons are the jammer in the speeder chase (they no longer fire there; the
    demo still fires with them): a jagged blue beam to the sight; a signal within half its
    width + 60 / 70 units of the sight bursts in blue sparks ("TRANSMISSION JAMMED", JAMMING
    in the box); recharge 0.35 s, a miss too. (Hint line and escapes filling the bar: removed,
    see Transmission box below.) Instruction page: THUMB BUTTONS / JAM SCOUT
    RADIO / ROLL IN CORE RUN. Headless wave 3: unjammed 17 signals, all through (wave 5 30);
    a test hook aiming at each: 24 hit, 2 through. Wave 1: the autopilot kills the scouts
    before they send. Earlier tries (owner: no): progress without a visible signal; a slow
    diamond flying off late, hardly seen.
    To check on the cabinet: the thumb buttons bound to FN_ROLL_LEFT/RIGHT there; balance.
  - ESB shots and hits (seen in MAME frame by frame; owner: ours "not as nice", then "build
    it"), speeder chase and walker only (gun_style 1/2; space and the core run keep 1983's
    converging bolts): a shot is one straight beam from one gun, the guns taking turns, the
    whole way to the sight at once: bright, its colour, then dark while its near end draws in
    (0.14 s; bike red, walker green); where it strikes a small yellow ring opens and fades
    (in place of the scatter of yellow lines). A shot-down scout, AT-ST, ground turret or
    stormtrooper falls apart into its own lines (v3d_capture records the model's lines in
    world space; shatter_begin / draw / shatter_end in common.c: at most 30 pieces a thing,
    160 in all, tumbling off for ~1 s in ESB's turning colours), with a lighter blast
    (boom_spawn_lite, few plates: the big red plates flying at the camera looked bad).
    Beam load: speeder wave 3 431k (417k before, now with signals and pieces), walker
    wave 3 490k (493k).
  - Space: a TIE shot down now explodes with boom_spawn_lite (core + one blast, 6 pieces, no
    shockwave ring; was 2-4 blasts, 18 plates + 27 sparks, a ring: ~260-350 lines) - owner:
    too many pieces, the monitor dropped out. The headless averages hardly change (the
    autopilot shoots few TIEs); the cabinet must show it.
    Deployed to the cabinet 2026-12-08 (SSH back; binary md5 d9a43234 checked, game running).
  - Owner batch 2026-12-08 ("signals much earlier, no challenge" etc.):
    - Signals early (see Scout radio above); a full transmission bar no longer repeats its
      alert, only a beep.
    - Transmission box much bigger (x 1000..3096, y 2840..3290) and opaque: an occluder
      (v3d_occlude_screen) hides the forest behind it. Its labels at s1+60, height 80; the
      line under it at 2735; forest alerts at 2400.
    - Text overlaps removed: global ALERT_Y 3040 (was 3260, on the JEDI line at 3330); the
      walker's countdown box re-laid (y 2890..3280, number 165 high, alerts at 2520). Space and
      core HUDs checked in snapshots: no overlaps. The walker alert spacing was checked by
      arithmetic only (no alert frame in the snapshots).
    - Thumb buttons never fire in the core run or the speeder chase: when a button is bound
      both to fire and to roll (cabinet controls.ini), its fire part is off in those levels
      (menu.c part_fires / menu_fire_held). Roll in the core run; jam in the speeder chase.
      Other levels and the demo still fire with them. Labels: ROLL LEFT / JAM, ROLL RIGHT / JAM.
    - Star Destroyer: all turrets on the side we fly along (near_side = 1); guns on the far
      side were hidden, shot out of nothing and could not be hit.
    - Manuals: the yoke page has THUMB BUTTONS / JAM SCOUT RADIO / ROLL IN CORE RUN; the
      briefing page (difficulty select) has AIM + THUMB BUTTONS JAM RADIO under mission 1
      and THUMB BUTTONS ROLL - NO LASER under mission 4 (snapshot checked).
    - Headless speeder wave 3: won in 52 s. Deployed 2026-12-08 (md5 bc78fbb1 checked on the
      cabinet). The cabinet was on its menu, so the game did not take the screen after the
      deploy (kmsdrm busy): start it from the menu.
  - Transmission box, owner 2026-12-08 ("LET NO SCOUT ESCAPE is nonsense now"): the bar is the
    signals through only - an escaped scout no longer fills a segment (Leia's line stays). The
    hint line under the box is gone (both THUMB BUTTONS JAM TRANSMISSIONS and LET NO SCOUT
    ESCAPE FOR BONUS). The end bonus is now NO TRANSMISSION SENT (no segment filled), 5,000 x
    wave as before. Full bar: as ESB (seen in MAME, the probot box full), the whole box - frame,
    segments, hatching, TRANSMISSION - turns through blue, cyan, white, cyan, magenta, red at
    6 Hz. Checked in headless snapshots (wave 3 fills it).
  - ESB's turning-colour bracket (owner 2026-12-08, seen in MAME: the bracket under ESB's score
    changes colour every frame or so): main.c draw_hud draws an open-top bracket round the
    count line under the score (all levels; as wide as "000 " + the name, so it keeps still),
    colours green, yellow, cyan, blue, magenta, red, white at 10 Hz. The forest's TURRETS
    line moved to 3546 / 58 high to keep clear of it. The transmission box's frame and title
    now always turn through ESB's colours (10 Hz; 6 Hz and the whole box when full); the
    segments keep their colour until full. Snapshots of all four levels checked.
  - ESB studied in MAME (2026-12-08; scratchpad sel.lua / god.lua): the difficulty select is
    driven by the stick (absolute: X 10/Y 185 wave 1, X 128/Y ~114 wave 2, X 247/Y 185 wave 3)
    and pulsed fire; ESB's shield counter is RAM 0x4860 (4..0), pinned it runs through all
    phases. Findings: probot signals in the air at once - one or two in wave 1 and in wave 3
    (wave 3 has 10 probots, not 6: more senders, not more at once). Blinking in ESB: the score
    bracket (copied), the full transmission box (copied), the shield gauge on a hit (ours has
    1983's), the signals (copied), TIE shots (small stars, red core, outer colour turning every
    frame or two - our space wave's 1983 fireballs already turn their fuse colours every
    screen), a shot-down TIE shot (a big star burst whose outer stars turn colour). The AT-AT
    shots are plain red, as our walker star shot.
  - Signals capped (owner: "not more than 3"): sig_cap 2 in rounds 1-2, 3 from round 3; a
    scout whose turn it is waits for a free slot. Headless: round 1 max 1, rounds 3/5 max 3.
    Escaped scouts cost nothing any more (since the transmission change above).
  - The walkers' ESB star shot, when shot down, bursts in turning colours (20 Hz, seven
    colours) instead of the 1983 purple; 1983 fireballs keep 1983's purple.
  - The walkers' ESB star shot in flight now as ESB's TIE shot (owner: "the shots are very
    colourful there, take that over"): the red star (twice, as before) and round it ESB's ring
    of six stars (esb_burst, 0.55 of the shot's scale, drawn once) turning through seven
    colours at 20.5 Hz, each shot a step apart. Walker wave 3 beam load avg 492k (490k).
    Owner "einheitlich": every enemy shot (space, speeder chase, core too) now has this look,
    its burst when shot and its glow on the shields as ESB's (common.c FB_ESB_LOOK 1; 0 brings
    the 1983 fireballs back; scores and hit sizes unchanged). Beam load wave 3 old -> new:
    speeder 432k -> 422k, space 266k -> 262k, core avg 184k -> 180k (worst second 604k -> 671k).
    Deployed 2026-12-09 (Pi md5 263808d7), game running on the cabinet.
  - 2026-12-10, owner: "still wrong: the stars round the shot are purple in the original and
    appear when the enemy shot has been hit". Checked in ESB's listing (VWGUN R8.1:93D8..9483)
    and its vector ROM: in flight COLOR 64FF (red) and the star alone; hit (G.TYP 20) the red
    star goes and six stars in a hexagon stand there in purple (COLOR 65, Z = timer * 8 + 7:
    half bright, fading in 15 frames); on the shields the same six in white (COLOR 67). The
    ring in flight and the turning colours above were a misreading of MAME frames and are
    gone (common.c fb_draw). The glow on the shields was white already. Seen on stills only.
    NOT DEPLOYED.
  - 2026-12-10, later, owner: "red stars from the TIEs: the completely wrong shot; the one we
    had before, only it had stars round it all the time". The entry above read only half of
    ESB's VWGUN: the type bit 40 chooses between two shots. Clear: the fireball as 1983's
    (vector ROM 36AA.., red rays with flashing tips; when hit five sparks, 394E, purple).
    Set: the star (39C6.., the AT-ATs' STAR SHOT; when hit six stars, 3B3E). So the star was
    never the TIEs' shot. FB_ESB_LOOK is 0 again (common.c): TIEs, speeder bikes, the core and
    the troopers' heavy guns fire the 1983 fireball, whose purple sparks come only when it is
    shot (white on the shields); only the walkers' guns (fireball.esb) fire the star, with
    the fixes above. This takes back the "einheitlich" look of 2026-12-08. Seen on stills
    (fireball in flight, purple sparks after a hit); all four levels won round 1, space
    round 3. NOT DEPLOYED.
- Deployed 2026-12-10, evening (Pi md5 608d8ca0, checksum on the cabinet matches; game
  running, attract 43.3 fps, 915 vectors, 0 frames with dropped lines): everything above
  marked NOT DEPLOYED for 2026-12-10 (owner's list, bike lanes, shots, TIEs from behind and
  AIMA rates, set by wave number, start prompt colours) is on the cabinet now. Nothing of
  it has been seen or heard there yet by me: owner to play-test.
- 2026-12-11: redeployed the same build (md5 608d8ca0): it was on the cabinet but the game
  was not running; started.
- 2026-12-11, owner: the whole game is dark on the tube; "what is brightest now to full,
  everything else clearly brighter (fewer steps)". There was no global brightness: 8-bit
  RGB straight to the board; 3D lines dimmed by distance (speeder / walker full to 25 / 30 m,
  linear to nothing at VIEW_FAR in 32 steps; space / core 8 steps down to 20 %), a quarter
  of the base colours below full on purpose. Now one curve for every colour the game sends
  (v3d.c lift_color, LIFT_GAMMA 0.5; color2 and both 3D paths go through it, the service
  menu's test pattern does not): the strongest channel m becomes sqrt(m), the others go with
  it (hue kept): full stays full, 1/2 -> 0.71, 1/4 -> 0.50, 1/8 -> 0.35, black stays black.
  The fog tables and base colours are untouched: LIFT_GAMMA 1.0 gives the old picture, a
  smaller value is brighter still. Known price: in the speeder and walker levels the first
  fog step (1/32) now comes in at 18 % instead of 3 %, so far things may pop in more
  visibly. All four levels won round 1; seen on PC stills only, where it cannot be judged:
  owner to look on the tube. NOT DEPLOYED.
  2026-12-12, owner: "the lower brightnesses a little higher still": LIFT_GAMMA 0.5 -> 0.4
  (1/2 -> 0.76, 1/4 -> 0.57, 1/8 -> 0.44; first fog step 1/32 -> 25 %).
  **DEPLOYED 2026-12-12** (md5 f243996d, game running), together with everything marked
  NOT DEPLOYED before it: bike view, exact 1983 TIE fire / shots / Vader tumble, the space
  end's unbroken approach, walker cockpit-only views. Owner to play-test.
- 2026-12-11, owner: in the walker level only the cockpit and the exterior view (the
  cockpit has more detail than the ORIGINAL frame). main.c level_view(): in level 2
  VIEW_ORIGINAL is shown as VIEW_COCKPIT (begin_level, the settings, the test path), and
  START there goes COCKPIT <-> EXTERIOR; the view chosen for the game (G.play_view) is kept
  for the other levels. The ORIGINAL frame's drawing in lvl_walker.c is still there, now
  unreached: remove it once the owner is sure. Seen on a still (test_level=2 with view 0
  shows the cockpit); the START cycle itself was not pressed in a test. NOT DEPLOYED.
- Open (owner 2026-12-11): the speeder level should lose either its ORIGINAL view or its
  cockpit view; stills of both were sent, owner to choose.
- 2026-12-11, the speeder's ORIGINAL view redrawn after the owner's pictures of a 74-Z
  model seen from the saddle ("more this way, not so much detail"). Three tries: a flat
  drawing ("does not look good, the vanes cannot be made out, not 3D"), a model of boxes in
  perspective ("looks terrible"), both gone; now the outlines of the owner's second picture
  taken over point by point (models.c draw_bike_view, same signature; tables in the
  picture's pixels, the left half mirrored; BK_SY the size, BK_H the height): the hood's end,
  the handlebar yoke on its stem, two outriggers narrowing forward, the cross bar with the
  cannon's ball over it, a long thin steering vane outside each end and a small one inside
  it; the front swings a little with the steering. The shots leave the ball (owner: "the nose
  at the top is the cannon"): main.c draw_lasers asks models.c bike_view_muzzle, one gun in
  this view; cockpit and exterior as before. Speeder won round 1 (lines avg 851, max 1753).
  Then (owner, marking a still): the handlebar in the middle out (yoke, stem and the bars
  to it), and the two front vanes "seen from the side, like two small wings", with a picture
  of the real vane: a thin plate, tip up, broad below. Each vane is now that plate with its
  face to us and a second line for its thickness; the small plate inside it stays. Speeder
  won round 1 (lines avg 843, max 1748). Seen on stills only; the owner has not yet said
  whether this one is right. NOT DEPLOYED.
- 2026-12-11, owner: the TIE fight still lacks the enemy one locks on to, who flies away
  before us, turns and drops shot after shot ("I can't shake him"); "never seen here, and
  important". Measured again against the 1983 port's trace (no firing, about 25 s, the TIE the
  view follows): the flying is the same when set and fire row are the same (fifth set, row 6:
  ours 49 shots, 22 of them while the TIE goes away, runs of up to 8 from one TIE; 1983: 44,
  25, up to 6; in view and going away 42 % / 45 % of the time). It is the 1D programme
  (the TIE circles, rolling, its nose on us) that does it, and it needs fire row 4 or more (a
  try every 8 frames, 4 guns). What was missing is the row: ours had row 3 on the medium and
  the hard planet's start and on wave 2 (fifth set: 16 shots, 4 going away; third set 9
  shots). lvl_space.c s_start: W.hard 3-5 now row 4 (fifth set 30 shots, 12 going away, runs
  up to 6; third set 17 shots, as 1983's 17). W.hard 6 and up as before (2026-12-09: too many
  shots from wave 3), the easy planet's wave 1 as before: there 1983 hardly has it either (5
  shots in 28 s, 1 going away; the 1D ships come only after twelve kills). Still below 1983
  on the hard planet (row 6 there). Space won rounds 1, 2, 3 by the autopilot (hits 0, 7, 1).
  The medium / hard planet's start itself cannot be run from the command line (no start wave
  argument): measured with a temporary override, since removed. NOT DEPLOYED.
- 2026-12-11, owner on that: "the TIE fight exactly as the original, the runs of shots
  exactly; the too many shots were other levels; only over the destroyers not too much at
  once". The row-4 step above is gone again. lvl_space.c: the TIE fight (PH_TIES) fires by
  diff83 = W.hard, which is 1983's WV.HRD as it stands (GM.WAV + GM.DIF, GM.DIF the
  operator's 0-3 and growing by the wave: main.c game_hard); with the setting "moderate"
  the three planets start on rows 1, 3, 5, from wave 1 the waves run 1, 3, 6, 10, 10. The
  run over the destroyers (turrets, and the TIEs there) keeps the softer `diff` as it was
  before today (two thirds of W.hard, 3 for W.hard 3-4). Measured earlier today with set and
  row the same as the 1983 trace (which ran with GM.DIF 2): shots in 25 s 8 / 17 / 49
  against 1983's 5 / 17 / 44 on the first / third / fifth set. Space won rounds 1-5 by the
  autopilot (hits 0, 1, 7, 6, 9; scores 14706, 6990, 28646, 1292, 1130). Still not as 1983
  in the TIE fight, on purpose: a TIE fires only while it is on the board (1983: anywhere in
  the 90 degree view), a shot strikes at 9 m (FB_NEAR), the red TIE is shot down as the
  green ones. NOT DEPLOYED.
- 2026-12-11, owner: those three as 1983 too, "everything exactly; the red one must tumble".
  All three taken from the port's listing (guns.c vw1gun / gn1drw, aliencpu.c sw_cphtsa):
  - lvl_space.c ship_frame: a TIE fires anywhere in the 90 degree view (C$PV), which is
    wider than the board; the board test is gone.
  - common.c, the space wave's shots (fireball.rel) only: gone at once outside the 90
    degree view (was: off the board), strike when their depth before the ship is 0x310
    units = 6.125 m or less (FB_NEAR83; was 9 m of range) and the sight can reach them, and
    are drawn by 1983's own scale for the depth (fb_scale83: about 4.5 / m, was 10 / m: they
    were over twice too large for the TIEs' distances). A shot's reach for our laser is 1.7
    times its picture, about what it was. The glow on the shields and the purple sparks
    keep their sizes (not compared). The other levels' shots are untouched.
  - s_shoot: the red TIE is 1983's Vader: not shot down ("KEEP DARTH ALIVE"). A hit scores
    200, counts for the JEDI letter, he glows (white and red by turns, a frame each; the
    1983 table also dims the white, ours does not) and tumbles for 31 frames, thrown off by
    1983's kick; no shots at or from him meanwhile and the view lets him go. He keeps his
    slot for the rest of the fight, as 1983. Only among the last ones fleeing at the end he
    can still be shot down.
  Tests (autopilot): space won rounds 1-5; hits and the JEDI count swing from run to run
  (round 2: 6/8 with 870 points in one run, 8/8 with 7164 in the next). With the red one
  never gone a slot is taken for good from the second wave on: watch whether the JEDI
  letter's count in space (8, 10, 12, 13 on waves 2-5) is still fair. Forest, walker and core
  won round 1 as before. Not seen on stills (the glow, the smaller shots). NOT DEPLOYED.
- 2026-12-10, owner: in 1983 a level often starts with no enemy before the nose, and the TIEs
  circle in front dropping shot after shot; ours not. The 1983 game was run from the port's
  library and traced (TIE and ship records each game frame; yoke centred, easy Death Star):
  the ship starts with its back to TBG's spawn point, the view needs 3.5 s to come round,
  first shot after 4 s; the TIE followed is within 8 degrees of the middle in 29 % of the
  frames, in view in 71 %, 5 shots in 28 s. Ours (before): TIEs straight ahead from the first
  frame, within 8 degrees 49 %, in view 84 %, 7 shots. Changed in lvl_space.c: the TIEs of
  the dogfight spawn behind the Falcon (add_ship: the 1983 frame turned half round), and
  aim_view takes its rates as 1983's AIMA does (X, Y, Z doubled until the first passes 4000;
  behind, the larger axis at 64..127 instead of always the most). Ours now: within 8 degrees
  32 %, in view 62 %, 5 shots in 25 s; no-fire hits round 1: 10 -> 8, round 3: 21 -> 16.
  AIM itself stays 1983's (owner). All four levels won round 1, space also rounds 2 and 3.
  The view now looks back for most of the dogfight (the destroyer is behind the view until
  the turn at its end): look on the cabinet whether that reads well. The autopilot's score
  in space swings widely now (round 2: 919 and 6990 in two runs, 14445 before; round 4: 1112):
  the TIEs no longer come to the sight, so it misses the bonuses more often. Check by hand
  whether the dogfight is still fair to shoot. NOT DEPLOYED.
- 2026-12-10, later waves measured the same way (1983 started on the medium and the hard
  Death Star: waves 3 and 5, sets 2 and 4, TGPROB rows 4 and 6; ours with the same set and
  row, no fire). The choreography steps (twirl flags) come at the same game frames and the
  first seconds agree to a few metres. TIE followed, in view / within 8 degrees / median
  off the middle / median distance: wave 3 1983 70 % / 15 % / 15.7 deg / 104 m, ours 76 % /
  19 % / 14.0 deg / 98 m; wave 5 1983 85 % / 0 % / 24.8 deg / 95 m, ours 87 % / 0 % /
  26.4 deg / 94 m. Shots in the fight: wave 3 1983 17 and 21 (two runs), ours 24; wave 5
  1983 44 and 50, ours 53 (one run of ours each: a little more, not settled). Nothing changed.
  Known differences that stay (owner's pacing of 2026-12-09): which TGPROB row a wave gets
  (ours two thirds of WV_HRD; 1983 played through from wave 1 has rows 2, 4, 7, 10) and
  which set (ours by the difficulty through level_round: waves 1-5 give sets 0, 1, 2, 3, 5,
  medium start set 1, hard start set 2; 1983 by the wave number: 0, 1, 2, 3, 4, medium
  start set 2, hard start set 4). Owner: yes, as 1983. Done: W.wave (game.h; main.c
  begin_level: the 1983 GM.WAV, planet 0 / 2 / 4 plus the waves won) picks the set in
  lvl_space.c; the TGPROB row stays the owner's (two thirds of WV_HRD). Space won in test
  rounds 1, 3 and 5 (round 5 now set 4: score 1636, 5 hits, autopilot). NOT DEPLOYED.
- 2026-12-10, owner: take over the colour animation of PULL TRIGGER TO START. 1983: the
  message (MS.STR) is drawn through VJMFL, the messages' flash: colors 1-7, one a frame, and
  stands steadily once there is a credit (VWCOIN). Ours: PRESS FIRE TO START / PRESS START
  in the attract mode's top line and in draw_start_hint (main.c, color_mfl) now turn through
  the seven colours at 15 Hz instead of white; draw_start_hint's 1 Hz blink is gone (steady,
  as 1983); in free play the top line still takes turns with GAME OVER. The wording is
  ours as before. Seen on attract stills (the colour changes from still to still). NOT DEPLOYED.
- 2026-12-09, owner: "too hard, too many shots from wave 3, take it all back a bit":
  - Shots in flight (main.c FB_MAX by W.hard): moderate waves 1-5 now 2, 3, 4, 5, 6 (were 2, 4,
    7, 7, 7). level_round slower: moderate waves 1-5 give rounds 1, 2, 3, 4, 6 (were 1, 2, 3, 5,
    6). wave_pace 1, 1.25, 1.6, 2.0, 2.4, 2.9 (was 1, 1.3, 2, 2.5, 3, 3.8). Space: the TGPROB row
    is 2/3 of W.hard (wave 3 moderate row 4, was 6).
  - Speeder chase one new thing a wave, by the wave number itself (stg = W.round, not the
    difficulty): wave 1 scouts only, 2 the fallen trunks, 3 the AT-STs (one, two from round 4),
    4 the turrets (4, then 9, 13). Forest rk 1, 1.2, 1.5, 1.9, 2.4... (was 1, 1.2, 2.2, 4, 5).
    Third scout from round 3. Headless (autopilot, moderate) enemy shots in the chase: waves
    1-2 0, wave 3 12, wave 4 33 (with the old round table 107).
  - Transmission bonus as long as the bar is not full (was: only with nothing sent);
    "TRANSMISSION INCOMPLETE  BONUS n" when part of it got through.
    The bonus grows with the bars still empty: 5000 x round x empty / 4.
  - TIE LOD: the outline model only under 80 screen units (was 140), i.e. farther away.
  - AT-ST bunker countdown: only its box hides the scene (screen occluder), the band over the
    whole width no longer goes black. The chin gun's reach is the view distance (was 80 m).
  - Difficulty select booklets as ESB (MAME): "REBEL" and "MANUAL" by turns, 0.8 s each, every
    word coming up bright and fading out. (Seen there too: ESB's booklet is narrower than ours.)
  - Speeder forest thinner, thickening by wave: tree chance 0.26 in wave 1, +0.035 a wave, at
    most 0.40 (was 0.37 + 0.02 a round). Lines avg wave 1 803, round 5 1699 (headless).
  - Built (Pi md5 aa099024); not deployed then (cabinet off), deployed with the next build 2026-12-10.
    Deploy without starting: `NOSTART=1 sh tools/deploy.sh` (new mode: files only, no start).
  - Falcon original view: the mandibles' solid now follows the ROM's inner edge
    (125,0)-(100,75)-(100,150); a sliver at both tips was see-through (owner, 2026-12-07).
  - Death Star approach: the two X-wings each a flyby (`SMP_XW_FLYBY`) as they pass into the
    shaft; the fly-in: from the moment the mouth is dead ahead (u 0.72) the real shaft
    (`draw_shaft`, rails, rings, blockades) is drawn from as far out as makes its entrance the
    drawn mouth's size, then from where the run's speed puts us, arriving at the run's start as
    the approach ends (no cut; the 2D mouth has the shaft's 10:7 shape); the dark frame at the
    hand-over is gone (the run's first frame now places its camera). `v3d_camera` switches the
    camera without clearing the buffer.
  - Far Rebel ships (`make_lo`): vertex clustering (points snapped to a grid of frac of the
    radius, merged, edges inside a cell and doubles dropped) instead of keeping only the long
    edges, which left loose strokes (owner).
  - ESB star shot checked: ESB draws it once per shot (VWGUN R8.1:93D8, one JSRL A010 to the
    IRQ's picture slot 0020), 18 lines at COLOR 64FF; ours is the same (red 255/50/40, full).
  - Initials entry sounds: the film Falcon gun (`SMP_FALCON_GUN`) for a letter, RUB (lower)
    and END, instead of the synth laser / fireball / explosion (the synth stays as the 80s fallback).
  - Board refresh target 50 Hz (`desc.frame_hz`, was 40; owner: "Ziel ist 50 Hz"); the logic
    stays at 60 Hz steps. Scenes over ~450,000 units of beam path a frame (lit + blank) wait
    on the board and fall below. Measured on the cabinet at 50 Hz (attract cycle): menus,
    briefings, space TIE fight, core run hold 50; below are the speeder forest (38-46 fps,
    lit ~160k + blank ~300-370k), the walker/bunker forest (36-43, blank up to ~390k) and the
    space level's opening fleet by the Death Star (~40, ~4,300 vectors). Budget at 50 Hz:
    about 400,000 units of lit + blank beam path a frame. The headless `lines` count does not
    show this (beam length matters, not segments); blank moves are about 2x the lit length.
    `VP_STATS=1` with the headless test prints the same lit / blank lengths on the PC (the SDK
    counts them for the window too). Measured 2026-12-06, average lit + blank a frame: speeder
    496k, walker 538k (budget ~400k). Invisible cuts are too small: dropping lines under 3/32
    brightness -3 % (speeder) / -1 % (walker), under 5/32 -6 % / -1 %, the ground squares of
    trees past 110 m -3 % / -1 %; all ground dots (visible) -16 % / -11 %. Sorting the lines is
    out (owner: it makes the vectors wobble). Open: owner to decide (accept ~40-46 fps in the
    forest, or a visible cut: view distance / tree density).
- 2026-12-09 (later), owner: TIEs fire too much; transmission bonus not in the tally; the AT-ST
  level still limits the range; the two X-wings of the Death Star approach came out of us.
  - TIE fire re-checked against the 1983 port (`aliencpu.c` CPUAL / TGPROB, `guns.c` FRAGUN,
    MOVAM, VWGUN, GNAHIT, GNHTSG): table, beat (`tick83`), odds and the C$PV / T9 / 32 m / glow
    tests were already 1:1. The difference was the guns: in 1983 a shot keeps its gun record
    (G.TYP) while it glows on the shields or fades after our hit (15 frames), and one that
    reaches us out of the sight's reach flies on (drawn) until G.TMR's 64 frames run out or it
    leaves the view; ours freed the slot at once. Now `fb_guns()` (common.c) counts those too
    and the TIEs fire only with a gun free by it; a shot that flies past is kept unseen
    (`FB_PAST`, not drawn, cannot hit) until 64 frames or out of view. `fb_live()` and every
    other level are unchanged. Headless no-fire hits (TIEs + destroyer turrets) round 1/3/5:
    13/21/35 -> 10/21/31.
  - Tally after the speeder chase: "TRANSMISSION INCOMPLETE / NO TRANSMISSION SENT  BONUS +n"
    or "FULL TRANSMISSION SENT  NO BONUS" (`W.alarm_bonus`, set where the bonus is given; the
    points were already in STAGE POINTS). `snap_ui` ui_04 shows it.
  - AT-ST level: the sight's lock / autopilot target (`w_target`) still stopped at 90 m (mines),
    140 m (troopers), 150 m (walkers); now anything within `GUN_RANGE` (= view distance).
  - Death Star approach: the X-wings start 30 m behind us, 13 m to the side, overtake (level
    with us at ~0.5 s) and close in on the mouth (were: 5 m ahead, 7.5 m off: they seemed to
    come out of our ship). Checked on still frames only.
  - Headless: all four levels won in round 1, the walker in round 3 too.
  - Deployed 2026-12-10 (Pi md5 5fc867da, with the earlier undeployed 2026-12-09 changes), game
    running on the cabinet (attract 43 fps, no dropped lines). To check there: TIE fire rate,
    the tally line, the far AT-ST lock, the X-wing pass.
- 2026-12-10, owner's list (built and tested headless, NOT DEPLOYED: owner says when):
  - Medium a bit harder: W.hard 3-4 (medium's start = the second wave) gets 4 shots in flight
    (FB_MAX, was 3) and in space TGPROB row 3 (was 2). Space no-fire hits round 2: 18.
  - Speeder chase: "jam their comlink" (`SMP_LEIA_JAM`, the owner's own take) is said when the
    first signal of the ride is in the air, waiting for any line still playing; before it came
    only when a scout escaped, i.e. never in a good ride. Not heard (headless).
  - Music +3 dB: `MUS_LEVEL` 0.85 -> 1.20 (sfx.c). Not heard.
  - Space end (`approach_pos`, lvl_space.c): the run at the Death Star closes `ds_d`; the fleets
    and their fire now close in by the same share along the way there (at least to 0.2), so
    they grow and slide out sideways instead of shrinking. The station stops at ds_d 170 km
    (about a third of the screen) while the end lasts.
    **Changed 2026-12-12 (owner: the approach must not stop, everything must grow; NOT
    DEPLOYED):** `ds_d` closes from the first moment of the end (rate ramps to `DS_RATE` 0.36/s,
    also while the view still turns) and never halts; the wave ends when the station is as
    wide as the screen is high (`DS_END` 80 km, about 5.2 s, plus the fade, during which it
    goes on growing). It no longer ends when the last TIEs are gone nor waits 9 s for them.
    The fleets close in by the same share along the way and by its root sideways
    (`approach_pos`), so they grow 3x..9x with the station; with the sideways distance kept
    they hardly grew. The moon behind keeps its size. Stills checked (growth steady, no halt).
    **Changed again 2026-12-12 (owner: "im Original fliegen dann noch Gegner von mir weg, meistens 3 ...
    kurzes Zeitfenster, dann kann man nicht mehr schiessen, der Flug geht noch ein bisschen
    weiter"; NOT DEPLOYED):** the last three TIEs were never seen: `fin_ties` took the TIEs
    still about from the destroyer run, 120..290 m off beside/behind us, and they ran out of
    sight. Now all three are put 18..30 m before us on the way to the Death Star (a live one
    keeps its kind, more than three go) and flee at 0x280 a frame (1983 CPURET 0x400 would be
    2 s from 25 m; ours about 3 s). As 1983 PHESP2 the wave ends when they are gone (shot or
    at the station), but not before 3 s of the approach (at most 6 s); then ST_FINISH: no
    more shots, the flight goes on 2.6 s. `DS_END` is gone. Stills: TIEs large in view, shot
    by the autopilot, station then grows to fill the screen. Space rounds 1-3 won (17706,
    10161, 1419: scores swing run to run as before).
  - Space end: three TIEs (with any still about) run ahead for the Death Star (`fin_ties`,
    CPURET at 0x140 a frame instead of 0x400, no fire); they can be shot (100 each) and all
    of them give "LAST TIE FIGHTERS DOWN! +2500 x round". The level ends when they are gone
    (at most 9 s; since 2026-12-12 when the station fills the screen, see above). Headless: the autopilot gets all three.
  - Speeder chase AT-ST 150 points (ESB's 50; hard to hit from the bike).
  - AT-ST level troopers: kind 0 rifles now fire red bolts (`bl[]`, lvl_walker.c) that only
    spark and ping off our armour, every 13-16 s (was 10-13, real shots); the E-Web (kind 1) and
    a new rocket launcher trooper (kind 2: a tube over the right shoulder, back blast, 9-12 s)
    fire the shots that cost a shield. Squads: an E-Web, then by chance (35 % + 15 % an alarm
    segment) a launcher, the rest rifles; bunker waves 25 % E-Web, 20 % launcher.
  - Troopers move a little (draw_trooper, no extra lines): standing, the weight shifts from
    foot to foot (the free knee bends), the shoulders breathe; recoil on a shot; running, the
    arms swing. Seen on stills only. No-fire hits walker rounds 1/3/5: 14/18/18.
  - Speeder bikes on their own lanes (owner: they came up the middle, straight in front of the
    sight): `bike.lane`, one of +-5.5 / 9 / 13 m beside our line (+-0.75), clear of the live
    bikes' lanes (3 m), the other side preferred; they come up from behind 20-38 m back along
    it, then weave +-4.5 m round it with 0.7 of the jink (was: weave +-9.5 round our own line).
    Headless the autopilot scores less (round 1 9400 -> 6900, still 6/6 letters).
  - TIE spawn checked against WSCPU.MAC (NWASHP / ADASHP / TBG): ours is the same (7C00 ahead,
    Y/Z in 400 steps, facing us, a new one when fewer than 3 live). That a TIE often sits in
    the middle of the screen is 1983's AIM (STWSP1 turns the view at the first live TIE all the
    fight); ours copies it (capped at `AIM_RATE` 1.06 rad/s). Not changed; owner to decide
    whether to weaken it (a deviation from 1983).

- 2026-12-06 batch, check on the cabinet:
  - Voices quieter (`VOICE_LEVEL` 1.25 -> 0.80, music ducked less: `MUS_DUCK` 0.21 -> 0.32).
  - Speeder: AT-ST gun port 1.3x easier to hit (`walker_port_hit` takes a `grow`; bunker
    level unchanged at 1.0); escaping scouts speed away faster (+18 m/s, then +40/s to +70).
  - Tunnel: from wave 2 a wall turret between obstacles by chance (45 % wave 2, up to 85 %).
  - ESB star shot (AT-ST): all four ROM pictures (39C6 was missing) in ESB's play order, turning
    clockwise 15 deg every second screen (was three, counter-clockwise, half speed); the burst's
    hexagon every screen, clockwise (`extract_esb.py` regenerated `esb_rom.h`).
  - Shield gauge exactly as 1983 (WSGAS.MAC VWGAS / GSVNEW / VWGONE, WSVROM "GAS GAUGE";
    owner 2026-12-06: "exactly, size and all"): 1983 screen 1020 x 1212 vector units mapped
    onto the board, top line at VGRW0, wedges VONM 3n,-n (10 across, 15 up), ticks GSBk
    (3 and 6 to the diagonal), TGCLR colors at default brightness, bright 20 frames after a
    refill; hit animation frame by frame at 15 Hz (old gauge flashes 10-old frames, old
    upstroke covered one frame, the flashing top line TGDRW shrinks over 2n frames, the
    numeral flashes); SHIELD GONE double size in VJMFL. JEDI status line moved to y 3330 so
    the 9-shield gauge clears it. Our font, size 92 for the numeral and SHIELD (owner: bigger).
  - ESB star shot verified in ESB's listing (IRQ RA.0:EC1C, table B952 = 3AE4, 3A82, 3A28,
    39C6, index up, every 2nd screen) and by plotting the four pictures: 15 deg clockwise each.
  - AT-ST (bunker) level: the bunker countdown is 10 s (was 25, less per wave); warning at 5.
    `TIME_BONUS` 250 a second left unchanged, so that bonus is smaller now.
  - Space: distant rebel ships (Mon Calamari, Nebulon-B, corvette) drawn with their long edges
    only and no engine glow beyond 4 radii (`make_lo`, models.c; edges 214/125/120 -> 88/53/54);
    space level max lines per frame ~4200 -> ~3000 headless.

- Deploy the 2026-12-05 build (`sh tools/deploy.sh`; the cabinet was off) and check there: the
  tunnel's blue stray lines and wobble, the yoke centre kept in `rtj.ini`, the initials sight,
  F2 / TAB, the new gauge and transmission box, the walking AT-STs (fair to hit?), the softer
  wave 2 in the speeder chase, the death sequence's length.

- JEDI letters (jedi.c): play them on the cabinet. Check the award animation and the Force box
  against ESB by eye, and whether ESB's quotas (6 from wave 1) are too easy for our denser
  levels. Owner to listen to `esb_07.wav` / `esb_2A.wav` (ESB's letter line and bonus tune) and
  name samples for them; the higher-wave offer needs round 4+ with the JEDI bonus: play it once.

- Play the new order by hand: scout escape timing (is it missable but fair?), bunker waves,
  generator hits, Ackbar briefing length.

- Restore or recreate `CMakeLists.txt` (target `rtj`, sources in `src/`, VectorPie SDK at
  `F:/Star Wars New/external/VectorPie/sdk`, post-build copy of `SDL2.dll`, `game.ini`, `run.sh`,
  `package/sounds`).
- Play wave 2 by hand on the cabinet: the closer TIEs, trios, brighter shots (2026-12-04); the
  autopilot takes 14 hits in space round 5 now - check whether later rounds are too hard.
- Watch the bunker level on the cabinet for dropouts after the simpler figures.
- Deployed 2026-12-05 (checksum matches, runs at ~34.5 fps, ~920 vectors in the attract); look
  there: speeder trunks and bushes, the destroyer's LOD switch, the bunker countdown, the
  AT-ST hedge. The bunker level reaches ~4600 lines max in round 3 (headless), the speeder
  ~4550 in round 4: watch for dimming. Also the Tydirium opening, SHIELD GONE and the death
  sequence.
- Listen to the new samples (Falcon Laser 9 takes, Tydirium voices, Shield Deactivate, Shuttle
  Flyby) and the opening's cue timing against the voices' lengths.
- The death now stops the music for 2 s (explosion only), then Obi-Wan, then Ben's theme; see whether the
  continue/high-score flow still feels right.
- Speeder autopilot is weak from round 4 (few kills, 11-21 hits, also before the trunks);
  check by hand whether the fallen trunks (from wave 2) are fair.
- Optionally decode the 1983 choreographies (alien.c / ROM tables) for exact TIE paths.
- AT-ST walk: the license of the "Star Wars AT-ST Rig" (Animworks; zip
  `Star_Wars_AT_ST_Rig_Animworks-2x2wuj.zip`, no license file inside) is unknown - find out
  where it came from and credit it as its terms ask (see "AT-ST walk cycle" above). Not yet seen
  from the side or close up in motion, only on still frames from behind. The rig also has
  footstep sounds (`sound/ATST-Walk1/2.wav`), unused. "ATST Animated" by Haydn_Brown (Sketchfab,
  CC BY 4.0, in `F:/_ref/atst/`) turned out to be rigged only, without any animation (checked in
  the `.glb` and the `.blend`); nothing of it is used, so it needs no credit.
- Listen-test the modern mode and tune `SMP_DEF` gains.
- Core run: tune slot widths / tube radius by hand (now: slot 1.05 m half-width shrinking per
  wave, tube 2.7 m radius); the explosion draws up to ~250 circles of 28 lines a frame (as the
  1983 AVG did) - check the USB-DVG copes on the cabinet.
- 2026-12-13, owner: "the tallies between the levels have too much on them; only the most
  important points (not the next level either); bonus points flash in the colors; SHIELD GONE
  too; important things in play flash in the colors; look where 1983 does it". 1983
  (TCMES.MAC): VJMFL, colors 1-7 a frame, steady, for SHIELD GONE, COUNTDOWN, BONUS FOR
  REMAINING ENERGY, 5,000 X, ADDED TO DEFLECTOR SHIELD, SHIELD AT FULL STRENGTH, STARTING WAVE
  BONUS, DEATH STAR DESTROYED, CLEARED ALL LASER TOWERS, EXHAUST PORT AHEAD/MISSED, USE THE
  FORCE, THE FORCE IS WITH YOU, PULL TRIGGER TO START. Now (NOT DEPLOYED):
  - `color_flash(d, t, k)` (common.c), the same seven colors as main.c's `color_mfl`.
  - Tally (`draw_mission_clear`): gone are the level titles ("... COMPLETE", "SHIELD GENERATOR
    DOWN"), TOTAL SCORE, STAGE POINTS (the HUD score counts up above, as 1983), JEDI LETTER
    EARNED, "NO BONUS" lines, the next stage. Left, all flashing: DEATH STAR II DESTROYED
    (core only), BONUS FOR REMAINING SHIELDS / 500 X n / +bonus, JEDI BONUS +20,000 (word
    complete), TRANSMISSION BONUS +n (speeder), DIFFICULTY / CONTINUED PLAY BONUS +n, n ADDED
    TO DEFLECTOR SHIELD / SHIELD AT FULL STRENGTH. Timing unchanged. Still checked (snap_ui).
  - In play: every `alert_show` message stands steadily in the flash (was on/off in one
    color); the view's name uses the new `alert_note` (its own color, on/off as before).
    Walker countdown number and words flash (box and bar keep their colors); speeder
    "TURRET BONUS!" flashes. SHIELD GONE already flashed (VWGONE); unchanged.
  - Levels 0 and 2 won after it; alerts in play not seen on stills (demo hides most).
- **DEPLOYED 2026-12-13** (md5 ea46b4ef, game running): the last three TIEs before us on the
  Death Star approach, the longer Falcon flight after the Death Star, the shortened flashing
  tally and the flashing messages in play (all marked NOT DEPLOYED above). Owner to play-test.
- 2026-12-13, owner (NOT DEPLOYED):
  - Tally: "everything flashes now, only the bonus points should light up". 1983's tally
    (VEWNXT) in fact has every line in VJMFL; owner's way now: the words steady (yellow; the
    shield line green, DEATH STAR II DESTROYED yellow), only the points flash (`text_pts`,
    main.c: the +amount of a line in `color_flash`, the big shield-bonus sum too).
  - Speeder chase: the transmission box right under the shield gauge (`TBY0/TBY1` 2980..3400,
    was 2840..3290 under the JEDI line); under it, while a signal is in the air, "JAM THE
    SIGNALS WITH THE THUMB BUTTONS" in the flash (56 high); the JEDI line under that
    (`jedi_draw` status y 2715 in level 0, 3330 elsewhere). The signals now fly up to the
    box's new bottom (SIG_TOP = TBY0). Stills checked: no overlaps. Forest round 2 won.
- **DEPLOYED 2026-12-13** (md5 4ba15a8b, game running, 42.7 fps, ~916 vectors in attract,
  no dropped lines): the steady tally words with flashing points, the transmission box under
  the shield and the jam hint (entry above). Owner to play-test.
- 2026-12-13, trailer (owner): `trailer/rtj_trailer.mp4`, 38.8 s, 1920x1080: the owner's
  words as a crawl (silent, 11.5 s), the game's logo as the attract music (PMATR) starts, then
  13 cuts of 1.5 s from the forest, space (rounds 1, 3), walker and core, ending on the
  space approach and the reactor's explosion; music fades out with the picture. Made with the
  new `rec=` / `rec_scene=` options (main.c, test only, nothing changes in play) and
  `tools/make_trailer.py` (RESUME.md). Known: only music, no sound effects; one forest cut
  still shows the "FULL TRANSMISSION SENT TO EMPIRE" message; the cuts are picked by
  score gain, not by hand.
- 2026-12-13, owner (DEPLOYED 2026-12-13, md5 b3ad8606, game running, 42.4 fps, no dropped
  lines): the walker's own shots came up from the screen's bottom
  edge through the cockpit console. The cockpit now hides them: `W.cab_sill` (game.h) is the
  window's lower sill on screen (lvl_walker.c sets it as it draws the cockpit, 860 + bob;
  0 in the other views), and `draw_lasers` (main.c) starts a walker beam where it crosses
  it. Walker round 2 won (47.5 s, 16280, as before); stills: the beams start on the sill.
- 2026-12-13, owner (DEPLOYED 2026-12-13, md5 44c64532, game running, 43.3 fps, no dropped
  lines): the scene still showed through the walker cockpit's lower
  left and right corners: the console occluder's slanted sides (580/3515 at the sill down to
  the screen's bottom corners) and the cheeks' bottom edge (y 860) left a triangle open on
  each side. Two triangles close them (models.c, `draw_walker_cockpit_interior`). Walker
  round 2 won (47.5 s, 16280, as before; avg lines 1187 -> 1175). Not checked on a picture.
- 2026-12-13, owner (not deployed yet): a glitch at the first big Star Destroyer, flying
  straight at it, "something flickers". Cause: the hidden-line pass (v3d.c) fitted each
  occluder face's depth plane w = 1/z from its screen points; a big face reaching behind us
  (the destroyer's deck wedge over the bow) is cut at the near plane into points millions of
  units off screen, and in float the fit went wrong by up to 38x (the margins are 1.2-3.8 %).
  The deck's lines were hidden or shown at random: in the recording (space r1, frames
  887-888) the near deck vanished for two frames and came back. Now
  `v3d_occlude_face_view` gives the plane exactly from the face in 3D (Newell normal,
  double; `add_poly_screen` takes it as `abc`); screen-only occluders still fit as before.
  Measured over the whole space level: worst plane error 38.4 -> 0.0005. Same recording:
  the deck stays. All levels won headless (L0 r1 52.0 s 6900; L1 r1 42.7 s 17706; L1 r3
  56.9 s 24441; L2 r2 47.5 s 16530, was 16280; L3 r1 49.0 s 7540). Not seen on the cabinet.
- 2026-12-13, owner: the current package into their Google Drive games folder (beside the
  other .vpk). `rtj-0.3.1.vpk` (15 MB; Pi build md5 6d2c1041, with the destroyer fix above;
  game.ini, rtj, run.sh, marquee.png, sounds) copied to
  `G:\.shortcut-targets-by-id\1N5vPb5K46OlYJ-xtTOY6IWD4E5GqMYiS\games` (the target of
  `Meine Ablage\games.lnk`), md5 c9f021d2 checked there. Version still 0.3.1, as the
  cabinet has: INSTALL GAMES offers only newer versions, so it will not offer this one over
  the installed game. See RESUME.md for how it is packed.
- 2026-12-13, owner (not deployed yet): the speeder level's trunks, open at the bottom, were
  hard to make out. `draw_tree` (models.c) closes them with one line across the foot, the
  last on its fixed way round (down the right side, then across: no extra jump). Near trees
  only (under TREE_DETAIL, 110 m); far trees stay one centre line. The walker level draws
  the same trees and gets it too. Beam path (VP_STATS, lit + blank): speeder r1 356k ->
  359k, r3 376k -> 379k, walker r2 422k -> 423k (max 649k -> 657k). All three won as
  before; a still shows the trunks closed.
- 2026-12-13, owner (not deployed yet): a friend's original Star Wars yoke did not reach the
  screen's bottom edge; the game learned only the yoke's middle. Now it also learns its ends
  (main.c, `read_yoke`): each way the furthest raw reading reached (two readings running,
  so no single spike) is `yoke_reach` and, once it is at least half the axis' nominal
  way, that way's edge (`yoke_span`, a hair inside the stop: x 0.97). Only ever widened and
  kept in rtj.ini (`yoke_reach_left/right/low/high`, raw; 0 = not yet; saved at most every
  1.5 s while it grows), so pushing the yoke to its four stops once is enough. Delete those
  lines to learn again (a new yoke). Yoke read directly only; a stick action as before.
  Checked: the formulas compiled on their own (a yoke stopping at -0.80: -0.80 -> -1.00
  after one push, -0.80 before; a one-reading spike to -0.95 ignored; a push under half
  not taken); all four levels won as before. No yoke on the PC: not tried with one.
  Also: in free play every button that fires (the fire and thumb buttons as bound,
  `menu_fire_presses(in, 1)`) starts a game from the attract pages; before only START and
  p1_button1 (not one of the yoke's own buttons). Not tried with buttons.
  Then (owner): the calibration in the test menu and at the first start. `calib_step` /
  `calib_draw` (main.c): YOKE CALIBRATION, the axis' whole way as a grey box, the way
  reached so far cyan, the yoke as a cross, LEFT / RIGHT / UP / DOWN green once past 0.4
  raw; "PUSH THE YOKE TO ALL FOUR STOPS", then "NOW LET GO OF THE YOKE" (still for 45
  readings near the middle: that is the middle), then the middle and the four ends are
  saved (`yoke_calibrated = 1` in rtj.ini) and "CALIBRATED - FIRE TO GO ON". Test menu:
  CONTROLS, YOKE CALIBRATION (menu.c `TS_CALIB`, hooks to main.c; Backspace leaves,
  nothing kept). First start: with a yoke found in the first 3 s and `yoke_calibrated`
  0, `ST_CALIB` before the attract; START skips, 60 s untouched goes on (asked again next
  start). No yoke: as before. Checked headless with `test_calib=1` (a made-up yoke whose
  low end stops at -0.80): the three steps came in turn, ends -0.919 / +0.918 / -0.799 /
  +0.949, raw -0.80 low -> -1.000; nothing saved in that test. A normal start without a
  yoke stays in the attract; all four levels won as before. Not tried with a real yoke
  nor in the menu (no yoke on the PC).
  Then (owner: an original yoke's spring does not centre it well and may rest crooked for
  long): the middle is halfway between the stops learned, not where the yoke rests (letting
  go only ends the calibration), and once calibrated it is no longer learned at rest in
  the attract. It changes only by a new calibration in the test menu; the ends can still
  only widen in play. test_calib: middle -0.001 / +0.075 from the stops, the yoke resting
  at +0.04 / -0.03 aims +0.016 / -0.097 (the sight shows where the yoke really stands);
  space r1 and walker r2 won as before.
- Scenes between the levels (owner 2026-12-13): every button skips them (after 2 s, as
  before): `skip_pressed` = fire, START or any fire part as bound (the yoke's triggers and
  thumbs); ST_BRIEF, ST_SHUTTLE, ST_FLEET. Not tried with real buttons. The fleet's warp
  scene has no words below any more (REBEL FLEET - STAGING AREA, JUMP TO HYPERSPACE,
  ENDOR SYSTEM - DEATH STAR II out); checked in a `test_fleet=1` recording.
- Package 0.3.2 (owner 2026-12-13): `rtj-0.3.2.vpk` (15 MB, md5 582ae80a; Pi build md5
  814e03f3) in the Drive games folder next to 0.3.1, with everything above since 0.3.1
  (destroyer fix, trunk feet, yoke reach and calibration, fire starts free play, all buttons
  skip the scenes, the warp scene without words). Same 241 entries as 0.3.1, `rtj` and
  `run.sh` 755. Not on the cabinet yet (not deployed).
- Version 0.3.3 (owner 2026-12-15): everything since 0.3.2 (shield cap as 1983, transmissions
  shot by laser, the new yoke calibration, slimmer Ewok village, HUD count clear of the gauge,
  stormtrooper run cycle, more Chewbacca, magenta Interceptor, all buttons start, scenes skip
  after 0.3 s). **Deployed to the cabinet** (Pi build md5 13b43a46; runs, 50.9 fps in the
  attract). Package `rtj-0.3.3.vpk` built (15 MB, md5 4cb53f34, 241 entries, `rtj` and
  `run.sh` 755) but **not yet in the Drive folder**: Google Drive for desktop was not
  running (no `G:`). It lies in the session scratchpad; rebuild with the pack script if gone.
- **Version 0.3.4 (owner 2026-12-15): deployed to the cabinet** (Pi build md5 fadbc09d; 231
  sound effects load there, 50.9 fps in the attract). Package `rtj-0.3.4.vpk` (15 MB, md5
  6e099688, 270 entries) in the session scratchpad, **not in the Drive folder** (Google Drive
  for desktop still not running; 0.3.3 never went there either). Contents, since 0.3.3:
- **In 0.3.4 (owner 2026-12-15):**
  - The bunker countdown about twice as big (box 1980 x 760, seconds 360 high, words 72;
    `BK_*` occluder grown with it); the alerts moved under it (`alert_y` 2280). Still clear of
    the shield gauge at 9 shields (still looked at).
  - Chewie and the Ewoks +5 dB (`SMP_DEF` gain 1.45, were 0.80; they go through the voice level
    0.8 on top, so they were the quietest voices); the AT-ST's Ewok calls at volume 1.0 (were 0.8).
    Not checked by ear; the soft-limited takes peak at -1 dBFS, so loud ones may clip a little in
    the mix.
  - Chewie 12 takes a call (roar, growl, moan; were 5; `SMP_TAKES` 12), the first five
    unchanged (same audio). New `ewok_laugh` (Ewok Laugh): now and then a walker down (35 %,
    else Chewie roars at 70 %); new `ewok_scream` (Scream 1, 2A, 2B, 3, 4): a hit, 30 % an Ewok
    screams, 35 % Chewie moans, else nothing. New takes made with `convert_sfx.py`'s own
    processing (one entry at a time; the script needs Python 3.10, the one with soundfile).
  - The Ewok at the chase's end comes up at the left edge (x 900, size 1100, sliding in from
    the edge as he jumps) instead of the middle, with his battle cry (new `ewok_battle`: Battle
    Cry 1, 2A) as he jumps; the village's cheer at 5.9 s (was the whoop at 3.85, cheer at 5.0).
  - 231 film sound effects load (were 202). All checked levels won as before.
- **Version 0.3.5 (owner 2026-12-15): deployed to the cabinet** (Pi build md5 24b0a2a5; 231
  sound effects, title 50 fps, no dropped lines). The attract demo's play runs 35-45 fps there
  (send 22-30 ms at 310-390k lit+blank): the 50 Hz budget looks nearer ~290k than 400k (as
  measured 2026-12-06, the forest levels were already at 36-46 fps). Package `rtj-0.3.5.vpk`
  (15 MB, md5 cf86124c, 270 entries) in the session scratchpad, not in Drive (no `G:`).
- **After 0.3.9 (owner 2026-12-15), deployed as 0.3.10:**
  - Trees (models.c draw_tree, both forests): the detail no longer pops at 110 m; over
    95-125 m the trunk's sides close into one middle line, the branches and the foot line
    shrink into the trunk (`kd`). Far off the crown loses every other point over 140-180 m
    (`kc`, 4 lines of 7), and bushes' twigs shrink away over 60-80 m: the AT-ST level's
    lines avg 1,095 -> 1,071 (wave 1), 1,408 -> 1,386 (wave 4); the chase 704 -> 713
    (the detail band reaches 15 m further). Beam not measured on the cabinet.
  - The AT-ST cockpit: the left cheek's occluder now reaches the top edge (the brow's
    slanted end left a triangle over it where the forest showed; the owner saw it "top
    right"; on the PC it was top left). 211 frames of wave 4 checked: both top corners clear.
  - At the bunker: a red arrow blinks beside the countdown box (5 Hz) for each side where
    a walker is out of the window (projected x < 560 or > 3540, or behind). Seen in a still.
  - Headless: all won (chase 1/4, space 1, AT-ST level 1/4, core 4).
  - (2026-12-16) Waves fixed: the core run's blockades drew from the level's one sequence
    (frnd) together with the TIEs' timers, so the frame times (43-50 fps on the cabinet)
    decided the order and a wave was not always the same. Now each blockade draws from
    its own seed by where it stands (`ob_rs`, rng_seed by z), each TIE by its count
    (`pu_rs`, `pu_n`); after a missed port the same stretch comes again. The AT-ST level
    already drew everything from per-position / per-count seeds. Still varying by play:
    the troopers and walkers sent at the bunker depend on how many still stand, and the
    alarm from the chase adds some.
  - (2026-12-16) The reactor turns in 2 s (9 down to 6.4 s): its port faces the ship at
    234, 150 and 66 m (the last cut short by the decision at 60 m): two to three chances,
    each ~0.8 s; PORT_SEEN grows with the wave (+-72 degrees wave 1, +-58 wave 6). The
    autopilot still hits on the first pass (waves 1, 4, 6).
  - (2026-12-16) Voices +1.9 dB (VOICE_LEVEL 1.00, was 0.80), the music under them -13 dB
    (MUS_DUCK 0.22, was 0.32). Not heard yet.
  - (2026-12-16) The AT-ST level: a walker's window takes one shot only within 40 m, from
    there 2 .. 10 by range; its body its hp (3-5) plus up to 8 by range (`dmg`). Chase
    AT-STs unchanged (window only, up to 10 by range). Won: waves 1, 4, 6.
  - (2026-12-16) The space level's TIEs: two firing at once is 1983's: TGPROB (WSCPU.MAC)
    allows 1 shot in flight at WV_HRD 0-1, 2 at 2, 3 at 3, 4, 5, 6 from 6; any TIE with a
    free gun fires. Ours uses the same table (lvl_space.c); MEDIUM now starts at WV_HRD 5
    (5 shots). Unchanged.
  - (2026-12-16) The AT-ST level's trail was nearly empty on MEDIUM (the owner: its
    first walk had no fallen tree, three mines): 300 m with places from 110 to 255 m every
    30-48 m = about four, trees at 30 % in round 3. Now places from 70 m (110 in round 1),
    every 30 - 2.5 x (round - 1) .. +12 m (16 m at least); trees 30 % (round 2), 45 % (3),
    50 % (4+) and never more than two places without one from round 2 (`no_tree`); mine
    rows 1-3 in round 3, 2-3 in 4-5, 2-4 from 6. Counted: round 1 4 places / no trees /
    4 mines; round 3 (MEDIUM's start) 7 / 4 / 6 + 2 between; round 4 7 / 3 / 10 + 1;
    round 6 9 / 5 / 9 + 5. All won (rounds 1, 3, 4, 6).
  - (2026-12-16) The chase: under each scout's fly-by (bike_flyby: 74-Z Flyby 1, 2, 3,
    14, 15) the pack's "74-Z Multi-Flyby" quietly (`bike_multi`, 0.30, not again within
    1.8 s): 239 sound files. Our own engine was already the pack's (74-Z ENG 3C inside,
    ENG 2B outside, bike_eng_int / _ext). Not heard yet.
  - (2026-12-16) Speeder sounds from the owner's own recordings (kept in
    `tools/sfx_own/`): the shots (`bike_gun`, the two shots of speederbikeschuss.wav cut
    apart at the silence, `split` in convert_sfx.py) alternate, the next cutting the one
    before, the last ringing out whole (main.c fire_laser); the engine (speederengine.wav,
    14 s looped, `bike_eng_int` muffled at 2.2 kHz, `bike_eng_ext` plain) replaces the
    pack's loops. A short swish (`tree_swoosh`, 8 "Projectile Whoosh" takes) when a trunk
    passes within 7 m, louder the closer. The chase starts from a stand: full speed
    (BIKE_SPEED 48) in ACCEL_T 2.5 s with "74-Z Accelerate" (`bike_accel`).
    Bug found and fixed: end_z was taken from the speed at the start (0 since the
    start-up), so for a while no trunk or turret was placed (the 26,478 of wave 4 came
    from that).
  - (2026-12-16) Tree tunnels in the chase, as the owner wants them: a hollow fallen
    trunk, rather tight. Wave 3-4 once (at 52 % of the way), from wave 5 twice (38 %,
    70 %). An octagon (TUN_R 3.8 m to the corners, its floor on the ground), 80 m long,
    rings every 8 m, the wood's thickness at both ends; each side its own solid, the
    faces put behind the lines from whichever side the camera is (tun_cam_in), no
    horizon line while inside. Placed on our line as it comes near (tun_x), trees and
    trunks cleared round it. Gone in at the mouth: its wall hits and pushes back in;
    past it: its rim or side hits and pushes out. No signal is sent from 40 m before
    to its end.
    Leaning trunks (kind 5, cell_lean) from wave 4, a few a run: fallen against a
    standing trunk up to about 8.5-10 m, ending at that trunk's side (not drawn
    through it); ride under where it is high, not near the foot.
    Headless won waves 1, 3, 4, 5, 6 (r1 12,125 / 0 hits, r3 20,092 / 5, r4 11,601 / 9,
    r5 176 / 6); the autopilot scores little in waves 5-6, as it does without the
    tunnels (243): its limit, not the level's. 248 sound takes load. None of it heard.
- **Package 0.3.16 (owner 2026-12-20): in the Google Drive games folder**, not deployed to the
  cabinet. `rtj-0.3.16.vpk` (md5 e391ad17, Pi build md5 20aafb49). Not test-installed.
- **After 0.3.15 (owner 2026-12-20): in package 0.3.16, not deployed.**
  - Speeder: the village ending 4.9 s (was 8), 3.6 s when a signal got through (no Ewok then), plus
    ST_FINISH's 2.6 s fade; the cheer at 4.7 s (was 5.9). AT-ST 500 points (was 150).
  - The selection's bonus (and the continued game's) is paid after the whole first wave, with the
    Death Star's tally (`diff_bonus_due`), as 1983 (SCRWAV in PHENXT); was after the first level.
    Shot down before that: no bonus, as 1983. Checked headless: pending after levels 0-2, paid after 3.
  - Space, the red TIE: the view picked the first slot again after every kill or hit, 1983's AIM goes
    on to the next slot. Traced against the 1983 port (same shooting rule, 36 runs of ours, 120 of
    1983 a wave): wave 3, followed again within 4 s of a hit 22 % before, 7 % now, 1983 11 %; median
    time between two hits on him 73 frames before, 109 now, 1983 109 (15 a second). The kick, the
    tumble and his programme are as 1983. The trace covers the TIE fight, not the destroyer run.
  - Checked headless: L0 and L1 won at 1, 3, 5, L2 and L3 at 3. Space autopilot hits 0 / 1 / 11 (9
    before). Not played by hand.
- **Version 0.3.15 (owner 2026-12-20): deployed to the cabinet** (Pi build md5 c7c6b80b; 246 sounds
  load, it runs at 50 fps, no dropped lines; the first stats line read 42.6, as at 0.3.13: start-up).
- **Package 0.3.15 (owner 2026-12-19): in the Google Drive games folder**. `rtj-0.3.15.vpk` (md5 9780a650, Pi build md5 c7c6b80b). Not test-installed.
- **After package 0.3.14 (owner 2026-12-19: the speeder level on HARD is too much at once): in
  package 0.3.15, deployed 2026-12-20.**
  - Bug fixed: `game_hard` and `W.wave` doubled the start wave (from the time the planets were
    numbered 1, 2, 3) though since 2026-12-15 they start at 1, 3, 5. On moderate HARD began at
    W.hard 9, MEDIUM at 5; now 5 and 3, as 1983 (GM.WAV 4 and 2 + the setting). A game from
    wave 1 is unchanged (1, 3, 6, 10, 15). It eases every level on MEDIUM and HARD, the core
    run least (it goes by the wave itself); the JEDI continue (`cont_wave`) starts softer too.
  - Speeder: trees at most 0.35 a cell (`tree_p`; was 0.40, so waves 4 on), signals at once 2 up to
    level round 4 (was 3 from 3), from wave 3 on 0.4 s between any two enemy shots (`enemy_fire`,
    SHOT_GAP). By the formula HARD has 4 shots in flight (5), one AT-ST (2), fewer logs.
    Enemy shots a ride, headless: HARD 29 (39), MEDIUM 16 (15), wave 5 from wave 1 100 (147);
    none closer than 0.35 s (8 / 1 / 98 before).
  - Space: the destroyer's guns by the wave (`rk_sd` = rk + (W.wave - 1), at most 5), as W.hard
    no longer tells HARD from wave 3: HARD 23-24 turbolaser shots (25), MEDIUM 14 (16). The second
    destroyer comes by W.wave (wave 3 on); by the level round MEDIUM would have lost it.
  - Checked headless: all four levels won at waves 1, 3, 5 of the selection and wave 5 from 1.
    Not played by hand; the autopilot's hits say little (speeder HARD 7, before 6).
- **Package 0.3.14 (owner 2026-12-19): in the Google Drive games folder**, not deployed to
  the cabinet. `rtj-0.3.14.vpk` (15.7 MB, md5 8ceeb5a2, 285 entries; Pi build md5 dbd7d565),
  packed with the new `tools/pack.py`. Not test-installed with INSTALL GAMES.
- **After 0.3.13 (owner 2026-12-18): in package 0.3.14, deployed with 0.3.15.**
  - Speeder, hollow trunk: each of its sides takes its face behind its own lines from
    where the camera is (inside that side's plane: 1.08, else 0.97), so the inside
    shows through the mouth while we ride up; before, it popped in only once we were
    in. Riding through it pays 500 (score pop, HOLLOW TRUNK BONUS, R2 sound).
    Headless the walls showed inside before too and the beam is lower in it (avg 53k
    lit units against 88k in the forest); what the cabinet lost is not known for sure:
    check it there.
  - Speeder shots louder (fire_laser 0.55 -> 0.95).
  - Space: the destroyer's guns by the wave's whole difficulty W.hard, in which the
    selected starting wave and the operator's setting are (rk_sd = rk + 0.45 x
    (W.hard - 3), at most 5). The owner meant the selection's wave 5: there it did not
    fire once on the cabinet. Headless (autopilot aims at the turrets, so they are in
    sight) it fired 16 times over both destroyers there, all views alike; no fault that
    stops them was found, they were only no keener than wave 4 (rk 2.0). Shots over
    both destroyers now: wave 1 1 (as before), start 3 16 (was 15), start 5 25 (was
    16), start 5 HARDEST 27, start 1 wave 5 35 (was 23). Check on the cabinet that
    they are seen. New test arg `test_start=W` (the selection's starting wave, not
    saved; needs test_round >= W).
  - AT-ST trail: far off at most two walkers at once, single, not in pairs; near ones
    from the sides, left and right by turns, 75 m ahead at TRAIL+20, each on its own
    lane where no tree is set (in_side_lane, gap 34-58 m by the wave); each walker
    fires more (3.6 s less 0.45 a pace step, at least 1.3 s; was 4.6 / 0.4 / 2.0).
  - Checked headless: L2 r1/r3/r5 won (17,997 / 14,114 / 13,276; 0-2 hits); L0 r3, r5;
    L1 r3 and r3 HARD; L3 r3 won. Stills: the trail's walkers out on their lanes,
    the trunk from approach to exit. None of it heard.
- **Version 0.3.13 (owner 2026-12-18): deployed to the cabinet** (Pi build md5
  42742966; 246 sounds load, it starts and runs; no dropped lines; the first stats line
  read 41.8 fps, not checked further). It holds the attract enemy showcase below.
- **After 0.3.12 (owner 2026-12-18, written outside this tool, checked here): deployed as 0.3.13.**
  - Attract: the training-manual page (PG_ATST_MANUAL, main.c draw_atst_manual) shows one
    enemy per attract round in turn (G.manual_enemy / manual_next; MAN_BIKE, MAN_ATST,
    MAN_TIE, MAN_INTERCEPTOR, MAN_DESTROYER, MAN_DEATHSTAR, SECTION 2.1-2.6), each with its
    turning model, four red lines, a flashing fifth and the points line. `test_manual=1`
    shows all six for 1.5 s each and quits. Point lines match the levels (bike 25, AT-ST 50,
    TIE 100, interceptor 200 a hit, turbolasers bonus, core 2,500).
  - Checked: PC and Pi build without warnings; test_manual stills of all six; 170 s of the
    attract loop; levels 0-3 at round 3 won (20,092 / 30,320 / 16,086 / 7,803).
    The interceptor turns close to the camera and fills much of the left half at some
    angles; not seen on the cabinet.
- **Version 0.3.12 (owner 2026-12-17): deployed to the cabinet** (Pi build md5
  6383ec65; 246 sounds load, it starts and runs; no dropped lines). In it:
  - Attract: the demo's play scenes draw the attract's whole top bar (draw_attract_top:
    high score, GAME OVER / PRESS FIRE TO START, FREE PLAY, credits) instead of the
    game's HUD (no score, shield gauge, range, wave or JEDI letters); the top stays the
    same on every attract page. The speeder chase's transmission box (the level's own
    drawing, under the bar) still shows. Checked in stills of the whole attract loop.
- **Version 0.3.11 (owner 2026-12-17): deployed to the cabinet** (Pi build md5
  cdd15243; 246 sounds load, it starts and runs; no dropped lines). In it:
  - Attract: the demo's play scenes show at the top middle the same GAME OVER /
    PRESS FIRE TO START (or INSERT COINS) as every other attract page
    (`draw_attract_prompt`, main.c, 0.8 size at y 4000 above the shield gauge); the
    hint at the bottom (draw_start_hint) is gone. Checked in stills of the whole
    attract loop: speeder, space, AT-ST and core scenes.
- **Version 0.3.10 (owner 2026-12-17): deployed to the cabinet** (Pi build md5
  3b9cadc4; 246 sounds load, it starts and runs; no dropped lines). It holds all of
  "After 0.3.9" below. No .vpk package this time: the pack script lived in the
  session scratchpad, which has been cleared.
- **Version 0.3.9 (owner 2026-12-15): deployed to the cabinet** (Pi build md5 53340491;
  238 sounds, it starts and runs; no dropped lines). Package `rtj-0.3.9.vpk` (277
  entries) in the session scratchpad, not in Drive (no `G:`).
- **In 0.3.9:**
  - AT-ST windows: up to 10 shots by range (was 5): 1 + distance x 10 / view range.
  - The AT-ST level: mine rows of 1 (rounds 1-2), up to 2 (3), up to 3 (4-5), 2-4 (6),
    3.5-7.5 m apart (were 1-2); from round 3 a mine between the obstacles too (25 % +
    15 % a round); `add_mine`, MAX_OB 20 (12).
  - The selection: MEDIUM starts at wave 3 (was 2), HARD at wave 5 (was 3: from 5 the core
    run has every blockade (stg 6), the chase two AT-STs, the AT-ST level round 4+). Labels
    WAVE 3 / WAVE 5; bonuses 100,000 / 250,000 as before; the JEDI quotas stay 6 / 8 / 10
    per planet (jedi.c).
  - The core run, later waves: doors and slots slide slowly across the shaft (0.9-1.5 m/s,
    half that up and down, turning at the edge of their room): half of them in wave 4,
    80 % from wave 5 (counted: wave 3 none, 4 three, 6 twelve). The TIEs and the autopilot
    follow the moving openings.
  - Headless: all won (core waves 4-6, AT-ST level 1/3/4/6, chase 1/4, space 1); the
    selection screen not tried.
  - The AT-ST level's troopers behind trunks no longer slide out and back standing (the
    owner: "wie auf einer Schiene"): they run out and back with the run cycle (`mv`, the
    way they go; draw_trooper's run and heading), a little slower (2.4/s of the 1.9 m
    step, was 3/s) and eased at both ends. Seen in a still sequence; AT-ST level waves 1
    and 4 won.
- **Version 0.3.8 (owner 2026-12-15): deployed to the cabinet** (Pi build md5 e074bde9;
  238 sounds, it starts and runs; no dropped lines). Package `rtj-0.3.8.vpk` (277 entries) in the
  session scratchpad, not in Drive (no `G:`).
- **In 0.3.8:**
  - AT-STs (the speeder chase and the AT-ST level): the cockpit window no longer takes one
    shot at any range. It needs 1 + distance x 5 / view range shots (`w->pt`), 5 at most:
    the chase 1 within 34 m .. 5 from 136 m (view 170), the AT-ST level 52 m steps (view
    260). Each hit flashes it white as before; in the AT-ST level a window hit is also a
    body hit. Headless: all won; the AT-ST level wave 1 18,957 (19,201), wave 4 15,467;
    the chase wave 1 unchanged (11,900), wave 4 548 with 9 hits and no letter (5,944, 5
    hits, the letter with one shot): the autopilot spends its shots on far walkers and the
    signals get through (full bar, no bonus). Harder, as wanted; watch it on the cabinet.
  - The core run: no wall guns any more (owner: "geschütze aus dem tunnel raus"; no
    OB_TURRET spawned - its update/draw/shoot code stays, unused). A TIE chase instead,
    as in the film, from wave 3 as the guns were: up to 4 TIEs (3), one every 3-10 s (was
    10-16 s), the first after 4 s; they come up from behind, pass, then fly on ahead with
    their backs to the ship (no longer turned round) and shoot back; they take the
    blockades' openings (rolled to slots) and 7 % misjudge one and blow up on it. Headless:
    won in waves 1, 3, 4, 6 (wave 4 7,906 / 2 hits, was 7,740 / 4; wave 6 7,912 / 5, was
    7,815 / 6); stills show them ahead in the tubes and openings.
  - The waving Ewok (and his battle cry) at the chase's village only when no signal got
    through (`W.alarm == 0`); the horns and the cheering stay. Checked in stills (wave 1:
    he waves; wave 4 with a full bar: none).
- **Version 0.3.7 (owner 2026-12-15): deployed to the cabinet** (Pi build md5 7311ae97; 238
  sounds). The cabinet's controls.ini was cleaned at the start as meant: `roll_left =
  yoke_button4`, `roll_right = yoke_button3`, fire the two triggers. Package
  `rtj-0.3.7.vpk` (277 entries) in the session scratchpad, not in Drive (no `G:`).
- **In 0.3.7:** the second trigger rolled the ship
  left in the core run (the owner: "drehe mich auf schuss knöpfen im tunnel"). The roll
  bindings had `p1_button2` / `p1_button3` as keyboard stand-ins; the cabinet's advmame.rc
  names only `p1_button1` (all four yoke buttons), so `p1_button2` was the SDK's standard,
  joystick button 2 = the second trigger. With a yoke the game now ignores the panel's
  standard buttons for fire and roll (owner: "standardbelegung ignorieren"): the yoke
  standard and the calibration bind roll to the thumb plus `key_Left_Alt` / `key_Space`,
  and `drop_pad_buttons` (menu.c) cleans a saved binding of any `p1_button*` at the start
  and saves it (the cabinet's controls.ini had `roll_left = yoke_button4+p1_button2`).
  Checked headless: the calibration's bindings; the cleaning needs the cabinet (no yoke on
  the PC). `p1_button1` still starts a game (all yoke buttons).
- **Version 0.3.6 (owner 2026-12-15): deployed to the cabinet** (238 sound effects load,
  title 50 fps; the attract demo's play now 43-50 fps, was 35-45 in 0.3.5; no dropped
  lines). Pi build md5 a5f8f937; package `rtj-0.3.6.vpk` (15.5 MB, md5 0ca600a1, 277 entries, 238 sound
  files, `rtj` and `run.sh` 755) in the session scratchpad, not in Drive (no `G:`).
- **In 0.3.6 (owner 2026-12-15):**
  - **The core's end is 1983's exhaust port** (subagent read WSMAIN PHEBS, WSLAZR CLBLZ,
    WSGUNS FRPTGN/MVPTGN, WSOBJ PORT; the old "shoot the core 8-12 times while hovering" is
    gone). The ship flies on at full speed; the reactor (now 1.6 x, `CORE_S`) turns with the
    ship's way (`port_yaw`, not the clock) and its port (1983's three squares: green base,
    turquoise berm, red hole, 6.4 m across) faces the ship squarely 150 m out and once only
    on the way in (turn `port_period` 9 s in wave 1 down to ~6.4 s: shootable within 72
    degrees of facing, ~3 s down to ~2 s). A laser on it (within 4.5 m, facing) sends two
    proton torpedoes (1983's turquoise tip picture, `torpedo_draw` in common.c; twice the
    ship's speed, closing on the port) and every enemy shot in flight goes, the guns go
    quiet; the ship then slows to a hover and the core blows when they are in. Nothing on
    its way out by 60 m from the core: missed - a shield (`player_hit`), R2 swears,
    "REACTOR PORT MISSED", and back to 300 m before the shaft's end, fresh blockades, to try
    again (no limit but the shields). Score: 2,500 as before; a hit on the first pass adds
    "FIRST PASS BONUS" 1,000 x the wave's round (1983's Force bonus is first pass only).
    "REACTOR PORT AHEAD" once as it comes into view (first pass). Laser on the drum itself:
    a flash, nothing more. HUD: TO CORE all the way. New sounds `torpedo` (Proton Torpedo 2,
    3, 4), `torp_port` (Proton Torpedo Enters Exhaust Port), `r2_miss` (R2 Freakout 2, 3,
    1D): 238 sound files. Headless: hits on the first pass in waves 1, 2, 4, 6; with
    `test_nofire=1` the miss and the setback (stills). The bonus and the alerts are not
    shown in the headless tests (they run as demo); not tried with the yoke.
  - The thumb buttons no longer roll the ship in the reactor chamber (from 20 m before
    it); it rights itself there.
  - Music: when a level's track ran out after its goal was done (the core hit, the Death
    Star's music still to come) the level's other track came in first. The refill now stops
    at progress 100 (main.c play_step).
  - Beam: the forest's ground dots and tree/plant rows drawn back and forth by row (fixed
    to the ground, no sorting), dots every 10 m (8), ferns 0.38 (0.46), scrub 0.31 (0.38):
    the forest 322k -> 267k on average, over 290k 85 % -> 17 % of frames. The AT-ST level:
    each side's hedge, bushes, trees and trail marks in one pass (they went left, right by
    turns every few metres), dots every 11 m (7), trail marks every 9 m (6), small bushes
    0.30 (0.5): 397k -> 330k, still over 290k in 90 % of frames - the rest is its many
    trunks and the cab, not the ground.
- **In 0.3.5 (owner 2026-12-15):**
  - The forest's TRANSMISSION box and the bunker countdown right under the shield gauge:
    `gauge_under(half_w)` (main.c) gives the y under the gauge's wings and SHIELD for the most
    shields this game can show (`shield_cap`; the Force's box when it runs), each frame
    (`tb_place`, `bk_place`). The texts that stood over them now come under them: the JEDI
    status line (new `jedi_y`, default `JEDI_Y` 3330, levels move it; reset in `f_stop` and the
    level start), then the hints and alerts (`alert_y`). The countdown a touch smaller (1700 x
    640, seconds 300, words 62; was 1980 x 760, 360, 72); it is drawn with the clip lifted (the
    box sits in the HUD band). Stills at 1 and 9 shields.
  - Space: the last TIEs no bonus any more (the "LAST TIE FIGHTERS DOWN! +n" and its
    counter gone); the Star Destroyer's turrets stand on it from the start of its approach
    (were drawn only from PH_SD on: they popped in), asleep until then.
  - The big JEDI award animation rebuilt after ESB (subagent read R8.1:9663/97DA/983C and
    checked it with MAME frames): the word centred on the screen, 1000 high (~70 % of the
    width), a ray from each corner of each letter toward a vanishing point (3862, 4143),
    computed so that scaling toward it lands the letters exactly in their old corner slots;
    the new letter (cycling colours, rays at 0.43) flies off along its rays (scale
    1 - 5n/256, held at the slot's 0.15), the other three and their rays dim blue fading
    (128 - 3n). Owner's change: the rays end at the corner JEDI letters (which lie on them)
    instead of running on to the point over the screen's edge. Rays drawn in and out by turns
    as ESB (no long blank jump back for each). The others' rays go out at intensity 0.25
    (~1.6 s), the letters themselves keep fading as ESB.
  - **Beam load:** space award 400k on its first frame (with the last TIE's explosion), then
    240-325k. Forest: the chase is already 330-390k; with the award 390-446k for its first
    ~1.1 s, then under 400k. Watch on the cabinet; if it flickers, the others' rays could go
    sooner still.
- Shields capped at the starting shields, as 1983 (owner 2026-12-14: at 9 the gauge touches
  the RANGE box and the words on the right). 1983 (WSMAIN PHESG1, WSGAS ADCGAS): start 6-9 by
  the operator, a bonus 0-3 only for the Death Star, "MAX ALLOWABLE GAS IS STARTING AMOUNT".
  Ours had a fixed cap of 9, so 6 grew to 9 by the third wave. Now `shield_cap()` =
  `start_shields` for the bonus after a wave and "SHIELD AT FULL STRENGTH"; "N ADDED TO
  DEFLECTOR SHIELD" gives the number that went on. At the default 6 the gauge stays 6 wide;
  set to 9 it is as wide as before. The cap checked in a small test program (6 full: none;
  5 + 2: one; 2 + 3: three); the level tests pin the shields at 9, so not seen in a game.
  All four levels won as before. Not in package 0.3.2.
- Speeder chase: the scouts' signals are shot with the normal laser (owner 2026-12-14; the
  thumb-button jammer is gone, the thumbs fire there again as everywhere but the core run).
  `sig_shoot` (lvl_forest.c), first in `f_shoot`: a shot within half the signal's width + 60
  / 0.3 x width + 70 of it (where it is, or where it was 0.06 s before, as it rises while
  the beams fly) hits; then the blue jamming bolt from below up to the signal, its blue
  sparks, "TRANSMISSION JAMMED" and JAMMING in the box, as the jammer had. A miss is a
  plain shot. Hint line "SHOOT THE SIGNALS", manual "SHOOT THEIR RADIO SIGNALS" and
  "THUMB BUTTONS / FIRE / ROLL IN CORE RUN", the CONTROLS names ROLL LEFT / ROLL RIGHT;
  `W.jam_in` removed. The autopilot (and so the demo) aims at a signal in the air first.
  Headless: r1 won 11,900 (was 6,900), alarm 0; r3 won, 8 signals shot (the bolt seen in
  the stills), alarm 3 (before: every signal through); r5 won, alarm 4. Not tried by hand.
- Yoke calibration in two parts, each tried out, then CONFIRM / REPEAT (owner 2026-12-14:
  in case one pressed wrong). Stick: the four stops, let go, then a sight moving as the game
  will take the yoke (LEFT / RIGHT / UP / DOWN green once at the edge), a fire button,
  "IS IT ALL RIGHT?" CONFIRM / REPEAT. Buttons: "PLEASE PRESS FRONT BUTTON LEFT / RIGHT,
  THUMB BUTTON LEFT / RIGHT", one already taken refused ("THAT BUTTON IS TAKEN"); then
  each pressed once to test (green, white while held), then CONFIRM / REPEAT at once;
  "CALIBRATION DONE" 1.5 s. Choosing with the yoke left / right (or the arrows), any
  button takes it. Nothing is kept before the last CONFIRM: then rtj.ini as before and
  controls.ini: fire = both front buttons + Left Ctrl + left mouse, roll_left / right =
  the thumbs + p1_button2 / 3 (the yoke standard's extras), `menu_fire_parts` again.
  Which button is pressed: actions `cal_btn1..12` = `yoke_button1..12` (`calib_probes` at
  init; they are written to controls.ini too, as the fire_part actions are). REPEAT of
  the stick starts at the stops again; of the buttons, the buttons again. First start:
  START skips only while at the stops; 60 s untouched in any step leaves without keeping.
  Checked headless (`test_calib=1`, now scripted through it all: stick, REPEAT, stick,
  CONFIRM, buttons 2 1 (2 again: refused) 4 3, test, CONFIRM): fire = yoke_button2 +
  yoke_button1 + ..., roll_left yoke_button4, roll_right yoke_button3; the stills of each
  step looked at; nothing saved in the test. Normal start without a yoke as before; space
  r1 won as before. Not tried with a real yoke (none on the PC).
  Then (owner): laying the buttons out is words only, one after another ("PLEASE PRESS",
  the button big in yellow, "n OF 4", the taken warning under it, gone once one is taken);
  the boxes only in the test, the front buttons on top and the thumbs below. Stills of
  each step looked at; the scripted run binds as before.
