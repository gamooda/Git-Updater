# Git-Updater

Windows utility for browsing GitHub repositories, downloading selected files and keeping local Garry's Mod addons up to date.

![Git-Updater demo](assets/demo.gif)

## Screenshots

| Download from GitHub | Launch Garry's Mod |
|---|---|
| ![Repository browser](assets/screenshot-download.png) | ![GMod launcher](assets/screenshot-gmod.png) |
| Tracked addons | Settings |
| ![Tracked addons](assets/screenshot-tracked.png) | ![Settings](assets/screenshot-settings.png) |

## Features

- GitHub sign-in through the official GitHub CLI.
- Browse repositories and download individual files or complete folders.
- Track local addon folders and review remote changes before updating.
- Launch Garry's Mod through Steam with map and display options.
- Portable Windows build and SHA-256 verified application updates.

## Installation

1. Download **Git-Updater-Windows-x64.zip** from [Releases](https://github.com/gamooda/Git-Updater/releases/latest).
2. Extract the full archive and run `Git-Updater.exe`.
3. Connect GitHub and select the game's `GarrysMod/garrysmod/addons` folder.

**Requirements:** Windows 10 (1809+) or Windows 11. Keep the extracted files together; do not run the EXE by itself.

## Build

C++17 · Qt 6.8 · MSVC 2022 · CMake.
