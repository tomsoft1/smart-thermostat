"""Local screen simulator; all regulation runs in the project's C++ controller."""
from http.server import ThreadingHTTPServer, SimpleHTTPRequestHandler
from pathlib import Path
import subprocess, threading, json, os
ROOT = Path(__file__).resolve().parents[1]
os.chdir(ROOT)
subprocess.run(['make', 'build/screen-bridge'], check=True)
engine = subprocess.Popen([str(ROOT/'build/screen-bridge')], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
lock = threading.Lock()
class Handler(SimpleHTTPRequestHandler):
    def __init__(self, *args, **kwargs):
        super().__init__(*args, directory=str(ROOT/'simulator'), **kwargs)
    def do_POST(self):
        if self.path != '/state':
            self.send_error(404); return
        try:
            size = int(self.headers.get('Content-Length', '0'))
            if size > 1024: raise ValueError()
            data = json.loads(self.rfile.read(size))
            command = data.get('command', 'status'); value = data.get('value', 0)
            if command not in ('status','rotate','temperature','advance','sensor'): raise ValueError()
            value = float(value)
            if not (-100 <= value <= 86400): raise ValueError()
            if command != 'temperature': value = int(value)
            with lock:
                engine.stdin.write(f'{command} {value}\n'); engine.stdin.flush()
                body = engine.stdout.readline().encode()
            self.send_response(200); self.send_header('Content-Type','application/json'); self.end_headers(); self.wfile.write(body)
        except (ValueError, TypeError, json.JSONDecodeError): self.send_error(400)
if __name__ == '__main__':
    print('Écran simulé : http://127.0.0.1:8873', flush=True)
    try: ThreadingHTTPServer(('127.0.0.1',8873),Handler).serve_forever()
    finally: engine.terminate()
