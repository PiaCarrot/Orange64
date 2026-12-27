"""Orange 64 map editor. Run with Python 3.8+ from any directory.

  python -B tools/map_editor/run.py [--root PATH] [--port PORT] [--no-browser]
  python -B -m unittest tools.map_editor.test_server

The editor listens on IPv4 loopback only. Close it with Ctrl+C. Only Save
and Bake can change project files. See BAKING.md for bake dependencies.
"""
from __future__ import annotations

import argparse
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
import os
from pathlib import Path
import re
import secrets
import shutil
import subprocess
import sys
import tempfile
import threading
import webbrowser

if __package__:
    from .bake import _write
    from .rooms import Rooms
    from .terrain import Terrain
else:
    from bake import _write
    from rooms import Rooms
    from terrain import Terrain


HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
MAX_BODY = 2 * 1024 * 1024
STATIC = {"index.html": "text/html", "app.js": "text/javascript", "styles.css": "text/css",
          "view3d.js": "text/javascript", "icons.svg": "image/svg+xml"}
FIELD_FILES = ("world.c", "maps.h", "shore_data.inc", "encounter_tables.inc")
ROOM_FILES = ("indoors.c", "residents.inc", "island_rooms.inc")


class RequestError(Exception):
    def __init__(self, status, message):
        self.status = status
        super().__init__(message)


def _local(path):
    if path.resolve() != path:
        raise ValueError(f"Linked paths are unsupported for {path.name}")
    return path


def _original(path):
    _local(path)
    return path.read_bytes() if path.exists() else None


def _reserve(root):
    # One writer per checkout, including editors started on different ports.
    lock = _local(root/"build/map_editor/writing")
    try:
        lock.mkdir(parents=True)
    except FileExistsError:
        raise RequestError(409, "A save or bake is in progress. If the previous editor crashed, "
                                "check its backups before removing build/map_editor/writing.") from None
    return lock


def _commit(root, key, engine, changes, originals):
    """Back up whole files, publish each atomically, then reparse before success."""
    directory = _local(root/"build/map_editor/backups")
    directory.mkdir(parents=True, exist_ok=True)
    backup = Path(tempfile.mkdtemp(prefix=key+"-", dir=directory))
    label = backup.relative_to(root).as_posix()
    created = []
    for path in changes:
        name = path.relative_to(root)
        if originals[path] is None:
            created.append(name.as_posix())
        else:
            _write(backup/name, originals[path])
    if created:
        _write(backup/"created.json", json.dumps(created, indent=2).encode("utf-8"))

    replaced = []
    try:
        for path, data in changes.items():
            if _original(path) != originals[path]:
                raise RequestError(409, f"{path.name} changed on disk. Reload before saving.")
            _write(path, data)
            replaced.append(path)
        fresh = engine.map(key)
        if any(_original(p) != data for p, data in changes.items()):
            raise RequestError(409, "Files changed during the save. Reload the map.")
    except BaseException:
        failed = []
        for path in reversed(replaced):
            try:
                if _original(path) != changes[path]:
                    failed.append(path.name)  # Preserve an intervening external edit.
                elif originals[path] is None:
                    path.unlink()
                else:
                    _write(path, originals[path])
            except (ValueError, OSError):
                failed.append(path.name)
        if failed:
            raise RequestError(500, f"Could not restore {', '.join(failed)}. See {label}.") from None
        raise
    return fresh, label


def _bake_command(root, key):
    args = ["-B", "-u", "tools/map_editor/bake.py", key, "--apply"]
    if os.name != "nt":
        return [sys.executable, *args]
    location = root.as_posix()
    distro = re.fullmatch(r"//(?:wsl\.localhost|wsl\$)/([^/]+)(/.*)", location, re.I)
    if distro:
        target = ["--distribution", distro[1], "--cd", distro[2]]
    else:
        target = ["--cd", location]
    return ["wsl.exe", *target, "--exec", "/usr/bin/python3", *args]


