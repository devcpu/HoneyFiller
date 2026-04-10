"""
@file embed_webfiles.py
@brief PlatformIO extra_script (pre:) — bettet Web-Assets als gzip-komprimierte
       PROGMEM-Arrays in einen generierten C++-Header ein.

Scannt das data/-Verzeichnis, komprimiert jede Datei mit gzip und erzeugt
include/web/embedded_files.h mit:
  - const uint8_t file_xxx_gz[] fuer jede Datei
  - EmbeddedFile-Mapping-Array fuer automatische Route-Registrierung

Nur wenn sich Quelldateien geaendert haben wird der Header neu generiert.

Referenz in platformio.ini:
    extra_scripts = pre:scripts/embed_webfiles.py
"""

import os
import gzip
import hashlib

Import("env")  # noqa: F821 — SCons

# Verzeichnisse
PROJECT_DIR = env.get("PROJECT_DIR", os.getcwd())
DATA_DIR = os.path.join(PROJECT_DIR, "data")
OUTPUT_DIR = os.path.join(PROJECT_DIR, "include", "web")
OUTPUT_FILE = os.path.join(OUTPUT_DIR, "embedded_files.h")

# MIME-Type Zuordnung
MIME_TYPES = {
    ".html": "text/html",
    ".css":  "text/css",
    ".js":   "application/javascript",
    ".json": "application/json",
    ".ico":  "image/x-icon",
    ".svg":  "image/svg+xml",
    ".png":  "image/png",
    ".jpg":  "image/jpeg",
}


def get_mime_type(filepath):
    """MIME-Type anhand der Dateiendung ermitteln."""
    _, ext = os.path.splitext(filepath)
    return MIME_TYPES.get(ext.lower(), "application/octet-stream")


def make_var_name(rel_path):
    """Relativen Pfad in einen gueltigen C-Variablennamen umwandeln."""
    name = rel_path.replace(os.sep, "_").replace("/", "_")
    name = name.replace(".", "_").replace("-", "_").replace(" ", "_")
    return "file_" + name + "_gz"


def make_uri(rel_path):
    """Relativen Pfad in eine URI umwandeln."""
    uri = "/" + rel_path.replace(os.sep, "/")
    # index.html -> / (Root)
    if uri == "/index.html":
        return "/"
    return uri


def collect_files(data_dir):
    """Alle Dateien im data/-Verzeichnis sammeln."""
    files = []
    if not os.path.isdir(data_dir):
        return files

    for root, _dirs, filenames in os.walk(data_dir):
        for fname in sorted(filenames):
            filepath = os.path.join(root, fname)
            rel_path = os.path.relpath(filepath, data_dir)
            files.append((rel_path, filepath))

    return files


def compute_hash(files):
    """Hash over all source file contents (not mtime — git checkout preserves mtime)."""
    h = hashlib.md5()
    for _rel, filepath in files:
        h.update(filepath.encode())
        try:
            with open(filepath, "rb") as f:
                h.update(f.read())
        except OSError:
            pass
    return h.hexdigest()


def read_existing_hash(output_file):
    """Hash aus dem generierten Header lesen (falls vorhanden)."""
    try:
        with open(output_file, "r") as f:
            first_line = f.readline()
            if first_line.startswith("// hash:"):
                return first_line.strip().split(":")[-1].strip()
    except (OSError, IOError):
        pass
    return None


def bytes_to_c_array(data):
    """Byte-Array in C-Hex-Literal umwandeln."""
    lines = []
    for i in range(0, len(data), 16):
        chunk = data[i:i+16]
        hex_vals = ", ".join(f"0x{b:02x}" for b in chunk)
        lines.append(f"    {hex_vals},")
    return "\n".join(lines)


