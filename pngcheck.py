import struct, zlib, sys

def dec(path):
    d = open(path, 'rb').read()
    pos = 8
    idat = b''
    W = H = bd = ct = 0
    while pos < len(d):
        ln = struct.unpack('>I', d[pos:pos+4])[0]
        typ = d[pos+4:pos+8]
        data = d[pos+8:pos+8+ln]
        if typ == b'IHDR':
            W, H, bd, ct = struct.unpack('>IIBB', data[:10])
        elif typ == b'IDAT':
            idat += data
        pos += 12 + ln
    raw = bytearray(zlib.decompress(idat))
    ch = {0: 1, 2: 3, 4: 2, 6: 4}[ct]
    S = W * ch
    out = bytearray()
    prev = bytearray(S)
    rp = 0
    for y in range(H):
        ft = raw[rp]
        rp += 1
        line = raw[rp:rp+S]
        rp += S
        rec = bytearray(S)
        for i in range(S):
            a = rec[i-ch] if i >= ch else 0
            b = prev[i]
            c = prev[i-ch] if i >= ch else 0
            x = line[i]
            if ft == 0:
                v = x
            elif ft == 1:
                v = (x + a) & 255
            elif ft == 2:
                v = (x + b) & 255
            elif ft == 3:
                v = (x + (a + b) // 2) & 255
            else:
                p = a + b - c
                pa, pb, pc = abs(p-a), abs(p-b), abs(p-c)
                pr = a if (pa <= pb and pa <= pc) else (b if pb <= pc else c)
                v = (x + pr) & 255
            rec[i] = v
        out += rec
        prev = rec
    return W, H, ch, bytes(out)

for name in sys.argv[1:]:
    W, H, ch, px = dec(name)
    print('---', name, W, H, 'channels', ch)
    for y in [1, H // 2, H - 2]:
        vals = []
        for x in [1, W // 4, W // 2, 3 * W // 4, W - 2]:
            i = (y * W + x) * ch
            vals.append(tuple(px[i:i+ch]))
        print('   y=%d' % y, vals)
