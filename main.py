import sys
from pathlib import Path

from PySide6.QtGui import QIcon
from PySide6.QtWidgets import QApplication

from git_updater.ui import MainWindow


def resource_path(relative_path):
    base = Path(getattr(sys, "_MEIPASS", Path(__file__).resolve().parent))
    return base / relative_path


def main():
    arguments = list(sys.argv)
    if "--restore-window" in arguments:
        arguments.remove("--restore-window")
    app = QApplication(arguments)
    app.setApplicationName("Git-Updater")
    app.setOrganizationName("Gamoda")
    app.setWindowIcon(QIcon(str(resource_path("assets/app.ico"))))
    app.setStyle("Fusion")
    window = MainWindow()
    window.show()
    return app.exec()


if __name__ == "__main__":
    sys.exit(main())
