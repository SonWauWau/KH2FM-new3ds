#include "MIPS.h"
#include "ee/MA_EE.h"
#include "COP_SCU.h"
#include "COP_FPU.h"
#include "ee/COP_VU.h"
#include "ee/EeExecutor.h"
#include "ee/PS2OS.h"
#include "Ps2Const.h"
#include "AppConfig.h"
#include "core.h"
fs::path CAppConfig::GetBasePath() const { return fs::path(getenv("HOME")) / "kh2-3ds/build/play/data"; }      /* the emulator wants it; not used here */
static CMA_EE* arch; static CCOP_SCU* scu; static CCOP_FPU* fpu; static CCOP_VU* vu; static CMIPS* cpu; static uint8 *vumem, *micro;
void core_init(uint8_t* ram, uint32_t (*read)(uint32_t), void (*write)(uint32_t, uint32_t))
{
    arch = new CMA_EE; scu = new CCOP_SCU(MIPS_REGSIZE_64); fpu = new CCOP_FPU(MIPS_REGSIZE_64); vu = new CCOP_VU(MIPS_REGSIZE_64); cpu = new (std::align_val_t(64)) CMIPS(MEMORYMAP_ENDIAN_LSBF, true); auto& m = *cpu->m_pMemoryMap;
    m.InsertReadMap(0, PS2::EE_RAM_SIZE - 1, ram, 0); m.InsertReadMap(PS2::EE_SPR_ADDR, PS2::EE_SPR_ADDR + PS2::EE_SPR_SIZE - 1, ram, 1); m.InsertReadMap(0x10000000, 0x1FFFFFFF, [=](uint32 a, uint32) { return read(a); }, 2);
    m.InsertWriteMap(0, PS2::EE_RAM_SIZE - 1, ram, 0); m.InsertWriteMap(PS2::EE_SPR_ADDR, PS2::EE_SPR_ADDR + PS2::EE_SPR_SIZE - 1, ram, 1); m.InsertWriteMap(0x10000000, 0x1FFFFFFF, [=](uint32 a, uint32 v) { write(a, v); return 0u; }, 2);
    m.InsertInstructionMap(0, PS2::EE_RAM_SIZE - 1, ram, 0);
    cpu->m_pArch = arch; cpu->m_pCOP[0] = scu; cpu->m_pCOP[1] = fpu; cpu->m_pCOP[2] = vu; cpu->m_pAddrTranslator = CPS2OS::TranslateAddress; cpu->m_vuMem = vumem = (uint8*)aligned_alloc(16, 4096); memset(vumem, 0, 4096);
    cpu->MapPages(0, PS2::EE_RAM_SIZE, ram); cpu->MapPages(0x70000000, PS2::EE_SPR_SIZE, ram); cpu->m_executor = std::make_unique<CEeExecutor>(*cpu, ram);
}
void core_set(const CoreRegs& c)
{
    cpu->Reset(); auto& s = cpu->m_State; memcpy(s.nGPR, c.r, sizeof(c.r)); memcpy(s.nHI, &c.hi, 8); memcpy(s.nLO, &c.lo, 8); memcpy(s.nHI1, &c.hi1, 8); memcpy(s.nLO1, &c.lo1, 8); s.nSA = c.sa; memcpy(s.nCOP1, c.f, 128); s.nCOP1A = c.fa;
    s.nFCSR = 0x01000001 | (c.cc ? 0x800000 : 0); memcpy(&s.nCOP2[1], c.vf[1], 31 * 16); memcpy(&s.nCOP2A, c.acc, 16); s.nCOP2Q = s.pipeQ.heldValue = c.q; s.nCOP2R = c.rr; s.nCOP2CF = c.clip; s.nPC = c.pc;
}
void core_get(CoreRegs& c)
{
    auto& s = cpu->m_State; memcpy(c.r, s.nGPR, sizeof(c.r)); memcpy(&c.hi, s.nHI, 8); memcpy(&c.lo, s.nLO, 8); memcpy(&c.hi1, s.nHI1, 8); memcpy(&c.lo1, s.nLO1, 8); c.sa = s.nSA; memcpy(c.f, s.nCOP1, 128); c.fa = s.nCOP1A;
    c.cc = s.nFCSR >> 23 & 1; memcpy(c.vf, s.nCOP2, 32 * 16); memcpy(c.acc, &s.nCOP2A, 16); c.q = s.nCOP2Q; c.rr = s.nCOP2R; c.clip = s.nCOP2CF; c.pc = s.nPC;
}
void core_pc(uint32_t pc) { cpu->m_State.nPC = pc; }
int core_run(int cycles, uint32_t* at)
{
    auto& s = cpu->m_State; static const bool pcs = getenv("COREPC");
    if (pcs) for (int n = 0; n < 100000; n++) {      /* COREPC=1: one block after the other, with all registers, to find where the two sides part */
        printf("B %x", s.nPC); for (int i = 1; i < 32; i++) printf(" %x", s.nGPR[i].nV0); puts(""); fflush(stdout); cpu->m_executor->Execute(1); const uint32 e = s.nHasException; s.nHasException = 0; if (e == MIPS_EXCEPTION_SYSCALL) { *at = s.nCOP0[CCOP_SCU::EPC]; return 1; }
    }
    for (;;) {
        cycles = cpu->m_executor->Execute(cycles); const uint32 e = s.nHasException; s.nHasException = 0;
        if (e == MIPS_EXCEPTION_SYSCALL) { *at = s.nCOP0[CCOP_SCU::EPC]; return 1; }
        if (e != 0 && e != MIPS_EXCEPTION_IDLE && e != MIPS_EXCEPTION_CHECKPENDINGINT) return -1;
        if (cycles <= 0) return 0;
    }
}
