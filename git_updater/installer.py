from pathlib import Path, PurePosixPath
import os


def install_files(api, repository, branch, file_paths, destination, progress):
    root = Path(destination).expanduser().resolve()
    if not root.exists() or not root.is_dir():
        raise RuntimeError("Папка addons не существует или недоступна.")

    completed = 0
    total = len(file_paths)
    failures = []

    for index, repository_path in enumerate(file_paths, start=1):
        pure_path = PurePosixPath(repository_path)

        invalid_parts = any(
            part in ("", ".", "..") or "\\" in part or ":" in part
            for part in pure_path.parts
        )
        if pure_path.is_absolute() or invalid_parts or "\x00" in repository_path:
            failures.append(f"{repository_path}: небезопасный путь")
            progress(index, total, repository_path)
            continue

        relative = pure_path
        if relative.parts and relative.parts[0].lower() == "addons":
            relative = PurePosixPath(*relative.parts[1:])

        if not relative.parts:
            failures.append(f"{repository_path}: пустой путь назначения")
            progress(index, total, repository_path)
            continue

        target = (root / Path(*relative.parts)).resolve()

        try:
            target.relative_to(root)
        except ValueError:
            failures.append(f"{repository_path}: путь выходит за пределы addons")
            progress(index, total, repository_path)
            continue

        try:
            data = api.download_file(repository["full_name"], branch, repository_path)
            target.parent.mkdir(parents=True, exist_ok=True)
            temporary = target.with_name(target.name + ".git-updater-tmp")
            with open(temporary, "wb") as file:
                file.write(data)
                file.flush()
                os.fsync(file.fileno())
            os.replace(temporary, target)
            completed += 1
        except Exception as error:
            try:
                temporary = target.with_name(target.name + ".git-updater-tmp")
                if temporary.exists():
                    temporary.unlink()
            except OSError:
                pass
            failures.append(f"{repository_path}: {error}")

        progress(index, total, repository_path)

    return {"completed": completed, "total": total, "failures": failures}
