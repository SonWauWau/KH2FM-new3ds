"""small disassembler for the PS2's main processor. usage: mips.py FILE FILEOFFSET ADDRESS COUNT [OTHERFILE] (with OTHERFILE: lines that differ are marked and shown twice)"""
import sys, struct
R = 'zero at v0 v1 a0 a1 a2 a3 t0 t1 t2 t3 t4 t5 t6 t7 s0 s1 s2 s3 s4 s5 s6 s7 t8 t9 k0 k1 gp sp fp ra'.split()
S = {0:'sll',2:'srl',3:'sra',4:'sllv',6:'srlv',7:'srav',8:'jr',9:'jalr',10:'movz',11:'movn',12:'syscall',13:'break',15:'sync',16:'mfhi',18:'mflo',24:'mult',25:'multu',26:'div',27:'divu',32:'add',33:'addu',34:'sub',35:'subu',36:'and',37:'or',38:'xor',39:'nor',42:'slt',43:'sltu',44:'dadd',45:'daddu',46:'dsub',47:'dsubu',56:'dsll',58:'dsrl',59:'dsra',60:'dsll32',62:'dsrl32',63:'dsra32'}
I = {8:'addi',9:'addiu',10:'slti',11:'sltiu',12:'andi',13:'ori',14:'xori',24:'daddi',25:'daddiu'}
M = {30:'lq',31:'sq',32:'lb',33:'lh',34:'lwl',35:'lw',36:'lbu',37:'lhu',38:'lwr',39:'lwu',40:'sb',41:'sh',42:'swl',43:'sw',46:'swr',49:'lwc1',55:'ld',57:'swc1',63:'sd',54:'lqc2',62:'sqc2'}
B = {4:'beq',5:'bne',20:'beql',21:'bnel',6:'blez',7:'bgtz',22:'blezl',23:'bgtzl'}
def dis(w, a):
    o = w >> 26; s, t, d, h = w >> 21 & 31, w >> 16 & 31, w >> 11 & 31, w >> 6 & 31; i = (w & 0xffff) - ((w & 0x8000) << 1); br = '%x' % (a + 4 + i*4)
    if not w: return 'nop'
    if o == 0:
        f = w & 63; n = S.get(f, 'special%d' % f)
        if f in (0,2,3,56,58,59,60,62,63): return f'{n} {R[d]}, {R[t]}, {h}'
        if f == 8: return 'jr ' + R[s]
        if f in (4,6,7): return f'{n} {R[d]}, {R[t]}, {R[s]}'
        return f'{n} {R[d]}, {R[s]}, {R[t]}'
    if o == 1: return {0:'bltz',1:'bgez',2:'bltzl',3:'bgezl',16:'bltzal',17:'bgezal'}.get(t, '?') + f' {R[s]}, {br}'
    if o in (2, 3): return ('j', 'jal')[o-2] + ' %x' % ((a & 0xf0000000) | (w & 0x3ffffff) << 2)
    if o in B: return f'{B[o]} {R[s]}, {R[t]}, {br}'
    if o == 15: return f'lui {R[t]}, 0x{w & 0xffff:x}'
    if o in I: return f'{I[o]} {R[t]}, {R[s]}, ' + (hex(w & 0xffff) if 12 <= o <= 14 else str(i))
    if o in M: return f'{M[o]} {"f%d" % t if o in (49, 57) else "vf%d" % t if o in (54, 62) else R[t]}, {i}({R[s]})'
    if o == 17:
        if s == 0: return f'mfc1 {R[t]}, f{d}'
        if s == 4: return f'mtc1 {R[t]}, f{d}'
        if s == 8: return ('bc1f','bc1t','bc1fl','bc1tl')[t & 3] + ' ' + br
        n = {0:'add',1:'sub',2:'mul',3:'div',4:'sqrt',5:'abs',6:'mov',7:'neg',24:'adda',28:'madd',29:'msub',32:'cvt.s',36:'cvt.w',48:'c.f',50:'c.eq',52:'c.lt',54:'c.le',40:'max',41:'min'}.get(w & 63, 'fpu%d' % (w & 63)); return f'{n}.{"s" if s == 16 else "w"} f{h}, f{d}, f{t}'
    return '.word %08x' % w
if __name__ == '__main__':
    b = open(sys.argv[1], 'rb').read(); o, a, n = int(sys.argv[2], 16), int(sys.argv[3], 16), int(sys.argv[4]); c = open(sys.argv[5], 'rb').read() if len(sys.argv) > 5 else None
    for k in range(n):
        w = struct.unpack_from('<I', b, o + 4*k)[0]; x = dis(w, a + 4*k)
        if c and (v := struct.unpack_from('<I', c, o + 4*k)[0]) != w: print('%x   %-34s was: %s' % (a + 4*k, x, dis(v, a + 4*k)))
        else: print('%x   %s' % (a + 4*k, x))
