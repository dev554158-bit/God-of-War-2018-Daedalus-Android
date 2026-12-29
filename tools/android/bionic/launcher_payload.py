"""Stage or verify the immutable native payload of the released launcher baseline."""
from hashlib import sha256
from pathlib import Path
import sys
from zipfile import ZipFile

base, = Path("baseline").glob("*.apk")
if sha256(base.read_bytes()).hexdigest() != "d86110625cd3e4c8805359178dd33894bb766b9ac20ef5e24adda31b270ead48":
    raise SystemExit("Unexpected 0.1.0 APK")
with ZipFile(base) as src:
    names = {n for n in src.namelist() if n.startswith("lib/") or
             (n.startswith("assets/") and not n.startswith("assets/dexopt/"))}
    if len(sys.argv) == 1:
        for name in names:
            if name.startswith("assets/runtime."):
                target = Path("out/android-release") / name
            elif name == "lib/arm64-v8a/libgow3present.so":
                target = Path("out/bionic/apk-jni/arm64-v8a/libgow3present.so")
            else:
                continue
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(src.read(name))
    else:
        with ZipFile(sys.argv[1]) as built:
            assert {n for n in built.namelist() if n.startswith("lib/")} == {n for n in names if n.startswith("lib/")}
            for name in sorted(names):
                if src.read(name) != built.read(name):
                    raise SystemExit("Native or asset mismatch: " + name)
                print("Identical", name)
