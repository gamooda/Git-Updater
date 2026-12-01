import tempfile
import unittest
from pathlib import Path

from git_updater.downloader import build_download_mapping, download_files


class FakeAPI:
    def __init__(self):
        self.downloaded = []

    def download_file(self, full_name, branch, path):
        self.downloaded.append((full_name, branch, path))
        return f"downloaded:{full_name}:{branch}:{path}".encode("utf-8")


class DownloadTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.destination = Path(self.temp.name)
        self.api = FakeAPI()
        self.repository = {"full_name": "gamooda/Garrys_mod-LUA-DEV"}
        self.progress = []

    def tearDown(self):
        self.temp.cleanup()

    def download(self, file_map, allowed=None):
        return download_files(
            self.api,
            self.repository,
            "main",
            file_map,
            self.destination,
            lambda current, total, path: self.progress.append((current, total, path)),
            allowed_file_paths=allowed,
        )

    def test_single_file_mapping_uses_filename_only(self):
        source = "addons/ash_pistol/lua/weapons/weapon_ash_pistol.lua"
        self.assertEqual(
            build_download_mapping([source]),
            {source: "weapon_ash_pistol.lua"},
        )

    def test_selected_folder_mapping_keeps_folder_name_and_contents(self):
        folder = "addons/ash_pistol/lua"
        source = folder + "/weapons/weapon_ash_pistol.lua"
        self.assertEqual(
            build_download_mapping([source], {folder}),
            {source: "lua/weapons/weapon_ash_pistol.lua"},
        )

    def test_multiple_files_keep_relative_structure_without_repository_prefix(self):
        first = "addons/ash_pistol/lua/weapons/weapon.lua"
        second = "addons/ash_pistol/materials/weapon.vmt"
        self.assertEqual(
            build_download_mapping([first, second]),
            {
                first: "lua/weapons/weapon.lua",
                second: "materials/weapon.vmt",
            },
        )

    def test_single_file_download_does_not_create_repository_directories(self):
        source = "addons/ash_pistol/lua/weapons/weapon_ash_pistol.lua"
        result = self.download({source: "weapon_ash_pistol.lua"}, {source})
        target = self.destination / "weapon_ash_pistol.lua"
        self.assertEqual(result["completed"], 1)
        self.assertTrue(target.is_file())
        self.assertFalse((self.destination / "addons").exists())
        self.assertFalse((self.destination / "ash_pistol").exists())
        self.assertEqual(self.api.downloaded, [(self.repository["full_name"], "main", source)])

    def test_folder_download_creates_only_the_selected_folder_tree(self):
        source = "addons/ash_pistol/lua/weapons/weapon.lua"
        result = self.download({source: "lua/weapons/weapon.lua"}, {source})
        self.assertEqual(result["completed"], 1)
        self.assertTrue((self.destination / "lua/weapons/weapon.lua").is_file())
        self.assertFalse((self.destination / "addons").exists())
        self.assertFalse((self.destination / "ash_pistol").exists())

    def test_rejects_paths_not_in_confirmed_selection(self):
        selected = "addons/ash_pistol/lua/weapon.lua"
        unselected = "addons/ash_pistol/materials/weapon.vmt"
        result = self.download(
            {selected: "weapon.lua", unselected: "weapon.vmt"},
            {selected},
        )
        self.assertEqual(result["completed"], 1)
        self.assertEqual(len(result["failures"]), 1)
        self.assertEqual(
            self.api.downloaded,
            [(self.repository["full_name"], "main", selected)],
        )
        self.assertFalse((self.destination / "weapon.vmt").exists())

    def test_rejects_parent_directory_traversal(self):
        result = self.download({"../outside.lua": "../outside.lua"})
        self.assertEqual(result["completed"], 0)
        self.assertEqual(len(result["failures"]), 1)
        self.assertFalse((self.destination.parent / "outside.lua").exists())

    def test_rejects_windows_drive_paths(self):
        result = self.download({"C:/Windows/system.ini": "C:/Windows/system.ini"})
        self.assertEqual(result["completed"], 0)
        self.assertEqual(len(result["failures"]), 1)

    def test_rejects_duplicate_output_names(self):
        result = self.download({
            "repo/one.lua": "one.lua",
            "repo/nested/one.lua": "one.lua",
        })
        self.assertEqual(result["completed"], 0)
        self.assertEqual(len(result["failures"]), 0)
        self.assertEqual(self.api.downloaded, [])

    def test_replaces_existing_file(self):
        target = self.destination / "weapon.lua"
        target.write_text("old", encoding="utf-8")
        result = self.download({"addons/weapon.lua": "weapon.lua"})
        self.assertEqual(result["completed"], 1)
        self.assertIn("downloaded:", target.read_text(encoding="utf-8"))

    def test_reports_progress_for_each_file(self):
        self.download({
            "addons/one.lua": "one.lua",
            "addons/two.lua": "two.lua",
        })
        self.assertEqual(len(self.progress), 2)
        self.assertEqual(self.progress[-1][0], 2)
        self.assertEqual(self.progress[-1][1], 2)


if __name__ == "__main__":
    unittest.main()
