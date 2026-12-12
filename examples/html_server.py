#!/usr/bin/env python3
# Serves the .html pages under a folder, and the .cpp programs compiled to pages
# with Scinc -js on each request (or the compiler's messages if that fails),
# and the .img disk images (for the PC emulators' pages: download one, then
# pick it in the page). Nothing else. Directory listings show only those and
# the folders that have them somewhere inside.
#   python3 html_server.py [folder [port [address [https_port]]]]
#   (folder: default the one this script is in)
#   (address 0.0.0.0: any connection). With https_port the pages are served
#   over https there too, with a self-signed certificate made next to this
#   script (the browser asks once to accept it): browsers give pages the
#   camera and the microphone only over https, or from localhost.
# prog.cpp?asm shows the program's bytecode with its source lines (Scinc -js
# -list-asm); the program pages and the folder listings link to it.
# The compiling happens in a temporary copy of the folder made of symlinks, so
# nothing is written into the folder itself.
# /fetch?url=<address> downloads a file for a page (pages can download only
# from sites that allow cross-origin requests; claude/drop's DropProxyUrl
# uses this). Only public http(s) addresses, at most 32 MB.
import html, http.server, ipaddress, os, shutil, socket, ssl, subprocess, sys, tempfile, threading
import urllib.error, urllib.parse, urllib.request

root = os.path.realpath(sys.argv[1] if len(sys.argv) > 1 else os.path.dirname(os.path.abspath(__file__)))
port = int(sys.argv[2]) if len(sys.argv) > 2 else 8000
addr = sys.argv[3] if len(sys.argv) > 3 else '127.0.0.1'
tls_port = int(sys.argv[4]) if len(sys.argv) > 4 else 0
scinc = shutil.which('Scinc')

def shown(name):
    return name.endswith('.html') or name.endswith('.cpp') or name.endswith('.img')

def compile_page(real, asm=False):
    """Scinc -js on the program; (page bytes, None) or (None, messages).
    With asm, Scinc -js -list-asm, and the listing's text instead of the page."""
    rel = os.path.relpath(real, root)
    with tempfile.TemporaryDirectory(prefix='scinc_page_') as tmp:
        mir = os.path.join(tmp, 'm')
        subprocess.run(['cp', '-rs', root, mir], check=True)
        d = os.path.join(mir, os.path.dirname(rel))
        name = os.path.basename(rel)
        # these are written by Scinc; as symlinks they would lead into the folder
        for out in (name + '.html', name + '.js', name + '.asm', 'code.js'):
            if os.path.lexists(os.path.join(d, out)):
                os.remove(os.path.join(d, out))
        try:
            r = subprocess.run([scinc, '-js'] + (['-list-asm'] if asm else []) + [name],
                               cwd=d, capture_output=True, timeout=120)
            msg = (r.stdout + r.stderr).decode('utf-8', 'replace')
        except subprocess.TimeoutExpired:
            return None, 'Scinc -js took longer than 120 seconds'
        page = os.path.join(d, name + ('.asm' if asm else '.html'))
        if asm and 'Compilation terminated' in msg:
            return None, msg
        if os.path.isfile(page) and not os.path.islink(page):
            with open(page, 'rb') as f:
                return f.read(), None
        return None, msg or 'Scinc -js wrote no page'

ASM_BUTTON = ('<a href="?asm" target="_blank" title="Bytecode with source lines" style="'
              'position:fixed;right:6px;bottom:6px;z-index:2147483647;padding:2px 8px;'
              'font:12px monospace;color:#fff;background:rgba(40,40,40,.6);border-radius:4px;'
              'text-decoration:none">asm</a>')

def with_asm_button(page):
    """The program page with a small link to its listing, in a corner."""
    i = page.rfind(b'</body>')
    b = ASM_BUTTON.encode('utf-8')
    return page[:i] + b + page[i:] if i >= 0 else page + b