class Editor:
    def __init__(self, root):
        self.root = Path(root).resolve()
        self.token = secrets.token_urlsafe(32)
        self.mutex = threading.Lock()
        self.job = dict(running=False, ok=None, log="")
        self.maps, self.backends = [], {}
        for engine in (Terrain(self.root), Rooms(self.root)):
            for row in engine.catalog():
                self.maps.append(row)
                self.backends[row["id"]] = engine
        self.tiles = json.loads(_local(HERE/"tiles/index.json").read_bytes())
        if any(not re.fullmatch(r"[\w-]+\.png", name) for name in self.tiles.values()):
            raise ValueError("Invalid tiles/index.json")

    def catalog(self):
        return dict(root=str(self.root), maps=self.maps, tiles=self.tiles, token=self.token)

    def _log(self, text):
        with self.mutex:
            self.job["log"] = (self.job["log"] + text)[-65536:]

    def _bake(self, key, reservation):
        ok = False
        try:
            command = _bake_command(self.root, key)
            with subprocess.Popen(command, cwd=self.root, stdin=subprocess.DEVNULL,
                                  stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                  encoding="utf-8", errors="replace",
                                  creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0)) as process:
                for line in process.stdout:
                    self._log(line)
                ok = process.wait() == 0
                self._log("Bake complete.\n" if ok else f"Bake failed (exit {process.returncode}).\n")
        except (OSError, ValueError) as error:
            self._log(f"Could not run the baker. {error}\n")
        finally:
            with self.mutex:
                self.job.update(running=False, ok=ok)
                reservation.rmdir()

    def _start(self, key, engine, body):
        if not isinstance(engine, Terrain):
            raise RequestError(400, "Room edits need a game build only.")
        if set(body) - {"rev"}:
            raise ValueError("Bake accepts only an optional map revision.")
        if "rev" in body and body["rev"] != engine.map(key)["rev"]:
            raise RequestError(409, "Map changed on disk. Reload before baking.")
        reservation = _reserve(self.root)
        self.job = dict(running=True, ok=None, log=f"Baking the district containing {key}...\n")
        try:
            threading.Thread(target=self._bake, args=(key, reservation), daemon=False).start()
        except BaseException:
            self.job.update(running=False, ok=False)
            reservation.rmdir()
            raise
        return self.job.copy()

    def request(self, action, key=None, body=None):
        with self.mutex:
            if action == "status":
                return self.job.copy()
            engine = self.backends.get(key)
            if engine is None:
                raise RequestError(404, "Unknown map.")
            if action == "map":
                return engine.map(key)
            if self.job["running"] and action in ("bake", "save"):
                raise RequestError(409, "Wait for the current bake to finish.")
            if action == "bake":
                return self._start(key, engine, body)
            if action not in ("check", "save"):
                raise RequestError(404, "Unknown command.")
            arrays = ("blocks", "events", "heights")
            if set(body) != {"rev", *arrays} or any(type(body[k]) is not list for k in arrays):
                raise ValueError("Send a revision and the complete blocks, events and heights arrays.")

            names = ROOM_FILES if isinstance(engine, Rooms) else FIELD_FILES
            allowed = [self.root/"src"/name for name in names]
            if isinstance(engine, Terrain):
                allowed.append(self.root/"tools/map_editor/heights"/(key+".json"))
            originals = {p: _original(p) for p in allowed}
            current = engine.map(key)
            if body["rev"] != current["rev"]:
                raise RequestError(409, "Map changed on disk. Reload before saving.")
            args = [body[k] for k in arrays]
            changes = engine.render(key, body["rev"], *args)
            if not set(changes) <= originals.keys():
                raise ValueError("Unexpected map output path.")
            warnings = engine.warnings(key, *args)
            result = dict(files=sorted(p.relative_to(self.root).as_posix() for p in changes),
                          warnings=warnings)
            if action == "save":
                backup = None
                if changes:
                    reservation = _reserve(self.root)
                    try:
                        if engine.map(key)["rev"] != current["rev"]:
                            raise RequestError(409, "Map changed on disk. Reload before saving.")
                        current, backup = _commit(self.root, key, engine, changes, originals)
                    finally:
                        reservation.rmdir()
                result.update(map=current, backup=backup)
            return result


