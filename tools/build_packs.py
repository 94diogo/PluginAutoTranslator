"""Builds the single PAT 2.0.0 zip (the Auto Translation Core gives the language, the engine and the models).

The zip carries only the plugin DLL. The language comes from TranslationCore.ini (Core API v2).
    python -I tools/build_packs.py <path to PluginAutoTranslator.dll> <out dir>
"""
import os
import sys
import zipfile

VERSION = "2.0.0"


def main() -> int:
    dll, out = sys.argv[1], sys.argv[2]
    os.makedirs(out, exist_ok=True)
    with open(dll, "rb") as f:
        data = f.read()
    path = os.path.join(out, f"Plugin Auto Translator {VERSION}.zip")
    with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        z.writestr("Data/SKSE/Plugins/PluginAutoTranslator.dll", data)
    print(path, os.path.getsize(path))
    return 0


if __name__ == "__main__":
    sys.exit(main())
