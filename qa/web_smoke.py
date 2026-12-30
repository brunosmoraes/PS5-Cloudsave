"""Offline UI checks using Chrome and a fully intercepted, synthetic API.

Run from the project root with python qa/web_smoke.py [--screenshots DIR] [--qr].
Requires Python Playwright and Chrome. QR checks also use Pillow and zxing-cpp.
No external requests or console access.
"""
from argparse import ArgumentParser
from datetime import datetime, timezone
from pathlib import Path
from urllib.parse import urlsplit
import json
import mimetypes
import os
import io
import sys

from playwright.sync_api import sync_playwright

ROOT = Path(__file__).resolve().parents[1] / "web"
HOST = "http://cloudsave.test"
KEY = "ABCDEFGH2345"
CONSOLE = "http://127.0.0.1:7079"
LAN = "http://192.168.123.222:7079"
CSP = ("default-src 'self'; object-src 'none'; base-uri 'none'; frame-ancestors 'none'; "
       "form-action 'self'; img-src 'self' data:; style-src 'self' 'unsafe-inline'")
WHEN = int(datetime.now(timezone.utc).timestamp())
WIDTHS = [(320, 660), (390, 844), (768, 1024), (1440, 960)]
PROVIDERS = {"onedrive": ("https://www.microsoft.com/devicelogin","TEST-3456"),
             "google": ("https://www.google.com/device","TEST-6789")}
CLIENT_IDS = {"onedrive":"aaaaaaaa-bbbb-cccc-dddd-eeeeeeeeeeee", "google":"123-test.apps.googleusercontent.com"}
TEST_SECRET = "synthetic-client-secret"
CLIENT_ERRORS = """google_api_key google_client google_secret ms_client storage_open storage_write storage_sync
storage_commit auth_client auth_scope auth_denied auth_link auth_slow auth_refresh auth_public auth_http
net_dns net_google_zero net_ms_zero net_connect net_tls net_clock net_cert net_io auth_failed auth_expired""".split()


def sample():
    names = ["Amanda", "Diego", "Ana", "Jogador 4", "Luís"]
    return {
        "console": {"online": True, "automatic": True, "name": "PlayStation 5", "settleSeconds": 5,
                    "monitorReady":True, "game":"", "appId":0},
        "profiles": [
            {"id": f"1{i:07x}", "name": name, "games": 18+i,
             "titles":[{"id":f"PPSA{j:05}","name":f"PPSA{j:05}"} for j in range(18+i)],
             "linked": i in (0,2), "enabled": i in (0,2),
             "provider": {0:"OneDrive",2:"Google Drive"}.get(i,""),
             "lastSync": WHEN if i in (0,2) else None} for i,name in enumerate(names)
        ],
        "history": [{"title": title, "profile": "10000000", "time": WHEN-10800*i,
                     "status":("success","local","success")[i]} for i,title in enumerate(("PPSA00000","PPSA00001","PPSA00002"))]
                   +[{"title":"Outro perfil","profile":"10000002","time":WHEN,"status":"pending"}],
        "cloudReady": True, "googleReady": True, "message": ""
    }


def verify_layout(page):
    issues = page.evaluate("""() => {
        const doc = document.documentElement, width = doc.clientWidth;
        const result = [];
        if(doc.scrollWidth>width+1) result.push('overflow '+doc.scrollWidth+' / '+width);
        for(const el of document.querySelectorAll('button, input:not([type=hidden]), select, a[href]')) {
            const r=el.getBoundingClientRect(), style=getComputedStyle(el);
            if(!r.width||!r.height||style.visibility==='hidden'||style.opacity==='0') continue;
            if(!el.textContent.trim()&&!el.getAttribute('aria-label')&&!el.title&&
               !el.getAttribute('aria-labelledby')&&!el.labels?.length&&!el.querySelector('img[alt]'))
                result.push('unlabeled '+el.outerHTML.slice(0,100));
        }
        return result;
    }""")
    assert not issues, (page.viewport_size, issues)


