import hashlib
import json
import lzma
import os
import shutil
import struct
import sys
import tempfile
import threading

TITLE = "MKA Endurance Repacker"
PATCH_NAME = "MKA_Endurance.patch"
NEW_NAME = "SLUS_214.10.MKA Endurance V1.7.iso"
PATCH_MAGIC = b"MKAEPAT1"
SECTOR = 2048
CHUNK = 16 << 20
COPY, INSERT = 0, 1

MOVED_AFTER = []


class RepackError(Exception):
    pass


LANGUAGE_IDS = {0x07: "de", 0x09: "en", 0x0A: "es", 0x0C: "fr", 0x10: "it", 0x16: "pt"}


def bundled_file(name):
    return os.path.join(getattr(sys, "_MEIPASS", os.path.dirname(os.path.abspath(__file__))), name)


def system_language():
    if sys.platform == "win32":
        import ctypes
        return LANGUAGE_IDS.get(ctypes.windll.kernel32.GetUserDefaultUILanguage() & 0x3FF, "en")
    for name in ("LC_ALL", "LC_MESSAGES", "LANG"):
        if os.environ.get(name):
            return os.environ[name][:2].lower()
    return "en"


def read_texts():
    path = bundled_file("texts.json")
    if not os.path.exists(path):
        path = bundled_file(os.path.join("linux_mac", "texts.json"))
    with open(path, encoding="utf-8") as f:
        return json.load(f)


TEXTS = read_texts()
language = system_language() if system_language() in TEXTS else "en"


def text(key, *names):
    return TEXTS[language][key] % names


def read_sectors(f, number, count=1):
    f.seek(number * SECTOR)
    return f.read(count * SECTOR)


