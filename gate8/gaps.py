"""which messages of the disc are not in the patch? The game then shows its message 0xADC ("FAKE" in the patch)"""
import sys,struct,os; sys.path[:0]=[os.path.expanduser('~/kh2-3ds/gate8'),os.path.expanduser('~/kh2-3ds/gate3')]; import patch as P, kh2fs as K
def msgs(b):
    out={}
    for t,n,x in K.bar(b):
        if t!=2 or struct.unpack_from('<I',x)[0]!=1: continue
        for i,o in (struct.unpack_from('<II',x,8+8*k) for k in range(struct.unpack_from('<I',x,4)[0])): out[i]=bytes(x[o:])
    return out
def show(s):
    o='';i=0
    while i<len(s) and s[i]:
        c=s[i]; o+=chr(65+c-0x2e) if 0x2e<=c<0x48 else chr(97+c-0x9a) if 0x9a<=c<0xb4 else ' ' if c==1 else '/' if c==2 else '<%02x>'%c; i+=1
    return o
if __name__=='__main__':
    names={K.h32(l.strip()):l.strip() for l in open(K.NAMES,encoding='utf-8') if l.strip()}; b=P.load(P.D+'German_RevFinal.kh2patch')
    for h,o,cs,us,*r in P.entries(b):
        n=names.get(h,'?')
        if not n.startswith('msg/') or 'font' in n or n.endswith('.bin'): continue
        a,g=msgs(K.read(n)),msgs(bytes(b[o:o+cs])); miss=[i for i in a if i not in g]; print(n,'disc',len(a),'patch',len(g),'missing',len(miss),[hex(i) for i in miss][:24],'only in the patch',len([i for i in g if i not in a]))
