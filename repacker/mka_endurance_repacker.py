"""
MKA Endurance Repacker

Turns a copy of Mortal Kombat: Armageddon (PS2, NTSC-U, SLUS-21410) into one
with the Endurance mode, using MKA_Endurance.patch from the same folder.

The patch only holds the differences: the changed files are rebuilt from the
originals on the given disc image, checked against the expected MD5s, and
written into a copy of the image. The original image is never modified.

    MKA_Endurance_Repacker.exe                   (opens the window)
    MKA_Endurance_Repacker.exe <in.iso> <out.iso>
"""

import hashlib
import lzma
import os
import shutil
import struct
import sys
import tempfile
import threading

TITLE = "MKA Endurance Repacker"
PATCH_NAME = "MKA_Endurance.patch"
PATCH_MAGIC = b"MKAEPAT1"
SECTOR = 2048
CHUNK = 16 << 20
COPY, INSERT = 0, 1

# Files to move to the end after the replaced ones (none: MSLASSET.MS4 stays
# where it is, moving it pushed the image past 4 GiB).
MOVED_AFTER = []


class RepackError(Exception):
    pass


# ---- ISO9660 ----------------------------------------------------------------

def read_sectors(f, number, count=1):
    f.seek(number * SECTOR)
    return f.read(count * SECTOR)


def list_files(f, extent=None, size=None, path=""):
    """Every file on the image: {'path', 'record', 'extent', 'size'}."""
    if extent is None:
        descriptor = read_sectors(f, 16)
        if descriptor[1:6] != b"CD001":
            raise RepackError("That file isn't a disc image (no ISO9660 header).")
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
    raise RepackError(f"{name} isn't on this disc image.")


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


# A single layer DVD. Anything bigger gets treated as a dual layer disc (by
# PCSX2 and the PS2) and the second half reads from the wrong place.
DVD5_SECTORS = 2295104


def directory_extents(f, extent=None, size=None):
    """(extent, sectors) of every directory on the image."""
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
    """Where files can go. Retail dumps have big empty stretches between
    files (and zero padding after the last one), trimmed dumps don't. Moved
    files go in the first gap they fit, the end of the image otherwise, so the
    image stays as small as it can (retail dumps don't grow at all)."""

    def __init__(self, iso, files):
        self.files = files
        iso.seek(16 * SECTOR + 80)
        self.volume = struct.unpack("<I", iso.read(4))[0]
        first = min(info["extent"] for info in files)
        self.fixed = [(0, first)] + directory_extents(iso)      # system area, directories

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
        if self.volume - position >= needed:                    # padding after the last file
            return position
        return max(position, self.volume)


def replace_files(iso, replacements, log):
    """Put the new files on the image: in place when they fit (moving the
    files in the way somewhere free), somewhere free when the files in the way
    are bigger than the new file."""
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
            log(f"{name}: written at sector {place}")
            continue
        target["size"] = size                   # its new length counts as taken from here on
        for neighbour in in_the_way:
            place = space.find(sectors_for(neighbour["size"]), skip=neighbour)
            copy_within(iso, neighbour["extent"], place, neighbour["size"])
            update_record(iso, neighbour, place, neighbour["size"])
            log(f"{neighbour['path'][1:]}: moved to sector {place}")
        write_file_at(iso, target["extent"], path)
        update_record(iso, target, target["extent"], size)
        log(f"{name}: written")

    for name in MOVED_AFTER:
        target = find_file(files, name)
        place = space.find(sectors_for(target["size"]), skip=target)
        copy_within(iso, target["extent"], place, target["size"])
        update_record(iso, target, place, target["size"])
        log(f"{name}: moved")

    image_end = space.end()
    if image_end > DVD5_SECTORS:
        raise RepackError("The new image would be too big for a single layer DVD. "
                          "This disc image isn't one the mod knows how to lay out.")
    iso.truncate(image_end * SECTOR)
    iso.seek(16 * SECTOR + 80)                  # volume size in the primary descriptor
    iso.write(both_endian(image_end))


# ---- the patch ----------------------------------------------------------------

def read_patch(path):
    with open(path, "rb") as f:
        data = f.read()
    if data[:8] != PATCH_MAGIC:
        raise RepackError(f"{PATCH_NAME} is damaged or from another mod.")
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
    """The modded file from the original on the image (source) and the patch."""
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
                raise RepackError(f"{PATCH_NAME} is damaged.")
            progress(written, entry["target_size"])
    if written != entry["target_size"] or digest.digest() != entry["target_md5"]:
        raise RepackError(f"{entry['name']} didn't come out right. The patch may be damaged.")


# ---- the job -------------------------------------------------------------------

