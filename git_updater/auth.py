import os
import shutil
import subprocess
import sys
from pathlib import Path


class GitHubAuth:
    def __init__(self):
        self.login_process = None

    def executable(self):
        candidates = []

        if getattr(sys, "frozen", False):
            candidates.append(Path(getattr(sys, "_MEIPASS", "")) / "vendor" / "gh" / "gh.exe")

        base = Path(__file__).resolve().parent.parent
        candidates.append(base / "vendor" / "gh" / "gh.exe")

        for candidate in candidates:
            if candidate.is_file():
                return str(candidate)

        return shutil.which("gh")

    def available(self):
        return bool(self.executable())

    def _run(self, arguments, timeout=15, input_text=None):
        executable = self.executable()
        if not executable:
            raise RuntimeError("GitHub CLI не найден. Используй готовую сборку Git-Updater.")

        startupinfo = None
        creationflags = 0

        if os.name == "nt":
            startupinfo = subprocess.STARTUPINFO()
            startupinfo.dwFlags |= subprocess.STARTF_USESHOWWINDOW
            creationflags = getattr(subprocess, "CREATE_NO_WINDOW", 0)

        result = subprocess.run(
            [executable, *arguments],
            capture_output=True,
            input=input_text,
            text=True,
            encoding="utf-8",
            errors="replace",
            timeout=timeout,
            startupinfo=startupinfo,
            creationflags=creationflags
        )

        if result.returncode != 0:
            message = (result.stderr or result.stdout or "Команда GitHub CLI завершилась с ошибкой.").strip()
            raise RuntimeError(message)

        return result.stdout.strip()

    def is_authenticated(self):
        if not self.available():
            return False
        try:
            self._run(["auth", "status", "--hostname", "github.com"])
            return True
        except (RuntimeError, subprocess.SubprocessError, OSError):
            return False

    def token(self):
        return self._run(["auth", "token", "--hostname", "github.com"])

    def start_login(self):
        executable = self.executable()
        if not executable:
            raise RuntimeError("GitHub CLI не найден. Запусти приложение из готовой сборки.")

        arguments = [
            executable,
            "auth",
            "login",
            "--hostname",
            "github.com",
            "--git-protocol",
            "https",
            "--web",
            "--clipboard"
        ]

        creationflags = getattr(subprocess, "CREATE_NO_WINDOW", 0) if os.name == "nt" else 0
        self.login_process = subprocess.Popen(
            arguments,
            stdin=subprocess.DEVNULL,
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL,
            creationflags=creationflags
        )
        return self.login_process

    def logout(self, username=None):
        arguments = ["auth", "logout", "--hostname", "github.com"]
        if username:
            arguments.extend(["--user", username])
        self._run(arguments, timeout=30, input_text="y\n")
