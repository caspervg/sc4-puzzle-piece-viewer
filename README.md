# SC4 Puzzle Piece Viewer

A small Windows desktop app for browsing SimCity 4 puzzle piece definitions. It scans your game and plugin `.dat` files, parses the latest `RUL0` record it can find, and lets you inspect each puzzle piece with a searchable list, a grid view of the cell layout, and an optional 3D preview rendered with raylib/ImGui.

## Features
- Automatically scans SimCity 4 game and plugin folders for `.dat` files and indexes their TGIs.
- Shows RUL0 puzzle piece metadata with search, source file info, and a colored cell layout grid.
- Opens a 3D preview for a piece, resolving S3D models and textures when available.

## Requirements
- C++23 compiler and CMake 3.20+.
- Git and internet access for first-time builds (raylib, ImGui, rlImGui, tomlc++, DBPFKit, and rlge are fetched via `FetchContent`).
- SimCity 4 game data plus your Plugins folder so the scanner can find `.dat`/`.SC4{Model,Lot,Desc}` files.

## Build
```powershell
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```
(Use `-A x64` on Windows if you want to force the generator architecture.)

## Run
```powershell
build\SC4PuzzlePieceViewer.exe
```
On launch, the app starts scanning and shows a loading screen. When finished you can search the piece list, view details, and click **View 3D preview** to open the preview scene.

## Puzzle data locations
Defaults (used if no config is found):
- Game root: `C:\Program Files (x86)\SimCity 4 Deluxe Edition`
- Game plugins: `C:\Program Files (x86)\SimCity 4 Deluxe Edition\Plugins`
- User plugins: `%USERPROFILE%\Documents\SimCity 4\Plugins`

## Configuration
The app looks for `config.toml` in two places, in order:
1. The working directory (next to the executable).
2. `%AppData%\SC4PuzzlePieceViewer\config.toml`.

If neither exists, the loader writes a config with the defaults above to the first candidate path. Override any paths you like; empty or missing keys fall back to defaults.

```toml
[paths]
game = "D:\\Games\\SimCity 4 Deluxe Edition"
game_plugins = "D:\\Games\\SimCity 4 Deluxe Edition\\Plugins"
user_plugins = "D:\\SimCity4\\Plugins"
```

## Usage tips
- The loading screen shows scan progress and any indexing errors.
- In the list view, type an ID or name fragment to filter results. Selecting a piece shows its RUL0 details and cell layout.
- In the 3D preview, the camera orbits automatically; press Space to close the preview and return to the list.

## Troubleshooting
- "No puzzle pieces were found" usually means no `RUL0` entry was located; confirm the game/plugin paths are correct and accessible.
- If models/textures are missing in previews, the related TGIs may not exist in your plugins or could not be parsed.
