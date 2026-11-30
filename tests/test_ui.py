import os
import tempfile
import unittest
from pathlib import Path

os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")

from PySide6.QtCore import Qt
from PySide6.QtWidgets import QApplication

from git_updater.icons import icon
from git_updater.ui import MainWindow


class DesktopInterfaceTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.app = QApplication.instance() or QApplication([])

    def test_application_svg_icons_render(self):
        for name in ("branch", "repo", "folder", "file", "download", "history", "settings", "github", "channels", "followers", "events", "copy"):
            self.assertFalse(icon(name).isNull(), name)

    def test_main_window_has_full_navigation(self):
        window = MainWindow()
        self.assertEqual(window.pages.count(), 3)
        self.assertEqual(len(window.nav_buttons), 3)
        self.assertEqual(window.windowTitle(), "Git-Updater")
        self.assertIsNotNone(window.welcome_overlay.parent())
        self.assertTrue(hasattr(window.title_bar, "search"))
        self.assertFalse(hasattr(window.title_bar, "status"))
        self.assertEqual(window.sidebar.minimumWidth(), 238)
        self.assertEqual(window.sidebar.maximumWidth(), 238)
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

    def test_saved_install_directory_is_reflected(self):
        window = MainWindow()
        with tempfile.TemporaryDirectory() as directory:
            window.addons_path = directory
            window._update_path_labels()
            self.assertEqual(window.sidebar_path.text(), directory)
            self.assertEqual(window.settings_path.text(), directory)
        window.close()


if __name__ == "__main__":
    unittest.main()
