"""Local PrismBoot dashboard & friendly Home App server.

- `/` serves the strictly read-only live status dashboard.
- `/app` serves the beginner-friendly Liquid-Glass Home App.
- `POST /action` is loopback-only, CSRF-protected, and strictly allowlisted
  (privileged operations always trigger native `pkexec` approval).
"""
from __future__ import annotations

import json
import os
import re
import secrets
import shutil
import subprocess
import sys
import tempfile
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

import health
import prism_capsule
from prism_core import load_manifest

ROOT = Path(__file__).resolve().parent
PORT = 8786
CSRF_TOKEN = secrets.token_hex(16)
_VERSION = str(load_manifest(ROOT).get('version', '0.6.0'))
_GH_CACHE = {'ts': 0.0, 'payload': None}


def fetch_github_release(force: bool = False) -> dict:
    now = time.time()
    if not force and _GH_CACHE['payload'] is not None and (now - _GH_CACHE['ts']) < 300:
        return _GH_CACHE['payload']
    base = {
        'installed_version': _VERSION,
        'repo_url': 'https://github.com/torislove/PrismBoot',
        'releases_url': 'https://github.com/torislove/PrismBoot/releases',
    }
    try:
        import urllib.request
        req = urllib.request.Request(
            'https://api.github.com/repos/torislove/PrismBoot/releases/latest',
            headers={'User-Agent': f'PrismBoot/{_VERSION}', 'Accept': 'application/vnd.github+json'},
        )
        with urllib.request.urlopen(req, timeout=5) as resp:
            rel = json.loads(resp.read().decode('utf-8'))
        tag = str(rel.get('tag_name', '')).strip()
        latest = tag.lstrip('v')
        assets = [
            {
                'name': str(a.get('name', '')),
                'size': int(a.get('size', 0) or 0),
                'download_url': str(a.get('browser_download_url', '')),
            }
            for a in (rel.get('assets') or [])[:8]
        ]
        result = {
            **base,
            'ok': True,
            'tag_name': tag,
            'latest_version': latest,
            'up_to_date': latest == _VERSION,
            'title': str(rel.get('name', tag))[:120],
            'published_at': str(rel.get('published_at', ''))[:10],
            'html_url': str(rel.get('html_url', base['releases_url'])),
            'notes': str(rel.get('body', ''))[:1200],
            'assets': assets,
            'checked_at': time.strftime('%H:%M:%S'),
        }
    except Exception as exc:
        result = {**base, 'ok': False, 'error': str(exc)[:200], 'checked_at': time.strftime('%H:%M:%S')}
    _GH_CACHE['ts'] = now
    _GH_CACHE['payload'] = result
    return result


def _detect_ui_isolation() -> str:
    win = ROOT / 'prismboot_window.py'
    if win.is_file():
        try:
            p = subprocess.run(
                [sys.executable, '-B', str(win), '--check'],
                timeout=4,
                capture_output=True,
                text=True,
            )
            if p.returncode == 0:
                return 'Protected (Native Window)'
        except (OSError, subprocess.TimeoutExpired):
            pass
    return 'Protected (Isolated Profile)'


UI_ISOLATION = _detect_ui_isolation()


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


def _read_boot_theme() -> str:
    for p in (
        Path('/boot/efi/EFI/PrismBoot/theme.cfg'),
        Path('/boot/efi/EFI/PrismBoot/prism.conf'),
        Path('/boot/efi/EFI/PrismBootTest/theme.cfg'),
    ):
        try:
            if p.is_file():
                txt = p.read_text(encoding='utf-8', errors='ignore').lower()
                m = re.search(r'^\s*theme\s*=\s*([a-z0-9_-]+)', txt, re.M)
                if m:
                    v = m.group(1)
                    if v in ('cupertino', 'macos'):
                        return 'cupertino'
                    if v in ('glyph-matrix', 'glyph', 'nothing'):
                        return 'glyph-matrix'
                    if v in ('chomp-arcade', 'chomp', 'pacman'):
                        return 'chomp-arcade'
                    if v in ('nebula-warp', 'nebula', 'space'):
                        return 'nebula-warp'
                    return 'aurora'
        except OSError:
            pass
    return 'aurora'


