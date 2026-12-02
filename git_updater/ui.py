import json
import math
import re
import subprocess
import sys
import time
from datetime import datetime
from pathlib import Path, PurePosixPath

from PySide6.QtCore import Qt, QSettings, QTimer, QSize, QThreadPool, QPoint, QRectF, QProcess, QDir, QStandardPaths, QStringListModel
from PySide6.QtGui import QColor, QIcon, QLinearGradient, QPainter, QPainterPath, QPixmap, QDesktopServices
from PySide6.QtCore import QUrl
from PySide6.QtWidgets import (
    QAbstractItemView,
    QApplication,
    QComboBox,
    QCompleter,
    QFileDialog,
    QFileSystemModel,
    QFrame,
    QHBoxLayout,
    QLabel,
    QLineEdit,
    QListWidget,
    QListWidgetItem,
    QMainWindow,
    QPushButton,
    QProgressBar,
    QScrollArea,
    QStackedWidget,
    QTreeWidget,
    QTreeWidgetItem,
    QTreeView,
    QVBoxLayout,
    QWidget
)

from git_updater.auth import GitHubAuth
from git_updater.github_api import GitHubAPI
from git_updater.icons import icon, pixmap
from git_updater.downloader import build_download_mapping, download_files
from git_updater.tracking import folder_snapshot, compare_snapshots, tracked_remote_paths, local_folder_snapshot, compare_local_to_remote
from git_updater.workers import Worker
from git_updater.updater import check_latest_release, download_update, launch_update
from git_updater import APP_NAME, APP_VERSION, REPOSITORY_URL


STYLE = """
QMainWindow {
    background: #0d1117;
    color: #e6edf3;
    font-family: "Segoe UI";
    font-size: 12px;
}
QWidget {
    color: #e6edf3;
    font-family: "Segoe UI";
    font-size: 12px;
}
QFrame#shell {
    background: #0d1117;
    border: 1px solid #30363d;
}
QFrame#titleBar {
    background: #010409;
    border: 0;
    border-bottom: 1px solid #30363d;
}
QLabel#brandIcon {
    background: #238636;
    border: 1px solid #2ea043;
    border-radius: 13px;
}
QLineEdit#titleSearch {
    color: #e6edf3;
    background: #161b22;
    border: 1px solid #30363d;
    border-radius: 7px;
    padding: 5px 10px;
}
QLineEdit#titleSearch:focus {
    border-color: #2f81f7;
}
QLabel#brandTitle {
    color: #f0f6fc;
    font-size: 14px;
    font-weight: 800;
}
QLabel#brandVersion {
    color: #6e7681;
    font-size: 9px;
    font-weight: 700;
}
QLabel#topStatus {
    color: #8b949e;
    background: #161b22;
    border: 1px solid #30363d;
    border-radius: 10px;
    padding: 5px 9px;
    font-size: 10px;
    font-weight: 700;
}
QLabel#topStatus[connected="true"] {
    color: #7ee787;
    border-color: #238636;
    background: #12251a;
}
QLabel#topUser {
    color: #c9d1d9;
    font-weight: 650;
}
QPushButton {
    background: #21262d;
    border: 1px solid #30363d;
    border-radius: 6px;
    color: #c9d1d9;
    padding: 7px 11px;
    min-height: 18px;
    font-weight: 600;
}
QPushButton:hover {
    background: #30363d;
    border-color: #484f58;
    color: #ffffff;
}
QPushButton:pressed {
    background: #161b22;
}
QPushButton:focus {
    outline: none;
    border-color: #58a6ff;
}
QPushButton#primaryButton {
    color: #ffffff;
    background: #238636;
    border: 1px solid #2ea043;
    font-weight: 750;
}
QPushButton#primaryButton:hover {
    background: #2ea043;
    border-color: #3fb950;
}
QPushButton#primaryButton:pressed {
    background: #196c2e;
}
QPushButton#primaryButton:disabled {
    color: #6e7681;
    background: #21262d;
    border-color: #30363d;
}
QPushButton#softButton {
    color: #c9d1d9;
    background: #21262d;
    border: 1px solid #30363d;
}
QPushButton#softButton:hover {
    color: #ffffff;
    background: #30363d;
    border-color: #484f58;
}
QPushButton#flatButton {
    color: #8b949e;
    background: transparent;
    border: 1px solid transparent;
}
QPushButton#flatButton:hover {
    color: #e6edf3;
    background: #21262d;
    border-color: #30363d;
}
QPushButton#navButton {
    text-align: left;
    background: transparent;
    border: 1px solid transparent;
    color: #8b949e;
    border-radius: 9px;
    padding: 10px 12px;
    min-height: 22px;
    font-weight: 650;
}
QPushButton#navButton:hover {
    color: #e6edf3;
    background: #161b22;
    border-color: #30363d;
}
QPushButton#navButton:checked {
    color: #7ee787;
    background: #12251a;
    border-color: #238636;
    border-left: 3px solid #2ea043;
}
QPushButton#windowControl, QPushButton#windowClose {
    color: #8b949e;
    background: transparent;
    border: 0;
    border-radius: 5px;
    padding: 0;
    min-height: 0;
}
QPushButton#windowControl:hover {
    color: #ffffff;
    background: #30363d;
}
QPushButton#windowClose:hover {
    color: #ffffff;
    background: #da3633;
}
QFrame#sidebar {
    background: #010409;
    border: 0;
    border-right: 1px solid #30363d;
}
QLabel#sidebarCaption {
    color: #6e7681;
    font-size: 9px;
    font-weight: 800;
    letter-spacing: 1px;
}
QLabel#sidebarVersion {
    color: #484f58;
    font-size: 9px;
}
QFrame#sidebarAccount {
    background: #0d1117;
    border: 1px solid #30363d;
    border-radius: 8px;
}
QLabel#accountName {
    color: #e6edf3;
    font-size: 11px;
    font-weight: 750;
}
QLabel#accountDetail {
    color: #6e7681;
    font-size: 9px;
}
QLabel#accountDetail[connected="true"] {
    color: #3fb950;
}
QLabel#pageTitle {
    color: #f0f6fc;
    font-size: 20px;
    font-weight: 800;
}
QLabel#pageSubtitle {
    color: #8b949e;
    font-size: 11px;
}
QLabel#sectionTitle {
    color: #e6edf3;
    font-size: 12px;
    font-weight: 800;
}
QLabel#muted {
    color: #8b949e;
}
QLabel#tinyMuted {
    color: #6e7681;
    font-size: 9px;
}
QLabel#successText {
    color: #3fb950;
    font-weight: 700;
}
QLabel#errorText {
    color: #f85149;
    font-weight: 700;
}
QLabel#privateBadge {
    color: #e3b341;
    background: #2b2111;
    border: 1px solid #6e4b13;
    border-radius: 5px;
    padding: 2px 6px;
    font-size: 8px;
    font-weight: 800;
}
QLabel#publicBadge {
    color: #8b949e;
    background: #161b22;
    border: 1px solid #30363d;
    border-radius: 5px;
    padding: 2px 6px;
    font-size: 8px;
    font-weight: 800;
}
QLabel#greenBadge {
    color: #7ee787;
    background: #12251a;
    border: 1px solid #238636;
    border-radius: 5px;
    padding: 3px 7px;
    font-size: 9px;
    font-weight: 800;
}
QFrame#panel {
    background: #161b22;
    border: 1px solid #30363d;
    border-radius: 9px;
}
QFrame#panelHeader {
    background: transparent;
    border: 0;
    border-bottom: 1px solid #30363d;
}
QFrame#installBar {
    background: #161b22;
    border: 1px solid #30363d;
    border-radius: 9px;
}
QLineEdit {
    color: #e6edf3;
    background: #0d1117;
    border: 1px solid #30363d;
    border-radius: 6px;
    padding: 8px 9px;
    selection-background-color: #1f6feb;
}
QLineEdit:focus {
    border-color: #2f81f7;
}
QLineEdit:disabled {
    color: #6e7681;
    background: #161b22;
}
QListWidget {
    color: #c9d1d9;
    background: #0d1117;
    border: 1px solid #30363d;
    border-radius: 7px;
    padding: 4px;
    outline: none;
}
QListWidget::item {
    padding: 8px 7px;
    min-height: 43px;
    border-radius: 6px;
    border: 1px solid transparent;
}
QListWidget::item:hover:!selected {
    background: #161b22;
    border-color: #30363d;
}
QListWidget::item:selected {
    color: #e6edf3;
    background: #12251a;
    border-color: #238636;
}
QTreeWidget {
    color: #c9d1d9;
    background: #0d1117;
    alternate-background-color: #111820;
    border: 1px solid #30363d;
    border-radius: 7px;
    padding: 6px;
    outline: none;
}
QTreeWidget::item {
    height: 29px;
    border-radius: 4px;
}
QTreeWidget::item:hover {
    background: #161b22;
}
QTreeWidget::item:selected {
    color: #ffffff;
    background: #1f6feb33;
}
QHeaderView::section {
    background: #161b22;
    color: #6e7681;
    border: 0;
    border-bottom: 1px solid #30363d;
    padding: 8px;
    font-size: 9px;
    font-weight: 800;
}
QScrollBar:vertical {
    width: 7px;
    background: transparent;
    margin: 2px;
}
QScrollBar::handle:vertical {
    background: #30363d;
    border-radius: 3px;
    min-height: 28px;
}
QScrollBar::handle:vertical:hover {
    background: #484f58;
}
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {
    height: 0;
    border: 0;
}
QProgressBar {
    border: 1px solid #30363d;
    border-radius: 4px;
    background: #0d1117;
    height: 8px;
}
QProgressBar::chunk {
    background: #2ea043;
    border-radius: 3px;
}
QFrame#dialogCard {
    background: #161b22;
    border: 1px solid #30363d;
    border-radius: 12px;
}
QFrame#welcomeOverlay {
    background: rgba(1, 4, 9, 238);
    border: 0;
}
QFrame#welcomeCard {
    background: #161b22;
    border: 1px solid #3fb950;
    border-radius: 14px;
}
QLabel#welcomeTitle {
    color: #f0f6fc;
    font-size: 21px;
    font-weight: 850;
}
QLabel#welcomeText {
    color: #8b949e;
    font-size: 11px;
}
QLabel#stepNumber {
    color: #7ee787;
    background: #12251a;
    border: 1px solid #238636;
    border-radius: 7px;
    font-size: 10px;
    font-weight: 850;
}
QFrame#setupTile {
    background: #0d1117;
    border: 1px solid #30363d;
    border-radius: 9px;
}
QLabel#setupTitle {
    color: #e6edf3;
    font-size: 12px;
    font-weight: 800;
}
QLabel#setupDetail {
    color: #8b949e;
    font-size: 10px;
}
QFrame#folderBrowserPanel {
    background: transparent;
    border: 0;
}
QTreeView#folderTree {
    color: #c9d1d9;
    background: #0d1117;
    border: 1px solid #30363d;
    border-radius: 7px;
    padding: 5px;
    outline: none;
}
QTreeView#folderTree::item {
    height: 25px;
}
QTreeView#folderTree::item:hover {
    background: #161b22;
}
QTreeView#folderTree::item:selected {
    color: #ffffff;
    background: #1f6feb33;
}
QComboBox#folderDrive {
    color: #e6edf3;
    background: #0d1117;
    border: 1px solid #30363d;
    border-radius: 6px;
    padding: 5px 8px;
}
QFrame#loginCard {
    background: #161b22;
    border: 1px solid #238636;
    border-radius: 13px;
}
QLabel#loginCode {
    color: #7ee787;
    background: #0d1117;
    border: 1px solid #30363d;
    border-radius: 9px;
    font-family: "Consolas";
    font-size: 25px;
    font-weight: 800;
    letter-spacing: 3px;
}
QFrame#modalOverlay {
    background: rgba(1, 4, 9, 232);
    border: 0;
}
QFrame#modalCard {
    background: #161b22;
    border: 1px solid #3fb950;
    border-radius: 13px;
}
QLabel#modalTitle {
    color: #f0f6fc;
    font-size: 19px;
    font-weight: 850;
}
QLabel#modalMessage {
    color: #c9d1d9;
    font-size: 12px;
}
QLabel#modalCode {
    color: #7ee787;
    background: #0d1117;
    border: 1px solid #30363d;
    border-radius: 9px;
    font-family: "Consolas";
    font-size: 25px;
    font-weight: 850;
    letter-spacing: 3px;
    padding: 8px;
}
QLabel#modalStatus {
    color: #8b949e;
    font-size: 10px;
}
QLabel#modalStep {
    color: #7ee787;
    font-size: 10px;
    font-weight: 800;
}
QPushButton#updateButton {
    color: #ffffff;
    background: #238636;
    border: 1px solid #2ea043;
    border-radius: 7px;
    padding: 4px 10px;
    font-weight: 800;
}
QPushButton#updateButton:hover {
    background: #2ea043;
}
QTreeWidget::indicator {
    width: 15px;
    height: 15px;
    border: 1px solid #6e7681;
    border-radius: 4px;
    background: #0d1117;
}
QTreeWidget::indicator:checked {
    background: #238636;
    border-color: #3fb950;
}
QTreeWidget::indicator:indeterminate {
    background: #2b2111;
    border-color: #d29922;
}
QFrame#tutorialCard {
    background: #161b22;
    border: 1px solid #238636;
    border-radius: 12px;
}
QLabel#tutorialStep {
    color: #7ee787;
    font-size: 10px;
    font-weight: 800;
}
QLabel#tutorialTitle {
    color: #f0f6fc;
    font-size: 18px;
    font-weight: 850;
}
QLabel#tutorialDescription {
    color: #8b949e;
    font-size: 11px;
}
QComboBox#gmodCombo {
    color: #e6edf3;
    background: #0d1117;
    border: 1px solid #3d444d;
    border-radius: 7px;
    padding: 6px 32px 6px 10px;
    min-height: 25px;
}
QComboBox#gmodCombo:hover, QComboBox#gmodCombo:focus {
    border-color: #58a6ff;
}
QComboBox#gmodCombo::drop-down {
    subcontrol-origin: padding;
    subcontrol-position: top right;
    width: 29px;
    border-left: 1px solid #30363d;
    border-top-right-radius: 6px;
    border-bottom-right-radius: 6px;
    background: #161b22;
}
QComboBox#gmodCombo QAbstractItemView {
    color: #e6edf3;
    background: #161b22;
    border: 1px solid #3d444d;
    selection-background-color: #214d36;
    selection-color: #ffffff;
    outline: none;
    padding: 5px;
}
QPushButton#gameLaunchButton {
    color: #ffffff;
    background: #238636;
    border: 1px solid #2ea043;
    border-radius: 8px;
    padding: 10px 18px;
    font-weight: 850;
    letter-spacing: 0.5px;
}
QPushButton#gameLaunchButton:hover:!disabled {
    background: #2ea043;
    border-color: #3fb950;
}
QPushButton#gameLaunchButton:pressed:!disabled {
    background: #196c2e;
}
QPushButton#gameLaunchButton:disabled {
    color: #8b949e;
    background: #21262d;
    border-color: #30363d;
}
QFrame#loadingOverlay {
    background: rgba(1, 4, 9, 208);
    border: 0;
}
QFrame#loadingCard {
    background: #161b22;
    border: 1px solid #238636;
    border-radius: 12px;
}
QLabel#loadingTitle {
    color: #f0f6fc;
    font-size: 15px;
    font-weight: 800;
}
QLabel#loadingDetail {
    color: #8b949e;
    font-size: 11px;
}
"""


def label(text="", name=None, wrap=False):
    widget = QLabel(text)
    if name:
        widget.setObjectName(name)
    widget.setWordWrap(wrap)
    return widget


def button(text="", name="softButton", icon_name=None, color="#c9d1d9", icon_size=16):
    widget = QPushButton(text)
    widget.setObjectName(name)
    widget.setCursor(Qt.CursorShape.PointingHandCursor)
    widget.setFocusPolicy(Qt.FocusPolicy.NoFocus)
    if icon_name:
        widget.setIcon(icon(icon_name, color, icon_size))
        widget.setIconSize(QSize(icon_size, icon_size))
    return widget


