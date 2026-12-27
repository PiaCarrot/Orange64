"""Check scratch, preview and library paths without touching user files."""
from pathlib import Path
import sys
from types import SimpleNamespace
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import library
import qa_temp


class ScratchTests(unittest.TestCase):
    def test_private_directory_and_no_fallback(self):
        base = ROOT / "build" / "qa-temp"
        with patch.object(Path, "mkdir", autospec=True) as mkdir, \
                patch.object(qa_temp, "TemporaryDirectory") as create:
            self.assertIs(qa_temp.scratch("probe-"), create.return_value)
            mkdir.assert_called_once_with(base, parents=True, exist_ok=True)
            create.assert_called_once_with(prefix="probe-", dir=base)
            mkdir.side_effect = PermissionError
            with self.assertRaises(PermissionError):
                qa_temp.scratch("probe-")
            create.assert_called_once()

    def test_unsafe_prefixes_and_links(self):
        base = ROOT / "build" / "qa-temp"
        with patch.object(Path, "mkdir") as mkdir, \
                patch.object(qa_temp, "TemporaryDirectory") as create:
            for bad in ("", "../file", r"..\file", "D:other"):
                with self.assertRaises(ValueError):
                    qa_temp.scratch(bad)
            with patch.object(Path, "resolve", autospec=True,
                              side_effect=lambda p: ROOT / "elsewhere" if p == base else p):
                with self.assertRaises(OSError):
                    qa_temp.scratch("probe-")
            mkdir.assert_not_called()
            create.assert_not_called()

    def test_children_inherit_local_paths(self):
        folder = ROOT / "build" / "qa-temp" / "job"
        for platform in ("nt", "posix"):
            original = {"WSL_DISTRO_NAME": "Ubuntu", "WSLENV": "OTHER/u:TEMP/w:TMPDIR/p",
                        "TEMP": "system", "TMP": "system"}
            with patch.object(qa_temp, "os", SimpleNamespace(name=platform, environ=original)):
                env = qa_temp.scratch_env(folder)
            for key in ("TMPDIR", "TMP", "TEMP"):
                self.assertEqual(env[key], str(folder))
            self.assertEqual(env["WSLENV"], "OTHER/u:TMPDIR/p:TMP/p:TEMP/p"
                             if platform == "posix" else original["WSLENV"])
            self.assertEqual(original["TEMP"], "system")
            self.assertNotIn("TMPDIR", original)


class LibraryTests(unittest.TestCase):
    def test_draft_locations(self):
        archive = ROOT.parent / "example-library"
        with patch.object(library, "ARCHIVE", archive), patch.dict(library.os.environ, {}, clear=True):
            with patch.object(Path, "is_dir", return_value=False):
                self.assertEqual(library.preview_root(), ROOT / "build")
                library.os.environ["IW_ARCHIVE"] = str(archive)
                self.assertEqual(library.preview_root(), archive / "build/previews")
            del library.os.environ["IW_ARCHIVE"]
            with patch.object(Path, "is_dir", return_value=True):
                self.assertEqual(library.preview_root(), archive / "build/previews")

    def test_package_priority(self):
        tools = str(ROOT / "tools")
        local = ROOT / ".sdk/synth"
        shared = library.ARCHIVE / ".sdk/synth"
        with patch.object(sys, "path", ["test-runner", tools, "site-packages"]), \
                patch.object(Path, "is_dir", return_value=True), \
                patch.object(Path, "exists", return_value=False) as exists:
            library.use_sdk_packages("synth")
            library.use_sdk_packages("synth")
            self.assertEqual(sys.path, ["test-runner", tools, str(shared), "site-packages"])
            exists.return_value = True
            self.assertEqual(library.optional_sdk("synth"), local)


if __name__ == "__main__":
    unittest.main()
