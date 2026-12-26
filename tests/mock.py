# Servidor de mentira que imita fal.ai e ElevenLabs: devolve loops fora do andamento e com silêncio antes
import http.server, json, sys, os
port, wav, mp3 = int(sys.argv[1]), sys.argv[2], sys.argv[3]
log = open(sys.argv[4], 'w')
class H(http.server.BaseHTTPRequestHandler):
    def log_message(self, *a): pass
    def send(self, code, body, ctype='application/json'):
        self.send_response(code); self.send_header('Content-Type', ctype); self.send_header('Content-Length', str(len(body))); self.end_headers(); self.wfile.write(body)
    def do_POST(self):
        raw = self.rfile.read(int(self.headers.get('Content-Length', 0)))
        b = json.loads(raw)
        log.write(json.dumps({'path': self.path, 'auth': self.headers.get('Authorization') or self.headers.get('xi-api-key'), 'body': b}, ensure_ascii=False) + '\n'); log.flush()
        auth = (self.headers.get('Authorization') or '') + (self.headers.get('xi-api-key') or '')
        if 'ruim' in auth: return self.send(401, b'{"detail":"bad key"}')
        if 'pobre' in auth: return self.send(403, b'{"detail":"User is locked. Reason: Exhausted balance."}')
        if 'sound-generation' in self.path: return self.send(200, open(mp3, 'rb').read(), 'audio/mpeg')
        self.send(200, json.dumps({'audio': {'url': f'http://127.0.0.1:{port}/a.wav'}, 'seed': 1}).encode())
    def do_GET(self): self.send(200, open(wav, 'rb').read(), 'audio/wav')
http.server.ThreadingHTTPServer(('127.0.0.1', port), H).serve_forever()