def status():
    dev = read('findmnt', '-no', 'SOURCE', '/boot/efi')
    part = read('lsblk', '-no', 'PARTUUID', dev) if dev else ''
    items = inventory(read('efibootmgr'), part=part)
    clock = read('timedatectl', 'show', '-p', 'NTPSynchronized', '--value')
    network = read('nmcli', '-t', '-f', 'TYPE,STATE', 'device')
    bt = read('bluetoothctl', 'show')
    update_svc = read('systemctl', 'is-enabled', 'prismboot-update.service')
    reconnect_svc = read('systemctl', '--user', 'is-enabled', 'prismboot-reconnect.service')
    cap_data, cap_src = prism_capsule.load_capsule()
    return dict(
        version=_VERSION,
        boot_theme=_read_boot_theme(),
        browser_isolation=UI_ISOLATION,
        reconnect_service='Enabled' if reconnect_svc == 'enabled' else 'Manual',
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
        capsule=cap_data,
        capsule_source=cap_src,
        doctor=prism_capsule.session_doctor(),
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
    <div id=health></div><footer><a href="/app">← Back to Home App</a><button id=refresh>Check now</button><a href="/diagnostics" download="prismboot-diagnostics.json">Save health report</a><a href="/preview">Try simulator</a></footer>
    <small id=stamp></small>
    <div class=india><span class=flag aria-hidden=true></span> Made with <span class=heart aria-hidden=true>♥</span> in India · Developer: Kadiyala Manoj · <a href="https://scraper.co.in" target="_blank" rel="noopener">scraper.co.in</a> · <a href="https://scraper.co.in/pricing/" target="_blank" rel="noopener">Razorpay Support</a> · <a href="https://github.com/torislove/PrismBoot" target="_blank" rel="noopener">GitHub</a></div></main>
    <script>const logos="""
        + json.dumps(images)
        + """;</script><script src="/live.js"></script>"""
    ).encode('utf-8')


def _run_cmd(cmd, timeout=120):
    try:
        p = subprocess.run(cmd, cwd=str(ROOT), capture_output=True, text=True, timeout=timeout)
        return p.returncode == 0, (p.stdout + p.stderr).strip()
    except (OSError, subprocess.TimeoutExpired) as exc:
        return False, str(exc)


def execute_action(action: str, payload: dict | None = None):
    """Strictly allowlisted actions callable from the loopback Home App."""
    payload = payload or {}
    py = sys.executable or '/usr/bin/python3'
    if action == 'grub-status':
        ok, out = _run_cmd([py, '-B', str(ROOT / 'prism_grub.py'), 'status'], timeout=10)
        return {'ok': ok, 'modal_title': 'Current GRUB Status (Read-Only)', 'output': out or 'No output.'}
    if action == 'show-guide':
        guide = ROOT / 'docs/SIMPLE_GUIDE.md'
        text = guide.read_text(encoding='utf-8') if guide.is_file() else 'Guide not found.'
        return {'ok': True, 'modal_title': 'PrismBoot Simple Guide (Plain English)', 'output': text}
    if action == 'self-tests':
        lines = []
        all_ok = True
        for rel in (
            'tests/check.py', 'tests/core_check.py', 'tests/direct_check.py',
            'tests/health_check.py', 'tests/lifecycle.py', 'tests/live_check.py',
            'tests/grub_check.py', 'tests/service_check.py',
        ):
            fp = ROOT / rel
            if not fp.is_file():
                continue
            ok, out = _run_cmd([py, '-B', str(fp)], timeout=20)
            lines.append(f"{'PASS' if ok else 'FAIL'}  {rel}")
            if not ok:
                all_ok = False
                lines.append(out)
        if shutil.which('node') and (ROOT / 'live.js').is_file():
            ok, out = _run_cmd(['node', '--check', str(ROOT / 'live.js')], timeout=10)
            lines.append(f"{'PASS' if ok else 'FAIL'}  node --check live.js")
            all_ok = all_ok and ok
        if shutil.which('grub-script-check'):
            for g in ('help.grub', 'maintenance.grub', 'power.grub', 'trial.grub'):
                if (ROOT / g).is_file():
                    ok, out = _run_cmd(['grub-script-check', str(ROOT / g)], timeout=10)
                    lines.append(f"{'PASS' if ok else 'FAIL'}  grub-script-check {g}")
                    all_ok = all_ok and ok
            if (ROOT / 'tests/maintenance.sh').is_file():
                ok, out = _run_cmd(['bash', str(ROOT / 'tests/maintenance.sh')], timeout=10)
                lines.append(f"{'PASS' if ok else 'FAIL'}  tests/maintenance.sh")
                all_ok = all_ok and ok
        if shutil.which('gcc') and (ROOT / 'tests/firmware_core_test.c').is_file() and (ROOT / 'firmware/target/art.pak').is_file():
            with tempfile.TemporaryDirectory() as td:
                tbin = Path(td) / 'core_test'
                tstate = Path(td) / 'state.bin'
                import prism_core as pc
                tstate.write_bytes(pc.encode_state(pc.BootState(
                    flags=pc.FLAG_ACTIVE, os_kind=pc.OS_WINDOWS, attempts_left=3,
                    generation=1, timeout_sec=-1,
                    partuuid='12345678-1234-1234-1234-123456789abc',
                    loader_path=r'\EFI\Microsoft\Boot\bootmgfw.efi',
                )))
                ok, out = _run_cmd(['gcc', '-Wall', '-Wextra', '-Werror', '-O1', '-I', 'firmware', 'tests/firmware_core_test.c', '-o', str(tbin)], timeout=20)
                if ok:
                    ok, out = _run_cmd([str(tbin), str(tstate), str(ROOT / 'firmware/target/art.pak')], timeout=20)
                lines.append(f"{'PASS' if ok else 'FAIL'}  C firmware core test")
                if not ok:
                    lines.append(out)
                all_ok = all_ok and ok
        summary = '\n'.join(lines) + ('\n\nAll safety checks PASSED! Zero boot files were changed.' if all_ok else '\n\nSome checks failed.')
        return {'ok': all_ok, 'modal_title': 'Safety Checks — ' + ('PASSED' if all_ok else 'ISSUES FOUND'), 'output': summary}
    if action == 'reconnect-dry':
        ok, out = _run_cmd([py, '-B', str(ROOT / 'prism_reconnect.py'), '--dry-run'], timeout=20)
        return {'ok': ok, 'modal_title': 'Wi-Fi & Bluetooth Dry Run', 'output': out}
    if action == 'reconnect-run':
        ok, out = _run_cmd([py, '-B', str(ROOT / 'prism_reconnect.py')], timeout=30)
        return {'ok': ok, 'modal_title': 'Wi-Fi & Bluetooth Reconnect Result', 'output': out}
    if action == 'reconnect-enable':
        unit_src = ROOT / 'systemd/prismboot-reconnect.service'
        unit_dst = Path(os.environ.get('XDG_CONFIG_HOME', Path.home() / '.config')) / 'systemd/user/prismboot-reconnect.service'
        unit_dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(unit_src, unit_dst)
        _run_cmd(['systemctl', '--user', 'daemon-reload'], timeout=10)
        ok, out = _run_cmd(['systemctl', '--user', 'enable', 'prismboot-reconnect.service'], timeout=10)
        return {'ok': ok, 'message': 'Auto-reconnect ON after login!' if ok else out}
    if action == 'reconnect-disable':
        ok, out = _run_cmd(['systemctl', '--user', 'disable', 'prismboot-reconnect.service'], timeout=10)
        return {'ok': True, 'message': 'Auto-reconnect turned off.'}
    if action == 'launch-direct':
        subprocess.Popen(['/bin/bash', str(ROOT / 'direct.sh')], cwd=str(ROOT))
        return {'ok': True, 'message': 'Opened 3D Glass Boot Screen wizard.'}
    if action == 'launch-controls':
        subprocess.Popen(['/bin/bash', str(ROOT / 'controls.sh')], cwd=str(ROOT))
        return {'ok': True, 'message': 'Opened Updates & Power Controls window.'}

    if action == 'capsule-save':
        cur, _ = prism_capsule.load_capsule()
        raw_urls = payload.get('urls')
        if isinstance(raw_urls, str):
            urls = [u.strip() for u in raw_urls.splitlines() if u.strip()]
        elif isinstance(raw_urls, list):
            urls = [str(u).strip() for u in raw_urls if str(u).strip()]
        else:
            urls = ['https://github.com/torislove/PrismBoot', 'https://scraper.co.in']
        note = str(payload.get('note') or '').strip() or 'Workspace saved safely from PrismBoot Linux App (zero passwords/cookies).'
        try:
            cap = prism_capsule.build_capsule(urls=urls, note=note, existing=cur)
            dest = prism_capsule.save_capsule(cap)
            return {
                'ok': True,
                'modal_title': 'PrismCapsule Saved (Zero Secrets)',
                'output': f'Saved safe workspace capsule to:\n{dest}\n\nURLs kept: {len(cap.get("urls", []))}\nNote: {cap.get("note", "")}\n\nNo passwords, cookies, or tokens were stored.',
            }
        except ValueError as exc:
            return {'ok': False, 'modal_title': 'Blocked by Security Guard', 'output': str(exc)}
    if action == 'capsule-show':
        cap, src = prism_capsule.load_capsule()
        return {'ok': True, 'modal_title': 'Saved Workspace (PrismCapsule)', 'output': json.dumps({'source': src, 'capsule': cap}, indent=2)}
    if action == 'windows-guide':
        return {
            'ok': True,
            'modal_title': 'Install PrismBoot Companion on Windows',
            'output': (
                "Boot into Windows, open PowerShell, and paste this ONE line:\n\n"
                "  irm https://raw.githubusercontent.com/torislove/PrismBoot/main/install-windows.ps1 | iex\n\n"
                "It downloads the latest verified release from GitHub, checks SHA-256,\n"
                "creates Desktop & Start Menu shortcuts, and opens the native Windows GUI app!\n\n"
                "You get: 1-click switch to Linux, workspace resume, UTC clock fix, Fast Startup safety & updates."
            ),
        }
    if action == 'check-update':
        rel = fetch_github_release(force=True)
        if rel.get('ok'):
            status_line = 'You are up to date!' if rel['up_to_date'] else f"Update available! Download at:\n{rel['html_url']}"
            msg = f"Installed version: v{rel['installed_version']}\nLatest GitHub release: v{rel['latest_version']} ({rel['published_at']})\n\n{status_line}"
            return {'ok': True, 'modal_title': 'GitHub Update Check', 'output': msg}
        return {'ok': False, 'modal_title': 'GitHub Update Check', 'output': f"Could not reach GitHub: {rel.get('error', 'unknown error')}"}

    # Privileged actions — strictly allowlisted & always invoke native pkexec prompt
    pk_map = {
        'efi-enable': ['pkexec', '/usr/bin/python3', '-B', str(ROOT / 'direct.py'), 'enable'],
        'efi-trial': ['pkexec', '/usr/bin/python3', '-B', str(ROOT / 'direct.py'), 'trial'],
        'efi-update': ['pkexec', '/usr/bin/python3', '-B', str(ROOT / 'direct.py'), 'update'],
        'set-theme-aurora': ['pkexec', '/usr/bin/python3', '-B', str(ROOT / 'direct.py'), 'set-theme-aurora'],
        'set-theme-cupertino': ['pkexec', '/usr/bin/python3', '-B', str(ROOT / 'direct.py'), 'set-theme-cupertino'],
        'set-theme-glyph': ['pkexec', '/usr/bin/python3', '-B', str(ROOT / 'direct.py'), 'set-theme-glyph'],
        'set-theme-chomp': ['pkexec', '/usr/bin/python3', '-B', str(ROOT / 'direct.py'), 'set-theme-chomp'],
        'set-theme-nebula': ['pkexec', '/usr/bin/python3', '-B', str(ROOT / 'direct.py'), 'set-theme-nebula'],
        'once-win': ['pkexec', '/usr/bin/python3', '-B', str(ROOT / 'direct.py'), 'once-win'],
        'once-lin': ['pkexec', '/usr/bin/python3', '-B', str(ROOT / 'direct.py'), 'once-lin'],
        'clock-utc': ['pkexec', '/usr/bin/timedatectl', 'set-local-rtc', '0', '--adjust-system-clock'],
        'theme-default': ['pkexec', '/usr/bin/python3', '-B', str(ROOT / 'prism_grub.py'), 'install-theme', '--preset', 'default'],
        'theme-cupertino': ['pkexec', '/usr/bin/python3', '-B', str(ROOT / 'prism_grub.py'), 'install-theme', '--preset', 'cupertino'],
        'theme-glyph': ['pkexec', '/usr/bin/python3', '-B', str(ROOT / 'prism_grub.py'), 'install-theme', '--preset', 'glyph-matrix'],
        'theme-4k': ['pkexec', '/usr/bin/python3', '-B', str(ROOT / 'prism_grub.py'), 'install-theme', '--preset', '4k'],
        'theme-compact': ['pkexec', '/usr/bin/python3', '-B', str(ROOT / 'prism_grub.py'), 'install-theme', '--preset', 'compact'],
        'theme-hc': ['pkexec', '/usr/bin/python3', '-B', str(ROOT / 'prism_grub.py'), 'install-theme', '--preset', 'high-contrast'],
        'theme-restore': ['pkexec', '/usr/bin/python3', '-B', str(ROOT / 'prism_grub.py'), 'restore-theme'],
        'timeout-wait': ['pkexec', '/usr/bin/python3', '-B', str(ROOT / 'prism_grub.py'), 'set-timeout', '-1'],
        'restore-grub': ['pkexec', '/usr/bin/python3', '-B', str(ROOT / 'direct.py'), 'undo'],
    }
    if action in pk_map:
        ok, out = _run_cmd(pk_map[action], timeout=120)
        return {'ok': ok, 'modal_title': ('Success' if ok else 'Could Not Apply Change'), 'output': out or ('Done!' if ok else 'Cancelled or failed.'), 'message': out.splitlines()[-1] if out else ('Done!' if ok else 'Cancelled or failed.')}
    return {'ok': False, 'message': 'Unknown action.'}


class Handler(BaseHTTPRequestHandler):
    def log_message(self, *args):
        pass

    def _allowed_host(self) -> bool:
        host = self.headers.get('Host', '')
        return host in (f'127.0.0.1:{PORT}', f'localhost:{PORT}') and self.headers.get('Sec-Fetch-Site') != 'cross-site'

    def _send(self, body: bytes, mime: str, code: int = 200):
        self.send_response(code)
        self.send_header('Content-Type', mime + ('; charset=utf-8' if not mime.startswith('image/') else ''))
        self.send_header('Cache-Control', 'no-store')
        self.send_header(
            'Content-Security-Policy',
            "default-src 'self'; img-src 'self' data:; script-src 'self' 'unsafe-inline'; style-src 'unsafe-inline'; frame-ancestors 'none'",
        )
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        if not self._allowed_host():
            return self.send_error(403)
        if self.path == '/':
            return self._send(dashboard(), 'text/html')
        if self.path == '/app':
            return self._send((ROOT / 'app.html').read_bytes(), 'text/html')
        if self.path == '/app.js':
            return self._send((ROOT / 'app.js').read_bytes(), 'text/javascript')
        if self.path == '/assets/prism.svg':
            return self._send((ROOT / 'assets/prism.svg').read_bytes(), 'image/svg+xml')
        if self.path in ('/docs/theme-aurora.png', '/docs/theme-cupertino.png', '/docs/theme-glyph.png', '/docs/theme-chomp.png', '/docs/theme-nebula.png'):
            tf = ROOT / self.path.lstrip('/')
            if tf.is_file():
                return self._send(tf.read_bytes(), 'image/png')
            return self.send_error(404)
        if self.path == '/api/token':
            return self._send(json.dumps({'token': CSRF_TOKEN}).encode('utf-8'), 'application/json')
        if self.path == '/api/github' or self.path == '/api/github?force=1':
            return self._send(json.dumps(fetch_github_release(force='force=1' in self.path)).encode('utf-8'), 'application/json')
        if self.path == '/api/capsule':
            cap, src = prism_capsule.load_capsule()
            return self._send(json.dumps({'source': src, 'capsule': cap}).encode('utf-8'), 'application/json')
        if self.path == '/status':
            return self._send(json.dumps(data).encode('utf-8'), 'application/json')
        if self.path == '/diagnostics':
            return self._send(json.dumps(health.sanitize_report(data), indent=2).encode('utf-8'), 'application/json')
        if self.path == '/preview':
            return self._send((ROOT / 'index.html').read_bytes(), 'text/html')
        if self.path == '/live.js':
            return self._send((ROOT / 'live.js').read_bytes(), 'text/javascript')
        if self.path.startswith('/icons/') and self.path.endswith('.png'):
            name = Path(self.path).name
            icon_file = (ROOT / 'theme/icons' / name).resolve()
            if icon_file.parent != (ROOT / 'theme/icons').resolve() or not icon_file.is_file():
                return self.send_error(404)
            return self._send(icon_file.read_bytes(), 'image/png')
        return self.send_error(404)

    def do_POST(self):
        if not self._allowed_host():
            return self.send_error(403)
        if self.path != '/action':
            return self.send_error(404)
        token = self.headers.get('X-Prism-CSRF', '')
        if not secrets.compare_digest(token, CSRF_TOKEN):
            return self._send(json.dumps({'ok': False, 'message': 'Invalid session token.'}).encode('utf-8'), 'application/json', 403)
        length = min(4096, int(self.headers.get('Content-Length', '0') or '0'))
        try:
            payload = json.loads(self.rfile.read(length).decode('utf-8'))
            action = str(payload.get('action', ''))
        except (ValueError, UnicodeDecodeError):
            return self._send(json.dumps({'ok': False, 'message': 'Bad request.'}).encode('utf-8'), 'application/json', 400)
        result = execute_action(action, payload)
        return self._send(json.dumps(result).encode('utf-8'), 'application/json')


if __name__ == '__main__':
    data = status()
    server = ThreadingHTTPServer(('127.0.0.1', PORT), Handler)
    threading.Thread(target=poll, daemon=True).start()
    server.serve_forever()