def list_files(f, extent=None, size=None, path=""):
    if extent is None:
        descriptor = read_sectors(f, 16)
        if descriptor[1:6] != b"CD001":
            raise RepackError(text("not_an_image"))
        extent, size = struct.unpack_from("<I", descriptor, 158)[0], struct.unpack_from("<I", descriptor, 166)[0]
    directory = read_sectors(f, extent, (size + SECTOR - 1) // SECTOR)
    files = []
    position = 0
    while position < len(directory):
        length = directory[position]
        if length == 0:
            position = (position // SECTOR + 1) * SECTOR
            continue
        file_extent, file_size = struct.unpack_from("<I", directory, position + 2)[0], \
            struct.unpack_from("<I", directory, position + 10)[0]
        flags = directory[position + 25]
        raw_name = directory[position + 33:position + 33 + directory[position + 32]]
        if raw_name not in (b"\0", b"\1"):
            name = path + "/" + raw_name.decode("latin-1").split(";")[0]
            if flags & 2:
                files += list_files(f, file_extent, file_size, name)
            else:
                files.append({"path": name, "record": extent * SECTOR + position,
                              "extent": file_extent, "size": file_size})
        position += length
    return files


def find_file(files, name):
    for info in files:
        if info["path"].upper() == "/" + name.upper():
            return info
    raise RepackError(text("not_on_image", name))


def sectors_for(size):
    return (size + SECTOR - 1) // SECTOR


def both_endian(value):
    return struct.pack("<I", value) + struct.pack(">I", value)


def update_record(iso, info, extent, size):
    iso.seek(info["record"] + 2)
    iso.write(both_endian(extent))
    iso.seek(info["record"] + 10)
    iso.write(both_endian(size))
    info["extent"], info["size"] = extent, size


def copy_within(iso, source_sector, destination_sector, size):
    remaining = sectors_for(size) * SECTOR
    offset = 0
    while remaining:
        chunk = min(CHUNK, remaining)
        iso.seek(source_sector * SECTOR + offset)
        data = iso.read(chunk)
        iso.seek(destination_sector * SECTOR + offset)
        iso.write(data)
        offset += chunk
        remaining -= chunk


def write_file_at(iso, sector, path):
    iso.seek(sector * SECTOR)
    size = 0
    with open(path, "rb") as f:
        while True:
            data = f.read(CHUNK)
            if not data:
                break
            iso.write(data)
            size += len(data)
    iso.write(b"\0" * (-size % SECTOR))
    return size


DVD5_SECTORS = 2295104


def directory_extents(f, extent=None, size=None):
    if extent is None:
        descriptor = read_sectors(f, 16)
        extent, size = struct.unpack_from("<I", descriptor, 158)[0], struct.unpack_from("<I", descriptor, 166)[0]
    found = [(extent, sectors_for(size))]
    directory = read_sectors(f, extent, sectors_for(size))
    position = 0
    while position < len(directory):
        length = directory[position]
        if length == 0:
            position = (position // SECTOR + 1) * SECTOR
            continue
        raw_name = directory[position + 33:position + 33 + directory[position + 32]]
        if directory[position + 25] & 2 and raw_name not in (b"\0", b"\1"):
            found += directory_extents(f, struct.unpack_from("<I", directory, position + 2)[0],
                                       struct.unpack_from("<I", directory, position + 10)[0])
        position += length
    return found


class Space:

    def __init__(self, iso, files):
        self.files = files
        iso.seek(16 * SECTOR + 80)
        self.volume = struct.unpack("<I", iso.read(4))[0]
        first = min(info["extent"] for info in files)
        self.fixed = [(0, first)] + directory_extents(iso)

    def used(self, skip=None):
        ranges = list(self.fixed) + [(info["extent"], sectors_for(info["size"]))
                                     for info in self.files if info is not skip and info["size"]]
        return sorted((start, start + count) for start, count in ranges)

    def end(self):
        return max([self.volume] + [stop for _, stop in self.used()])

    def find(self, needed, skip=None):
        position = 0
        for start, stop in self.used(skip):
            if start - position >= needed:
                return position
            position = max(position, stop)
        if self.volume - position >= needed:
            return position
        return max(position, self.volume)


def replace_files(iso, replacements):
    files = list_files(iso)
    space = Space(iso, files)

    for name, path in replacements:
        target = find_file(files, name)
        size = os.path.getsize(path)
        needed = sectors_for(size)
        in_the_way = [info for info in files if info is not target and info["size"] and
                      target["extent"] < info["extent"] < target["extent"] + needed]
        if needed > sectors_for(target["size"]) and sum(info["size"] for info in in_the_way) > size:
            place = space.find(needed, skip=target)
            write_file_at(iso, place, path)
            update_record(iso, target, place, size)
            continue
        target["size"] = size
        for neighbour in in_the_way:
            place = space.find(sectors_for(neighbour["size"]), skip=neighbour)
            copy_within(iso, neighbour["extent"], place, neighbour["size"])
            update_record(iso, neighbour, place, neighbour["size"])
        write_file_at(iso, target["extent"], path)
        update_record(iso, target, target["extent"], size)

    for name in MOVED_AFTER:
        target = find_file(files, name)
        place = space.find(sectors_for(target["size"]), skip=target)
        copy_within(iso, target["extent"], place, target["size"])
        update_record(iso, target, place, target["size"])

    image_end = space.end()
    if image_end > DVD5_SECTORS:
        raise RepackError(text("too_big"))
    iso.truncate(image_end * SECTOR)
    iso.seek(16 * SECTOR + 80)
    iso.write(both_endian(image_end))


def read_patch(path):
    with open(path, "rb") as f:
        data = f.read()
    if data[:8] != PATCH_MAGIC:
        raise RepackError(text("patch_damaged"))
    count = struct.unpack_from("<I", data, 8)[0]
    position = 12
    entries = []
    for _ in range(count):
        length = struct.unpack_from("<H", data, position)[0]
        name = data[position + 2:position + 2 + length].decode()
        position += 2 + length
        source_size, source_md5 = struct.unpack_from("<Q", data, position)[0], data[position + 8:position + 24]
        target_size, target_md5 = struct.unpack_from("<Q", data, position + 24)[0], data[position + 32:position + 48]
        ops_size = struct.unpack_from("<Q", data, position + 48)[0]
        ops = data[position + 56:position + 56 + ops_size]
        position += 56 + ops_size
        entries.append({"name": name, "source_size": source_size, "source_md5": source_md5,
                        "target_size": target_size, "target_md5": target_md5, "ops": ops})
    return entries


def md5_of_range(f, start, size, progress=None):
    digest = hashlib.md5()
    f.seek(start)
    done = 0
    while done < size:
        data = f.read(min(CHUNK, size - done))
        digest.update(data)
        done += len(data)
        if progress:
            progress(done, size)
    return digest.digest()


def rebuild(iso, source, entry, out_path, progress):
    ops = lzma.decompress(entry["ops"])
    base = source["extent"] * SECTOR
    digest = hashlib.md5()
    written = 0
    position = 0
    with open(out_path, "wb") as out:
        while position < len(ops):
            kind = ops[position]
            if kind == COPY:
                offset, length = struct.unpack_from("<QQ", ops, position + 1)
                position += 17
                iso.seek(base + offset)
                while length:
                    data = iso.read(min(CHUNK, length))
                    out.write(data)
                    digest.update(data)
                    length -= len(data)
                    written += len(data)
            elif kind == INSERT:
                length = struct.unpack_from("<Q", ops, position + 1)[0]
                data = ops[position + 9:position + 9 + length]
                position += 9 + length
                out.write(data)
                digest.update(data)
                written += len(data)
            else:
                raise RepackError(text("patch_damaged"))
            progress(written, entry["target_size"])
    if written != entry["target_size"] or digest.digest() != entry["target_md5"]:
        raise RepackError(text("patch_damaged"))


def repack(in_path, out_path, patch_path, log, progress):
    if os.path.abspath(in_path) == os.path.abspath(out_path):
        raise RepackError(text("same_file"))
    entries = read_patch(patch_path)
    work = tempfile.mkdtemp(prefix="mka_endurance_")
    try:
        with open(in_path, "rb") as iso:
            files = list_files(iso)
            sources = {}
            for entry in entries:
                info = find_file(files, entry["name"])
                log("checking", entry["name"])
                if info["size"] != entry["source_size"] or \
                        md5_of_range(iso, info["extent"] * SECTOR, info["size"], progress) != entry["source_md5"]:
                    raise RepackError(text("wrong_file", entry["name"]))
                sources[entry["name"]] = info
            rebuilt = []
            for entry in entries:
                log("building", entry["name"])
                path = os.path.join(work, entry["name"].replace("/", "_"))
                rebuild(iso, sources[entry["name"]], entry, path, progress)
                rebuilt.append((entry["name"], path))

        log("copying")
        total = os.path.getsize(in_path)
        with open(in_path, "rb") as src, open(out_path, "wb") as dst:
            done = 0
            while True:
                data = src.read(CHUNK)
                if not data:
                    break
                dst.write(data)
                done += len(data)
                progress(done, total)

        log("putting")
        with open(out_path, "r+b") as iso:
            replace_files(iso, rebuilt)
        log("all_done")
    finally:
        shutil.rmtree(work, ignore_errors=True)


def play_done_sound():
    path = bundled_file("done.wav")
    if sys.platform != "win32" or not os.path.isfile(path):
        return
    import winsound
    winsound.PlaySound(path, winsound.SND_FILENAME | winsound.SND_ASYNC)


def patch_location():
    here = os.path.dirname(os.path.abspath(sys.executable if getattr(sys, "frozen", False) else __file__))
    return os.path.join(here, PATCH_NAME)


def run_window():
    import tkinter as tk
    from tkinter import filedialog, messagebox, ttk

    root = tk.Tk()
    root.title(TITLE)
    icon = bundled_file("icon.ico")
    if os.path.exists(icon):
        root.iconbitmap(icon)
    root.resizable(False, False)
    frame = ttk.Frame(root, padding=12)
    frame.grid()

    in_var, out_var, status_var = tk.StringVar(), tk.StringVar(), tk.StringVar()
    labels = []
    status = ["pick_first"]

    def shows(widget, key):
        labels.append((widget, key))
        return widget

    def show_status():
        status_var.set(text(*status) + ("..." if status[0] in ("checking", "building", "copying", "putting") else ""))

    def pick_language(_=None):
        global language
        language = list(TEXTS)[languages.current()] if languages.current() >= 0 else language
        languages.selection_clear()
        for widget, key in labels:
            widget.configure(text=text(key))
        show_status()

    def pick_in():
        path = filedialog.askopenfilename(title=text("your_image"),
                                          filetypes=[(text("disc_images"), "*.iso"), (text("all_files"), "*.*")])
        if path:
            in_var.set(path)
            if not out_var.get():
                out_var.set(os.path.join(os.path.dirname(path), NEW_NAME))

    def pick_out():
        path = filedialog.asksaveasfilename(title=text("save_as"), defaultextension=".iso",
                                            initialfile=NEW_NAME, filetypes=[(text("disc_images"), "*.iso")])
        if path:
            out_var.set(path)

    languages = ttk.Combobox(frame, values=[t["language"] for t in TEXTS.values()], state="readonly", width=18)
    languages.current(list(TEXTS).index(language))
    languages.bind("<<ComboboxSelected>>", pick_language)
    languages.grid(row=0, column=0, columnspan=2, sticky="e", pady=(0, 6))
    shows(ttk.Label(frame), "original").grid(row=1, column=0, sticky="w")
    ttk.Entry(frame, textvariable=in_var, width=60).grid(row=2, column=0)
    shows(ttk.Button(frame, width=14, command=pick_in), "browse").grid(row=2, column=1, padx=(6, 0))
    shows(ttk.Label(frame), "save_as").grid(row=3, column=0, sticky="w", pady=(8, 0))
    ttk.Entry(frame, textvariable=out_var, width=60).grid(row=4, column=0)
    shows(ttk.Button(frame, width=14, command=pick_out), "browse").grid(row=4, column=1, padx=(6, 0))
    bar = ttk.Progressbar(frame, length=420, maximum=1000)
    bar.grid(row=5, column=0, columnspan=2, pady=(12, 4), sticky="we")
    ttk.Label(frame, textvariable=status_var, width=70).grid(row=6, column=0, columnspan=2, sticky="w")
    start = shows(ttk.Button(frame, width=16), "repack")
    start.grid(row=7, column=0, columnspan=2, pady=(10, 0))
    shows(ttk.Label(frame, foreground="gray"), "made_with").grid(row=8, column=0, columnspan=2, pady=(10, 0))
    pick_language()

    def log(*what):
        def change():
            status[:] = what
            show_status()
        root.after(0, change)

    def progress(done, total):
        root.after(0, bar.configure, {"value": 1000 * done // max(total, 1)})

    def work():
        try:
            repack(in_var.get(), out_var.get(), patch_location(), log, progress)
            play_done_sound()
            root.after(0, messagebox.showinfo, TITLE, text("all_done"))
        except RepackError as error:
            root.after(0, messagebox.showerror, TITLE, str(error))
            log("stopped")
        except OSError as error:
            root.after(0, messagebox.showerror, TITLE, text("file_error") + "\n" + str(error))
            log("stopped")
        finally:
            root.after(0, start.configure, {"state": "normal"})

    def begin():
        if not os.path.isfile(patch_location()):
            messagebox.showerror(TITLE, text("patch_missing", PATCH_NAME))
            return
        if not in_var.get() or not out_var.get():
            messagebox.showerror(TITLE, text("pick_both"))
            return
        start.configure(state="disabled")
        threading.Thread(target=work, daemon=True).start()

    start.configure(command=begin)
    root.mainloop()


def main():
    if len(sys.argv) == 3:
        def progress(done, total):
            pass
        try:
            repack(sys.argv[1], sys.argv[2], patch_location(), lambda *what: print(text(*what)), progress)
        except RepackError as error:
            print(error)
            sys.exit(1)
        return
    run_window()


if __name__ == "__main__":
    main()
