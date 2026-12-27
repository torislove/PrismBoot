"""Local read-only user dashboard. No browser endpoint can write boot settings."""
from __future__ import annotations

import json
import os
import re
import subprocess
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

import health

ROOT = Path(__file__).resolve().parent
PORT = 8786


def read(*cmd: str) -> str:
    try:
        p = subprocess.run(cmd, timeout=4, capture_output=True, text=True, env=dict(os.environ, LC_ALL='C'))
        return p.stdout.strip() if p.returncode == 0 else ''
    except (OSError, subprocess.TimeoutExpired):
        return ''


def inventory(raw: str, esp: Path = Path('/boot/efi'), part: str = ''):
    def field(key: str) -> str:
        m = re.search('^' + key + r': ([0-9A-Fa-f,]+)', raw, re.M)
        return m[1] if m else ''

    order = [x for x in field('BootOrder').split(',') if x]
    first_id = order[0] if order else ''
    current_id = field('BootCurrent')
    next_id = field('BootNext')
    items = []
    for line in raw.splitlines():
        m = re.match(
            r'Boot([0-9a-fA-F]{4})([ *])\s*(.*?)\s+HD\(\d+,(?:GPT|MBR),([^,]+),[^)]+\)/(?:File\()?([^)\s]+?\.efi)\)?',
            line,
            re.I,
        )
        if not m:
            continue
        key, enabled, label, uuid, loader = m.groups()
        path = loader.replace(chr(92), '/').lstrip('/')
        if '..' in path.split('/'):
            continue
        verified = bool(part and uuid.lower() == part.lower() and (esp / path).is_file())
        items.append(
            dict(
                id=key,
                label=label[:70],
                active=enabled == '*',
                verified=verified,
                current=key == current_id,
                first=key == first_id,
                once=key == next_id,
            )
        )
    return sorted(items, key=lambda x: order.index(x['id']) if x['id'] in order else 999)


def _detect_distro() -> str:
    osr = Path('/etc/os-release')
    try:
        for line in osr.read_text(encoding='utf-8').splitlines():
            if line.startswith('PRETTY_NAME='):
                return line.split('=', 1)[1].strip().strip('"')
    except OSError:
        pass
    return 'Linux'


def status():
    dev = read('findmnt', '-no', 'SOURCE', '/boot/efi')
    part = read('lsblk', '-no', 'PARTUUID', dev) if dev else ''
    items = inventory(read('efibootmgr'), part=part)
    clock = read('timedatectl', 'show', '-p', 'NTPSynchronized', '--value')
    network = read('nmcli', '-t', '-f', 'TYPE,STATE', 'device')
    bt = read('bluetoothctl', 'show')
    update_svc = read('systemctl', 'is-enabled', 'prismboot-update.service')
    return dict(
        distro=_detect_distro(),
        entries=items,
        clock=time.strftime('%H:%M:%S %Z'),
        sync={'yes': 'Synced', 'no': 'Not synced'}.get(clock, 'Unknown'),
        rtc_mode=health.rtc_mode(),
        wifi='Connected' if 'wifi:connected' in network else ('Offline' if network else 'Unknown'),
        bluetooth=('On · ' + str(len(read('bluetoothctl', 'devices', 'Connected').splitlines())) + ' connected')
        if 'Powered: yes' in bt
        else ('Off' if bt else 'Unknown'),
        update_service='Enabled' if update_svc == 'enabled' else 'Manual / inactive',
        secure_boot=health.secure_boot_status(),
        efi_status=health.efi_status(),
        esp_free_mb=health.esp_free_mb(),
        theme=health.theme_status(),
        maintenance=health.installed(),
        direct=health.direct_status(),
        session=health.update_session_status(),
        updates=health.updates(),
        boot=health.boot_status(),
        time=time.time(),
    )


data = {}


def poll():
    global data
    while True:
        data = status()
        time.sleep(5)


