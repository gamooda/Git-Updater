import os
import tempfile
import time
import unittest
from pathlib import Path

os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")

from PySide6.QtCore import Qt, QSize
from PySide6.QtGui import QPixmap
from PySide6.QtWidgets import QApplication, QSizeGrip

from git_updater.icons import icon
from git_updater.ui import MainWindow


class DesktopInterfaceTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.app = QApplication.instance() or QApplication([])

    def wait_for(self, condition, timeout=5):
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            self.app.processEvents()
            if condition():
                return True
            time.sleep(0.01)
        self.app.processEvents()
        return condition()

    def test_application_svg_icons_render(self):
        for name in ("branch", "repo", "folder", "file", "download", "history", "settings", "github", "channels", "followers", "events", "copy"):
            self.assertFalse(icon(name).isNull(), name)

    def test_main_window_has_full_navigation(self):
        window = MainWindow()
        self.assertEqual(window.pages.count(), 4)
        self.assertEqual(len(window.nav_buttons), 4)
        self.assertEqual(window.nav_buttons[0].text(), "Запустить GMod")
        self.assertEqual(window.nav_buttons[1].text(), "Отслеживаемые аддоны")
        self.assertEqual(window.nav_buttons[2].text(), "Скачать из GitHub")
        self.assertIs(window.pages.widget(1), window.tracked_page)
        self.assertIs(window.pages.widget(2), window.repo_page)
        window.nav_buttons[1].click()
        self.assertIs(window.pages.currentWidget(), window.tracked_page)
        window.nav_buttons[2].click()
        self.assertIs(window.pages.currentWidget(), window.repo_page)
        self.assertEqual(window.game_launch_button.text(), "ЗАПУСТИТЬ GARRY'S MOD")
        self.assertEqual(window.windowTitle(), "Git-Updater")
        self.assertIs(window.welcome_overlay.parent(), window.content_area)
        self.assertIs(window.loading_overlay.parent(), window.content_area)
        self.assertIs(window.modal_overlay.parent(), window.content_area)
        self.assertEqual(window.welcome_overlay.geometry(), window.content_area.rect())
        self.assertEqual(window.loading_overlay.geometry(), window.content_area.rect())
        self.assertFalse(hasattr(window.title_bar, "search"))
        self.assertFalse(hasattr(window.title_bar, "status"))
        self.assertEqual(window.sidebar.minimumWidth(), 238)
        self.assertEqual(window.sidebar.maximumWidth(), 238)
        window.close()

    def test_all_overlays_cover_body_but_not_title_bar(self):
        window = MainWindow()
        window.show()
        self.app.processEvents()
        window._sync_overlay_geometry()
        for overlay in (window.welcome_overlay, window.loading_overlay, window.modal_overlay):
            self.assertIs(overlay.parent(), window.content_area)
            self.assertEqual(overlay.geometry(), window.content_area.rect())
            self.assertEqual(overlay.geometry().size(), window.content_area.size())
        self.assertGreater(
            window.content_area.geometry().top(),
            window.title_bar.geometry().top(),
        )
        window._show_modal("Подключение GitHub", "Проверка", [])
        self.assertTrue(window.modal_overlay.isVisible())
        self.assertEqual(window.modal_overlay.geometry(), window.content_area.rect())
        window._hide_modal()
        window.close()

    def test_guest_auth_result_hides_all_blocking_overlays(self):
        window = MainWindow()
        window.show()
        self.app.processEvents()
        window._set_loading(True, "Проверяю авторизацию...")
        window.welcome_overlay.show()
        window._auth_state_checked(False)
        self.assertFalse(window.loading_overlay.isVisible())
        self.assertFalse(window.welcome_overlay.isVisible())
        self.assertFalse(window.modal_overlay.isVisible())
        self.assertIn("Гость", window.sidebar_account_detail.text())
        self.assertIn("доступны", window.main_status.text())
        window.close()

    def test_auth_failure_does_not_block_local_features(self):
        window = MainWindow()
        window.show()
        self.app.processEvents()
        window._set_loading(True, "Проверяю авторизацию...")
        window.welcome_overlay.show()
        window._auth_state_failed("timeout")
        self.assertFalse(window.loading_overlay.isVisible())
        self.assertFalse(window.welcome_overlay.isVisible())
        self.assertIn("Гость", window.sidebar_account_detail.text())
        window.close()

    def test_startup_auth_check_is_async_and_limited_to_four_seconds(self):
        from unittest.mock import patch

        window = MainWindow()
        window.show()
        self.app.processEvents()
        pending = []
        window._run_async = lambda task, success, failure, on_progress=None: pending.append(task)
        with patch.object(window.auth, "available", return_value=True):
            with patch.object(window.auth, "is_authenticated", return_value=False) as auth_check:
                window.initialize_auth()
                self.assertEqual(len(pending), 1)
                self.assertFalse(window.loading_overlay.isVisible())
                self.assertFalse(window.welcome_overlay.isVisible())
                self.assertFalse(window.modal_overlay.isVisible())
                self.assertFalse(pending[0](lambda *args: None))
                auth_check.assert_called_once_with(timeout=4)
        window.close()

    def test_gmod_map_completer_reads_bsp_files(self):
        window = MainWindow()
        with tempfile.TemporaryDirectory() as temporary:
            game_root = Path(temporary) / "GarrysMod"
            addons = game_root / "garrysmod" / "addons"
            maps = game_root / "garrysmod" / "maps"
            addons.mkdir(parents=True)
            maps.mkdir(parents=True)
            (game_root / "gmod.exe").write_bytes(b"test")
            (maps / "gm_construct.bsp").write_bytes(b"")
            (maps / "gm_flatgrass.bsp").write_bytes(b"")
            window.gmod_addons_path = str(addons)
            window._refresh_gmod_installation()
            self.assertTrue(
                self.wait_for(lambda: "Найдено карт: 2" in window.game_map_hint.text())
            )
            self.assertEqual(
                window.game_map_completer.model().stringList(),
                ["gm_construct", "gm_flatgrass"],
            )
        window.close()

    def test_loading_indicator_runs_only_while_loading(self):
        window = MainWindow()
        window._set_loading(True, "Загружаю...")
        self.assertTrue(window.loading_progress._timer.isActive())
        window.loading_progress.resize(390, 7)
        canvas = QPixmap(390, 7)
        canvas.fill(Qt.GlobalColor.transparent)
        window.loading_progress.render(canvas)
        window._set_loading(False)
        self.assertFalse(window.loading_progress._timer.isActive())
        window.close()

    def test_gmod_process_poll_runs_in_background(self):
        from unittest.mock import patch

        window = MainWindow()
        window.gmod_executable = Path("gmod.exe")
        window.game_process_name = "gmod.exe"
        window.game_launch_phase = "idle"
        started = time.monotonic()
        with patch("git_updater.game_launcher.is_process_running", return_value=False) as check:
            window._poll_gmod_state()
            self.assertLess(time.monotonic() - started, 0.1)
            self.assertTrue(self.wait_for(lambda: not window._gmod_poll_in_progress))
            check.assert_called_once_with(["gmod.exe"])
        window.close()

    def test_gmod_button_has_distinct_startup_states(self):
        window = MainWindow()
        window.gmod_executable = Path("gmod.exe")
        window._set_gmod_waiting_steam()
        self.assertEqual(window.game_launch_phase, "waiting_steam")
        self.assertIn("STEAM", window.game_launch_button.text())
        self.assertFalse(window.game_launch_button.isEnabled())
        window._set_gmod_waiting_game()
        self.assertEqual(window.game_launch_phase, "waiting_game")
        self.assertIn("GARRY'S MOD", window.game_launch_button.text())
        window._set_gmod_running()
        self.assertEqual(window.game_launch_phase, "running")
        self.assertFalse(window.game_launch_button.isEnabled())
        self.assertIn("УЖЕ ЗАПУЩЕН", window.game_launch_button.text())
        window._reset_gmod_launch("closed")
        self.assertEqual(window.game_launch_phase, "idle")
        window.close()

    def test_window_is_fixed_size_without_resize_grip(self):
        window = MainWindow()
        self.assertEqual(window.minimumSize(), QSize(1140, 760))
        self.assertEqual(window.maximumSize(), QSize(1140, 760))
        self.assertEqual(window.findChildren(QSizeGrip), [])
        self.assertIsNotNone(window.title_bar.minimize_button)
        self.assertIsNotNone(window.title_bar.maximize_button)
        window.close()

    def test_repository_tree_folder_selection(self):
        window = MainWindow()
        window.tree_loaded([
            {"path": "addons", "type": "tree"},
            {"path": "addons/ash_pistol", "type": "tree"},
            {"path": "addons/ash_pistol/lua", "type": "tree"},
            {"path": "addons/ash_pistol/lua/weapons", "type": "tree"},
            {"path": "addons/ash_pistol/lua/weapons/weapon_ash_pistol.lua", "type": "blob", "size": 38450}
        ])
        root = window.tree.topLevelItem(0)
        root.setCheckState(0, Qt.CheckState.Checked)
        selected = window.selected_file_paths()
        self.assertEqual(selected, ["addons/ash_pistol/lua/weapons/weapon_ash_pistol.lua"])
        window.close()

    def test_single_file_selection_does_not_select_siblings(self):
        window = MainWindow()
        window.tree_loaded([
            {"path": "addons", "type": "tree"},
            {"path": "addons/example", "type": "tree"},
            {"path": "addons/example/lua", "type": "tree"},
            {"path": "addons/example/lua/one.lua", "type": "blob", "size": 20},
            {"path": "addons/example/lua/two.lua", "type": "blob", "size": 30}
        ])

        def find(parent, path):
            for index in range(parent.childCount()):
                child = parent.child(index)
                if child.data(0, Qt.ItemDataRole.UserRole) == path:
                    return child
                found = find(child, path)
                if found is not None:
                    return found
            return None

        file_item = find(window.tree.invisibleRootItem(), "addons/example/lua/one.lua")
        file_item.setCheckState(0, Qt.CheckState.Checked)
        self.assertEqual(window.selected_file_paths(), ["addons/example/lua/one.lua"])
        window.close()

    def test_nested_folder_selection_keeps_ancestors_partial(self):
        window = MainWindow()
        window.tree_loaded([
            {"path": "addons", "type": "tree"},
            {"path": "addons/ash_pistol", "type": "tree"},
            {"path": "addons/ash_pistol/lua", "type": "tree"},
            {"path": "addons/ash_pistol/lua/weapons", "type": "tree"},
            {"path": "addons/ash_pistol/lua/weapons/weapon_ash_pistol.lua", "type": "blob", "size": 38450}
        ])

        root = window.tree.topLevelItem(0)
        addon = root.child(0)
        lua = addon.child(0)
        weapons = lua.child(0)
        weapon = weapons.child(0)

        lua.setCheckState(0, Qt.CheckState.Checked)

        self.assertEqual(
            window.selected_file_paths(),
            ["addons/ash_pistol/lua/weapons/weapon_ash_pistol.lua"]
        )
        self.assertEqual(window.selected_folders, {"addons/ash_pistol/lua"})
        self.assertEqual(root.checkState(0), Qt.CheckState.PartiallyChecked)
        self.assertEqual(addon.checkState(0), Qt.CheckState.PartiallyChecked)
        self.assertEqual(lua.checkState(0), Qt.CheckState.Checked)
        self.assertEqual(weapons.checkState(0), Qt.CheckState.Checked)
        self.assertEqual(weapon.checkState(0), Qt.CheckState.Checked)
        self.assertIn("Выбрана папка: addons/ash_pistol/lua", window.selection_detail.text())
        window.close()

    def test_nested_folder_selects_only_its_own_descendants(self):
        window = MainWindow()
        window.tree_loaded([
            {"path": "addons", "type": "tree"},
            {"path": "addons/ash_pistol", "type": "tree"},
            {"path": "addons/ash_pistol/lua", "type": "tree"},
            {"path": "addons/ash_pistol/lua/weapons", "type": "tree"},
            {"path": "addons/ash_pistol/lua/weapons/weapon.lua", "type": "blob", "size": 100},
            {"path": "addons/ash_pistol/materials", "type": "tree"},
            {"path": "addons/ash_pistol/materials/weapon.vmt", "type": "blob", "size": 200},
            {"path": "addons/ash_pistol/init.lua", "type": "blob", "size": 50}
        ])

        def find(parent, path):
            for index in range(parent.childCount()):
                child = parent.child(index)
                if child.data(0, Qt.ItemDataRole.UserRole) == path:
                    return child
                found = find(child, path)
                if found is not None:
                    return found
            return None

        lua = find(window.tree.invisibleRootItem(), "addons/ash_pistol/lua")
        lua.setCheckState(0, Qt.CheckState.Checked)

        self.assertEqual(
            window.selected_file_paths(),
            ["addons/ash_pistol/lua/weapons/weapon.lua"]
        )
        self.assertEqual(window.selected_folders, {"addons/ash_pistol/lua"})
        window.close()

    def test_selecting_single_file_does_not_mark_parent_folders_as_selected(self):
        window = MainWindow()
        window.tree_loaded([
            {"path": "addons", "type": "tree"},
            {"path": "addons/ash_pistol", "type": "tree"},
            {"path": "addons/ash_pistol/lua", "type": "tree"},
            {"path": "addons/ash_pistol/lua/weapons", "type": "tree"},
            {"path": "addons/ash_pistol/lua/weapons/weapon_ash_pistol.lua", "type": "blob", "size": 38450}
        ])

        root = window.tree.topLevelItem(0)
        addon = root.child(0)
        lua = addon.child(0)
        weapons = lua.child(0)
        weapon = weapons.child(0)
        weapon.setCheckState(0, Qt.CheckState.Checked)

        self.assertEqual(
            window.selected_file_paths(),
            ["addons/ash_pistol/lua/weapons/weapon_ash_pistol.lua"]
        )
        self.assertEqual(root.checkState(0), Qt.CheckState.PartiallyChecked)
        self.assertEqual(addon.checkState(0), Qt.CheckState.PartiallyChecked)
        self.assertEqual(lua.checkState(0), Qt.CheckState.PartiallyChecked)
        self.assertEqual(weapons.checkState(0), Qt.CheckState.PartiallyChecked)
        self.assertEqual(weapon.checkState(0), Qt.CheckState.Checked)
        self.assertFalse(window.selected_folders)
        window.close()

    def test_partial_folder_event_does_not_select_siblings(self):
        window = MainWindow()
        window.tree_loaded([
            {"path": "addons", "type": "tree"},
            {"path": "addons/example", "type": "tree"},
            {"path": "addons/example/one.lua", "type": "blob", "size": 20},
            {"path": "addons/example/two.lua", "type": "blob", "size": 30}
        ])
        root = window.tree.topLevelItem(0)
        folder = root.child(0)
        first = folder.child(0)
        root.setCheckState(0, Qt.CheckState.Checked)
        first.setCheckState(0, Qt.CheckState.Unchecked)
        self.assertEqual(folder.checkState(0), Qt.CheckState.PartiallyChecked)
        window.tree_item_changed(folder, 0)
        self.assertEqual(window.selected_file_paths(), ["addons/example/two.lua"])
        self.assertEqual(folder.checkState(0), Qt.CheckState.PartiallyChecked)
        window.close()

    def test_folder_selection_can_exclude_one_file(self):
        window = MainWindow()
        window.tree_loaded([
            {"path": "addons", "type": "tree"},
            {"path": "addons/example", "type": "tree"},
            {"path": "addons/example/one.lua", "type": "blob", "size": 20},
            {"path": "addons/example/two.lua", "type": "blob", "size": 30}
        ])
        root = window.tree.topLevelItem(0)
        root.setCheckState(0, Qt.CheckState.Checked)
        folder = root.child(0)
        first = folder.child(0)
        first.setCheckState(0, Qt.CheckState.Unchecked)
        self.assertEqual(window.selected_file_paths(), ["addons/example/two.lua"])
        self.assertEqual(root.checkState(0), Qt.CheckState.PartiallyChecked)
        window.close()

    def test_folder_browser_is_inside_main_window(self):
        window = MainWindow()
        self.assertTrue(hasattr(window, "folder_tree"))
        self.assertIs(window.folder_browser_panel.window(), window)
        self.assertIs(window.modal_overlay.window(), window)
        self.assertFalse(window.folder_browser_panel.isVisible())
        window.close()

    def test_saved_install_directory_is_reflected(self):
        window = MainWindow()
        with tempfile.TemporaryDirectory() as directory:
            window.download_path = directory
            window._update_path_labels()
            self.assertEqual(window.sidebar_path.text(), directory)
            self.assertEqual(window.settings_path.text(), directory)
        window.close()


    def test_selection_manifest_uses_tree_checkbox_state_not_cached_set(self):
        window = MainWindow()
        window.tree_loaded([
            {"path": "addons", "type": "tree"},
            {"path": "addons/example", "type": "tree"},
            {"path": "addons/example/one.lua", "type": "blob", "size": 20},
            {"path": "addons/example/two.lua", "type": "blob", "size": 30}
        ])

        first = window.tree.topLevelItem(0).child(0).child(0)
        first.setCheckState(0, Qt.CheckState.Checked)
        window.selected_files = {"addons/example/two.lua"}

        self.assertEqual(window.selected_file_paths(), ["addons/example/one.lua"])
        self.assertEqual(window.selected_files, {"addons/example/one.lua"})
        window.close()

    def test_download_confirmation_uses_exact_file_and_direct_destination(self):
        window = MainWindow()
        window.tree_loaded([
            {"path": "addons", "type": "tree"},
            {"path": "addons/example", "type": "tree"},
            {"path": "addons/example/one.lua", "type": "blob", "size": 20},
            {"path": "addons/example/two.lua", "type": "blob", "size": 30}
        ])

        first = window.tree.topLevelItem(0).child(0).child(0)
        first.setCheckState(0, Qt.CheckState.Checked)
        window.github = object()
        window.selected_repository = {"full_name": "gamooda/test", "default_branch": "main"}

        captured = {}

        def fake_confirm(title, message, callback, confirm_text):
            captured["title"] = title
            captured["message"] = message
            captured["callback"] = callback

        def fake_start(file_map, repository, branch, destination, allowed_file_paths):
            captured["file_map"] = file_map
            captured["allowed_file_paths"] = allowed_file_paths
            captured["destination"] = destination

        with tempfile.TemporaryDirectory() as directory:
            window.download_path = directory
            Path(directory, "one.lua").write_text("old", encoding="utf-8")
            window._show_confirm = fake_confirm
            window._start_download = fake_start
            window.download_selected()
            captured["callback"]()

        self.assertEqual(captured["file_map"], {"addons/example/one.lua": "one.lua"})
        self.assertIn("one.lua", captured["message"])
        self.assertNotIn("two.lua", captured["message"])
        self.assertEqual(
            set(captured["allowed_file_paths"]),
            {"addons/example/one.lua", "addons/example/two.lua"}
        )
        self.assertEqual(captured["destination"], directory)
        window.close()

    def test_download_page_has_no_gmod_specific_destination(self):
        window = MainWindow()
        self.assertTrue(window.download_path)
        self.assertTrue(Path(window.download_path).is_dir())
        self.assertEqual(window.pages.count(), 4)
        window.close()

    def test_out_of_order_repository_tree_responses_are_ignored(self):
        window = MainWindow()
        window.github = object()
        pending = []

        def capture_worker(task, on_success, on_failure, on_progress=None):
            pending.append((task, on_success, on_failure))

        window._run_async = capture_worker
        repository_a = {"full_name": "owner/repository-a", "default_branch": "main"}
        repository_b = {"full_name": "owner/repository-b", "default_branch": "main"}

        window.select_repository(repository_a)
        window.select_repository(repository_b)

        pending[1][1]([
            {"path": "addons", "type": "tree"},
            {"path": "addons/repository_b", "type": "tree"},
            {"path": "addons/repository_b/selected.lua", "type": "blob", "size": 20}
        ])
        pending[0][1]([
            {"path": "addons", "type": "tree"},
            {"path": "addons/repository_a", "type": "tree"},
            {"path": "addons/repository_a/old.lua", "type": "blob", "size": 30}
        ])

        self.assertEqual(window.selected_repository["full_name"], "owner/repository-b")
        self.assertEqual(
            set(window.tree_entry_map),
            {"addons/repository_b/selected.lua"}
        )
        self.assertEqual(window.repo_title.text(), "owner/repository-b")
        window.close()

if __name__ == "__main__":
    unittest.main()
