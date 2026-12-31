#!/usr/bin/env python3
"""Pictures of Bloody Roar 3: from a .TI file into PNG files and back.

    python -I tools/pictures.py game/unpacked/chr/yug/0000.ti              makes the folder 0000_ti with 00.png, 01.png ...
    python -I tools/pictures.py game/unpacked/chr/yug/0000.ti my_folder    the same into another folder
    python -I tools/pictures.py --back 0000.ti my_folder new.ti            writes changed PNG files into a new .TI

A picture keeps its size. Most have 256 colours; if yours has more, the closest ones are taken. The original is never changed."""
import argparse
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent / 'blender' / 'io_bloody_roar_3'))
import png  # noqa: E402
import ti  # noqa: E402


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--back', action='store_true', help='from PNG files into a new .TI')
    ap.add_argument('ti', type=Path)
    ap.add_argument('folder', type=Path, nargs='?')
    ap.add_argument('new', type=Path, nargs='?')
    a = ap.parse_args()
    pictures = ti.Pictures(a.ti.read_bytes())
    folder = a.folder or a.ti.with_name(a.ti.stem + '_ti')
    if not a.back:
        folder.mkdir(parents=True, exist_ok=True)
        for i in range(pictures.count):
            png.write(folder / ('%02d.png' % i), *pictures.size(i), pictures.read(i))
        print('%d pictures are in %s' % (pictures.count, folder))
        return
    if not a.new or a.new.resolve() == a.ti.resolve():
        sys.exit('Say where the new .TI goes. It must not be the original.')
    changed = []
    for i in range(pictures.count):
        path = folder / ('%02d.png' % i)
        if path.exists():
            w, h, pixels = png.read(path)
            if (w, h) != pictures.size(i):
                sys.exit('%s has %d x %d, but has to have %d x %d' % (path, w, h, *pictures.size(i)))
            if pictures.write(i, pixels):
                changed.append(i)
    a.new.parent.mkdir(parents=True, exist_ok=True)
    a.new.write_bytes(pictures.data)
    print('%s: changed pictures %s' % (a.new, ', '.join(map(str, changed)) or 'none'))


if __name__ == '__main__':
    try:
        main()
    except (OSError, ValueError) as e:
        sys.exit(str(e))
