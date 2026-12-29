#!/bin/bash
# Makes KH2FM-Builder-windows-x86_64.exe out of this project (in WSL): everything the build needs is packed into the program. Uses the C# compiler that is part of Windows. usage: build_exe.sh [OUT.exe]
cd "$(dirname "$(readlink -f "$0")")/.." || exit 1; R=$PWD; W=/mnt/c/Windows; T=$(mktemp -d -p "$(wslpath "$(cmd.exe /c 'echo %TEMP%' 2> /dev/null | tr -d '\r')")") || exit 1; trap 'rm -rf "$T"' EXIT
python3 builder/icon.py "$T/icon.ico" && python3 - "$T/payload.zip" <<'P' || exit 1
import os, sys, zipfile
z = zipfile.ZipFile(sys.argv[1], 'w', zipfile.ZIP_DEFLATED, compresslevel=9)
for top in ('gate2', 'gate3', 'gate4', 'gate5', 'gate6', 'gate7', 'gate8', 'tools', 'patches', 'make_cia.py', 'make_cia.sh'):
    for f in [top] if os.path.isfile(top) else sorted(os.path.join(r, n) for r, D, F in os.walk(top) for n in F if '__pycache__' not in r):
        i = zipfile.ZipInfo(f, (2026, 1, 1, 0, 0, 0)); i.compress_type = zipfile.ZIP_DEFLATED; z.writestr(i, open(f, 'rb').read())
z.close()
P
cp builder/Builder.cs builder/app.manifest "$T/"; cd "$T" || exit 1
$W/Microsoft.NET/Framework64/v4.0.30319/csc.exe /nologo /optimize+ /target:winexe /platform:x64 /out:b.exe /win32icon:icon.ico /win32manifest:app.manifest /resource:payload.zip,payload.zip /r:System.Core.dll /r:System.Drawing.dll /r:System.Windows.Forms.dll /r:System.IO.Compression.dll /r:System.IO.Compression.FileSystem.dll Builder.cs | tr -d '\r'
[ -s b.exe ] || { echo "NOT BUILT"; exit 1; }; O=${1:-$R/KH2FM-Builder-windows-x86_64.exe}; cp b.exe "$O" && ls -la "$O" && sha256sum "$O"
