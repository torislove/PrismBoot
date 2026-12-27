"""Local user dashboard. No browser endpoint can write boot settings."""
import json,os,re,subprocess,sys,time,threading,webbrowser
from http.server import BaseHTTPRequestHandler,ThreadingHTTPServer
from pathlib import Path
ROOT=Path(__file__).resolve().parent
PORT=8786
def read(*cmd):
    try:
        p=subprocess.run(cmd,timeout=4,capture_output=True,text=True,env=dict(os.environ,LC_ALL='C'))
        return p.stdout.strip() if p.returncode==0 else ''
    except (OSError,subprocess.TimeoutExpired):return ''
def inventory(raw,esp=Path('/boot/efi'),part=''):
    def field(key):
        m=re.search('^'+key+r': ([0-9A-Fa-f,]+)',raw,re.M)
        return m[1] if m else ''
    order=field('BootOrder').split(',')
    items=[]
    for line in raw.splitlines():
        m=re.match(r'Boot([0-9a-fA-F]{4})([ *])\s*(.*?)\s+HD\(\d+,GPT,([^,]+),[^)]+\)/(.+?\.efi)',line,re.I)
        if not m:continue
        key,enabled,label,uuid,loader=m.groups()
        path=loader.replace(chr(92),'/').lstrip('/')
        if '..' in path.split('/'):continue
        verified=bool(part and uuid.lower()==part.lower() and (esp/path).is_file())
        items.append(dict(id=key,label=label[:70],active=enabled=='*',verified=verified,current=key==field('BootCurrent'),first=key==order[0],once=key==field('BootNext')))
    return sorted(items,key=lambda x:order.index(x['id']) if x['id'] in order else 999)
def status():
    dev=read('findmnt','-no','SOURCE','/boot/efi')
    part=read('lsblk','-no','PARTUUID',dev) if dev else ''
    items=inventory(read('efibootmgr'),part=part)
    clock=read('timedatectl','show','-p','NTPSynchronized','--value')
    network=read('nmcli','-t','-f','TYPE,STATE','device')
    bt=read('bluetoothctl','show')
    return dict(entries=items,clock=time.strftime('%H:%M:%S %Z'),sync={'yes':'Synced','no':'Not synced'}.get(clock,'Unknown'),
        wifi='Connected' if 'wifi:connected' in network else ('Offline' if network else 'Unknown'),
        bluetooth=('On · '+str(len(read('bluetoothctl','devices','Connected').splitlines()))+' connected') if 'Powered: yes' in bt else ('Off' if bt else 'Unknown'),
        retry='Enabled' if read('systemctl','--user','is-enabled','dualboot-reconnect.service')=='enabled' else 'Unavailable',
        updates='Restart requested' if Path('/run/reboot-required').exists() else 'No Ubuntu restart flag',
        time=time.time())
data={}
def poll():
    global data
    while True:
        data=status()
        time.sleep(5)
def dashboard():
    base=(ROOT/'index.html').read_text()
    css=base.split('<style>')[1].split('</style>')[0]
    images=re.findall(r'<img src="(data:image/png;base64,[^"]+)"',base)
    return ("""<!doctype html><meta charset=utf-8><meta name="viewport" content="width=device-width,initial-scale=1"><title>PrismBoot Live</title><style>"""+css+"""
    section button{width:clamp(185px,21vw,274px);font-size:22px}section img{width:38%}
    section span{font-size:13px;color:#e3ecff}section b{font-weight:500}
    #health{display:flex;justify-content:center;flex-wrap:wrap;gap:16px;margin:30px auto;max-width:950px}
    #health div{padding:12px 18px;border-left:1px solid #ffffff45;text-align:left}
    #health small{margin:0 0 6px}a{color:#badeff}p{margin:32px 0 8px}
    [hidden]{display:none!important}#detail{line-height:1.45}
    </style><main><header>PRISMBOOT &nbsp; / &nbsp; LIVE ON THIS COMPUTER</header>
    <div id=banner aria-live=polite><strong id=headline>Checking firmware…</strong><div id=detail></div><div id=track></div></div>
    <section></section><p id=choice>Choose a card to inspect its boot entry.</p>
    <div id=health></div><footer><button id=refresh>Check now</button><a href="/preview">Simulate an update</a></footer>
    <small id=stamp></small><small>Use the PrismBoot Controls desktop button to change startup settings. This window cannot restart your computer.</small></main>
    <script>const logos="""+json.dumps(images)+""";</script><script src="/live.js"></script>""").encode()
class Handler(BaseHTTPRequestHandler):
    def log_message(self,*args):pass
    def do_GET(self):
        if self.headers.get('Host')!=f'127.0.0.1:{PORT}' or self.headers.get('Sec-Fetch-Site')=='cross-site':return self.send_error(403)
        if self.path=='/':body,mime=dashboard(),'text/html'
        elif self.path=='/status':body,mime=json.dumps(data).encode(),'application/json'
        elif self.path=='/preview':body,mime=(ROOT/'index.html').read_bytes(),'text/html'
        elif self.path=='/live.js':body,mime=(ROOT/'live.js').read_bytes(),'text/javascript'
        else:return self.send_error(404)
        self.send_response(200)
        self.send_header('Content-Type',mime+'; charset=utf-8')
        self.send_header('Cache-Control','no-store')
        self.send_header('Content-Security-Policy',"default-src 'self'; img-src data:; script-src 'self' 'unsafe-inline'; style-src 'unsafe-inline'; frame-ancestors 'none'")
        self.end_headers();self.wfile.write(body)
if __name__=='__main__':
    server=ThreadingHTTPServer(('127.0.0.1',PORT),Handler)
    threading.Thread(target=poll,daemon=True).start()
    server.serve_forever()
