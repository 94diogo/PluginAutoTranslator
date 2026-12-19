# Plugin Auto Translator: source

Source code of **Plugin Auto Translator**, a Skyrim Special Edition mod that translates the text of the plugins (ESP/ESM) of your load order into Brazilian Portuguese, English, Spanish, Italian or German (one download per language): item, spell, perk and NPC names, descriptions, books, quest and message text. It works offline, once, and keeps the result. It does not change any plugin file: the translations go through Dynamic String Distributor (DSD).

The mod itself is on Nexus Mods. This repository holds the source of the SKSE plugin, published as its licence requires.

Dialogue will be a separate mod, planned for later. Menus are translated by [MCM Auto Translator](https://github.com/94diogo/MCMAutoTranslator), whose translation engine this mod uses.

## What is here

```text
native/                       PluginAutoTranslator.dll, the SKSE plugin (C++23, CommonLibSSE-NG)
├── src/
│   ├── main.cpp              SKSE entry point, log, starts the worker on kDataLoaded
│   ├── Worker.cpp/.h         background thread: load order, changed plugins, engine, outputs
│   ├── Plugins.cpp/.h        reads plugin headers and the FULL/DESC texts of the plugin's own records
│   ├── Translate.cpp/.h      texts to the engine: picks the English pieces, batches, checks the answers
│   ├── Output.cpp/.h         cache and state files, and the DSD JSON files
│   ├── Engine.cpp/.h         loads mcmat_translator.dll and the model (same as MCM Auto Translator)
│   └── Text.cpp/.h           text rules (language, tags, Portuguese fixes); copied from MCM Auto Translator
├── CMakeLists.txt, CMakePresets.json, vcpkg.json
licenses/                     GPL-3.0, MPL-2.0, third-party notices
nexus/                        page description and summary
```

The translation engine (`mcmat_translator.dll`) and the language models (`en-pt`, `en-es`, `es-en`, `en-it`, `it-en`, and the source models `ru-en`, `ja-en`, `ko-en`, `zh-en`) are built and fetched from the MCM Auto Translator source: https://github.com/94diogo/MCMAutoTranslator (see its `translator/` and `models/`).

## Build

Requirements: Visual Studio 2022 Build Tools (C++ workload), CMake 3.21+, Ninja, vcpkg with `VCPKG_ROOT` set, and the CommonLibSSE-NG checkout (alandtse fork, tag v16.12.0) in `extern/CommonLibSSE-NG`.

```powershell
git clone https://github.com/94diogo/PluginAutoTranslator
cd PluginAutoTranslator
git clone --branch v16.12.0 --depth 1 https://github.com/alandtse/CommonLibSSE-NG extern/CommonLibSSE-NG
cd native
cmake --preset release
cmake --build build/release
```

The DLL is `native/build/release/PluginAutoTranslator.dll`. To run it, the engine `mcmat_translator.dll` and the models must sit in `Data\SKSE\Plugins\PluginAutoTranslator\` (see the release packages). Another checkout of CommonLibSSE-NG: `cmake --preset release -DCOMMONLIB_DIR=C:/path/to/CommonLibSSE-NG`.

One build covers SE and AE (Address Library).

## Licences

- `PluginAutoTranslator.dll`: GPL-3.0-or-later (`LICENSE`), because it links CommonLibSSE-NG.
- Translation engine and models: MPL-2.0, from Mozilla's Firefox Translations (see the MCM Auto Translator repository).
- Third-party notices: `licenses/THIRD-PARTY.txt`.