def decode(png, expected):
    sys.path.append(str(Path(__file__).parent / ".deps"))
    import zxingcpp
    from PIL import Image
    codes = zxingcpp.read_barcodes(Image.open(io.BytesIO(png)))
    assert [code.text for code in codes]==[expected], [code.text for code in codes]


def verify_connection_test(page, data, calls):
    data.update(cloudCheck=None, profiles=[], cloudReady=False, googleReady=False)
    page.set_viewport_size({"width":320,"height":660})
    page.evaluate("refresh()")
    hosts = ["oauth2.googleapis.com","www.googleapis.com","login.microsoftonline.com","graph.microsoft.com"]
    before = len(calls)
    for language,title in (("en","Test connection"),("es","Probar conexión"),("pt-BR","Testar conexão")):
        page.locator("#language").select_option(language)
        page.locator("#settingsBtn").click()
        page.get_by_role("button",name=title).click()
        assert page.locator(".cloudTarget small").all_text_contents()==hosts
        for code,domains in (("net_google_zero",hosts[:2]),("net_ms_zero",hosts[2:])):
            message=page.evaluate("code => notice(code)",code)
            assert "0.0.0.0" in message and all(domain in message for domain in domains)
        verify_layout(page)
        if language!="pt-BR":
            page.locator("#closeBtn").click()
    assert all(method=="GET" for method,_,_ in calls[before:])
    page.get_by_role("button",name="Iniciar teste").click()
    page.locator(".cloudTarget .good").wait_for()
    assert page.locator("#sheet .primary").is_disabled()
    assert page.locator(".cloudTarget .good").inner_text()=="HTTPS OK"
    results = data["cloudCheck"]["results"]
    results.update(googleDrive="net_google_zero")
    page.locator(".cloudResults p").wait_for(timeout=7000)
    results.update(msLogin="net_connect",msDrive="net_tls")
    data["cloudCheck"]["running"]=False
    page.get_by_role("button",name="Testar novamente").wait_for(timeout=7000)
    assert page.locator(".cloudTarget .bad").count()==3
    assert page.evaluate("!cloudWatch && sheet.scrollWidth<=sheet.clientWidth+1")
    assert not any(path!="/api/status" for _,path,_ in calls[before:] if path!="/api/checkCloud")
    assert [body for _,path,body in calls[before:] if path=="/api/checkCloud"]==["{}"]
    verify_layout(page)
    page.get_by_role("button",name="Testar novamente").click()
    page.wait_for_function("()=>!!cloudWatch && state.cloudCheck.running")
    data["cloudCheck"]["results"].update(msLogin="net_ms_zero",msDrive="net_ms_zero")
    page.evaluate("refresh()")
    assert page.locator(".cloudTarget .bad").count()==2
    assert page.locator(".cloudResults p").count()==1, "Duplicate DNS explanation"
    page.locator("#closeBtn").click()
    page.wait_for_function("()=>!cloudWatch")
    page.clock.install()
    count=len(calls)
    page.clock.fast_forward(5000)
    assert len(calls)==count, "Test polling continued after dismissal"
    page.locator("#settingsBtn").click()
    page.get_by_role("button",name="Testar conexão").click()
    page.wait_for_function("()=>!!cloudWatch")
    page.clock.fast_forward(120001)
    page.locator("#sheetError").wait_for()
    assert page.evaluate("!cloudWatch") and "dois minutos" in page.locator("#sheetError").inner_text()
    assert sum(path=="/api/checkCloud" for _,path,_ in calls[before:])==2
    print("PASS: PS5 HTTPS test without cloud credentials, DNS filters, partial results, close, resume and timeout")


