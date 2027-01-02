"""A small server of KOReader's position sync for the script sync.txt: python3 -I kosync_server.py <port>
The users "tester" and "tester-n" with any password ("slow" and "dead": a place sent is answered after three seconds, or never in time); it keeps the last place of every document of a user, percentage 0.5 for a new one."""
import http.server, json, sys, time
places = {}
class Handler(http.server.BaseHTTPRequestHandler):
    def answer(self, code, value):
        body = json.dumps(value).encode()
        self.send_response(code)
        self.send_header('Content-Type', 'application/json')
        self.send_header('Content-Length', str(len(body)))
        self.end_headers()
        self.wfile.write(body)
        print(self.command, self.path, code, body.decode()[:200], flush=True)
    def known(self):
        return self.headers.get('x-auth-user') in ('tester', 'tester-n', 'slow', 'dead') and self.headers.get('x-auth-key')
    def do_GET(self):
        time.sleep(1.5)
        if not self.known():
            return self.answer(401, {'code': 2001, 'message': 'Unauthorized'})
        if self.path == '/users/auth':
            return self.answer(200, {'authorized': 'OK'})
        name = self.path.rsplit('/', 1)[1]
        self.answer(200, places.get((self.headers.get('x-auth-user'), name), {'document': name, 'percentage': 0.5, 'progress': '/body/DocFragment[9]/body/p[1]',
                                           'device': 'other reader', 'device_id': 'X', 'timestamp': int(time.time())}))
    def do_PUT(self):
        body = json.loads(self.rfile.read(int(self.headers['Content-Length'])))
        if not self.known():
            return self.answer(401, {'code': 2001, 'message': 'Unauthorized'})
        time.sleep({'slow': 3, 'dead': 20}.get(self.headers.get('x-auth-user'), 0))
        body['timestamp'] = int(time.time())
        places[self.headers.get('x-auth-user'), body['document']] = body
        self.answer(200, {'document': body['document'], 'timestamp': body['timestamp']})
    def log_message(self, *args):
        pass
http.server.ThreadingHTTPServer(('127.0.0.1', int(sys.argv[1])), Handler).serve_forever()
