"""Translates the PS2's sound program (LIBSSL.IRX, from the owner's disc) to C++ -> build/snd/ssl.cpp and build/snd/ssl.img. usage: sndgen.py
Every function of the program becomes one C++ function; registers lie in struct R3; memory is the 2 MB of the sound processor. Contains game code: never share the output"""
import sys,struct,os; sys.path[:0]=[os.path.expanduser('~/kh2-3ds/gate7'),os.path.expanduser('~/kh2-3ds/gate3')]; import irx
BASE=0x10000; b=irx.load(); img,e,seg,rel,info=irx.parse(b,BASE); raw,_,_,_,_=irx.parse(b,0); T=info[3]; W=lambda o: struct.unpack_from('<I',img,o)[0]
E16=lambda x: x-0x10000 if x&0x8000 else x
imp={}; stop=T
for name,ver,fs in irx.imports(img):
    for q,i in fs: imp[q]=(name,i)
    stop=min(stop,min(q for q,_ in fs)-20)
code=stop      # the import tables stand behind the code
starts={e[3]-0 if e[3]<T else 0}; ptr=set(); hi={}
for k,(o,i) in enumerate(rel):
    t=i&255
    if t==4 and W(o)>>26==3: starts.add(((W(o)&0x3ffffff)<<2)-BASE)
    if t==2 and o>=T:
        a=W(o)-BASE
        if 0<=a<code and a%4==0: ptr.add((a,o))
    if t==5: hi[W(o)>>16&31]=o
    if t==6:
        w=W(o); r=w>>21&31
        if r in hi:
            a=((W(hi[r])&0xffff)<<16)+E16(w&0xffff)-BASE
            if 0<=a<code and a%4==0 and w>>26==9: starts.add(a)
starts={s for s in starts if s<code}
# the tables of `jr reg`: their targets are places inside the function
tables={}; inside=set()
for o in range(0,code,4):
    w=W(o)
    if w>>26==0 and (w&63)==8 and (w>>21&31)!=31:
        n=None; at=None; h={}
        for p in range(max(0,o-4*64),o,4):
            v=W(p); op=v>>26
            if op==11 and p>=o-4*14: n=v&0xffff
            if op==15: h[v>>16&31]=(v&0xffff)<<16
            if op==9 and (v>>21&31) in h: h[v>>16&31]=h[v>>21&31]+E16(v&0xffff)
            if op==0 and (v&63)==33:
                for x in (v>>21&31,v>>16&31):
                    if x in h: h[v>>11&31]=h[x]
            if op==35 and v>>16&31==w>>21&31: at=h[v>>21&31]+E16(v&0xffff) if v>>21&31 in h else None; h.pop(v>>16&31,None)
        assert at,hex(o)
        if not n:      # no visible limit: as long as the entries are places that the loader moves
            m={x for x,i in rel if i&255==2}; n=0
            while at-BASE+4*n in m and 0<=W(at-BASE+4*n)-BASE<code: n+=1
        L=[W(at-BASE+4*i)-BASE for i in range(n)]; assert all(0<=x<code for x in L),(hex(o),[hex(x) for x in L]); tables[o]=L; inside|=set(L)