def avatar_pixmap(data, size=34):
    source = QPixmap()
    if data:
        source.loadFromData(data)
    if source.isNull():
        source = QPixmap(size, size)
        source.fill(QColor("#21262d"))
        painter = QPainter(source)
        painter.setPen(QColor("#7ee787"))
        painter.drawText(source.rect(), Qt.AlignmentFlag.AlignCenter, "G")
        painter.end()
    source = source.scaled(size, size, Qt.AspectRatioMode.KeepAspectRatioByExpanding, Qt.TransformationMode.SmoothTransformation)
    result = QPixmap(size, size)
    result.fill(Qt.GlobalColor.transparent)
    painter = QPainter(result)
    painter.setRenderHint(QPainter.RenderHint.Antialiasing)
    path = QPainterPath()
    path.addEllipse(0, 0, size, size)
    painter.setClipPath(path)
    painter.drawPixmap(0, 0, source)
    painter.end()
    return result


def human_size(value):
    try:
        size = float(value or 0)
    except (TypeError, ValueError):
        return "—"
    for unit in ("Б", "КБ", "МБ", "ГБ"):
        if size < 1024 or unit == "ГБ":
            return f"{size:.0f} {unit}" if unit == "Б" else f"{size:.1f} {unit}"
        size /= 1024
    return "—"


class SmoothLoadingBar(QProgressBar):
    def __init__(self, parent=None):
        super().__init__(parent)
        self._phase = 0.0
        self._active = False
        self._timer = QTimer(self)
        self._timer.setInterval(16)
        self._timer.timeout.connect(self._tick)
        self.setRange(0, 100)
        self.setValue(0)
        self.setTextVisible(False)
        self.setFixedHeight(7)

    def set_active(self, active):
        self._active = bool(active)
        if self._active:
            if not self._timer.isActive():
                self._timer.start()
        else:
            self._timer.stop()
        self.update()

    def _tick(self):
        self._phase = (self._phase + 0.035) % (math.pi * 2)
        self.update()

    def paintEvent(self, event):
        painter = QPainter(self)
        painter.setRenderHint(QPainter.RenderHint.Antialiasing)
        painter.setPen(Qt.PenStyle.NoPen)
        width = self.width()
        height = self.height()
        radius = height / 2
        painter.setBrush(QColor("#0d1117"))
        painter.drawRoundedRect(QRectF(0, 0, width, height), radius, radius)
        if self._active and width > 0:
            segment_width = min(width, max(58, int(width * 0.24)))
            travel = max(0, width - segment_width)
            position = (1 - math.cos(self._phase)) / 2
            x = travel * position
            gradient = QLinearGradient(x, 0, x + segment_width, 0)
            gradient.setColorAt(0, QColor(46, 160, 67, 30))
            gradient.setColorAt(0.5, QColor(63, 185, 80, 245))
            gradient.setColorAt(1, QColor(46, 160, 67, 30))
            painter.setBrush(gradient)
            painter.drawRoundedRect(QRectF(x, 0, segment_width, height), radius, radius)
        painter.end()


class TitleBar(QFrame):
    def __init__(self, window):
        super().__init__(window)
        self.window_ref = window
        self.drag_position = None
        self.setObjectName("titleBar")
        self.setFixedHeight(46)

        row = QHBoxLayout(self)
        row.setContentsMargins(14, 0, 8, 0)
        row.setSpacing(9)

        row.addStretch(1)

        self.update_button = button("Обновление", "updateButton", "download", "#ffffff", 14)
        self.update_button.setFixedHeight(29)
        self.update_button.hide()
        self.update_button.clicked.connect(window.open_update_panel)
        row.addWidget(self.update_button)

        self.minimize_button = button("", "windowControl", "minimize", "#8b949e", 15)
        self.minimize_button.setFixedSize(31, 29)
        self.minimize_button.clicked.connect(window.showMinimized)
        row.addWidget(self.minimize_button)

        self.maximize_button = button("", "windowControl", "maximize", "#8b949e", 14)
        self.maximize_button.setFixedSize(31, 29)
        self.maximize_button.clicked.connect(window.toggle_maximize)
        row.addWidget(self.maximize_button)

        self.close_button = button("", "windowClose", "close", "#8b949e", 15)
        self.close_button.setFixedSize(31, 29)
        self.close_button.clicked.connect(window.close)
        row.addWidget(self.close_button)

    def set_maximized(self, maximized):
        self.maximize_button.setIcon(icon("restore" if maximized else "maximize", "#8b949e", 14))

    def set_update_available(self, visible, version=""):
        self.update_button.setVisible(bool(visible))
        if version:
            self.update_button.setText("Доступно v" + str(version))

    def mousePressEvent(self, event):
        if event.button() == Qt.MouseButton.LeftButton:
            self.drag_position = event.globalPosition().toPoint() - self.window_ref.frameGeometry().topLeft()
            event.accept()

    def mouseMoveEvent(self, event):
        if self.drag_position is not None and event.buttons() & Qt.MouseButton.LeftButton and not self.window_ref.isMaximized():
            self.window_ref.move(event.globalPosition().toPoint() - self.drag_position)
            event.accept()

    def mouseReleaseEvent(self, event):
        self.drag_position = None

    def mouseDoubleClickEvent(self, event):
        if event.button() == Qt.MouseButton.LeftButton:
            self.window_ref.toggle_maximize()


