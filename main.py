import sys

from PySide6.QtWidgets import QApplication

from git_updater.ui import MainWindow


def main():
    app = QApplication(sys.argv)
    app.setApplicationName("Git-Updater")
    app.setOrganizationName("Gamoda")
    app.setStyle("Fusion")
    window = MainWindow()
    window.show()
    return app.exec()


if __name__ == "__main__":
    sys.exit(main())
