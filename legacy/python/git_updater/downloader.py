from pathlib import Path, PurePosixPath
import os


def build_download_mapping(file_paths, selected_folders=None):
    files = tuple(sorted(set(str(path) for path in file_paths)))
    if not files:
        return {}

    folders = tuple(str(path).strip("/") for path in (selected_folders or ()))
    matching_folders = [
        folder
        for folder in folders
        if folder and all(path.startswith(folder + "/") for path in files)
    ]

    if len(files) == 1 and not matching_folders:
        return {files[0]: PurePosixPath(files[0]).name}

    if matching_folders:
        folder = max(matching_folders, key=lambda value: value.count("/"))
        folder_name = PurePosixPath(folder).name
        return {
            path: str(PurePosixPath(folder_name) / PurePosixPath(path).relative_to(folder))
            for path in files
        }

    parents = [PurePosixPath(path).parts[:-1] for path in files]
    common = []
    for parts in zip(*parents):
        if len(set(parts)) != 1:
            break
        common.append(parts[0])

    common_length = len(common)
    mapping = {}
    for path in files:
        parts = PurePosixPath(path).parts
        relative = PurePosixPath(*parts[common_length:])
        mapping[path] = str(relative)

    return mapping


def download_files(api, repository, branch, file_map, destination, progress, allowed_file_paths=None):
    root = Path(destination).expanduser().resolve()
    root.mkdir(parents=True, exist_ok=True)
    if not root.is_dir():
        raise RuntimeError("Папка для загрузки недоступна.")

    if not hasattr(file_map, "items"):
        raise RuntimeError("Список загрузки имеет неверный формат.")

    requested = tuple((str(source), str(target)) for source, target in file_map.items())
    targets = [target for _, target in requested]
    if len(targets) != len(set(targets)):
        raise RuntimeError("Несколько файлов пытаются сохраниться под одним именем.")

    allowed = None if allowed_file_paths is None else frozenset(allowed_file_paths)
    completed = 0
    total = len(requested)
    failures = []

    for index, (repository_path, output_path) in enumerate(requested, start=1):
        source = PurePosixPath(repository_path)
        target_relative = PurePosixPath(output_path)

        invalid_source = (
            source.is_absolute()
            or not source.parts
            or any(part in ("", ".", "..") or "\\" in part or ":" in part for part in source.parts)
            or "\x00" in repository_path
        )
        invalid_target = (
            target_relative.is_absolute()
            or not target_relative.parts
            or any(part in ("", ".", "..") or "\\" in part or ":" in part for part in target_relative.parts)
            or "\x00" in output_path
        )

        if invalid_source or invalid_target:
            failures.append(f"{repository_path}: небезопасный путь")
            progress(index, total, repository_path)
            continue

        if allowed is not None and repository_path not in allowed:
            failures.append(f"{repository_path}: файл отсутствует в выбранном дереве репозитория")
            progress(index, total, repository_path)
            continue

        target = (root / Path(*target_relative.parts)).resolve()
        try:
            target.relative_to(root)
        except ValueError:
            failures.append(f"{repository_path}: путь выходит за пределы папки загрузки")
            progress(index, total, repository_path)
            continue

        temporary = target.with_name(target.name + ".git-updater-tmp")
        try:
            data = api.download_file(repository["full_name"], branch, repository_path)
            target.parent.mkdir(parents=True, exist_ok=True)
            with open(temporary, "wb") as file:
                file.write(data)
                file.flush()
                os.fsync(file.fileno())
            os.replace(temporary, target)
            completed += 1
        except Exception as error:
            try:
                if temporary.exists():
                    temporary.unlink()
            except OSError:
                pass
            failures.append(f"{repository_path}: {error}")

        progress(index, total, repository_path)

    return {"completed": completed, "total": total, "failures": failures}