def asm_page(title, text):
    """The -list-asm listing as a page: source lines, function names and
    instructions in their own colours."""
    rows = []
    for line in text.split('\n'):
        e = html.escape(line)
        if line.startswith(';   '):
            rows.append('<div class="src">%s</div>' % e)
        elif line.startswith('; '):
            rows.append('<div class="fn">%s</div>' % e)
        elif line[:4].isdigit() and line[4:5] == ' ':
            op, _, rest = line[5:].partition(' ')
            code, sc, comment = rest.partition(' ; ')
            rows.append('<div><span class="ad">%s</span> <span class="op">%s</span> %s%s</div>' % (
                line[:4], html.escape(op), html.escape(code),
                '<span class="cm"> ; %s</span>' % html.escape(comment) if sc else ''))
        else:
            rows.append('<div class="dt">%s</div>' % e)
    return ('<!doctype html><meta charset="utf-8"><title>%s: asm</title>'
            '<style>body{margin:0;background:#1e1e1e;color:#d4d4d4;font:13px/1.35 monospace}'
            'header{position:sticky;top:0;background:#333;padding:6px 10px}'
            'header a{color:#9cdcfe}#l{white-space:pre;padding:8px 10px}#l div{min-height:1.35em}'
            '.nosrc .src{display:none}'
            '.src{color:#6a9955;font-weight:bold}.fn{color:#dcdcaa;font-weight:bold;margin-top:10px}.ad{color:#777}.op{color:#569cd6}'
            '.cm{color:#888}.dt{color:#ce9178}'
            'label{margin-left:16px}</style>'
            '<header>%s: bytecode with source lines &nbsp; <a href="?">run the program</a>'
            '<label><input type="checkbox" id="hs"> hide source lines</label></header>'
            '<div id="l">%s</div><script>document.getElementById("hs").onchange=function(){'
            'document.body.classList.toggle("nosrc",this.checked)}'
            '</script>' % (title, title, ''.join(rows))).encode('utf-8')

def has_pages(d):
    try:
        for e in os.scandir(d):
            if e.name.startswith('.'):
                continue
            if e.is_file() and shown(e.name):
                return True
            if e.is_dir(follow_symlinks=False) and has_pages(e.path):
                return True
    except OSError:
        pass
    return False

FETCH_LIMIT = 32 * 1024 * 1024

def public_host(url):
    """True if url is http(s) and its host has only public addresses."""
    p = urllib.parse.urlsplit(url)
    if p.scheme not in ('http', 'https') or not p.hostname:
        return False
    try:
        infos = socket.getaddrinfo(p.hostname, p.port or (443 if p.scheme == 'https' else 80))
    except (OSError, ValueError):
        return False
    return bool(infos) and all(ipaddress.ip_address(i[4][0].split('%')[0]).is_global for i in infos)

class PublicRedirects(urllib.request.HTTPRedirectHandler):
    """Follows a redirect only to a public address too."""
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        if not public_host(newurl):
            raise urllib.error.HTTPError(newurl, 403, 'redirect to a non-public address', headers, fp)
        return super().redirect_request(req, fp, code, msg, headers, newurl)

fetcher = urllib.request.build_opener(PublicRedirects)

