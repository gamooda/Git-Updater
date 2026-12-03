import os
import tempfile
import unittest
from pathlib import Path
from unittest.mock import Mock, patch

from git_updater.game_launcher import (
    build_gmod_arguments,
    find_gmod_installation,
    find_gmod_maps,
    find_gmod_process_names,
    is_process_running,
    launch_gmod,
)


class GameLauncherTests(unittest.TestCase):
    def make_install(self, root, executable="gmod.exe"):
        game_root = Path(root) / "GarrysMod"
        addons = game_root / "garrysmod" / "addons"
        addons.mkdir(parents=True)
        executable_path = game_root / executable
        executable_path.parent.mkdir(parents=True, exist_ok=True)
        executable_path.write_bytes(b"test")
        return game_root, addons, executable_path

    def test_detects_game_from_addons_folder(self):
        with tempfile.TemporaryDirectory() as temporary:
            game_root, addons, executable = self.make_install(temporary)
            found_root, found_executable = find_gmod_installation(addons)
            self.assertEqual(found_root, game_root.resolve())
            self.assertEqual(found_executable, executable.resolve())

    def test_rejects_non_addons_folder(self):
        with tempfile.TemporaryDirectory() as temporary:
            game_root, addons, executable = self.make_install(temporary)
            with self.assertRaises(ValueError):
                find_gmod_installation(game_root / "garrysmod")

    def test_finds_nested_hl2_executable(self):
        with tempfile.TemporaryDirectory() as temporary:
            game_root, addons, executable = self.make_install(
                temporary,
                "garrysmod/bin/win64/hl2.exe",
            )
            found_root, found_executable = find_gmod_installation(addons)
            self.assertEqual(found_root, game_root.resolve())
            self.assertEqual(found_executable, executable.resolve())

    def test_falls_back_to_hl2_executable(self):
        with tempfile.TemporaryDirectory() as temporary:
            game_root, addons, executable = self.make_install(temporary, "hl2.exe")
            found_root, found_executable = find_gmod_installation(addons)
            self.assertEqual(found_executable.name, "hl2.exe")
            arguments = build_gmod_arguments(found_executable, "gm_construct")
            self.assertIn("-game", arguments)
            self.assertIn("garrysmod", arguments)

    def test_finds_all_existing_game_process_variants(self):
        with tempfile.TemporaryDirectory() as temporary:
            game_root, addons, executable = self.make_install(temporary)
            (game_root / "gmod_win64.exe").write_bytes(b"test")
            (game_root / "bin" / "win64").mkdir(parents=True)
            (game_root / "bin" / "win64" / "hl2.exe").write_bytes(b"test")
            self.assertEqual(
                find_gmod_process_names(game_root),
                ("gmod.exe", "gmod_win64.exe", "hl2.exe"),
            )

    def test_process_discovery_ignores_missing_variants(self):
        with tempfile.TemporaryDirectory() as temporary:
            game_root, addons, executable = self.make_install(temporary)
            self.assertEqual(find_gmod_process_names(game_root), ("gmod.exe",))

    def test_scans_bsp_files_from_maps_folder(self):
        with tempfile.TemporaryDirectory() as temporary:
            game_root, addons, executable = self.make_install(temporary)
            maps = game_root / "garrysmod" / "maps"
            (maps / "workshop").mkdir(parents=True)
            (maps / "gm_construct.bsp").write_bytes(b"")
            (maps / "gm_flatgrass.bsp").write_bytes(b"")
            (maps / "workshop" / "rp_city.bsp").write_bytes(b"")
            (maps / "not_a_map.txt").write_text("x", encoding="utf-8")

            self.assertEqual(
                find_gmod_maps(addons),
                ["gm_construct", "gm_flatgrass", "workshop/rp_city"],
            )

    def test_builds_fullscreen_map_arguments_without_intro_switch(self):
        arguments = build_gmod_arguments(
            Path("gmod.exe"),
            map_name="gm_construct",
            display_mode="fullscreen",
            resolution="1920x1080",
        )
        self.assertEqual(
            arguments,
            ["-steam", "-fullscreen", "-w", "1920", "-h", "1080", "+map", "gm_construct"],
        )
        self.assertNotIn("-novid", arguments)

    def test_builds_windowed_arguments_without_forced_resolution(self):
        arguments = build_gmod_arguments(
            Path("gmod.exe"),
            map_name="gm_flatgrass",
            display_mode="windowed",
        )
        self.assertIn("-windowed", arguments)
        self.assertNotIn("-w", arguments)
        self.assertEqual(arguments[arguments.index("+map") + 1], "gm_flatgrass")

    def test_rejects_unsafe_map_names(self):
        for map_name in (";quit", "gm_construct +quit", "../cfg/autoexec", "gm\\evil"):
            with self.subTest(map_name=map_name):
                with self.assertRaises(ValueError):
                    build_gmod_arguments(Path("gmod.exe"), map_name)

    def test_rejects_invalid_resolution(self):
        with self.assertRaises(ValueError):
            build_gmod_arguments(Path("gmod.exe"), resolution="99999x1")

    def test_launch_builds_steam_url_with_selected_map_and_display_options(self):
        with tempfile.TemporaryDirectory() as temporary:
            game_root, addons, executable = self.make_install(temporary)
            returned_root, returned_executable, arguments, launch_url = launch_gmod(
                addons,
                map_name="gm_construct",
                display_mode="windowed",
                resolution="1280x720",
            )
            self.assertEqual(returned_root, game_root.resolve())
            self.assertEqual(returned_executable, executable.resolve())
            self.assertEqual(arguments[arguments.index("+map") + 1], "gm_construct")
            self.assertIn("-windowed", arguments)
            self.assertTrue(launch_url.startswith("steam://run/4000//"))
            self.assertIn("%20+map%20gm_construct", launch_url)
            self.assertIn("-w%201280%20-h%20720", launch_url)
            self.assertNotIn("-novid", arguments)

    def test_detects_running_process_name(self):
        stdout = (
            '"steam.exe","1234","Console","1","10 K"\r\n'
            if os.name == "nt"
            else "steam.exe\n"
        )
        with patch("git_updater.game_launcher.subprocess.run", return_value=Mock(returncode=0, stdout=stdout)):
            self.assertTrue(is_process_running("steam.exe"))
            self.assertFalse(is_process_running("gmod.exe"))


if __name__ == "__main__":
    unittest.main()
