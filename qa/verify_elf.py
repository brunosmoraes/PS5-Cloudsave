"""Static release check. This does not establish firmware compatibility."""
from pathlib import Path
from struct import unpack_from
from hashlib import sha256
from sys import argv

ROOT = Path(__file__).resolve().parents[1]
binary = Path(argv[1]) if len(argv)>1 else ROOT/"native"/"CloudSave.elf"
data = binary.read_bytes()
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
for marker in (b"libSceNet.sprx",b"kern.rng_pseudo", b"0.2.0-beta.2",b"/data/CloudSave",
               b"Content-Security-Policy:",b"X-CloudSave",
               b"login.microsoftonline.com",b"graph.microsoft.com",
               b"oauth2.googleapis.com", b"www.googleapis.com",
               b"sceSystemServiceGetAppIdOfRunningBigApp", b"sceSystemServiceGetAppTitleId",
               b"sceUserServiceGetUserName",
               b"/user/home", b"savedata_prospero"):
    assert marker in data, f"Expected component absent: {marker!r}"
for obsolete in (b"libSceRandom.sprx",b"sceRandomGetRandomNumber",b"sceNetCtlGetInfo",b"127.0.0.1:7070",b"/api/saves/backups",b"/data/ProsperoMgr",b"saves/backup-config",b"Prospero Manager"):
    assert obsolete not in data, f"Unexpected external manager dependency: {obsolete!r}"
print("PASS: x86-64 PIE, PS5 segments, current web assets, CA bundle, local saves, two providers")
print(binary.name,len(data),sha256(data).hexdigest())
