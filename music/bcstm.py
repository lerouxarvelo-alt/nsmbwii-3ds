"""Repack Wii DSP streams for the channel and loop contracts in Gold."""

from struct import pack, pack_into, unpack_from


def require(valid, message):
    if not valid:
        raise ValueError(message)


def round32(size):
    return (size + 31) & ~31


def byte_count(samples):
    packets, tail = divmod(samples, 14)
    return packets * 8 + (1 + (tail + 1) // 2 if tail else 0)


def chunk(tag, payload):
    size = round32(8 + len(payload))
    return pack('<4sI', tag, size) + payload + bytes(size - 8 - len(payload))


def clamp(sample):
    return min(32767, max(-32768, sample))


def decode(data, count, coefficients, hist):
    """Decode only the samples needed to build the DSP look-ahead at loop end."""
    out = []
    a, b = hist
    for start in range(0, count, 14):
        packet = (start // 14) * 8
        header = data[packet]
        pred, exponent = divmod(header, 16)
        require(pred < 8, 'DSP predictor out of range')
        c, d = coefficients[2 * pred:2 * pred + 2]
        for j in range(min(14, count - start)):
            bits = data[packet + 1 + j // 2]
            nibble = bits & 15 if j & 1 else bits >> 4
            residual = ((nibble ^ 8) - 8) << exponent
            a, b = clamp(residual + ((a * c + b * d + 1024) >> 11)), a
            out.append(a)
    return out, (a, b)


def encode_packet(samples, coefficients, hist, fixed=None):
    """Find a low-error predictor and scale, or complete a partial frame in place."""
    best = None
    for header in (range(128) if fixed is None else (fixed,)):
        pred, exponent = divmod(header, 16)
        if exponent > 12 and fixed is None:
            continue
        c, d = coefficients[2 * pred:2 * pred + 2]
        a, b = hist
        error = 0
        nibbles = []
        for sample in samples:
            prediction = (a * c + b * d + 1024) >> 11
            value = (sample - prediction + (1 << exponent) // 2) >> exponent
            residual = min(7, max(-8, value))
            a, b = clamp(prediction + (residual << exponent)), a
            error += (a - sample) ** 2
            if best is not None and error >= best[0]:
                break
            nibbles.append(residual & 15)
        else:
            best = (error, header, nibbles, (a, b))
    return best[1:]


def loop_tail(data, count, coefficients, hist, extra):
    """Encode just the 128-sample CTR guard. Preserve all playable source nibbles."""
    _, hist = decode(data, count, coefficients, hist)
    result = bytearray(round32(byte_count(count + len(extra))))
    size = byte_count(count)
    result[:size] = data[:size]
    while extra:
        index, offset = divmod(count, 14)
        position = index * 8
        samples = extra[:14 - offset]
        fixed = result[position] if offset else None
        header, nibbles, hist = encode_packet(samples, coefficients, hist, fixed)
        result[position] = header
        for j, value in enumerate(nibbles, offset):
            k = position + 1 + j // 2
            if j & 1:
                result[k] = (result[k] & 240) | value
            else:
                result[k] = value << 4
        count += len(samples)
        extra = extra[len(samples):]
    return result


class WiiStream:
    """Parse the big-endian BRSTM variant used by the Wii course and map songs."""

    def __init__(self, data):
        def u32(pos):
            return unpack_from('>I', data, pos)[0]

        require(data[:6] == b'RSTM\xfe\xff' and u32(8) == len(data),
                'invalid BRSTM header or file length')
        h, hs, seek, ss, audio, ds = unpack_from('>6I', data, 16)
        require(h == 64 and h + hs == seek and seek + ss == audio and audio + ds == len(data),
                'invalid BRSTM section bounds')
        for offset, length, name in ((h, hs, b'HEAD'), (seek, ss, b'ADPC'), (audio, ds, b'DATA')):
            require(data[offset:offset + 4] == name and u32(offset + 4) == length,
                    'invalid BRSTM section')
        base = h + 8
        stream = base + u32(base + 4)
        tracks = base + u32(base + 12)
        channels = base + u32(base + 20)
        codec, self.loop, self.channels, _, self.rate = unpack_from('>4BH', data, stream)
        require((codec, self.rate) == (2, 32000) and self.loop in (0, 1),
                'expected a 32 kHz DSP stream')
        require(self.channels in (1, 2, 4) and data[channels] == self.channels,
                'unexpected channel layout')
        (self.start, self.total, self.audio, self.blocks, self.block_size, self.block_samples,
         self.last_size, self.last_samples, self.last_padded, step, size) = unpack_from(
             '>11I', data, stream + 8)
        require((self.block_size, self.block_samples, step, size) == (8192, 14336, 14336, 4),
                'unexpected DSP block geometry')
        require(self.blocks >= 1 and 0 < self.last_samples <= self.block_samples
                and self.start % self.block_samples == 0 and self.start < self.total
                and self.total == (self.blocks - 1) * self.block_samples + self.last_samples
                and byte_count(self.last_samples) == self.last_size
                and self.last_padded == round32(self.last_size)
                and self.audio == audio + 32 and self.audio + self.channels * (
                    (self.blocks - 1) * self.block_size + self.last_padded) == len(data)
                and 8 + self.blocks * self.channels * 4 <= ss,
                'unexpected loop, block or seek bounds')
        self.seek = seek + 8
        self.data = data
        self.volumes = []
        require(data[tracks] == (self.channels + 1) // 2 and data[tracks + 1] == 1,
                'unexpected BRSTM track table')
        for i in range(data[tracks]):
            q = base + u32(tracks + 8 + 8 * i)
            ids = bytes(range(2 * i, min(2 * i + 2, self.channels)))
            require(data[q + 8] == len(ids) and data[q + 9:q + 9 + len(ids)] == ids,
                    'unexpected BRSTM track assignment')
            self.volumes.append(data[q])
        self.params = []
        for i in range(self.channels):
            q = base + u32(channels + 8 + i * 8)
            p = base + u32(q + 4)
            require(p + 48 <= seek, 'channel parameters outside HEAD')
            words = unpack_from('>24h', data, p)
            require(words[16] == 0, 'nonzero DSP coefficient gain')
            self.params.append(words[:16] + words[17:])

    def history(self, block, channel):
        return unpack_from('>hh', self.data, self.seek + (block * self.channels + channel) * 4)

    def block(self, block, channel):
        size = self.block_size if block + 1 < self.blocks else self.last_padded
        offset = self.audio + block * self.channels * self.block_size + channel * size
        return self.data[offset:offset + size]

    def guarded_tail(self, channel):
        params = self.params[channel]
        start = self.start // self.block_samples
        extra, _ = decode(self.block(start, channel), 128, params, params[20:22])
        block = self.blocks - 1
        return loop_tail(self.block(block, channel), self.last_samples, params,
                         self.history(block, channel), extra)

    def mapping(self, channels):
        require(channels in (2, 4, 5), 'invalid Gold stream slot')
        if self.channels == 1:
            require(channels == 2, 'only stereo slots accept mono sources')
            return [0, 0]
        return [i if i < self.channels else None for i in range(channels)]

    def info(self, mapping, last_size):
        channels = len(mapping)
        tracks = (channels + 1) // 2
        track_table = 0x50
        channel_table = track_table + 4 + 8 * tracks
        first_track = channel_table + 4 + 8 * channels
        first_channel = first_track + 20 * tracks
        body = bytearray(pack('<6I', 0x4100, 0x18, 0x101, track_table, 0x101, channel_table))
        body += pack('<4B13I', 2, self.loop, channels, 0, self.rate, self.start, self.total,
                     self.blocks, self.block_size, self.block_samples, last_size,
                     self.last_samples, round32(last_size), 4, self.block_samples, 0x1f00, 24)
        body += pack('<I', tracks)
        for i in range(tracks):
            body += pack('<2I', 0x4101, first_track + 20 * i - track_table)
        body += pack('<I', channels)
        for i in range(channels):
            body += pack('<2I', 0x4102, first_channel + 8 * i - channel_table)
        for i in range(tracks):
            ids = bytes(range(2 * i, min(2 * i + 2, channels)))
            volume = self.volumes[i] if i < len(self.volumes) else 0
            flags = int(not (channels == 5 and i == 1))
            body += pack('<4B3I4s', volume, 64, 0, flags, 0x100, 12, len(ids), ids)
        for i in range(channels):
            body += pack('<2I', 0x300, channels * 8 + i * (46 - 8))
        for src in mapping:
            body += bytes(46) if src is None else pack('<23h', *self.params[src])
        return chunk(b'INFO', body)

    def pack(self, channels):
        mapping = self.mapping(channels)
        last_size = byte_count(self.last_samples + 128 * self.loop)
        require(round32(last_size) <= self.block_size, 'loop guard exceeds final block')
        info = self.info(mapping, last_size)
        seek = bytearray()
        audio = bytearray(24)
        tails = {}
        for block in range(self.blocks):
            last = block + 1 == self.blocks
            size = round32(last_size) if last else self.block_size
            for src in mapping:
                if src is None:
                    seek += bytes(4)
                    audio += bytes(size)
                else:
                    seek += pack('<hh', *self.history(block, src))
                    if self.loop and last:
                        if src not in tails:
                            tails[src] = self.guarded_tail(src)
                        audio += tails[src]
                    else:
                        audio += self.block(block, src)
        result = bytearray(64)
        for i, section in enumerate((info, chunk(b'SEEK', seek), chunk(b'DATA', audio))):
            pack_into('<3I', result, 20 + 12 * i, 0x4000 + i, len(result), len(section))
            result += section
        pack_into('<4sHHIIHH', result, 0, b'CSTM', 0xfeff, 64, 0x02010000, len(result), 3, 0)
        return result
