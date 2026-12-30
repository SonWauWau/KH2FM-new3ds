"""Makes KH2FM-Updater-windows-x86_64.exe with the C# compiler that is part of Windows. Works on Windows and in WSL, like builder/build_exe.py. Nothing of the project is packed inside: the program gets the newest version from GitHub.
usage: python build_exe.py [OUT.exe]"""
import os, sys, shutil, hashlib, tempfile, subprocess
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); OUT = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else os.path.join(R, 'KH2FM-Updater-windows-x86_64.exe')); WIN = os.name == 'nt'
if WIN: T = tempfile.mkdtemp(); W = os.environ['WINDIR']
else: t = subprocess.run(['cmd.exe', '/c', 'echo %TEMP%'], capture_output=True, text=True, cwd='/mnt/c').stdout.strip(); T = tempfile.mkdtemp(dir=subprocess.run(['wslpath', t], capture_output=True, text=True, check=True).stdout.strip()); W = '/mnt/c/Windows'
try:
    subprocess.run([sys.executable, os.path.join(R, 'builder', 'icon.py'), os.path.join(T, 'icon.ico')], check=True)
    for f in ('Updater.cs', 'app.manifest'): shutil.copy(os.path.join(R, 'updater', f), T)
    subprocess.run([os.path.join(W, 'Microsoft.NET', 'Framework64', 'v4.0.30319', 'csc.exe'), '/nologo', '/optimize+', '/target:winexe', '/platform:x64', '/out:u.exe', '/win32icon:icon.ico', '/win32manifest:app.manifest',
        *('/r:' + r + '.dll' for r in ('System.Core', 'System.Drawing', 'System.Windows.Forms', 'System.Web.Extensions', 'System.IO.Compression', 'System.IO.Compression.FileSystem')), 'Updater.cs'], cwd=T, check=True)
    shutil.copy(os.path.join(T, 'u.exe'), OUT)
finally: shutil.rmtree(T, ignore_errors=True)
with open(OUT, 'rb') as s: b = s.read()
print(OUT, len(b), 'bytes, sha256', hashlib.sha256(b).hexdigest())
