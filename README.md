# Git-Updater

Windows-приложение для работы с GitHub-репозиториями и управления локальными аддонами Garry's Mod.

![Демонстрация Git-Updater](assets/demo.gif)

## Интерфейс

| Загрузка из GitHub | Запуск Garry's Mod |
|---|---|
| ![Репозитории и файлы](assets/screenshot-download.png) | ![Параметры запуска](assets/screenshot-gmod.png) |

| Отслеживаемые аддоны | Настройки |
|---|---|
| ![Отслеживаемые папки](assets/screenshot-tracked.png) | ![Настройки приложения](assets/screenshot-settings.png) |

## Возможности

- Авторизация через официальный GitHub CLI.
- Просмотр репозиториев и загрузка отдельных файлов или целых папок.
- Отслеживание локальных аддонов с подтверждением обновлений.
- Запуск Garry's Mod через Steam с выбором карты и режима окна.
- Проверка обновлений приложения с контролем SHA-256.

## Установка

1. Скачай **Git-Updater-Windows-x64.zip** из [последнего релиза](https://github.com/gamooda/Git-Updater/releases/latest).
2. Распакуй архив полностью и запусти `Git-Updater.exe`.
3. Подключи GitHub и укажи папку игры `GarrysMod/garrysmod/addons`.

**Требования:** Windows 10 (1809+) или Windows 11. Не перемещай EXE отдельно от остальных файлов архива.

## Сборка

C++17 · Qt 6.8 · MSVC 2022 · CMake.
