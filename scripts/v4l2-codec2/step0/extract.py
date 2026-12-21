#!/usr/bin/env python3
"""Extract elementary stream access units from WebM (VP9) and MP4 (HEVC).

Output format consumed by v4l2dec.c:
    magic "PIPAFRM1" (8 bytes)
    repeated: <u32 size LE> <u32 is_key LE> <payload>
One record per access unit (WebM SimpleBlock / MP4 sample).
"""
import struct
import sys


def read_vint(buf, pos, keep_marker):
    first = buf[pos]
    mask = 0x80
    length = 1
    while length <= 8 and not (first & mask):
        mask >>= 1
        length += 1
    if length > 8:
        raise ValueError("bad vint at %d" % pos)
    value = first
    if not keep_marker:
        value = first & (mask - 1)
    for i in range(1, length):
        value = (value << 8) | buf[pos + i]
    return value, pos + length


class Elem:
    __slots__ = ("id", "start", "data_start", "end")

    def __init__(self, eid, start, data_start, end):
        self.id = eid
        self.start = start
        self.data_start = data_start
        self.end = end


def parse_ebml(buf, start, end):
    pos = start
    while pos < end:
        eid, pos = read_vint(buf, pos, True)
        size, pos = read_vint(buf, pos, False)
        if size == 0xFFFFFFFFFFFFFF:  # unknown size
            size = end - pos
        yield Elem(eid, pos - 1, pos, pos + size)
        pos += size


def webm_vp9(path):
    buf = open(path, "rb").read()
    width = height = track = None
    frames = []
    seg_start = seg_end = None
    for e in parse_ebml(buf, 0, len(buf)):
        if e.id == 0x18538067:  # Segment
            seg_start, seg_end = e.data_start, e.end
            break
    for e in parse_ebml(buf, seg_start, seg_end):
        if e.id == 0x1654AE6B:  # Tracks
            for t in parse_ebml(buf, e.data_start, e.end):
                if t.id != 0xAE:
                    continue
                for c in parse_ebml(buf, t.data_start, t.end):
                    if c.id == 0xD7:
                        track = int.from_bytes(buf[c.data_start:c.end], "big")
                    elif c.id == 0xE0:
                        for v in parse_ebml(buf, c.data_start, c.end):
                            if v.id == 0xB0:
                                width = int.from_bytes(buf[v.data_start:v.end], "big")
                            elif v.id == 0xBA:
                                height = int.from_bytes(buf[v.data_start:v.end], "big")
        elif e.id == 0x1F43B675:  # Cluster
            for b in parse_ebml(buf, e.data_start, e.end):
                if b.id == 0xA3:  # SimpleBlock
                    p = b.data_start
                    tno, p = read_vint(buf, p, False)
                    if tno != track:
                        continue
                    flags = buf[p + 2]
                    lacing = (flags >> 1) & 3
                    if lacing != 0:
                        raise SystemExit("laced SimpleBlock unsupported")
                    key = 1 if (flags & 0x80) else 0
                    frames.append((bytes(buf[p + 3:b.end]), key))
                elif b.id == 0xA0:  # BlockGroup
                    block = None
                    key = 0
                    for g in parse_ebml(buf, b.data_start, b.end):
                        if g.id == 0xA1:
                            block = g
                        elif g.id == 0xFB:
                            key = 0
                    if block is None:
                        continue
                    p = block.data_start
                    tno, p = read_vint(buf, p, False)
                    if tno != track:
                        continue
                    flags = buf[p + 2]
                    if ((flags >> 1) & 3) != 0:
                        raise SystemExit("laced Block unsupported")
                    frames.append((bytes(buf[p + 3:block.end]), key))
    return width, height, frames


def mp4_boxes(buf, start, end):
    pos = start
    while pos + 8 <= end:
        size = int.from_bytes(buf[pos:pos + 4], "big")
        typ = buf[pos + 4:pos + 8]
        hdr = 8
        if size == 1:
            size = int.from_bytes(buf[pos + 8:pos + 16], "big")
            hdr = 16
        elif size == 0:
            size = end - pos
        yield typ, pos + hdr, pos + size
        pos += size


def find_box(buf, start, end, path):
    cur = [(start, end)]
    for want in path:
        nxt = []
        for s, e in cur:
            for typ, ds, de in mp4_boxes(buf, s, e):
                if typ == want:
                    nxt.append((ds, de))
        if not nxt:
            return None
        cur = nxt
    return cur[0]


