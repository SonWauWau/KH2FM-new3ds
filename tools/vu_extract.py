"""The programs of the PS2's second vector unit, put together from the owner's game program -> build/vuprog/*.vu, for gate6/vugen.py. gate6/vuprog.json says only where the pieces lie: [place in the unit, instructions, place in the file]"""
import os, json, struct, hashlib
R = os.path.expanduser('~/kh2-3ds/'); E = open(R + 'assets/SLPM_666.75', 'rb').read(); O = R + 'build/vuprog/'; os.makedirs(O, exist_ok=True)
for n, p in json.load(open(R + 'gate6/vuprog.json')).items():
    b = b''.join(struct.pack('<I', a + i) + E[o + 8*i:o + 8*i + 8] for a, k, o in p['pieces'] for i in range(k)); b = struct.pack('<2I', p['start'], len(b)//12) + b
    assert hashlib.sha256(b).hexdigest() == p['sha256'], 'vector program ' + n; open(O + n + '.vu', 'wb').write(b)
print(len(os.listdir(O)), 'vector programs')
