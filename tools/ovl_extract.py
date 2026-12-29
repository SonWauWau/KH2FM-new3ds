"""Unpack the five code overlays from OVL.IMG inside the ISO; checks them against the decompilation's hashes."""
import json, struct, hashlib, sys, os
R = os.path.expanduser('~/kh2-3ds'); iso = open(sys.argv[1], 'rb'); OVL = 3854336
A = R + '/external/kh2fm-decomp/analysis/final-mix/' if os.path.exists(R + '/external/kh2fm-decomp/analysis') else sys.argv[2]
want = {m['module']: m for m in json.load(open(A + 'overlay-layout.json'))}
idx = open(R + '/assets/OVL.IDX', 'rb').read(); ents = [struct.unpack_from('<IHHII', idx, 4 + i*16) for i in range(struct.unpack('<I', idx[:4])[0])]
info = {e['name']: e for e in json.load(open(A + 'archive-entries.json')) if e['archive'] == 'OVL'}
def unpack(s):
    i = len(s) - 1
    while s[i] == 0: i -= 1
    key = s[i]; n = s[i-1] | s[i-2] << 8 | s[i-3] << 16 | s[i-4] << 24; i -= 5
    out = bytearray(n); o = n - 1
    while o >= 0 and i >= 0:
        c = s[i]; i -= 1
        if c == key and i >= 0:
            k = s[i]; i -= 1
            if k > 0 and i >= 0:
                l = s[i]; i -= 1
                for _ in range(l + 3):
                    if o < 0: break
                    out[o] = out[o + k] if o + k < n else 0; o -= 1
            else: out[o] = c; o -= 1
        else: out[o] = c; o -= 1
    return bytes(out)
for name, m in want.items():
    e = info[name]; blocks = (e['block_description'] & 0x3fff) + 1
    iso.seek(OVL + e['img_offset']); raw = iso.read(blocks * 2048)
    d = unpack(raw); ok = hashlib.sha256(d).hexdigest() == m['payload_sha256']
    print(name, len(d), 'hash ok' if ok else 'HASH DIFFERS', d[:32].hex(' ', 4))
    if ok: open(f'{R}/assets/ovl/{name}', 'wb').write(d)
