"""Motion files of Bloody Roar 3 (.MOT): read, change, write. Plain Python, without Blender.

A motion has tracks. Each moves one bone, which it names by its number, and has keys: a time in seconds and four values.
  place      x y z -         in centimeters, from the bone's normal place
  size       x y z -
  direction  x y z roll      where the bone's own Y axis goes, 1 long, and how far it turns around that, in degrees"""
import math
import struct

PLACE, SIZE, DIRECTION, TIMES = 0x01, 0x02, 0x08, 0x40
STRAIGHT, CURVE = 0x2000000, 0x4000000
KIND = {PLACE: 0x2000021, SIZE: 0x2000022, DIRECTION: 0x2000028}


class Track:
    def __init__(self, flags, bone, times, values=None, end=None):
        self.flags, self.bone, self.times, self.values = flags, bone, times, values
        self.end = end if end is not None else (times[-1] if times else 0.0)

    @property
    def what(self):
        return TIMES if self.flags & TIMES else PLACE if self.flags & 1 else SIZE if self.flags & 2 else DIRECTION


class Motion:
    def __init__(self, length, tracks, flags=0, second=None):
        self.length, self.tracks, self.flags = length, tracks, flags
        times = next((t.times for t in tracks if t.what == TIMES), [length])
        self.second = second if second is not None else (times[1] if len(times) > 1 else length)


class Motions:
    def __init__(self, data):
        zero, loaded, self.first, count, table = struct.unpack_from('<4hI', data)
        if zero or loaded or table != 16 or count < 0 or 16 + 4 * count > len(data):
            raise ValueError('This is not a motion file of Bloody Roar 3')
        places = struct.unpack_from('<%dI' % count, data, table)
        self.order = sorted({p for p in places if p})
        ends = dict(zip(self.order, self.order[1:] + [len(data)]))
        self.start = self.order[0] if self.order else len(data)
        self.raw = [bytes(data[p:ends[p]]) if p else None for p in places]
        self.order = sorted((i for i, p in enumerate(places) if p), key=lambda i: places[i])

    def grow(self, number):
        """Makes places up to this number. Only for files of a mod: the game's own have the size that it knows."""
        self.raw += [None] * (number - self.first + 1 - len(self.raw))

    def numbers(self):
        return [self.first + i for i, r in enumerate(self.raw) if r is not None]

    def has(self, number):
        return 0 <= number - self.first < len(self.raw) and self.raw[number - self.first] is not None

    def get(self, number):
        return read_motion(self.raw[number - self.first])

    def set(self, number, motion):
        i = number - self.first
        if not 0 <= i < len(self.raw):
            raise ValueError('The file has places for the numbers %d to %d' % (self.first, self.first + len(self.raw) - 1))
        if self.raw[i] is None:
            self.order.append(i)
        self.raw[i] = write_motion(motion)

    def write(self):
        start = max(self.start, (16 + 4 * len(self.raw) + 15) & ~15)
        places, body = [0] * len(self.raw), bytearray()
        for i in self.order:
            places[i] = start + len(body)
            body += self.raw[i]
            if i != self.order[-1]:
                body += bytes(-len(body) % 16)
        head = struct.pack('<4h2I', 0, 0, self.first, len(self.raw), 16, start + len(body)) + struct.pack('<%dI' % len(places), *places)
        return head + bytes(start - len(head)) + bytes(body)


def empty():
    """A file without motions."""
    return Motions(struct.pack('<4h2I', 0, 0, 0, 0, 16, 16))


def read_motion(raw):
    flags, count, table, second, length = struct.unpack_from('<HhIff', raw)
    tracks = []
    for i in range(count):
        kind, bone, n, end, _, times, values, _, _ = struct.unpack_from('<Ihhf5I', raw, table + 32 * i)
        t = list(struct.unpack_from('<%df' % n, raw, times))
        v = None
        if not kind & TIMES:
            step = 0x50 if kind & CURVE else 0x10
            v = [struct.unpack_from('<%df' % (step // 4), raw, values + step * k) for k in range(n)]
        tracks.append(Track(kind, bone, t, v, end))
    return Motion(length, tracks, flags, second)


def write_motion(motion):
    head = struct.pack('<HhIff', motion.flags, len(motion.tracks), 16, motion.second, motion.length)
    table, data, start = b'', bytearray(), 16 + 32 * len(motion.tracks)
    for t in motion.tracks:
        times = start + len(data)
        data += struct.pack('<%df' % len(t.times), *t.times)
        data += bytes(-len(data) % 16)
        values = 0
        if t.values is not None:
            values = start + len(data)
            for v in t.values:
                data += struct.pack('<%df' % len(v), *v)
        table += struct.pack('<Ihhf5I', t.flags, t.bone, len(t.times), t.end, 0, times, values, 0, 0)
    return head + table + bytes(data)


def value_at(track, time):
    """The four values of a track, like the game works them out."""
    t, v = track.times, track.values
    if time >= t[-1]:
        return v[-1][:4]
    if time <= t[0]:
        return v[0][:4]
    i = max(k for k in range(len(t)) if t[k] <= time)
    f = (time - t[i]) / (t[i + 1] - t[i])
    if track.flags & CURVE:
        a, b, c, d = (v[i][4 * k:4 * k + 4] for k in range(1, 5))
        return tuple(((a[k] * f + b[k]) * f + c[k]) * f + d[k] for k in range(4))
    return tuple(v[i][k] * (1 - f) + v[i + 1][k] * f for k in range(4))


def turn_from(direction):
    """3 rows, like the matrices in ttm.py."""
    x, y, z, roll = direction
    n = math.sqrt(x * x + y * y + z * z) or 1.0
    x, y, z = x / n, y / n, z / n
    s = x * x + z * z
    if s == 0.0:
        m = [[1.0, 0.0, 0.0], [0.0, 1.0 if y >= 0 else -1.0, 0.0], [0.0, 0.0, 1.0]]
    else:
        k = (1.0 - y) / s
        m = [[z * z * k + y, -x, -x * z * k], [x, y, z], [-x * z * k, -z, x * x * k + y]]
    c, s = math.cos(math.radians(roll)), math.sin(math.radians(roll))
    return [[c * m[0][i] - s * m[2][i] for i in range(3)], m[1], [s * m[0][i] + c * m[2][i] for i in range(3)]]


def direction_from(m, near=None):
    """The other way. near: roll of the key before, so that it takes the short way."""
    x, y, z = m[1]
    n = math.sqrt(x * x + y * y + z * z) or 1.0
    x, y, z = x / n, y / n, z / n
    if y < -0.999999:
        x, y, z = 0.0014142, -0.999999, 0.0
    flat = turn_from((x, y, z, 0.0))
    c = sum(m[0][i] * flat[0][i] for i in range(3))
    s = -sum(m[0][i] * flat[2][i] for i in range(3))
    roll = math.degrees(math.atan2(s, c))
    if near is not None:
        roll += 360.0 * round((near - roll) / 360.0)
    return x, y, z, roll
