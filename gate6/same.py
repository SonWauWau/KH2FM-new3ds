"""same.py OFFSET PICTURE...: our finished picture against the emulator's (picture + OFFSET, or one later)"""
import sys, os; sys.path.insert(0,os.path.dirname(__file__)); import png,numpy as np
R=os.path.expanduser('~/kh2-3ds/build/'); rd=lambda f:(lambda q:np.frombuffer(q[2],'u1').reshape(q[1],q[0],3)[:448].astype(int))(png.read(f))
off=int(sys.argv[1])
for n in map(int,sys.argv[2:]):
    a=rd(R+f'gfx/win/{n}_0.ppm'); best=None
    for k in range(-3,5):
        f=R+f'play/data2/show_{n+off+k}.ppm'
        if os.path.exists(f):
            b=rd(f); d=np.abs(a-b).max(2); q=(int((d>8).sum()),abs(k),k,int((d>0).sum()),int(d.max())); best=min(best,q) if best else q
    print(n,'Play',n+off+best[2],'other pixels',best[3],'more than 8 of 255 apart',best[0],'largest',best[4])
