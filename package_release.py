"""Build the two release ZIPs from allowlists only."""
from pathlib import Path
from hashlib import sha256
from zipfile import ZipFile,ZIP_DEFLATED
import subprocess,sys
root=Path(__file__).resolve().parent
subprocess.run([sys.executable,root/'qa/verify_elf.py'],check=True)
out=root/'release'
out.mkdir(exist_ok=True)
binary=root/'native/CloudSave.elf'
def bundle(name,items):
    with ZipFile(out/name,"w",ZIP_DEFLATED) as z:
        for item in items:
            z.write(root/item,'CloudSave.elf' if item=='native/CloudSave.elf' else item)
        for doc in ('docs/EN.md','docs/ES.md','docs/acesso.png','docs/celular.png','docs/painel.png','docs/tv.png','native/README.md'):
            z.write(root/doc,doc)
        z.writestr("dist/SHA256SUMS",sha256(binary.read_bytes()).hexdigest()+"  CloudSave.elf\n")
    with ZipFile(out/name) as z:
        assert z.testzip() is None
        print(name,len(z.namelist()),(out/name).stat().st_size)
common=['README.md','RELEASE.md','THIRD-PARTY.md','native/mbedTLS-LICENSE.txt']
bundle("CloudSave-0.2.0-beta.2-PS5.zip",common+["native/CloudSave.elf"])
bundle("CloudSave-0.2.0-beta.2-Fontes.zip",common+[
    'server.cpp','archive.hpp','service.hpp','cloud.hpp','sync.hpp','watch.hpp','embed.py','package_release.py',
    'native/build.py','native/main.cpp','native/console.hpp','native/console.cpp','native/console_test.cpp','native/entropy.hpp','native/entropy_test.cpp','native/listener.hpp','native/cs_tls.h','native/transport.cpp','native/transport.h',
    'web/app.js','web/index.html','web/style.css','web/qr.js',
    'vendor/json.hpp','vendor/miniz.c','vendor/miniz.h','vendor/picosha2.h','vendor/PicoSHA2-LICENSE',
    'qa/verify_elf.py','qa/http_smoke.py','qa/http_fake.cpp','qa/web_smoke.py','qa/service_smoke.py','qa/service_fake.cpp','qa/archive_smoke.py'])
