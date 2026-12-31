"""Writes the notes in tools/br3/runner_notes into the runner files, as comments.

    python -I tools/br3/annotate.py            write the notes (run it again after the runner was made again)
    python -I tools/br3/annotate.py --check    only check, change nothing
    python -I tools/br3/annotate.py --remove   take the comments out again
    python -I tools/br3/annotate.py --cases    make cases.txt again, after notes for new cases (needs Ghidra's output, see readfn.py)

Only lines that start with //| are added or taken out. The code stays as it is and every file keeps its date,
so nothing has to be built again.

How a notes file looks:

    = 0x1BBB2C | Debug pause: opens it         a function and its short title
    Any text.                                  goes above the function
    3: text        3,4: text                   goes above that case of the function's (first) table of cases
    @0x1BBB44: text                            goes above that instruction
"""
import glob, os, re, struct, sys
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, HERE)
CASES = os.path.join(HERE, 'cases.txt')   # where the cases with a note begin, so that this works without Ghidra
MARK = b'//| '
RUNNER = os.path.join(ROOT, 'PS2Recomp', 'ps2xRuntime', 'src', 'runner')

def read_notes():
    notes = {}
    for path in sorted(glob.glob(os.path.join(HERE, 'runner_notes', '*.txt'))):
        now = None
        for n, line in enumerate(open(path, encoding='ascii'), 1):
            line = line.rstrip(); where = '%s line %d' % (os.path.basename(path), n)
            if line.startswith('#') or not line: continue
            if line.startswith('= '):
                m = re.match(r'= 0x([0-9A-F]+) \| (.+)$', line)
                if not m: sys.exit(where + ': not understood')
                a = int(m[1], 16)
                if a in notes: sys.exit('%s: 0x%X is there twice' % (where, a))
                now = notes[a] = {'title': m[2], 'text': [], 'case': {}, 'at': {}}; continue
            if now is None: continue
            m = re.match(r'(\d+(?:,\d+)*): (.+)$', line)
            if m:
                for k in m[1].split(','):
                    if int(k) in now['case']: sys.exit('%s: case %s is there twice' % (where, k))
                    now['case'][int(k)] = m[2]
                continue
            m = re.match(r'@0x([0-9A-F]+): (.+)$', line)
            if m: now['at'][int(m[1], 16)] = m[2]; continue
            now['text'].append(line)
    return notes

def without(data):
    return b''.join(l for l in data.splitlines(True) if not l.lstrip(b' ').startswith(MARK))

def tables(a, refs, size, elf):
    out = []
    for x in sorted(refs[a]):
        if not 0x1F0000 <= x < 0x20DE00: continue
        t = []
        while x + 4 * len(t) < 0x20DE00:
            w = struct.unpack_from('<I', elf, x + 4 * len(t) - 0xFF000)[0]
            if not a < w < a + size[a]: break
            t.append(w)
        if len(t) > 2: out.append(t)
    return out

def write_cases():
    import readfn, parts
    g = readfn.Game(); _, _, refs, size = parts.find(g); lines = []
    for a, note in sorted(read_notes().items()):
        if not note['case']: continue
        t = tables(a, refs, size, g.elf)
        if not t: sys.exit('0x%X has no table of cases' % a)
        if max(note['case']) >= len(t[0]): sys.exit('0x%X has no case %d' % (a, max(note['case'])))
        lines.append('%X %s\n' % (a, ' '.join('%d:%X' % (k, t[0][k]) for k in sorted(note['case']))))
    with open(CASES, 'w', encoding='ascii', newline='\n') as f:
        f.write('# Made by annotate.py --cases: function, then number and address of each case that has a note.\n' + ''.join(lines))
    print('%d functions with cases' % len(lines))

def with_notes(a, note, data, cases):
    at = {}
    if note['case']:
        for k, text in sorted(note['case'].items()):
            if k not in cases.get(a, {}): sys.exit('0x%X, case %d is not in cases.txt; make that again with --cases' % (a, k))
            at.setdefault(cases[a][k], []).append('%d: %s' % (k, text))
    for x, text in note['at'].items(): at.setdefault(x, []).append(text)
    out, head, left = [], False, set(at); end = b'\r\n' if b'\r\n' in data else b'\n'
    for line in data.splitlines(True):
        if line.startswith((b'// Function:', b'void ')) and not head:
            head = True
            for text in [note['title']] + note['text']: out.append(MARK + text.encode() + end)
        m = re.match(rb'    // 0x([0-9a-f]+): ', line)
        if m and int(m[1], 16) in left:
            x = int(m[1], 16); left.discard(x)
            for text in at[x]: out.append(b'    ' + MARK + text.encode() + end)
        out.append(line)
    if not head or left: sys.exit('0x%X: no place for %s' % (a, ' '.join('0x%X' % x for x in sorted(left)) or 'the text'))
    return b''.join(out)

def main():
    what = sys.argv[1] if len(sys.argv) > 1 else ''
    if what == '--cases': return write_cases()
    if what not in ('', '--check', '--remove'): sys.exit(__doc__)
    if not os.path.isdir(RUNNER): sys.exit('There is no runner yet. Make the game first.')
    files = {}
    for f in os.listdir(RUNNER):
        m = re.match(r'.*_0x([0-9a-f]+)\.cpp$', f)
        if m: files.setdefault(int(m[1], 16), []).append(f)
    notes = read_notes(); ready = []; cases = {}
    for line in open(CASES, encoding='ascii'):
        if not line.startswith('#'):
            a, *all_of_it = line.split(); cases[int(a, 16)] = {int(k): int(x, 16) for k, x in (c.split(':') for c in all_of_it)}
    for a, note in sorted(notes.items()):                   # everything is worked out before the first file is written
        if len(files.get(a, [])) != 1: sys.exit('0x%X: %d runner files' % (a, len(files.get(a, []))))
        path = os.path.join(RUNNER, files[a][0]); old = open(path, 'rb').read(); bare = without(old)
        new = bare if what == '--remove' else with_notes(a, note, bare, cases)
        if without(new) != bare: sys.exit('0x%X: the code would change' % a)
        ready.append((path, old, new))
    changed = 0
    for path, old, new in ready:
        if old == new: continue
        changed += 1
        if what != '--check':
            date = os.stat(path)
            with open(path, 'wb') as f: f.write(new)
            os.utime(path, ns=(date.st_atime_ns, date.st_mtime_ns))
    lines = sum(len(n['text']) + 1 + len(n['case']) + len(n['at']) for n in notes.values())
    print('%d functions, %d lines of notes, %d files %s' % (len(notes), lines, changed, 'would change' if what == '--check' else 'written'))

if __name__ == '__main__': main()
