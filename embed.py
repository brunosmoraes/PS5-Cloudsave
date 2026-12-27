"""Bundle only public files. Never copy config or credentials into the ELF."""
from pathlib import Path
root = Path(__file__).resolve().parent
with (root / 'assets.h').open('w',encoding='utf-8',newline='\n') as f:
    f.write('#pragma once\n')
    for file, symbol in [('index.html','index_html'),('app.js','app_js'),('style.css','style_css'),('qr.js','qr_js')]:
        content = (root/'web'/file).read_text(encoding='utf-8-sig')
        assert ')CLOUDSAVE"' not in content
        f.write(f'constexpr char {symbol}[] = R"CLOUDSAVE({content})CLOUDSAVE";\n')
