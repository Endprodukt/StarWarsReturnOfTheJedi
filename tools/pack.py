"""pack.py - the cabinet package <id>-<version>.vpk from build-pi/rtj and package/*

    python tools/pack.py [OUTDIR]        (default: the current folder)

As the SDK's vp-pack.sh, whose tar loses the executable bit on Windows: one
folder rtj/, owner 0, names sorted, rtj and run.sh 755, an entry for every
folder. Run from the project's folder after sh tools/build_pi.sh, with the
version in package/game.ini bumped (the cabinet offers only newer ones).
"""
import io, os, re, sys, tarfile

def main():
    out = sys.argv[1] if len(sys.argv) > 1 else "."
    ini = open("package/game.ini", encoding="utf-8").read()
    def field(k):
        return re.search(r"^\s*%s\s*=\s*(.*?)\s*(?:[;#].*)?$" % k, ini, re.M).group(1)
    gid, version, exe = field("id"), field("version"), field("executable")
    files = {exe: "build-pi/rtj"}
    dirs = [""]
    for d, sub, names in os.walk("package"):
        rel = os.path.relpath(d, "package").replace(os.sep, "/")
        rel = "" if rel == "." else rel + "/"
        if rel == "":
            sub[:] = [s for s in sub if s != "save"]
        dirs += [rel + s for s in sub]
        for n in names:
            files[rel + n] = os.path.join(d, n)
    head = open(files[exe], "rb").read(20)
    if head[:5] != b"\x7fELF\x02" or head[18:20] != b"\xb7\x00":
        sys.exit("pack.py: build-pi/rtj is not a 64-bit ARM program")
    path = os.path.join(out, "%s-%s.vpk" % (gid, version))
    with tarfile.open(path, "w:gz", format=tarfile.GNU_FORMAT) as t:
        for name in sorted(dirs + list(files)):
            ti = tarfile.TarInfo((gid + "/" + name).rstrip("/"))
            if name in files:
                data = open(files[name], "rb").read()
                ti.size = len(data)
                ti.mtime = int(os.path.getmtime(files[name]))
                ti.mode = 0o755 if name in (exe, "run.sh") else 0o644
                t.addfile(ti, io.BytesIO(data))
            else:
                ti.type = tarfile.DIRTYPE
                ti.mode = 0o755
                ti.mtime = int(os.path.getmtime("package/" + name))
                t.addfile(ti)
    print(path, len(files) + len(dirs), "entries")

main()