class MainWindow(QMainWindow):
    def __init__(self):
        super().__init__()
        self.setObjectName("mainWindow")
        self.setWindowTitle(APP_NAME)
        self.setWindowFlags(Qt.WindowType.FramelessWindowHint | Qt.WindowType.Window)
        self.normal_window_size = QSize(1140, 760)
        self._normal_geometry = None
        self.setFixedSize(self.normal_window_size)
        self.setStyleSheet(STYLE)

        app = QApplication.instance()
        if app and not app.windowIcon().isNull():
            self.setWindowIcon(app.windowIcon())

        self.settings = QSettings("Gamoda", "Git-Updater")
        self.auth = GitHubAuth()
        self.github = None
        self.user_info = None
        self.avatar_data = b""
        self.repositories = []
        self.selected_repository = None
        self.tree_entries = []
        self.tree_entry_map = {}
        self.workers = []
        self.pool = QThreadPool(self)
        self.pool.setMaxThreadCount(5)
        self._tree_update = False
        self._tree_request_id = 0
        self._tutorial_pending = False
        self.download_path = ""
        self.gmod_addons_path = str(self.settings.value("gmod_addons_path", "", str) or "")
        self.gmod_executable = None
        self.game_launch_process = None
        self.game_launch_phase = "idle"
        self.game_launch_started_at = 0.0
        self.game_launch_url = ""
        self.game_process_name = ""
        self.game_process_names = []
        self.game_steam_seen_at = 0.0
        self.game_launch_attempts = 0
        self.game_launch_last_attempt = 0.0
        self._gmod_launch_max_attempts = 8
        self._gmod_launch_retry_interval = 22.0
        self._gmod_steam_stable_seconds = 8.0
        self._gmod_launch_timeout = 210.0
        self._gmod_poll_in_progress = False
        self._gmod_installation_request_id = 0
        self.game_state_timer = QTimer(self)
        self.game_state_timer.setInterval(2200)
        self.game_state_timer.timeout.connect(self._poll_gmod_state)
        self.folder_browser_mode = "download"
        self.pending_tracker = None
        self.tracked_addons = []
        self._watch_checks = set()
        self._watch_timer = QTimer(self)
        self._watch_timer.setInterval(300000)
        self._watch_timer.timeout.connect(self.check_tracked_updates)
        self.selected_files = set()
        self.selected_folders = set()
        self.login_process = None
        self.login_check_in_progress = False
        self.login_attempt_id = 0
        self.login_output = ""
        self.login_code = ""
        self.login_browser_opened = False
        self.tutorial_index = 0
        self.update_release = None
        self.update_file = ""
        self.update_phase = "idle"

        self.login_timer = QTimer(self)
        self.login_timer.setInterval(1200)
        self.login_timer.timeout.connect(self.check_login_status)

        self._build_ui()
        self._load_saved_path()
        if not self.gmod_addons_path and Path(self.download_path).name.casefold() == "addons":
            self.gmod_addons_path = self.download_path
            self.settings.setValue("gmod_addons_path", self.gmod_addons_path)
        self._refresh_gmod_installation()
        self._load_tracked_addons()
        self.initialize_auth()
        if getattr(sys, "frozen", False):
            QTimer.singleShot(1600, self.check_for_updates)

    def _build_ui(self):
        shell = QFrame()
        shell.setObjectName("shell")
        self.setCentralWidget(shell)

        outer = QVBoxLayout(shell)
        outer.setContentsMargins(1, 1, 1, 1)
        outer.setSpacing(0)

        self.title_bar = TitleBar(self)
        outer.addWidget(self.title_bar)

        self.content_area = QFrame(shell)
        self.content_area.setObjectName("contentArea")
        self.content_area.setFrameShape(QFrame.Shape.NoFrame)
        body = QHBoxLayout(self.content_area)
        body.setContentsMargins(0, 0, 0, 0)
        body.setSpacing(0)
        outer.addWidget(self.content_area, 1)

        self.sidebar = self._build_sidebar()
        body.addWidget(self.sidebar)

        self.pages = QStackedWidget()
        self.pages.setObjectName("pageStack")
        self.game_page = self._build_game_page()
        self.repo_page = self._build_repository_page()
        self.tracked_page = self._build_tracked_page()
        self.settings_page = self._build_settings_page()
        self.pages.addWidget(self.game_page)
        self.pages.addWidget(self.repo_page)
        self.pages.addWidget(self.tracked_page)
        self.pages.addWidget(self.settings_page)
        body.addWidget(self.pages, 1)
        self.navigate(0)

        self.welcome_overlay = self._build_welcome_overlay(self.content_area)
        self.welcome_overlay.setAttribute(Qt.WidgetAttribute.WA_StyledBackground, True)
        self.welcome_overlay.setGeometry(self.content_area.rect())
        self.welcome_overlay.hide()

        self.loading_overlay = self._build_loading_overlay(self.content_area)
        self.loading_overlay.setGeometry(self.content_area.rect())
        self.loading_overlay.hide()

        self.modal_overlay = self._build_modal_overlay(self.content_area)
        self.modal_overlay.setGeometry(self.content_area.rect())
        self.modal_overlay.hide()


    def _build_sidebar(self):
        sidebar = QFrame()
        sidebar.setObjectName("sidebar")
        sidebar.setFixedWidth(238)

        layout = QVBoxLayout(sidebar)
        layout.setContentsMargins(10, 12, 10, 12)
        layout.setSpacing(6)

        brand_icon = QLabel()
        brand_icon.setObjectName("brandIcon")
        brand_icon.setFixedSize(52, 52)
        brand_icon.setAlignment(Qt.AlignmentFlag.AlignCenter)
        brand_icon.setPixmap(pixmap("github", "#ffffff", 31))
        layout.addWidget(brand_icon, 0, Qt.AlignmentFlag.AlignHCenter)

        brand_title = label("GIT-UPDATER", "brandTitle")
        brand_title.setAlignment(Qt.AlignmentFlag.AlignCenter)
        layout.addWidget(brand_title)
        brand_subtitle = label("GITHUB DOWNLOADER", "brandVersion")
        brand_subtitle.setAlignment(Qt.AlignmentFlag.AlignCenter)
        layout.addWidget(brand_subtitle)
        layout.addSpacing(12)
        layout.addWidget(label("РАБОЧЕЕ ПРОСТРАНСТВО", "sidebarCaption"))

        self.nav_buttons = []
        nav_items = [
            ("Запустить GMod", "play", 0),
            ("Отслеживаемые аддоны", "folder-check", 2),
            ("Скачать из GitHub", "download", 1),
            ("Настройки", "settings", 3)
        ]

        for title, icon_name, index in nav_items:
            item = button(title, "navButton", icon_name, "#8b949e", 19)
            item.setCheckable(True)
            item.setFixedHeight(44)
            item.clicked.connect(lambda checked=False, value=index: self.navigate(value))
            layout.addWidget(item)
            self.nav_buttons.append(item)

        layout.addStretch(1)

        path_card = QFrame()
        path_card.setObjectName("panel")
        path_layout = QVBoxLayout(path_card)
        path_layout.setContentsMargins(10, 9, 10, 9)
        path_layout.setSpacing(5)
        path_layout.addWidget(label("ПАПКА ЗАГРУЗОК", "sidebarCaption"))

        self.sidebar_path = label("Путь не выбран", "tinyMuted", True)
        self.sidebar_path.setMaximumHeight(34)
        path_layout.addWidget(self.sidebar_path)

        change_path = button("Изменить", "flatButton", "folder", "#8b949e", 14)
        change_path.setFixedHeight(29)
        change_path.clicked.connect(self.choose_download_folder)
        path_layout.addWidget(change_path)
        layout.addWidget(path_card)

        account = QFrame()
        account.setObjectName("sidebarAccount")
        account_row = QHBoxLayout(account)
        account_row.setContentsMargins(7, 6, 7, 6)
        account_row.setSpacing(7)

        self.sidebar_avatar = QLabel()
        self.sidebar_avatar.setFixedSize(34, 34)
        self.sidebar_avatar.setPixmap(avatar_pixmap(b"", 34))
        account_row.addWidget(self.sidebar_avatar)

        account_text = QVBoxLayout()
        account_text.setSpacing(2)
        self.sidebar_username = label("Гость", "accountName")
        self.sidebar_account_detail = label("Не подключён", "accountDetail")
        self.sidebar_account_detail.setProperty("connected", False)
        account_text.addWidget(self.sidebar_username)
        account_text.addWidget(self.sidebar_account_detail)
        account_row.addLayout(account_text, 1)
        layout.addWidget(account)
        layout.addWidget(label(f"Git-Updater  v{APP_VERSION}", "sidebarVersion"), 0, Qt.AlignmentFlag.AlignCenter)
        return sidebar

    def _page_heading(self, title, subtitle):
        row = QVBoxLayout()
        row.setSpacing(4)
        row.addWidget(label(title, "pageTitle"))
        row.addWidget(label(subtitle, "pageSubtitle", True))
        return row

    def _build_repository_page(self):
        page = QWidget()
        layout = QVBoxLayout(page)
        layout.setContentsMargins(20, 17, 20, 17)
        layout.setSpacing(13)

        layout.addLayout(self._page_heading("Скачать из GitHub", "Выбирай любые файлы или папки из доступных репозиториев и сохраняй их на компьютер."))
        content = QHBoxLayout()
        content.setSpacing(12)

        repo_panel = QFrame()
        repo_panel.setObjectName("panel")
        repo_panel.setFixedWidth(302)
        repo_layout = QVBoxLayout(repo_panel)
        repo_layout.setContentsMargins(12, 12, 12, 12)
        repo_layout.setSpacing(9)

        top = QHBoxLayout()
        top.addWidget(label("РЕПОЗИТОРИИ", "sectionTitle"))
        top.addStretch(1)
        self.repo_count = label("0", "greenBadge")
        top.addWidget(self.repo_count)
        self.repo_refresh = button("", "flatButton", "refresh", "#8b949e", 16)
        self.repo_refresh.setFixedSize(30, 29)
        self.repo_refresh.setToolTip("Обновить список репозиториев")
        self.repo_refresh.clicked.connect(self.refresh_repositories)
        top.addWidget(self.repo_refresh)
        repo_layout.addLayout(top)

        self.repo_list = QListWidget()
        self.repo_list.setSelectionMode(QAbstractItemView.SelectionMode.SingleSelection)
        self.repo_list.currentRowChanged.connect(self.repository_row_changed)
        repo_layout.addWidget(self.repo_list, 1)

        repo_footer = QHBoxLayout()
        repo_footer.addWidget(label("Только доступные аккаунту проекты", "tinyMuted"))
        repo_layout.addLayout(repo_footer)

        content.addWidget(repo_panel)

        file_panel = QFrame()
        file_panel.setObjectName("panel")
        file_layout = QVBoxLayout(file_panel)
        file_layout.setContentsMargins(13, 12, 13, 12)
        file_layout.setSpacing(9)

        file_header = QHBoxLayout()
        repo_name_layout = QVBoxLayout()
        repo_name_layout.setSpacing(3)
        self.repo_title = label("Выбери репозиторий", "sectionTitle")
        self.repo_description = label("Структура выбранного проекта появится здесь.", "pageSubtitle", True)
        self.repo_description.setMaximumHeight(34)
        repo_name_layout.addWidget(self.repo_title)
        repo_name_layout.addWidget(self.repo_description)
        file_header.addLayout(repo_name_layout, 1)

        self.branch_badge = label("BRANCH —", "greenBadge")
        file_header.addWidget(self.branch_badge, 0, Qt.AlignmentFlag.AlignTop)
        self.open_repo_button = button("", "flatButton", "external", "#8b949e", 16)
        self.open_repo_button.setFixedSize(30, 29)
        self.open_repo_button.setToolTip("Открыть репозиторий на GitHub")
        self.open_repo_button.clicked.connect(self.open_selected_repository)
        file_header.addWidget(self.open_repo_button)
        file_layout.addLayout(file_header)

        toolbar = QHBoxLayout()
        self.tree_search = QLineEdit()
        self.tree_search.setPlaceholderText("Поиск файлов и папок...")
        self.tree_search.setClearButtonEnabled(True)
        self.tree_search.textChanged.connect(self.filter_tree)
        toolbar.addWidget(self.tree_search, 1)

        self.select_all_button = button("Выбрать всё", "flatButton", "check-all", "#8b949e", 14)
        self.select_all_button.clicked.connect(self.select_all_files)
        toolbar.addWidget(self.select_all_button)

        self.clear_selection_button = button("Сбросить", "flatButton", "close", "#8b949e", 14)
        self.clear_selection_button.clicked.connect(self.clear_selection)
        toolbar.addWidget(self.clear_selection_button)

        file_layout.addLayout(toolbar)

        self.tree = QTreeWidget()
        self.tree.setColumnCount(3)
        self.tree.setHeaderLabels(["ФАЙЛЫ И ПАПКИ", "ТИП", "РАЗМЕР"])
        self.tree.setColumnWidth(0, 420)
        self.tree.setColumnWidth(1, 75)
        self.tree.setColumnWidth(2, 75)
        self.tree.setAlternatingRowColors(True)
        self.tree.setUniformRowHeights(True)
        self.tree.itemChanged.connect(self.tree_item_changed)
        file_layout.addWidget(self.tree, 1)

        self.tree_empty = label("Выбери репозиторий слева, чтобы загрузить его структуру.", "muted", True)
        self.tree_empty.setAlignment(Qt.AlignmentFlag.AlignCenter)
        self.tree_empty.hide()

        content.addWidget(file_panel, 1)
        layout.addLayout(content, 1)

        install_bar = QFrame()
        install_bar.setObjectName("installBar")
        install_layout = QHBoxLayout(install_bar)
        install_layout.setContentsMargins(13, 9, 13, 9)
        install_layout.setSpacing(10)

        selection_text = QVBoxLayout()
        selection_text.setSpacing(2)
        self.selection_count = label("Файлы не выбраны", "sectionTitle")
        self.selection_detail = label("Отметь папку или отдельные файлы в дереве", "tinyMuted")
        selection_text.addWidget(self.selection_count)
        selection_text.addWidget(self.selection_detail)
        install_layout.addLayout(selection_text, 1)

        self.install_progress = QProgressBar()
        self.install_progress.setFixedWidth(150)
        self.install_progress.setTextVisible(False)
        self.install_progress.hide()
        install_layout.addWidget(self.install_progress)

        self.track_folder_button = button("Отслеживать папку", "softButton", "folder-check", "#c9d1d9", 15)
        self.track_folder_button.clicked.connect(self.track_selected_folder)
        self.track_folder_button.setEnabled(False)
        install_layout.addWidget(self.track_folder_button)

        self.install_button = button("Скачать выбранное", "primaryButton", "download", "#ffffff", 16)
        self.install_button.setMinimumWidth(190)
        self.install_button.clicked.connect(self.download_selected)
        self.install_button.setEnabled(False)
        install_layout.addWidget(self.install_button)

        layout.addWidget(install_bar)

        self.main_status = label("Подключи GitHub, чтобы загрузить список репозиториев.", "tinyMuted")
        layout.addWidget(self.main_status)
        return page

    def _build_tracked_page(self):
        page = QWidget()
        layout = QVBoxLayout(page)
        layout.setContentsMargins(20, 17, 20, 17)
        layout.setSpacing(13)
        layout.addLayout(self._page_heading(
            "Отслеживаемые аддоны",
            "Закрепи папку из репозитория. Git-Updater будет проверять её изменения и спрашивать разрешение перед обновлением.",
        ))

        panel = QFrame()
        panel.setObjectName("panel")
        box = QVBoxLayout(panel)
        box.setContentsMargins(13, 13, 13, 13)
        box.setSpacing(10)

        toolbar = QHBoxLayout()
        toolbar.addWidget(label("ЗАКРЕПЛЁННЫЕ ПАПКИ", "sectionTitle"))
        toolbar.addStretch(1)
        self.tracked_check_button = button("Проверить сейчас", "softButton", "refresh", "#c9d1d9", 14)
        self.tracked_check_button.clicked.connect(self.check_tracked_updates)
        toolbar.addWidget(self.tracked_check_button)
        self.tracked_update_button = button("Подтвердить обновление", "primaryButton", "download", "#ffffff", 14)
        self.tracked_update_button.setEnabled(False)
        self.tracked_update_button.clicked.connect(self.update_selected_tracker)
        toolbar.addWidget(self.tracked_update_button)
        self.tracked_remove_button = button("Открепить", "flatButton", "close", "#8b949e", 14)
        self.tracked_remove_button.setEnabled(False)
        self.tracked_remove_button.clicked.connect(self.remove_selected_tracker)
        toolbar.addWidget(self.tracked_remove_button)
        box.addLayout(toolbar)

        self.tracked_list = QListWidget()
        self.tracked_list.setSelectionMode(QAbstractItemView.SelectionMode.SingleSelection)
        self.tracked_list.currentRowChanged.connect(self._update_tracked_actions)
        box.addWidget(self.tracked_list, 1)

        self.tracked_status = label(
            "Пока нет отслеживаемых папок. Выбери папку в режиме скачивания и нажми «Отслеживать папку».",
            "tinyMuted",
            True,
        )
        box.addWidget(self.tracked_status)
        box.addWidget(label(
            "Проверка выполняется раз в 5 минут. Новые и изменённые файлы загружаются только после подтверждения. Удалённые в GitHub файлы автоматически не удаляются с компьютера.",
            "pageSubtitle",
            True,
        ))
        layout.addWidget(panel, 1)
        return page

    def _build_game_page(self):
        page = QWidget()
        layout = QVBoxLayout(page)
        layout.setContentsMargins(20, 17, 20, 17)
        layout.setSpacing(13)
        layout.addLayout(self._page_heading(
            "Запуск Garry's Mod",
            "Настрой параметры запуска и открывай карту сразу из Git-Updater.",
        ))

        install_panel = QFrame()
        install_panel.setObjectName("panel")
        install_layout = QVBoxLayout(install_panel)
        install_layout.setContentsMargins(14, 13, 14, 13)
        install_layout.setSpacing(8)
        install_layout.addWidget(label("ПАПКА ИГРЫ", "sectionTitle"))
        install_layout.addWidget(label(
            "Выбери именно папку addons внутри garrysmod. Приложение найдёт исполняемый файл игры уровнем выше.",
            "pageSubtitle",
            True,
        ))

        path_row = QHBoxLayout()
        self.game_addons_path_edit = QLineEdit()
        self.game_addons_path_edit.setReadOnly(True)
        self.game_addons_path_edit.setPlaceholderText("Путь к .../garrysmod/addons")
        path_row.addWidget(self.game_addons_path_edit, 1)
        self.game_choose_path_button = button("Выбрать addons", "softButton", "folder", "#c9d1d9", 14)
        self.game_choose_path_button.clicked.connect(self._choose_gmod_addons)
        path_row.addWidget(self.game_choose_path_button)
        install_layout.addLayout(path_row)

        self.game_install_status = label("Папка игры не выбрана.", "tinyMuted", True)
        install_layout.addWidget(self.game_install_status)
        layout.addWidget(install_panel)

        options_panel = QFrame()
        options_panel.setObjectName("panel")
        options_layout = QVBoxLayout(options_panel)
        options_layout.setContentsMargins(14, 13, 14, 13)
        options_layout.setSpacing(10)
        options_layout.addWidget(label("ПАРАМЕТРЫ ЗАПУСКА", "sectionTitle"))

        options_row = QHBoxLayout()
        mode_box = QVBoxLayout()
        mode_box.setSpacing(5)
        mode_box.addWidget(label("РЕЖИМ ОКНА", "tinyMuted"))
        self.game_mode_combo = QComboBox()
        self.game_mode_combo.setObjectName("gmodCombo")
        self.game_mode_combo.addItem("Полноэкранный", "fullscreen")
        self.game_mode_combo.addItem("Оконный", "windowed")
        mode_index = self.game_mode_combo.findData(str(self.settings.value("gmod_display_mode", "fullscreen", str)))
        self.game_mode_combo.setCurrentIndex(max(0, mode_index))
        mode_box.addWidget(self.game_mode_combo)
        options_row.addLayout(mode_box, 1)

        resolution_box = QVBoxLayout()
        resolution_box.setSpacing(5)
        resolution_box.addWidget(label("РАЗРЕШЕНИЕ", "tinyMuted"))
        self.game_resolution_combo = QComboBox()
        self.game_resolution_combo.setObjectName("gmodCombo")
        self.game_resolution_combo.addItem("Автоматически", "")
        for value in ("1280x720", "1366x768", "1600x900", "1920x1080", "2560x1440"):
            width, height = value.split("x")
            self.game_resolution_combo.addItem(f"{width} × {height}", value)
        resolution_index = self.game_resolution_combo.findData(str(self.settings.value("gmod_resolution", "", str)))
        self.game_resolution_combo.setCurrentIndex(max(0, resolution_index))
        resolution_box.addWidget(self.game_resolution_combo)
        options_row.addLayout(resolution_box, 1)
        options_layout.addLayout(options_row)

        map_box = QVBoxLayout()
        map_box.setSpacing(5)
        map_box.addWidget(label("КАРТА", "tinyMuted"))
        self.game_map_edit = QLineEdit()
        self.game_map_edit.setObjectName("gmodMapEdit")
        self.game_map_edit.setPlaceholderText("Начни вводить название карты...")
        self.game_map_edit.setText(str(self.settings.value("gmod_map", "gm_construct", str) or "gm_construct"))
        map_box.addWidget(self.game_map_edit)
        self.game_map_hint = label("Список .bsp появится после выбора папки addons.", "tinyMuted")
        map_box.addWidget(self.game_map_hint)
        self.game_map_completer = QCompleter([], self)
        self.game_map_completer.setCaseSensitivity(Qt.CaseSensitivity.CaseInsensitive)
        self.game_map_completer.setFilterMode(Qt.MatchFlag.MatchStartsWith)
        self.game_map_completer.setCompletionMode(QCompleter.CompletionMode.PopupCompletion)
        self.game_map_completer.popup().setObjectName("gmodMapSuggestions")
        self.game_map_completer.popup().setStyleSheet(
            "QAbstractItemView { color: #e6edf3; background: #161b22; border: 1px solid #3d444d; "
            "selection-background-color: #214d36; selection-color: #ffffff; padding: 5px; outline: none; }"
        )
        self.game_map_edit.setCompleter(self.game_map_completer)
        options_layout.addLayout(map_box)

        layout.addWidget(options_panel)

        steam_note = label(
            "Если Steam закрыт, сначала откроется клиент, затем запустится Garry's Mod. Во время запуска кнопка блокируется; при обнаружении уже работающей игры повторный запуск запрещён.",
            "pageSubtitle",
            True,
        )
        layout.addWidget(steam_note)

        actions = QHBoxLayout()
        actions.addStretch(1)
        self.game_launch_button = button("ЗАПУСТИТЬ GARRY'S MOD", "gameLaunchButton")
        self.game_launch_button.setMinimumWidth(265)
        self.game_launch_button.setMinimumHeight(44)
        self.game_launch_button.clicked.connect(self._launch_gmod)
        self.game_launch_button.setEnabled(False)
        actions.addWidget(self.game_launch_button)
        layout.addLayout(actions)

        self.game_status_label = label("Сначала укажи папку addons установленной игры.", "tinyMuted", True)
        layout.addWidget(self.game_status_label)
        layout.addStretch(1)

        self.game_map_edit.textChanged.connect(self._save_gmod_preferences)
        self.game_mode_combo.currentIndexChanged.connect(self._save_gmod_preferences)
        self.game_resolution_combo.currentIndexChanged.connect(self._save_gmod_preferences)
        return page

    def _build_settings_page(self):
        page = QWidget()
        layout = QVBoxLayout(page)
        layout.setContentsMargins(20, 17, 20, 17)
        layout.setSpacing(14)
        layout.addLayout(self._page_heading("Настройки", "Основные параметры Git-Updater."))

        path_panel = QFrame()
        path_panel.setObjectName("panel")
        path_layout = QVBoxLayout(path_panel)
        path_layout.setContentsMargins(15, 14, 15, 14)
        path_layout.setSpacing(9)
        path_layout.addWidget(label("ПАПКА ЗАГРУЗОК", "sectionTitle"))
        path_layout.addWidget(label("Папка, в которую сохраняются выбранные файлы и папки из GitHub.", "pageSubtitle", True))

        self.settings_path = QLineEdit()
        self.settings_path.setReadOnly(True)
        path_layout.addWidget(self.settings_path)

        path_actions = QHBoxLayout()
        path_actions.addStretch(1)
        choose = button("Выбрать папку", "softButton", "folder", "#c9d1d9", 15)
        choose.clicked.connect(self.choose_download_folder)
        path_actions.addWidget(choose)
        path_layout.addLayout(path_actions)
        layout.addWidget(path_panel)

        auth_panel = QFrame()
        auth_panel.setObjectName("panel")
        auth_layout = QVBoxLayout(auth_panel)
        auth_layout.setContentsMargins(15, 14, 15, 14)
        auth_layout.setSpacing(9)
        auth_layout.addWidget(label("АККАУНТ GITHUB", "sectionTitle"))
        auth_layout.addWidget(label("Авторизация выполняется официальным GitHub CLI через браузер. Учётные данные хранятся CLI, а не в настройках Git-Updater.", "pageSubtitle", True))

        self.settings_account = label("Не подключён", "muted")
        auth_layout.addWidget(self.settings_account)
        auth_actions = QHBoxLayout()
        auth_actions.addStretch(1)
        self.settings_login_button = button("Подключить GitHub", "primaryButton", "login", "#ffffff", 15)
        self.settings_login_button.clicked.connect(self.start_login)
        auth_actions.addWidget(self.settings_login_button)
        self.settings_logout_button = button("Отключить", "flatButton", "logout", "#8b949e", 15)
        self.settings_logout_button.clicked.connect(self.disconnect_github)
        auth_actions.addWidget(self.settings_logout_button)
        auth_layout.addLayout(auth_actions)
        layout.addWidget(auth_panel)

        update_panel = QFrame()
        update_panel.setObjectName("panel")
        update_layout = QVBoxLayout(update_panel)
        update_layout.setContentsMargins(15, 14, 15, 14)
        update_layout.setSpacing(9)
        update_layout.addWidget(label("ОБНОВЛЕНИЕ ПРИЛОЖЕНИЯ", "sectionTitle"))
        self.update_version_label = label("Установлена версия v" + APP_VERSION, "pageSubtitle")
        update_layout.addWidget(self.update_version_label)
        self.update_status_label = label("Проверяй обновления GitHub одной кнопкой.", "muted", True)
        update_layout.addWidget(self.update_status_label)
        self.update_progress = QProgressBar()
        self.update_progress.setRange(0, 100)
        self.update_progress.setValue(0)
        self.update_progress.setTextVisible(False)
        self.update_progress.hide()
        update_layout.addWidget(self.update_progress)
        self.update_detail_label = label("", "tinyMuted", True)
        self.update_layout_detail = update_layout
        update_layout.addWidget(self.update_detail_label)
        update_actions = QHBoxLayout()
        update_actions.addStretch(1)
        self.update_check_button = button("Проверить обновления", "softButton", "refresh", "#c9d1d9", 15)
        self.update_check_button.clicked.connect(self.check_for_updates)
        update_actions.addWidget(self.update_check_button)
        self.update_action_button = button("Скачать обновление", "primaryButton", "download", "#ffffff", 15)
        self.update_action_button.setEnabled(False)
        self.update_action_button.clicked.connect(self.run_update_action)
        update_actions.addWidget(self.update_action_button)
        update_layout.addLayout(update_actions)
        layout.addWidget(update_panel)
        layout.addStretch(1)
        return page

    def _build_modal_overlay(self, parent):
        overlay = QFrame(parent)
        overlay.setObjectName("modalOverlay")
        outer = QVBoxLayout(overlay)
        outer.setContentsMargins(18, 18, 18, 18)
        outer.addStretch(1)

        row = QHBoxLayout()
        row.addStretch(1)

        card = QFrame()
        card.setObjectName("modalCard")
        card.setMaximumWidth(590)
        card.setMinimumWidth(440)
        box = QVBoxLayout(card)
        box.setContentsMargins(25, 23, 25, 21)
        box.setSpacing(12)

        self.modal_title_label = label("", "modalTitle")
        self.modal_title_label.setAlignment(Qt.AlignmentFlag.AlignCenter)
        box.addWidget(self.modal_title_label)

        self.modal_message_label = label("", "modalMessage", True)
        self.modal_message_label.setAlignment(Qt.AlignmentFlag.AlignCenter)
        box.addWidget(self.modal_message_label)

        self.modal_step_label = label("", "modalStep")
        self.modal_step_label.setAlignment(Qt.AlignmentFlag.AlignCenter)
        self.modal_step_label.hide()
        box.addWidget(self.modal_step_label)

        self.modal_code_label = label("ОЖИДАНИЕ КОДА", "modalCode")
        self.modal_code_label.setAlignment(Qt.AlignmentFlag.AlignCenter)
        self.modal_code_label.setMinimumHeight(64)
        self.modal_code_label.hide()
        box.addWidget(self.modal_code_label)

        self.modal_status_label = label("", "modalStatus", True)
        self.modal_status_label.setAlignment(Qt.AlignmentFlag.AlignCenter)
        self.modal_status_label.hide()
        box.addWidget(self.modal_status_label)

        self.folder_browser_panel = QFrame()
        self.folder_browser_panel.setObjectName("folderBrowserPanel")
        folder_layout = QVBoxLayout(self.folder_browser_panel)
        folder_layout.setContentsMargins(0, 0, 0, 0)
        folder_layout.setSpacing(8)

        drive_row = QHBoxLayout()
        drive_row.setSpacing(8)
        self.folder_drive_combo = QComboBox()
        self.folder_drive_combo.setObjectName("folderDrive")
        self.folder_drive_combo.setFixedHeight(31)
        self.folder_drive_combo.currentIndexChanged.connect(self._folder_drive_changed)
        drive_row.addWidget(self.folder_drive_combo, 1)
        self.folder_up_button = button("Вверх", "softButton", "chevron", "#c9d1d9", 14)
        self.folder_up_button.setFixedHeight(31)
        self.folder_up_button.clicked.connect(self._folder_go_up)
        drive_row.addWidget(self.folder_up_button)
        folder_layout.addLayout(drive_row)

        self.folder_path_edit = QLineEdit()
        self.folder_path_edit.setPlaceholderText("Путь к папке")
        folder_layout.addWidget(self.folder_path_edit)

        self.folder_model = QFileSystemModel(self)
        self.folder_model.setFilter(
            QDir.Filter.AllDirs
            | QDir.Filter.Dirs
            | QDir.Filter.NoDotAndDotDot
        )
        self.folder_model.setReadOnly(True)

        self.folder_tree = QTreeView()
        self.folder_tree.setObjectName("folderTree")
        self.folder_tree.setModel(self.folder_model)
        self.folder_tree.setHeaderHidden(True)
        self.folder_tree.setSortingEnabled(True)
        self.folder_tree.sortByColumn(0, Qt.SortOrder.AscendingOrder)
        self.folder_tree.setMinimumHeight(250)
        self.folder_tree.setMaximumHeight(340)
        self.folder_tree.setColumnHidden(1, True)
        self.folder_tree.setColumnHidden(2, True)
        self.folder_tree.setColumnHidden(3, True)
        self.folder_tree.clicked.connect(self._folder_tree_clicked)
        self.folder_tree.doubleClicked.connect(self._folder_tree_double_clicked)
        folder_layout.addWidget(self.folder_tree)

        self.folder_browser_status = label("Выбери папку.", "tinyMuted", True)
        folder_layout.addWidget(self.folder_browser_status)
        self.folder_browser_panel.hide()
        box.addWidget(self.folder_browser_panel)

        self.modal_actions = QHBoxLayout()
        self.modal_actions.setSpacing(8)
        box.addLayout(self.modal_actions)

        row.addWidget(card, 1)
        row.addStretch(1)
        outer.addLayout(row)
        outer.addStretch(1)
        overlay.setGeometry(parent.rect())
        return overlay

    def _clear_modal_actions(self):
        while self.modal_actions.count():
            item = self.modal_actions.takeAt(0)
            widget = item.widget()
            if widget is not None:
                widget.deleteLater()

    def _show_modal(self, title, message, actions):
        self._clear_modal_actions()
        self.folder_browser_panel.hide()
        self.modal_title_label.setText(str(title or ""))
        self.modal_message_label.setText(str(message or ""))
        self.modal_step_label.hide()
        self.modal_code_label.hide()
        self.modal_status_label.hide()
        for title_text, callback, style_name, icon_name in actions:
            item = button(title_text, style_name, icon_name, "#ffffff" if style_name == "primaryButton" else "#c9d1d9", 15)
            item.setMinimumHeight(36)
            item.clicked.connect(lambda checked=False, action=callback: action())
            self.modal_actions.addWidget(item)
        self.modal_overlay.setGeometry(self.content_area.rect())
        self.modal_overlay.show()
        self.modal_overlay.raise_()

    def _hide_modal(self):
        self.modal_overlay.hide()

    def _show_notice(self, title, message):
        self._show_modal(
            title,
            message,
            [("Понятно", self._hide_modal, "primaryButton", "check")],
        )

    def _show_confirm(self, title, message, callback, confirm_text="Подтвердить"):
        def accept():
            self._hide_modal()
            callback()
        self._show_modal(
            title,
            message,
            [
                ("Отмена", self._hide_modal, "flatButton", "close"),
                (confirm_text, accept, "primaryButton", "check"),
            ],
        )

    def _build_loading_overlay(self, parent):
        overlay = QFrame(parent)
        overlay.setObjectName("loadingOverlay")
        outer = QVBoxLayout(overlay)
        outer.setContentsMargins(24, 24, 24, 24)
        outer.addStretch(1)
        row = QHBoxLayout()
        row.addStretch(1)
        card = QFrame()
        card.setObjectName("loadingCard")
        card.setFixedWidth(390)
        box = QVBoxLayout(card)
        box.setContentsMargins(22, 20, 22, 20)
        box.setSpacing(12)
        self.loading_title = label("ПОДКЛЮЧЕНИЕ GITHUB", "loadingTitle")
        self.loading_title.setAlignment(Qt.AlignmentFlag.AlignCenter)
        box.addWidget(self.loading_title)
        self.loading_detail = label("Проверяю сохранённую авторизацию...", "loadingDetail", True)
        self.loading_detail.setAlignment(Qt.AlignmentFlag.AlignCenter)
        box.addWidget(self.loading_detail)
        self.loading_progress = SmoothLoadingBar()
        box.addWidget(self.loading_progress)
        row.addWidget(card)
        row.addStretch(1)
        outer.addLayout(row)
        outer.addStretch(1)
        overlay.setGeometry(parent.rect())
        return overlay

    def _set_loading(self, visible, detail=""):
        if not hasattr(self, "loading_overlay"):
            return
        if detail:
            self.loading_detail.setText(detail)
        self.loading_overlay.setGeometry(self.content_area.rect())
        self.loading_overlay.setVisible(bool(visible))
        self.loading_progress.set_active(bool(visible))
        if visible:
            self.loading_overlay.raise_()

    def _build_welcome_overlay(self, parent):
        overlay = QFrame(parent)
        overlay.setObjectName("welcomeOverlay")
        outer = QVBoxLayout(overlay)
        outer.setContentsMargins(20, 20, 20, 20)
        outer.addStretch(1)

        row = QHBoxLayout()
        row.addStretch(1)

        card = QFrame()
        card.setObjectName("welcomeCard")
        card.setMaximumWidth(740)
        card.setMinimumWidth(650)
        box = QVBoxLayout(card)
        box.setContentsMargins(25, 22, 25, 22)
        box.setSpacing(12)

        title = label("Добро пожаловать в Git-Updater", "welcomeTitle")
        title.setAlignment(Qt.AlignmentFlag.AlignCenter)
        box.addWidget(title)
        subtitle = label("Подключи GitHub и выбери папку загрузок. Скачивай отдельные файлы или целые папки; нужные аддоны можно отслеживать.", "welcomeText", True)
        subtitle.setAlignment(Qt.AlignmentFlag.AlignCenter)
        box.addWidget(subtitle)

        tiles = QHBoxLayout()
        tiles.setSpacing(10)

        path_tile = QFrame()
        path_tile.setObjectName("setupTile")
        path_box = QVBoxLayout(path_tile)
        path_box.setContentsMargins(13, 12, 13, 12)
        path_box.setSpacing(7)
        path_title_row = QHBoxLayout()
        path_title_row.addWidget(label("01", "stepNumber"))
        path_title_row.addWidget(label("ПАПКА ЗАГРУЗОК", "setupTitle"))
        path_title_row.addStretch(1)
        path_box.addLayout(path_title_row)
        path_box.addWidget(label("Укажи папку, куда сохранять файлы. Приложение запомнит её.", "setupDetail", True))
        self.welcome_path_label = label("Папка загрузок не выбрана", "tinyMuted", True)
        self.welcome_path_label.setMinimumHeight(30)
        path_box.addWidget(self.welcome_path_label)
        self.welcome_path_button = button("Выбрать папку", "softButton", "folder", "#c9d1d9", 14)
        self.welcome_path_button.clicked.connect(self.choose_download_folder)
        path_box.addWidget(self.welcome_path_button)

        login_tile = QFrame()
        login_tile.setObjectName("setupTile")
        login_box = QVBoxLayout(login_tile)
        login_box.setContentsMargins(13, 12, 13, 12)
        login_box.setSpacing(7)
        login_title_row = QHBoxLayout()
        login_title_row.addWidget(label("02", "stepNumber"))
        login_title_row.addWidget(label("АККАУНТ GITHUB", "setupTitle"))
        login_title_row.addStretch(1)
        login_box.addLayout(login_title_row)
        login_box.addWidget(label("Вход откроется в браузере через GitHub CLI.", "setupDetail", True))
        self.welcome_account_label = label("Аккаунт не подключён", "tinyMuted", True)
        self.welcome_account_label.setMinimumHeight(30)
        login_box.addWidget(self.welcome_account_label)
        self.welcome_login_button = button("Подключить GitHub", "primaryButton", "github", "#ffffff", 15)
        self.welcome_login_button.clicked.connect(self.start_login)
        login_box.addWidget(self.welcome_login_button)

        tiles.addWidget(path_tile, 1)
        tiles.addWidget(login_tile, 1)
        box.addLayout(tiles)

        status_row = QHBoxLayout()
        self.welcome_status = label("Выбери папку и подключи GitHub, чтобы продолжить.", "tinyMuted", True)
        status_row.addWidget(self.welcome_status, 1)
        self.welcome_continue = button("Продолжить", "primaryButton", "chevron", "#ffffff", 16)
        self.welcome_continue.setEnabled(False)
        self.welcome_continue.clicked.connect(self.finish_setup)
        status_row.addWidget(self.welcome_continue)
        box.addLayout(status_row)

        row.addWidget(card)
        row.addStretch(1)
        outer.addLayout(row)
        outer.addStretch(1)
        overlay.setGeometry(parent.rect())
        return overlay

    def resizeEvent(self, event):
        super().resizeEvent(event)
        if hasattr(self, "content_area"):
            QTimer.singleShot(0, self._sync_overlay_geometry)

    def _sync_overlay_geometry(self):
        if not hasattr(self, "content_area"):
            return
        geometry = self.content_area.rect()
        for overlay_name in ("welcome_overlay", "loading_overlay", "modal_overlay"):
            overlay = getattr(self, overlay_name, None)
            if overlay is not None:
                overlay.setGeometry(geometry)

    def showEvent(self, event):
        super().showEvent(event)
        self._sync_overlay_geometry()
        self.title_bar.set_maximized(self.isMaximized())

    def toggle_maximize(self):
        if self.isMaximized():
            self.showNormal()
            self.setFixedSize(self.normal_window_size)
            if self._normal_geometry is not None and self._normal_geometry.isValid():
                self.setGeometry(self._normal_geometry)
        else:
            self._normal_geometry = self.geometry()
            self.setMinimumSize(980, 660)
            self.setMaximumSize(16777215, 16777215)
            self.showMaximized()
        self.title_bar.set_maximized(self.isMaximized())

    def navigate(self, index):
        self.pages.setCurrentIndex(index)
        for button_index, item in enumerate(self.nav_buttons):
            item.setChecked(button_index == index)
        if index == 2:
            self.refresh_tracked_list()
        if index == 3:
            self.settings_path.setText(self.download_path)
            if self.user_info:
                self.settings_account.setText(f"{self.user_info.get('login', '')} · Подключено")
            else:
                self.settings_account.setText("Не подключён")

    def _load_saved_path(self):
        path = self.settings.value("download_path", "", str)
        if path and Path(path).is_dir():
            self.download_path = str(Path(path).expanduser().resolve())
        else:
            default_path = QStandardPaths.writableLocation(QStandardPaths.StandardLocation.DownloadLocation)
            self.download_path = str(Path(default_path or (Path.home() / "Downloads")).expanduser())
            Path(self.download_path).mkdir(parents=True, exist_ok=True)
        self._update_path_labels()

    def _update_path_labels(self):
        display = self.download_path or "Папка загрузок не выбрана"
        self.sidebar_path.setText(display)
        self.welcome_path_label.setText(display)
        self.settings_path.setText(self.download_path)
        self._update_onboarding_state()
        self.update_selection_count()

    def _choose_gmod_addons(self):
        current = self.gmod_addons_path or self.download_path or str(Path.home())
        selected = QFileDialog.getExistingDirectory(
            self,
            "Выбери папку garrysmod/addons",
            current,
            QFileDialog.Option.ShowDirsOnly,
        )
        if not selected:
            return

        self.gmod_addons_path = str(Path(selected).expanduser().resolve())
        self.settings.setValue("gmod_addons_path", self.gmod_addons_path)
        self._refresh_gmod_installation()

    def _apply_gmod_maps(self, maps):
        self.game_map_completer.setModel(QStringListModel(maps, self.game_map_completer))
        self.game_map_hint.setText(
            f"Найдено карт: {len(maps)} · вводи название, например gm"
            if maps else "В garrysmod/maps пока не найдено файлов .bsp."
        )

    def _refresh_gmod_installation(self):
        self._gmod_installation_request_id += 1
        request_id = self._gmod_installation_request_id
        self.game_state_timer.stop()
        self.gmod_executable = None
        self.game_process_name = ""
        self.game_process_names = []
        self._set_gmod_idle()
        self.game_addons_path_edit.setText(self.gmod_addons_path)
        if not self.gmod_addons_path:
            self.game_install_status.setText("Папка игры не выбрана.")
            self._apply_gmod_maps([])
            return

        addons_path = self.gmod_addons_path
        self.game_install_status.setText("Проверяю установку и ищу карты...")
        self.game_launch_button.setEnabled(False)

        def task(progress):
            from git_updater.game_launcher import find_gmod_installation, find_gmod_maps, find_gmod_process_names, is_process_running

            try:
                game_root, executable = find_gmod_installation(addons_path)
            except (OSError, ValueError) as error:
                return {"error": str(error), "maps": []}

            try:
                maps = find_gmod_maps(addons_path)
            except (OSError, ValueError):
                maps = []

            process_names = find_gmod_process_names(game_root)
            running = is_process_running(process_names)
            return {
                "game_root": str(game_root),
                "executable": str(executable),
                "process_names": process_names,
                "maps": maps,
                "running": running,
            }

        self._run_async(
            task,
            lambda result: self._gmod_installation_loaded(request_id, result),
            lambda message: self._gmod_installation_failed(request_id, message),
        )

    def _gmod_installation_loaded(self, request_id, result):
        if request_id != self._gmod_installation_request_id:
            return

        self._apply_gmod_maps(result.get("maps", []))
        if result.get("error"):
            self.game_install_status.setText(result["error"])
            self._set_gmod_idle()
            return

        self.game_executable_root = Path(result["game_root"])
        self.gmod_executable = Path(result["executable"])
        self.game_process_name = self.gmod_executable.name
        self.game_process_names = list(result.get("process_names") or [self.game_process_name])
        self.game_install_status.setText(
            f"Найдена игра: {self.gmod_executable.name} · {self.game_executable_root}"
        )
        if result.get("running"):
            self._set_gmod_running()
        else:
            self._set_gmod_idle()

    def _gmod_installation_failed(self, request_id, message):
        if request_id != self._gmod_installation_request_id:
            return
        self.gmod_executable = None
        self.game_process_name = ""
        self.game_process_names = []
        self._apply_gmod_maps([])
        self.game_install_status.setText(f"Ошибка проверки установки: {message}")
        self._set_gmod_idle()

    def _set_gmod_idle(self):
        self.game_launch_phase = "idle"
        self.game_launch_button.setText("ЗАПУСТИТЬ GARRY'S MOD")
        self.game_launch_button.setEnabled(self.gmod_executable is not None)
        self.game_launch_button.setProperty("gameState", "idle")
        self.game_launch_button.style().unpolish(self.game_launch_button)
        self.game_launch_button.style().polish(self.game_launch_button)
        if self.gmod_executable:
            self.game_state_timer.start()
        else:
            self.game_state_timer.stop()

    def _set_gmod_checking(self):
        self.game_launch_phase = "checking"
        self.game_state_timer.stop()
        self.game_launch_button.setText("ПОДГОТОВКА ЗАПУСКА...")
        self.game_launch_button.setEnabled(False)
        self.game_launch_button.setProperty("gameState", "waiting")
        self.game_launch_button.style().unpolish(self.game_launch_button)
        self.game_launch_button.style().polish(self.game_launch_button)
        self.game_status_label.setText("Проверяю состояние игры и подготавливаю запуск...")

    def _set_gmod_waiting_steam(self):
        self.game_launch_phase = "waiting_steam"
        self.game_launch_started_at = time.monotonic()
        self.game_steam_seen_at = 0.0
        self.game_launch_attempts = 0
        self.game_launch_last_attempt = 0.0
        self.game_launch_button.setText("ЗАПУСКАЕТСЯ STEAM...")
        self.game_launch_button.setEnabled(False)
        self.game_launch_button.setProperty("gameState", "waiting")
        self.game_launch_button.style().unpolish(self.game_launch_button)
        self.game_launch_button.style().polish(self.game_launch_button)
        self.game_status_label.setText("Ожидаю полной загрузки Steam. Подтверди лицензионное соглашение или вход, если клиент их покажет. Команда запуска будет отправлена автоматически.")
        self.game_state_timer.start()

    def _set_gmod_waiting_game(self):
        if self.game_launch_phase != "waiting_game":
            self.game_launch_started_at = time.monotonic()
        self.game_launch_phase = "waiting_game"
        self.game_launch_button.setText("ЗАПУСКАЕТСЯ GARRY'S MOD...")
        self.game_launch_button.setEnabled(False)
        self.game_launch_button.setProperty("gameState", "waiting")
        self.game_launch_button.style().unpolish(self.game_launch_button)
        self.game_launch_button.style().polish(self.game_launch_button)
        self.game_status_label.setText("Steam получил команду. Проверяю появление процесса Garry's Mod...")
        self.game_state_timer.start()

    def _set_gmod_running(self):
        self.game_launch_phase = "running"
        self.game_launch_button.setText("GARRY'S MOD УЖЕ ЗАПУЩЕН")
        self.game_launch_button.setEnabled(False)
        self.game_launch_button.setProperty("gameState", "running")
        self.game_launch_button.style().unpolish(self.game_launch_button)
        self.game_launch_button.style().polish(self.game_launch_button)
        self.game_status_label.setText("Игра запущена. Повторный запуск заблокирован.")
        self.game_state_timer.start()

    def _reset_gmod_launch(self, message):
        self.game_state_timer.stop()
        self.game_launch_url = ""
        self.game_launch_process = None
        self.game_steam_seen_at = 0.0
        self.game_launch_attempts = 0
        self.game_launch_last_attempt = 0.0
        self._set_gmod_idle()
        self.game_status_label.setText(message)

    def _start_gmod_from_steam(self):
        if self.game_launch_phase not in ("waiting_steam", "waiting_game"):
            return

        now = time.monotonic()
        if self.game_launch_last_attempt and now - self.game_launch_last_attempt < self._gmod_launch_retry_interval:
            return

        self.game_launch_last_attempt = now
        if not QDesktopServices.openUrl(QUrl(self.game_launch_url)):
            self.game_status_label.setText("Steam пока не принял команду. Повторю передачу автоматически...")
            return

        self.game_launch_attempts += 1
        self._set_gmod_waiting_game()
        self.game_status_label.setText(
            f"Команда передана Steam ({self.game_launch_attempts}/{self._gmod_launch_max_attempts}). "
            "Ожидаю процесс игры. При первом запуске подтверди соглашение Steam, если оно появится."
        )

    def _poll_gmod_state(self):
        from git_updater.game_launcher import is_process_running

        phase = self.game_launch_phase
        if phase == "waiting_steam":
            process_names = "steam.exe"
        elif phase in ("waiting_game", "running", "idle"):
            process_names = self.game_process_names or ([self.game_process_name] if self.game_process_name else [])
        else:
            return

        if not process_names or self._gmod_poll_in_progress:
            return

        self._gmod_poll_in_progress = True

        def task(progress):
            return is_process_running(process_names)

        def success(running):
            self._gmod_poll_in_progress = False
            if self.game_launch_phase != phase:
                return

            now = time.monotonic()

            if phase == "waiting_steam":
                if running:
                    if not self.game_steam_seen_at:
                        self.game_steam_seen_at = now
                    elif now - self.game_steam_seen_at >= self._gmod_steam_stable_seconds:
                        self._start_gmod_from_steam()
                else:
                    self.game_steam_seen_at = 0.0

                if now - self.game_launch_started_at > 180:
                    self._reset_gmod_launch("Steam не завершил запуск за отведённое время. Проверь клиент и повтори запуск.")
                return

            if phase == "waiting_game":
                if running:
                    self._set_gmod_running()
                elif now - self.game_launch_started_at > self._gmod_launch_timeout:
                    self._reset_gmod_launch("Garry's Mod не появился в процессах. Проверь соглашение Steam и статус игры, затем повтори запуск.")
                elif (
                    self.game_launch_attempts < self._gmod_launch_max_attempts
                    and now - self.game_launch_last_attempt >= self._gmod_launch_retry_interval
                ):
                    self._start_gmod_from_steam()
                return

            if phase == "running":
                if not running:
                    self._reset_gmod_launch("Garry's Mod закрыт. Теперь игру можно запустить снова.")
                return

            if phase == "idle" and running:
                self._set_gmod_running()

        def failure(message):
            self._gmod_poll_in_progress = False

        self._run_async(task, success, failure)

    def _save_gmod_preferences(self, *args):
        if not hasattr(self, "game_map_edit"):
            return
        self.settings.setValue("gmod_map", self.game_map_edit.text().strip())
        self.settings.setValue("gmod_display_mode", self.game_mode_combo.currentData())
        self.settings.setValue("gmod_resolution", self.game_resolution_combo.currentData() or "")

    def _launch_gmod(self):
        if self.game_launch_phase != "idle":
            return

        self._save_gmod_preferences()
        addons_path = self.gmod_addons_path
        map_name = self.game_map_edit.text().strip()
        display_mode = self.game_mode_combo.currentData()
        resolution = self.game_resolution_combo.currentData() or ""
        self._set_gmod_checking()

        def task(progress):
            from git_updater.game_launcher import find_gmod_process_names, is_process_running, launch_gmod

            game_root, executable, arguments, launch_url = launch_gmod(
                addons_path,
                map_name=map_name,
                display_mode=display_mode,
                resolution=resolution,
            )
            process_names = find_gmod_process_names(game_root)
            game_running = is_process_running(process_names)
            steam_running = False if game_running else is_process_running("steam.exe")
            return {
                "game_root": str(game_root),
                "executable": str(executable),
                "process_names": process_names,
                "launch_url": launch_url,
                "game_running": game_running,
                "steam_running": steam_running,
            }

        def success(result):
            if self.game_launch_phase != "checking":
                return
            self.game_executable_root = Path(result["game_root"])
            self.gmod_executable = Path(result["executable"])
            self.game_process_name = self.gmod_executable.name
            self.game_process_names = list(result.get("process_names") or [self.game_process_name])
            self.game_launch_url = result["launch_url"]

            if result["game_running"]:
                self._set_gmod_running()
            else:
                self._set_gmod_waiting_steam()
                if not result["steam_running"] and not QDesktopServices.openUrl(QUrl("steam://open/main")):
                    self._reset_gmod_launch("Не удалось открыть Steam. Проверь установку клиента.")

        def failure(message):
            if self.game_launch_phase != "checking":
                return
            self._set_gmod_idle()
            self.game_status_label.setText(f"Не удалось подготовить запуск: {message}")

        self._run_async(task, success, failure)

    def choose_download_folder(self):
        self.folder_browser_mode = "download"
        start = self.download_path or str(Path.home())
        self.folder_drive_combo.blockSignals(True)
        self.folder_drive_combo.clear()
        drives = QDir.drives()
        for drive in drives:
            drive_path = drive.absoluteFilePath()
            self.folder_drive_combo.addItem(drive_path, drive_path)

        current = Path(start).expanduser()
        drive_root = current.anchor or QDir.rootPath()
        drive_index = self.folder_drive_combo.findData(drive_root)
        if drive_index < 0 and self.folder_drive_combo.count():
            drive_index = 0
        if drive_index >= 0:
            self.folder_drive_combo.setCurrentIndex(drive_index)
        self.folder_drive_combo.blockSignals(False)

        self._show_modal(
            "Папка загрузок",
            "Выбери папку, куда сохранять скачанные файлы. Можно выбрать папку в дереве или вставить путь вручную.",
            [
                ("Отмена", self._hide_modal, "flatButton", "close"),
                ("Использовать папку", self._accept_folder_browser, "primaryButton", "check"),
            ],
        )
        self.folder_browser_panel.show()
        self._set_folder_browser_root(str(current if current.is_dir() else current.parent))
        self.folder_browser_panel.show()

    def _set_folder_browser_root(self, path):
        directory = Path(path).expanduser()
        if not directory.is_dir():
            directory = directory.parent
        if not directory.is_dir():
            directory = Path.home()
        resolved = str(directory.resolve())
        self.folder_browser_current = resolved
        self.folder_path_edit.setText(resolved)
        index = self.folder_model.setRootPath(resolved)
        self.folder_tree.setRootIndex(index)
        self.folder_tree.expandToDepth(0)
        drive_root = directory.anchor
        drive_index = self._folder_drive_index(drive_root)
        if drive_index >= 0 and self.folder_drive_combo.currentIndex() != drive_index:
            self.folder_drive_combo.blockSignals(True)
            self.folder_drive_combo.setCurrentIndex(drive_index)
            self.folder_drive_combo.blockSignals(False)
        self.folder_up_button.setEnabled(directory.parent != directory)
        self.folder_browser_status.setText(resolved)

    def _folder_drive_index(self, root_path):
        target = Path(str(root_path or "")).anchor.casefold()
        for index in range(self.folder_drive_combo.count()):
            value = str(self.folder_drive_combo.itemData(index) or "")
            if Path(value).anchor.casefold() == target:
                return index
        return -1

    def _folder_drive_changed(self, index):
        path = self.folder_drive_combo.itemData(index)
        if path:
            self._set_folder_browser_root(path)

    def _folder_tree_clicked(self, index):
        path = self.folder_model.filePath(index)
        if path and Path(path).is_dir():
            self.folder_path_edit.setText(str(Path(path).resolve()))

    def _folder_tree_double_clicked(self, index):
        path = self.folder_model.filePath(index)
        if path and Path(path).is_dir():
            self._set_folder_browser_root(path)

    def _folder_go_up(self):
        current = Path(self.folder_path_edit.text().strip() or self.folder_browser_current)
        parent = current.parent
        if parent != current and parent.is_dir():
            self._set_folder_browser_root(str(parent))

    def _accept_folder_browser(self):
        raw_path = self.folder_path_edit.text().strip().strip('"')
        if not raw_path:
            self.folder_browser_status.setText("Укажи путь к папке.")
            return
        path = Path(raw_path).expanduser()
        if self.folder_browser_mode == "tracking":
            try:
                path.mkdir(parents=True, exist_ok=True)
            except OSError as error:
                self.folder_browser_status.setText(f"Не удалось создать папку: {error}")
                return
            if not path.is_dir():
                self.folder_browser_status.setText("Указанный путь не является папкой.")
                return
            tracker = self.pending_tracker
            self.pending_tracker = None
            self._hide_modal()
            self._register_tracked_folder(tracker, path.resolve())
            return
        if not path.is_dir():
            self.folder_browser_status.setText("Папка не найдена. Проверь путь.")
            return
        self._hide_modal()
        self._set_download_path(path.resolve())

    def _set_download_path(self, path):
        self.download_path = str(Path(path).expanduser().resolve())
        self.settings.setValue("download_path", self.download_path)
        self._update_path_labels()
        self.main_status.setText(f"Папка загрузок: {self.download_path}")

    def initialize_auth(self):
        self._set_loading(False)
        self.welcome_overlay.hide()
        if not self.auth.available():
            self.set_status(False, "Гость / Не подключён")
            self.welcome_account_label.setText("GitHub CLI не найден.")
            self.welcome_login_button.setEnabled(False)
            self.welcome_status.setText("Авторизация недоступна. Локальные функции работают.")
            self.settings_account.setText("GitHub CLI не найден")
            self.main_status.setText("Гость · Локальные функции доступны.")
            return

        self.set_status(False, "Проверка GitHub...")
        self._run_async(
            lambda progress: self.auth.is_authenticated(timeout=4),
            self._auth_state_checked,
            self._auth_state_failed,
        )

    def _auth_state_checked(self, authenticated):
        self._set_loading(False)
        if authenticated:
            self.set_status(True, "ЗАГРУЗКА АККАУНТА")
            self.load_profile()
            return

        self.welcome_overlay.hide()
        self.set_status(False, "Гость / Не подключён")
        self.settings_account.setText("Гость / Не подключён")
        self.settings_login_button.setEnabled(True)
        self.welcome_account_label.setText("Аккаунт не подключён")
        self.welcome_login_button.setEnabled(True)
        self.welcome_login_button.setText("Подключить GitHub")
        self.welcome_status.setText("GitHub не подключён. Локальные функции доступны.")
        self.main_status.setText("Гость · Локальные функции доступны.")

    def _auth_state_failed(self, message):
        self._set_loading(False)
        self.welcome_overlay.hide()
        self.set_status(False, "Гость / Не подключён")
        self.settings_account.setText("Гость / Не подключён")
        self.settings_login_button.setEnabled(True)
        self.welcome_account_label.setText("Не удалось проверить авторизацию")
        self.welcome_status.setText(str(message))
        self.main_status.setText("Гость · Локальные функции доступны.")

    def set_status(self, connected, text=None):
        self.sidebar_account_detail.setText(text or ("Подключён" if connected else "Не подключён"))
        self.sidebar_account_detail.setProperty("connected", bool(connected))
        self.sidebar_account_detail.style().unpolish(self.sidebar_account_detail)
        self.sidebar_account_detail.style().polish(self.sidebar_account_detail)

    def start_login(self):
        if self.login_process is not None and self.login_process.state() == QProcess.ProcessState.Running:
            self.modal_overlay.show()
            self.modal_overlay.raise_()
            return

        try:
            executable, arguments = self.auth.login_command()
        except (RuntimeError, OSError, subprocess.SubprocessError) as error:
            self._show_notice("Ошибка авторизации", str(error))
            return

        self.login_attempt_id += 1
        self.login_check_in_progress = False
        self.login_output = ""
        self.login_code = ""
        self.login_browser_opened = False
        self.login_process = QProcess(self)
        self.login_process.setProgram(executable)
        self.login_process.setArguments(arguments)
        self.login_process.setProcessChannelMode(QProcess.ProcessChannelMode.MergedChannels)
        self.login_process.readyReadStandardOutput.connect(self._read_login_output)
        self.login_process.finished.connect(self._login_process_finished)
        self.login_process.errorOccurred.connect(self.login_process_error)

        self.welcome_login_button.setEnabled(False)
        self.welcome_login_button.setText("Ожидание подтверждения...")
        self.settings_login_button.setEnabled(False)
        self.welcome_account_label.setText("Подтверди вход на странице GitHub.")
        self.welcome_status.setText("Открываю безопасное подключение GitHub...")

        self._show_modal(
            "Подключение GitHub",
            "Код появится ниже. Он будет скопирован автоматически. Введи его на официальной странице GitHub.",
            [
                ("Скопировать код", self.copy_login_code, "primaryButton", "copy"),
                ("Открыть GitHub", self.open_login_page, "softButton", "external"),
                ("Отмена", self.cancel_login, "flatButton", "close"),
            ],
        )
        self.modal_code_label.setText("ОЖИДАНИЕ КОДА")
        self.modal_code_label.show()
        self.modal_status_label.setText("Запрашиваю код подтверждения...")
        self.modal_status_label.show()
        self.login_process.start()
        self.login_timer.start()

    def open_login_page(self):
        opened = QDesktopServices.openUrl(QUrl("https://github.com/login/device"))
        if self.login_code:
            self.modal_status_label.setText("Введи скопированный код на странице GitHub.")
        elif not opened:
            self.modal_status_label.setText("Не удалось открыть браузер. Перейди на github.com/login/device вручную.")

    def _read_login_output(self):
        if self.login_process is None:
            return
        data = bytes(self.login_process.readAllStandardOutput())
        if not data:
            return
        self.login_output += data.decode("utf-8", "replace")
        match = re.search(r"\b[A-Z0-9]{4}-[A-Z0-9]{4}\b", self.login_output, re.IGNORECASE)
        if match:
            self.login_code = match.group(0).upper()
            QApplication.clipboard().setText(self.login_code)
            self.modal_code_label.setText(self.login_code)
            self.modal_code_label.show()
            self.modal_status_label.setText("Код скопирован. Подтверди вход в браузере.")
            self.modal_status_label.show()
            if not self.login_browser_opened:
                self.login_browser_opened = True
                self.open_login_page()
        elif "github.com/login/device" in self.login_output.lower():
            self.modal_status_label.setText("Открываю страницу подтверждения GitHub...")
            self.modal_status_label.show()

    def copy_login_code(self):
        if self.login_code:
            QApplication.clipboard().setText(self.login_code)
            self.modal_status_label.setText("Код скопирован. Введи его на странице GitHub.")
            self.modal_status_label.show()

    def _login_process_finished(self, exit_code, exit_status):
        self._read_login_output()
        QTimer.singleShot(250, self.check_login_status)

    def login_process_error(self, error):
        message = self.login_process.errorString() if self.login_process else "Не удалось запустить GitHub CLI."
        self.modal_status_label.setText(message)
        self.modal_status_label.show()

    def cancel_login(self):
        self.login_timer.stop()
        self.login_attempt_id += 1
        self.login_check_in_progress = False
        process = self.login_process
        self.login_process = None
        if process is not None and process.state() == QProcess.ProcessState.Running:
            process.terminate()
            QTimer.singleShot(1200, lambda: process.kill() if process.state() == QProcess.ProcessState.Running else None)
        self._hide_modal()
        self.welcome_login_button.setEnabled(True)
        self.welcome_login_button.setText("Подключить GitHub")
        self.settings_login_button.setEnabled(True)
        self.welcome_account_label.setText("Аккаунт не подключён")
        self.welcome_status.setText("Подключение отменено.")

    def check_login_status(self):
        if self.login_check_in_progress:
            return

        self.login_check_in_progress = True
        attempt_id = self.login_attempt_id
        self._run_async(
            lambda progress: self.auth.is_authenticated(),
            lambda authenticated: self._login_status_checked(attempt_id, authenticated),
            lambda message: self._login_status_failed(attempt_id, message),
        )

    def _login_status_checked(self, attempt_id, authenticated):
        if attempt_id != self.login_attempt_id:
            return
        self.login_check_in_progress = False

        if authenticated:
            self.login_timer.stop()
            self.login_attempt_id += 1
            self._hide_modal()
            process = self.login_process
            self.login_process = None
            if process is not None and process.state() == QProcess.ProcessState.Running:
                process.terminate()
                QTimer.singleShot(1200, lambda: process.kill() if process.state() == QProcess.ProcessState.Running else None)
            self.welcome_status.setText("GitHub подключён. Загружаю профиль...")
            self.load_profile()
            return

        process = self.login_process
        if process is not None and process.state() == QProcess.ProcessState.NotRunning:
            self._read_login_output()
            self.login_timer.stop()
            self.welcome_login_button.setEnabled(True)
            self.welcome_login_button.setText("Повторить подключение")
            self.settings_login_button.setEnabled(True)
            self.welcome_account_label.setText("Авторизация не завершена")
            output = re.sub(r"\x1b\[[0-9;]*m", "", self.login_output).strip()
            self.modal_status_label.setText(
                output[-420:] if output else "GitHub CLI завершил вход без подтверждения. Попробуй ещё раз."
            )
            self.modal_status_label.show()

    def _login_status_failed(self, attempt_id, message):
        if attempt_id != self.login_attempt_id:
            return
        self.login_check_in_progress = False
        self.modal_status_label.setText(str(message))
        self.modal_status_label.show()

    def check_for_updates(self):
        if self.update_phase in ("checking", "downloading"):
            return
        self.update_phase = "checking"
        self.update_status_label.setText("Проверяю GitHub Releases...")
        self.update_detail_label.setText("")
        self.update_check_button.setEnabled(False)
        self.update_action_button.setEnabled(False)

        def task(progress):
            return check_latest_release(APP_VERSION)

        self._run_async(task, self.update_check_finished, self.update_check_failed)

    def update_check_finished(self, result):
        self.update_release = result
        self.update_check_button.setEnabled(True)
        self.update_version_label.setText("Установлена версия v" + APP_VERSION)
        if result.get("update_available"):
            version = str(result.get("latest_version") or "")
            self.update_phase = "available"
            self.update_status_label.setText("Доступна новая версия v" + version + ".")
            self.update_detail_label.setText("Нажми «Скачать обновление». После проверки EXE появится кнопка перезапуска.")
            self.update_action_button.setText("Скачать v" + version)
            self.update_action_button.setEnabled(True)
            self.title_bar.set_update_available(True, version)
            self.main_status.setText("Доступно обновление Git-Updater v" + version)
        else:
            self.update_phase = "up_to_date"
            self.update_status_label.setText("Установлена последняя версия v" + APP_VERSION + ".")
            self.update_detail_label.setText(str(result.get("release_url") or ""))
            self.update_action_button.setText("Нет обновлений")
            self.update_action_button.setEnabled(False)
            self.title_bar.set_update_available(False)
            self.main_status.setText("Git-Updater обновлён.")

    def update_check_failed(self, message):
        self.update_phase = "error"
        self.update_check_button.setEnabled(True)
        self.update_action_button.setText("Повторить проверку")
        self.update_action_button.setEnabled(False)
        self.update_status_label.setText("Не удалось проверить обновления.")
        self.update_detail_label.setText(str(message))
        self.title_bar.set_update_available(False)

    def open_update_panel(self):
        self.navigate(3)
        if self.update_phase == "idle":
            self.check_for_updates()

    def run_update_action(self):
        if self.update_phase == "available":
            self.download_app_update()
        elif self.update_phase == "downloaded":
            self.apply_app_update()

    def download_app_update(self):
        if not self.update_release or not self.update_release.get("asset_url"):
            self.check_for_updates()
            return
        self.update_phase = "downloading"
        self.update_action_button.setEnabled(False)
        self.update_check_button.setEnabled(False)
        self.update_action_button.setText("Скачивание...")
        self.update_status_label.setText("Загружаю EXE с GitHub Releases...")
        self.update_detail_label.setText("Проверяется целостность скачанного файла.")
        self.update_progress.setRange(0, 100)
        self.update_progress.setValue(0)
        self.update_progress.show()

        def task(progress):
            return download_update(
                self.update_release.get("asset_url", ""),
                self.update_release.get("digest", ""),
                progress,
            )

        def progress(current, total, status):
            percent = int(current * 100 / total) if total else 0
            self.update_progress.setValue(max(0, min(100, percent)))
            total_text = ("%.1f МБ" % (total / 1048576)) if total else "размер неизвестен"
            current_text = "%.1f МБ" % (current / 1048576)
            self.update_detail_label.setText(f"{current_text} / {total_text} · {status}")

        self._run_async(task, self.update_download_finished, self.update_download_failed, progress)

    def update_download_finished(self, path):
        self.update_file = str(path or "")
        self.update_phase = "downloaded"
        self.update_progress.setValue(100)
        self.update_progress.hide()
        self.update_check_button.setEnabled(True)
        self.update_action_button.setText("Перезапустить и обновить")
        self.update_action_button.setEnabled(True)
        self.update_status_label.setText("Обновление скачано и проверено.")
        self.update_detail_label.setText("Нажми «Перезапустить и обновить». Текущая версия сохранится в резервной копии на время замены.")

    def update_download_failed(self, message):
        self.update_phase = "error"
        self.update_progress.hide()
        self.update_check_button.setEnabled(True)
        self.update_action_button.setText("Проверить снова")
        self.update_action_button.setEnabled(False)
        self.update_status_label.setText("Не удалось скачать обновление.")
        self.update_detail_label.setText(str(message))

    def apply_app_update(self):
        if not self.update_file:
            return
        if not getattr(sys, "frozen", False):
            self._show_notice("Обновление недоступно", "Автоматическая замена EXE доступна только в установленной Windows-сборке.")
            return
        try:
            launch_update(self.update_file)
        except (OSError, RuntimeError, subprocess.SubprocessError) as error:
            self._show_notice("Ошибка обновления", str(error))
            return
        self.update_phase = "installing"
        self.update_status_label.setText("Приложение перезапустится с новой версией.")
        self.update_action_button.setEnabled(False)
        self.update_action_button.setText("Перезапуск...")
        self.title_bar.update_button.setEnabled(False)
        QTimer.singleShot(500, QApplication.quit)

    def _run_async(self, function, on_success, on_failure, on_progress=None):
        worker = Worker(function)
        self.workers.append(worker)

        def success(result):
            if worker in self.workers:
                self.workers.remove(worker)
            on_success(result)

        def failure(message):
            if worker in self.workers:
                self.workers.remove(worker)
            on_failure(message)

        worker.signals.finished.connect(success)
        worker.signals.failed.connect(failure)
        if on_progress:
            worker.signals.progress.connect(on_progress)
        self.pool.start(worker)

    def load_profile(self):
        def task(progress):
            token = self.auth.token()
            api = GitHubAPI(token)
            user = api.current_user()
            repositories = api.repositories()
            avatar = api.avatar(user.get("avatar_url", "")) if user.get("avatar_url") else b""
            return {"api": api, "user": user, "repositories": repositories, "avatar": avatar}

        self._set_loading(True, "Загружаю аккаунт, список репозиториев и профиль...")
        self._run_async(task, self.profile_loaded, self.profile_failed)

    def profile_loaded(self, result):
        self.github = result["api"]
        self.user_info = result["user"]
        self.repositories = result["repositories"]
        self.avatar_data = result["avatar"]
        username = self.user_info.get("login", "GitHub")

        self.sidebar_avatar.setPixmap(avatar_pixmap(self.avatar_data, 34))
        self.sidebar_username.setText(username)
        self.sidebar_account_detail.setText("Аккаунт подключён")
        self.welcome_account_label.setText(f"Подключено: {username}")
        self.welcome_login_button.setText("GitHub подключён")
        self.welcome_login_button.setEnabled(False)
        self.settings_account.setText(f"{username} · Подключено")
        self.settings_login_button.setEnabled(False)
        self.settings_logout_button.setEnabled(True)

        self.set_status(True)
        self.populate_repositories()
        self._watch_timer.start()
        QTimer.singleShot(7000, self.check_tracked_updates)
        self.main_status.setText(f"GitHub: {username} · Репозиториев: {len(self.repositories)}")
        self._update_onboarding_state()

        self._set_loading(False)
        if self.download_path:
            self.welcome_overlay.hide()
            if not self.settings.value("tutorial_seen", False, bool):
                QTimer.singleShot(300, self.show_tutorial)
        else:
            self.welcome_overlay.show()

    def profile_failed(self, message):
        self._set_loading(False)
        self.github = None
        self.user_info = None
        self.repositories = []
        self.set_status(False, "Гость / Не подключён")
        self.settings_account.setText("Гость / Не подключён")
        self.welcome_status.setText(str(message))
        self.welcome_account_label.setText("Не удалось получить профиль")
        self.welcome_login_button.setEnabled(True)
        self.welcome_login_button.setText("Повторить подключение")
        self.settings_login_button.setEnabled(True)
        self.welcome_overlay.hide()
        self.main_status.setText("Гость · Локальные функции доступны.")

    def _update_onboarding_state(self):
        path_ready = bool(self.download_path and Path(self.download_path).is_dir())
        account_ready = self.user_info is not None
        self.welcome_continue.setEnabled(path_ready and account_ready)

        if path_ready and account_ready:
            self.welcome_status.setText("Всё готово. Можно переходить к работе.")
        elif path_ready:
            self.welcome_status.setText("Папка выбрана. Осталось подключить GitHub.")
        elif account_ready:
            self.welcome_status.setText("GitHub подключён. Можно скачивать файлы.")
        else:
            self.welcome_status.setText("Подключи GitHub, чтобы скачивать файлы.")

    def finish_setup(self):
        if not self.download_path or not self.user_info:
            return
        self.welcome_overlay.hide()
        if not self.settings.value("tutorial_seen", False, bool):
            self.show_tutorial()

    def show_tutorial(self):
        self.tutorial_index = 0
        self._render_tutorial()

    def _render_tutorial(self):
        steps = (
            ("01 / 03", "Подключи GitHub", "Войди через официальный браузерный сценарий. Список доступных репозиториев появится автоматически."),
            ("02 / 03", "Выбери репозиторий", "Открой репозиторий и отмечай файлы или папки, которые нужно скачать."),
            ("03 / 03", "Скачай файлы", "Git-Updater сохранит только отмеченные файлы. Если файл уже существует, приложение сначала спросит разрешение на замену."),
        )
        marker, title, description = steps[self.tutorial_index]
        actions = []
        if self.tutorial_index > 0:
            actions.append(("Назад", self._previous_tutorial_step, "flatButton", "chevron"))
        actions.append(("Пропустить", self._finish_tutorial, "flatButton", "close"))
        actions.append(("Готово" if self.tutorial_index == len(steps) - 1 else "Далее", self._next_tutorial_step, "primaryButton", "chevron"))
        self._show_modal(title, description, actions)
        self.modal_step_label.setText(marker)
        self.modal_step_label.show()

    def _previous_tutorial_step(self):
        self.tutorial_index = max(0, self.tutorial_index - 1)
        self._render_tutorial()

    def _next_tutorial_step(self):
        if self.tutorial_index < 2:
            self.tutorial_index += 1
            self._render_tutorial()
            return
        self._finish_tutorial()

    def _finish_tutorial(self):
        self.settings.setValue("tutorial_seen", True)
        self._hide_modal()

    def disconnect_github(self):
        if not self.user_info:
            return
        self._show_confirm(
            "Отключить GitHub",
            "Завершить сохранённую авторизацию GitHub на этом компьютере?",
            self._disconnect_github_confirmed,
            "Отключить",
        )

    def _disconnect_github_confirmed(self):
        self._watch_timer.stop()
        self._tree_request_id += 1
        try:
            self.auth.logout(self.user_info.get("login") if self.user_info else None)
        except (RuntimeError, subprocess.SubprocessError, OSError) as error:
            self._show_notice("Ошибка отключения", str(error))
            return

        self.github = None
        self.user_info = None
        self.repositories = []
        self.selected_repository = None
        self.selected_files.clear()
        self.selected_folders.clear()
        self.repo_list.clear()
        self.tree.clear()
        self.sidebar_avatar.setPixmap(avatar_pixmap(b"", 34))
        self.set_status(False)
        self.sidebar_username.setText("Гость")
        self.sidebar_account_detail.setText("Не подключён")
        self.settings_account.setText("Не подключён")
        self.settings_login_button.setEnabled(True)
        self.settings_logout_button.setEnabled(False)
        self.welcome_login_button.setEnabled(True)
        self.welcome_login_button.setText("Подключить GitHub")
        self.welcome_overlay.show()
        self._update_onboarding_state()
        self.update_selection_count()

    def populate_repositories(self):
        self.repo_list.blockSignals(True)
        self.repo_list.clear()

        for repository in self.repositories:
            name = repository.get("name", "")
            owner = repository.get("owner", {}).get("login", "")
            description = repository.get("description") or "Нет описания"
            visibility = "Приватный" if repository.get("private") else "Публичный"
            language = repository.get("language") or "Проект"
            item = QListWidgetItem()
            item.setData(Qt.ItemDataRole.UserRole, repository)
            item.setText(f"{name}\n{owner}  ·  {language}  ·  {visibility}")
            item.setToolTip(f"{repository.get('full_name')}\n{description}")
            item.setIcon(icon("repo", "#3fb950" if not repository.get("private") else "#e3b341", 16))
            item.setSizeHint(QSize(270, 61))
            self.repo_list.addItem(item)

        self.repo_list.blockSignals(False)
        self.repo_count.setText(str(len(self.repositories)))

    def refresh_repositories(self):
        if not self.github:
            return
        self.repo_refresh.setEnabled(False)
        self.main_status.setText("Обновляю список репозиториев...")

        def task(progress):
            return self.github.repositories()

        def success(repositories):
            self.repositories = repositories
            self.populate_repositories()
            self.repo_refresh.setEnabled(True)
            self.main_status.setText(f"Список обновлён · Репозиториев: {len(repositories)}")

        def failure(message):
            self.repo_refresh.setEnabled(True)
            self.main_status.setText(message)

        self._run_async(task, success, failure)

    def repository_row_changed(self, row):
        if row < 0:
            return
        item = self.repo_list.item(row)
        if item:
            repository = item.data(Qt.ItemDataRole.UserRole)
            if repository:
                self.select_repository(repository)

    def select_repository(self, repository):
        self._tree_request_id += 1
        request_id = self._tree_request_id
        repository = dict(repository)
        repository_name = repository.get("full_name", "")
        branch = repository.get("default_branch") or "main"
        api = self.github

        self.selected_repository = repository
        self.selected_files.clear()
        self.selected_folders.clear()
        self.repo_title.setText(repository_name or "Репозиторий")
        self.repo_description.setText(repository.get("description") or "Нет описания")
        self.branch_badge.setText(f"BRANCH · {branch}")
        self.tree.clear()
        self.tree_entries = []
        self.tree_entry_map = {}
        self.install_button.setEnabled(False)
        self.update_selection_count()
        self.selection_count.setText("Загружаю содержимое...")
        self.selection_detail.setText("Получаю дерево файлов из GitHub")
        self.main_status.setText(f"Загружаю {repository_name}...")

        def is_current_request():
            current = self.selected_repository or {}
            return (
                request_id == self._tree_request_id
                and current.get("full_name") == repository_name
            )

        def task(progress):
            if api is None:
                raise RuntimeError("GitHub не подключён.")
            return api.repository_tree(repository_name, branch)

        def success(entries):
            if is_current_request():
                self.tree_loaded(entries)

        def failure(message):
            if is_current_request():
                self.tree_failed(message)

        self._run_async(task, success, failure)

    def refresh_tree(self):
        if self.selected_repository:
            self.select_repository(self.selected_repository)

    def open_selected_repository(self):
        if self.selected_repository:
            QDesktopServices.openUrl(QUrl(self.selected_repository.get("html_url", "")))

    def tree_loaded(self, entries):
        self.tree_entries = [entry for entry in entries if entry.get("type") in ("blob", "tree")]
        self.tree_entry_map = {
            entry["path"]: entry
            for entry in self.tree_entries
            if entry.get("type") == "blob"
        }
        self._populate_tree()
        self.update_selection_count()
        self.selection_count.setText(f"Файлов в репозитории: {len(self.tree_entry_map)}")
        self.selection_detail.setText("Выбери папку целиком или отдельные файлы")
        self.main_status.setText("Дерево репозитория загружено.")

    def tree_failed(self, message):
        self.main_status.setText(message)
        self.selection_count.setText("Не удалось загрузить содержимое")
        self.selection_detail.setText("Проверь доступ к репозиторию и подключение к интернету")

    def _populate_tree(self):
        self._tree_update = True
        self.selected_files.clear()
        self.selected_folders.clear()
        self.tree.clear()
        nodes = {}

        for entry in sorted(self.tree_entries, key=lambda value: (value["path"].count("/"), value["path"].lower())):
            path = entry["path"]
            parts = path.split("/")
            parent_item = None
            prefix = []

            for index, part in enumerate(parts):
                prefix.append(part)
                node_path = "/".join(prefix)
                leaf = index == len(parts) - 1
                is_folder = not leaf or entry.get("type") == "tree"

                if node_path in nodes:
                    item, existing_folder = nodes[node_path]
                    if not is_folder and existing_folder:
                        item.setData(0, Qt.ItemDataRole.UserRole + 1, False)
                        item.setText(1, "Файл")
                        item.setText(2, human_size(entry.get("size")))
                        item.setIcon(0, icon("file", "#a5d6ff", 15))
                        nodes[node_path] = (item, False)
                else:
                    values = [part, "Папка" if is_folder else "Файл", "" if is_folder else human_size(entry.get("size"))]
                    item = QTreeWidgetItem(self.tree, values) if parent_item is None else QTreeWidgetItem(parent_item, values)
                    item.setData(0, Qt.ItemDataRole.UserRole, node_path)
                    item.setData(0, Qt.ItemDataRole.UserRole + 1, is_folder)
                    item.setFlags(
                        item.flags()
                        | Qt.ItemFlag.ItemIsUserCheckable
                        | Qt.ItemFlag.ItemIsEnabled
                        | Qt.ItemFlag.ItemIsSelectable
                    )
                    item.setCheckState(0, Qt.CheckState.Unchecked)
                    if is_folder:
                        item.setIcon(0, icon("folder", "#d29922", 16))
                    else:
                        color = "#a5d6ff" if path.lower().endswith((".lua", ".py", ".js", ".ts", ".json")) else "#8b949e"
                        item.setIcon(0, icon("file", color, 15))
                    nodes[node_path] = (item, is_folder)

                parent_item = item

        self.tree.expandToDepth(1)
        self._tree_update = False
        self.update_selection_count()

    def tree_item_changed(self, item, column):
        if self._tree_update or column != 0:
            return

        path = str(item.data(0, Qt.ItemDataRole.UserRole) or "")
        is_folder = bool(item.data(0, Qt.ItemDataRole.UserRole + 1))
        state = item.checkState(0)
        if state == Qt.CheckState.PartiallyChecked:
            self._sync_tree_check_states()
            self.update_selection_count()
            return

        checked = state == Qt.CheckState.Checked

        if is_folder:
            descendants = self._descendant_file_paths(item)
            if checked:
                self.selected_files.update(descendants)
                self.selected_folders = {
                    folder for folder in self.selected_folders
                    if not folder.startswith(path + "/")
                }
                self.selected_folders.add(path)
            else:
                self.selected_files.difference_update(descendants)
                self.selected_folders = {
                    folder for folder in self.selected_folders
                    if folder != path
                    and not folder.startswith(path + "/")
                    and not path.startswith(folder + "/")
                }
        elif path in self.tree_entry_map:
            if checked:
                self.selected_files.add(path)
            else:
                self.selected_files.discard(path)
            self.selected_folders = {
                folder for folder in self.selected_folders
                if not path.startswith(folder + "/")
            }

        self._sync_tree_check_states()
        self.update_selection_count()

    def _descendant_file_paths(self, parent):
        result = []
        for index in range(parent.childCount()):
            child = parent.child(index)
            path = str(child.data(0, Qt.ItemDataRole.UserRole) or "")
            is_folder = bool(child.data(0, Qt.ItemDataRole.UserRole + 1))
            if is_folder:
                result.extend(self._descendant_file_paths(child))
            elif path in self.tree_entry_map:
                result.append(path)
        return result

    def _sync_tree_check_states(self):
        self._tree_update = True

        def sync(item, inherited_selection=False):
            path = str(item.data(0, Qt.ItemDataRole.UserRole) or "")
            is_folder = bool(item.data(0, Qt.ItemDataRole.UserRole + 1))

            if not is_folder:
                selected = path in self.selected_files
                item.setCheckState(
                    0,
                    Qt.CheckState.Checked if selected else Qt.CheckState.Unchecked,
                )
                return (1, 1 if selected else 0)

            covered = inherited_selection or path in self.selected_folders
            total = 0
            selected = 0
            for index in range(item.childCount()):
                child_total, child_selected = sync(item.child(index), covered)
                total += child_total
                selected += child_selected

            if covered:
                state = Qt.CheckState.Checked
            elif selected == 0:
                state = Qt.CheckState.Unchecked
            else:
                state = Qt.CheckState.PartiallyChecked

            item.setCheckState(0, state)
            return total, selected

        for index in range(self.tree.topLevelItemCount()):
            sync(self.tree.topLevelItem(index))

        self._tree_update = False

    def selected_file_paths(self):
        selected = set()

        def collect(item, inherited=False):
            path = str(item.data(0, Qt.ItemDataRole.UserRole) or "")
            is_folder = bool(item.data(0, Qt.ItemDataRole.UserRole + 1))
            checked = item.checkState(0) == Qt.CheckState.Checked

            if not is_folder:
                if path in self.tree_entry_map and (inherited or checked):
                    selected.add(path)
                return

            include_descendants = inherited or checked
            for index in range(item.childCount()):
                collect(item.child(index), include_descendants)

        for index in range(self.tree.topLevelItemCount()):
            collect(self.tree.topLevelItem(index))

        self.selected_files = selected
        return sorted(selected)

    def update_selection_count(self):
        files = self.selected_file_paths()
        self.selection_count.setText(f"Выбрано файлов: {len(files)}")
        if files and len(self.selected_folders) == 1:
            folder = next(iter(self.selected_folders))
            self.selection_detail.setText(f"Выбрана папка: {folder} · файлов: {len(files)}")
        elif files and self.selected_folders:
            self.selection_detail.setText(
                f"Выбрано папок: {len(self.selected_folders)} · файлов: {len(files)}"
            )
        elif files:
            self.selection_detail.setText(f"Выбранные файлы: {len(files)}")
        elif self.tree_entry_map:
            self.selection_detail.setText(
                "Отметь папку для выбора её содержимого или отдельный файл"
            )
        self.install_button.setEnabled(bool(files) and bool(self.download_path) and bool(self.github))
        trackable = len(self.selected_folders) == 1 and bool(files) and all(
            path.startswith(next(iter(self.selected_folders)) + "/") for path in files
        )
        self.track_folder_button.setEnabled(trackable and bool(self.github))

    def select_all_files(self):
        self.selected_files = set(self.tree_entry_map)
        self.selected_folders = {
            str(self.tree.topLevelItem(index).data(0, Qt.ItemDataRole.UserRole))
            for index in range(self.tree.topLevelItemCount())
            if bool(self.tree.topLevelItem(index).data(0, Qt.ItemDataRole.UserRole + 1))
        }
        self._sync_tree_check_states()
        self.update_selection_count()

    def clear_selection(self):
        self.selected_files.clear()
        self.selected_folders.clear()
        self._sync_tree_check_states()
        self.update_selection_count()

    def filter_tree(self, query):
        needle = query.strip().lower()

        def apply(item):
            own_match = needle in item.text(0).lower()
            child_match = False
            for index in range(item.childCount()):
                if apply(item.child(index)):
                    child_match = True
            visible = not needle or own_match or child_match
            item.setHidden(not visible)
            if needle and child_match:
                item.setExpanded(True)
            return visible

        for index in range(self.tree.topLevelItemCount()):
            apply(self.tree.topLevelItem(index))

    def download_selected(self):
        if not self.github or not self.selected_repository or not self.download_path:
            return

        files = tuple(self.selected_file_paths())
        if not files:
            self._show_notice("Ничего не выбрано", "Отметь один файл или папку, которую нужно скачать.")
            return

        allowed_file_paths = tuple(sorted(self.tree_entry_map))
        if not set(files).issubset(set(allowed_file_paths)):
            self._show_notice(
                "Выбор изменился",
                "Список файлов не совпадает с текущим деревом репозитория. Обнови дерево и выбери файлы заново.",
            )
            return

        file_map = build_download_mapping(files, self.selected_folders)
        destination = self.download_path
        existing = sum(
            (Path(destination) / Path(*PurePosixPath(target).parts)).exists()
            for target in file_map.values()
        )
        repository = dict(self.selected_repository)
        branch = repository.get("default_branch") or "main"

        def start_download():
            self._start_download(
                file_map,
                repository,
                branch,
                destination,
                allowed_file_paths,
            )

        if existing == 0:
            start_download()
            return

        preview_limit = 12
        preview_items = [
            f"{source}  →  {Path(destination) / Path(*PurePosixPath(target).parts)}"
            for source, target in list(file_map.items())[:preview_limit]
        ]
        preview = "\n".join(preview_items)
        if len(file_map) > preview_limit:
            preview += f"\n… и ещё {len(file_map) - preview_limit} файлов"

        message = (
            f"Репозиторий: {repository.get('full_name', '')}\n"
            f"Ветка: {branch}\n"
            f"Будут скачаны только эти файлы ({len(file_map)}):\n\n"
            f"{preview}\n\n"
            f"Файлов для замены: {existing}\n\n"
            f"Папка сохранения:\n{destination}\n\n"
            "Продолжить?"
        )
        self._show_confirm(
            "Подтверждение замены файлов",
            message,
            start_download,
            "Заменить",
        )

    def _start_download(self, file_map, repository, branch, destination, allowed_file_paths):
        file_map = dict(file_map)
        allowed_file_paths = frozenset(allowed_file_paths)
        api = self.github

        if not api or not file_map:
            return

        self.install_button.setEnabled(False)
        self.track_folder_button.setEnabled(False)
        self.repo_refresh.setEnabled(False)
        self.repo_list.setEnabled(False)
        self.tree.setEnabled(False)
        self.select_all_button.setEnabled(False)
        self.clear_selection_button.setEnabled(False)
        self.install_progress.setRange(0, len(file_map))
        self.install_progress.setValue(0)
        self.install_progress.show()
        self.main_status.setText("Подготавливаю загрузку...")

        def task(progress):
            return download_files(
                api,
                repository,
                branch,
                file_map,
                destination,
                progress,
                allowed_file_paths=allowed_file_paths,
            )

        def progress(current, total, repository_path):
            self.install_progress.setRange(0, max(1, total))
            self.install_progress.setValue(current)
            self.main_status.setText(f"Загрузка {current}/{total} · {repository_path}")

        def restore_controls():
            self.repo_refresh.setEnabled(True)
            self.repo_list.setEnabled(True)
            self.tree.setEnabled(True)
            self.select_all_button.setEnabled(True)
            self.clear_selection_button.setEnabled(True)
            self.install_progress.hide()
            self.update_selection_count()

        def success(result):
            restore_controls()
            message = f"Скачано: {result['completed']} из {result['total']} файлов."
            if result["failures"]:
                details = "\n".join(result["failures"][:10])
                self._show_notice("Загрузка завершена с ошибками", message + "\n\n" + details)
                self.main_status.setText(f"{message} Ошибок: {len(result['failures'])}")
            else:
                self.selected_files.clear()
                self.selected_folders.clear()
                self._sync_tree_check_states()
                self.update_selection_count()
                self._show_notice("Загрузка завершена", message)
                self.main_status.setText(message)

        def failure(message):
            restore_controls()
            self.update_selection_count()
            self.main_status.setText(message)
            self._show_notice("Ошибка загрузки", message)

        self._run_async(task, success, failure, progress)

    def _load_tracked_addons(self):
        try:
            records = json.loads(self.settings.value("tracked_addons", "[]"))
            if not isinstance(records, list):
                records = []
        except (TypeError, ValueError):
            records = []
        self.tracked_addons = [
            record for record in records
            if isinstance(record, dict)
            and record.get("id")
            and record.get("repository")
            and record.get("branch")
            and record.get("folder")
            and record.get("local_path")
            and isinstance(record.get("snapshot", {}), dict)
        ]

    def _save_tracked_addons(self):
        self.settings.setValue(
            "tracked_addons",
            json.dumps(self.tracked_addons, ensure_ascii=False),
        )

    def refresh_tracked_list(self):
        if not hasattr(self, "tracked_list"):
            return
        selected = self._selected_tracker()
        selected_id = selected.get("id") if selected else None
        self.tracked_list.clear()

        for tracker in self.tracked_addons:
            pending = tracker.get("pending") or {}
            changes = pending.get("changes") or {}
            pending_count = len(changes.get("added", [])) + len(changes.get("modified", []))
            removed_count = len(changes.get("removed", []))
            status = tracker.get("status") or "Отслеживается"
            if pending:
                status = f"Есть изменения: {pending_count} файлов"
                if removed_count:
                    status += f", удалено в GitHub: {removed_count}"

            title = f"{tracker.get('repository')}\n{tracker.get('branch')} · {tracker.get('folder')}"
            detail = f"{status}\nЛокально: {tracker.get('local_path')}"
            item = QListWidgetItem(f"{title}\n{detail}")
            item.setData(Qt.ItemDataRole.UserRole, tracker.get("id"))
            item.setToolTip(f"{tracker.get('repository')}\n{tracker.get('folder')}\n{tracker.get('local_path')}")
            item.setIcon(icon("folder-check" if pending else "folder", "#e3b341" if pending else "#3fb950", 16))
            item.setSizeHint(QSize(600, 82))
            self.tracked_list.addItem(item)
            if tracker.get("id") == selected_id:
                self.tracked_list.setCurrentItem(item)

        if not self.tracked_addons:
            self.tracked_status.setText(
                "Пока нет отслеживаемых папок. Выбери папку в режиме скачивания и нажми «Отслеживать папку»."
            )
        elif not self.github:
            self.tracked_status.setText("Подключи GitHub, чтобы проверять изменения.")
        else:
            self.tracked_status.setText(
                f"Отслеживается папок: {len(self.tracked_addons)} · автоматическая проверка раз в 5 минут."
            )
        self._update_tracked_actions()

    def _selected_tracker(self):
        if not hasattr(self, "tracked_list"):
            return None
        item = self.tracked_list.currentItem()
        if item is None:
            return None
        tracker_id = item.data(Qt.ItemDataRole.UserRole)
        return next((entry for entry in self.tracked_addons if entry.get("id") == tracker_id), None)

    def _update_tracked_actions(self, row=-1):
        tracker = self._selected_tracker()
        pending = bool(tracker and tracker.get("pending"))
        self.tracked_update_button.setEnabled(pending and bool(self.github))
        self.tracked_remove_button.setEnabled(bool(tracker))
        self.tracked_check_button.setEnabled(bool(self.github and self.tracked_addons))

    def track_selected_folder(self):
        if not self.github or not self.selected_repository:
            return
        files = self.selected_file_paths()
        folders = tuple(self.selected_folders)
        if len(folders) != 1:
            self._show_notice(
                "Выбери одну папку",
                "Для отслеживания отметь галочкой ровно одну папку в дереве репозитория.",
            )
            return

        folder = folders[0]
        if not files or not all(path.startswith(folder + "/") for path in files):
            self._show_notice(
                "Папка не выбрана целиком",
                "Для отслеживания папки выбери её целиком, без отдельных файлов за её пределами.",
            )
            return

        tracker = {
            "id": f"{self.selected_repository.get('full_name')}|{self.selected_repository.get('default_branch') or 'main'}|{folder}",
            "repository": self.selected_repository.get("full_name", ""),
            "branch": self.selected_repository.get("default_branch") or "main",
            "folder": folder,
        }
        self.pending_tracker = tracker
        self.folder_browser_mode = "tracking"

        target = Path(self.download_path) / PurePosixPath(folder).name
        start = target if target.is_dir() else target.parent
        self.folder_drive_combo.blockSignals(True)
        self.folder_drive_combo.clear()
        for drive in QDir.drives():
            drive_path = drive.absoluteFilePath()
            self.folder_drive_combo.addItem(drive_path, drive_path)
        drive_index = self._folder_drive_index(start.anchor or QDir.rootPath())
        if drive_index >= 0:
            self.folder_drive_combo.setCurrentIndex(drive_index)
        self.folder_drive_combo.blockSignals(False)

        self._show_modal(
            "Отслеживание папки",
            f"Git-Updater будет сверять файлы папки {folder} с репозиторием {tracker['repository']}.\n\nУкажи локальную папку аддона. Приложение проверит фактическое содержимое файлов и предложит скачать отсутствующие или отличающиеся версии после подтверждения.",
            [
                ("Отмена", self._hide_modal, "flatButton", "close"),
                ("Отслеживать", self._accept_folder_browser, "primaryButton", "folder-check"),
            ],
        )
        self.folder_browser_panel.show()
        self._set_folder_browser_root(str(start))
        self.folder_path_edit.setText(str(target))
        self.folder_browser_status.setText("Выбранная локальная папка будет использоваться для обновлений.")
        self.folder_browser_panel.show()

    def _register_tracked_folder(self, tracker, local_path):
        if not tracker or not self.github:
            return
        api = self.github
        repository = tracker["repository"]
        branch = tracker["branch"]
        folder = tracker["folder"]
        self.main_status.setText(f"Проверяю локальные файлы {folder}...")

        def task(progress):
            entries = api.repository_tree(repository, branch)
            snapshot = folder_snapshot(entries, folder)
            if not snapshot:
                raise RuntimeError("В выбранной папке не найдено файлов для отслеживания.")
            local_snapshot = local_folder_snapshot(local_path)
            return {
                "snapshot": snapshot,
                "local_changes": compare_local_to_remote(snapshot, local_snapshot),
            }

        def success(result):
            tracker_id = tracker["id"]
            snapshot = result["snapshot"]
            local_changes = result["local_changes"]
            has_local_changes = bool(local_changes["added"] or local_changes["modified"])
            pending = {
                "snapshot": snapshot,
                "changes": local_changes,
            } if has_local_changes else None
            change_count = len(local_changes["added"]) + len(local_changes["modified"])
            existing = next(
                (entry for entry in self.tracked_addons if entry.get("id") == tracker_id),
                None,
            )
            record = {
                **tracker,
                "local_path": str(local_path),
                "snapshot": snapshot,
                "pending": pending,
                "prompted": False,
                "status": f"Нужно обновить локально: {change_count} файлов" if has_local_changes else "Актуально",
                "last_checked": datetime.now().isoformat(timespec="seconds"),
            }
            if existing:
                self.tracked_addons[self.tracked_addons.index(existing)] = record
            else:
                self.tracked_addons.append(record)
            self._save_tracked_addons()
            self.refresh_tracked_list()
            self.navigate(1)
            if pending:
                self.main_status.setText(f"Найдены локальные расхождения: {change_count} файлов")
                QTimer.singleShot(250, lambda value=tracker_id: self._prompt_tracker_update(value))
            else:
                self._show_notice(
                    "Папка отслеживается",
                    f"{folder} закреплена. Содержимое локальных файлов совпадает с GitHub.",
                )
                self.main_status.setText(f"Отслеживание включено: {folder}")

        def failure(message):
            self.main_status.setText(message)
            self._show_notice("Не удалось включить отслеживание", message)

        self._run_async(task, success, failure)

    def check_tracked_updates(self):
        if not self.github or not self.tracked_addons:
            self._update_tracked_actions()
            return

        groups = {}
        for tracker in self.tracked_addons:
            key = (tracker.get("repository"), tracker.get("branch"))
            groups.setdefault(key, []).append(dict(tracker))

        api = self.github
        for (repository, branch), trackers in groups.items():
            group_key = f"{repository}|{branch}"
            if group_key in self._watch_checks:
                continue
            self._watch_checks.add(group_key)

            def task(progress, repository=repository, branch=branch, trackers=trackers):
                entries = api.repository_tree(repository, branch)
                results = {}
                for tracker in trackers:
                    snapshot = folder_snapshot(entries, tracker["folder"])
                    local_snapshot = local_folder_snapshot(tracker["local_path"])
                    results[tracker["id"]] = {
                        "snapshot": snapshot,
                        "local_changes": compare_local_to_remote(snapshot, local_snapshot),
                    }
                return results

            def success(results, group_key=group_key):
                self._watch_checks.discard(group_key)
                for tracker_id, result in results.items():
                    self._tracked_snapshot_received(
                        tracker_id,
                        result["snapshot"],
                        result["local_changes"],
                    )

            def failure(message, group_key=group_key, trackers=trackers):
                self._watch_checks.discard(group_key)
                for tracked in trackers:
                    current = next((item for item in self.tracked_addons if item.get("id") == tracked["id"]), None)
                    if current and not current.get("pending"):
                        current["status"] = "Ошибка проверки: " + message
                self._save_tracked_addons()
                self.refresh_tracked_list()

            self._run_async(task, success, failure)

    def _tracked_snapshot_received(self, tracker_id, snapshot, local_changes=None):
        tracker = next(
            (item for item in self.tracked_addons if item.get("id") == tracker_id),
            None,
        )
        if tracker is None:
            return

        remote_changes = compare_snapshots(tracker.get("snapshot", {}), snapshot)
        local_changes = local_changes or {}
        changes = {
            "added": sorted(set(local_changes.get("added", []))),
            "modified": sorted(set(local_changes.get("modified", []))),
            "removed": remote_changes["removed"],
        }
        has_changes = any(changes.values())
        previous_pending = tracker.get("pending") or {}

        if not has_changes:
            if previous_pending:
                tracker["pending"] = None
                tracker["prompted"] = False
                tracker["status"] = "Локальные файлы синхронизированы"
            else:
                tracker["status"] = "Актуально"
        else:
            same_pending = (
                previous_pending.get("snapshot") == snapshot
                and previous_pending.get("changes") == changes
            )
            if not same_pending:
                tracker["pending"] = {"snapshot": snapshot, "changes": changes}
                tracker["prompted"] = False
            counts = len(changes["added"]) + len(changes["modified"])
            tracker["status"] = f"Есть расхождения: {counts} файлов"
            if changes["removed"]:
                tracker["status"] += f", удалено в GitHub: {len(changes['removed'])}"

        tracker["last_checked"] = datetime.now().isoformat(timespec="seconds")
        self._save_tracked_addons()
        self.refresh_tracked_list()

        if tracker.get("pending") and not tracker.get("prompted") and not self.modal_overlay.isVisible():
            QTimer.singleShot(250, lambda value=tracker_id: self._prompt_tracker_update(value))

    def _prompt_tracker_update(self, tracker_id):
        tracker = next(
            (item for item in self.tracked_addons if item.get("id") == tracker_id),
            None,
        )
        if tracker is None or not tracker.get("pending") or self.modal_overlay.isVisible():
            return

        pending = tracker["pending"]
        changes = pending.get("changes") or {}
        added = changes.get("added", [])
        modified = changes.get("modified", [])
        removed = changes.get("removed", [])
        changed_paths = added + modified
        preview = "\n".join(changed_paths[:12])
        if len(changed_paths) > 12:
            preview += f"\n… и ещё {len(changed_paths) - 12} файлов"
        if not preview:
            preview = "Файлы в папке удалены из GitHub."

        message = (
            f"Аддон: {tracker['folder']}\n"
            f"Репозиторий: {tracker['repository']}\n\n"
            f"Новых файлов: {len(added)}\n"
            f"Изменённых файлов: {len(modified)}\n"
            f"Удалённых в GitHub: {len(removed)}\n\n"
            f"{preview}\n\n"
            "Будут загружены только новые и изменённые файлы. Файлы, удалённые из GitHub, останутся на компьютере."
        )
        tracker["prompted"] = True
        self._save_tracked_addons()
        self._show_modal(
            "Обнаружены изменения аддона",
            message,
            [
                ("Позже", lambda: self._defer_tracker_update(tracker_id), "flatButton", "clock"),
                ("Подтвердить замену", lambda: self._apply_tracked_update(tracker_id), "primaryButton", "download"),
            ],
        )

    def _defer_tracker_update(self, tracker_id):
        tracker = next((item for item in self.tracked_addons if item.get("id") == tracker_id), None)
        if tracker:
            tracker["prompted"] = True
            self._save_tracked_addons()
            self.refresh_tracked_list()
        self._hide_modal()

    def update_selected_tracker(self):
        tracker = self._selected_tracker()
        if tracker:
            self._apply_tracked_update(tracker["id"])

    def _apply_tracked_update(self, tracker_id):
        tracker = next((item for item in self.tracked_addons if item.get("id") == tracker_id), None)
        if tracker is None or not tracker.get("pending") or not self.github:
            self._hide_modal()
            return

        pending = tracker["pending"]
        changes = pending.get("changes") or {}
        changed_paths = changes.get("added", []) + changes.get("modified", [])
        new_snapshot = pending.get("snapshot") or {}
        remote_map = tracked_remote_paths(tracker["folder"], changed_paths)
        self._hide_modal()

        if not remote_map:
            tracker["snapshot"] = new_snapshot
            tracker["pending"] = None
            tracker["prompted"] = False
            tracker["status"] = (
                f"Актуально · удалённых в GitHub файлов: {len(changes.get('removed', []))}; "
                "локальные копии сохранены"
            )
            self._save_tracked_addons()
            self.refresh_tracked_list()
            self._show_notice("Состояние обновлено", tracker["status"])
            return

        api = self.github
        repository = {"full_name": tracker["repository"]}
        branch = tracker["branch"]
        destination = tracker["local_path"]
        allowed = tuple(remote_map)
        self.tracked_update_button.setEnabled(False)
        self.tracked_check_button.setEnabled(False)
        self.main_status.setText(f"Обновляю аддон {tracker['folder']}...")

        def task(progress):
            return download_files(
                api,
                repository,
                branch,
                remote_map,
                destination,
                progress,
                allowed_file_paths=allowed,
            )

        def progress(current, total, path):
            self.main_status.setText(f"Обновление аддона {current}/{total} · {path}")

        def success(result):
            if result["failures"]:
                tracker["status"] = "Ошибка обновления"
                self._save_tracked_addons()
                self.refresh_tracked_list()
                self.tracked_check_button.setEnabled(True)
                details = "\n".join(result["failures"][:10])
                self._show_notice(
                    "Не все файлы обновлены",
                    f"Скачано: {result['completed']} из {result['total']} файлов. Контрольная версия не изменена, чтобы можно было повторить попытку.\n\n{details}",
                )
                return

            tracker["snapshot"] = new_snapshot
            tracker["pending"] = None
            tracker["prompted"] = False
            removed = len(changes.get("removed", []))
            tracker["status"] = "Актуально"
            if removed:
                tracker["status"] += f" · удалено в GitHub: {removed}, локальные файлы оставлены"
            tracker["last_checked"] = datetime.now().isoformat(timespec="seconds")
            self._save_tracked_addons()
            self.refresh_tracked_list()
            self.tracked_check_button.setEnabled(True)
            self.main_status.setText(f"Аддон обновлён: {tracker['folder']}")
            self._show_notice(
                "Аддон обновлён",
                f"Загружено изменённых и новых файлов: {result['completed']}. Удалённые на GitHub файлы не удалялись с компьютера.",
            )

        def failure(message):
            self.tracked_check_button.setEnabled(True)
            tracker["status"] = "Ошибка обновления: " + message
            self._save_tracked_addons()
            self.refresh_tracked_list()
            self._show_notice("Ошибка обновления аддона", message)

        self._run_async(task, success, failure, progress)

    def remove_selected_tracker(self):
        tracker = self._selected_tracker()
        if tracker is None:
            return
        self._show_confirm(
            "Открепить папку",
            f"Перестать отслеживать {tracker['folder']} из {tracker['repository']}? Локальные файлы не будут удалены.",
            lambda: self._remove_tracker(tracker["id"]),
            "Открепить",
        )

    def _remove_tracker(self, tracker_id):
        self.tracked_addons = [
            item for item in self.tracked_addons
            if item.get("id") != tracker_id
        ]
        self._save_tracked_addons()
        self.refresh_tracked_list()
        self._hide_modal()

    def closeEvent(self, event):
        self.login_timer.stop()
        self.game_state_timer.stop()
        process = self.login_process
        self.login_process = None
        if process is not None and process.state() == QProcess.ProcessState.Running:
            process.terminate()
            QTimer.singleShot(900, lambda: process.kill() if process.state() == QProcess.ProcessState.Running else None)
        super().closeEvent(event)
