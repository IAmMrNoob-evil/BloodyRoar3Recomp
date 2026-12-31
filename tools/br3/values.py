"""What is at an address of Bloody Roar 3 (US version)?

    python -I tools/br3/values.py 1F5294 20BFC8     says it for one or more addresses
    python -I tools/br3/values.py fog               looks for a word
    python -I tools/br3/values.py --check           looks for mistakes in values.txt
"""
import os, re, sys

HERE = os.path.dirname(os.path.abspath(__file__))


def load():
    out = []
    with open(os.path.join(HERE, "values.txt"), encoding="utf-8") as f:
        for number, line in enumerate(f, 1):
            line = line.strip()
            if not line or line[0] == "#":
                continue
            m = re.fullmatch(r"([0-9A-F]{6}) ([0-9A-F]+) \| (.+)", line)
            if not m:
                sys.exit("values.txt line %d is not understood: %s" % (number, line))
            out.append((int(m[1], 16), int(m[2], 16), m[3]))
    return out


def find(values, address):
    """The smallest entry that holds this address."""
    hits = [v for v in values if v[0] <= address < v[0] + v[1]]
    return min(hits, key=lambda v: v[1]) if hits else None


def main():
    values = load()
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    if sys.argv[1] == "--check":
        bad = 0
        ordered = sorted(values)
        for a, b in zip(ordered, ordered[1:]):
            inside = b[0] + b[1] <= a[0] + a[1]
            if a[0] == b[0] or (b[0] < a[0] + a[1] and not inside):
                bad += 1
                print("%X (%s) and %X (%s) are in each other's way" % (a[0], a[2][:30], b[0], b[2][:30]))
        print("%d entries, %d mistakes" % (len(values), bad))
        sys.exit(bad != 0)
    for word in sys.argv[1:]:
        plain = word.upper().removeprefix("0X")
        if re.fullmatch(r"[0-9A-F]{6}", plain):
            hit = find(values, int(plain, 16))
            print("%s  %s" % (plain, "%X +0x%X: %s" % (hit[0], int(plain, 16) - hit[0], hit[2]) if hit else "not in the list"))
        else:
            for v in values:
                if word.lower() in v[2].lower():
                    print("%X  %s" % (v[0], v[2]))


if __name__ == "__main__":
    main()
