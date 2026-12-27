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
WHEN = datetime.now(timezone.utc).isoformat()
WIDTHS = [(320, 660), (390, 844), (768, 1024), (1440, 960)]


def sample():
    names = ["Amanda", "Diego", "Ana", "Jogador 4", "Luís"]
    return {
        "console": {"online": True, "automatic": True, "name": "PS5 • Sala"},
        "profiles": [
            {"id": f"1{i:07x}", "name": name, "games": 18+i,
             "linked": i == 0, "enabled": i == 0, "provider": "OneDrive" if i == 0 else "",
             "lastSync": WHEN if i == 0 else None} for i,name in enumerate(names)
        ],
        "history": [{"title": "Horizonte", "profile": "10000000", "time": WHEN, "status": "success"}],
        "cloudReady": True, "message": ""
    }


def verify_layout(page):
    issues = page.evaluate("""() => {
        const doc = document.documentElement, width = doc.clientWidth;
        const result = [];
        if(doc.scrollWidth>width+1) result.push('overflow '+doc.scrollWidth+' / '+width);
        for(const el of document.querySelectorAll('button, input:not([type=hidden]), a[href]')) {
            const r=el.getBoundingClientRect(), style=getComputedStyle(el);
            if(!r.width||!r.height||style.visibility==='hidden'||style.opacity==='0') continue;
            if(!el.textContent.trim()&&!el.getAttribute('aria-label')&&!el.title&&
               !el.getAttribute('aria-labelledby')&&!el.labels?.length&&!el.querySelector('img[alt]'))
                result.push('unlabeled '+el.outerHTML.slice(0,100));
        }
        return result;
    }""")
    assert not issues, (page.viewport_size, issues)