def repack(in_path, out_path, patch_path, log, progress):
    if os.path.abspath(in_path) == os.path.abspath(out_path):
        raise RepackError("Pick a different file to save to: the original stays as it is.")
    entries = read_patch(patch_path)
    work = tempfile.mkdtemp(prefix="mka_endurance_")
    try:
        with open(in_path, "rb") as iso:
            files = list_files(iso)
            sources = {}
            for entry in entries:
                info = find_file(files, entry["name"])
                log(f"Checking {entry['name']}...")
                if info["size"] != entry["source_size"] or \
                        md5_of_range(iso, info["extent"] * SECTOR, info["size"], progress) != entry["source_md5"]:
                    raise RepackError(
                        f"{entry['name']} on this image isn't the one the mod needs.\n"
                        "Use an unmodified NTSC-U copy of Mortal Kombat: Armageddon (SLUS-21410).")
                sources[entry["name"]] = info
            rebuilt = []
            for entry in entries:
                log(f"Building {entry['name']}...")
                path = os.path.join(work, entry["name"].replace("/", "_"))
                rebuild(iso, sources[entry["name"]], entry, path, progress)
                rebuilt.append((entry["name"], path))

        log("Copying the disc image...")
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

        log("Putting the mod on it...")
        with open(out_path, "r+b") as iso:
            replace_files(iso, rebuilt, log)
        log("Done. Load the new image in your emulator or burn it to a disc.")
    finally:
        shutil.rmtree(work, ignore_errors=True)


def bundled_file(name):
    return os.path.join(getattr(sys, "_MEIPASS", os.path.dirname(os.path.abspath(__file__))), name)


def play_done_sound():
    path = bundled_file("done.wav")
    if sys.platform != "win32" or not os.path.isfile(path):
        return
    import winsound
    winsound.PlaySound(path, winsound.SND_FILENAME | winsound.SND_ASYNC)


def patch_location():
    here = os.path.dirname(os.path.abspath(sys.executable if getattr(sys, "frozen", False) else __file__))
    return os.path.join(here, PATCH_NAME)


# ---- the window ----------------------------------------------------------------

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

    in_var, out_var, status_var = tk.StringVar(), tk.StringVar(), tk.StringVar(value="Pick your MKA disc image.")

    def pick_in():
        path = filedialog.askopenfilename(title="Your Mortal Kombat: Armageddon disc image",
                                          filetypes=[("Disc images", "*.iso"), ("All files", "*.*")])
        if path:
            in_var.set(path)
            if not out_var.get():
                out_var.set(os.path.join(os.path.dirname(path), "MKA_Endurance.iso"))

    def pick_out():
        path = filedialog.asksaveasfilename(title="Save the modded image as", defaultextension=".iso",
                                            initialfile="MKA_Endurance.iso", filetypes=[("Disc images", "*.iso")])
        if path:
            out_var.set(path)

    ttk.Label(frame, text="Original MKA image (.iso)").grid(row=0, column=0, sticky="w")
    ttk.Entry(frame, textvariable=in_var, width=60).grid(row=1, column=0)
    ttk.Button(frame, text="Browse...", command=pick_in).grid(row=1, column=1, padx=(6, 0))
    ttk.Label(frame, text="Save the modded image as").grid(row=2, column=0, sticky="w", pady=(8, 0))
    ttk.Entry(frame, textvariable=out_var, width=60).grid(row=3, column=0)
    ttk.Button(frame, text="Browse...", command=pick_out).grid(row=3, column=1, padx=(6, 0))
    bar = ttk.Progressbar(frame, length=420, maximum=1000)
    bar.grid(row=4, column=0, columnspan=2, pady=(12, 4), sticky="we")
    ttk.Label(frame, textvariable=status_var, width=70).grid(row=5, column=0, columnspan=2, sticky="w")
    start = ttk.Button(frame, text="Repack")
    start.grid(row=6, column=0, columnspan=2, pady=(10, 0))
    ttk.Label(frame, text="Made with ermaccer's PAKTool and mkoasm (github.com/ermaccer)",
              foreground="gray").grid(row=7, column=0, columnspan=2, pady=(10, 0))

    def log(text):
        root.after(0, status_var.set, text)

    def progress(done, total):
        root.after(0, bar.configure, {"value": 1000 * done // max(total, 1)})

    def work():
        try:
            repack(in_var.get(), out_var.get(), patch_location(), log, progress)
            play_done_sound()
            root.after(0, messagebox.showinfo, TITLE, "All done! Your Endurance image is ready.")
        except RepackError as error:
            root.after(0, messagebox.showerror, TITLE, str(error))
            log("Stopped.")
        except OSError as error:
            root.after(0, messagebox.showerror, TITLE, f"Couldn't read or write a file:\n{error}")
            log("Stopped.")
        finally:
            root.after(0, start.configure, {"state": "normal"})

    def begin():
        if not os.path.isfile(patch_location()):
            messagebox.showerror(TITLE, f"{PATCH_NAME} needs to be in the same folder as this program.")
            return
        if not in_var.get() or not out_var.get():
            messagebox.showerror(TITLE, "Pick your original image and where to save the new one first.")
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
            repack(sys.argv[1], sys.argv[2], patch_location(), print, progress)
        except RepackError as error:
            print(error)
            sys.exit(1)
        return
    run_window()


if __name__ == "__main__":
    main()
