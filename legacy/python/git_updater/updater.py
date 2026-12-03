import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import urllib.request
from pathlib import Path


RELEASE_API = "https://api.github.com/repos/gamooda/Git-Updater/releases/latest"
USER_AGENT = "Git-Updater-Updater"


def version_tuple(value):
    numbers = [int(item) for item in re.findall(r"\d+", str(value or ""))[:4]]
    return tuple((numbers + [0, 0, 0, 0])[:4])


def build_restart_environment(environment=None):
    result = dict(os.environ if environment is None else environment)
    result["PYINSTALLER_RESET_ENVIRONMENT"] = "1"
    return result


def check_latest_release(current_version, opener=None):
    request = urllib.request.Request(
        RELEASE_API,
        headers={
            "Accept": "application/vnd.github+json",
            "User-Agent": USER_AGENT + "/" + str(current_version),
            "X-GitHub-Api-Version": "2022-11-28",
        },
    )
    open_url = opener or urllib.request.urlopen
    with open_url(request, timeout=25) as response:
        payload = response.read(2 * 1024 * 1024 + 1)
    if not payload or len(payload) > 2 * 1024 * 1024:
        raise RuntimeError("Ответ GitHub Releases пустой или слишком большой.")
    release = json.loads(payload.decode("utf-8"))
    if not isinstance(release, dict):
        raise RuntimeError("GitHub вернул некорректные данные релиза.")

    tag = str(release.get("tag_name") or "").strip()
    latest_version = tag[1:] if tag.lower().startswith("v") else tag
    assets = release.get("assets") if isinstance(release.get("assets"), list) else []
    asset = next(
        (
            item for item in assets
            if isinstance(item, dict)
            and str(item.get("name") or "").lower() == "git-updater.exe"
            and str(item.get("browser_download_url") or "").startswith("https://github.com/")
        ),
        None,
    )
    available = version_tuple(latest_version) > version_tuple(current_version)
    if available and asset is None:
        raise RuntimeError("В новом релизе отсутствует Git-Updater.exe.")

    return {
        "phase": "available" if available else "up_to_date",
        "current_version": str(current_version),
        "latest_version": latest_version or str(current_version),
        "latest_tag": tag,
        "release_url": str(release.get("html_url") or ""),
        "asset_url": str(asset.get("browser_download_url") or "") if asset else "",
        "digest": str(asset.get("digest") or "") if asset else "",
        "update_available": available,
    }


def download_update(asset_url, digest="", progress=None):
    if not str(asset_url or "").startswith("https://github.com/"):
        raise RuntimeError("Недопустимый адрес файла обновления.")

    request = urllib.request.Request(
        asset_url,
        headers={"User-Agent": USER_AGENT, "Accept": "application/octet-stream"},
    )
    destination = None
    downloaded = 0
    hasher = hashlib.sha256()

    try:
        with urllib.request.urlopen(request, timeout=45) as response:
            total = int(response.headers.get("Content-Length") or 0)
            if total > 250 * 1024 * 1024:
                raise RuntimeError("Размер обновления превышает допустимый предел.")
            handle, name = tempfile.mkstemp(prefix="Git-Updater-", suffix=".exe")
            destination = Path(name)
            with os.fdopen(handle, "wb") as output:
                while True:
                    chunk = response.read(256 * 1024)
                    if not chunk:
                        break
                    downloaded += len(chunk)
                    if downloaded > 250 * 1024 * 1024:
                        raise RuntimeError("Размер обновления превышает допустимый предел.")
                    hasher.update(chunk)
                    output.write(chunk)
                    if callable(progress):
                        progress(downloaded, total, "Скачано %.1f МБ" % (downloaded / 1048576))

        if downloaded < 1024 or total and downloaded != total:
            raise RuntimeError("Файл обновления скачан не полностью.")
        with destination.open("rb") as source:
            if source.read(2) != b"MZ":
                raise RuntimeError("GitHub вернул файл, который не является Windows EXE.")

        expected = str(digest or "").strip().lower()
        if expected.startswith("sha256:"):
            expected = expected.split(":", 1)[1]
        if expected and hasher.hexdigest().lower() != expected:
            raise RuntimeError("Контрольная сумма обновления не совпадает.")

        return str(destination)
    except Exception:
        if destination is not None:
            try:
                destination.unlink(missing_ok=True)
            except OSError:
                pass
        raise


