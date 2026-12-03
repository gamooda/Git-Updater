import csv
import io
import os
import re
import subprocess
from pathlib import Path
from urllib.parse import quote


MAP_PATTERN = re.compile(r"^[A-Za-z0-9_.-]+(?:/[A-Za-z0-9_.-]+)*$")
EXECUTABLE_CANDIDATES = (
    "gmod.exe",
    "gmod_win64.exe",
    "bin/win64/gmod.exe",
    "bin/gmod.exe",
    "hl2.exe",
    "bin/win64/hl2.exe",
    "bin/hl2.exe",
    "garrysmod/bin/win64/hl2.exe",
    "garrysmod/bin/hl2.exe",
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

    raise ValueError("В установке не найден gmod.exe или совместимый hl2.exe.")


def find_gmod_process_names(game_root):
    root = Path(game_root).expanduser().resolve()
    names = []
    seen = set()

    for relative_path in EXECUTABLE_CANDIDATES:
        executable = root / relative_path
        if not executable.is_file():
            continue
        name = executable.name
        key = name.casefold()
        if key not in seen:
            seen.add(key)
            names.append(name)

    return tuple(names)


def find_gmod_maps(addons_folder):
    game_root, _ = find_gmod_installation(addons_folder)
    maps_directory = game_root / "garrysmod" / "maps"
    if not maps_directory.is_dir():
        return []

    maps = set()
    try:
        for map_file in maps_directory.rglob("*.bsp"):
            if not map_file.is_file():
                continue
            relative = map_file.relative_to(maps_directory).with_suffix("").as_posix()
            if relative and not any(part in ("", ".", "..") for part in relative.split("/")):
                maps.add(relative)
            if len(maps) >= 3000:
                break
    except OSError:
        return sorted(maps, key=str.casefold)

    return sorted(maps, key=str.casefold)


def is_process_running(process_names):
    if isinstance(process_names, str):
        desired = {process_names.casefold()}
    else:
        desired = {str(name).casefold() for name in process_names if str(name).strip()}

    if not desired:
        return False

    startupinfo = None
    creationflags = 0
    if os.name == "nt":
        startupinfo = subprocess.STARTUPINFO()
        startupinfo.dwFlags |= subprocess.STARTF_USESHOWWINDOW
        creationflags = getattr(subprocess, "CREATE_NO_WINDOW", 0)
        command = ["tasklist", "/FO", "CSV", "/NH"]
    else:
        command = ["ps", "-A", "-o", "comm="]

    try:
        result = subprocess.run(
            command,
            capture_output=True,
            text=True,
            encoding="utf-8",
            errors="replace",
            timeout=4,
            startupinfo=startupinfo,
            creationflags=creationflags,
        )
    except (OSError, subprocess.SubprocessError):
        return False

    if result.returncode != 0:
        return False

    if os.name == "nt":
        try:
            running = {
                row[0].strip().strip('"').casefold()
                for row in csv.reader(io.StringIO(result.stdout))
                if row
            }
        except (csv.Error, ValueError):
            return False
    else:
        running = {
            Path(line.strip()).name.casefold()
            for line in result.stdout.splitlines()
            if line.strip()
        }

    return bool(desired & running)


def build_gmod_arguments(executable, map_name="", display_mode="fullscreen", resolution=""):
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

    return arguments


def launch_gmod(addons_folder, map_name="", display_mode="fullscreen", resolution=""):
    game_root, executable = find_gmod_installation(addons_folder)
    arguments = build_gmod_arguments(
        executable,
        map_name=map_name,
        display_mode=display_mode,
        resolution=resolution,
    )
    launch_parameters = quote(" ".join(arguments), safe="+-._/")
    launch_url = f"steam://run/4000//{launch_parameters}"
    return game_root, executable, arguments, launch_url
