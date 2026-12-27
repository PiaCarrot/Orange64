"""Loopback API and transaction tests on disposable copies, with no real bake.

    python -B -m unittest tools.map_editor.test_server
"""
from contextlib import redirect_stdout
from http.client import HTTPConnection
from io import StringIO
import json
from pathlib import Path
import shutil
import sys
import threading
import time
import unittest
from unittest.mock import patch

if __package__:
    from . import bake, run
else:
    import bake
    import run


def payload(doc):
    return {k: doc[k] for k in ("rev", "blocks", "events", "heights")}


class ServerTest(unittest.TestCase):
    def setUp(self):
        folder = bake.scratch("editor-test-")
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name).resolve()/"private copy"
        (self.root/"src").mkdir(parents=True)
        (self.root/"filesystem").mkdir()
        for name in (*run.ROOM_FILES, *run.FIELD_FILES, "indoors.h", "world.h", "island_walk.inc",
                     "story.c", "north_radio.inc"):
            shutil.copyfile(run.ROOT/"src"/name, self.root/"src"/name)
        for path in (run.ROOT/"src").glob("ground_cuts_*.inc"):
            shutil.copyfile(path, self.root/"src"/path.name)
        shutil.copyfile(run.ROOT/"filesystem/shores.bin", self.root/"filesystem/shores.bin")

        server = self.server = run.Server(self.root)
        self.assertEqual(server.server_address[0], "127.0.0.1")
        self.host = f"127.0.0.1:{server.server_port}"
        worker = threading.Thread(target=server.serve_forever, args=(.01,))
        worker.start()
        self.addCleanup(worker.join)
        self.addCleanup(server.server_close)
        self.addCleanup(server.shutdown)
        self.catalog = self.get("/api/catalog")
        self.token = self.catalog["token"]

    def exchange(self, path, method="GET", body=None, headers=None, status=200, mime="application/json"):
        client = HTTPConnection(self.host, timeout=10)
        try:
            client.request(method, path, body=body, headers=headers or {})
            response = client.getresponse()
            data = response.read()
            self.assertEqual(response.status, status, data[:300])
            self.assertEqual(response.getheader("Content-Type").split(";")[0], mime)
            self.assertEqual(response.getheader("Cache-Control"), "no-store")
            if mime != "application/json":
                return data
            obj = json.loads(data)
            if status >= 400:
                self.assertEqual(set(obj), {"error"})
                self.assertTrue(obj["error"])
            return obj
        finally:
            client.close()

    def get(self, path, **kw):
        return self.exchange(path, **kw)

    def post(self, path, value=None, status=200, headers=None):
        defaults = {"X-Editor-Token": self.token, "Content-Type": "application/json; charset=UTF-8",
                    "Origin": "http://"+self.host}
        data = json.dumps(value).encode() if value is not None else None
        return self.exchange("/api/"+path, "POST", data, {**defaults, **(headers or {})}, status)

    def test_catalog_and_allowlisted_files(self):
        self.assertEqual(self.catalog["root"], str(self.root))
        self.assertEqual(len(self.catalog["maps"]), 119)
        self.assertEqual(len({row["id"] for row in self.catalog["maps"]}), 119)
        self.assertEqual(len(self.catalog["tiles"]), 50)
        self.assertGreaterEqual(len(self.token), 32)
        self.assertEqual(self.get("/api/catalog")["token"], self.token)
        field = self.get("/api/map/OVALE")
        self.assertEqual(len(field["heights"]), (2*field["w"]+1)*(2*field["h"]+1))
        self.assertTrue(self.get("/api/map/ROOM_MIKAN_GYM")["indoor"])
        name = self.catalog["tiles"]["KINNOW"]
        tile = self.get("/tiles/"+name+"?v=1", mime="image/png")
        self.assertEqual(tile, (run.HERE/"tiles"/name).read_bytes())
        for url in ("/run.py", "/tiles/index.json", "/tiles/unused.png", "/tiles/../run.py",
                    "/tiles/%2e%2e%2frun.py", "/api/map/UNKNOWN", "/api/map/../world.c", "/api/save/OVALE"):
            self.get(url, status=404)
        # Test the UI allowlist without depending on the current browser files.
        with patch.object(run, "HERE", self.root):
            for name, mime in run.STATIC.items():
                (self.root/name).write_bytes(name.encode())
                self.assertEqual(self.get("/"+name, mime=mime), name.encode())
            self.assertEqual(self.get("/", mime="text/html"), b"index.html")
        self.assertFalse((self.root/"build").exists())

    def test_origin_token_json_and_limits(self):
        self.get("/api/catalog", headers={"Host": "outside.invalid"}, status=403)
        self.get("/api/catalog", headers={"Origin": "http://localhost:1"}, status=403)
        self.get("/api/catalog", headers={"Sec-Fetch-Site": "cross-site"}, status=403)
        self.exchange("/api/save/OVALE", "POST", b"{}", status=403)
        for name, value in (("Origin", "null"), ("Origin", "https://"+self.host),
                            ("Host", "127.0.0.1:1"), ("X-Editor-Token", "old-token")):
            self.post("save/OVALE", {}, 403, {name: value})
        self.post("save/OVALE", {}, 413, {"Content-Length": str(run.MAX_BODY+1)})
        self.post("save/OVALE", {}, 400, {"Content-Length": "-1"})
        self.post("save/OVALE", {}, 415, {"Content-Type": "text/plain"})
        self.post("save/OVALE", [], 400)
        self.post("save/OVALE", {}, 400)
        self.post("save/UNKNOWN", {}, 404)
        self.post("save/../world.c", {}, 404)
        self.exchange("/api/check/OVALE", "POST", b"{", {"X-Editor-Token": self.token,
                      "Content-Type": "application/json"}, 400)
        self.exchange("/api/catalog", "DELETE", status=501)
        self.assertFalse((self.root/"build").exists())

    def test_preview_save_stale_and_new_heights(self):
        doc = self.get("/api/map/OVALE")
        data = payload(doc)
        self.assertEqual(self.post("check/OVALE", data), {"files": [], "warnings": []})
        no_op = self.post("save/OVALE", data)
        self.assertIsNone(no_op["backup"])
        self.assertEqual(no_op["map"], doc)
        self.assertFalse((self.root/"build").exists())
        source = self.root/"src/shore_data.inc"
        before = source.read_bytes()
        data["blocks"][41] = 7 if data["blocks"][41] != 7 else 8
        n = 5*(doc["w"]*2+1)+8
        data["heights"][n] += 0.25
        preview = self.post("check/OVALE", data)
        patch_name = "tools/map_editor/heights/OVALE.json"
        self.assertEqual(preview["files"], ["src/shore_data.inc", patch_name])
        self.assertTrue(preview["warnings"])
        self.assertEqual(source.read_bytes(), before)
        self.assertFalse((self.root/patch_name).exists())
        self.assertFalse((self.root/"build").exists())
        saved = self.post("save/OVALE", data)
        self.assertEqual(saved["files"], preview["files"])
        self.assertEqual(saved["warnings"], preview["warnings"])
        self.assertEqual(saved["map"], self.get("/api/map/OVALE"))
        self.assertEqual(saved["map"]["blocks"], data["blocks"])
        self.assertEqual(saved["map"]["heights"], data["heights"])
        self.assertNotEqual(saved["map"]["rev"], doc["rev"])
        self.assertTrue(saved["backup"].startswith("build/map_editor/backups/OVALE-"))
        backup = self.root/saved["backup"]
        self.assertEqual((backup/"src/shore_data.inc").read_bytes(), before)
        self.assertEqual(json.loads((backup/"created.json").read_bytes()), [patch_name])
        self.post("check/OVALE", data, 409)
        self.post("save/OVALE", data, 409)
        self.post("bake/OVALE", {"rev": data["rev"]}, 409)
        self.assertEqual(saved["map"], self.get("/api/map/OVALE"))

    def test_room_edits_and_block_guards(self):
        data = payload(self.get("/api/map/ROOM_MIKAN_GYM"))
        data["events"] = [{k: e[k] for k in ("id", "x", "y")} for e in data["events"]]
        event = next(e for e in data["events"] if e["id"] == "resident:ROOM_MIKAN_GYM:13")
        event.update(x=2, y=9)
        data["heights"][0] = 1
        self.post("save/ROOM_MIKAN_GYM", data, 400)
        data["heights"][0] = 0
        saved = self.post("save/ROOM_MIKAN_GYM", data)
        self.assertEqual(saved["files"], ["src/island_rooms.inc", "src/residents.inc"])
        self.assertEqual(saved["map"], self.get("/api/map/ROOM_MIKAN_GYM"))
        radio = payload(self.get("/api/map/ROOM_RADIO_B1"))
        radio["blocks"][11] = 7
        self.assertEqual(self.post("save/ROOM_RADIO_B1", radio)["files"], ["src/indoors.c"])
        self.post("bake/ROOM_RADIO_B1", {}, 400)
        data = payload(self.get("/api/map/KINNOW"))
        data["blocks"][0] = 1
        self.post("save/KINNOW", data, 400)

    def test_rollback_on_write_failure_or_bad_reload(self):
        doc = self.get("/api/map/ROUTE50")
        paths = [self.root/"src"/name for name in ("shore_data.inc", "encounter_tables.inc")]
        before = [p.read_bytes() for p in paths]
        data = payload(doc)
        next(e for e in data["events"] if e.get("trainer")).update(x=13, y=6)
        self.assertEqual(len(self.post("check/ROUTE50", data)["files"]), 2)
        original = run._write
        written = []

        def fail_second(path, value):
            if path in paths:
                written.append(path)
                if len(written) == 2:
                    raise OSError("simulated failure")
            original(path, value)

        with patch.object(run, "_write", side_effect=fail_second):
            self.post("save/ROUTE50", data, 500)
        self.assertEqual([p.read_bytes() for p in paths], before)
        self.assertEqual(written, [paths[0], paths[1], paths[0]])
        engine = self.server.editor.backends["ROUTE50"]
        with patch.object(engine, "render", return_value={paths[0]: b"invalid table"}):
            self.post("save/ROUTE50", data, 400)
        self.assertEqual([p.read_bytes() for p in paths], before)
        self.assertFalse((self.root/"build/map_editor/writing").exists())
        self.assertEqual(len(self.post("save/ROUTE50", data)["files"]), 2)

    def _wait_for(self, predicate):
        until = time.monotonic()+10
        while time.monotonic() < until:
            status = self.get("/api/bake")
            if predicate(status):
                return status
            time.sleep(.02)
        self.fail("Timed out waiting for simulated baker")

    def test_explicit_bake_isolated_and_exclusive(self):
        initial = {"running": False, "ok": None, "log": ""}
        self.assertEqual(self.get("/api/bake"), initial)
        data = payload(self.get("/api/map/OVALE"))
        data["blocks"][41] = 7 if data["blocks"][41] != 7 else 8
        script = ("from pathlib import Path\nimport time\nprint('working')\n"
                  "for _ in range(500):\n if Path('continue').exists(): break\n time.sleep(.01)\n"
                  "else: raise RuntimeError('timeout')\n")
        waiting = [sys.executable, "-B", "-u", "-c", script]
        failed = [sys.executable, "-B", "-c", "raise SystemExit(3)"]
        with patch.object(run, "_bake_command", side_effect=[waiting, failed]) as command:
            self.post("bake/OVALE", {"command": "unexpected"}, 400)
            command.assert_not_called()
            self.assertTrue(self.post("bake/OVALE", {"rev": data["rev"]})["running"])
            try:
                status = self._wait_for(lambda s: "working" in s["log"])
                self.assertTrue(status["running"])
                self.assertIsNone(status["ok"])
                self.post("save/OVALE", data, 409)
                self.post("bake/VALENCIA", {}, 409)
                self.assertTrue(self.post("check/OVALE", data)["files"])
                second = run.Editor(self.root)
                with self.assertRaises(run.RequestError) as conflict:
                    second.request("save", "OVALE", data)
                self.assertEqual(conflict.exception.status, 409)
            finally:
                (self.root/"continue").touch()
            self.assertTrue(self._wait_for(lambda s: not s["running"])["ok"])
            command.assert_called_once_with(self.root, "OVALE")
            self.assertTrue(self.post("bake/OVALE")["running"])
            status = self._wait_for(lambda s: not s["running"])
            self.assertFalse(status["ok"])
            self.assertIn("exit 3", status["log"])
        self.assertTrue(self.post("save/OVALE", data)["files"])

    def test_launcher_and_command(self):
        argv = run._bake_command(self.root, "OVALE")
        self.assertEqual(argv[-3:], ["tools/map_editor/bake.py", "OVALE", "--apply"])
        with patch.object(run, "_open_browser") as browser, \
                patch.object(run.Server, "serve_forever") as serve, redirect_stdout(StringIO()) as out:
            run.main(["--no-browser", "--port", "0", "--root", str(self.root)])
        browser.assert_not_called()
        serve.assert_called_once()
        self.assertIn("http://127.0.0.1:", out.getvalue())


if __name__ == "__main__":
    unittest.main()
