import os
from pathlib import Path

from PySide6.QtCore import Qt, QSettings, QTimer, QSize, QThreadPool
from PySide6.QtGui import QColor, QPainter, QPainterPath, QPixmap
from PySide6.QtWidgets import (
    QAbstractItemView,
    QApplication,
    QDialog,
    QFileDialog,
    QFrame,
    QHBoxLayout,
    QLabel,
    QLineEdit,
    QListWidget,
    QListWidgetItem,
    QMainWindow,
    QMessageBox,
    QPushButton,
    QProgressBar,
    QStyle,
    QStackedWidget,
    QTreeWidget,
    QTreeWidgetItem,
    QVBoxLayout,
    QWidget
)

from git_updater.auth import GitHubAuth
from git_updater.github_api import GitHubAPI
from git_updater.installer import install_files
from git_updater.workers import Worker
from git_updater import APP_NAME, APP_VERSION, REPOSITORY_URL


STYLE = """
QMainWindow, QWidget {
    background: #0d1117;
    color: #e6edf3;
    font-family: "Segoe UI";
    font-size: 13px;
}
QFrame#topbar {
    background: #010409;
    border-bottom: 1px solid #30363d;
}
QFrame#sidebar, QFrame#surface, QFrame#setupCard, QFrame#tutorialCard {
    background: #161b22;
    border: 1px solid #30363d;
    border-radius: 9px;
}
QLabel#brandMark {
    background: #238636;
    color: white;
    border-radius: 7px;
    font-size: 17px;
    font-weight: 800;
}
QLabel#title {
    font-size: 16px;
    font-weight: 700;
}
QLabel#heading {
    font-size: 19px;
    font-weight: 700;
}
QLabel#subheading {
    color: #8b949e;
    font-size: 12px;
}
QLabel#muted, QLabel#repoDescription, QLabel#pathDescription {
    color: #8b949e;
}
QLabel#statusGood {
    color: #3fb950;
    font-weight: 600;
}
QLabel#statusBad {
    color: #f85149;
    font-weight: 600;
}
QPushButton {
    background: #21262d;
    border: 1px solid #30363d;
    border-radius: 6px;
    color: #e6edf3;
    padding: 8px 13px;
    min-height: 18px;
}
QPushButton:hover {
    background: #30363d;
    border-color: #8b949e;
}
QPushButton:pressed {
    background: #161b22;
}
QPushButton:focus {
    outline: none;
    border-color: #58a6ff;
}
QPushButton#primary {
    background: #238636;
    border-color: #2ea043;
    color: white;
    font-weight: 650;
}
QPushButton#primary:hover {
    background: #2ea043;
}
QPushButton#primary:disabled {
    background: #21262d;
    border-color: #30363d;
    color: #6e7681;
}
QPushButton#flat {
    background: transparent;
    border-color: transparent;
    color: #8b949e;
}
QPushButton#flat:hover {
    background: #21262d;
    color: #e6edf3;
}
QLineEdit {
    background: #0d1117;
    border: 1px solid #30363d;
    border-radius: 6px;
    padding: 9px 10px;
    color: #e6edf3;
    selection-background-color: #1f6feb;
}
QLineEdit:focus {
    border-color: #58a6ff;
}
QListWidget, QTreeWidget {
    background: #0d1117;
    border: 1px solid #30363d;
    border-radius: 7px;
    outline: 0;
}
QListWidget {
    padding: 4px;
}
QListWidget::item {
    border-radius: 6px;
    padding: 8px;
    min-height: 34px;
}
QListWidget::item:selected {
    background: #1f6feb33;
    border: 1px solid #1f6feb;
    color: #e6edf3;
}
QListWidget::item:hover:!selected {
    background: #161b22;
}
QTreeWidget {
    padding: 7px;
    alternate-background-color: #111820;
}
QTreeWidget::item {
    height: 29px;
    border-radius: 4px;
}
QTreeWidget::item:selected {
    background: #1f6feb33;
}
QHeaderView::section {
    background: #161b22;
    color: #8b949e;
    border: none;
    border-bottom: 1px solid #30363d;
    padding: 7px;
}
QProgressBar {
    background: #21262d;
    border: 1px solid #30363d;
    border-radius: 5px;
    height: 9px;
    text-align: center;
}
QProgressBar::chunk {
    background: #2ea043;
    border-radius: 4px;
}
QScrollBar:vertical {
    background: transparent;
    width: 10px;
    margin: 2px;
}
QScrollBar::handle:vertical {
    background: #30363d;
    border-radius: 5px;
    min-height: 24px;
}
QScrollBar::handle:vertical:hover {
    background: #484f58;
}
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {
    height: 0;
}
QDialog {
    background: #0d1117;
}
"""


