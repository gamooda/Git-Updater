from pathlib import PurePosixPath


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
