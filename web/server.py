import json
import os
import subprocess
import tempfile
from http.server import BaseHTTPRequestHandler, HTTPServer

Here = os.path.dirname(os.path.abspath(__file__))

BFM = os.environ.get("BFM_PATH", os.path.join(Here, "..", "bfm.exe"))

files = {
    "/": ("index.html", "text/html; charset=utf-8"),
    "/index.html": ("index.html", "text/html; charset=utf-8"),
    "/style.css": ("style.css", "text/css; charset=utf-8"),
    "/app.js": ("app.js", "text/javascript; charset=utf-8"),
}

host = "127.0.0.1"

port = 8000

Commands = {"table" , "minimize", "bdd", "count", "dot"}

def run_bfm(arg):
    try:
        result = subprocess.run(
            [BFM] + arg,
            capture_output = True,
            text = True,
            encoding="utf-8",
            errors= "replace",
            timeout=10,
        )
    except FileNotFoundError:
            return False, ("Can't find bfm at: "+ os.path.abspath(BFM))

    text = result.stdout
    return result.returncode==0, text.strip()

def run_command(command, expression):
     if command == "dot":
          fd, path = tempfile.mkstemp(suffix=".dot") # creates empty file
          os.close(fd)
          ok, text = run_bfm(["bdd", expression, "-dot", path])
          with open(path, "r", encoding="utf-8", errors="replace")as f:
               dot = f.read().strip()
          return ok, dot
     return run_bfm([command,expression])


class Handler(BaseHTTPRequestHandler):
     def send_body(self, status, content_type, body):
          data = body if isinstance(body, bytes) else body.encode("utf_8")
          self.send_response(status)
          self.send_header("Content-Type", content_type)
          self.send_header("Content-Length", str(len(data)))
          self.end_headers()
          self.wfile.write(data)
     
     def send_json(self, status, ok, output):
          body = json.dumps({"ok": ok, "output": output})
          self.send_body(status, "application/json; charset=utf-8", body)

     def do_GET(self):
          entry = files.get(self.path.split("?")[0])
          if not entry:
               self.send_body(404, "text/plain; charset=utf-8", "Not found")
               return
          filename, content_type = entry

          with open(os.path.join(Here, filename), "rb") as f:
                self.send_body(200, content_type, f.read())

     def do_POST(self):
          if self.path != "/api/run":
               self.send_json(404, False, "Not found")
               return 

          length = int(self.headers.get("Content-Length", "0"))
          load = json.loads(self.rfile.read(length).decode("utf-8"))
          command = load["command"]
          expression = load["expression"]

          if command not in Commands:
               self.send_json(400, False, "Unknown command.")
               return 
          if not isinstance(expression, str) or not expression.strip():
               self.send_json(400, False, "Type a Boolean Function first.")
               return 
          expression = expression.strip()

          ok, output = run_command(command, expression)
          self.send_json(200, ok, output)



if __name__ == "__main__":
     server = HTTPServer((host, port), Handler)
     print("bfm path:", os.path.abspath(BFM))
     try:
          server.serve_forever()
     except KeyboardInterrupt:
          print("\nStopped.")

