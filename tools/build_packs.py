"""Builds one zip per language for PAT 2.0.0 (the Core provides the engine and the models).

Each zip carries the plugin DLL and an INI with the language code. Run after the DLL build:
    python -I tools/build_packs.py <path to PluginAutoTranslator.dll> <out dir>
"""
import io
import os
import sys
import zipfile

VERSION = "2.0.0"
LANGS = [  # (INI code, zip name)
    ("PTBR", "Portugues BR"), ("ENGLISH", "English"), ("SPANISH", "Spanish"), ("ITALIAN", "Italian"),
    ("GERMAN", "Deutsch"), ("FRENCH", "French"), ("RUSSIAN", "Russian"), ("JAPANESE", "Japanese"),
    ("CHINESE", "Chinese"), ("KOREAN", "Korean"), ("POLISH", "Polish"), ("ARABIC", "Arabic"),
    ("URDU", "Urdu"), ("MARATHI", "Marathi"), ("CHINESE_TRADITIONAL", "Chinese Traditional"),
    ("VIETNAMESE", "Vietnamese"), ("ICELANDIC", "Icelandic"), ("HINDI", "Hindi"), ("BENGALI", "Bengali"),
]


def main() -> int:
    dll, out = sys.argv[1], sys.argv[2]
    os.makedirs(out, exist_ok=True)
    with open(dll, "rb") as f:
        data = f.read()
    for code, name in LANGS:
        path = os.path.join(out, f"Plugin Auto Translator {VERSION} - {name}.zip")
        ini = f"[General]\r\nLanguage={code}\r\n".encode("ascii")
        with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
            z.writestr("Data/SKSE/Plugins/PluginAutoTranslator.dll", data)
            z.writestr("Data/SKSE/Plugins/PluginAutoTranslator.ini", ini)
        print(path, os.path.getsize(path))
    return 0


if __name__ == "__main__":
    sys.exit(main())
