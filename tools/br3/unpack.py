#!/usr/bin/env python3
"""Takes the files out of Bloody Roar 3's IMAGE00.DAT, so that you can look at them or change them for a mod.

    python unpack.py IMAGE00.DAT                  all of them, into the folder "unpacked" where you are now
    python unpack.py IMAGE00.DAT -o my_folder     into another folder
    python unpack.py IMAGE00.DAT chr/yug          only what begins like this, more than one is fine
    python unpack.py IMAGE00.DAT chr/yug --list   only shows names and sizes

Instead of IMAGE00.DAT you can give the folder it is in, or the folder that cdextract.py made.
IMAGE00.TBL is the list of what is inside. It has to lie next to it, or say where it is with --tbl.

A changed file goes into the folder "files" of a mod, with the same path. The game's own files are only read, and nothing
of them may be given to others. Needs Python 3.8+ and nothing else."""
import argparse, struct, sys
from pathlib import Path


def beside(folder, name):
    """The file with this name in a folder, in capital or small letters."""
    return next((f for f in sorted(folder.iterdir()) if f.is_file() and f.name.lower() == name.lower()), None)


def find(source, tbl):
    """IMAGE00.DAT and IMAGE00.TBL, from what was given."""
    if not source.exists():
        sys.exit(f'There is no {source}\nGive IMAGE00.DAT or its folder first, then the names: unpack.py IMAGE00.DAT chr/yug')
    if source.is_dir():
        data = next((f for f in (beside(d, 'IMAGE00.DAT') for d in (source, source / 'files') if d.is_dir()) if f), None)
        if not data:
            sys.exit(f'There is no IMAGE00.DAT in {source}')
    elif source.suffix.lower() == '.tbl':
        tbl = tbl or source
        data = beside(source.resolve().parent, source.stem + '.DAT')
        if not data:
            sys.exit(f'There is no {source.stem}.DAT next to {source}')
    elif source.suffix.lower() in ('.cue', '.bin', '.iso'):
        sys.exit(f'{source.name} is a whole disc. Take it apart with cdextract.py first, then give the folder that it makes')
    else:
        data = source
    tbl = tbl or beside(data.resolve().parent, data.stem + '.TBL')
    if not tbl:
        sys.exit(f'There is no {data.stem}.TBL next to {data}. Say where it is with --tbl')
    return data, tbl


def files(tbl):
    """Name in small letters, where it begins, size."""
    table = tbl.read_bytes()
    count, = struct.unpack_from('<H', table, 4)
    first, = struct.unpack_from('<I', table, 8)
    for i in range(count):
        name, begin, size = struct.unpack_from('<III', table, first + 12 * i)
        if size:
            yield table[name:table.index(b'\0', name)].decode('latin1').replace('\\', '/').lower(), begin, size


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('source', type=Path, help='IMAGE00.DAT, or a folder with it')
    ap.add_argument('begin', nargs='*', help='beginnings of names, like chr/yug')
    ap.add_argument('-o', '--out', type=Path, default=Path('unpacked'), help='where the files go (default: "unpacked" where you are now)')
    ap.add_argument('--tbl', type=Path, help='IMAGE00.TBL, if it is not next to IMAGE00.DAT')
    ap.add_argument('--list', action='store_true', help='only show names and sizes')
    a = ap.parse_args()
    wanted = tuple(b.replace('\\', '/').lower().lstrip('/') for b in a.begin) or ('',)
    count = total = 0
    try:
        source, tbl = find(a.source, a.tbl)
        found = [f for f in files(tbl) if f[0].startswith(wanted)]
        if not found:
            sys.exit('Nothing begins like ' + ', '.join(a.begin) if a.begin else f'{tbl} is empty')
        end = source.stat().st_size
        for name, begin, size in found:
            if '..' in name.split('/') or ':' in name or name.startswith('/'):
                sys.exit(f'strange name: {name}')
            if begin + size > end:
                sys.exit(f'{source} is too short for {name}. Is it complete, and does {tbl} belong to it?')
        with open(source, 'rb') as data:
            for name, begin, size in found:
                count, total = count + 1, total + size
                if a.list:
                    print(f'{size:>9}  {name}')
                    continue
                data.seek(begin)
                to = a.out / name
                to.parent.mkdir(parents=True, exist_ok=True)
                to.write_bytes(data.read(size))
    except OSError as e:
        sys.exit(f'That did not work: {e}')
    except (struct.error, ValueError):
        sys.exit(f'{tbl} is not the list of a Bloody Roar 3 IMAGE00.DAT')
    print(f'{count} files, {total / 1048576:.1f} MB' + ('' if a.list else f', in {a.out.resolve()}'))


if __name__ == '__main__':
    main()