starts|={a for a,_ in ptr if a not in inside}; S=sorted(starts); end={s:(S[i+1] if i+1<len(S) else code) for i,s in enumerate(S)}
R=lambda n: f'c.r[{n}]' if n else '0u'; out=[]; todo=[]
def ins(o):
    w=W(o); op=w>>26; rs,rt,rd,sa,fn=w>>21&31,w>>16&31,w>>11&31,w>>6&31,w&63; im=w&0xffff; si=E16(im); A=f'{R(rs)} + {si&0xffffffff:#x}u' if si else R(rs)
    if w==0: return ''
    def d(n,x): return f'c.r[{n}] = {x};' if n else ''
    if op==0:
        m={0:lambda:d(rd,f'{R(rt)} << {sa}'),2:lambda:d(rd,f'{R(rt)} >> {sa}'),3:lambda:d(rd,f'(u32)((s32){R(rt)} >> {sa})'),4:lambda:d(rd,f'{R(rt)} << ({R(rs)} & 31)'),6:lambda:d(rd,f'{R(rt)} >> ({R(rs)} & 31)'),7:lambda:d(rd,f'(u32)((s32){R(rt)} >> ({R(rs)} & 31))'),
           16:lambda:d(rd,'c.hi'),18:lambda:d(rd,'c.lo'),17:lambda:f'c.hi = {R(rs)};',19:lambda:f'c.lo = {R(rs)};',24:lambda:f'{{ const s64 x = (s64)(s32){R(rs)} * (s32){R(rt)}; c.lo = (u32)x; c.hi = (u32)(x >> 32); }}',25:lambda:f'{{ const u64 x = (u64){R(rs)} * {R(rt)}; c.lo = (u32)x; c.hi = (u32)(x >> 32); }}',
           26:lambda:f'sdiv(c, {R(rs)}, {R(rt)});',27:lambda:f'udiv(c, {R(rs)}, {R(rt)});',32:lambda:d(rd,f'{R(rs)} + {R(rt)}'),33:lambda:d(rd,f'{R(rs)} + {R(rt)}'),34:lambda:d(rd,f'{R(rs)} - {R(rt)}'),35:lambda:d(rd,f'{R(rs)} - {R(rt)}'),36:lambda:d(rd,f'{R(rs)} & {R(rt)}'),37:lambda:d(rd,f'{R(rs)} | {R(rt)}'),38:lambda:d(rd,f'{R(rs)} ^ {R(rt)}'),39:lambda:d(rd,f'~({R(rs)} | {R(rt)})'),
           42:lambda:d(rd,f'(s32){R(rs)} < (s32){R(rt)}'),43:lambda:d(rd,f'{R(rs)} < {R(rt)}'),13:lambda:f'broke({o:#x});'}
        return m[fn]() if fn in m else f'unknown({o:#x});'
    m={8:lambda:d(rt,A),9:lambda:d(rt,A),10:lambda:d(rt,f'(s32){R(rs)} < {si}'),11:lambda:d(rt,f'{R(rs)} < {si&0xffffffff:#x}u'),12:lambda:d(rt,f'{R(rs)} & {im:#x}u'),13:lambda:d(rt,f'{R(rs)} | {im:#x}u'),14:lambda:d(rt,f'{R(rs)} ^ {im:#x}u'),15:lambda:d(rt,f'{im<<16:#x}u'),
       32:lambda:d(rt,f'(u32)(s32)(s8)r8({A})'),33:lambda:d(rt,f'(u32)(s32)(s16)r16({A})'),35:lambda:d(rt,f'r32({A})'),36:lambda:d(rt,f'r8({A})'),37:lambda:d(rt,f'r16({A})'),40:lambda:f'w8({A}, {R(rt)});',41:lambda:f'w16({A}, {R(rt)});',43:lambda:f'w32({A}, {R(rt)});',34:lambda:d(rt,f'lwl({A}, {R(rt)})'),38:lambda:d(rt,f'lwr({A}, {R(rt)})'),42:lambda:f'swl({A}, {R(rt)});',46:lambda:f'swr({A}, {R(rt)});'}
    return m[op]() if op in m else f'unknown({o:#x});'
def own(s,t): return t==s or t not in starts and t not in imp      # part of this function (a loop's body can lie far away), or another one
def jump(s,t): return f'goto L_{t:x};' if own(s,t) else f'{{ f_{t:x}(c); return; }}'
extra=set()
def stub(t):
    if t in imp: return t
    raise SystemExit(f'jump to {t:x}, no function')
def branch(o):
    w=W(o); op=w>>26; rs,rt=w>>21&31,w>>16&31; t=o+4+E16(w&0xffff)*4
    if op==1: c={0:f'(s32){R(rs)} < 0',1:f'(s32){R(rs)} >= 0',16:f'(s32){R(rs)} < 0',17:f'(s32){R(rs)} >= 0'}[rt]; return c,t,rt>=16
    if op==4: return ('1' if rs==rt else f'{R(rs)} == {R(rt)}'),t,False
    if op==5: return f'{R(rs)} != {R(rt)}',t,False
    if op==6: return f'(s32){R(rs)} <= 0',t,False
    if op==7: return f'(s32){R(rs)} > 0',t,False
