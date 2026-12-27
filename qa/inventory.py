"""Optional integration check. Reads two Prospero endpoints, keeps metadata in RAM."""
from pathlib import Path
import sys,ipaddress,json,tempfile,subprocess
from urllib.request import build_opener,ProxyHandler,HTTPRedirectHandler
class Direct(HTTPRedirectHandler):
    def redirect_request(self,*args):
        return None
host=ipaddress.IPv4Address(sys.argv[1])
assert host.is_private
api=build_opener(ProxyHandler({}),Direct())
responses={}
for path in ('saves','saves/backup-config'):
    with api.open(f'http://{host}:7070/api/'+path,timeout=15) as r:
        responses['http://127.0.0.1:7070/api/'+path]=json.load(r)
with tempfile.TemporaryDirectory() as tmp:
    subprocess.run([Path(sys.argv[2]).resolve()],input=json.dumps(responses).encode(),cwd=tmp,check=True)
