"""Static release check. This does not establish firmware compatibility."""
from pathlib import Path
from struct import unpack_from
from hashlib import sha256
from sys import argv

ROOT = Path(__file__).resolve().parents[1]
binary = Path(argv[1]) if len(argv)>1 else ROOT/"native"/"CloudSave.elf"
data = binary.read_bytes()
def verify_headers(data):
    assert data[:7] == b"\x7fELF\x02\x01\x01"
    kind,machine,version,entry,offset=unpack_from("<HHIQQ",data,16)
    assert (kind,machine,version)==(3,62,1)
    size,count=unpack_from("<HH",data,54)
    assert size==56 and count>=3
    segments=[unpack_from("<IIQQQQQQ",data,offset+i*size) for i in range(count)]
    loads=[s for s in segments if s[0]==1]
    assert any((s[1]&1) and s[3]<=entry<s[3]+s[5] for s in loads)
    assert any(s[0]==2 for s in segments)
    assert not any(s[0]==3 for s in segments), "Unexpected host interpreter"
    for _,flags,off,addr,_,filesz,memsz,alignment in loads:
        assert off+filesz<=len(data) and filesz<=memsz
        assert alignment==16384 and off%alignment==addr%alignment
    for segment in segments:
        if segment[0] != 2:
            continue
        for i in range(segment[2],segment[2]+segment[5],16):
            tag,value=unpack_from("<QQ",data,i)
            if not tag: break
            if tag==27:  # DT_INIT_ARRAYSZ
                assert value==0, "Unexpected global constructors before main"

verify_headers(data)
assert b"CloudSave beta 3 - Starting / Iniciando" in data
probe=binary.with_name("CloudSaveCheck.elf")
check=probe.read_bytes()
verify_headers(check)
for marker in (b"CloudSave Check 3 OK",b"sceKernelSendNotificationRequest"):
    assert marker in check, f"Missing startup check: {marker!r}"
for marker in (b"/data/CloudSave", b"/user/home\x00", b"savedata_prospero", b"listen\x00", b"graph.microsoft.com", b"oauth2.googleapis.com"):
    assert marker not in check, f"Unexpected component in startup check: {marker!r}"
print(probe.name,len(check),sha256(check).hexdigest())

for path in (ROOT/"web").iterdir():
    if path.suffix not in {".html",".css",".js"}:
        continue
    content=path.read_text(encoding="utf-8-sig").encode()
    assert content and content in data, f"Missing or stale asset: {path.name}"
assert data.count(b"-----BEGIN CERTIFICATE-----")>50
# Clang 21 may compare the 11-byte route as overlapping 8-byte immediates.
status_compare = b"\x48\xb9/api/sta\x48\xbai/statusH3\x08H3P\x03"
assert b"/api/status" in data or status_compare in data, "Check compiled status route"
# The two overlapping four-byte comparisons cover the seven bytes of /health.
assert b"/health" in data or b"/hea\xbfalth" in data, "Check compiled health route"
for marker in (b"libSceNet.sprx",b"kern.rng_pseudo", b"0.2.0-beta.3",b"/data/CloudSave",
               b"Content-Security-Policy:",b"X-CloudSave",
               b"login.microsoftonline.com",b"graph.microsoft.com",
               b"oauth2.googleapis.com", b"www.googleapis.com",
               b"sceSystemServiceGetAppIdOfRunningBigApp", b"sceSystemServiceGetAppTitleId",
               b"sceUserServiceGetUserName",
               b"/user/home\x00", b"savedata_prospero"):
    assert marker in data, f"Expected component absent: {marker!r}"
for obsolete in (b"libSceRandom.sprx",b"sceRandomGetRandomNumber",b"sceNetCtlGetInfo",b"127.0.0.1:7070",b"/api/saves/backups",b"/data/ProsperoMgr",b"saves/backup-config",b"Prospero Manager"):
    assert obsolete not in data, f"Unexpected external manager dependency: {obsolete!r}"
print("PASS: x86-64 PIE, PS5 segments, current web assets, CA bundle, local saves, two providers")
print(binary.name,len(data),sha256(data).hexdigest())
