"""Run after the archive tests so that the host compiler and sysroot are available."""
from pathlib import Path
import os, subprocess, tempfile, http.client, json
root=Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as tmp:
    flags=[]
    cc,cxx="clang","clang++"
    if os.name=='nt':
        kit=next((root/'native/.cache').glob("llvm-mingw-*"))
        cc,cxx=[kit/'bin'/f"{n}.exe" for n in ('clang','clang++')]
        flags=['--sysroot='+str(root/'qa/.deps'/kit.name),'-static']
    def run(args):
        subprocess.run(args,cwd=tmp,check=True)
    run([cc,*flags,'-c',root/'vendor/miniz.c','-o','miniz.o'])
    run([cxx,*flags,'-std=c++20','-I',root,'-I',root/'vendor',root/'native/entropy_test.cpp','-o','rng.exe'])
    run([Path(tmp)/'rng.exe'])
    run([cxx,*flags,'-std=c++20','-I',root,'-I',root/'vendor',root/'qa/http_fake.cpp','miniz.o',
         *(['-lws2_32'] if os.name=='nt' else []),'-o','http.exe'])
    app=subprocess.Popen([Path(tmp)/'http.exe'],cwd=tmp,stdin=subprocess.PIPE,stdout=subprocess.PIPE,text=True)
    try:
        port=int(app.stdout.readline())
        def request(mode,path,expected,auth=False,extra=None,post=False,allow_key=False):
            app.stdin.write(mode+'\n')
            app.stdin.flush()
            headers=dict(extra or {})
            if auth:headers['X-CloudSave']='ABCDEFGH2345'
            client=http.client.HTTPConnection("127.0.0.1",port,timeout=5)
            client.request("POST" if post else "GET",path,headers=headers)
            r=client.getresponse()
            response=r.read()
            client.close()
            assert r.status==expected,(r.status,mode,path,response[:110])
            if not allow_key:
                assert b'ABCDEFGH2345' not in response
            assert r.getheader('Cache-Control')=='no-store'
            return response
        for mode in ('storage','state','worker','normal'):
            assert b'CloudSave' in request(mode,'/',200)
            request(mode,'/api/status',401)
            result=json.loads(request(mode,'/api/status',200,True))
            assert (result['health']['code']==0)==(mode=='normal')
            if mode!='normal':
                assert result['message']=='startup'
                request(mode,'/api/settings',503,True,post=True)
        assert json.loads(request('pair','/health',200))['stage']=='PAIR'
        request('pair','/api/status',503)
        request('normal','/',403,extra={'Host':'elsewhere.invalid'})
        request('normal','/api/status',403,True,{'Origin':'http://elsewhere.invalid'})
        assert json.loads(request('normal','/health',200))['media']=='REGISTERED'
        pairing={'Origin':f'http://127.0.0.1:{port}','X-CloudSave-Pair':'1'}
        for path in ('/pair/console','/pair/notify'):
            request('normal',path,403,extra=pairing)
            request('pair',path,503,extra=pairing,post=True)
            for headers in ({},{'Origin':pairing['Origin']},{'X-CloudSave-Pair':'1'},
                            {**pairing,'Host':'127.0.0.1:99999'},{**pairing,'Origin':'null'},
                            {**pairing,'X-Forwarded-For':'127.0.0.1'},{**pairing,'Forwarded':'for=127.0.0.1'},
                            {**pairing,'Sec-Fetch-Site':'cross-site'}):
                request('normal',path,403,extra=headers,post=True)
        for mode in ('remote','other_loopback'):
            request(mode,'/pair/console',403,extra=pairing,post=True)
        result=json.loads(request('normal','/pair/console',200,extra=pairing,post=True,allow_key=True))
        assert result==dict(key='ABCDEFGH2345',origin='http://192.168.2.5:7079')
        assert json.loads(request('remote','/pair/notify',200,extra=pairing,post=True))=={'ok':True}
        request('normal','/pair/notify',429,extra=pairing,post=True)
        request('no_notification','/pair/notify',503,extra=pairing,post=True)
        request('remote','/pair/notify',429,extra=pairing,post=True)
        print('PASS: console-only QR, remote notification without disclosure, cooldown, origin and peer checks')
        assert (Path(tmp)/'corrupt/state.json').read_text()=='{'
        print('PASS: real loopback HTTP, occupied port, private API, host/origin, storage, invalid settings, worker and RNG failures')
    finally:
        app.stdin.close()
        app.wait(timeout=5)
    assert app.returncode==0