class Handler(BaseHTTPRequestHandler):
    timeout = 15

    def log_message(self, *args):
        pass

    def _send(self, status, data, mime="application/json"):
        if mime == "application/json":
            data = json.dumps(data, ensure_ascii=False, separators=(",", ":")).encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", mime + ("" if mime == "image/png" else "; charset=utf-8"))
        self.send_header("Content-Length", str(len(data)))
        self.send_header("Cache-Control", "no-store")
        self.send_header("X-Content-Type-Options", "nosniff")
        self.send_header("Cross-Origin-Resource-Policy", "same-origin")
        self.send_header("Referrer-Policy", "no-referrer")
        self.send_header("Content-Security-Policy", "frame-ancestors 'none'; object-src 'none'; base-uri 'none'")
        self.end_headers()
        if self.command != "HEAD":
            self.wfile.write(data)

    def send_error(self, code, message=None, explain=None):
        self._send(code, {"error": message or "Invalid request."})

    def _header(self, key):
        values = self.headers.get_all(key, [])
        if len(values) > 1:
            raise RequestError(400, f"Duplicate {key} header.")
        return values[0] if values else None

    def _guard(self):
        host, port = self._header("Host"), self.server.server_port
        if host not in (f"127.0.0.1:{port}", f"localhost:{port}"):
            raise RequestError(403, "Use this editor's loopback address.")
        if (self._header("Origin") not in (None, "http://"+host) or
                self._header("Sec-Fetch-Site") not in (None, "same-origin", "none")):
            raise RequestError(403, "Cross-origin request refused.")
        if self.command == "POST":
            token = self._header("X-Editor-Token") or ""
            if not token.isascii() or not secrets.compare_digest(token, self.server.editor.token):
                raise RequestError(403, "Invalid editor token. Reload this page.")

    def _body(self):
        if self._header("Transfer-Encoding") or self._header("Content-Encoding"):
            raise RequestError(400, "Send an uncompressed JSON body.")
        value = self._header("Content-Length")
        if value is None:
            raise RequestError(411, "Missing Content-Length.")
        if not re.fullmatch("[0-9]{1,12}", value):
            raise RequestError(400, "Invalid Content-Length.")
        size = int(value)
        if not size:
            return {}
        if size > MAX_BODY:
            raise RequestError(413, "Map request exceeds 2 MiB.")
        if (self._header("Content-Type") or "").partition(";")[0].strip().lower() != "application/json":
            raise RequestError(415, "Expected application/json.")
        data = self.rfile.read(size)
        if len(data) != size:
            raise RequestError(400, "Incomplete request body.")
        try:
            obj = json.loads(data.decode("utf-8"))
        except (ValueError, RecursionError):
            raise RequestError(400, "Invalid JSON.") from None
        if not isinstance(obj, dict):
            raise RequestError(400, "Expected a JSON object.")
        return obj

    def _route(self):
        self._guard()
        editor = self.server.editor
        path = self.path.partition("?")[0]
        if self.command == "POST":
            match = re.fullmatch(r"/api/(check|save|bake)/([A-Z0-9_]+)", path)
            if match:
                return editor.request(match[1], match[2], self._body()), "application/json"
        else:
            if path == "/api/catalog":
                return editor.catalog(), "application/json"
            if path == "/api/bake":
                return editor.request("status"), "application/json"
            match = re.fullmatch(r"/api/map/([A-Z0-9_]+)", path)
            if match:
                return editor.request("map", match[1]), "application/json"
            filename = "index.html" if path == "/" else path[1:] if path.startswith("/") else ""
            mime = STATIC.get(filename)
            if filename.startswith("tiles/") and filename[6:] in editor.tiles.values():
                mime = "image/png"
            if mime and _local(HERE/filename).is_file():
                return (HERE/filename).read_bytes(), mime
        raise RequestError(404, "Not found.")

    def do_GET(self):
        try:
            result, mime = self._route()
            self._send(200, result, mime)
        except RequestError as error:
            self.send_error(error.status, str(error))
        except ValueError as error:
            self.send_error(400, str(error))
        except TimeoutError:
            self.send_error(408, "Request timed out.")
        except ConnectionError:
            pass
        except Exception as error:
            self.send_error(500, f"Editor error. {error}")

    do_POST = do_GET
    do_HEAD = do_GET


class Server(ThreadingHTTPServer):
    daemon_threads = False  # Finish an in-flight save before shutting down.

    def __init__(self, root=ROOT, port=0):
        self.editor = Editor(root)
        super().__init__(("127.0.0.1", port), Handler)


def _open_browser(url):
    if os.environ.get("WSL_DISTRO_NAME") and shutil.which("explorer.exe"):
        subprocess.Popen(["explorer.exe", url])
    else:
        webbrowser.open(url)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--root", type=Path, default=ROOT, help="Orange 64 project root")
    parser.add_argument("--port", type=int, default=0, help="Loopback port, default 0 chooses a free port")
    parser.add_argument("--no-browser", action="store_true", help="Only print the editor URL")
    args = parser.parse_args(argv)
    if not 0 <= args.port <= 65535:
        parser.error("Choose a port between 0 and 65535.")
    try:
        server = Server(args.root, args.port)
    except (OSError, ValueError) as error:
        parser.exit(1, f"Could not start the map editor. {error}\n")
    with server:
        url = f"http://127.0.0.1:{server.server_port}/"
        print(f"Orange 64 Map Editor    {url}\nPress Ctrl+C to close.", flush=True)
        if not args.no_browser:
            try:
                _open_browser(url)
            except (OSError, webbrowser.Error):
                print("Open the address above in your browser.")
        try:
            server.serve_forever()
        except KeyboardInterrupt:
            print("\nClosing the map editor.")


if __name__ == "__main__":
    main()
