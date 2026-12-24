"""convert_sfx.py - builds sounds/sfx/*.ogg from the SW Ultimate SFX Collection.

    py -3.10 tools/convert_sfx.py "F:/Star Wars New/SW Ultimate SFX Collection" package/sounds/sfx

Needs numpy, scipy and soundfile (libsndfile with Vorbis). Every entry of BANK
becomes <name>_1.ogg, <name>_2.ogg, ... (one per take); sfx.c loads the takes
in order and plays a random one. All output is mono (the game has no panning),
peak-normalized, and:
  one-shots: leading silence trimmed, cut to `max` seconds with a fade-out
  loops:     a crossfaded seam so the loop never clicks
  start=s:   begin s seconds into the file (one shot out of a burst)
  lp=Hz:     low-passed (interior / inside-the-cab version of an exterior sound)
  mix=[dB]:  the files are not takes but layers, summed into one <name>_1.ogg
             (each at its gain, cut to `max` s, faded in `fin` s and out `fout` s)
"""
import os
import sys

import numpy as np
import soundfile as sf
from scipy.signal import butter, sosfilt, resample_poly

V = "Vehicles/"
# the owner's own recordings, kept in the project (an absolute path: os.path.join takes it as is)
OWN = os.path.join(os.path.dirname(os.path.abspath(__file__)), "sfx_own") + os.sep
W = "Weapons/Blasters and Cannons/"
X = "Impacts and Explosions/"
B = "Beeps and Telemetry/"
Q = "Film Quotes/Rebels/Admiral Ackbar/"
R = "Film Quotes/Rebels/"
L = "Film Quotes/Jedi/Luke Skywalker/"
WK = "Creatures/Wookiee/Wookiee "
EW = "Creatures/Ewok/Ewok "