def run(browser, screenshots, qr):
    if screenshots:
        screenshots.mkdir(parents=True,exist_ok=True)
    page = browser.new_page(locale="pt-BR", reduced_motion="reduce", service_workers="block")
    page.set_default_timeout(4000)
    faults, calls = [], []
    page.on("pageerror", lambda exc: faults.append(str(exc)))
    data = sample()

    def route(request_route):
        req = request_route.request
        url = urlsplit(req.url)
        if KEY in req.url or KEY in req.headers.get("referer",""):
            faults.append("Pairing token present in URL or Referer")
        if url.netloc != "cloudsave.test":
            faults.append(f"External network request {url.netloc}")
            return request_route.abort()
        if url.path.startswith("/api/"):
            calls.append((req.method,url.path,req.post_data))
            if req.headers.get("x-cloudsave") != KEY:
                faults.append("Missing pairing header")
                return request_route.fulfill(status=403,json={"error":"Acesso negado"})
            if url.path == "/api/status" and req.method == "GET":
                return request_route.fulfill(json=data)
            if req.method == "POST" and url.path == "/api/link":
                return request_route.fulfill(json={"url":"https://microsoft.com/devicelogin",
                                                  "code":"TEST-3456","expires":900})
            if req.method == "POST" and url.path in ("/api/settings","/api/unlink"):
                body = json.loads(req.post_data)
                profile = next(p for p in data["profiles"] if p["id"] == body["id"])
                if url.path == "/api/settings":
                    profile["enabled"] = body["enabled"]
                else:
                    profile.update(linked=False,enabled=False)
                return request_route.fulfill(json={"ok":True})
            return request_route.fulfill(status=404,json={"error":"Rota não prevista"})
        target = ROOT / ("index.html" if url.path in ("/","/tv") else url.path.lstrip("/"))
        if target.resolve().is_relative_to(ROOT) and target.is_file():
            return request_route.fulfill(path=target, content_type=mimetypes.guess_type(target)[0])
        return request_route.fulfill(status=404)

    page.route("**/*",route)
    page.set_viewport_size({"width":390,"height":844})
    page.goto(HOST+"/")
    page.wait_for_timeout(150)
    assert not calls, "Opened user data without a pairing token"
    verify_layout(page)
    if screenshots:
        page.screenshot(path=screenshots/"access-390.png",full_page=True)
    page.locator("#signIn input").fill(KEY.lower())
    page.locator("#signIn button").click()
    page.locator("#dashboard").wait_for(state="visible")
    page.set_viewport_size({"width":1440,"height":960})
    page.goto(HOST+"/?fresh#"+KEY)
    page.locator("#profiles strong").first.wait_for(state="visible")
    assert page.evaluate("location.hash") == "", "Token remains in address bar"
    assert KEY not in page.locator("body").inner_text()
    assert all(m=="GET" for m,*_ in calls), "Unexpected write on page load"
    for w,h in WIDTHS:
        page.set_viewport_size({"width":w,"height":h})
        page.wait_for_timeout(150)
        verify_layout(page)
        if screenshots:
            page.screenshot(path=screenshots/f"web-{w}.png",full_page=True)
    page.set_viewport_size({"width":390,"height":844})
    page.locator("#profilePicker").click()
    page.locator("#profiles button").filter(has_text="Diego").click()
    assert "Diego" in page.locator("#profilePicker").inner_text()
    page.locator("#action").click()
    page.get_by_role("button",name="Gerar código").click()
    page.get_by_text("TEST-3456").wait_for(state="visible")
    assert [json.loads(body) for method,path,body in calls if method=="POST" and path=="/api/link"]==[{"id":"10000001"}]
    assert not data["profiles"][1]["linked"]
    assert page.locator("#sheet a").first.get_attribute("href")=="https://microsoft.com/devicelogin"
    verify_layout(page)
    if screenshots:
        page.screenshot(path=screenshots/"microsoft-390.png")
    if qr:
        sys.path.append(str(Path(__file__).parent / ".deps"))
        import zxingcpp
        from PIL import Image
        # On a phone the link opens locally. A second QR is shown on larger screens.
        page.set_viewport_size({"width":1440,"height":960})
        page.locator("#sheetBody .qr").wait_for(state="visible")
        codes = zxingcpp.read_barcodes(Image.open(io.BytesIO(page.screenshot())))
        assert any(code.text=="https://microsoft.com/devicelogin" for code in codes), [code.text for code in codes]
        print("PASS: Microsoft QR and selected profile ID")
    page.locator("#closeBtn").click()
    page.locator("#settingsBtn").click()
    page.get_by_role("button",name="Sair deste aparelho").click()
    page.locator("#signIn").wait_for(state="visible")
    assert page.locator("#dashboard").is_hidden()
    assert not page.evaluate("sessionStorage.getItem('cloudsave.session')")
    data["profiles"][0].update(name="<svg onload=window.qaIssue=1>"+"Á"*80, games=12345)
    page.set_viewport_size({"width":320,"height":660})
    page.goto(HOST+"/?test=long#"+KEY)
    page.get_by_text("Á"*20).first.wait_for(state="attached")
    assert not page.evaluate("window.qaIssue"), "Profile name rendered as markup"
    verify_layout(page)
    data.update(profiles=[],history=[],cloudReady=False)
    data["console"].update(online=False,automatic=False)
    page.goto(HOST+"/?test=empty#"+KEY)
    page.wait_for_timeout(250)
    assert "Amanda" not in page.locator("body").inner_text()
    verify_layout(page)
    assert not faults, faults
    print("PASS: local assets, pairing, 4 viewports, long names, markup, empty profiles")
    if qr:
        data.update(sample())
        page.set_viewport_size({"width":1920,"height":1080})
        page.goto(HOST+"/tv#"+KEY)
        page.wait_for_timeout(350)
        raw = page.screenshot()
        if screenshots:
            (screenshots/"tv-1920.png").write_bytes(raw)
        codes = zxingcpp.read_barcodes(Image.open(io.BytesIO(raw)))
        assert any(code.text==HOST+"/#"+KEY for code in codes), [code.text for code in codes]
        assert not faults, faults
        print("PASS: TV QR decoded on a 1920x1080 frame")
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
