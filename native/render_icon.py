"""Render our existing dashboard logo into the 512 px Media tile using Chrome."""
from base64 import b64decode
from pathlib import Path
from struct import unpack_from
from playwright.sync_api import sync_playwright

root=Path(__file__).resolve().parent
html=(root.parent/"web/index.html").read_text(encoding="utf-8")
symbol=html.split('<symbol id="cloud" viewBox="0 0 360 280">',1)[1].split('</symbol>',1)[0]
svg="""<svg xmlns="http://www.w3.org/2000/svg" width="512" height="512" viewBox="0 0 512 512">
  <defs>
    <linearGradient id="night" x1=".2" y1="0" x2=".8" y2="1">
      <stop stop-color="#0a254a"/><stop offset=".55" stop-color="#091631"/><stop offset="1" stop-color="#100d2b"/>
    </linearGradient>
    <radialGradient id="aura">
      <stop stop-color="#746bff" stop-opacity=".54"/><stop offset=".65" stop-color="#356aff" stop-opacity=".15"/>
      <stop offset="1" stop-color="#3940ce" stop-opacity="0"/>
    </radialGradient>
  </defs>
  <rect width="512" height="512" fill="url(#night)"/>
  <ellipse cx="256" cy="287" rx="313" ry="255" fill="url(#aura)"/>
  <g transform="translate(-3 57) scale(1.44)">""" + symbol + """</g></svg>"""
with sync_playwright() as driver:
    chrome=driver.chromium.launch(channel='chrome',headless=True)
    page=chrome.new_page()
    url=page.evaluate("""async svg => {
        const image=new Image();
        image.src='data:image/svg+xml;charset=utf-8,'+encodeURIComponent(svg);
        await image.decode();
        const canvas=document.createElement('canvas');
        canvas.width=canvas.height=512;
        canvas.getContext('2d').drawImage(image,0,0);
        return canvas.toDataURL('image/png');
    }""",svg)
    chrome.close()
png=b64decode(url.split(',')[1])
assert unpack_from(">IIBB",png,16)==(512,512,8,6)
(root/'media/icon0.png').write_bytes(png)
