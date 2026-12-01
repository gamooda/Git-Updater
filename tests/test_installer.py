import tempfile
import unittest
from pathlib import Path

from git_updater.installer import install_files


class FakeAPI:
    def __init__(self):
        self.downloaded = []

    def download_file(self, full_name, branch, path):
        self.downloaded.append(path)
        return f"downloaded:{full_name}:{branch}:{path}".encode("utf-8")


class InstallerTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.destination = Path(self.temp.name)
        self.api = FakeAPI()
        self.repository = {"full_name": "gamooda/Garrys_mod-LUA-DEV"}
        self.progress = []

    def tearDown(self):
        self.temp.cleanup()

    def install(self, paths):
        return install_files(
            self.api,
            self.repository,
            "main",
            paths,
            self.destination,
            lambda current, total, path: self.progress.append((current, total, path))
        )

    def test_strips_addons_prefix(self):
        result = self.install(["addons/ash_pistol/lua/weapons/weapon_ash_pistol.lua"])
        target = self.destination / "ash_pistol/lua/weapons/weapon_ash_pistol.lua"
        self.assertEqual(result["completed"], 1)
        self.assertTrue(target.is_file())
        self.assertFalse((self.destination / "addons").exists())

    def test_preserves_repository_relative_folder(self):
        result = self.install(["ash_pistol/lua/weapons/weapon.lua"])
        target = self.destination / "ash_pistol/lua/weapons/weapon.lua"
        self.assertEqual(result["completed"], 1)
        self.assertTrue(target.is_file())

    def test_replaces_existing_file(self):
        target = self.destination / "ash_pistol/lua/weapons/weapon.lua"
        target.parent.mkdir(parents=True)
        target.write_text("old", encoding="utf-8")
        result = self.install(["addons/ash_pistol/lua/weapons/weapon.lua"])
        self.assertEqual(result["completed"], 1)
        self.assertIn("downloaded:", target.read_text(encoding="utf-8"))

    def test_rejects_parent_directory_traversal(self):
        result = self.install(["../outside.lua"])
        self.assertEqual(result["completed"], 0)
        self.assertEqual(len(result["failures"]), 1)
        self.assertFalse((self.destination.parent / "outside.lua").exists())

    def test_rejects_windows_drive_paths(self):
        result = self.install(["C:/Windows/system.ini"])
        self.assertEqual(result["completed"], 0)
        self.assertEqual(len(result["failures"]), 1)

    def test_reports_progress_for_each_file(self):
        self.install(["addons/one.lua", "addons/two.lua"])
        self.assertEqual(len(self.progress), 2)
        self.assertEqual(self.progress[-1][0], 2)
        self.assertEqual(self.progress[-1][1], 2)


    def test_downloads_only_paths_in_confirmed_selection_snapshot(self):
        selected = "addons/ash_pistol/lua/weapons/weapon.lua"
        unselected = "addons/ash_pistol/materials/weapon.vmt"

        result = install_files(
            self.api,
            self.repository,
            "main",
            [selected, unselected],
            self.destination,
            lambda current, total, path: self.progress.append((current, total, path)),
            allowed_file_paths={selected},
        )

        self.assertEqual(result["completed"], 1)
        self.assertEqual(result["total"], 2)
        self.assertEqual(len(result["failures"]), 1)
        self.assertEqual(self.api.downloaded, [selected])
        self.assertTrue((self.destination / "ash_pistol/lua/weapons/weapon.lua").is_file())
        self.assertFalse((self.destination / "ash_pistol/materials/weapon.vmt").exists())

if __name__ == "__main__":
    unittest.main()
