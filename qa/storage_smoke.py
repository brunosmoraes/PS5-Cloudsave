from pathlib import Path
import os
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
cache = root / "native/.cache"
cc = os.getenv("CXX", "clang++")
flags = []
if os.name == "nt":
    kit = next(cache.glob("llvm-mingw-*"))
    cc = kit / "bin/clang++.exe"
    flags = ["--sysroot=" + str(root / "qa/.deps" / kit.name), "-static"]

with tempfile.TemporaryDirectory() as tmp:
    exe = Path(tmp) / "storage.exe"
    subprocess.run([cc, *flags, "-std=c++20", "-Wall", "-Wextra", "-I", root,
                    root / "qa/storage_fake.cpp", "-o", exe], cwd=tmp, check=True)
    subprocess.run([exe], cwd=tmp, check=True)

    # Type-check and emit the production implementation when the SDK is cached.
    sdk = cache / "sdk-dfcd88c/ps5-payload-sdk"
    include = sdk / "target/include"
    if include.is_dir():
        source = ('#include "native/state_store.hpp"\n'
                  'void save(const std::string &p, const std::string &s){cs::storePrivate(p,s);}\n')
        subprocess.run([cc, "--no-default-config", "-target", "x86_64-sie-ps5",
                        "-fvisibility-nodllstorageclass=default", "-isysroot", sdk,
                        "-fno-stack-protector", "-fno-plt", "-femulated-tls", "-fPIC",
                        "-DCLOUDSAVE_PS5=1", "-std=c++20", "-fexceptions", "-Wall",
                        "-isystem", include / "c++/v1", "-isystem", include,
                        "-I", root, "-x", "c++", "-", "-c", "-o", "storage.o"],
                       input=source, cwd=tmp, check=True, text=True)
        print("PASS: compiled production state storage with the cached PS5 SDK")
    else:
        print("SKIP: PS5 SDK is not cached")
