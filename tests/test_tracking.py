import hashlib
import tempfile
import unittest
from pathlib import Path

from git_updater.tracking import (
    compare_local_to_remote,
    compare_snapshots,
    folder_snapshot,
    local_folder_snapshot,
    tracked_remote_paths,
)


class TrackingTests(unittest.TestCase):
    def test_folder_snapshot_uses_only_files_under_selected_folder(self):
        entries = [
            {"path": "addons", "type": "tree", "sha": "a"},
            {"path": "addons/ash_pistol", "type": "tree", "sha": "b"},
            {"path": "addons/ash_pistol/lua/weapon.lua", "type": "blob", "sha": "one"},
            {"path": "addons/ash_pistol/materials/weapon.vmt", "type": "blob", "sha": "two"},
            {"path": "addons/another/lua/other.lua", "type": "blob", "sha": "three"},
        ]
        self.assertEqual(
            folder_snapshot(entries, "addons/ash_pistol"),
            {
                "lua/weapon.lua": "one",
                "materials/weapon.vmt": "two",
            },
        )

    def test_local_folder_snapshot_calculates_git_blob_sha(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "nested" / "weapon.lua"
            path.parent.mkdir()
            path.write_bytes(b"contents")
            expected = hashlib.sha1(b"blob 8\0contents").hexdigest()
            self.assertEqual(
                local_folder_snapshot(directory),
                {"nested/weapon.lua": expected},
            )

    def test_local_folder_snapshot_rejects_missing_directory(self):
        with tempfile.TemporaryDirectory() as directory:
            missing = Path(directory) / "missing"
            with self.assertRaises(ValueError):
                local_folder_snapshot(missing)

    def test_local_comparison_finds_missing_and_different_files(self):
        self.assertEqual(
            compare_local_to_remote(
                {
                    "same.lua": "same",
                    "missing.lua": "remote",
                    "changed.lua": "remote-new",
                },
                {
                    "same.lua": "same",
                    "changed.lua": "local-old",
                    "extra.lua": "local-only",
                },
            ),
            {
                "added": ["missing.lua"],
                "modified": ["changed.lua"],
                "removed": [],
            },
        )

    def test_local_comparison_ignores_extra_local_files(self):
        self.assertEqual(
            compare_local_to_remote(
                {"same.lua": "same"},
                {"same.lua": "same", "user-file.lua": "local"},
            ),
            {"added": [], "modified": [], "removed": []},
        )

    def test_compare_snapshots_detects_added_modified_and_removed(self):
        previous = {
            "same.lua": "same",
            "changed.lua": "old",
            "deleted.lua": "gone",
        }
        current = {
            "same.lua": "same",
            "changed.lua": "new",
            "added.lua": "added",
        }
        self.assertEqual(
            compare_snapshots(previous, current),
            {
                "added": ["added.lua"],
                "modified": ["changed.lua"],
                "removed": ["deleted.lua"],
            },
        )

    def test_tracked_paths_map_to_paths_relative_to_pinned_folder(self):
        self.assertEqual(
            tracked_remote_paths(
                "addons/ash_pistol",
                ["lua/weapons/weapon.lua", "materials/weapon.vmt"],
            ),
            {
                "addons/ash_pistol/lua/weapons/weapon.lua": "lua/weapons/weapon.lua",
                "addons/ash_pistol/materials/weapon.vmt": "materials/weapon.vmt",
            },
        )

    def test_rejects_unsafe_tracked_relative_path(self):
        with self.assertRaises(ValueError):
            tracked_remote_paths("addons/ash_pistol", ["../outside.lua"])


if __name__ == "__main__":
    unittest.main()
