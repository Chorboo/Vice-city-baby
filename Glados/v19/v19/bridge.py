#!/usr/bin/env python3
"""Local-only HTTP bridge: editor JSON -> v17 Vulkan renderer."""
from http.server import ThreadingHTTPServer, SimpleHTTPRequestHandler
from pathlib import Path
import json, os, subprocess, threading
ROOT = Path(__file__).resolve().parent
EDITOR = ROOT.parent / "v18" / "editor"
PROJECT = Path(os.environ.get("GLADOS_PROJECT", ROOT / "build" / "escena.proyecto.json"))
RENDERER = Path(os.environ.get("GLADOS_RENDERER", ROOT / "build" / "glados-rtx"))
children = []
lock = threading.Lock()

class Handler(SimpleHTTPRequestHandler):
    def __init__(self, *args, **kwargs):
        super().__init__(*args, directory=str(EDITOR), **kwargs)
    def log_message(self, fmt, *args):
        print("[Glados bridge]", fmt % args)
    def reply(self, status, data):
        raw = json.dumps(data).encode()
        self.send_response(status); self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(raw))); self.send_header("Access-Control-Allow-Origin", "http://127.0.0.1:8765")
        self.end_headers(); self.wfile.write(raw)
    def do_GET(self):
        if self.path == "/api/status":
            self.reply(200, {"renderer": str(RENDERER), "built": RENDERER.exists(), "project": str(PROJECT)})
        else:
            if self.path == "/": self.path = "/index.html"
            super().do_GET()
    def do_POST(self):
        if self.path not in ("/api/save", "/api/run"):
            return self.reply(404, {"error":"Endpoint desconocido"})
        try:
            length = int(self.headers.get("Content-Length", "0"))
            if length > 8_000_000: return self.reply(413, {"error":"Proyecto demasiado grande"})
            data = json.loads(self.rfile.read(length))
            if not isinstance(data, dict) or not isinstance(data.get("objetos"), list):
                return self.reply(400, {"error":"Formato de escena no válido"})
            PROJECT.parent.mkdir(parents=True, exist_ok=True)
            PROJECT.write_text(json.dumps(data, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
            if self.path == "/api/save":
                return self.reply(200, {"ok":True, "saved":str(PROJECT)})
            if not RENDERER.is_file():
                return self.reply(400, {"error":"No existe el renderer. Ejecuta iniciar.sh para compilarlo."})
            with lock:
                children[:] = [p for p in children if p.poll() is None]
                proc = subprocess.Popen([str(RENDERER), str(PROJECT)], cwd=str(RENDERER.parent), start_new_session=True)
                children.append(proc)
            self.reply(200, {"ok":True, "pid":proc.pid, "message":"Renderer Vulkan iniciado en una ventana nativa."})
        except json.JSONDecodeError:
            self.reply(400, {"error":"JSON incorrecto"})
        except Exception as exc:
            self.reply(500, {"error":str(exc)})

if __name__ == "__main__":
    print("Glados v19: http://127.0.0.1:8765/editor/")
    ThreadingHTTPServer(("127.0.0.1", 8765), Handler).serve_forever()
