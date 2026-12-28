"""Exercise registration, retry, collision and idempotence without a console."""
import json, os, subprocess, tempfile
from pathlib import Path

root = Path(__file__).resolve().parents[1]
param = (root / "native/media/param.json").read_bytes()
metadata = json.loads(param)
assert metadata["titleId"] == "CSAV07079"
assert metadata["contentId"] == "IV9999-CSAV07079_00-CLOUDSAVEPS50001"
assert metadata["applicationCategoryType"] == 65536
assert metadata["deeplinkUri"] == "http://127.0.0.1:7079/tv"
for name in ("pt-BR", "en-US", "es-ES"):
    assert metadata["localizedParameters"][name]["titleName"] == "CloudSave"
icon = bytes(range(256)) * 15

with tempfile.TemporaryDirectory() as tmp:
    base = Path(tmp)
    cc = "clang"
    flags = []
    if os.name == "nt":
        kit = next((root / "native/.cache").glob("llvm-mingw-*"))
        cc = kit / "bin/clang.exe"
        flags = ["--sysroot=" + str(root / "qa/.deps" / kit.name), "-static"]
    header = ""
    for symbol, data in (("cs_icon", icon), ("cs_param", param)):
        header += "static const unsigned char " + symbol + "[]={" + ",".join(map(str, data)) + "};\n"
    (base / "media_assets.h").write_text(header, encoding="ascii")
    exe = base / "media.exe"
    subprocess.run([cc, *flags, "-std=gnu11", "-Wall", "-Wextra", "-I", base,
                    root / "qa/media_fake.c", "-o", exe], cwd=base, check=True)
    def run(expected):
        subprocess.run([exe, str(expected)], cwd=base, check=True, timeout=5)
    apps = base / "user/app"
    state = base / "data/CloudSave"
    sys = apps / "CSAV07079/sce_sys"
    receipt = state / "media-CSAV07079.ok"
    run(100)
    apps.mkdir(parents=True)
    run(101)
    state.mkdir(parents=True)
    run(105)
    assert (sys / "param.json").read_bytes() == param
    assert (sys / "icon0.png").read_bytes() == icon
    run(106)
    assert not receipt.exists()
    run(0)
    run(1)
    assert receipt.is_file()
    assert not (sys.parent / "eboot.bin").exists()
    # Simulate an independently installed title occupying our identifier.
    sys.parent.rename(apps / "other")
    sys.mkdir(parents=True)
    (sys / "param.json").write_bytes(b"other")
    run(102)
    assert (sys / "param.json").read_bytes() == b"other"
    assert not (sys / "icon0.png").exists()
    sys.parent.rename(apps / "collision")
    # The user removed the old title. Do not rely on a stale receipt.
    run(106)
    assert not receipt.exists()
    run(0)
    run(1)
    (sys / "icon0.png").write_bytes(b"X" + icon[1:])
    run(102)
    receipt.write_bytes(b"foreign")
    run(107)
    assert receipt.read_bytes() == b"foreign"
    if os.name != "nt":
        receipt.unlink()
        sys.parent.rename(apps / "saved")
        sys.parent.symlink_to(apps / "other", target_is_directory=True)
        run(102)
    print("PASS: Media manifest, exact title, startup failures, retry, existing tile, deletion, collision and receipt")