def make_label(text="", object_name=None, word_wrap=False):
    label = QLabel(text)
    if object_name:
        label.setObjectName(object_name)
    label.setWordWrap(word_wrap)
    return label


def make_button(text, primary=False, flat=False):
    button = QPushButton(text)
    if primary:
        button.setObjectName("primary")
    elif flat:
        button.setObjectName("flat")
    button.setCursor(Qt.PointingHandCursor)
    button.setFocusPolicy(Qt.NoFocus)
    return button


def circular_avatar(data, size=38):
    pixmap = QPixmap()
    if data:
        pixmap.loadFromData(data)
    if pixmap.isNull():
        pixmap = QPixmap(size, size)
        pixmap.fill(QColor("#30363d"))
        painter = QPainter(pixmap)
        painter.setPen(QColor("#e6edf3"))
        painter.drawText(pixmap.rect(), Qt.AlignCenter, "G")
        painter.end()
    scaled = pixmap.scaled(size, size, Qt.KeepAspectRatioByExpanding, Qt.SmoothTransformation)
    result = QPixmap(size, size)
    result.fill(Qt.transparent)
    painter = QPainter(result)
    painter.setRenderHint(QPainter.Antialiasing)
    mask = QPainterPath()
    mask.addEllipse(0, 0, size, size)
    painter.setClipPath(mask)
    painter.drawPixmap(0, 0, scaled)
    painter.end()
    return result


class TutorialDialog(QDialog):
    def __init__(self, parent=None):
        super().__init__(parent)
        self.setWindowTitle("Знакомство с Git-Updater")
        self.setFixedSize(510, 330)
        self.steps = [
            ("1 / 3 · Репозитории", "Слева отображаются доступные тебе GitHub-репозитории. Выбери нужный проект, чтобы открыть его содержимое."),
            ("2 / 3 · Выбор файлов", "В дереве файлов отмечай целые папки или отдельные файлы. Галочка на папке автоматически выбирает всё её содержимое."),
            ("3 / 3 · Установка", "Нажми «Установить выбранное». Если в репозитории есть папка addons, её содержимое будет установлено прямо в выбранную папку Garry’s Mod addons с заменой файлов.")
        ]
        self.index = 0

        root = QVBoxLayout(self)
        root.setContentsMargins(25, 24, 25, 22)
        root.setSpacing(14)

        self.step_label = make_label("", "subheading")
        self.title_label = make_label("", "heading")
        self.body_label = make_label("", "muted", True)
        self.body_label.setMinimumHeight(78)
        self.indicator = make_label("", "subheading")

        root.addWidget(self.step_label)
        root.addWidget(self.title_label)
        root.addWidget(self.body_label)
        root.addStretch(1)
        root.addWidget(self.indicator)

        actions = QHBoxLayout()
        self.back_button = make_button("Назад", flat=True)
        self.next_button = make_button("Далее", primary=True)
        actions.addWidget(self.back_button)
        actions.addStretch(1)
        actions.addWidget(self.next_button)
        root.addLayout(actions)

        self.back_button.clicked.connect(self.previous)
        self.next_button.clicked.connect(self.advance)
        self.update_step()

    def update_step(self):
        title, body = self.steps[self.index]
        self.step_label.setText(f"ШАГ {self.index + 1} ИЗ 3")
        self.title_label.setText(title)
        self.body_label.setText(body)
        self.indicator.setText("●  " * (self.index + 1) + "○  " * (2 - self.index))
        self.back_button.setEnabled(self.index > 0)
        self.next_button.setText("Начать работу" if self.index == 2 else "Далее")

    def previous(self):
        if self.index > 0:
            self.index -= 1
            self.update_step()

    def advance(self):
        if self.index < 2:
            self.index += 1
            self.update_step()
        else:
            self.accept()