def run(browser, screenshots, qr):
    if screenshots:
        screenshots.mkdir(parents=True,exist_ok=True)
    page = browser.new_page(locale="pt-BR", reduced_motion="reduce", service_workers="block")
    page.set_default_timeout(4000)
    faults, calls = [], []
    page.on("pageerror", lambda exc: faults.append(str(exc)))
    data = sample()
    denied = False
    client_error = None
    link_error = None
    generation = 0
    pair_calls = []
    notify_status, console_status, origin = 200, 200, LAN

    def route(request_route):
        nonlocal generation
        req = request_route.request
        url = urlsplit(req.url)
        if KEY in req.url or KEY in req.headers.get("referer",""):
            faults.append("Pairing token present in URL or Referer")
        if url.netloc not in ("cloudsave.test","127.0.0.1:7079"):
            faults.append(f"External network request {url.netloc}")
            return request_route.abort()
        if url.path.startswith("/pair/"):
            pair_calls.append(url.path)
            assert req.method=="POST" and not req.post_data
            assert req.headers.get("x-cloudsave-pair")=="1"
            assert not req.headers.get("x-cloudsave")
            if url.path=="/pair/notify":
                return request_route.fulfill(status=notify_status,json={"ok":notify_status==200})
            assert url.netloc=="127.0.0.1:7079" and url.path=="/pair/console"
            return request_route.fulfill(status=console_status,
                                         json={"key":KEY,"origin":origin} if console_status==200 else {"error":"busy"})
        if url.path.startswith("/api/"):
            calls.append((req.method,url.path,None if url.path=="/api/client" else req.post_data))
            if req.headers.get("x-cloudsave") != KEY:
                faults.append("Missing pairing header")
                return request_route.fulfill(status=403,json={"error":"Acesso negado"})
            if denied:
                return request_route.fulfill(status=401,json={"error":"bad_request"})
            if url.path == "/api/status" and req.method == "GET":
                return request_route.fulfill(json=data)
            if req.method == "POST" and url.path == "/api/checkCloud":
                assert req.post_data=="{}"
                data["cloudCheck"]={"running":True,"results":{"googleLogin":"ok"}}
                return request_route.fulfill(json={"ok":True})
            if req.method == "POST" and url.path == "/api/backup":
                return request_route.fulfill(json={"ok":True})
            if req.method == "POST" and url.path == "/api/automatic":
                body = json.loads(req.post_data)
                data["console"].update(automatic=body["enabled"], settleSeconds=body["settleSeconds"])
                return request_route.fulfill(json={"ok":True})
            if req.method == "POST" and url.path == "/api/client":
                body = json.loads(req.post_data)
                provider = body["provider"]
                expected = {"provider":provider, "clientId":CLIENT_IDS[provider]}
                if provider=="google":
                    expected["clientSecret"] = TEST_SECRET
                assert body==expected
                if client_error:
                    return request_route.fulfill(status=500,json={"error":client_error})
                data["googleReady" if provider=="google" else "cloudReady"] = True
                return request_route.fulfill(json={"ok":True})
            if req.method == "POST" and url.path == "/api/link":
                body = json.loads(req.post_data)
                provider = body.get("provider")
                if provider not in PROVIDERS:
                    return request_route.fulfill(status=400,json={"error":"Unsupported provider"})
                if link_error:
                    return request_route.fulfill(status=502,json={"error":link_error})
                data["linkError"]=None
                generation+=1
                profile = next(p for p in data["profiles"] if p["id"] == body["id"])
                profile.update(pendingLink={"provider":provider,"generation":generation},linkError=None)
                link, code = PROVIDERS[provider]
                return request_route.fulfill(json={"url":link,"code":code,"expires":900,"generation":generation})
            if req.method == "POST" and url.path == "/api/cancelLink":
                body = json.loads(req.post_data)
                profile = next(p for p in data["profiles"] if p["id"] == body["id"])
                if profile["linked"] or not profile["pendingLink"] or body!={"id":profile["id"],**profile["pendingLink"]}:
                    return request_route.fulfill(status=409,json={"error":"busy"})
                profile["pendingLink"]=None
                return request_route.fulfill(json={"ok":True})
            if req.method == "POST" and url.path in ("/api/settings","/api/unlink"):
                body = json.loads(req.post_data)
                profile = next(p for p in data["profiles"] if p["id"] == body["id"])
                if url.path == "/api/settings":
                    profile["enabled"] = body["enabled"]
                else:
                    profile.update(linked=False,enabled=False)
                return request_route.fulfill(json={"ok":True})
            return request_route.fulfill(status=404,json={"error":"Rota não prevista"})
        target = ROOT / ("index.html" if url.path in ("/","/tv","/tv/") else url.path.lstrip("/"))
        if target.resolve().is_relative_to(ROOT) and target.is_file():
            return request_route.fulfill(path=target, content_type=mimetypes.guess_type(target)[0]+"; charset=utf-8",
                                         headers={"Content-Security-Policy":CSP,"Cache-Control":"no-store",
                                                  "Referrer-Policy":"no-referrer","X-Content-Type-Options":"nosniff"})
        faults.append(f"Unsupported route {url.path}")
        return request_route.fulfill(status=404)

    page.route("**/*",route)
    page.set_viewport_size({"width":390,"height":844})
    page.goto(HOST+"/")
    page.wait_for_timeout(150)
    assert not calls, "Opened user data without a pairing token"
    verify_layout(page)
    if screenshots:
        page.screenshot(path=screenshots/"access-390.png",full_page=True)
    for notify_status, expected in ((200,"notificação"),(429,"30 segundos"),(503,"Não foi possível")):
        page.locator("#notifyBtn").click()
        page.wait_for_function("s=>document.querySelector('#notifyFeedback').textContent.includes(s)",arg=expected)
        assert KEY not in page.locator("body").inner_text()
        assert not calls and not page.evaluate("sessionStorage.getItem('cloudsave.session')")
    assert pair_calls==["/pair/notify"]*3
    print("PASS: pairing notifications, rate limit, failure and no disclosure")
    page.locator("#signIn input").fill("ABCD EFGH 2345".lower())
    page.locator("#signIn button[type=submit]").click()
    page.locator("#dashboard").wait_for(state="visible")
    page.set_viewport_size({"width":1440,"height":960})
    page.reload()
    page.locator("#profiles strong").first.wait_for(state="visible")
    assert page.evaluate("location.hash") == "", "Token remains in address bar"
    assert KEY not in page.locator("body").inner_text()
    assert "PPSA00000" in page.locator("#rows").inner_text()
    assert "Outro perfil" not in page.locator("body").inner_text()
    assert all(m=="GET" for m,*_ in calls), "Unexpected write on page load"
    labels = set()
    client_messages = {error:set() for error in CLIENT_ERRORS}
    for language in ("en","es","pt-BR"):
        page.locator("#language").select_option(language)
        page.wait_for_function("code=>document.documentElement.lang===code",arg=language)
        labels.add(page.locator("#dashboard h1").inner_text())
        for code,message in page.evaluate("codes => codes.map(code=>[code,notice(code)])",CLIENT_ERRORS):
            assert message and message!=page.evaluate("notice('unknown_error')"), code
            client_messages[code].add(message)
        assert page.locator("#localBackup").is_visible()
        assert page.locator("#manual").is_visible()
        for w,h in WIDTHS:
            page.set_viewport_size({"width":w,"height":h})
            page.wait_for_timeout(100)
            verify_layout(page)
            text = page.locator("body").inner_text()
            assert "prospero" not in text.lower() and "\ufffd" not in text
            if screenshots and language=="pt-BR":
                page.screenshot(path=screenshots/f"web-{w}.png",full_page=True)
        page.reload()
        page.locator("#dashboard").wait_for(state="visible")
        assert page.locator("#language").input_value()==language
    assert labels=={"Meus saves","My saves","Mis partidas"}, labels
    assert all(len(messages)==3 for messages in client_messages.values())
    assert all(method=="GET" for method,*_ in calls), "Rendering changed settings"
    print("PASS: PT/EN/ES at four widths, language persistence and filtered history")
    page.set_viewport_size({"width":390,"height":844})
    page.locator("#profilePicker").click()
    page.locator("#profiles button").filter(has_text="Diego").click()
    assert "Diego" in page.locator("#profilePicker").inner_text()
    assert "PPSA00000" not in page.locator("#rows").inner_text()
    assert page.locator("#manual").is_hidden()
    page.locator("#localBackup").click()
    page.locator("#sheetBody select").select_option("PPSA00002")
    page.locator("#sheetBody .primary").click()
    page.locator("#sheet").wait_for(state="hidden")
    assert [json.loads(body) for method,path,body in calls if method=="POST"]==[
        {"id":"10000001","title":"PPSA00002","local":True}]
    print("PASS: manual offline backup for the selected profile and game")
    for provider,(link,code) in PROVIDERS.items():
        page.set_viewport_size({"width":390,"height":844})
        page.locator("#"+provider).click()
        assert page.locator("#"+provider).get_attribute("aria-pressed")=="true"
        page.locator("#action").click()
        assert not page.locator("#sheetBody button.link").count(), "Cannot edit a client used by another profile"
        page.get_by_role("button",name="Gerar código").click()
        page.get_by_text(code).wait_for(state="visible")
        assert [json.loads(body) for method,path,body in calls if method=="POST" and path=="/api/link"][-1]=={"id":"10000001","provider":provider}
        assert not data["profiles"][1]["linked"]
        assert page.locator("#sheet a").first.get_attribute("href")==link
        verify_layout(page)
        if screenshots:
            page.screenshot(path=screenshots/f"{provider}-390.png")
        if qr:
            page.set_viewport_size({"width":1440,"height":960})
            page.locator("#sheetBody .qr").wait_for(state="visible")
            decode(page.screenshot(),link)
        other = next(value for value in PROVIDERS if value!=provider)
        for pid,service in (("10000000",provider),("10000001",other)):
            data["linkError"]={"id":pid,"provider":service,"error":"auth_denied"}
            page.evaluate("refresh()")
            assert page.locator(".countdown").is_visible()
        data.update(linkError={"id":"10000001","provider":provider,"error":"auth_denied"}, message="scan")
        data["profiles"][1]["pendingLink"]=None
        if provider=="google":
            data["profiles"][1]["linkError"]=data["linkError"]
            data["linkError"]={"id":"10000000","provider":other,"error":"net_clock"}
        page.evaluate("refresh()")
        assert page.locator("#sheetError").inner_text()==page.evaluate("notice('auth_denied')")
        assert not page.locator("#sheet .qr, #sheet .code, #sheet .countdown").count()
        assert page.evaluate("linkFor===null")
        data.update(message="",linkError=None)
        data["profiles"][1]["linkError"]=None
        page.evaluate("refresh()")
        assert page.locator("#sheetError").is_visible()
        page.get_by_role("button",name="Gerar código").click()
        page.get_by_text(code).wait_for(state="visible")
        page.wait_for_function("() => !pending")
        attempt = data["profiles"][1]["pendingLink"]
        count = sum(path=="/api/cancelLink" for _,path,_ in calls)
        title = "Cancelar vínculo pendente"
        cancel = page.locator("#sheet").get_by_role("button",name=title)
        assert cancel.is_visible()
        if provider=="google":
            cancel.click()
        else:
            page.locator("#closeBtn").click()
            page.evaluate("refresh()")
            assert data["profiles"][1]["pendingLink"]==attempt
            assert sum(path=="/api/cancelLink" for _,path,_ in calls)==count
            page.set_viewport_size({"width":320,"height":660})
            for language,label in (("es","Cancelar vinculación pendiente"),("en","Cancel pending link"),("pt-BR",title)):
                page.locator("#language").select_option(language)
                assert page.locator("#actionText").inner_text()==label
                verify_layout(page)
            page.locator("#settingsBtn").click()
            assert cancel.is_visible()
            page.locator("#closeBtn").click()
            page.locator("#action").click()
        page.wait_for_function("() => !pending && !current().pendingLink && !sheet.open")
        canceled = [json.loads(body) for _,path,body in calls if path=="/api/cancelLink"]
        assert len(canceled)==count+1 and canceled[-1]=={"id":"10000001",**attempt}
        assert not any(path=="/api/unlink" for _,path,_ in calls)
        assert data["profiles"][0]["linked"] and data["profiles"][2]["linked"]
        print("PASS:",provider,"QR decoded" if qr else "link checked","and profile-specific authorization failures and cancellation")
    for profile in data["profiles"]:
        profile.update(linked=False,enabled=False)
    data.update(cloudReady=False,googleReady=False)
    page.evaluate("refresh()")
    page.set_viewport_size({"width":320,"height":660})
    for provider,client in CLIENT_IDS.items():
        page.locator("#"+provider).click()
        page.locator("#action").click()
        verify_layout(page)
        assert page.locator("#clientId").get_attribute("type")=="password"
        google = provider=="google"
        assert bool(page.locator("#clientSecret").count())==google
        if google:
            assert page.locator("#clientSecret").get_attribute("type")=="password"
            invalid=[("AIza"+"a"*35,"","google_api_key"),(client,"AIza"+"a"*35,"google_api_key"),
                     ("a"*256+client,"","google_client"),(client,"","google_secret"),(client,"x"*257,"google_secret")]
        else:
            invalid=[(client+"x","","ms_client")]
        prior=sum(path=="/api/client" for _,path,_ in calls)
        for value,secret,err in invalid:
            page.locator("#clientId").fill(value)
            if google:
                page.locator("#clientSecret").fill(secret)
            page.locator("#sheetBody .primary").click()
            assert page.locator("#sheetError").inner_text()==page.evaluate("code=>notice(code)",err)
            assert sum(path=="/api/client" for _,path,_ in calls)==prior
            assert page.evaluate("sheet.scrollWidth <= sheet.clientWidth+1")
        for client_error in ("storage_write",None):
            page.locator("#clientId").fill(" "+client+" ")
            if google:
                page.locator("#clientSecret").fill(" "+TEST_SECRET+" ")
            page.locator("#sheetBody .primary").click()
            if client_error:
                page.wait_for_function("() => $('sheetError').textContent===notice('storage_write')")
                if google:
                    assert not page.locator("#clientSecret").input_value()
        page.locator("#sheet").wait_for(state="hidden")
        page.wait_for_function("provider=>ready(provider) && !pending",arg=provider)
        page.locator("#action").click()
        link_error="auth_client" if google else "auth_public"
        page.get_by_role("button",name="Gerar código").click()
        page.wait_for_function("code => $('sheetError').textContent===notice(code)",arg=link_error)
        link_error=None
        page.locator("#sheetBody button.link").click()
        assert page.locator("#clientId").input_value()==""
        assert TEST_SECRET not in page.locator("body").inner_text()
        assert TEST_SECRET not in page.evaluate("JSON.stringify([localStorage,sessionStorage])")
        page.locator("#closeBtn").click()
        print("PASS:",provider,"credential validation without truncation, storage error, save and edit")
    page.locator("#action").click()
    page.get_by_role("button",name="Gerar código").click()
    page.get_by_text(PROVIDERS[provider][1]).wait_for(state="visible")
    page.wait_for_function("() => !pending")
    generation+=1
    data["profiles"][1]["pendingLink"]={"provider":provider,"generation":generation}
    cancel.click()
    page.wait_for_function("g=>!pending && !sheet.open && current().pendingLink?.generation===g",arg=generation)
    assert data["profiles"][1]["pendingLink"]["generation"]==generation
    page.locator("#settingsBtn").click()
    cancel.click()
    page.wait_for_function("() => !pending && !current().pendingLink && !sheet.open")
    page.locator("#action").click()
    assert page.locator("#sheetBody button.link").is_visible()
    page.locator("#closeBtn").click()
    print("PASS: stale QR cannot cancel a newer attempt and settings cancellation unlocks editing")
    page.locator("#settingsBtn").click()
    page.get_by_role("button",name="Sair deste aparelho").click()
    page.locator("#signIn").wait_for(state="visible")
    assert page.locator("#dashboard").is_hidden()
    assert not page.evaluate("sessionStorage.getItem('cloudsave.session')")
    data["profiles"][0].update(name="<svg onload=window.qaIssue=1>"+"Á"*80, games=12345)
    page.set_viewport_size({"width":320,"height":660})
    page.goto(HOST+"/#"+KEY)
    page.locator("#dashboard").wait_for(state="visible")
    page.get_by_text("Á"*20).first.wait_for(state="attached")
    assert not page.evaluate("window.qaIssue"), "Profile name rendered as markup"
    verify_layout(page)
    data.update(profiles=[],history=[],cloudReady=False,googleReady=False)
    data["console"].update(online=False,automatic=False)
    page.reload()
    page.wait_for_timeout(250)
    assert "Amanda" not in page.locator("body").inner_text()
    verify_layout(page)
    denied = True
    page.reload()
    page.locator("#signIn").wait_for(state="visible")
    assert page.locator("#dashboard").is_hidden()
    assert not page.evaluate("sessionStorage.getItem('cloudsave.session')")
    denied = False
    assert not faults, faults
    print("PASS: local assets, pairing, 4 viewports, long names, markup, empty profiles")
    data.update(sample())
    page.set_viewport_size({"width":1280,"height":720})
    denied = True
    page.goto(HOST+"/tv#"+KEY)
    page.locator("#signIn").wait_for(state="visible")
    assert not page.locator("#pairingQR").count()
    denied=False
    count=len(calls)
    page.goto(HOST+"/tv#"+KEY)
    page.locator("#pairingQR").wait_for(state="visible")
    if qr:
        decode(page.screenshot(),HOST+"/#"+KEY)
    page.reload()
    page.locator("#pairingQR").wait_for(state="visible")
    assert len(calls)==count+2 and all(path=="/api/status" for _,path,_ in calls[count:])
    assert page.evaluate("location.hash")=="" and "/pair/console" not in pair_calls
    print("PASS: remote TV validates status, rejects expired session and revalidates on reload")
    count=len(calls)
    page.goto(CONSOLE+"/tv#WRONGKEY1234")
    page.locator("#pairingQR").wait_for(state="visible")
    assert page.evaluate("location.href")==CONSOLE+"/tv"
    assert not page.evaluate("sessionStorage.getItem('cloudsave.session')")
    assert pair_calls[-1]=="/pair/console" and len(calls)==count
    for language in ("en","es","pt-BR"):
        page.locator("#language").select_option(language)
        page.locator("#pairingQR").wait_for(state="visible")
        for w,h in ((1280,720),(1920,1080)):
            page.set_viewport_size({"width":w,"height":h})
            verify_layout(page)
            assert page.evaluate("document.documentElement.scrollHeight")<=h+1
            assert page.locator("#pairingAddress").inner_text()==origin
            assert page.locator("#pairingCode").inner_text()=="ABCD EFGH 2345"
            raw=page.screenshot()
            if qr:
                decode(raw,LAN+"/#"+KEY)
            if screenshots and language=="pt-BR":
                (screenshots/f"tv-{w}.png").write_bytes(raw)
    print("PASS: local TV, grouped code, PT/EN/ES at 720p and 1080p", "QR decoded" if qr else "")
    for origin in ("","http://127.0.0.1:7079","https://public.invalid"):
        page.reload()
        page.locator("#retryPair").wait_for(state="visible")
        assert page.locator("#pairingCode").inner_text()=="ABCD EFGH 2345"
        assert not page.locator("#pairingQR").count()
    origin=LAN
    page.locator("#retryPair").click()
    page.locator("#pairingQR").wait_for(state="visible")
    console_status=503
    page.reload()
    page.locator("#gateButton").wait_for(state="visible")
    assert not page.locator("#pairingCode").count()
    console_status=200
    origin=""
    page.locator("#gateButton").click()
    page.locator("#retryPair").wait_for(state="visible")
    page.locator("#gateButton").click()
    page.locator("#dashboard").wait_for(state="visible")
    assert page.evaluate("location.href")==CONSOLE+"/"
    assert KEY not in page.locator("body").inner_text()
    page.reload()
    page.locator("#dashboard").wait_for(state="visible")
    assert not faults,faults
    print("PASS: no LAN, invalid origins, retry, local setup and dashboard reload")
    verify_connection_test(page,data,calls)
    assert not faults,faults
    page.close()


if __name__ == "__main__":
    parser = ArgumentParser()
    parser.add_argument("--screenshots", type=Path)
    parser.add_argument("--qr", action="store_true")
    args = parser.parse_args()
    with sync_playwright() as playwright:
        browser=playwright.chromium.launch(channel=os.getenv("QA_BROWSER","chrome"),headless=True)
        try:
            run(browser,args.screenshots,args.qr)
        finally:
            browser.close()
