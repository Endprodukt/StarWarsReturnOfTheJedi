# Sound effects

Two sound modes (START/coin toggle, `game.ini: sound_mode`, or `rtj modern` / `rtj 80s`):

- **80s**: everything synthesized at start-up (POKEY-style board, `src/sfx.c`). Unchanged.
- **modern**: film sound effects from the *SW Ultimate SFX Collection*, as OGG files in
  `sounds/sfx/`. Anything without a sample falls back to the synthesized sound.

UI sounds (coin, bonus ticks, initials entry) and the station core hum stay synthesized in both modes.

## Regenerating the OGG files

```
py -3.10 tools/convert_sfx.py "F:/Star Wars New/SW Ultimate SFX Collection" package/sounds/sfx
```

Then copy `package/sounds/sfx` to `build-pcw/sounds/sfx`. The `BANK` table in the script is the
single place that says which source WAV becomes which game sound. Each entry becomes
`<name>_1.ogg`, `<name>_2.ogg`, … (up to 8 takes); the game plays a random take, never the same twice
in a row, at ±4 % pitch. Output is mono, normalized to -1 dBFS (voices: to one loudness, see below); one-shots are trimmed and cut,
loops get a crossfaded seam. Needs Python 3.10 with numpy, scipy, soundfile (3.10 is the install that has them).

## Interior / exterior

Engine loops (`sfx_vloop`) follow the camera view: **ORIGINAL** and **COCKPIT** use the `_int` sample,
**EXTERIOR** the `_ext` sample; switching view crossfades in 0.15 s. The player's AT-ST footfalls do the same.

| Vehicle | Interior | Exterior |
|---|---|---|
| 74-Z speeder bike (Endor chase) | `74-Z ENG 3C` | `74-Z ENG 2B` |
| Millennium Falcon (space, core) | `FALC ENG 1D` | `FALC ENG EXT 1A` |
| AT-ST (captured walker) | `AT-ST ENG`, low-passed 1.4 kHz | `AT-ST ENG` |
| AT-ST footfalls | `AT-ST Walk 4A/B/C/I`, low-passed 2.6 kHz | `AT-ST Walk 1A–F` |

The collection only has true INT/EXT recordings for the Falcon; the bike and walker pairs are chosen
or filtered to sound close-up/muffled vs. outside.

## Mapping