class MainWindow(QMainWindow):
    def __init__(self):
        super().__init__()
        self.setWindowTitle(APP_NAME)
        self.setMinimumSize(980, 640)
        self.resize(1180, 760)
        self.setStyleSheet(STYLE)

        self.settings = QSettings("Gamoda", "Git-Updater")
        self.auth = GitHubAuth()
        self.github = None
        self.user_info = None
        self.repositories = []
        self.selected_repository = None
        self.tree_entries = []
        self.tree_entry_map = {}
        self._tree_update = False
        self._workers = []
        self.pool = QThreadPool.globalInstance()
        self.login_timer = QTimer(self)
        self.login_timer.setInterval(1400)
        self.login_timer.timeout.connect(self.check_login_status)

        self._build_window()
        self._load_saved_path()
        self.initialize_auth()

    def _build_window(self):
        central = QWidget()
        root = QVBoxLayout(central)
        root.setContentsMargins(0, 0, 0, 0)
        root.setSpacing(0)

        topbar = QFrame()
        topbar.setObjectName("topbar")
        top_layout = QHBoxLayout(topbar)
        top_layout.setContentsMargins(20, 10, 20, 10)
        top_layout.setSpacing(11)

        mark = make_label("G", "brandMark")
        mark.setAlignment(Qt.AlignCenter)
        mark.setFixedSize(30, 30)
        title = make_label(APP_NAME, "title")
        version = make_label(f"v{APP_VERSION}", "subheading")

        top_layout.addWidget(mark)
        top_layout.addWidget(title)
        top_layout.addWidget(version)
        top_layout.addStretch(1)

        self.header_avatar = QLabel()
        self.header_avatar.setFixedSize(34, 34)
        self.header_avatar.setPixmap(circular_avatar(b"", 34))
        self.header_user = make_label("Не подключено", "muted")
        top_layout.addWidget(self.header_user)
        top_layout.addWidget(self.header_avatar)

        self.stack = QStackedWidget()
        self.onboarding_page = self._build_onboarding_page()
        self.main_page = self._build_main_page()

        self.stack.addWidget(self.onboarding_page)
        self.stack.addWidget(self.main_page)

        root.addWidget(topbar)
        root.addWidget(self.stack, 1)
        self.setCentralWidget(central)

    def _build_onboarding_page(self):
        page = QWidget()
        outer = QVBoxLayout(page)
        outer.setContentsMargins(50, 34, 50, 36)
        outer.addStretch(1)

        heading = make_label("Добро пожаловать в Git-Updater", "heading")
        subtitle = make_label("Один раз настрой папку аддонов и подключи GitHub. Дальше установка будет занимать пару нажатий.", "subheading", True)
        subtitle.setMaximumWidth(640)

        outer.addWidget(heading, 0, Qt.AlignHCenter)
        outer.addWidget(subtitle, 0, Qt.AlignHCenter)
        outer.addSpacing(24)

        cards = QHBoxLayout()
        cards.setSpacing(14)

        path_card = QFrame()
        path_card.setObjectName("setupCard")
        path_layout = QVBoxLayout(path_card)
        path_layout.setContentsMargins(18, 18, 18, 18)
        path_layout.setSpacing(10)
        path_layout.addWidget(make_label("01  Папка Garry’s Mod", "title"))
        path_layout.addWidget(make_label("Укажи папку addons. Приложение запомнит её для следующих установок.", "muted", True))
        self.path_edit = QLineEdit()
        self.path_edit.setReadOnly(True)
        self.path_edit.setPlaceholderText("Папка addons не выбрана")
        path_layout.addWidget(self.path_edit)
        self.path_button = make_button("Выбрать папку")
        self.path_button.clicked.connect(self.choose_addons_folder)
        path_layout.addWidget(self.path_button)
        self.path_status = make_label("Папка не выбрана", "statusBad")
        path_layout.addWidget(self.path_status)

        github_card = QFrame()
        github_card.setObjectName("setupCard")
        github_layout = QVBoxLayout(github_card)
        github_layout.setContentsMargins(18, 18, 18, 18)
        github_layout.setSpacing(10)
        github_layout.addWidget(make_label("02  Аккаунт GitHub", "title"))
        github_layout.addWidget(make_label("Подключение откроется в браузере. Никаких токенов и настроек OAuth вручную.", "muted", True))
        self.login_button = make_button("Подключить GitHub", primary=True)
        self.login_button.clicked.connect(self.start_login)
        github_layout.addWidget(self.login_button)
        self.login_status = make_label("Аккаунт не подключён", "statusBad")
        self.login_status.setWordWrap(True)
        github_layout.addWidget(self.login_status)
        github_layout.addStretch(1)

        cards.addWidget(path_card, 1)
        cards.addWidget(github_card, 1)
        outer.addLayout(cards)
        outer.addSpacing(16)

        self.continue_button = make_button("Продолжить", primary=True)
        self.continue_button.setEnabled(False)
        self.continue_button.setMinimumWidth(170)
        self.continue_button.clicked.connect(self.finish_setup)
        outer.addWidget(self.continue_button, 0, Qt.AlignHCenter)
        outer.addStretch(1)

        return page

    def _build_main_page(self):
        page = QWidget()
        layout = QHBoxLayout(page)
        layout.setContentsMargins(16, 16, 16, 16)
        layout.setSpacing(14)

        sidebar = QFrame()
        sidebar.setObjectName("sidebar")
        sidebar.setFixedWidth(285)
        side = QVBoxLayout(sidebar)
        side.setContentsMargins(13, 14, 13, 13)
        side.setSpacing(10)

        side.addWidget(make_label("РЕПОЗИТОРИИ", "subheading"))

        search_row = QHBoxLayout()
        self.repo_search = QLineEdit()
        self.repo_search.setPlaceholderText("Найти репозиторий...")
        self.repo_search.textChanged.connect(self.filter_repositories)
        self.repo_refresh = make_button("↻")
        self.repo_refresh.setFixedWidth(38)
        self.repo_refresh.setToolTip("Обновить список репозиториев")
        self.repo_refresh.clicked.connect(self.refresh_repositories)
        search_row.addWidget(self.repo_search, 1)
        search_row.addWidget(self.repo_refresh)
        side.addLayout(search_row)

        self.repo_list = QListWidget()
        self.repo_list.setSelectionMode(QAbstractItemView.SingleSelection)
        self.repo_list.currentRowChanged.connect(self.repository_row_changed)
        side.addWidget(self.repo_list, 1)

        path_frame = QFrame()
        path_frame.setObjectName("surface")
        path_layout = QVBoxLayout(path_frame)
        path_layout.setContentsMargins(11, 10, 11, 10)
        path_layout.setSpacing(5)
        path_layout.addWidget(make_label("ПАПКА УСТАНОВКИ", "subheading"))
        self.main_path_label = make_label("Путь не выбран", "pathDescription", True)
        path_layout.addWidget(self.main_path_label)
        self.change_path_button = make_button("Изменить папку", flat=True)
        self.change_path_button.clicked.connect(self.choose_addons_folder)
        path_layout.addWidget(self.change_path_button)
        side.addWidget(path_frame)

        self.logout_button = make_button("Отключить GitHub", flat=True)
        self.logout_button.clicked.connect(self.disconnect_github)
        side.addWidget(self.logout_button)

        content = QFrame()
        content.setObjectName("surface")
        right = QVBoxLayout(content)
        right.setContentsMargins(17, 15, 17, 15)
        right.setSpacing(11)

        repo_header = QHBoxLayout()
        repo_titles = QVBoxLayout()
        self.repo_title = make_label("Выбери репозиторий", "heading")
        self.repo_description = make_label("Содержимое выбранного проекта появится здесь.", "subheading")
        self.repo_description.setWordWrap(True)
        repo_titles.addWidget(self.repo_title)
        repo_titles.addWidget(self.repo_description)
        repo_header.addLayout(repo_titles, 1)

        self.tree_refresh = make_button("Обновить")
        self.tree_refresh.clicked.connect(self.refresh_tree)
        repo_header.addWidget(self.tree_refresh)
        right.addLayout(repo_header)

        self.tree = QTreeWidget()
        self.tree.setColumnCount(2)
        self.tree.setHeaderLabels(["ФАЙЛЫ И ПАПКИ", "ТИП"])
        self.tree.setColumnWidth(0, 560)
        self.tree.setAlternatingRowColors(True)
        self.tree.setUniformRowHeights(True)
        self.tree.itemChanged.connect(self.tree_item_changed)
        right.addWidget(self.tree, 1)

        bottom = QHBoxLayout()
        self.selection_label = make_label("Выбрано файлов: 0", "muted")
        bottom.addWidget(self.selection_label)
        bottom.addStretch(1)
        self.install_progress = QProgressBar()
        self.install_progress.setFixedWidth(170)
        self.install_progress.setRange(0, 100)
        self.install_progress.setValue(0)
        self.install_progress.hide()
        bottom.addWidget(self.install_progress)
        self.install_button = make_button("Установить выбранное", primary=True)
        self.install_button.clicked.connect(self.install_selected)
        self.install_button.setEnabled(False)
        bottom.addWidget(self.install_button)
        right.addLayout(bottom)

        self.main_status = make_label("Подключение к GitHub...", "subheading")
        right.addWidget(self.main_status)

        layout.addWidget(sidebar)
        layout.addWidget(content, 1)
        return page

    def _load_saved_path(self):
        value = self.settings.value("addons_path", "", str)
        self.addons_path = value if value and Path(value).is_dir() else ""
        self.path_edit.setText(self.addons_path)
        self._update_path_state()

    def _update_path_state(self):
        configured = bool(self.addons_path and Path(self.addons_path).is_dir())
        self.path_status.setText("Папка готова" if configured else "Папка не выбрана или недоступна")
        self.path_status.setObjectName("statusGood" if configured else "statusBad")
        self.path_status.style().unpolish(self.path_status)
        self.path_status.style().polish(self.path_status)
        self.continue_button.setEnabled(configured and self.user_info is not None)
        if hasattr(self, "main_path_label"):
            self.main_path_label.setText(self.addons_path or "Путь не выбран")

    def choose_addons_folder(self):
        start = self.addons_path or str(Path.home())
        selected = QFileDialog.getExistingDirectory(self, "Выбери папку Garry’s Mod addons", start)
        if not selected:
            return

        path = Path(selected)
        if path.name.lower() != "addons":
            answer = QMessageBox.question(
                self,
                "Проверка папки",
                "Выбрана папка не с названием addons. Использовать её как папку установки?",
                QMessageBox.Yes | QMessageBox.No,
                QMessageBox.No
            )
            if answer != QMessageBox.Yes:
                return

        self.addons_path = str(path.resolve())
        self.settings.setValue("addons_path", self.addons_path)
        self.path_edit.setText(self.addons_path)
        self._update_path_state()

    def initialize_auth(self):
        if not self.auth.available():
            self.login_status.setText("GitHub CLI отсутствует. Запусти готовую Windows-сборку.")
            self.login_button.setEnabled(False)
            self.stack.setCurrentWidget(self.onboarding_page)
            return

        if self.auth.is_authenticated():
            self.login_status.setText("Проверяю аккаунт GitHub...")
            self.login_status.setObjectName("statusGood")
            self._load_profile()
        else:
            self.login_status.setText("Аккаунт не подключён")
            self.stack.setCurrentWidget(self.onboarding_page)

    def start_login(self):
        try:
            self.auth.start_login()
        except Exception as error:
            QMessageBox.critical(self, "Ошибка авторизации", str(error))
            return

        self.login_button.setEnabled(False)
        self.login_button.setText("Ожидание подтверждения...")
        self.login_status.setText("Заверши вход в открывшемся окне GitHub CLI и браузере.")
        self.login_status.setObjectName("statusGood")
        self.login_timer.start()

    def check_login_status(self):
        if not self.auth.is_authenticated():
            return
        self.login_timer.stop()
        self.login_status.setText("GitHub подключён. Загружаю профиль...")
        self._load_profile()

    def _load_profile(self):
        try:
            token = self.auth.token()
        except Exception as error:
            self.login_status.setText(str(error))
            self.login_button.setEnabled(True)
            self.login_button.setText("Подключить GitHub")
            return

        api = GitHubAPI(token)

        def task(progress):
            user = api.current_user()
            repos = api.repositories()
            avatar = api.avatar(user.get("avatar_url", "")) if user.get("avatar_url") else b""
            return {"api": api, "user": user, "repos": repos, "avatar": avatar}

        self.login_status.setText("Загружаю профиль и репозитории...")
        self._run_async(
            task,
            self.profile_loaded,
            self.profile_failed
        )

    def profile_loaded(self, result):
        self.github = result["api"]
        self.user_info = result["user"]
        self.repositories = result["repos"]
        username = self.user_info.get("login", "GitHub")
        self.header_user.setText(username)
        self.header_avatar.setPixmap(circular_avatar(result.get("avatar"), 34))
        self.login_status.setText(f"Подключено: {username}")
        self.login_status.setObjectName("statusGood")
        self.login_button.setText("GitHub подключён")
        self.login_button.setEnabled(False)
        self._update_path_state()
        self.populate_repositories()

        if self.addons_path:
            self.stack.setCurrentWidget(self.main_page)
            self.main_status.setText(f"GitHub: {username} · Репозиториев: {len(self.repositories)}")
            if not self.settings.value("tutorial_seen", False, bool):
                QTimer.singleShot(350, self.show_tutorial)
        else:
            self.stack.setCurrentWidget(self.onboarding_page)

    def profile_failed(self, message):
        self.login_status.setText(message)
        self.login_status.setObjectName("statusBad")
        self.login_button.setText("Повторить подключение")
        self.login_button.setEnabled(True)
        self.stack.setCurrentWidget(self.onboarding_page)

    def finish_setup(self):
        if not self.addons_path or not self.user_info:
            return
        self.settings.setValue("tutorial_seen", True)
        self.stack.setCurrentWidget(self.main_page)
        self.main_status.setText(f"GitHub: {self.user_info.get('login', '')} · Репозиториев: {len(self.repositories)}")
        self.show_tutorial()

    def show_tutorial(self):
        dialog = TutorialDialog(self)
        dialog.exec()
        self.settings.setValue("tutorial_seen", True)

    def disconnect_github(self):
        answer = QMessageBox.question(
            self,
            "Отключить GitHub",
            "Завершить сохранённую авторизацию GitHub на этом компьютере?",
            QMessageBox.Yes | QMessageBox.No,
            QMessageBox.No
        )
        if answer != QMessageBox.Yes:
            return
        try:
            self.auth.logout(self.user_info.get("login") if self.user_info else None)
        except Exception as error:
            QMessageBox.warning(self, "Не удалось отключить GitHub", str(error))
            return

        self.github = None
        self.user_info = None
        self.repositories = []
        self.header_user.setText("Не подключено")
        self.header_avatar.setPixmap(circular_avatar(b"", 34))
        self.repo_list.clear()
        self.tree.clear()
        self.stack.setCurrentWidget(self.onboarding_page)
        self.login_status.setText("Аккаунт отключён")
        self.login_status.setObjectName("statusBad")
        self.login_button.setText("Подключить GitHub")
        self.login_button.setEnabled(True)
        self.continue_button.setEnabled(False)

    def _run_async(self, function, on_success, on_failure, on_progress=None):
        worker = Worker(function)
        self._workers.append(worker)

        def success(result):
            if worker in self._workers:
                self._workers.remove(worker)
            on_success(result)

        def failure(message):
            if worker in self._workers:
                self._workers.remove(worker)
            on_failure(message)

        worker.signals.finished.connect(success)
        worker.signals.failed.connect(failure)
        if on_progress:
            worker.signals.progress.connect(on_progress)
        self.pool.start(worker)

    def populate_repositories(self):
        self.repo_list.blockSignals(True)
        self.repo_list.clear()

        for repository in self.repositories:
            full_name = repository.get("full_name", "")
            description = repository.get("description") or "Нет описания"
            item = QListWidgetItem(f"{full_name}\n{description}")
            item.setData(Qt.UserRole, repository)
            item.setToolTip(f"{full_name}\n{description}")
            item.setSizeHint(QSize(230, 58))
            self.repo_list.addItem(item)

        self.repo_list.blockSignals(False)
        self.filter_repositories(self.repo_search.text())

    def filter_repositories(self, text):
        query = text.strip().lower()
        for index in range(self.repo_list.count()):
            item = self.repo_list.item(index)
            repository = item.data(Qt.UserRole) or {}
            haystack = f"{repository.get('full_name', '')} {repository.get('description') or ''}".lower()
            item.setHidden(query not in haystack)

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
            self.main_status.setText(f"Репозиториев: {len(repositories)}")

        def failure(message):
            self.repo_refresh.setEnabled(True)
            self.main_status.setText(message)

        self._run_async(task, success, failure)

    def repository_row_changed(self, row):
        if row < 0:
            return
        item = self.repo_list.item(row)
        repository = item.data(Qt.UserRole)
        if repository:
            self.select_repository(repository)

    def select_repository(self, repository):
        self.selected_repository = repository
        self.repo_title.setText(repository.get("full_name", "Репозиторий"))
        self.repo_description.setText(repository.get("description") or "Нет описания")
        self.tree.clear()
        self.install_button.setEnabled(False)
        self.selection_label.setText("Загружаю дерево файлов...")
        self.main_status.setText(f"Загружаю {repository.get('full_name')}...")

        def task(progress):
            return self.github.repository_tree(
                repository["full_name"],
                repository.get("default_branch") or "main"
            )

        self._run_async(task, self.tree_loaded, self.tree_failed)

    def refresh_tree(self):
        if self.selected_repository:
            self.select_repository(self.selected_repository)

    def tree_loaded(self, entries):
        self.tree_entries = [
            entry for entry in entries
            if entry.get("type") in ("blob", "tree")
        ]
        self.tree_entry_map = {
            entry["path"]: entry
            for entry in self.tree_entries
            if entry.get("type") == "blob"
        }
        self._populate_tree()
        self.install_button.setEnabled(bool(self.tree_entry_map))
        self.selection_label.setText(f"Файлов в репозитории: {len(self.tree_entry_map)}")
        self.main_status.setText("Отметь папки или отдельные файлы для установки.")

    def tree_failed(self, message):
        self.main_status.setText(message)
        self.selection_label.setText("Не удалось загрузить содержимое")

    def _populate_tree(self):
        self._tree_update = True
        self.tree.clear()
        nodes = {}

        for entry in sorted(self.tree_entries, key=lambda value: (value["path"].count("/"), value["path"].lower())):
            path = entry["path"]
            parts = path.split("/")
            parent_item = None
            prefix_parts = []

            for index, part in enumerate(parts):
                prefix_parts.append(part)
                current_path = "/".join(prefix_parts)
                is_leaf = index == len(parts) - 1
                is_folder = not is_leaf or entry.get("type") == "tree"

                if current_path in nodes:
                    item, existing_folder = nodes[current_path]
                    if is_leaf and not existing_folder and not is_folder:
                        item.setText(1, "Файл")
                else:
                    if parent_item is None:
                        item = QTreeWidgetItem(self.tree, [part, "Папка" if is_folder else "Файл"])
                    else:
                        item = QTreeWidgetItem(parent_item, [part, "Папка" if is_folder else "Файл"])
                    item.setData(0, Qt.UserRole, current_path)
                    item.setData(0, Qt.UserRole + 1, is_folder)
                    item.setFlags(item.flags() | Qt.ItemIsUserCheckable | Qt.ItemIsEnabled | Qt.ItemIsSelectable)
                    item.setCheckState(0, Qt.Unchecked)
                    if is_folder:
                        item.setIcon(0, self.style().standardIcon(QStyle.StandardPixmap.SP_DirIcon))
                    else:
                        item.setIcon(0, self.style().standardIcon(QStyle.StandardPixmap.SP_FileIcon))
                    nodes[current_path] = (item, is_folder)

                parent_item = item

        self.tree.expandToDepth(0)
        self._tree_update = False

    def tree_item_changed(self, item, column):
        if self._tree_update or column != 0:
            return

        self._tree_update = True
        state = item.checkState(0)
        is_folder = bool(item.data(0, Qt.UserRole + 1))

        if is_folder and state in (Qt.Checked, Qt.Unchecked):
            self._set_children_state(item, state)

        parent = item.parent()
        while parent:
            child_states = [parent.child(index).checkState(0) for index in range(parent.childCount())]
            if child_states and all(value == Qt.Checked for value in child_states):
                parent.setCheckState(0, Qt.Checked)
            elif child_states and all(value == Qt.Unchecked for value in child_states):
                parent.setCheckState(0, Qt.Unchecked)
            else:
                parent.setCheckState(0, Qt.PartiallyChecked)
            parent = parent.parent()

        self._tree_update = False
        self.update_selection_count()

    def _set_children_state(self, parent, state):
        for index in range(parent.childCount()):
            child = parent.child(index)
            child.setCheckState(0, state)
            self._set_children_state(child, state)

    def _selected_nodes(self):
        result = []

        def walk(item, inherited=False):
            checked = inherited or item.checkState(0) == Qt.Checked
            path = item.data(0, Qt.UserRole)
            is_folder = bool(item.data(0, Qt.UserRole + 1))

            if checked:
                result.append((path, is_folder))
                return

            for index in range(item.childCount()):
                walk(item.child(index), False)

        for index in range(self.tree.topLevelItemCount()):
            walk(self.tree.topLevelItem(index))

        return result

    def selected_file_paths(self):
        selected = self._selected_nodes()
        files = set()

        for path, is_folder in selected:
            if is_folder:
                prefix = path.rstrip("/") + "/"
                files.update(
                    file_path for file_path in self.tree_entry_map
                    if file_path.startswith(prefix)
                )
            elif path in self.tree_entry_map:
                files.add(path)

        return sorted(files)

    def update_selection_count(self):
        files = self.selected_file_paths()
        self.selection_label.setText(f"Выбрано файлов: {len(files)}")

    def install_selected(self):
        if not self.github or not self.selected_repository or not self.addons_path:
            return

        files = self.selected_file_paths()
        if not files:
            QMessageBox.information(self, "Ничего не выбрано", "Отметь папку или файлы, которые нужно установить.")
            return

        root = Path(self.addons_path)
        overwrite_count = 0
        for file_path in files:
            parts = Path(file_path).parts
            if parts and parts[0].lower() == "addons":
                parts = parts[1:]
            if parts and (root.joinpath(*parts)).exists():
                overwrite_count += 1

        text = (
            f"Будет установлено файлов: {len(files)}\n"
            f"Уже существующих файлов для замены: {overwrite_count}\n\n"
            f"Папка назначения:\n{self.addons_path}\n\n"
            "Продолжить?"
        )
        answer = QMessageBox.question(
            self,
            "Подтверждение установки",
            text,
            QMessageBox.Yes | QMessageBox.No,
            QMessageBox.No
        )
        if answer != QMessageBox.Yes:
            return

        repository = self.selected_repository
        branch = repository.get("default_branch") or "main"
        destination = self.addons_path

        self.install_button.setEnabled(False)
        self.tree_refresh.setEnabled(False)
        self.install_progress.setValue(0)
        self.install_progress.show()
        self.main_status.setText("Установка файлов...")

        def task(progress):
            return install_files(
                self.github,
                repository,
                branch,
                files,
                destination,
                progress
            )

        def update_progress(current, total, path):
            self.install_progress.setRange(0, max(total, 1))
            self.install_progress.setValue(current)
            self.main_status.setText(f"Установка {current}/{total}: {path}")

        def success(result):
            self.install_button.setEnabled(True)
            self.tree_refresh.setEnabled(True)
            self.install_progress.hide()
            message = f"Установлено: {result['completed']} из {result['total']} файлов."
            if result["failures"]:
                details = "\n".join(result["failures"][:8])
                QMessageBox.warning(self, "Установка завершена с ошибками", f"{message}\n\n{details}")
                self.main_status.setText(f"{message} Ошибок: {len(result['failures'])}")
            else:
                QMessageBox.information(self, "Готово", message)
                self.main_status.setText(message)

        def failure(message):
            self.install_button.setEnabled(True)
            self.tree_refresh.setEnabled(True)
            self.install_progress.hide()
            self.main_status.setText(message)
            QMessageBox.critical(self, "Ошибка установки", message)

        self._run_async(task, success, failure, update_progress)