bad=0; lines=0
for s in S:
    # what can be reached from the start (data between the functions is left out)
    seen=set(); q=[s]; labels=set()
    while q:
        o=q.pop()
        while own(s,o) and o not in seen:
            assert o<code
            seen.add(o); w=W(o); op=w>>26; fn=w&63
            if op in(1,4,5,6,7):
                _,t,_=branch(o); 
                if own(s,t): q.append(t); labels.add(t)
                seen.add(o+4)
                if op==4 and w>>21&31==w>>16&31: break
                o+=8; labels.add(o); continue
            if op==2:
                t=((w&0x3ffffff)<<2)-BASE; seen.add(o+4)
                if own(s,t): q.append(t); labels.add(t)
                break
            if op==0 and fn==8:
                seen.add(o+4)
                for t in tables.get(o,[]):
                    if own(s,t): q.append(t); labels.add(t)
                break
            if op==3 or op==0 and fn==9: seen.add(o+4); o+=8; labels.add(o); continue
            o+=4
    # a delay slot that is also a target is written twice: as the slot and as its own place
    out.append(f'static void f_{s:x}(R3& c)\n{{\n    R3IN({s:#x})'); o=s; slot=set()
    order=sorted(seen); done=set()
    if order[0]!=s: labels.add(s); out.append(f'    goto L_{s:x};')      # parts of it lie before its entry
    for o in order:
        if o in slot and o not in labels: continue
        if o in labels: out.append(f'L_{o:x}:;')
        w=W(o); op=w>>26; fn=w&63; lines+=1
        if op in(1,4,5,6,7):
            c,t,link=branch(o); slot.add(o+4)
            out.append(f'    {{ const bool t = {c}; {ins(o+4)} if (t) {jump(s,t)} }}')
            if link: raise SystemExit('bal')
            if c=='1': continue
            nxt=o+8
        elif op==2: slot.add(o+4); out.append(f'    {ins(o+4)} {jump(s,((w&0x3ffffff)<<2)-BASE)}'); continue
        elif op==3:
            t=((w&0x3ffffff)<<2)-BASE; slot.add(o+4); t=t if t in starts else stub(t); out.append(f'    c.r[31] = {o+8+BASE:#x}u; {ins(o+4)} f_{t:x}(c);'); nxt=o+8
        elif op==0 and fn==8:
            slot.add(o+4); rs=w>>21&31
            if rs==31: out.append(f'    {ins(o+4)} return;')
            elif o not in tables: out.append(f'    {{ const u32 t = {R(rs)}; {ins(o+4)} r3_call(c, t); return; }}')
            else: out.append(f'    {{ const u32 t = {R(rs)}; {ins(o+4)} switch (t) {{ '+' '.join(f'case {t+BASE:#x}: {jump(s,t)}' for t in sorted(set(tables[o])))+' } broke('+hex(o)+'); return; }')
            continue
        elif op==0 and fn==9: slot.add(o+4); out.append(f'    {{ const u32 t = {R(w>>21&31)}; c.r[31] = {o+8+BASE:#x}u; {ins(o+4)} r3_call(c, t); }}'); nxt=o+8
        else:
            x=ins(o); bad+='unknown' in x; 
            if x: out.append('    '+x)
            nxt=o+4
        # the next one written must be the next one meant
        later=[p for p in order if p>o and not (p in slot and p not in labels)]
        if not later or later[0]!=nxt: out.append(f'    {jump(s,nxt)}')
    out.append('}')
used={x for x in imp}
head=['/* made by gate7/sndgen.py from the owner\'s disc: contains game code, never share it */','#include "../../gate7/r3.h"','#pragma GCC diagnostic ignored "-Wunused-label"']
head+= [f'static void f_{q:x}(R3& c) {{ r3_sys(c, "{n}", {i}); }}' if 0 else f'static void f_{q:x}(R3& c) {{ r3_{n}_{i}(c); }}' for q,(n,i) in sorted(imp.items())]
head+= [f'static void f_{s:x}(R3& c);' for s in S]
decl=sorted({f'void r3_{n}_{i}(R3& c);' for n,i in imp.values()}); head[2:2]=decl
tail=['const R3Fn r3_table[] = {'+', '.join(f'{{{s+BASE:#x}, f_{s:x}}}' for s in S)+'}; const u32 r3_table_n = '+str(len(S))+f'; const u32 r3_entry = {e[3]+BASE:#x}, r3_base = {BASE:#x}, r3_size = {len(img):#x}, r3_gp = {info[2]+BASE:#x};']
os.makedirs('build/snd',exist_ok=True); open('build/snd/ssl.cpp','w').write('\n'.join(head+out+tail)+'\n'); open('build/snd/ssl.img','wb').write(img[:seg[4]]); sd,*_=irx.parse(irx.load('LIBSD.IRX'),0); i=sd.find(struct.pack('<HH',0x6D80,0x54B8))-4; open('build/snd/echo.bin','wb').write(sd[i:i+68*9])
print(len(S),'functions,',lines,'instructions,',bad,'unknown,',len(tables),'tables; code ends at',hex(code)); print('\n'.join(decl))
