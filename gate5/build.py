#!/usr/bin/env python3
"""The whole game for the 3DS: the same C++ as build/gate4fast (made by gate4/build.py with FAST=1), gate4/*.cpp and gate5/*.cpp -> build/gate5/kh2gate5.elf. usage: build.py [FLAGS]"""
import os, re, glob, sys, subprocess, shutil, hashlib
R = os.path.expanduser('~/kh2-3ds'); B = R + '/build/gate5'; S = R + '/build/gate4fast'; os.makedirs(B, exist_ok=True)
D = os.path.expanduser('~/devkitpro'); X = D + '/devkitARM/bin/arm-none-eabi-'; A = '-march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft'
cmd = re.search(r'command = \S+ (.*) -c \$in', open(R + '/build/leanall_fast.ninja').read())[1]; assert A in cmd and '-O2' in cmd; extra = ' '.join(sys.argv[1:])
inc = f'-I{R}/gate4 -I{R}/gate5 -I{D}/libctru/include'; cmd = re.sub(r'-I (\S+)', r'-I\1', cmd)
o = [f'rule cc\n command = {X}g++ {cmd} -std=gnu++20 {inc} {extra} -MD -MF $out.d -c $in -o $out\n depfile = $out.d\n deps = gcc\nrule host\n command = {X}g++ {A} -O2 -std=gnu++20 -Wall -fno-exceptions -fno-rtti -ffunction-sections -mword-relocations -D__3DS__ $x {inc} -MD -MF $out.d -c $in -o $out\n depfile = $out.d\n deps = gcc\n'
     f'rule as\n command = {X}gcc {A} -c $in -o $out\nrule ov\n command = {X}ld -r --force-group-allocation -o $out.t $in && {X}objcopy --keep-global-symbol=$tab $out.t $out && rm $out.t\n'
     f'rule ln\n command = {X}g++ -specs=3dsx.specs -g {A} -Wl,-Map,{B}/kh2gate5.map $in -L{D}/libctru/lib -lctru -lm -o $out\n']; main = []; h = hashlib.sha256()
for m in ['main', 'ovl_title', 'ovl_shop', 'ovl_movie', 'ovl_gumibattle', 'ovl_gumimenu']:
    objs = []; os.makedirs(f'{B}/{m}', exist_ok=True)
    for c in sorted(glob.glob(f'{S}/{m}/*.cpp')) + [f'{S}/{m}/all.h']:
        h.update(open(c, 'rb').read())
        if c.endswith('.cpp'): objs.append(f'{B}/{m}/{os.path.basename(c)[:-4]}.o'); o.append(f'build {objs[-1]}: cc {c}')
    if m == 'main': main += objs
    else: main.append(f'{B}/{m}.o'); o.append(f'build {B}/{m}.o: ov {" ".join(objs)}\n tab = tab_{m}')
for c in sorted(glob.glob(R + '/gate4/*.cpp')) + [R + '/gate5/glue.cpp', R + '/gate7/snd.cpp', R + '/gate7/movie.cpp', R + '/build/snd/ssl.cpp']: h.update(open(c, 'rb').read()); n = f'{B}/{os.path.basename(c)[:-4]}.o'; o.append(f'build {n}: cc {c}'); main.append(n)
for c in [R + '/gate5/host.cpp', R + '/gate5/scenes.h', R + '/gate2/lean_rt.h', R + '/gate2/keep.s', R + '/gate4/os.h', R + '/gate7/snd.h', R + '/gate7/spu.h', R + '/gate7/r3.h'] + sorted(glob.glob(B + '/romfs/**', recursive=True)):
    if os.path.isfile(c): h.update(open(c, 'rb').read())
ID = h.hexdigest()[:8]; o.append(f'build {B}/host.o: host {R}/gate5/host.cpp\n x = -DBUILD_ID=\\"{ID}\\"'); o.append(f'build {B}/keep.o: as {R}/gate2/keep.s'); main += [f'{B}/host.o', f'{B}/keep.o']
o.append(f'build {B}/kh2gate5.elf: ln {" ".join(main)}'); open(B + '/build.ninja', 'w').write('\n'.join(o) + f'\ndefault {B}/kh2gate5.elf\n'); open(B + '/id.txt', 'w').write(ID)
sys.exit(subprocess.run(['ninja', '-k', '0', '-f', B + '/build.ninja']).returncode)
