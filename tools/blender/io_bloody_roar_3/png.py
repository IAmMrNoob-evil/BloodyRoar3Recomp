"""Reads and writes PNG pictures. Plain Python."""
import struct
import zlib


def write(path, width, height, pixels):
    rows = b''.join(b'\0' + bytes(pixels[y * width * 4:(y + 1) * width * 4]) for y in range(height))

    def piece(name, data):
        return struct.pack('>I', len(data)) + name + data + struct.pack('>I', zlib.crc32(name + data))
    with open(path, 'wb') as f:
        f.write(b'\x89PNG\r\n\x1a\n' + piece(b'IHDR', struct.pack('>2I5B', width, height, 8, 6, 0, 0, 0))
                + piece(b'IDAT', zlib.compress(rows, 9)) + piece(b'IEND', b''))


def read(path):
    """width, height, pixels (red green blue alpha)"""
    with open(path, 'rb') as f:
        data = f.read()
    if data[:8] != b'\x89PNG\r\n\x1a\n':
        raise ValueError('%s is not a PNG picture' % path)
    at, idat, table, clear = 8, b'', b'', b''
    while at < len(data):
        n, name = struct.unpack_from('>I4s', data, at)
        body = data[at + 8:at + 8 + n]
        at += 12 + n
        if name == b'IHDR':
            width, height, depth, kind, _, _, laced = struct.unpack('>2I5B', body)
        elif name == b'PLTE':
            table = body
        elif name == b'tRNS':
            clear = body
        elif name == b'IDAT':
            idat += body
    if laced:
        raise ValueError('%s: save it without interlacing' % path)
    parts = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}[kind]
    line, step = (width * parts * depth + 7) // 8, max(1, parts * depth // 8)
    raw, last, out = zlib.decompress(idat), bytearray(line), bytearray()
    for y in range(height):
        how = raw[y * (line + 1)]
        row = bytearray(raw[y * (line + 1) + 1:(y + 1) * (line + 1)])
        if how == 1:
            for i in range(step, line):
                row[i] = (row[i] + row[i - step]) & 255
        elif how == 2:
            row = bytearray((a + b) & 255 for a, b in zip(row, last))
        elif how == 3:
            for i in range(line):
                row[i] = (row[i] + ((row[i - step] if i >= step else 0) + last[i]) // 2) & 255
        elif how == 4:
            for i in range(line):
                a, b, c = (row[i - step], last[i], last[i - step]) if i >= step else (0, last[i], 0)
                p = a + b - c
                x, y2, z = abs(p - a), abs(p - b), abs(p - c)
                row[i] = (row[i] + (a if x <= y2 and x <= z else b if y2 <= z else c)) & 255
        last = row
        if depth == 16:
            values = row[::2]
        elif depth == 8:
            values = row
        else:
            values = [row[i * depth // 8] >> (8 - depth - i * depth % 8) & ((1 << depth) - 1) for i in range(width * parts)]
            if kind != 3:
                values = [v * 255 // ((1 << depth) - 1) for v in values]
        if kind == 6:
            out += bytes(values)
        else:
            for x in range(width):
                if kind == 2:
                    out += bytes(values[3 * x:3 * x + 3]) + b'\xff'
                elif kind == 3:
                    v = values[x]
                    out += table[3 * v:3 * v + 3] + (clear[v:v + 1] or b'\xff')
                else:
                    out += bytes([values[x * parts]] * 3) + (bytes([values[x * parts + 1]]) if kind == 4 else b'\xff')
    return width, height, bytes(out)
