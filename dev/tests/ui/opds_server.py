"""A small OPDS catalog for the scripts (opds.txt): python3 -I opds_server.py <port> <book.fb2>
/opds lists a folder, a book, a page that answers 503 and one that answers with HTML;
/parts gives 90 books in three parts (a link "next")."""
import http.server, sys, time
port, book = int(sys.argv[1]), open(sys.argv[2], 'rb').read()
HEAD = '<?xml version="1.0" encoding="utf-8"?><feed xmlns="http://www.w3.org/2005/Atom"><title>%s</title><link rel="search" type="application/atom+xml" href="/search?q={searchTerms}"/>'
def folder(title, href):
    return '<entry><title>%s</title><id>%s</id><link href="%s" type="application/atom+xml;profile=opds-catalog"/></entry>' % (title, href, href)
BOOK = ('<entry><title>Книга каталога</title><id>b1</id><author><name>Автор Проверочный</name></author><content type="text">Описание книги.</content>'
        '<link rel="http://opds-spec.org/acquisition" href="/book.fb2" type="application/fb2+xml"/></entry>')
class Handler(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        path = self.path.split('?')[0]
        code, kind = 200, 'application/atom+xml'
        if path == '/opds':
            body = HEAD % 'Проверка' + folder('Новинки', '/new') + BOOK + folder('Сервер перегружен', '/busy') + folder('Не каталог', '/html') + folder('По частям', '/parts') + '</feed>'
        elif path in ('/new', '/search'):
            time.sleep(2)
            body = HEAD % 'Новинки' + ''.join(BOOK.replace('b1', 'n%d' % i).replace('Книга каталога', 'Новая книга %d' % i) for i in range(40)) + '</feed>'
        elif path == '/parts':
            n = int((self.path + '=1').split('=')[1])
            body = HEAD % 'По частям' + ('<link rel="next" type="application/atom+xml;profile=opds-catalog" href="/parts?page=%d"/>' % (n + 1) if n < 3 else '')
            body += ''.join(BOOK.replace('b1', 'p%d' % i).replace('Книга каталога', 'Книга части %d, номер %d' % (n, i)) for i in range(30 * n - 29, 30 * n + 1)) + '</feed>'
        elif path == '/busy':
            code, kind, body = 503, 'text/html', '<html><body><h1>Error 503 Backend fetch failed</h1></body></html>'
        elif path == '/html':
            kind, body = 'text/html', '<html><body>Welcome</body></html>'
        else:
            time.sleep(3)
            kind, body = 'application/fb2+xml', book
        body = body if isinstance(body, bytes) else body.encode()
        self.send_response(code)
        self.send_header('Content-Type', kind)
        self.send_header('Content-Length', str(len(body)))
        self.end_headers()
        self.wfile.write(body)
    def log_message(self, *args):
        pass
http.server.ThreadingHTTPServer(('127.0.0.1', port), Handler).serve_forever()
