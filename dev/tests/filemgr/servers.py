"""Small FTP and WebDAV servers for net_test: files of a folder, no login. python3 servers.py <folder> <ftp port> <dav port>"""
import http.server, os, shutil, socket, socketserver, sys, threading, time, urllib.parse
from email.utils import formatdate
ROOT = os.path.abspath(sys.argv[1])
HOME = '/home'  # of FTP; WebDAV has it as its top

def disk(path):
    # "/home/a" of FTP is the file "a" of the folder; anything beside it is nowhere
    path = '/' + path.lstrip('/')
    if path != HOME and not path.startswith(HOME + '/'): path = '/nowhere/' + path
    p = os.path.normpath(os.path.join(ROOT, path[len(HOME):].lstrip('/')))
    assert p == ROOT or p.startswith(ROOT + os.sep)
    return p

class Ftp(socketserver.StreamRequestHandler):
    def say(self, text): self.wfile.write((text + '\r\n').encode())
    def handle(self):
        # the login opens a folder of its own, not the top of the server
        cwd, data, source = HOME, None, None
        self.say('220 ready')
        for raw in self.rfile:
            line = raw.decode('utf-8').rstrip('\r\n')
            cmd, _, arg = line.partition(' ')
            cmd = cmd.upper()
            path = os.path.normpath(os.path.join(cwd, arg)) if arg else cwd
            try:
                if cmd == 'USER': self.say('230 in')
                elif cmd == 'PWD': self.say('257 "%s"' % cwd)
                elif cmd == 'TYPE': self.say('200 ok')
                elif cmd == 'CWD':
                    if os.path.isdir(disk(path)): cwd = path; self.say('250 ok')
                    else: self.say('550 no folder')
                elif cmd == 'EPSV':
                    data = socket.create_server(('127.0.0.1', 0))
                    self.say('229 ok (|||%d|)' % data.getsockname()[1])
                elif cmd == 'SIZE':
                    if os.path.isfile(disk(path)): self.say('213 %d' % os.path.getsize(disk(path)))
                    else: self.say('550 no file')
                elif cmd in ('MLSD', 'LIST', 'RETR', 'STOR'):
                    if cmd == 'RETR' and not os.path.isfile(disk(path)): self.say('550 no file'); data.close(); continue
                    if cmd == 'STOR' and not os.path.isdir(os.path.dirname(disk(path))): self.say('553 no folder'); data.close(); continue
                    self.say('150 go')
                    c, _ = data.accept(); data.close()
                    if cmd == 'MLSD':
                        for n in os.listdir(disk(path)):
                            s = os.stat(os.path.join(disk(path), n)); d = os.path.isdir(os.path.join(disk(path), n))
                            c.sendall(('type=%s;size=%d;modify=%s; %s\r\n' % ('dir' if d else 'file', s.st_size,
                                       time.strftime('%Y%m%d%H%M%S', time.gmtime(s.st_mtime)), n)).encode())
                    elif cmd == 'RETR':
                        with open(disk(path), 'rb') as f: shutil.copyfileobj(f, c.makefile('wb'))
                    elif cmd == 'STOR':
                        with open(disk(path), 'wb') as f:
                            while True:
                                b = c.recv(65536)
                                if not b: break
                                f.write(b)
                    c.close(); self.say('226 done')
                elif cmd == 'DELE': os.remove(disk(path)); self.say('250 ok')
                elif cmd == 'RMD': os.rmdir(disk(path)); self.say('250 ok')
                elif cmd == 'MKD': os.mkdir(disk(path)); self.say('257 made')
                elif cmd == 'RNFR':
                    source = disk(path)
                    self.say('350 to?' if os.path.exists(source) else '550 no file')
                elif cmd == 'RNTO':
                    if os.path.exists(disk(path)): self.say('553 taken')
                    else: os.rename(source, disk(path)); self.say('250 ok')
                elif cmd == 'QUIT': self.say('221 bye'); return
                else: self.say('502 no')
            except OSError as e: self.say('550 %s' % e.strerror)

class Dav(http.server.BaseHTTPRequestHandler):
    protocol_version = 'HTTP/1.1'
    def log_message(self, *a): pass
    def answer(self, code, body=b'', kind='text/plain'):
        self.send_response(code); self.send_header('Content-Length', str(len(body))); self.send_header('Content-Type', kind)
        self.end_headers(); self.wfile.write(body)
    def here(self): return disk(HOME + urllib.parse.unquote(self.path))
    def body(self): return self.rfile.read(int(self.headers.get('Content-Length', 0)))
    def do_PROPFIND(self):
        self.body(); p = self.here()
        if not os.path.exists(p): return self.answer(404)
        out = '<?xml version="1.0" encoding="utf-8"?><D:multistatus xmlns:D="DAV:">'
        for f in [p] + ([os.path.join(p, n) for n in os.listdir(p)] if os.path.isdir(p) else []):
            d = os.path.isdir(f); href = urllib.parse.quote('/' + os.path.relpath(f, ROOT).replace('./', '')) if f != ROOT else '/'
            out += '<D:response><D:href>%s</D:href><D:propstat><D:prop><D:resourcetype>%s</D:resourcetype><D:getcontentlength>%d</D:getcontentlength><D:getlastmodified>%s</D:getlastmodified></D:prop></D:propstat></D:response>' % (
                href, '<D:collection/>' if d else '', os.path.getsize(f), formatdate(os.path.getmtime(f), usegmt=True))
        self.answer(207, (out + '</D:multistatus>').encode(), 'application/xml')
    def do_GET(self):
        if not os.path.isfile(self.here()): return self.answer(404)
        with open(self.here(), 'rb') as f: self.answer(200, f.read())
    def do_PUT(self):
        n, p = int(self.headers.get('Content-Length', 0)), self.here()
        if self.headers.get('Expect'): self.send_response_only(100); self.end_headers()
        with open(p, 'wb') as f:
            while n > 0:
                b = self.rfile.read(min(65536, n))
                if not b: break
                f.write(b); n -= len(b)
        self.answer(201)
    def do_DELETE(self):
        p = self.here()
        if not os.path.exists(p): return self.answer(404)
        shutil.rmtree(p) if os.path.isdir(p) else os.remove(p)
        self.answer(204)
    def do_MKCOL(self):
        if os.path.exists(self.here()): return self.answer(405)
        os.mkdir(self.here()); self.answer(201)
    def do_MOVE(self):
        to = disk(HOME + urllib.parse.unquote(urllib.parse.urlparse(self.headers['Destination']).path))
        if os.path.exists(to): return self.answer(412)
        os.rename(self.here(), to); self.answer(201)

class Server(socketserver.ThreadingTCPServer): allow_reuse_address, daemon_threads = True, True
threading.Thread(target=Server(('127.0.0.1', int(sys.argv[2])), Ftp).serve_forever, daemon=True).start()
Server(('127.0.0.1', int(sys.argv[3])), Dav).serve_forever()
