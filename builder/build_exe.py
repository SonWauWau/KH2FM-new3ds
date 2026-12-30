"""Makes KH2FM-Builder-windows-x86_64.exe out of this project: everything the build needs is packed into the program. Uses the C# compiler that is part of Windows. Works on Windows and in WSL; GitHub does the same for every version (.github/workflows/release.yml).
usage: python build_exe.py [OUT.exe]"""
import os, sys, shutil, hashlib, zipfile, tempfile, subprocess
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); OUT = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else os.path.join(R, 'KH2FM-Builder-windows-x86_64.exe')); WIN = os.name == 'nt'
if WIN: T = tempfile.mkdtemp(); W = os.environ['WINDIR']
else: t = subprocess.run(['cmd.exe', '/c', 'echo %TEMP%'], capture_output=True, text=True, cwd='/mnt/c').stdout.strip(); T = tempfile.mkdtemp(dir=subprocess.run(['wslpath', t], capture_output=True, text=True, check=True).stdout.strip()); W = '/mnt/c/Windows'
try:
    os.chdir(R); subprocess.run([sys.executable, 'builder/icon.py', os.path.join(T, 'icon.ico')], check=True)
    with zipfile.ZipFile(os.path.join(T, 'payload.zip'), 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for top in ('gate2', 'gate3', 'gate4', 'gate5', 'gate6', 'gate7', 'gate8', 'tools', 'patches', 'banner', 'make_cia.py', 'make_cia.sh'):
            for f in [top] if os.path.isfile(top) else sorted(os.path.join(r, n).replace(os.sep, '/') for r, D, F in os.walk(top) for n in F if '__pycache__' not in r):
                i = zipfile.ZipInfo(f, (2026, 1, 1, 0, 0, 0)); i.compress_type = zipfile.ZIP_DEFLATED; i.create_system = 3
                with open(f, 'rb') as s: z.writestr(i, s.read())
    for f in ('Builder.cs', 'app.manifest'): shutil.copy(os.path.join('builder', f), T)
    subprocess.run([os.path.join(W, 'Microsoft.NET', 'Framework64', 'v4.0.30319', 'csc.exe'), '/nologo', '/optimize+', '/target:winexe', '/platform:x64', '/out:b.exe', '/win32icon:icon.ico', '/win32manifest:app.manifest', '/resource:payload.zip,payload.zip',
        *('/r:' + r + '.dll' for r in ('System.Core', 'System.Drawing', 'System.Windows.Forms', 'System.IO.Compression', 'System.IO.Compression.FileSystem')), 'Builder.cs'], cwd=T, check=True)
    shutil.copy(os.path.join(T, 'b.exe'), OUT)
finally: shutil.rmtree(T, ignore_errors=True)
with open(OUT, 'rb') as s: b = s.read()
print(OUT, len(b), 'bytes, sha256', hashlib.sha256(b).hexdigest())
