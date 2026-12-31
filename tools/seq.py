#!/usr/bin/env python3
"""Shows a script of Bloody Roar 3 (.SEQ) as text, for reading.

    python -I tools/seq.py select.seq              everything that can be reached from its beginning
    python -I tools/seq.py select.seq 0x1380 0x14  from other places too

Commands are "group.number values": tN is a value of the thread, gN one of the whole script, [x+N] what lies at that address, 0x32+N data of the
game. documentation/game/scripts.md says what the groups do. How long a command is, is known for most of them; '??' marks a guess."""
import struct, sys

JUMP = range(0x32, 0x3C)
CALL = range(0x3C, 0x45)
# (group, number): words behind the values. 's' a text
MORE = {(0, 4): 's', (0, 3): 0, (1, 2): 1, (1, 3): 1, (2, 0): 1, (2, 1): 1, (2, 2): 's', (2, 3): 's', (0xF, 0): 's', (0x1F, 0): 1, (0x1F, 1): 1, (0x1F, 2): 1, (0x1F, 8): 's',
        (0x20, 0): 1, (0x20, 1): 1}
NOVALUES = {0: range(8), 1: [0, 2, 4, 6, *JUMP, *CALL, *range(0x45, 0x4E), 0x4F], 2: [10, 11, 13]}
ONE = {1: [1, 3, 5, 7, 0x4E, 0x50, 0x51], 2: [6, 7, 8, 9], 0x1F: [3, 4, 9, 0xB], 0x20: [3, 4, 5, 6, 7, 8, 0xD]}
TEXT = set(b'abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789/\\_- :')
ENDS = {(0, 1), (0, 2), (1, 0x32), (1, 0x45)}


class Script:
    def __init__(self, data):
        self.d = data
        self.done, self.names = {}, {}

    def word(self, at):
        return struct.unpack_from('<I', self.d, at)[0] if at + 4 <= len(self.d) else 0

    def value(self, kind, at):
        """Text of the value and where it goes on; at is behind the word that holds its kind."""
        if kind & 0x40:
            k = kind & 0x3F
            n = struct.unpack('<i', struct.pack('<I', self.word(at)))[0]
            return '[%s%+#x]' % (self.name(k), n), at + 4
        if kind & 0x80:
            a, b = struct.unpack_from('<Hh', self.d, at)
            return '[%s+%s%+#x]' % (self.name(kind & 0x3F), self.name(a & 0x3F), b), at + 4
        if kind in (0x3E, 0x3F):
            w = self.word(at)
            f = struct.unpack('<f', struct.pack('<I', w))[0]
            return ('%#x' % w if w < 0x10000 or w > 0xFFFF0000 or not 1e-4 < abs(f) < 1e7 else '%g' % f), at + 4
        return self.name(kind), at

    @staticmethod
    def name(k):
        return 't%d' % k if k < 0x18 else 'g%d' % (k - 0x18) if k < 0x30 else '#%02x' % k

    def text(self, at):
        end = self.d.index(b'\0', at)
        return repr(self.d[at:end].decode('latin1')), (end // 4 + 1) * 4

    def command(self, at):
        g, n, a, b = self.d[at:at + 4]
        out, to, p = [], [], at + 4
        if g in NOVALUES and n in NOVALUES[g]:
            if g == 1 and n in (0, 2, 4, 6):
                out.append('%d' % struct.unpack_from('<h', self.d, at + 2)[0])
        elif g in ONE and n in ONE[g]:
            # the only value has its kind in the last byte
            t, p = self.value(b, p)
            out.append(t)
        else:
            t, q = self.value(a, p)
            out.append(t)
            if q != p:
                b, q = self.d[q], q + 4
            t, p = self.value(b, q)
            out.append(t)
        more = MORE.get((g, n), 0)
        if g == 1 and (n in JUMP or n in CALL):
            more = 1
        if g == 1 and n in (0x50, 0x51):
            count = self.word(p)
            all_ = [self.word(p + 4 + 4 * i) for i in range(min(count, 200))]
            out.append('{' + ' '.join('%#x' % x for x in all_) + '}')
            to += [x for x in all_ if x]
            p += 4 + 4 * count
        elif more == 's' or (more == 0 and p + 8 <= len(self.d) and all(c in TEXT for c in self.d[p:p + 4])):
            t, p = self.text(p)
            out.append(t)
        elif more:
            for _ in range(more):
                out.append('-> %#x' % self.word(p))
                if g in (1, 2):
                    to.append(self.word(p) + (16 if g == 2 else 0))     # a script begins with 16 bytes about itself
                p += 4
        if (g, n) == (8, 8) and out[-1].startswith('0x'):
            to.append(int(out[-1], 16))         # nearly always a place where the script goes on later
        if (g, n) == (0x20, 0):
            to += self.field(self.word(p - 4))
        return g, n, out, to, p

    def field(self, at):
        """A choice field: flags, columns, rows, what cancel starts, .., the buttons, then for each line picture, three animations, .., what it starts"""
        flags, wide, high, cancel = struct.unpack_from('<4I', self.d, at)
        words = struct.unpack_from('<8I', self.d, at)
        text = ['field %dx%d %s' % (wide, high, ' '.join('%x' % x for x in words))]
        to = [cancel] if cancel else []
        for i in range(min(wide * high, 40)):
            w = struct.unpack_from('<6I', self.d, at + 0x20 + 0x18 * i)
            text.append('          line %d: %s' % (i, ' '.join('%x' % x for x in w)))
            if w[5]:
                to.append(w[5])
        self.done[at] = ('\n'.join(text), at + 0x20 + 0x18 * wide * high)
        return to

    def run(self, starts):
        todo = list(starts)
        while todo:
            at = todo.pop()
            while 0 <= at + 4 <= len(self.d) and at not in self.done:
                g, n = self.d[at], self.d[at + 1]
                if g > 0x2C:
                    self.done[at] = ('?? %08x' % self.word(at), at + 4)
                    break
                try:
                    g, n, out, to, p = self.command(at)
                except (struct.error, ValueError, IndexError):
                    self.done[at] = ('?? end', at + 4)
                    break
                self.done[at] = ('%02x.%-3d %s' % (g, n, ', '.join(out)), p)
                for x in to:
                    self.names[x] = 1
                    todo.append(x)
                if (g, n) in ENDS:
                    break
                at = p

    def show(self):
        last = None
        for at in sorted(self.done):
            if last is not None and at != last:
                print()
            text, last = self.done[at]
            print('%s%05x  %s' % ('>' if at in self.names else ' ', at, text))


if __name__ == '__main__':
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    script = Script(open(sys.argv[1], 'rb').read())
    script.run([int(x, 16) for x in sys.argv[2:]] or [0x10])
    script.show()
