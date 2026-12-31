"""Picture files of Bloody Roar 3 (.TI): read, change, write. Plain Python, without Blender.

A picture is width * height * 4 bytes, red green blue alpha, beginning at the top left. Alpha 255 is solid."""
import struct

BITS = {0: 4, 1: 8, 2: 16, 3: 24, 4: 32}
SOLID, HOLES, SOFT, SOFT2 = range(4)  # what the game does with alpha


def _size(entry):  # colour tables have no size of their own
    return 256 if entry[3] == 1 else 16


def _swap(i):  # the console keeps the 256 colours in another order
    return (i & ~0x18) | (i & 8) << 1 | (i & 16) >> 1


FROM_128 = bytes(min(255, (a * 255 + 64) // 128) for a in range(256))
TO_128 = bytes((a * 128 + 127) // 255 for a in range(256))


class Pictures:
    def __init__(self, data):
        self.data = bytearray(data)
        size, self.tables, self.count, self.start = struct.unpack_from('<IHHI', data)
        if size != 16 or self.start > len(data) or 16 * (1 + self.tables + self.count) > self.start:
            raise ValueError('This is not a picture file of Bloody Roar 3')
        self.entries = [list(struct.unpack_from('<4HIhH', data, 16 + 16 * i)) for i in range(self.tables + self.count)]

    def entry(self, number):
        return self.entries[self.tables + number]

    def table_of(self, number):
        t = self.entry(number)[5]
        return self.entries[t] if 0 <= t < self.tables and self.entry(number)[3] & 7 < 2 else None

    def size(self, number):
        return tuple(self.entry(number)[1:3])

    def bits(self, number):
        return BITS[self.entry(number)[3] & 7]

    def alpha(self, number):
        return self.entry(number)[3] >> 4 & 3

    def place(self, number):
        """Where it goes in the video memory. Models name their pictures by that."""
        return self.entry(number)[0]

    def number_at(self, place):
        for i in range(self.count):
            if self.place(i) == place:
                return i
        return -1

    def shares(self, number):
        """Other pictures with the same colour table."""
        t = self.entry(number)[5]
        return [i for i in range(self.count) if i != number and self.table_of(i) and self.entry(i)[5] == t] if self.table_of(number) else []

    def _colours(self, number):
        table = self.table_of(number)
        n, at = _size(table), self.start + table[4]
        raw = [bytes(self.data[at + 4 * (_swap(i) if n == 256 else i):][:4]) for i in range(n)]
        return raw

    def _indices(self, number):
        e = self.entry(number)
        n, at = e[1] * e[2], self.start + e[4]
        if e[3] & 7 == 1:
            return bytes(self.data[at:at + n])
        out = bytearray()
        for b in self.data[at:at + (n + 1) // 2]:
            out += bytes((b & 15, b >> 4))
        return bytes(out[:n])

    def read(self, number):
        e = self.entry(number)
        if e[3] & 8:
            raise ValueError('Packed pictures are not supported')
        kind, n, at = e[3] & 7, e[1] * e[2], self.start + e[4]
        if kind < 2:
            colours = [c[:3] + FROM_128[c[3]:c[3] + 1] for c in self._colours(number)]
            return b''.join([colours[i] for i in self._indices(number)])
        raw = bytes(self.data[at:at + n * BITS[kind] // 8])
        out = bytearray(b'\xff' * (n * 4))
        if kind == 2:
            for i, v in enumerate(struct.unpack('<%dH' % n, raw)):
                out[4 * i:4 * i + 4] = bytes(((v & 31) * 255 // 31, (v >> 5 & 31) * 255 // 31, (v >> 10 & 31) * 255 // 31, 255 if v >> 15 else 0))
            return bytes(out)
        step = BITS[kind] // 8
        for c in range(3):
            out[c::4] = raw[c::step]
        if step == 4:
            out[3::4] = raw[3::4].translate(FROM_128)
        return bytes(out)

    def write(self, number, pixels):
        """Same size as before. Gives False if nothing has changed."""
        e = self.entry(number)
        n, at = e[1] * e[2], self.start + e[4]
        if len(pixels) != n * 4:
            raise ValueError('Picture %d has to stay %d x %d' % (number, e[1], e[2]))
        if bytes(pixels) == self.read(number):
            return False
        kind = e[3] & 7
        if kind < 2:
            self._write_table(number, bytes(pixels))
        elif kind == 2:
            p = pixels
            self.data[at:at + 2 * n] = struct.pack('<%dH' % n, *(p[i] >> 3 | p[i + 1] >> 3 << 5 | p[i + 2] >> 3 << 10 | (p[i + 3] > 127) << 15
                                                                 for i in range(0, 4 * n, 4)))
        else:
            step = BITS[kind] // 8
            new = bytearray(n * step)
            for c in range(3):
                new[c::step] = pixels[c::4]
            if step == 4:
                new[3::4] = bytes(pixels[3::4]).translate(TO_128)
            self.data[at:at + n * step] = new
        return True

    def _write_table(self, number, pixels):
        e, table = self.entry(number), self.table_of(number)
        if self.shares(number):
            raise ValueError('Picture %d shares its colours with others' % number)
        size = _size(table)
        dots = [pixels[i:i + 3] + TO_128[pixels[i + 3]:pixels[i + 3] + 1] for i in range(0, len(pixels), 4)]
        if e[3] >> 4 & 3 == SOLID:
            dots = [d[:3] + b'\x80' for d in dots]
        elif e[3] >> 4 & 3 == HOLES:
            dots = [d[:3] + (b'\x80' if d[3] >= 64 else b'\0') for d in dots]
        dots = [d if d[3] else b'\0\0\0\0' for d in dots]
        colours, index = fewer(dots, size)
        colours += [b'\0\0\0\x80'] * (size - len(colours))
        at = self.start + table[4]
        for i, c in enumerate(colours):
            j = _swap(i) if size == 256 else i
            self.data[at + 4 * j:at + 4 * j + 4] = c
        flat = bytes([index[d] for d in dots])
        at = self.start + e[4]
        if size == 256:
            self.data[at:at + len(flat)] = flat
        else:
            flat += b'\0' * (len(flat) & 1)
            self.data[at:at + len(flat) // 2] = bytes([flat[i] | flat[i + 1] << 4 for i in range(0, len(flat), 2)])


def fewer(dots, most):
    """The best colours for a picture, and which one each colour gets."""
    count = {}
    for d in dots:
        count[d] = count.get(d, 0) + 1
    if len(count) <= most:
        colours = sorted(count)
        return colours, {c: i for i, c in enumerate(colours)}
    boxes = [_box([(c, n) for c, n in count.items()])]
    while len(boxes) < most:
        i = max(range(len(boxes)), key=lambda k: boxes[k][0])
        spread, channel, some = boxes[i]
        if spread <= 0:
            break
        some.sort(key=lambda x: x[0][channel])
        half, total, k = sum(n for _, n in some) / 2, 0, 0
        while k < len(some) - 1 and total + some[k][1] <= half:
            total += some[k][1]
            k += 1
        k = max(k, 1)
        boxes[i:i + 1] = [_box(some[:k]), _box(some[k:])]
    colours, index = [], {}
    for _, _, some in boxes:
        n = sum(x[1] for x in some)
        for c, _ in some:
            index[c] = len(colours)
        colours.append(bytes(min(255, (sum(c[k] * m for c, m in some) + n // 2) // n) for k in range(4)))
    return colours, index


def _box(some):
    n = sum(x[1] for x in some)
    best = (-1.0, 0)
    for k in range(4):
        mean = sum(c[k] * m for c, m in some) / n
        best = max(best, (sum((c[k] - mean) ** 2 * m for c, m in some), k))
    return (best[0] if len(some) > 1 else 0.0, best[1], some)
