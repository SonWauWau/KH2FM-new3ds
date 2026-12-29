"""how many safe points lean.unpause leaves in the whole game. usage: safe_points.py [ADDR...] (these functions of main in detail)"""
import sys,os,glob,collections; sys.path.insert(0,os.path.expanduser('~/kh2-3ds/tools')); import lean
from multiprocessing import Pool
R=os.path.expanduser('~/kh2-3ds')
def f(p):
    t=open(p).read(); q=next(lean.FUNC.finditer(t)); N,_=lean.parse(t[q.end():t.rindex('\n}')+1],{}); N=lean.prep(lean.jumps(N,{})); lean.flow(N)
    d=[n for n in N if n.kind=='due']; lean.unpause(N); left=[n for n in d if n.kind=='due']
    return os.path.basename(p),len(d),len(left),[n.args for n in left]
if __name__=='__main__':
    al=lean.names_of(glob.glob(R+'/generated/main/*_0x*.cpp'))
    for a in sys.argv[1:]: print(f(f'{R}/generated/main/{al[int(a,16)]}.cpp'))
    if not sys.argv[1:]:
        tot=collections.Counter()
        with Pool(12) as P:
            for n,a,b,_ in P.imap_unordered(f,[x for m in ['main','ovl_gumibattle','ovl_gumimenu','ovl_movie','ovl_shop','ovl_title'] for x in glob.glob(f'{R}/generated/{m}/*_0x*.cpp') if 'gap_00367080' not in x],80): tot['safe points']+=a; tot['left']+=b; tot['functions with']+=a>0; tot['functions with, now']+=b>0
        print(dict(tot))
