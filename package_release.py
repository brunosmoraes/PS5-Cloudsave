"""Build the two release ZIPs from allowlists only."""
from pathlib import Path
from hashlib import sha256
from zipfile import ZipFile,ZIP_DEFLATED
import subprocess,sys
root=Path(__file__).resolve().parent
subprocess.run([sys.executable,root/'qa/verify_elf.py'],check=True)
out=root/'release'
out.mkdir(exist_ok=True)
version='0.2.0-beta.6'
binaries=['native/CloudSave.elf','native/CloudSaveMedia.elf','native/CloudSaveMediaRescan.elf','native/CloudSaveCheck.elf']
def hashes(paths):
    return ''.join(sha256(p.read_bytes()).hexdigest()+'  '+p.name+'\n' for p in paths).encode()
checksums=hashes([root/item for item in binaries])
ps5=f'CloudSave-{version}-PS5.zip'
sources=f'CloudSave-{version}-Fontes.zip'
def bundle(name,items):
    with ZipFile(out/name,"w",ZIP_DEFLATED) as z:
        for item in items:
            z.write(root/item,Path(item).name if item in binaries else item)
        for doc in ('docs/EN.md','docs/ES.md','docs/acesso.png','docs/celular.png','docs/painel.png','docs/tv.png','native/README.md'):
            z.write(root/doc,doc)
        z.writestr("dist/SHA256SUMS",checksums)
    with ZipFile(out/name) as z:
        assert z.testzip() is None
        print(name,len(z.namelist()),(out/name).stat().st_size)
common=['README.md','RELEASE.md','THIRD-PARTY.md','native/mbedTLS-LICENSE.txt','native/media/param.json']
bundle(ps5,common+binaries)
bundle(sources,common+[
    'native/media.c','native/media.h','native/media_main.c','native/media_trace.h','native/media_result.hpp','native/media/icon0.png',
    'native/render_icon.py','qa/media_fake.c','qa/media_smoke.py',
    'server.cpp','archive.hpp','service.hpp','cloud.hpp','sync.hpp','watch.hpp','embed.py','package_release.py',
    'native/state_store.hpp','qa/storage_fake.cpp','qa/storage_smoke.py',
    'native/build.py','native/check.c','native/main.cpp','native/console.hpp','native/console.cpp','native/console_test.cpp','native/entropy.hpp','native/entropy_test.cpp','native/listener.hpp','native/cs_tls.h','native/transport.cpp','native/transport.h',
    'web/app.js','web/index.html','web/style.css','web/qr.js',
    'vendor/json.hpp','vendor/miniz.c','vendor/miniz.h','vendor/picosha2.h','vendor/PicoSHA2-LICENSE',
    'qa/verify_elf.py','qa/http_smoke.py','qa/http_fake.cpp','qa/web_smoke.py','qa/service_smoke.py','qa/service_fake.cpp','qa/archive_smoke.py'])
(out/'SHA256SUMS').write_bytes(checksums+hashes([out/ps5,out/sources]))