def mp4_hevc(path):
    buf = open(path, "rb").read()
    moov = find_box(buf, 0, len(buf), [b"moov"])
    if not moov:
        raise SystemExit("no moov")
    width = height = None
    sample_sizes = []
    chunk_offsets = []
    stsc = []
    sync = None
    hvcc = None
    hvcc_type = None
    for typ, ds, de in mp4_boxes(buf, *moov):
        if typ != b"trak":
            continue
        hdlr = find_box(buf, ds, de, [b"mdia", b"hdlr"])
        if not hdlr or buf[hdlr[0] + 8:hdlr[0] + 12] != b"vide":
            continue
        tkhd = find_box(buf, ds, de, [b"tkhd"])
        if tkhd:
            p = tkhd[0] + 4 + (32 if buf[tkhd[0]] == 1 else 20)
            width = int.from_bytes(buf[p + 52:p + 56], "big") >> 16
            height = int.from_bytes(buf[p + 56:p + 60], "big") >> 16
        stbl = find_box(buf, ds, de, [b"mdia", b"minf", b"stbl"])
        if not stbl:
            continue
        for typ2, s2, e2 in mp4_boxes(buf, *stbl):
            if typ2 == b"stsd":
                entries = int.from_bytes(buf[s2 + 4:s2 + 8], "big")
                p = s2 + 8
                for _ in range(entries):
                    esize = int.from_bytes(buf[p:p + 4], "big")
                    # VisualSampleEntry: 8-byte box header + 78-byte body,
                    # then the child boxes (hvcC, pasp, ...).
                    for typ3, s3, e3 in mp4_boxes(buf, p + 86, p + esize):
                        if typ3 in (b"hvcC", b"avcC"):
                            hvcc = bytes(buf[s3:e3])
                            hvcc_type = typ3
                    p += esize
            elif typ2 == b"stsz":
                count = int.from_bytes(buf[s2 + 8:s2 + 12], "big")
                fixed = int.from_bytes(buf[s2 + 4:s2 + 8], "big")
                if fixed:
                    sample_sizes = [fixed] * count
                else:
                    sample_sizes = list(struct.unpack(">%dI" % count, buf[s2 + 12:s2 + 12 + 4 * count]))
            elif typ2 == b"stco":
                n = int.from_bytes(buf[s2 + 4:s2 + 8], "big")
                chunk_offsets = list(struct.unpack(">%dI" % n, buf[s2 + 8:s2 + 8 + 4 * n]))
            elif typ2 == b"co64":
                n = int.from_bytes(buf[s2 + 4:s2 + 8], "big")
                chunk_offsets = list(struct.unpack(">%dQ" % n, buf[s2 + 8:s2 + 8 + 8 * n]))
            elif typ2 == b"stsc":
                n = int.from_bytes(buf[s2 + 4:s2 + 8], "big")
                for i in range(n):
                    stsc.append(struct.unpack(">III", buf[s2 + 8 + 12 * i:s2 + 20 + 12 * i]))
            elif typ2 == b"stss":
                n = int.from_bytes(buf[s2 + 4:s2 + 8], "big")
                sync = set(struct.unpack(">%dI" % n, buf[s2 + 8:s2 + 8 + 4 * n]))
        break
    if not hvcc or not sample_sizes:
        raise SystemExit("missing hvcC/avcC or sizes")
    if sync is None:
        sync = {1}

    # parameter sets from hvcC / avcC
    params = []
    if hvcc_type == b"hvcC":
        length_size = (hvcc[21] & 3) + 1
        num_arrays = hvcc[22]
        p = 23
        for _ in range(num_arrays):
            nal_type = hvcc[p] & 0x3F
            n = int.from_bytes(hvcc[p + 1:p + 3], "big")
            p += 3
            for _ in range(n):
                ln = int.from_bytes(hvcc[p:p + 2], "big")
                p += 2
                params.append((nal_type, hvcc[p:p + ln]))
                p += ln
    else:
        length_size = (hvcc[4] & 3) + 1
        n_sps = hvcc[5] & 0x1F
        p = 6
        for _ in range(n_sps):
            ln = int.from_bytes(hvcc[p:p + 2], "big")
            p += 2
            params.append((7, hvcc[p:p + ln]))
            p += ln
        n_pps = hvcc[p]
        p += 1
        for _ in range(n_pps):
            ln = int.from_bytes(hvcc[p:p + 2], "big")
            p += 2
            params.append((8, hvcc[p:p + ln]))
            p += ln

    # sample offset -> file offset via chunk map
    samples = []
    idx = 0
    for chunk_index, chunk_off in enumerate(chunk_offsets, 1):
        samples_in_chunk = None
        for (first, per, desc) in stsc:
            if first <= chunk_index:
                samples_in_chunk = per
        if samples_in_chunk is None:
            continue
        off = chunk_off
        for _ in range(samples_in_chunk):
            if idx >= len(sample_sizes):
                break
            samples.append((off, sample_sizes[idx], idx + 1))
            off += sample_sizes[idx]
            idx += 1

    frames = []
    for off, size, num in samples:
        data = buf[off:off + size]
        out = bytearray()
        if num in sync:
            for nal_type, nal in params:
                out += b"\x00\x00\x00\x01" + nal
        q = 0
        while q + length_size <= len(data):
            ln = int.from_bytes(data[q:q + length_size], "big")
            q += length_size
            if ln <= 0 or q + ln > len(data):
                break
            out += b"\x00\x00\x00\x01" + data[q:q + ln]
            q += ln
        frames.append((bytes(out), 1 if num in sync else 0))
    return width, height, frames


def write_out(path, frames):
    with open(path, "wb") as f:
        f.write(b"PIPAFRM1")
        for payload, key in frames:
            f.write(struct.pack("<II", len(payload), key))
            f.write(payload)


def main():
    kind = sys.argv[1]
    src = sys.argv[2]
    dst = sys.argv[3]
    if kind == "vp9":
        w, h, frames = webm_vp9(src)
    elif kind in ("hevc", "h264"):
        w, h, frames = mp4_hevc(src)
    else:
        raise SystemExit("kind must be vp9, hevc or h264")
    print("%s: %dx%d, %d access units, %d keyframes" % (
        src, w or 0, h or 0, len(frames), sum(k for _, k in frames)))
    write_out(dst, frames)


if __name__ == "__main__":
    main()