def dashboard() -> bytes:
    base = (ROOT / 'index.html').read_text(encoding='utf-8')
    css = base.split('<style>')[1].split('</style>')[0]
    images = re.findall(r'<img src="(data:image/png;base64,[^"]+)"', base)
    return (
        """<!doctype html><meta charset=utf-8><meta name="viewport" content="width=device-width,initial-scale=1"><title>PrismBoot Live</title><style>"""
        + css
        + """
    section button{width:clamp(185px,21vw,274px);font-size:22px}section img{width:38%}
    section span{font-size:13px;color:#e3ecff}section b{font-weight:500}
    #health{display:grid;grid-template-columns:repeat(auto-fit,minmax(190px,1fr));gap:14px;margin:28px auto;max-width:1020px}
    #health div{padding:12px 16px;border-left:2px solid #7cd8ff55;background:#ffffff08;border-radius:0 10px 10px 0;text-align:left}
    #health div.warn{border-left-color:#ffbe5c}
    #health small{margin:0 0 6px;display:block;color:#a8c6e8;font-size:12px;letter-spacing:.04em}
    footer a{color:#e7f3ff;text-decoration:none;background:#ffffff12;border:1px solid #ffffff42;border-radius:30px;padding:10px 18px;font-size:14px}
    .india{display:inline-flex;align-items:center;gap:8px;margin-top:18px;padding:7px 16px;border-radius:999px;background:#ffffff10;border:1px solid #ffffff38;font-size:13px;color:#edf5ff;position:relative;overflow:hidden}
    .india:before{content:"";position:absolute;left:0;right:0;bottom:0;height:2px;background:linear-gradient(90deg,#ff9933,#ffffff,#138808,#ff9933);background-size:200% 100%;animation:tri 4s linear infinite}
    .heart{display:inline-block;color:#ff6b81;animation:pulse 1.5s ease-in-out infinite}
    .flag{display:inline-block;width:18px;height:12px;border-radius:2px;background:linear-gradient(180deg,#ff9933 33.3%,#ffffff 33.3% 66.6%,#138808 66.6%);box-shadow:0 0 6px #ffffff44}
    @keyframes tri{to{background-position:200% 0}}@keyframes pulse{0%,100%{transform:scale(1)}50%{transform:scale(1.22)}}
    p{margin:32px 0 8px}[hidden]{display:none!important}#detail{line-height:1.45}
    </style><main><header>PRISMBOOT &nbsp; / &nbsp; LIVE ON THIS COMPUTER</header>
    <div id=banner aria-live=polite><strong id=headline>Checking firmware…</strong><div id=detail></div><div id=track></div></div>
    <section></section><p id=choice>Choose a card to inspect its boot entry.</p>
    <div id=health></div><footer><button id=refresh>Check now</button><a href="/diagnostics" download="prismboot-diagnostics.json">Save health report</a><a href="/preview">Try simulator</a></footer>
    <small id=stamp></small>
    <div class=india><span class=flag aria-hidden=true></span> Made with <span class=heart aria-hidden=true>♥</span> in India · Developer: Kadiyala Manoj · <a href="https://scraper.co.in" target="_blank" rel="noopener">scraper.co.in</a> · <a href="https://scraper.co.in/pricing/" target="_blank" rel="noopener">Razorpay Support</a> · <a href="https://github.com/torislove/PrismBoot" target="_blank" rel="noopener">GitHub</a></div></main>
    <script>const logos="""
        + json.dumps(images)
        + """;</script><script src="/live.js"></script>"""
    ).encode('utf-8')


class Handler(BaseHTTPRequestHandler):
    def log_message(self, *args):
        pass

    def do_GET(self):
        host = self.headers.get('Host', '')
        if host not in (f'127.0.0.1:{PORT}', f'localhost:{PORT}') or self.headers.get('Sec-Fetch-Site') == 'cross-site':
            return self.send_error(403)
        if self.path == '/':
            body, mime = dashboard(), 'text/html'
        elif self.path == '/status':
            body, mime = json.dumps(data).encode('utf-8'), 'application/json'
        elif self.path == '/diagnostics':
            body, mime = json.dumps(health.sanitize_report(data), indent=2).encode('utf-8'), 'application/json'
        elif self.path == '/preview':
            body, mime = (ROOT / 'index.html').read_bytes(), 'text/html'
        elif self.path == '/live.js':
            body, mime = (ROOT / 'live.js').read_bytes(), 'text/javascript'
        elif self.path.startswith('/icons/') and self.path.endswith('.png'):
            name = Path(self.path).name
            icon_file = (ROOT / 'theme/icons' / name).resolve()
            if icon_file.parent != (ROOT / 'theme/icons').resolve() or not icon_file.is_file():
                return self.send_error(404)
            body, mime = icon_file.read_bytes(), 'image/png'
        else:
            return self.send_error(404)
        self.send_response(200)
        self.send_header('Content-Type', mime + '; charset=utf-8')
        self.send_header('Cache-Control', 'no-store')
        self.send_header(
            'Content-Security-Policy',
            "default-src 'self'; img-src 'self' data:; script-src 'self' 'unsafe-inline'; style-src 'unsafe-inline'; frame-ancestors 'none'",
        )
        self.end_headers()
        self.wfile.write(body)


if __name__ == '__main__':
    data = status()
    server = ThreadingHTTPServer(('127.0.0.1', PORT), Handler)
    threading.Thread(target=poll, daemon=True).start()
    server.serve_forever()