class Handler(http.server.SimpleHTTPRequestHandler):
    def __init__(self, *a, **k):
        super().__init__(*a, directory=root, **k)

    def allowed(self, path):
        real = os.path.realpath(path)
        if real != root and not real.startswith(root + os.sep):
            return False
        rel = os.path.relpath(real, root)
        if any(p.startswith('.') for p in rel.split(os.sep) if p != '.'):
            return False
        if os.path.isdir(real):
            return real == root or has_pages(real)
        return shown(real)

    def send_head(self):
        u = urllib.parse.urlsplit(self.path)
        if u.path == '/fetch':
            return self.send_fetch(urllib.parse.parse_qs(u.query).get('url', [''])[0])
        path = self.translate_path(self.path)
        if not self.allowed(path):
            self.send_error(404, 'Only .html pages, .cpp programs and .img disk images are served here')
            return None
        real = os.path.realpath(path)
        if real.endswith('.cpp') and os.path.isfile(real):
            return self.send_program(real, u.query == 'asm')
        return super().send_head()

    def send_fetch(self, url):
        import io
        if not public_host(url):
            self.send_error(403, 'Only public http and https addresses are fetched')
            return None
        try:
            req = urllib.request.Request(url, headers={'User-Agent': 'Scinc html_server'})
            with fetcher.open(req, timeout=30) as r:
                body = r.read(FETCH_LIMIT + 1)
        except urllib.error.HTTPError as e:
            self.send_error(e.code, str(e.reason))
            return None
        except Exception as e:
            self.send_error(502, 'Cannot fetch: %s' % e)
            return None
        if len(body) > FETCH_LIMIT:
            self.send_error(413, 'Larger than 32 MB')
            return None
        self.send_response(200)
        self.send_header('Content-Type', 'application/octet-stream')
        self.send_header('Content-Length', str(len(body)))
        self.send_header('Cache-Control', 'no-store')
        self.end_headers()
        return io.BytesIO(body)

    def send_program(self, real, asm=False):
        import io
        page, msg = compile_page(real, asm)
        if page is not None:
            if asm:
                page = asm_page(html.escape(os.path.relpath(real, root)), page.decode('utf-8', 'replace'))
            else:
                page = with_asm_button(page)
        if page is None:
            title = html.escape(os.path.relpath(real, root))
            page = ('<!doctype html><meta charset="utf-8"><title>%s: errors</title>'
                    '<h1>%s does not compile</h1><pre>%s</pre>'
                    % (title, title, html.escape(msg))).encode('utf-8')
            self.send_response(500)
        else:
            self.send_response(200)
        self.send_header('Content-Type', 'text/html; charset=utf-8')
        self.send_header('Content-Length', str(len(page)))
        self.send_header('Cache-Control', 'no-store')
        self.end_headers()
        return io.BytesIO(page)

    def list_directory(self, path):
        names = []
        for e in sorted(os.scandir(path), key=lambda e: e.name.lower()):
            if e.name.startswith('.'):
                continue
            if e.is_dir(follow_symlinks=False) and has_pages(e.path):
                names.append(e.name + '/')
            elif e.is_file() and shown(e.name):
                names.append(e.name)
        title = html.escape(urllib.parse.unquote(self.path))
        rows = ''.join('<li><a href="%s">%s</a>%s</li>' % (
                           urllib.parse.quote(n), html.escape(n),
                           ' <a href="%s?asm" style="font-size:smaller">asm</a>' % urllib.parse.quote(n)
                           if n.endswith('.cpp') else '')
                       for n in names)
        up = '' if os.path.realpath(path) == root else '<li><a href="../">../</a></li>'
        body = ('<!doctype html><meta charset="utf-8"><title>%s</title>'
                '<h1>%s</h1><ul>%s%s</ul>' % (title, title, up, rows)).encode('utf-8')
        self.send_response(200)
        self.send_header('Content-Type', 'text/html; charset=utf-8')
        self.send_header('Content-Length', str(len(body)))
        self.end_headers()
        import io
        return io.BytesIO(body)

def certificate():
    here = os.path.dirname(os.path.abspath(__file__))
    crt, key = os.path.join(here, 'html_server.crt'), os.path.join(here, 'html_server.key')
    if not (os.path.exists(crt) and os.path.exists(key)):
        ips = subprocess.run(['hostname', '-I'], capture_output=True, text=True).stdout.split()
        san = ','.join(['DNS:localhost', 'IP:127.0.0.1'] + ['IP:' + i for i in ips if ':' not in i])
        subprocess.run(['openssl', 'req', '-x509', '-newkey', 'rsa:2048', '-nodes', '-days', '3650',
                        '-keyout', key, '-out', crt, '-subj', '/CN=Scinc examples',
                        '-addext', 'subjectAltName=' + san], check=True, capture_output=True)
    return crt, key

if tls_port:
    crt, key = certificate()
    tls = http.server.ThreadingHTTPServer((addr, tls_port), Handler)
    c = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    c.load_cert_chain(crt, key)
    tls.socket = c.wrap_socket(tls.socket, server_side=True)
    threading.Thread(target=tls.serve_forever, daemon=True).start()
    print('and at https://%s:%d/' % (addr, tls_port), flush=True)
print('Serving the .html pages, .cpp programs and .img disks of %s at http://%s:%d/' % (root, addr, port), flush=True)
http.server.ThreadingHTTPServer((addr, port), Handler).serve_forever()