def generate_header(files, output_file):
    """Den C++-Header mit allen eingebetteten Dateien generieren."""
    os.makedirs(os.path.dirname(output_file), exist_ok=True)

    current_hash = compute_hash(files)

    # Nur regenerieren wenn sich etwas geaendert hat
    if read_existing_hash(output_file) == current_hash and os.path.exists(output_file):
        print(f"  embed_webfiles: {len(files)} files unchanged, skipping")
        return

    entries = []

    with open(output_file, "w") as out:
        out.write(f"// hash:{current_hash}\n")
        out.write("/**\n")
        out.write(" * @file embedded_files.h\n")
        out.write(" * @brief Auto-generiert von embed_webfiles.py — NICHT EDITIEREN.\n")
        out.write(f" *\n * {len(files)} eingebettete Web-Dateien (gzip-komprimiert).\n")
        out.write(" */\n\n")
        out.write("#pragma once\n\n")
        out.write("#include <cstdint>\n")
        out.write("#include <cstddef>\n\n")

        total_raw = 0
        total_gz = 0

        # Datei-Arrays generieren
        for rel_path, filepath in files:
            var_name = make_var_name(rel_path)

            with open(filepath, "rb") as f:
                raw_data = f.read()

            gz_data = gzip.compress(raw_data, compresslevel=9)

            total_raw += len(raw_data)
            total_gz += len(gz_data)

            uri = make_uri(rel_path)
            mime = get_mime_type(filepath)

            out.write(f"// {rel_path} ({len(raw_data)} -> {len(gz_data)} bytes)\n")
            out.write(f"static const uint8_t {var_name}[] PROGMEM = {{\n")
            out.write(bytes_to_c_array(gz_data))
            out.write("\n};\n")
            out.write(f"static const size_t {var_name}_len = {len(gz_data)};\n\n")

            entries.append((uri, mime, var_name))

        # index.html auch unter /index.html erreichbar machen
        index_entry = None
        for uri, mime, var_name in entries:
            if uri == "/":
                index_entry = (mime, var_name)
                break

        if index_entry:
            entries.append(("/index.html", index_entry[0], index_entry[1]))

        # Mapping-Struct
        out.write("/**\n * @brief Eingebettete Datei fuer Route-Registrierung.\n */\n")
        out.write("struct EmbeddedFile {\n")
        out.write("    const char* uri;          ///< URL-Pfad\n")
        out.write("    const char* contentType;   ///< MIME-Type\n")
        out.write("    const uint8_t* data;       ///< Gzip-komprimierte Daten\n")
        out.write("    size_t length;             ///< Laenge in Bytes\n")
        out.write("};\n\n")

        out.write(f"static const EmbeddedFile EMBEDDED_FILES[] = {{\n")
        for uri, mime, var_name in entries:
            out.write(f'    {{"{uri}", "{mime}", {var_name}, {var_name}_len}},\n')
        out.write("};\n\n")

        out.write(f"static const size_t EMBEDDED_FILES_COUNT = {len(entries)};\n")

    ratio = (1.0 - total_gz / total_raw) * 100 if total_raw > 0 else 0
    print(f"  embed_webfiles: {len(files)} files, "
          f"{total_raw} -> {total_gz} bytes ({ratio:.0f}% compression)")


# Hauptlogik
files = collect_files(DATA_DIR)
if files:
    generate_header(files, OUTPUT_FILE)
else:
    # Leeren Header generieren damit der Build nicht fehlschlaegt
    os.makedirs(os.path.dirname(OUTPUT_FILE), exist_ok=True)
    if not os.path.exists(OUTPUT_FILE):
        with open(OUTPUT_FILE, "w") as out:
            out.write("// hash:empty\n")
            out.write("#pragma once\n\n")
            out.write("#include <cstdint>\n")
            out.write("#include <cstddef>\n\n")
            out.write("struct EmbeddedFile {\n")
            out.write("    const char* uri;\n")
            out.write("    const char* contentType;\n")
            out.write("    const uint8_t* data;\n")
            out.write("    size_t length;\n")
            out.write("};\n\n")
            out.write("static const EmbeddedFile EMBEDDED_FILES[] = {};\n")
            out.write("static const size_t EMBEDDED_FILES_COUNT = 0;\n")
        print("  embed_webfiles: no files in data/, empty header generated")