# name: (sources, options)
BANK = {
    # ---- player guns -------------------------------------------------------
    # the owner's speeder shots (2026-12-16): one file, its shots cut apart at the
    # silence between them, each to its full ring-out (main.c: the next cuts it)
    "bike_gun":     ([OWN + "speederbikeschuss.wav"], dict(split=True)),
    # the last shot of a burst with its full ring-out (owner, 2026-12-07); a new
    # shot cuts the one before (main.c fire_laser), so only a single one rings out
    "falcon_gun":   ([W + "Falcon Laser Multi 1A.wav"], dict(start=0.6017)),
    "atst_gun":     ([W + f"Heavy Blaster 2{c}.wav" for c in "ACD"], dict(max=1.0)),
    # ---- enemy guns --------------------------------------------------------
    "bike_fire":    ([W + f"Blaster Cannon 1{c}.wav" for c in "EF"], dict(max=0.9)),
    "turret_fire":  ([W + f"Blaster Turret 1{c}.wav" for c in "AB"], dict(max=1.0)),
    "tie_fire":     ([W + f"TIE Laser {n}.wav" for n in ("1C", "2B", "2C", "2D")], dict(max=1.0)),
    "turbolaser":   ([W + f"Turbolaser {n}.wav" for n in ("3A", "3C", "5A")], dict(max=1.0)),
    "ds_turret":    ([W + f"DS Turret 1{c}.wav" for c in "IJK"], dict(max=1.0)),
    # ---- engines: interior (ORIGINAL / COCKPIT view) and exterior ---------
    "bike_accel":   ([V + "74-Z Speederbike/74-Z Accelerate.wav"], dict(max=4.4, keep_lead=True)),   # off from a stand
    # the owner's engine (2026-12-16): 14 s of it looped; inside the cockpit muffled
    "bike_eng_int": ([OWN + "speederengine.wav"], dict(loop=True, len=14.0, lp=2200)),
    "bike_eng_ext": ([OWN + "speederengine.wav"], dict(loop=True, len=14.0)),
    "falc_eng_int": ([V + "Millennium Falcon/FALC ENG 1D.wav"], dict(loop=True)),
    "falc_eng_ext": ([V + "Millennium Falcon/FALC ENG EXT 1A.wav"], dict(loop=True)),
    "atst_eng_int": ([V + "Imperial Walkers/AT-ST/AT-ST ENG.wav"], dict(loop=True, lp=1400)),
    "atst_eng_ext": ([V + "Imperial Walkers/AT-ST/AT-ST ENG.wav"], dict(loop=True)),
    # ---- walker footfalls --------------------------------------------------
    "atst_step_int": ([V + f"Imperial Walkers/AT-ST/AT-ST Walk 4{c}.wav" for c in "ABCI"], dict(max=1.0, lp=2600)),
    "atst_step_ext": ([V + f"Imperial Walkers/AT-ST/AT-ST Walk 1{c}.wav" for c in "ABCDEF"], dict(max=1.2)),
    # ---- fly-bys -----------------------------------------------------------
    "bike_flyby":   ([V + f"74-Z Speederbike/74-Z Flyby {n}.wav" for n in (1, 2, 3, 14, 15)], dict(max=2.0, keep_lead=True)),
    # quietly under a scout's fly-by (owner 2026-12-16)
    "bike_multi":   ([V + "74-Z Speederbike/74-Z Multi-Flyby.wav"], dict(max=2.3, keep_lead=True)),
    # a short swish past a trunk close by (owner 2026-12-16)
    "tree_swoosh":  ([X + f"Whooshes/Projectile Whoosh {n}.wav" for n in ("1A", "1B", "1D", "1E", "4", "6", "7", "9")],
                     dict(max=0.8, lp=5000)),
    "tie_flyby":    ([V + f"TIE Fighter/TIE Flyby {n}.wav" for n in (2, 3, 4)], dict(max=3.0, keep_lead=True)),
    "tiei_flyby":   ([V + f"TIE Fighter/TIE Flyby {n}.wav" for n in (10, 12, 13, 14)], dict(max=3.0, keep_lead=True)),
    # the fleet's jump (ST_FLEET): the wind-up into lightspeed (peak 2.05 s in), the drop out
    # the fleet before the jump (ST_FLEET): engines of several ships layered, a quiet bed
    "fleet_eng":    ([V + "Millennium Falcon/FALC ENG 1C.wav", V + "X-wing/XW ENG 19B.wav",
                      V + "Y-wing/YW ENG AMB 1.wav", V + "GR-75 Medium Transport/GR-75 ENG 2.wav"],
                     dict(mix=[0.0, -4.0, -3.0, -2.0], max=4.9, fin=0.6, fout=1.2)),
    "hyper_in":     ([V + "Hyperspace/Hyperspace Enter 1F.wav"], dict(keep_lead=True)),
    "hyper_out":    ([V + "Hyperspace/Hyperspace Exit 3A.WAV"], dict(keep_lead=True)),
    "xw_flyby":     ([V + f"X-wing/XW Flyby {n}.wav" for n in (2, 3, 9)], dict(max=3.5, keep_lead=True)),
    # ---- explosions & impacts ----------------------------------------------
    "tie_expl":     ([X + f"TIE EXPL {n}.wav" for n in ("1A", "1B", "1C", "2", "3")], dict(max=3.0)),
    "bike_crash":   ([X + f"Speederbike Crash 1{c}.{'wav' if c in 'AEF' else 'WAV'}" for c in "ABCDEF"], dict(max=3.0)),
    "atst_fall":    ([V + "Imperial Walkers/AT-ST/AT-ST Fall 2.wav"], dict(max=4.0)),
    "fighter_expl": ([X + f"Fighter EXPL {n}.wav" for n in ("1", "13", "16")], dict(max=2.5)),
    "turret_expl":  ([X + f"Metallic EXPL 1{c}.wav" for c in "AB"], dict(max=2.2)),
    "large_expl":   ([X + f"Large EXPL {n}.wav" for n in ("1A", "1B", "1C", "10A", "11A")], dict(max=4.5)),
    "flak":         ([X + f"Flak EXPL 1{c}.wav" for c in "ABCDE"], dict(max=1.4)),
    "spark_hit":    ([X + f"Sparking Impact {n}.{'WAV' if n.startswith('2') else 'wav'}" for n in ("1A", "1B", "3A", "3B")], dict(max=0.9)),
    "reactor_hit":  ([X + "DS-II Reactor Hit.wav"], dict(max=2.0)),
    "reactor_expl": ([X + "DS-II Reactor EXPL.wav"], dict()),
    # the core's port shot (1983's trench end): the torpedoes away, and into the port
    "torpedo":      ([f"Weapons/Warheads and Explosives/Proton Torpedo {n}.wav" for n in ("2", "3", "4")], dict(max=2.2)),
    "torp_port":    (["Weapons/Warheads and Explosives/Proton Torpedo Enters Exhaust Port.wav"], dict()),
    "bunker_expl":  ([X + f"Shield Bunker EXPL {n}.wav" for n in (1, 2, 3)], dict()),
    # ---- the player's ship takes a hit -------------------------------------
    "falc_hit":     ([X + f"Hull Hit {n}.WAV" for n in (1, 2, 3)] + [X + "FALC Impact 2.wav"], dict(max=1.8)),
    "ground_hit":   ([X + f"Metallic Impact 1{c}.wav" for c in "ABCD"], dict(max=1.4)),
    "alarm":        ([B + "Cockpit Alarm.wav"], dict(max=1.0)),
    # ---- the end of the core run: the Death Star goes, the Falcon comes out --
    "ds_expl":      ([X + "DS-II EXPL 1.wav"], dict()),
    "falc_flyby":   ([V + f"Millennium Falcon/FALC Flyby {n}.{'WAV' if n in ('2', '3') else 'wav'}" for n in ("1A", "2", "3")],
                     dict(max=4.5, keep_lead=True)),
    # ---- speeder chase: a scout that gets away radios the Empire -----------
    "transmit":     ([B + f"Computer Warble 1{c}.wav" for c in "AB"], dict(max=1.4)),
    # ---- shield bunker: stormtroopers' heavy blasters ----------------------
    "storm_fire":   ([W + f"Imperial Rifle 1{c}.wav" for c in "ABC"], dict(max=0.8)),
    # ---- R2-D2: the bonus count's blips, and a bonus won ---------------------
    "r2_tick":      (["Droids/R2-D2/Chatter/R2 Chatter " + n + ".wav" for n in ("18", "29", "8D", "8C", "28C", "17E")], dict(max=0.3)),
    "r2_bonus":     (["Droids/R2-D2/Chatter/R2 Chatter " + n + ".wav" for n in ("11", "13", "14", "21", "24B", "32")], dict(max=1.2)),
    # the core's port missed: R2 swears (1983's SPKR2N)
    "r2_miss":      (["Droids/R2-D2/Damaged/R2 Freakout " + n + ".wav" for n in ("2", "3", "1D")], dict(max=2.0)),
    # ---- Admiral Ackbar's briefing after the space battle, and the end -----
    "briefing":     ([B + "Briefing Computer 1.wav"], dict(max=2.5)),
    "ackbar_defense": ([Q + "The Death Star does have a strong defense....wav"], dict()),
    "ackbar_endor": ([Q + "The forest moon of Endor..wav"], dict()),
    "ackbar_shield": ([Q + "The shield is down!.wav"], dict()),
    # the fleet's jump to Endor (ST_FLEET): before the jump, and on arriving
    "ackbar_force": ([Q + "May the Force be with us..wav"], dict()),
    "ackbar_trap":  ([Q + "It's a trap!.wav"], dict()),
    # ---- spoken lines and calls (sfx_say) -----------------------------------
    # speeder chase: Luke (and Leia)
    "luke_go":      ([L + "Well, c'mon!.wav"], dict()),
    "luke_got":     ([L + "Got him... I GOT HIM!.wav"], dict()),
    "luke_do":      ([L + "We've gotta do something!.wav"], dict()),
    "luke_family":  ([L + "The Force is strong in my family..wav"], dict(max=1.9)),   # game over, the first sentence only (owner, 2026-12-08)
    "leia_here":    ([R + "Princess Leia/Here they come!.wav"], dict()),
    # space battle and core run: Lando, Nien Nunb, Wedge
    "lando_report": ([R + "Lando Calrissian/All wings, report in..wav"], dict()),
    "lando_fighters": ([R + "Lando Calrissian/Fighters, coming in!.wav"], dict()),
    "lando_yee":    ([R + "Lando Calrissian/YEE-HAAA!.wav"], dict()),
    "lando_few":    ([R + "Lando Calrissian/We might just take a few of them with us!.wav"], dict()),
    "lando_nothing": ([R + "Lando Calrissian/Here goes nothing!.wav"], dict()),
    "lando_lock":   ([R + "Lando Calrissian/Now lock on to the strongest power source..wav"], dict()),
    "lando_gen":    ([R + "Lando Calrissian/It should be the power generator..wav"], dict()),
    "lando_shield": ([R + "Lando Calrissian/The shield is still up!.wav"], dict()),
    "nien_laugh":   ([R + "Nien Nunb/(Laughter).wav"], dict(max=3.0)),
    "nien_tight":   ([R + "Nien Nunb/(Sees tight tunnel space).wav"], dict(max=3.0)),
    "wedge_size":   ([R + "Wedge Antilles/Look at the size of that thing!.wav"], dict()),
    # captured AT-ST: Chewbacca and the Ewoks
    # 12 takes each (owner 2026-12-15: more, so they do not keep repeating; the first five as before)
    "chewie_roar":  ([WK + n for n in ("Roar 1A.wav", "Roar 1B.WAV", "Roar 1C.wav", "Roar 1D.wav", "Roar 2.wav",
                                       "Roar 1E.wav", "Roar 1F.wav", "Roar 1G.wav", "Roar 1H.wav", "Roar 3.WAV",
                                       "Angry 1.wav", "Bark 1A.wav")], dict(max=2.5)),
    "chewie_growl": ([WK + n for n in ("Growl 1A.wav", "Growl 2A.wav", "Growl 3A.wav", "Growl 4A.wav", "Growl 5.wav",
                                       "Growl 6A.WAV", "Growl 7.WAV", "Growl 8.WAV", "Growl 9.WAV", "Growl 10.wav",
                                       "Growl 1B.wav", "Growl 3B.WAV")], dict(max=2.0)),
    "chewie_moan":  ([WK + n for n in ("Moan 1A.WAV", "Moan 2A.wav", "Moan 3.wav", "Whine 1A.wav", "Whine 1B.wav",
                                       "Moan 4.wav", "Moan 5A.wav", "Moan 6.WAV", "Moan 7.WAV", "Moan 8.WAV",
                                       "Moan 9.WAV", "Moan 10.WAV")], dict(max=2.0)),
    "ewok_cry":     ([EW + n for n in ("Battle Cry 1.wav", "Battle Cry 2A.WAV", "Battle Cry 2B.WAV", "Battle Cry 2C.WAV")], dict(max=2.5)),
    "ewok_whoop":   ([EW + f"Whoop {n}.wav" for n in range(1, 6)], dict(max=1.5)),
    "ewok_cheer":   ([EW + f"Whooping {n}.wav" for n in range(1, 5)], dict(max=3.5)),
    "ewok_horn":    ([B + f"Ewok Horns {n}.wav" for n in (1, 2)], dict(max=3.5)),
    "ewok_laugh":   ([EW + "Laugh.wav"], dict(max=2.5)),                         # now and then a walker down (AT-ST)
    "ewok_scream":  ([EW + f"Scream {n}" for n in ("1.wav", "2A.wav", "2B.WAV", "3.wav", "4.wav")], dict(max=2.0)),  # now and then we are hit (AT-ST)
    "ewok_battle":  ([EW + n for n in ("Battle Cry 1.wav", "Battle Cry 2A.WAV")], dict(max=2.5)),   # the Ewok at the chase's end
    # space: a TIE down
    "wedge_shot":   ([R + "Wedge Antilles/Good shot, Red Two!.wav", R + "Wedge Antilles/Hooah! That got him!.wav"], dict()),
    # hit, a shield lost: in the Falcon, on the speeder bike (the AT-ST: chewie_moan)
    "hit_falcon":   ([R + "Lando Calrissian/Watch out, squad at .06!.wav",
                      R + "Lando Calrissian/What have you done to my ship!.wav",
                      Q + "At that close range, we won't last long....wav",
                      R + "Red Four (John D. Brannon)/I'M HIT!.wav"], dict()),
    "hit_bike":     ([L + "(Scream 1).wav", L + "(Scream 2).wav", L + "Just hang on!.wav",
                      R + "Princess Leia/I don't like this..wav"], dict(max=2.5)),
    # the difficulty select opens after the start (C-3PO)
    "hello":        (["Film Quotes/Droids/C-3PO/'Hello,' I think..wav"], dict()),
    # game over (1983 PHIEGM): Obi-Wan
    "obiwan_remember": (["Film Quotes/Jedi/Obi-Wan Kenobi/Old/Force Ghost/Remember... the Force will be with you. Always..wav"], dict()),
    # the JEDI bonus (ESB's manual: VADER "THE FORCE is with you")
    "vader_force":  (["Film Quotes/Sith/Darth Vader/The Force is with you, young Skywalker....wav"], dict()),
    # ---- the shuttle Tydirium through the Imperial blockade (ST_SHUTTLE) -----
    "tyd_bad":      ([R + "Han Solo/I got a bad feeling about this....wav"], dict()),
    "tyd_control":  (["Film Quotes/Imperials/Admiral Piett/Shuttle Tydirium, what is your cargo and destination....wav"], dict()),
    "tyd_casual":   ([R + "Han Solo/I don't know... fly casual..wav"], dict()),
    # the speeder chase: at its start, and when a scout gets away (owner 2026-12-08)
    "luke_wait":    (["Film Quotes/Own/Wait Leia.wav"], dict()),
    "leia_jam":     (["Film Quotes/Own/Jam their comlink.wav"], dict()),
    # the whole approach dialogue in one take, timed to the scene (owner 2026-12-08)
    "tyd_scene":    (["Film Quotes/Own/Shuttle Tydirium approach.wav"], dict(keep_lead=True)),
    "shield_off":   (["Tools/Shield Deactivate.wav"], dict(max=3.0)),
    "shuttle_eng":  ([V + "Imperial Shuttle/Shuttle Engine 6.wav"], dict(max=8.7)),
    "shuttle_flyby": ([V + "Imperial Shuttle/Shuttle Flyby 5.wav"], dict(max=3.9, keep_lead=True)),
    # ---- a scout trooper thrown off his bike, now and then ------------------
    "wilhelm":      ([f"Wilhelm Screams/Wilhelm Scream {n}.wav" for n in range(1, 7)], dict(max=1.6)),
}


