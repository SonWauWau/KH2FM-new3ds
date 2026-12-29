"""reads the game's own machine code out of a memory dump. usage: mipsdump.py DUMP ADDRESS COUNT [...]"""
import sys, struct
R = 'zero at v0 v1 a0 a1 a2 a3 t0 t1 t2 t3 t4 t5 t6 t7 s0 s1 s2 s3 s4 s5 s6 s7 t8 t9 k0 k1 gp sp fp ra'.split()
S = {0:'sll',2:'srl',3:'sra',4:'sllv',6:'srlv',7:'srav',8:'jr',9:'jalr',0xa:'movz',0xb:'movn',0xc:'syscall',0x10:'mfhi',0x12:'mflo',0x18:'mult',0x19:'multu',0x1a:'div',0x1b:'divu',0x20:'add',0x21:'addu',0x22:'sub',0x23:'subu',0x24:'and',0x25:'or',0x26:'xor',0x27:'nor',0x2a:'slt',0x2b:'sltu',0x2d:'daddu',0x2f:'dsubu',0x38:'dsll',0x3a:'dsrl',0x3b:'dsra',0x3c:'dsll32',0x3e:'dsrl32',0x3f:'dsra32'}
M = {0x20:'lb',0x21:'lh',0x22:'lwl',0x23:'lw',0x24:'lbu',0x25:'lhu',0x26:'lwr',0x27:'lwu',0x28:'sb',0x29:'sh',0x2b:'sw',0x37:'ld',0x3f:'sd',0x1e:'lq',0x1f:'sq',0x31:'lwc1',0x39:'swc1',0x36:'lqc2',0x3e:'sqc2',0x1a:'ldl',0x1b:'ldr',0x2c:'sdl',0x2d:'sdr'}
B = {4:'beq',5:'bne',20:'beql',21:'bnel'}; Z = {6:'blez',7:'bgtz',22:'blezl',23:'bgtzl'}; I = {8:'addi',9:'addiu',0x19:'daddiu',10:'slti',11:'sltiu',12:'andi',13:'ori',14:'xori'}; F = {0:'add',1:'sub',2:'mul',3:'div',4:'sqrt',5:'abs',6:'mov',7:'neg',0x18:'adda',0x1a:'mula',0x1c:'madd',0x1d:'msub',0x24:'cvt.w',0x28:'max',0x29:'min',0x32:'c.eq',0x34:'c.lt',0x36:'c.le'}
def dis(w, a):
    op = w >> 26; rs, rt, rd, sh, fn = w >> 21 & 31, w >> 16 & 31, w >> 11 & 31, w >> 6 & 31, w & 63; im = w & 0xFFFF; si = im - 65536 if im & 0x8000 else im; to = a + 4 + si * 4
    if w == 0: return 'nop'
    if op == 0:
        n = S.get(fn, f'spec{fn:x}')
        if fn in (0, 2, 3, 0x38, 0x3a, 0x3b, 0x3c, 0x3e, 0x3f): return f'{n} {R[rd]},{R[rt]},{sh}'
        if fn == 8: return f'jr {R[rs]}'
        if fn == 9: return f'jalr {R[rs]}'
        return f'{n} {R[rd]},{R[rs]},{R[rt]}'
    if op in M: return f"{M[op]} {('f%d' if op in (0x31, 0x39) else 'vf%d') % rt if op in (0x31, 0x39, 0x36, 0x3e) else R[rt]},{si}({R[rs]})"
    if op == 15: return f'lui {R[rt]},{im:x}'
    if op in I: return f'{I[op]} {R[rt]},{R[rs]},{si}'
    if op in (2, 3): return f"{'j' if op == 2 else 'jal'} {(w & 0x3FFFFFF) * 4:x}"
    if op in B: return f'{B[op]} {R[rs]},{R[rt]},{to:x}'
    if op in Z: return f'{Z[op]} {R[rs]},{to:x}'
    if op == 1: return f"{ {0:'bltz',1:'bgez',2:'bltzl',3:'bgezl',16:'bltzal',17:'bgezal'}.get(rt, rt)} {R[rs]},{to:x}"
    if op == 0x11: return {0: f'mfc1 {R[rt]},f{rd}', 4: f'mtc1 {R[rt]},f{rd}', 8: f"bc1{'ft'[rt & 1]} {to:x}", 0x14: f'cvt.s f{sh},f{rd}', 0x10: f'{F.get(fn, hex(fn))} f{sh},f{rd},f{rt}'}.get(rs, hex(w))
    return f'?{w:08x}'
if __name__ == '__main__':
    b = open(sys.argv[1], 'rb').read()
    for a, n in zip(sys.argv[2::2], sys.argv[3::2]):
        a = int(a, 16); print(f'--- {a:x}')
        for i in range(int(n)): print(f'{a + 4 * i:x}  {dis(struct.unpack_from("<I", b, a + 4 * i)[0], a + 4 * i)}')
