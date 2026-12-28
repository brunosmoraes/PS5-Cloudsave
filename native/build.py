from pathlib import Path
import io, zipfile, os, subprocess, sys, hashlib, concurrent.futures, urllib.request, shutil
ROOT = Path(__file__).resolve().parent
os.chdir(ROOT)
cache = Path(".cache")
cache.mkdir(exist_ok=True)
SDK = cache / "sdk-dfcd88c" / "ps5-payload-sdk"
LLVM = cache / "llvm-mingw-20250910-ucrt-x86_64"
TLS = cache / "mbedtls-3.6.8"
def package(name, url, sha, output, *members):
    file = cache / name
    if not file.is_file():
        print("Fetching", name, flush=True)
        urllib.request.urlretrieve("https://github.com/" + url, file)
    with file.open('rb') as f:
        if hashlib.file_digest(f, "sha256").hexdigest() != sha:
            raise ValueError(f"Unexpected SHA-256: {file}")
    if not output.exists():
        subprocess.run(["tar", "-xf", str(file), "-C", str(cache), *members], check=True)
# v0.50 predates the SDK's firmware 14.42 support. Never reuse that cache.
def firmware_sdk():
    archive=cache/"sdk-dfcd88c.zip"
    if not archive.exists():
        urllib.request.urlretrieve("https://nightly.link/ps5-payload-dev/sdk/actions/artifacts/17634219432.zip",archive)
    outer=archive.read_bytes()
    if hashlib.sha256(outer).hexdigest()!="f92f19cc2e22d375ec51071340ef5952882e3665b8fc696c9ebbae30ada8edf9":
        raise ValueError("Unexpected SDK artifact digest")
    inner=zipfile.ZipFile(io.BytesIO(outer)).read("ps5-payload-sdk.zip")
    if hashlib.sha256(inner).hexdigest()!="523c315edfd47edbd8d96c50f144cb056406182a14b0efd588a301384a958f77":
        raise ValueError("Unexpected SDK package digest")
    with zipfile.ZipFile(io.BytesIO(inner)) as package:
        crt="ps5-payload-sdk/target/lib/crt1.o"
        if not (SDK.parent/crt).exists() or not (SDK.parent/".complete").exists():
            SDK.parent.mkdir(exist_ok=True)
            (SDK.parent/"sdk.zip").write_bytes(inner)
            subprocess.run(["tar","-xf",str(SDK.parent/"sdk.zip"),"-C",str(SDK.parent)],check=True)
            (SDK.parent/".complete").touch()
        if (SDK.parent/crt).read_bytes()!=package.read(crt):
            raise ValueError("Inconsistent cached SDK startup object")
firmware_sdk()
package("tls.tar.bz2","Mbed-TLS/mbedtls/releases/download/mbedtls-3.6.8/mbedtls-3.6.8.tar.bz2",
        "bc54b818e87f49c0b3281dd85d24adaede0e63b4e822e3fbd49c005a38b9595b", TLS)
if os.name == "nt":
    package("llvm.zip","mstorsjo/llvm-mingw/releases/download/20250910/llvm-mingw-20250910-ucrt-x86_64.zip",
            "bd88084d7a3b95906fa295453399015a1fdd7b90a38baa8f78244bd234303737", LLVM,
            LLVM.name+"/bin", LLVM.name+"/lib/clang")
    cc = str(LLVM / "bin/clang-21.exe")
    ld = str(LLVM / "bin/ld.lld.exe")
else:
    cc, ld = os.getenv("CC", "clang"), os.getenv("LD", "ld.lld")
sdk = SDK / "target"
lib = sdk / "lib"
flags = [cc, "--no-default-config", "-target", "x86_64-sie-ps5", "-fvisibility-nodllstorageclass=default",
        "-isysroot", str(SDK), "-fno-stack-protector", "-fno-plt", "-femulated-tls", "-fPIC",
        "-ffunction-sections", "-fdata-sections", "-Os", "-I.", "-I..", "-I../vendor", "-I.cache",
        "-DMBEDTLS_USER_CONFIG_FILE=\"cs_tls.h\"", "-DCLOUDSAVE_PS5=1"]
for sub in ["include", "library", "3rdparty/everest/include", "3rdparty/everest/include/everest",
            "3rdparty/everest/include/everest/kremlib", "3rdparty/p256-m/p256-m/include",
            "3rdparty/p256-m/p256-m/include/p256-m", "3rdparty/p256-m/p256-m_driver_interface"]:
    flags += ["-I"+str(TLS/sub)]
