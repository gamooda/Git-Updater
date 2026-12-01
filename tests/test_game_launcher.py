import tempfile
import unittest
from pathlib import Path

from git_updater.game_launcher import build_gmod_arguments, find_gmod_installation, launch_gmod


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

    def test_falls_back_to_hl2_executable(self):
        with tempfile.TemporaryDirectory() as temporary:
            game_root, addons, executable = self.make_install(temporary, "hl2.exe")
            found_root, found_executable = find_gmod_installation(addons)
            self.assertEqual(found_executable.name, "hl2.exe")
            arguments = build_gmod_arguments(found_executable, "gm_construct")
            self.assertIn("-game", arguments)
            self.assertIn("garrysmod", arguments)

    def test_builds_fullscreen_map_arguments(self):
        arguments = build_gmod_arguments(
            Path("gmod.exe"),
            map_name="gm_construct",
            display_mode="fullscreen",
            resolution="1920x1080",
            skip_intro=True,
        )
        self.assertEqual(
            arguments,
            ["-steam", "-fullscreen", "-w", "1920", "-h", "1080", "+map", "gm_construct", "-novid"],
        )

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

    def test_launch_builds_steam_url_with_selected_map_and_video_options(self):
        with tempfile.TemporaryDirectory() as temporary:
            game_root, addons, executable = self.make_install(temporary)
            returned_root, returned_executable, arguments, launch_url = launch_gmod(
                addons,
                map_name="gm_construct",
                resolution="1280x720",
            )
            self.assertEqual(returned_root, game_root.resolve())
            self.assertEqual(returned_executable, executable.resolve())
            self.assertEqual(arguments[arguments.index("+map") + 1], "gm_construct")
            self.assertTrue(launch_url.startswith("steam://run/4000//"))
            self.assertIn("%20+map%20gm_construct", launch_url)
            self.assertIn("-w%201280%20-h%20720", launch_url)
