import hashlib
import json
import tempfile
import unittest
from unittest import mock
from pathlib import Path

from git_updater.updater import build_restart_environment, check_latest_release, download_update, version_tuple


class FakeResponse:
    def __init__(self, content, headers=None):
        self.content = content
        self.headers = headers or {}
        self.offset = 0

    def __enter__(self):
        return self

    def __exit__(self, exc_type, exc_value, traceback):
        return False

    def read(self, size=-1):
        if size < 0:
            size = len(self.content) - self.offset
        result = self.content[self.offset:self.offset + size]
        self.offset += len(result)
        return result


class UpdaterTests(unittest.TestCase):
    def test_restart_environment_resets_pyinstaller_onefile_state(self):
        environment = build_restart_environment({
            "PATH": "C:\\Windows\\System32",
            "_PYI_APPLICATION_HOME_DIR": "C:\\Temp\\_MEI12345",
            "PYINSTALLER_RESET_ENVIRONMENT": "0",
        })
        self.assertEqual(environment["PYINSTALLER_RESET_ENVIRONMENT"], "1")
        self.assertEqual(environment["PATH"], "C:\\Windows\\System32")
        self.assertEqual(environment["_PYI_APPLICATION_HOME_DIR"], "C:\\Temp\\_MEI12345")

    def test_version_tuple_normalizes_missing_parts(self):
        self.assertEqual(version_tuple("v0.2"), version_tuple("0.2.0"))
        self.assertGreater(version_tuple("0.2.0"), version_tuple("0.1.9"))

    def test_detects_new_release_and_exe_asset(self):
        release = {
            "tag_name": "v0.2.0",
            "html_url": "https://github.com/gamooda/Git-Updater/releases/tag/v0.2.0",
            "assets": [{
                "name": "Git-Updater.exe",
                "browser_download_url": "https://github.com/gamooda/Git-Updater/releases/download/v0.2.0/Git-Updater.exe",
                "digest": "sha256:abc"
            }]
        }
        payload = json.dumps(release).encode("utf-8")
        result = check_latest_release("0.1.0", lambda request, timeout: FakeResponse(payload))
        self.assertTrue(result["update_available"])
        self.assertEqual(result["latest_version"], "0.2.0")
        self.assertEqual(result["digest"], "sha256:abc")

    def test_current_version_is_up_to_date(self):
        release = {
            "tag_name": "v0.2.0",
            "assets": [{
                "name": "Git-Updater.exe",
                "browser_download_url": "https://github.com/gamooda/Git-Updater/releases/download/v0.2.0/Git-Updater.exe"
            }]
        }
        payload = json.dumps(release).encode("utf-8")
        result = check_latest_release("0.2.0", lambda request, timeout: FakeResponse(payload))
        self.assertFalse(result["update_available"])
        self.assertEqual(result["phase"], "up_to_date")

    def test_download_verifies_pe_header_and_digest(self):
        content = b"MZ" + b"x" * 2048
        digest = hashlib.sha256(content).hexdigest()
        response = FakeResponse(content, {"Content-Length": str(len(content))})
        with tempfile.TemporaryDirectory() as directory:
            with mock.patch("tempfile.tempdir", directory), mock.patch("urllib.request.urlopen", return_value=response):
                path = Path(download_update(
                    "https://github.com/gamooda/Git-Updater/releases/download/v0.2.0/Git-Updater.exe",
                    "sha256:" + digest,
                    lambda current, total, status: None,
                ))
            self.assertTrue(path.is_file())
            self.assertEqual(path.read_bytes(), content)
            path.unlink()

    def test_download_rejects_bad_checksum(self):
        content = b"MZ" + b"x" * 2048
        response = FakeResponse(content, {"Content-Length": str(len(content))})
        with mock.patch("urllib.request.urlopen", return_value=response):
            with self.assertRaises(RuntimeError):
                download_update(
                    "https://github.com/gamooda/Git-Updater/releases/download/v0.2.0/Git-Updater.exe",
                    "sha256:" + ("0" * 64),
                )

    def test_rejects_non_github_asset_url(self):
        with self.assertRaises(RuntimeError):
            download_update("https://example.com/Git-Updater.exe")


if __name__ == "__main__":
    unittest.main()
