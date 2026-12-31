"""The sounds of Bloody Roar 3: from the game's sets into .wav files and back.

    python sounds.py out 00.cfg FOLDER              every sound as FOLDER/00.wav, 01.wav, ...
    python sounds.py in  00.cfg FOLDER NEW.cfg      the .wav files that are in FOLDER replace the sounds with the same number

The second file of a set (.wfp) has to lie beside the .cfg. tools/br3/unpack.py gets both out of the game: se/chr/yug00.cfg has Yugo's voice.
A .wav may have any speed; stereo becomes mono. Files that are not in the folder leave their sound as it is.
"""
import array, os, struct, sys, wave

FILTERS = ((0, 0), (60, 0), (115, -52), (98, -55), (122, -60))
MOST = 405504  # the biggest set of a fighter on the disc


def number(data, at):
    return struct.unpack_from('<I', data, at)[0]


class Set:
    def __init__(self, cfg):
        with open(cfg, 'rb') as file:
            self.cfg = bytearray(file.read())
        with open(os.path.splitext(cfg)[0] + '.wfp', 'rb') as file:
            self.wfp = file.read()
        self.head, table = self.cfg.find(b'IECSdaeH'), self.cfg.find(b'IECSigaV')
        if self.head < 0 or table < 0:
            sys.exit(cfg + ' is not a sound set')
        self.places = [table + number(self.cfg, table + 16 + 4 * i) for i in range(number(self.cfg, table + 12) + 1)]
        starts = [number(self.cfg, at) for at in self.places] + [number(self.cfg, self.head + 16)]
        self.sounds = [self.wfp[a:b] for a, b in zip(starts, starts[1:])]

    def rate(self, i):
        return struct.unpack_from('<H', self.cfg, self.places[i] + 4)[0]

    def loops(self, i):
        return self.cfg[self.places[i] + 6] != 0

    def save(self, cfg):
        data = b''
        for at, sound in zip(self.places, self.sounds):
            struct.pack_into('<I', self.cfg, at, len(data))
            data += sound
        struct.pack_into('<I', self.cfg, self.head + 16, len(data))
        data += bytes(-len(data) % 2048)
        if len(data) > MOST:
            sys.exit('Too much: the sounds need %d kB, at most %d kB fit. Make some shorter or slower (16000 Hz is what the game uses most).' % (len(data) // 1024, MOST // 1024))
        with open(cfg, 'wb') as file:
            file.write(self.cfg)
        with open(os.path.splitext(cfg)[0] + '.wfp', 'wb') as file:
            file.write(data)


def decode(data):
    out, a, b = array.array('h'), 0, 0
    for at in range(0, len(data) - 15, 16):
        if data[at + 1] == 7:
            break
        shift, (f, g) = data[at] & 15, FILTERS[min(data[at] >> 4, 4)]
        for byte in data[at + 2:at + 16]:
            for nibble in (byte & 15, byte >> 4):
                value = ((nibble ^ 8) - 8 << 12 >> shift) + (a * f + b * g + 32 >> 6)
                a, b = max(-32768, min(32767, value)), a
                out.append(a)
    return out


def encode(samples, loop):
    samples = list(samples) + [0] * (-len(samples) % 28)
    out, a, b = bytearray(16), 0, 0  # the first block is silent, as in the game's
    for at in range(0, len(samples), 28):
        best = None
        for kind, (f, g) in enumerate(FILTERS):
            x, y, most = a, b, 0
            for s in samples[at:at + 28]:
                most = max(most, abs(s - (x * f + y * g >> 6)))
                x, y = s, x
            shift = 12
            while shift and most > (7 << 12 >> shift):
                shift -= 1
            x, y, wrong, nibbles = a, b, 0, []
            step = 1 << 12 - shift
            for s in samples[at:at + 28]:
                guess = x * f + y * g + 32 >> 6
                n = max(-8, min(7, (s - guess + step // 2) // step))
                value = max(-32768, min(32767, n * step + guess))
                wrong += (s - value) ** 2
                x, y = value, x
                nibbles.append(n & 15)
            if best is None or wrong < best[0]:
                best = wrong, kind << 4 | shift, nibbles, x, y
        _, head, nibbles, a, b = best
        last = at + 28 >= len(samples)
        flag = (3 if last else 6 if at == 0 else 2) if loop else (1 if last else 0)
        out += bytes([head, flag]) + bytes(nibbles[i] | nibbles[i + 1] << 4 for i in range(0, 28, 2))
    return bytes(out) + (b'' if loop else b'\0\7' + b'w' * 14)


def read_wav(name):
    try:
        with wave.open(name, 'rb') as file:
            channels, width, rate, count = file.getparams()[:4]
            data = file.readframes(count)
    except wave.Error as problem:
        sys.exit('%s: %s. Save it as a normal PCM .wav.' % (name, problem))
    if width == 2:
        all_ = array.array('h', data)
    elif width == 1:
        all_ = [x - 128 << 8 for x in data]
    else:
        all_ = [int.from_bytes(data[i + width - 2:i + width], 'little', signed=True) for i in range(0, len(data), width)]
    samples = [sum(all_[i:i + channels]) // channels for i in range(0, len(all_) - channels + 1, channels)]
    if rate > 48000 or rate < 4000:
        new = 44100 if rate > 48000 else 8000
        samples = [samples[i * rate // new] for i in range(len(samples) * new // rate)]
        rate = new
    return samples, rate


def main():
    if len(sys.argv) == 4 and sys.argv[1] == 'out':
        one = Set(sys.argv[2])
        os.makedirs(sys.argv[3], exist_ok=True)
        for i, sound in enumerate(one.sounds):
            samples = decode(sound)
            with wave.open(os.path.join(sys.argv[3], '%02d.wav' % i), 'wb') as file:
                file.setnchannels(1)
                file.setsampwidth(2)
                file.setframerate(one.rate(i))
                file.writeframes(samples.tobytes())
            print('%02d.wav  %5d Hz  %.2f seconds%s' % (i, one.rate(i), len(samples) / one.rate(i), '  (again and again)' if one.loops(i) else ''))
    elif len(sys.argv) == 5 and sys.argv[1] == 'in':
        one, count = Set(sys.argv[2]), 0
        for i in range(len(one.sounds)):
            name = os.path.join(sys.argv[3], '%02d.wav' % i)
            if os.path.exists(name):
                samples, rate = read_wav(name)
                one.sounds[i] = encode(samples, one.loops(i))
                struct.pack_into('<H', one.cfg, one.places[i] + 4, rate)
                count += 1
        one.save(sys.argv[4])
        print('%d of %d sounds replaced' % (count, len(one.sounds)))
    else:
        sys.exit(__doc__)


main()
