#!/usr/bin/env python3
"""cdextract - pull the files out of a CD dump (.cue + .bin, a lone .bin, or .iso).

    python cdextract.py game.cue                 extract to ./game_extracted/
    python cdextract.py game.bin -o out          no .cue needed, format is detected
    python cdextract.py game.cue --list          only show what is on the disc
    python cdextract.py game.cue --iso           also write a plain 2048-byte .iso

Output folder:
    files/       the disc's file system
    audio/       CD audio tracks as .wav (needs the .cue to know where they are)
    disc.json    tracks, boot executable, and every file's sector (LBA) and SHA-1

Needs Python 3.8+ and nothing else. The input files are only ever read.
"""

import argparse
import hashlib
import json
import os
import re
import struct
import sys
import wave
from datetime import datetime, timedelta, timezone
from pathlib import Path

SYNC = b"\x00" + b"\xff" * 10 + b"\x00"
CHUNK = 512  # sectors per read

# cue track type -> bytes per sector in the .bin
SECTOR_SIZES = {
    "AUDIO": 2352,
    "MODE1/2048": 2048,
    "MODE1/2352": 2352,
    "MODE2/2048": 2048,
    "MODE2/2336": 2336,
    "MODE2/2352": 2352,
    "CDI/2336": 2336,
    "CDI/2352": 2352,
}


class DiscError(Exception):
    pass


class FormTwo(Exception):
    """A file turned out to contain Mode 2 Form 2 (streaming) sectors."""


# --------------------------------------------------------------------------
# Tracks and cue sheets
# --------------------------------------------------------------------------

class Track:
    def __init__(self, number, kind, path):
        self.number = number
        self.kind = kind
        self.path = path
        self.size = SECTOR_SIZES[kind]  # bytes per sector
        self.indexes = {}               # index number -> frame inside the .bin
        self.pregap = 0                 # silence that is not stored in the .bin
        self.offset = 0                 # byte offset of INDEX 01 in the .bin
        self.sectors = 0
        self.lba = 0                    # disc address of INDEX 01

    @property
    def is_audio(self):
        return self.kind == "AUDIO"


def read_text(path):
    raw = path.read_bytes()
    for encoding in ("utf-8-sig", "cp1252"):
        try:
            return raw.decode(encoding)
        except UnicodeDecodeError:
            pass
    return raw.decode("latin-1")


def msf(text):
    m, s, f = (int(x) for x in text.split(":"))
    return (m * 60 + s) * 75 + f


def find_bin(cue, name):
    """Locate a FILE entry, coping with absolute paths and renamed dumps."""
    base = re.split(r"[\\/]", name)[-1]
    for candidate in (cue.parent / name.replace("\\", "/"), cue.parent / base):
        if candidate.is_file():
            return candidate
    for entry in cue.parent.iterdir():  # case differences on Linux
        if entry.name.lower() == base.lower() and entry.is_file():
            return entry
    return None


