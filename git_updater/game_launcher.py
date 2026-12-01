import re
import subprocess
import sys
from pathlib import Path


MAP_PATTERN = re.compile(r"^[A-Za-z0-9_.-]+(?:/[A-Za-z0-9_.-]+)*$")
EXECUTABLE_CANDIDATES = (
    "gmod.exe",
    "gmod_win64.exe",
    "bin/win64/gmod.exe",
    "bin/gmod.exe",
    "hl2.exe",
)


def find_gmod_installation(addons_folder):
    raw_path = str(addons_folder or "").strip().strip('"')
    if not raw_path:
        raise ValueError("Укажи путь к папке .../garrysmod/addons.")

    addons_path = Path(raw_path).expanduser().resolve(strict=True)
    if not addons_path.is_dir():
        raise ValueError("Выбранный путь не является папкой.")
    if addons_path.name.casefold() != "addons" or addons_path.parent.name.casefold() != "garrysmod":
        raise ValueError("Нужна именно папка GarrysMod/garrysmod/addons.")

    game_root = addons_path.parent.parent
    if not game_root.is_dir():
        raise ValueError("Корневая папка Garry's Mod не найдена.")

    for relative_path in EXECUTABLE_CANDIDATES:
        executable = game_root / relative_path
        if executable.is_file():
            return game_root, executable.resolve()

    raise ValueError("В корне игры не найден gmod.exe, gmod_win64.exe или hl2.exe.")


def build_gmod_arguments(executable, map_name="", display_mode="fullscreen", resolution="", skip_intro=True):
    executable = Path(executable)
    if display_mode not in ("fullscreen", "windowed"):
        raise ValueError("Неизвестный режим окна.")

    arguments = ["-steam"]
    if executable.name.casefold() == "hl2.exe" or executable.parent.name.casefold() in ("bin", "win64"):
        arguments.extend(("-game", "garrysmod"))

    arguments.append("-fullscreen" if display_mode == "fullscreen" else "-windowed")

    resolution_value = str(resolution or "").strip().lower()
    if resolution_value:
        match = re.fullmatch(r"(\d{3,4})x(\d{3,4})", resolution_value)
        if not match:
            raise ValueError("Разрешение должно быть в формате 1920x1080.")
        width, height = (int(match.group(1)), int(match.group(2)))
        if not (640 <= width <= 7680 and 480 <= height <= 4320):
            raise ValueError("Разрешение выходит за допустимые пределы.")
        arguments.extend(("-w", str(width), "-h", str(height)))

    normalized_map = str(map_name or "").strip()
    if normalized_map:
        if "\\" in normalized_map or not MAP_PATTERN.fullmatch(normalized_map) or any(part in ("", ".", "..") for part in normalized_map.split("/")):
            raise ValueError("Некорректное имя карты. Используй латинские буквы, цифры, дефис, точку или подчёркивание.")
        arguments.extend(("+map", normalized_map))

    if skip_intro:
        arguments.append("-novid")

    return arguments


def launch_gmod(addons_folder, map_name="", display_mode="fullscreen", resolution="", skip_intro=True, popen=None):
    game_root, executable = find_gmod_installation(addons_folder)
    arguments = build_gmod_arguments(
        executable,
        map_name=map_name,
        display_mode=display_mode,
        resolution=resolution,
        skip_intro=skip_intro,
    )

    process_flags = 0
    if sys.platform == "win32":
        process_flags = getattr(subprocess, "DETACHED_PROCESS", 0) | getattr(subprocess, "CREATE_NEW_PROCESS_GROUP", 0)

    process_factory = popen or subprocess.Popen
    process = process_factory(
        [str(executable), *arguments],
        cwd=str(game_root),
        stdin=subprocess.DEVNULL,
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL,
        close_fds=True,
        creationflags=process_flags,
    )
    return process, game_root, executable, arguments
