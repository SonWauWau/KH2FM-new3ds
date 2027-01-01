"""Makes the programs for Linux and Mac out of this project, on Linux or on a Mac. Needs Go (https://go.dev), and on Linux rcodesign (https://github.com/indygreg/apple-platform-rs) for the Mac's: without a signature an Apple chip starts nothing. It is a signature without a name, like the .exe has none.
usage: python3 desktop/build.py [FOLDER]      -> KH2FM-Builder-linux-x86_64.tar.gz, KH2FM-Updater-linux-x86_64.tar.gz, KH2FM-Builder-mac.zip, KH2FM-Updater-mac.zip"""
import os, re, io, sys, gzip, shutil, struct, hashlib, tarfile, zipfile, tempfile, plistlib, subprocess
D = os.path.dirname(os.path.abspath(__file__)); R = os.path.dirname(D); OUT = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else R); TIME = (2026, 1, 1, 0, 0, 0)
# the same as in builder/build_exe.py: one version number, one list
VERSION = re.search(r'"KH2FM Builder ([\w.\-]+)[^"]*"; ClientSize', open(R + '/builder/Builder.cs', encoding='utf-8').read())[1]
TOPS = re.findall(r"'([^']+)'", re.search(r'for top in \((.*?)\):', open(R + '/builder/build_exe.py', encoding='utf-8').read())[1])
assert 'make_cia.py' in TOPS and 'gate7' in TOPS, 'builder/build_exe.py looks different now'
def project():
    """the mark, the length, and a zip of the project: see findPayload in build.go"""
    m = io.BytesIO()
    with zipfile.ZipFile(m, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for top in TOPS:
            for f in [top] if os.path.isfile(f'{R}/{top}') else sorted(os.path.relpath(os.path.join(r, n), R) for r, _, F in os.walk(f'{R}/{top}') for n in F if '__pycache__' not in r):
                i = zipfile.ZipInfo(f, TIME); i.compress_type = zipfile.ZIP_DEFLATED; i.create_system = 3; i.external_attr = 0o100755 << 16; z.writestr(i, open(f'{R}/{f}', 'rb').read())
    b = m.getvalue(); return b'KH2FM-PAYLOAD-1\n' + struct.pack('<Q', len(b)) + b
def go(src, role, system, arch, out):
    subprocess.run(['go', 'build', '-trimpath', '-ldflags', f'-s -w -X main.role={role} -X main.version={VERSION}', '-o', out, '.'], cwd=src, check=True, env={**os.environ, 'GOOS': system, 'GOARCH': arch, 'CGO_ENABLED': '0', 'GOFLAGS': '-buildvcs=false'})
def fat(a, b):
    """both kinds of Mac in one file"""
    o = b''; h = struct.pack('>II', 0xCAFEBABE, 2); at = 1 << 14
    for d in (a, b): cpu, sub = struct.unpack_from('<II', d, 4); h += struct.pack('>5I', cpu, sub, at, len(d), 14); o += d + bytes(-len(d) % (1 << 14)); at = (1 << 14) + len(o)
    return h.ljust(1 << 14, b'\0') + o[:-(-len(b) % (1 << 14)) or None]      # nothing behind the last one: Apple's codesign refuses that
def icns(ico):
    """the picture of 256 points out of the .ico, as the Mac wants it"""
    b = open(ico, 'rb').read(); n = struct.unpack_from('<H', b, 4)[0]; l, o = struct.unpack_from('<II', b, 6 + 16*(n - 1) + 8); p = b[o:o + l]; assert p[1:4] == b'PNG'; e = b'ic08' + struct.pack('>I', len(p) + 8) + p; return b'icns' + struct.pack('>I', len(e) + 8) + e
def sign(app):
    c = ['codesign', '--force', '--sign', '-', app] if sys.platform == 'darwin' else ['rcodesign', 'sign', app]; r = subprocess.run(c, capture_output=True, text=True)
    if r.returncode: sys.exit('signing failed: ' + r.stderr)
T = tempfile.mkdtemp()
try:
    os.makedirs(OUT, exist_ok=True); subprocess.run([sys.executable, R + '/builder/icon.py', T + '/icon.ico'], check=True)
    for role, name in (('builder', 'KH2FM-Builder'), ('updater', 'KH2FM-Updater')):
        s = f'{T}/{role}'; shutil.copytree(D, s); open(s + '/payload.bin', 'wb').write(project() if role == 'builder' else b'')
        go(s, role, 'linux', 'amd64', T + '/linux'); i = tarfile.TarInfo(name); b = open(T + '/linux', 'rb').read(); i.size = len(b); i.mode = 0o755; i.mtime = 1767225600
        with open(f'{OUT}/{name}-linux-x86_64.tar.gz', 'wb') as f, gzip.GzipFile('', 'wb', 9, f, 0) as g, tarfile.open(fileobj=g, mode='w') as t: t.addfile(i, io.BytesIO(b))
        for a in ('amd64', 'arm64'): go(s, role, 'darwin', a, f'{T}/{a}')
        app = f'{T}/{name.replace("-", " ")}.app'; os.makedirs(app + '/Contents/MacOS'); os.makedirs(app + '/Contents/Resources'); x = f'{app}/Contents/MacOS/{name}'
        
        if sys.platform == 'darwin': subprocess.run(['lipo', '-create', T + '/amd64', T + '/arm64', '-output', x], check=True)
        else: open(x, 'wb').write(fat(open(T + '/amd64', 'rb').read(), open(T + '/arm64', 'rb').read()))
        os.chmod(x, 0o755); open(app + '/Contents/Resources/icon.icns', 'wb').write(icns(T + '/icon.ico'))
        why = 'To read the files you choose and to write the result.'; plistlib.dump({'CFBundleName': name.replace('-', ' '), 'CFBundleDisplayName': name.replace('-', ' '), 'CFBundleIdentifier': 'io.github.sonwauwau.kh2fm.' + role, 'CFBundleExecutable': name, 'CFBundleIconFile': 'icon', 'CFBundlePackageType': 'APPL', 'CFBundleShortVersionString': VERSION, 'CFBundleVersion': re.sub(r'[^\d.].*', '', VERSION), 'LSMinimumSystemVersion': '13.0',
            'LSUIElement': True,      # the window is in the browser: no icon in the Dock that would wait for a window
            **{f'NS{k}UsageDescription': why for k in ('DesktopFolder', 'DocumentsFolder', 'DownloadsFolder', 'RemovableVolumes', 'NetworkVolumes')}}, open(app + '/Contents/Info.plist', 'wb')); sign(app)
        with zipfile.ZipFile(f'{OUT}/{name}-mac.zip', 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
            for f in sorted(os.path.join(r, n) for r, _, F in os.walk(app) for n in F): i = zipfile.ZipInfo(os.path.relpath(f, T), TIME); i.compress_type = zipfile.ZIP_DEFLATED; i.create_system = 3; i.external_attr = (0o100755 if f == x else 0o100644) << 16; z.writestr(i, open(f, 'rb').read())
finally: shutil.rmtree(T, ignore_errors=True)
for n in ('KH2FM-Builder-linux-x86_64.tar.gz', 'KH2FM-Updater-linux-x86_64.tar.gz', 'KH2FM-Builder-mac.zip', 'KH2FM-Updater-mac.zip'): b = open(f'{OUT}/{n}', 'rb').read(); print(n, len(b), 'bytes, sha256', hashlib.sha256(b).hexdigest())