def parse_cue(cue):
    files = []  # [path, [tracks]]
    track = None
    for number, line in enumerate(read_text(cue).splitlines(), 1):
        words = line.split()
        if not words:
            continue
        command = words[0].upper()
        try:
            if command == "FILE":
                match = re.match(r'\s*FILE\s+(?:"([^"]*)"|(.+?))\s+(\S+)\s*$', line, re.I)
                name, kind = match.group(1) or match.group(2), match.group(3).upper()
                if kind != "BINARY":
                    raise DiscError(f"{cue.name}: FILE type {kind} is not supported, only BINARY")
                files.append([name, []])
                track = None
            elif command == "TRACK":
                kind = words[2].upper()
                if kind not in SECTOR_SIZES:
                    raise DiscError(f"{cue.name}: track type {kind} is not supported")
                track = Track(int(words[1]), kind, None)
                files[-1][1].append(track)
            elif command == "INDEX":
                track.indexes[int(words[1])] = msf(words[2])
            elif command == "PREGAP":
                track.pregap = msf(words[1])
        except (AttributeError, IndexError, ValueError):
            raise DiscError(f"{cue.name}: cannot understand line {number}: {line.strip()}")

    if not any(tracks for _, tracks in files):
        raise DiscError(f"{cue.name}: no tracks found, is this really a cue sheet?")

    missing = []
    for entry in files:
        path = find_bin(cue, entry[0])
        if path is None and len(files) == 1 and cue.with_suffix(".bin").is_file():
            path = cue.with_suffix(".bin")
            print(f"note: '{entry[0]}' not found, using {path.name} instead")
        if path is None:
            missing.append(entry[0])
        entry[0] = path
    if missing:
        raise DiscError("missing file(s) named in the cue sheet: " + ", ".join(missing))

    disc_lba = 0  # disc address of the current .bin's first sector
    for path, tracks in files:
        total = path.stat().st_size
        for t in tracks:
            if 1 not in t.indexes:
                raise DiscError(f"{cue.name}: track {t.number} has no INDEX 01")
        position = 0  # byte offset of `frame`
        frame = 0
        for i, t in enumerate(tracks):
            t.path = path
            begin = min(t.indexes.values())
            if i == 0:
                position = begin * t.size
            else:
                position += (begin - frame) * tracks[i - 1].size
            frame = begin
            disc_lba += t.pregap
            t.lba = disc_lba + t.indexes[1]
            t.offset = position + (t.indexes[1] - begin) * t.size
            if i + 1 < len(tracks):
                end = min(tracks[i + 1].indexes.values())
                t.sectors = end - t.indexes[1]
            else:
                t.sectors = max(0, (total - t.offset) // t.size)
                end = t.indexes[1] + t.sectors
        disc_lba += end
    return [t for _, tracks in files for t in tracks]


def detect_image(path):
    """Work out the sector layout of an image that has no cue sheet."""
    total = path.stat().st_size
    with open(path, "rb") as f:
        head = f.read(16)
        if head[:12] == SYNC:
            kind = "MODE2/2352" if head[15] == 2 else "MODE1/2352"
        else:
            for kind, skip in (("MODE1/2048", 0), ("MODE2/2336", 8)):
                f.seek(16 * SECTOR_SIZES[kind] + skip)
                if f.read(6) == b"\x01CD001":
                    break
            else:
                raise DiscError(
                    f"{path.name}: no CD data found. It may be an audio track (open the "
                    ".cue instead), or not a CD image at all."
                )
    track = Track(1, kind, path)
    track.sectors = total // track.size
    return [track]


# --------------------------------------------------------------------------
# Sector access
# --------------------------------------------------------------------------

class DataTrack:
    """Reads a data track by disc sector number, whatever the dump format."""

    def __init__(self, track):
        self.track = track
        self.file = open(track.path, "rb")

    def close(self):
        self.file.close()

    def raw(self, lba, count):
        t = self.track
        first = lba - t.lba
        if first < 0 or first + count > t.sectors:
            raise DiscError(f"sector {lba} is outside the data track (dump cut short?)")
        self.file.seek(t.offset + first * t.size)
        data = self.file.read(count * t.size)
        if len(data) != count * t.size:
            raise DiscError(f"unexpected end of {t.path.name} at sector {lba}")
        return data

    def user_data(self, lba, count, strict=False):
        """2048 bytes per sector. strict: raise FormTwo on streaming sectors."""
        data = self.raw(lba, count)
        size = self.track.size
        if size == 2048:
            return data
        out = []
        for i in range(0, len(data), size):
            if size == 2336:
                sub, start = i, i + 8
            elif data[i + 15] == 2:
                sub, start = i + 16, i + 24
            else:
                sub, start = None, i + 16
            if strict and sub is not None and data[sub + 2] & 0x20:
                raise FormTwo
            out.append(data[start:start + 2048])
        return b"".join(out)

    def sectors_2336(self, lba, count):
        """Everything after sync+header: keeps the subheaders streams need."""
        data = self.raw(lba, count)
        size = self.track.size
        return b"".join(data[i + size - 2336:i + size] for i in range(0, len(data), size))


# --------------------------------------------------------------------------
# ISO 9660
# --------------------------------------------------------------------------

class Entry:
    def __init__(self, path, is_dir, extents, mtime):
        self.path = path          # tuple of names
        self.is_dir = is_dir
        self.extents = extents    # [(lba, size in bytes)]
        self.mtime = mtime

    @property
    def name(self):
        return "/".join(self.path)

    @property
    def size(self):
        return sum(size for _, size in self.extents)


def record_time(raw):
    year, month, day, hour, minute, second = raw[:6]
    offset = struct.unpack("b", raw[6:7])[0]
    try:
        zone = timezone(timedelta(minutes=15 * offset))
        return datetime(1900 + year, month, day, hour, minute, second, tzinfo=zone).timestamp()
    except (ValueError, OverflowError, OSError):
        return None


def read_directory(data, lba, size, parent):
    entries = []
    pending = []  # extents of a file split over several records
    for sector in range((size + 2047) // 2048):
        block = data.user_data(lba + sector, 1)
        pos = 0
        while pos < 2048 and block[pos]:
            length = block[pos]
            record = block[pos:pos + length]
            pos += length
            if length < 34 or len(record) < length or 33 + record[32] > length:
                raise DiscError(f"damaged directory record in sector {lba + sector}")
            name = record[33:33 + record[32]]
            if name in (b"\x00", b"\x01"):  # "." and ".."
                continue
            extent = struct.unpack_from("<I", record, 2)[0] + record[1]
            pending.append((extent, struct.unpack_from("<I", record, 10)[0]))
            flags = record[25]
            if flags & 0x80:  # more extents follow
                continue
            text = name.decode("latin-1").split(";")[0]
            if text.endswith("."):
                text = text[:-1]
            entries.append(Entry(parent + (text,), bool(flags & 2), pending,
                                 record_time(record[18:25])))
            pending = []
    return entries


def read_filesystem(data):
    base = data.track.lba
    try:
        descriptor = data.user_data(base + 16, 1)
    except DiscError:
        descriptor = b""
    if descriptor[:6] != b"\x01CD001":
        raise DiscError(f"track {data.track.number} has no ISO 9660 file system")
    volume = descriptor[40:72].decode("latin-1").strip(" \x00")
    root = descriptor[156:190]
    todo = [((), struct.unpack_from("<I", root, 2)[0], struct.unpack_from("<I", root, 10)[0])]
    seen = set()
    entries = []
    while todo:
        path, lba, size = todo.pop(0)
        if lba in seen:  # damaged or booby-trapped discs can loop
            continue
        seen.add(lba)
        for entry in read_directory(data, lba, size, path):
            entries.append(entry)
            if entry.is_dir:
                todo.append((entry.path,) + entry.extents[0])
    return volume, entries


# --------------------------------------------------------------------------
# Output
# --------------------------------------------------------------------------

RESERVED = re.compile(r"(con|prn|aux|nul|com\d|lpt\d)(\..*)?$", re.I)


def safe_name(name):
    """Make a name from the disc safe to create on any OS."""
    name = re.sub(r'[\x00-\x1f<>:"/\\|?*]', "_", name).rstrip(" .")
    if not name or RESERVED.match(name):
        name = "_" + name
    return name


def copy_file(data, entry, target, stream):
    """Write one file, returning (bytes written, sha1)."""
    sha1 = hashlib.sha1()
    written = 0
    with open(target, "wb") as out:
        for lba, size in entry.extents:
            sectors = (size + 2047) // 2048
            for start in range(0, sectors, CHUNK):
                count = min(CHUNK, sectors - start)
                if stream:
                    block = data.sectors_2336(lba + start, count)
                else:
                    block = data.user_data(lba + start, count, strict=True)
                    block = block[:size - start * 2048]
                out.write(block)
                sha1.update(block)
                written += len(block)
    return written, sha1.hexdigest()


def extract_files(data, entries, root):
    listing, problems = [], []
    root.mkdir(parents=True, exist_ok=True)
    used = set()
    for entry in entries:
        target = root.joinpath(*(safe_name(part) for part in entry.path))
        if entry.is_dir:
            target.mkdir(parents=True, exist_ok=True)
            continue
        while str(target).lower() in used:  # names that only differ in case
            target = target.with_name("_" + target.name)
        used.add(str(target).lower())
        target.parent.mkdir(parents=True, exist_ok=True)
        info = {"path": entry.name, "lba": entry.extents[0][0], "size": entry.size}
        if len(entry.extents) > 1:
            info["extents"] = entry.extents
        try:
            try:
                written, sha1 = copy_file(data, entry, target, stream=False)
            except FormTwo:
                written, sha1 = copy_file(data, entry, target, stream=True)
                info["format"] = "raw 2336-byte sectors (XA stream)"
                info["written"] = written
            info["sha1"] = sha1
            if entry.mtime is not None:
                try:
                    os.utime(target, (entry.mtime, entry.mtime))
                except (OSError, OverflowError):
                    pass
            print(f"  {entry.name}  ({written:,} bytes)")
        except DiscError as error:
            target.unlink()  # do not leave half a file that looks complete
            info["error"] = str(error)
            problems.append(f"{entry.name}: {error}")
        listing.append(info)
    return listing, problems


def write_wav(track, target):
    target.parent.mkdir(parents=True, exist_ok=True)
    with open(track.path, "rb") as source, wave.open(str(target), "wb") as out:
        out.setnchannels(2)
        out.setsampwidth(2)
        out.setframerate(44100)
        source.seek(track.offset)
        left = track.sectors * 2352
        while left:
            block = source.read(min(left, CHUNK * 2352))
            if not block:
                raise DiscError(f"track {track.number}: unexpected end of {track.path.name}")
            out.writeframesraw(block)
            left -= len(block)


def write_iso(data, target):
    t = data.track
    with open(target, "wb") as out:
        for start in range(0, t.sectors, CHUNK):
            out.write(data.user_data(t.lba + start, min(CHUNK, t.sectors - start)))


# --------------------------------------------------------------------------
# Boot executable (PS1 / PS2)
# --------------------------------------------------------------------------

def boot_info(data, entries):
    files = {e.name.upper(): e for e in entries if not e.is_dir}
    config = files.get("SYSTEM.CNF")
    if config is None or not config.size:
        return None
    lba, size = config.extents[0]
    text = data.user_data(lba, (size + 2047) // 2048)[:size].decode("latin-1")
    match = re.search(r"^\s*(BOOT2?)\s*=\s*cdrom0?:[\\/]*([^;\s]+)", text, re.I | re.M)
    if not match:
        return None
    path = match.group(2).replace("\\", "/")
    info = {"system": "PS2" if match.group(1).upper() == "BOOT2" else "PS1", "executable": path}
    entry = files.get(path.upper())
    if entry is None:
        info["note"] = "executable named in SYSTEM.CNF is not on the disc"
        return info
    head = data.user_data(entry.extents[0][0], 1)
    if head[:4] == b"\x7fELF":
        info["format"] = "ELF"
        info["entry_point"] = f"0x{struct.unpack_from('<I', head, 24)[0]:08X}"
    elif head[:8] == b"PS-X EXE":
        info["format"] = "PS-X EXE"
        info["entry_point"] = f"0x{struct.unpack_from('<I', head, 16)[0]:08X}"
    return info


# --------------------------------------------------------------------------

def run(args):
    image = args.image
    if not image.is_file():
        raise DiscError(f"{image} does not exist or is not a file")
    if image.suffix.lower() == ".cue":
        tracks = parse_cue(image)
    else:
        tracks = detect_image(image)
        cue = image.with_suffix(".cue")
        if cue.is_file():
            print(f"note: {cue.name} exists; open that instead to get any audio tracks too")

    print(f"{image.name}: {len(tracks)} track(s)")
    for t in tracks:
        print(f"  {t.number:02d}  {t.kind:<10}  sector {t.lba:>6}  {t.sectors:>6} sectors  {t.path.name}")

    out = args.output or Path(image.stem + "_extracted")
    if not args.list:
        if out.exists() and (not out.is_dir() or any(out.iterdir())) and not args.force:
            raise DiscError(f"{out} already exists and is not empty (use --force to write into it)")
        out.mkdir(parents=True, exist_ok=True)

    report = {
        "source": image.name,
        "tracks": [{"number": t.number, "type": t.kind, "file": t.path.name,
                    "lba": t.lba, "sectors": t.sectors} for t in tracks],
    }
    problems = []
    data_tracks = [t for t in tracks if not t.is_audio]
    found = False
    for t in data_tracks:
        data = DataTrack(t)
        try:
            try:
                volume, entries = read_filesystem(data)
            except DiscError as error:
                problems.append(str(error))
                continue
            boot = boot_info(data, entries)
            print(f"\nVolume: {volume or '(no name)'}")
            if boot:
                print("Boot:   " + ", ".join(boot.values()))
            print()
            # Normally there is one data track; keep any extra ones apart.
            suffix = f"_track{t.number:02d}" if found else ""
            found = True
            if args.list:
                for e in entries:
                    if not e.is_dir:
                        print(f"  {e.extents[0][0]:>7}  {e.size:>12,}  {e.name}")
                continue
            listing, bad = extract_files(data, entries, out / ("files" + suffix))
            problems += bad
            report["volume" + suffix] = volume
            report["boot" + suffix] = boot
            report["files" + suffix] = listing
            if args.iso:
                target = out / f"{image.stem}{suffix}.iso"
                write_iso(data, target)
                print(f"\nWrote {target}")
        finally:
            data.close()

    if not args.list:
        for t in tracks:
            if t.is_audio:
                target = out / "audio" / f"track{t.number:02d}.wav"
                write_wav(t, target)
                print(f"  {target.relative_to(out).as_posix()}")
        (out / "disc.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
        print(f"\nOutput: {out.resolve()}")

    if problems:
        print(f"\n{len(problems)} problem(s):", file=sys.stderr)
        for problem in problems:
            print(f"  {problem}", file=sys.stderr)
        return 1
    return 0


def main():
    parser = argparse.ArgumentParser(
        description="Extract the files (and audio tracks) from a .cue/.bin or .iso CD dump.")
    parser.add_argument("image", type=Path, help=".cue, .bin or .iso file")
    parser.add_argument("-o", "--output", type=Path,
                        help="output folder (default: <image name>_extracted here)")
    parser.add_argument("-l", "--list", action="store_true",
                        help="show the contents without extracting")
    parser.add_argument("--iso", action="store_true", help="also write a plain .iso")
    parser.add_argument("-f", "--force", action="store_true",
                        help="write into an output folder that is not empty")
    args = parser.parse_args()
    for stream in (sys.stdout, sys.stderr):
        stream.reconfigure(errors="replace")  # odd file names on old consoles
    try:
        return run(args)
    except (DiscError, OSError) as error:
        print(f"error: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