def launch_update(downloaded_file, executable_path=None, process_id=None):
    if os.name != "nt":
        raise RuntimeError("Автоматическое обновление доступно только в Windows.")

    target = Path(executable_path or sys.executable).expanduser().resolve()
    source = Path(downloaded_file).expanduser().resolve()
    if not target.is_file() or target.suffix.lower() != ".exe":
        raise RuntimeError("Не удалось определить путь к запущенному EXE.")
    if not source.is_file():
        raise RuntimeError("Скачанный файл обновления не найден.")
    with source.open("rb") as file:
        if file.read(2) != b"MZ":
            raise RuntimeError("Файл обновления повреждён.")

    staged = target.with_name(target.name + ".git-updater-new")
    backup = target.with_name(target.name + ".git-updater-backup")
    shutil.copy2(source, staged)

    def quoted(value):
        return '"' + str(value).replace('"', '""') + '"'

    current_pid = int(process_id or os.getpid())
    script = "\r\n".join((
        "Option Explicit",
        "Dim fso, shell, svc, processes, processId, targetExe, stagedExe, backupExe, scriptPath",
        "Set fso = CreateObject(\"Scripting.FileSystemObject\")",
        "Set shell = CreateObject(\"WScript.Shell\")",
        "Set svc = GetObject(\"winmgmts:\\\\.\\root\\cimv2\")",
        "processId = " + str(current_pid),
        "targetExe = " + quoted(target),
        "stagedExe = " + quoted(staged),
        "backupExe = " + quoted(backup),
        "scriptPath = WScript.ScriptFullName",
        "Do",
        "  Set processes = svc.ExecQuery(\"SELECT ProcessId FROM Win32_Process WHERE ProcessId = \" & processId)",
        "  If processes.Count = 0 Then Exit Do",
        "  WScript.Sleep 400",
        "Loop",
        "On Error Resume Next",
        "If fso.FileExists(backupExe) Then fso.DeleteFile backupExe, True",
        "Err.Clear",
        "If fso.FileExists(targetExe) Then fso.MoveFile targetExe, backupExe",
        "If Err.Number <> 0 Then WScript.Quit 2",
        "Err.Clear",
        "fso.MoveFile stagedExe, targetExe",
        "If Err.Number <> 0 Then",
        "  If fso.FileExists(backupExe) Then fso.MoveFile backupExe, targetExe",
        "  WScript.Quit 3",
        "End If",
        "Err.Clear",
        "If Not fso.FileExists(targetExe) Then",
        "  If fso.FileExists(backupExe) Then fso.MoveFile backupExe, targetExe",
        "  WScript.Quit 4",
        "End If",
        "shell.Run Chr(34) & targetExe & Chr(34) & \" --restore-window\", 1, False",
        "WScript.Sleep 7000",
        "If fso.FileExists(backupExe) Then fso.DeleteFile backupExe, True",
        "WScript.Sleep 500",
        "If fso.FileExists(scriptPath) Then fso.DeleteFile scriptPath, True",
    ))

    handle, script_name = tempfile.mkstemp(
        prefix="Git-Updater-update-",
        suffix=".vbs",
        dir=tempfile.gettempdir(),
    )
    script_path = Path(script_name)
    try:
        with os.fdopen(handle, "w", encoding="utf-16", newline="") as file:
            file.write(script)
        startupinfo = subprocess.STARTUPINFO()
        startupinfo.dwFlags |= subprocess.STARTF_USESHOWWINDOW
        startupinfo.wShowWindow = subprocess.SW_HIDE
        flags = getattr(subprocess, "DETACHED_PROCESS", 0x00000008) | getattr(subprocess, "CREATE_NO_WINDOW", 0x08000000)
        subprocess.Popen(
            ["wscript.exe", "//B", str(script_path)],
            cwd=str(target.parent),
            startupinfo=startupinfo,
            creationflags=flags,
            close_fds=True,
            env=build_restart_environment(),
        )
        try:
            source.unlink(missing_ok=True)
        except OSError:
            pass
        return str(script_path)
    except Exception:
        try:
            script_path.unlink(missing_ok=True)
        except OSError:
            pass
        try:
            staged.unlink(missing_ok=True)
        except OSError:
            pass
        raise
