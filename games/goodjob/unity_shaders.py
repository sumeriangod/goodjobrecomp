"""The game's GPU shaders, read out of its Unity data for the shader compile-ahead (runtime/nvn/shader_ahead.c).

Unity keeps every shader's compiled programs in its Shader objects (class 48), in serialized files: the player data
(Data/*.assets, level0) and the asset bundles (UnityFS, LZMA or LZ4 compressed). A Shader object ends with its programs
per graphics API: platforms, offsets, compressed and decompressed lengths, and one LZ4 blob; the Switch's (NVN, platform
19) holds the same NVN shader blobs the game hands to nvnProgramSetShaders (0x12345678, zeros, a Maxwell SPH at +0x30).
They are found by that shape, without Unity's type trees (the player data has none), deduplicated, and written to one
file with each one's length (runtime/nvn/shader_ahead.c scan_pack).

Unity 2018.4 (serialized format 17) as Good Job! has it; the standard library only (the player's setup has no lz4).
"""
import lzma
import os
import struct

CODE_MAGIC = 0x12345678
CODE_BOUND = 0x10000  # (the translator's bound: runtime/nvn/shader_ahead.c CODE_BOUND)
SHADER_CLASS = 48


def _cstr(b, o):
    e = b.index(b'\0', o)
    return b[o:e], e + 1


def lz4_block(src, size):
    """An LZ4 block, decompressed (the lz4 package's when there is one: the developer's venv)."""
    try:
        import lz4.block
        return lz4.block.decompress(src, uncompressed_size=size)
    except ImportError:
        pass
    dst = bytearray()
    i, n = 0, len(src)
    while i < n:
        tok = src[i]
        i += 1
        lit = tok >> 4
        if lit == 15:
            while True:
                b = src[i]
                i += 1
                lit += b
                if b != 255:
                    break
        dst += src[i:i + lit]
        i += lit
        if i >= n:
            break
        off = src[i] | src[i + 1] << 8
        i += 2
        ml = tok & 15
        if ml == 15:
            while True:
                b = src[i]
                i += 1
                ml += b
                if b != 255:
                    break
        ml += 4
        start = len(dst) - off
        if off >= ml:
            dst += dst[start:start + ml]
        else:
            for k in range(ml):
                dst.append(dst[start + k])
    if len(dst) != size:
        raise ValueError(f'lz4: {len(dst)} bytes, expected {size}')
    return bytes(dst)