def compile_one(src, rescan=False):
    cpp = src.suffix == ".cpp"
    opts = (["-std=c++20", "-fexceptions", "-frtti", "-Wall", "-Wframe-larger-than=16384",
            "-isystem", str(sdk/"include/c++/v1")] if cpp else ["-std=gnu11"])
    opts += ["-isystem",str(sdk/"include")]
    if rescan:opts.append("-DCLOUDSAVE_MEDIA_RESCAN=1")
    obj = cache/("dfcd88c-"+("rescan-" if rescan else "")+src.name+".o")
    if cpp or src.name in ("media.c","media_main.c") or not obj.exists() or obj.stat().st_mtime < max(p.stat().st_mtime for p in [src,Path(__file__),Path("cs_tls.h")]):
        proc = subprocess.run(flags + opts + ["-c",str(src),"-o",str(obj)],capture_output=True)
        if proc.stderr: sys.stderr.buffer.write(proc.stderr)
        if proc.returncode: raise SystemExit("Error: "+str(src))
    return str(obj)
sources = list(sorted((TLS/"library").glob("*.c")))
sources += [TLS/"3rdparty"/p for p in ["everest/library/everest.c","everest/library/x25519.c",
    "everest/library/Hacl_Curve25519_joined.c","p256-m/p256-m_driver_entrypoints.c","p256-m/p256-m/p256-m.c"]]
sources += [Path("../vendor/miniz.c")]
if "--deps" not in sys.argv:
    import certifi
    ca = Path(certifi.where()).read_text(encoding="utf-8")
    if ca.count("-----BEGIN CERTIFICATE-----") < 50: raise ValueError("Incomplete CA bundle")
    (cache/"ca.h").write_text('static const char roots[] = R"PEM('+ca+')PEM";\n',encoding="utf-8")
    subprocess.run([sys.executable,"../embed.py"],check=True)
    with (cache/"media_assets.h").open("w", encoding="ascii",newline="\n") as assets:
        for name,file in (("cs_param","param.json"),("cs_icon","icon0.png")):
            path=Path("media")/file
            data=path.read_bytes() if file.endswith(".png") else path.read_text(encoding="utf-8-sig").encode()
            assets.write("static const unsigned char "+name+"[] = {\n")
            for offset in range(0,len(data),32):
                assets.write(",".join(map(str,data[offset:offset+32]))+",\n")
            assets.write("};\n")
    sources += [Path("main.cpp"),Path("console.cpp"),Path("transport.cpp"), Path("../server.cpp")]
with concurrent.futures.ThreadPoolExecutor(max_workers=min(6,os.cpu_count() or 2)) as pool:
    objects = list(pool.map(compile_one,sources))
if "--deps" in sys.argv:
    print("Dependencies built")
    sys.exit(0)
out = "CloudSave.elf"
link = [ld, "-m","elf_x86_64","-pie","-T", str(SDK/"ldscripts/elf_x86_64.x"),"--eh-frame-hdr",
    "-z","max-page-size=0x4000", "-mllvm","-emulated-tls","--hash-style=gnu","--gc-sections","-s",
    "-L"+str(lib),*objects, str(lib/"crt1.o"), "-lunwind", "-lc++abi", "-lc++", "-lc", "-lpthread",
    "-lkernel_sys", "-lSceLibcInternal", "-lSceNet", "-lSceSystemService",
    "-lSceUserService"]
def finish(name,additional):
    subprocess.run(link+additional+["-o",name],check=True)
    print(name,Path(name).stat().st_size,hashlib.sha256(Path(name).read_bytes()).hexdigest())
# The HTTP service must start without any installation APIs or artwork.
finish(out,[])
# Keep the Media installer small and independent of the server, TLS and cloud.
for media,rescan in (("CloudSaveMedia.elf",False),("CloudSaveMediaRescan.elf",True)):
    media_link=link[:link.index(objects[0])]+[compile_one(Path("media_main.c"),rescan),compile_one(Path("media.c"),rescan),
        str(lib/"crt1.o"),"-ldl","-lc","-lkernel_sys","-lSceLibcInternal","-lSceNet","-o",media]
    subprocess.run(media_link,check=True)
    print(media,Path(media).stat().st_size,hashlib.sha256(Path(media).read_bytes()).hexdigest())

# Keep the minimal notification check independent of the web and cloud modules.
probe="CloudSaveCheck.elf"
probe_link=link[:link.index(objects[0])]+[compile_one(Path("check.c")),str(lib/"crt1.o"),
    "-lc","-lkernel_web","-lSceLibcInternal","-lSceNet","-o",probe]
subprocess.run(probe_link,check=True)
print(probe,Path(probe).stat().st_size,hashlib.sha256(Path(probe).read_bytes()).hexdigest())
