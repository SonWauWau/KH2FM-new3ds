"""contact sheets: x_trip_sheet.py FOLDER COLUMNS OUT [ROWS]"""
import sys,glob,os; sys.path[:0]=['/home/YOU/kh2-3ds/build','/home/YOU/kh2-3ds/gate3','/home/YOU/kh2-3ds/gate6']; import numpy as np
try: import png
except ImportError:
    import zlib,struct
    class png:
        @staticmethod
        def write(p,w,h,b):
            c=lambda t,d: struct.pack('>I',len(d))+t+d+struct.pack('>I',zlib.crc32(t+d)); r=b''.join(b'\0'+b[y*w*3:(y+1)*w*3] for y in range(h)); open(p,'wb').write(b'\x89PNG\r\n\x1a\n'+c(b'IHDR',struct.pack('>IIBBBBB',w,h,8,2,0,0,0))+c(b'IDAT',zlib.compress(r,6))+c(b'IEND',b''))
F={'0':'757557','1':'262227','2':'717477','3':'717177','4':'557111','5':'747177','6':'747577','7':'711222','8':'757577','9':'757177'}
G={'a':'02535 3','x':''}
def glyphs(s,H=10):
    """tiny 3x5 letters"""
    T={'0':'757557'}; A=dict(zip('0123456789abcdefghijklmnopqrstuvwxyz_',['75557','26227','71747','71717','55711','74717','74757','71122','75757','75717','25755','65656','34443','65556','74647','74644','34553','55755','72227','11152','55655','44447','57755','65555','25552','65644','25563','65655','34216','72222','55557','55552','55775','55255','55222','71247','00007']))
    o=np.zeros((10,8*len(s)+2),'u1')
    for i,ch in enumerate(s):
        for y,v in enumerate(A.get(ch,'00000')):
            for x in range(3):
                if int(v)>>(2-x)&1: o[2*y:2*y+2,8*i+2*x:8*i+2*x+2]=1
    return o
def ppm(f): b=open(f,'rb').read().split(b'\n',3); w,h=map(int,b[1].split()); return np.frombuffer(b[3][:w*h*3],'u1').reshape(h,w,3)
D,cols,out=sys.argv[1],int(sys.argv[2]),sys.argv[3]; rows=int(sys.argv[4]) if len(sys.argv)>4 else 7; fs=sorted(glob.glob(D+'/*.ppm')); W,H=256,236
for k in range(0,len(fs),cols*rows):
    g=fs[k:k+cols*rows]; im=np.zeros((-(-len(g)//cols)*H,cols*W,3),'u1')
    for i,f in enumerate(g):
        p=ppm(f)[:448]; ys=np.arange(224)*p.shape[0]//224; xs=np.arange(W)*p.shape[1]//W; y0,x0=i//cols*H,i%cols*W; im[y0+12:y0+236,x0:x0+W]=p[ys][:,xs]
        t=glyphs(os.path.basename(f)[:-4]); im[y0+1:y0+11,x0+4:x0+4+t.shape[1]][t[:,:W-4]>0]=(255,255,0)
    png.write(f'{out}_{k//(cols*rows)}.png',im.shape[1],im.shape[0],im.tobytes()); print(f'{out}_{k//(cols*rows)}.png',len(g))