def _decompress(data, kind, size):
    if kind == 0:
        return data
    if kind in (2, 3):  # LZ4, LZ4HC
        return lz4_block(data, size)
    if kind == 1:  # LZMA: 5 property bytes (lc/lp/pb, dictionary size), then the raw stream
        p = data[0]
        f = {'id': lzma.FILTER_LZMA1, 'dict_size': struct.unpack_from('<I', data, 1)[0],
             'lc': p % 9, 'lp': (p // 9) % 5, 'pb': p // 45}
        return lzma.LZMADecompressor(lzma.FORMAT_RAW, filters=[f]).decompress(data[5:], max_length=size)
    raise ValueError(f'compression {kind}')


def bundle_files(b):
    """A UnityFS bundle's files: [(name, bytes)]."""
    o = 8
    fmt = struct.unpack_from('>I', b, o)[0]
    o += 4
    _, o = _cstr(b, o)
    _, o = _cstr(b, o)
    o += 8  # (bundle size)
    csz, usz, flags = struct.unpack_from('>III', b, o)
    o += 12
    if fmt >= 7:
        o = (o + 15) & ~15
    if flags & 0x80:  # (the block list at the end)
        info = b[len(b) - csz:]
    else:
        info = b[o:o + csz]
        o += csz
    info = _decompress(info, flags & 0x3F, usz)
    nb = struct.unpack_from('>I', info, 16)[0]
    p = 20
    data = bytearray()
    for _ in range(nb):
        u, c, f = struct.unpack_from('>IIH', info, p)
        p += 10
        data += _decompress(b[o:o + c], f & 0x3F, u)
        o += c
    nn = struct.unpack_from('>I', info, p)[0]
    p += 4
    files = []
    for _ in range(nn):
        off, sz, _fl = struct.unpack_from('>qqI', info, p)
        p += 20
        name, p = _cstr(info, p)
        files.append((name.decode('utf-8', 'replace'), bytes(data[off:off + sz])))
    return files


def shader_objects(b):
    """A serialized file's Shader objects' bytes ([] for a file that isn't one)."""
    if len(b) < 0x30:
        return []
    _msize, fsize, ver, doff = struct.unpack_from('>IIII', b, 0)
    if not 9 <= ver <= 21 or fsize != len(b) or b[16] != 0:  # (little-endian only: the Switch's)
        return []
    o = 20
    _, o = _cstr(b, o)
    o += 4  # (target platform)
    typetree = b[o]
    o += 1
    nt = struct.unpack_from('<i', b, o)[0]
    o += 4
    classes = []
    for _ in range(nt):
        cid = struct.unpack_from('<i', b, o)[0]
        o += 4 + 1 + 2  # (class, stripped, script type index)
        if cid == 114:
            o += 16  # (script id)
        o += 16  # (type hash)
        if typetree:
            nnodes, sbuf = struct.unpack_from('<ii', b, o)
            o += 8 + nnodes * (32 if ver >= 19 else 24) + sbuf
        classes.append(cid)
    no = struct.unpack_from('<i', b, o)[0]
    o = (o + 4 + 3) & ~3
    out = []
    for _ in range(no):
        _pid, start, size, ti = struct.unpack_from('<qIIi', b, o)
        o += 20
        o = (o + 3) & ~3
        if 0 <= ti < len(classes) and classes[ti] == SHADER_CLASS:
            out.append(b[doff + start:doff + start + size])
    return out


def shader_programs(obj):
    """A Shader object's program data per platform: [(platform, decompressed bytes)], found by the arrays' shape."""
    n = len(obj)
    u32 = lambda o: struct.unpack_from('<I', obj, o)[0]
    for p in range(0, n - 20, 4):
        cnt = u32(p)
        if not 1 <= cnt <= 16:
            continue
        arrays, q = [], p
        for _ in range(4):  # platforms, offsets, compressed lengths, decompressed lengths
            if q + 4 + 4 * cnt > n or u32(q) != cnt:
                break
            arrays.append(struct.unpack_from(f'<{cnt}I', obj, q + 4))
            q += 4 + 4 * cnt
        if len(arrays) < 4 or q + 4 > n:
            continue
        plats, offs, clens, dlens = arrays
        blob_len = u32(q)
        if blob_len != sum(clens) or q + 4 + blob_len > n or offs[0] != 0:
            continue
        blob = obj[q + 4:q + 4 + blob_len]
        return [(plats[i], lz4_block(blob[offs[i]:offs[i] + clens[i]], dlens[i])) for i in range(cnt)]
    return []


CONTROL_MAGIC = 0x98761234  # (GLSLC's control section, which nvnProgramSetShaders takes next to the code)
CONTROL_BEFORE = 0x880      # (Unity keeps each shader's control section this far before its code)


def nvn_blobs(d):
    """The NVN shader blobs in d: (offset, its code). The code ends where its control section says (+0x700: the
    compiler constants' offset, what nvnProgramSetShaders bounds the translation with); the constants and the next
    shader's control section follow it. Without a control section: up to the next shader or CODE_BOUND."""
    found = []
    for p in range(0, len(d) - 0x88, 4):
        if struct.unpack_from('<I', d, p)[0] != CODE_MAGIC or any(d[p + 4:p + 0x30]):
            continue
        sph = struct.unpack_from('<I', d, p + 0x30)[0]
        kind, version, typ = sph & 0x1F, (sph >> 5) & 0x1F, (sph >> 10) & 0xF
        if version == 3 and (kind, typ) in ((1, 1), (2, 5)):  # (vertex, fragment: what the scan takes alone)
            found.append(p)
    out = []
    for i, p in enumerate(found):
        end = min(found[i + 1] if i + 1 < len(found) else len(d), p + CODE_BOUND)
        c = p - CONTROL_BEFORE
        if c >= 0 and struct.unpack_from('<I', d, c)[0] == CONTROL_MAGIC:
            n = struct.unpack_from('<I', d, c + 0x700)[0]
            if 0x80 < n <= end - p:
                end = p + n
        out.append((p, d[p:end]))
    return out


PACK_MAGIC = b'NVNSHPK1'  # (runtime/nvn/shader_ahead.c scan_pack reads it)


def extract(data_dir, out_path):
    """Every distinct NVN shader of the Unity data under data_dir, into out_path: "NVNSHPK1", u32 count, u32 0, then
    per shader a u32 length, 12 zero bytes and its code, padded to 16 bytes. Returns (shader objects, shaders)."""
    seen, objects = set(), 0
    tmp = out_path + '.tmp'
    with open(tmp, 'wb') as out:
        out.write(PACK_MAGIC + b'\0' * 8)
        for dp, dns, fs in os.walk(data_dir):
            dns.sort()
            for f in sorted(fs):
                path = os.path.join(dp, f)
                with open(path, 'rb') as fh:
                    head = fh.read(8)
                    if head != b'UnityFS\0' and (len(head) < 8 or struct.unpack_from('>I', head, 4)[0] != os.path.getsize(path)):
                        continue  # (neither a bundle nor a serialized file: audio, text, ...)
                    fh.seek(0)
                    b = fh.read()
                files = bundle_files(b) if head == b'UnityFS\0' else [(f, b)]
                for _name, sf in files:
                    for obj in shader_objects(sf):
                        objects += 1
                        for _plat, d in shader_programs(obj):
                            for _off, blob in nvn_blobs(d):
                                if blob in seen:
                                    continue
                                seen.add(blob)
                                out.write(struct.pack('<I', len(blob)) + b'\0' * 12 + blob + b'\0' * (-len(blob) % 16))
        out.seek(8)
        out.write(struct.pack('<I', len(seen)))
    os.replace(tmp, out_path)
    return objects, len(seen)


if __name__ == '__main__':
    import sys
    import time
    t = time.time()
    print(extract(sys.argv[1], sys.argv[2]), f'{time.time() - t:.1f} s')