| Game event | Sample id | Source (collection) |
|---|---|---|
| Player gun: bike / Falcon / AT-ST | `bike_gun` / `falcon_gun` / `atst_gun` | Blaster Cannon 1A–D / Falcon Laser 9B, 9E, 9F, 9G / Heavy Blaster 2A,C,D |
| Scout bike fire | `bike_fire` | Blaster Cannon 1E–F |
| Forest ground turret fire | `turret_fire` | Blaster Turret 1A–B |
| AT-ST fire (enemy) | `atst_gun` | Heavy Blaster |
| TIE fire (space, core) | `tie_fire` | TIE Laser 1C, 2B–D |
| Star Destroyer turbolaser turrets | `turbolaser` | Turbolaser 3A, 3C, 5A |
| Core wall guns | `ds_turret` | DS Turret 1I–K |
| Scout bike passes | `bike_flyby` | 74-Z Flyby 1, 2, 3, 14, 15 |
| TIE fighter / interceptor passes | `tie_flyby` / `tiei_flyby` | TIE Flyby 2–4 / 10, 12–14 |
| Friendly X-wing passes near | `xw_flyby` | XW Flyby 2, 3, 9 |
| Enemy AT-ST footfalls (distance-scaled) | `atst_step_ext` | AT-ST Walk 1A–F |
| TIE destroyed | `tie_expl` | TIE EXPL 1A–C, 2, 3 |
| Scout bike destroyed | `bike_crash` | Speederbike Crash 1A–F |
| AT-ST destroyed | `atst_fall` + `fighter_expl` | AT-ST Fall 2 + Fighter EXPL |
| X-wing hit by friendly fire | `fighter_expl` | Fighter EXPL 1, 13, 16 |
| Ground / wall turret destroyed | `turret_expl` | Metallic EXPL 1A–B |
| Star Destroyer turret destroyed, player death | `large_expl` | Large EXPL 1A–C, 10A, 11A |
| Fireball shot down | `flak` | Flak EXPL 1A–E |
| Enemy hit but not destroyed | `spark_hit` | Sparking Impact 1A–B, 3A–B |
| Reactor hit / destroyed | `reactor_hit` / `reactor_expl` | DS-II Reactor Hit / EXPL |
| Shield bunker blows up | `bunker_expl` + `large_expl` | Shield Bunker EXPL 1–3 |
| Shield generator tower destroyed | `reactor_expl` | DS-II Reactor EXPL |
| A scout gets away and radios the Empire (speeder chase) | `transmit` | Computer Warble 1A–B |
| Stormtroopers' heavy blasters / E-Webs (bunker level) | `storm_fire` | Imperial Rifle 1A–C |
| Stormtrooper shot (rifle / E-Web) | `flak` / `turret_expl` | Flak EXPL / Metallic EXPL |
| Ackbar's briefing opens (after the space battle) | `briefing` | Briefing Computer 1 |
| Ackbar speaks (briefing) | `ackbar_defense`, `ackbar_endor` | Film Quotes/Rebels/Admiral Ackbar: "The Death Star does have a strong defense…", "The forest moon of Endor." |
| Death Star approach (before Lando's "here goes nothing") | `ackbar_shield` | Admiral Ackbar: "The shield is down!" |
| Fleet intro, the jump (2.55 s, peak at 4.6 s) | `hyper_in` | Vehicles/Hyperspace: Hyperspace Enter 1F |
| Fleet intro, out of lightspeed at Endor (6.2 s) | `hyper_out` | Vehicles/Hyperspace: Hyperspace Exit 3A |
| Fleet intro, from the start (quiet, 30 %) | `fleet_eng` | a mix: FALC ENG 1C, XW ENG 19B, YW ENG AMB 1, GR-75 ENG 2 |
| Fleet intro, before the jump (1.2 s) | `ackbar_force` | Admiral Ackbar: "May the Force be with us." |
| Fleet intro, arrived at Endor (8.25 s) | `ackbar_trap` | Admiral Ackbar: "It's a trap!" |
| Player hit: Falcon / bike, AT-ST | `falc_hit` / `ground_hit` | Hull Hit 1–3, FALC Impact 2 / Metallic Impact 1A–D |
| Low shields | `alarm` | Cockpit Alarm |
| Scout bike shot down (1 in 5) or stormtrooper shot (1 in 4) | `wilhelm` | Wilhelm Scream 1–6 |
| Death Star blows up (end of the core run) | `ds_expl` | DS-II EXPL 1 |
| Bonus count after a level (a blip every 0.16 s) | `r2_tick` | Droids/R2-D2/Chatter: R2 Chatter 18, 29, 8D, 8C, 28C, 17E |
| A bonus won (no scout escaped, all turrets, difficulty bonus, extra shield) | `r2_bonus` | R2 Chatter 11, 13, 14, 21, 24B, 32 |
| The Falcon flies out toward us | `falc_flyby` | FALC Flyby 1A, 2, 3 |

### Spoken lines and calls (`sfx_say`)

Only one line at a time, never over another, with a pause after each (`gap`); some fire only by
chance. `sfx_say_reset()` at every level start, `sfx_say_update(dt)` each play frame.

| Level | When | Sample id | Source |
|---|---|---|---|
| Speeder | start / ~6 s / scout shot (30 %) / scout escapes | `luke_go` / `leia_here` / `luke_got` / `luke_do` | Luke: "Well, c'mon!", "Got him… I GOT HIM!", "We've gotta do something!"; Leia: "Here they come!" |
| Space | start / ~3.5 s / TIE shot (30 %) | `lando_report` / `lando_fighters` / `lando_yee`, `nien_laugh` or `wedge_shot` | Lando: "All wings, report in.", "Fighters, coming in!", "YEE-HAAA!"; Nien Nunb laughter; Wedge: "Good shot, Red Two!", "Hooah! That got him!" |
| Speeder | ending, arriving at the Ewok village | `ewok_horn`, `ewok_cheer` | Ewok Horns, Ewok Whooping |
| Falcon (space, core) | hit, a shield lost (40 %, not the last) | `hit_falcon` | Lando: "Watch out, squad at .06!", "What have you done to my ship!"; Ackbar: "At that close range, we won't last long…"; Red Four: "I'M HIT!" |
| Speeder | hit, a shield lost (40 %, not the last) | `hit_bike` | Luke: Scream 1-2, "Just hang on!"; Leia: "I don't like this." |
| AT-ST | hit (40 %) | `chewie_moan` | (see above) |
| Difficulty select | it opens after START | `hello` | C-3PO: "'Hello,' I think." |
| Game over | as 1983 PHIEGM: when the 2 s death ends, before the initials or Ben's theme (`MUS_OVER`, which waits for him) | `obiwan_remember` | Obi-Wan (Force Ghost): "Remember... the Force will be with you. Always." (the former `hiscore` / `gameover` lines - C-3PO, Emperor, Vader, Han, the user's throne-room cuts - are out, user 2026-12-04: "wie original"; the WAVs stay in the collection) |
| Space | destroyer appears / later | `wedge_size` / `lando_few` | Wedge: "Look at the size of that thing!"; Lando: "We might just take a few of them with us!" |
| Core | start / 25 % / 50 % / near reactor / reactor gone | `lando_nothing` / `lando_lock` / `nien_tight` / `lando_gen` / `lando_yee` | Lando: "Here goes nothing!", "Now lock on to the strongest power source.", "It should be the power generator."; Nien Nunb (tight tunnel) |
| Core | pursuer shot (30 %) | `nien_laugh` | Nien Nunb laughter |
| AT-ST | start / ~4.5 s / every 9-15 s on the trail | `ewok_horn` / `chewie_roar` / `ewok_cry` | Ewok Horns 1-2; Wookiee Roar 1A-D, 2; Ewok Battle Cry 1, 2A-C |
| AT-ST | AT-ST down (60 %), generator down / mine shot (25 %) / trooper (20 %) / we are hit (40 %) | `chewie_roar` / `chewie_growl` / `ewok_whoop` / `chewie_moan` | Wookiee Growl 1A-5, Moan 1A-3, Whine 1A-B; Ewok Whoop 1-5 |
| AT-ST | bunker blown (after Ackbar) | `ewok_cheer` | Ewok Whooping 1-4 |
| Space | over the last destroyer, the level's end | `lando_shield` | Lando: "The shield is still up!" |
| JEDI letter | the 3rd letter (ESB request 14) | `vader_force` | Vader: "The Force is with you, young Skywalker..." (ESB: the third letter, 3.6 s line) |
| JEDI letter / bonus | other letters (ESB 07, unidentified line) / all four (ESB 2A, a tune) | `r2_bonus` (higher for the bonus) | stand-ins |
| Opening (Tydirium) | 0.6 s / 3.2 s / 5.8 s | `tyd_bad` / `tyd_control` / `tyd_casual` | Han: "I got a bad feeling about this..."; Piett: "Shuttle Tydirium, what is your cargo and destination..."; Han: "I don't know... fly casual." |
| Opening (Tydirium) | 0 s / 8.4 s (shield off) / 8.9 s | `shuttle_eng` / `shield_off` / `shuttle_flyby` | Imperial Shuttle Engine 6; Tools/Shield Deactivate; Shuttle Flyby 5 |

All voices and creature calls are converted to the same loudness (-14 dB, 90th percentile of
0.2 s RMS; `VOICES` in the script), not the same peak, and share one level in the game
(`VOICE_LEVEL`, `src/sfx.c`). While one plays, the music ducks to 21 % (`MUS_DUCK`).

The voice samples play only in the modern mode; the 80s mode shows his words as text only.
The takes of one id play at ±4 % pitch, his voice too.

Volumes per sample id are in `SMP_DEF` in `src/sfx.c` (`gain`), call-site volumes in the levels.

## Music

`sounds/music/{modern,80s}/*.ogg (Ogg Vorbis, made by tools/convert_music.py)`, `MUS_FILE` and the per-track gains in `src/sfx.c`; all tracks'
loud passages are brought to one level, then `MUS_LEVEL` sets the music as a whole. In a level the
opening track and the mid jingle take turns, so it is never silent. Modern mode only:
`PMSPD.ogg` (speeder chase, the whole level), `PMBRF.ogg` (Ackbar's briefing and the intro after it),
`PMSEL.ogg` (difficulty select, looped).