def load(path):
    d, rate = sf.read(path, always_2d=True, dtype="float32")
    return d.mean(axis=1), rate


def lowpass(x, rate, hz):
    sos = butter(2, hz, btype="low", fs=rate, output="sos")
    return sosfilt(sos, x).astype(np.float32)


def trim_lead(x, rate):
    pk = np.abs(x).max()
    if pk <= 0:
        return x
    idx = np.nonzero(np.abs(x) > pk * 0.02)[0]          # -34 dB below the peak
    start = max(0, idx[0] - int(rate * 0.004)) if len(idx) else 0
    return x[start:]


def cut(x, rate, secs):
    n = int(rate * secs)
    if len(x) <= n:
        return x
    x = x[:n].copy()
    f = int(rate * min(0.25, secs * 0.3))
    x[-f:] *= np.linspace(1, 0, f, dtype=np.float32) ** 2
    return x


def tail_fade(x, rate):
    f = min(len(x) // 4, int(rate * 0.02))
    x = x.copy()
    x[-f:] *= np.linspace(1, 0, f, dtype=np.float32)
    return x


def mix_layers(paths, opt, rate=48000):
    n = int(rate * opt["max"])
    acc = np.zeros(n, dtype=np.float64)
    for p, db in zip(paths, opt["mix"]):
        x, r = load(p)
        if r != rate:
            x = resample_poly(x, rate, r)
        x = x[:n] / (np.sqrt(np.mean(x[:n] ** 2)) + 1e-9)          # each layer at the same RMS
        acc[:len(x)] += x * 10 ** (db / 20)
    fi, fo = int(rate * opt.get("fin", 0.3)), int(rate * opt.get("fout", 0.5))
    acc[:fi] *= np.linspace(0, 1, fi) ** 2
    acc[-fo:] *= np.linspace(1, 0, fo) ** 2
    return normalize(acc).astype(np.float32), rate


def split_takes(x, rate, floor_db=-60.0, gap=0.3):
    """the takes in one recording: runs above floor_db, apart by gap s of silence"""
    win = int(rate * 0.01)
    n = len(x) // win
    e = np.array([np.sqrt(np.mean(x[i * win:(i + 1) * win] ** 2)) for i in range(n)])
    loud = 20 * np.log10(e + 1e-9) > floor_db
    out, i = [], 0
    while i < n:
        if not loud[i]:
            i += 1
            continue
        j, quiet = i, 0
        while j < n and quiet < int(gap / 0.01):
            quiet = 0 if loud[j] else quiet + 1
            j += 1
        out.append(x[max(0, i - 1) * win:(j - quiet + 2) * win])
        i = j
    return out


def make_loop(x, rate):
    f = min(int(rate * 0.35), len(x) // 4)
    y = x[f:].copy()
    r = np.linspace(0, 1, f, dtype=np.float32)
    y[-f:] = y[-f:] * np.sqrt(1 - r) + x[:f] * np.sqrt(r)
    return y


def normalize(x, peak_db=-1.0):
    pk = np.abs(x).max()
    return x if pk <= 0 else x * (10 ** (peak_db / 20) / pk)


# the spoken lines and creature calls: all to one loudness, not one peak (the
# peak-normalized lines lay up to 10 dB apart)
VOICES = ("ackbar_", "luke_", "leia_", "lando_", "nien_", "wedge_", "chewie_", "ewok_",
          "hit_falcon", "hit_bike", "hello", "obiwan_", "vader_", "tyd_")
VOICE_DB = -14.0


def loudness(x, rate):
    """90th percentile of the 0.2 s RMS, dB"""
    w = int(rate * 0.2)
    if len(x) < 2 * w:
        return 20 * np.log10(np.sqrt(np.mean(x ** 2)) + 1e-9)
    rms = [np.sqrt(np.mean(x[k:k + w] ** 2)) for k in range(0, len(x) - w, w // 2)]
    return 20 * np.log10(np.percentile(rms, 90) + 1e-9)


def normalize_loud(x, rate, db=VOICE_DB):
    x = x * 10 ** ((db - loudness(x, rate)) / 20)
    t, top = 0.6, 0.89                       # soft limit: peaks over 0.6 bend toward -1 dBFS
    a = np.abs(x)
    return np.where(a > t, np.sign(x) * (t + (top - t) * np.tanh((a - t) / (top - t))), x)


def main():
    src, out = sys.argv[1], sys.argv[2]
    os.makedirs(out, exist_ok=True)
    for f in os.listdir(out):
        if f.endswith(".ogg"):
            os.remove(os.path.join(out, f))
    total = 0
    for name, (files, opt) in BANK.items():
        if opt.get("mix"):
            dst = os.path.join(out, f"{name}_1.ogg")
            x, rate = mix_layers([os.path.join(src, r) for r in files], opt)
            with sf.SoundFile(dst, "w", rate, 1, format="OGG", subtype="VORBIS") as o:
                for k in range(0, len(x), 8192):
                    o.write(x[k:k + 8192])
            total += os.path.getsize(dst)
            print(f"{name}_1.ogg  <- mix of {len(files)}  ({len(x) / rate:.2f}s)")
            continue
        takes = []
        for rel in files:
            x, rate = load(os.path.join(src, rel))
            takes += [(rel, t) for t in split_takes(x, rate)] if opt.get("split") else [(rel, x)]
        for i, (rel, x) in enumerate(takes, 1):
            if opt.get("start"):
                x = x[int(rate * opt["start"]):]
            if opt.get("lp"):
                x = lowpass(x, rate, opt["lp"])
            if opt.get("len"):
                x = x[:int(rate * opt["len"])]
            if opt.get("loop"):
                x = make_loop(x, rate)
            else:
                if not opt.get("keep_lead"):
                    x = trim_lead(x, rate)
                if opt.get("max"):
                    x = cut(x, rate, opt["max"])
                x = tail_fade(x, rate)
            x = (normalize_loud(x, rate) if name.startswith(VOICES) else normalize(x)).astype(np.float32)
            dst = os.path.join(out, f"{name}_{i}.ogg")
            # libsndfile 1.2 crashes on big single Vorbis writes: feed it in blocks
            with sf.SoundFile(dst, "w", rate, 1, format="OGG", subtype="VORBIS") as o:
                for k in range(0, len(x), 8192):
                    o.write(x[k:k + 8192])
            total += os.path.getsize(dst)
            print(f"{name}_{i}.ogg  <- {rel}  ({len(x) / rate:.2f}s)")
    print(f"{total / 1024:.0f} KB")


if __name__ == "__main__":
    main()
