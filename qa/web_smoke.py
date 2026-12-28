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


def run(browser, screenshots, qr):
    if screenshots:
        screenshots.mkdir(parents=True,exist_ok=True)
    page = browser.new_page(locale="pt-BR", reduced_motion="reduce", service_workers="block")
    page.set_default_timeout(4000)
    faults, calls = [], []
    page.on("pageerror", lambda exc: faults.append(str(exc)))
    data = sample()
    denied = False
    pair_calls = []
    notify_status, console_status, origin = 200, 200, LAN

    def route(request_route):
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
            calls.append((req.method,url.path,req.post_data))
            if req.headers.get("x-cloudsave") != KEY:
                faults.append("Missing pairing header")
                return request_route.fulfill(status=403,json={"error":"Acesso negado"})
            if denied:
                return request_route.fulfill(status=401,json={"error":"bad_request"})
            if url.path == "/api/status" and req.method == "GET":
                return request_route.fulfill(json=data)
            if req.method == "POST" and url.path == "/api/backup":
                return request_route.fulfill(json={"ok":True})
            if req.method == "POST" and url.path == "/api/automatic":
                body = json.loads(req.post_data)
                data["console"].update(automatic=body["enabled"], settleSeconds=body["settleSeconds"])
                return request_route.fulfill(json={"ok":True})
            if req.method == "POST" and url.path == "/api/link":
                provider = json.loads(req.post_data).get("provider")
                if provider not in PROVIDERS:
                    return request_route.fulfill(status=400,json={"error":"Unsupported provider"})
                link, code = PROVIDERS[provider]
                return request_route.fulfill(json={"url":link,"code":code,"expires":900})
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
    for language in ("en","es","pt-BR"):
        page.locator("#language").select_option(language)
        page.wait_for_function("code=>document.documentElement.lang===code",arg=language)
        labels.add(page.locator("#dashboard h1").inner_text())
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
        page.locator("#closeBtn").click()
        print("PASS:",provider,"QR decoded" if qr else "link checked","and selected profile ID")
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
