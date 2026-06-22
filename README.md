# NppChineseConverter (macOS)

Simplified ⇄ Traditional Chinese converter for
[Nextpad++](https://github.com/nextpad-plus-plus/nextpad-plus-plus-macos),
powered by [OpenCC](https://github.com/BYVoid/OpenCC).

macOS port of the Windows **Chinese Converter** plugin by lkk9898969.

## Features
- **12 conversion directions** under **Plugins → Chinese Converter**:
  Simplified → Traditional / Taiwan / Hong Kong, the reverse directions, and the
  vocabulary-aware (含用詞) Taiwan variants.
- Converts the **current selection** in place; **multiple selections** are
  supported (each converted independently, in one undo step).
- Dictionaries are **bundled** (`resources/opencc/`) — nothing to download.
- **重新載入翻譯設定** reloads the conversion dictionaries.

There is no toolbar button or dialog — just the menu items and the occasional
alert, matching the original plugin.

## Usage
1. Select the text to convert.
2. **Plugins → Chinese Converter → _(direction)_**.

With nothing selected, the command does nothing (by design).

## Build
Universal binary (Apple Silicon + Intel). Requires CMake, a recent
Xcode / Command Line Tools, and Python 3 (used by OpenCC's CMake at configure
time).

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target NppChineseConverter -j
cmake --install build   # → ~/Library/Application Support/Nextpad++/plugins/NppChineseConverter/
```

OpenCC (with its vendored marisa) is compiled **statically** into the dylib; the
compiled OpenCC dictionaries ship in `resources/opencc/`.

## Credits & license
- Original Notepad++ plugin: **lkk9898969**
- Conversion engine: **OpenCC** (Carbo Kuo and contributors, Apache-2.0)
- macOS port: **Andrey Letov**
- License: **GPL-3.0** — see `LICENSE.txt`.
