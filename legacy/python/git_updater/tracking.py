import hashlib
import os
from pathlib import Path, PurePosixPath


def folder_snapshot(entries, folder_path):
    folder = str(folder_path or "").strip("/")
    if not folder or any(part in ("", ".", "..") for part in folder.split("/")):
        raise ValueError("Некорректный путь отслеживаемой папки.")

    prefix = folder + "/"
    snapshot = {}

    for entry in entries:
        if entry.get("type") != "blob":
            continue
        path = str(entry.get("path") or "")
        if not path.startswith(prefix):
            continue
        relative = path[len(prefix):]
        parts = PurePosixPath(relative).parts
        if not parts or any(part in ("", ".", "..") or "\\" in part or ":" in part for part in parts):
            continue
        snapshot[relative] = str(entry.get("sha") or "")

    return dict(sorted((path, sha) for path, sha in snapshot.items() if sha))


def local_folder_snapshot(folder_path):
    if not folder_path:
        raise ValueError("Не указана локальная папка отслеживаемого аддона.")

    try:
        root = Path(folder_path).expanduser().resolve(strict=True)
    except (OSError, RuntimeError, TypeError) as error:
        raise ValueError("Локальная папка отслеживаемого аддона недоступна.") from error

    if not root.is_dir():
        raise ValueError("Путь отслеживаемого аддона не является папкой.")

    snapshot = {}

    def raise_walk_error(error):
        raise error

    for current_root, directories, filenames in os.walk(root, topdown=True, followlinks=False, onerror=raise_walk_error):
        current = Path(current_root)
        directories[:] = sorted(name for name in directories if not (current / name).is_symlink())

        for filename in sorted(filenames):
            path = current / filename
            if path.is_symlink():
                continue

            try:
                with path.open("rb") as stream:
                    size = os.fstat(stream.fileno()).st_size
                    digest = hashlib.sha1()
                    digest.update(f"blob {size}\0".encode("ascii"))
                    while True:
                        chunk = stream.read(1024 * 1024)
                        if not chunk:
                            break
                        digest.update(chunk)
                relative = path.relative_to(root).as_posix()
            except OSError as error:
                raise RuntimeError(f"Не удалось проверить локальный файл {path}: {error}") from error

            parts = PurePosixPath(relative).parts
            if not parts or any(part in ("", ".", "..") or "\\" in part or ":" in part for part in parts):
                continue

            snapshot[relative] = digest.hexdigest()

    return dict(sorted(snapshot.items()))


def compare_local_to_remote(remote_snapshot, local_snapshot):
    remote = dict(remote_snapshot or {})
    local = dict(local_snapshot or {})

    return {
        "added": sorted(path for path in remote if path not in local),
        "modified": sorted(path for path in remote if path in local and remote[path] != local[path]),
        "removed": [],
    }


def compare_snapshots(previous, current):
    previous = dict(previous or {})
    current = dict(current or {})

    added = sorted(path for path in current if path not in previous)
    modified = sorted(path for path in current if path in previous and current[path] != previous[path])
    removed = sorted(path for path in previous if path not in current)

    return {
        "added": added,
        "modified": modified,
        "removed": removed,
    }


def tracked_remote_paths(folder_path, relative_paths):
    folder = str(folder_path or "").strip("/")
    result = {}
    for relative in sorted(set(relative_paths or ())):
        pure = PurePosixPath(str(relative))
        if pure.is_absolute() or not pure.parts or any(part in ("", ".", "..") or "\\" in part or ":" in part for part in pure.parts):
            raise ValueError("Некорректный путь в отслеживаемом аддоне.")
        result[f"{folder}/{pure.as_posix()}"] = pure.as_posix()
    return result
