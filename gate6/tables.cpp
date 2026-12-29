/* PC: writes gate6/gs_tables.h - where a point lies in the memory of the PS2's graphics chip, for each format, taken from the emulator Play! */
#include "gs/GSHandler.h"
#include "gs/GsPixelFormats.h"
#include <cstdio>
#include <vector>
using F = CGsPixelFormats; static std::vector<uint8> ram(1 << 20);
template <class S> static void one(const char* n, int pw, int ph, int bw, int bh, int unit)
{
    F::CPixelIndexor<S> i(ram.data(), 0, pw / 64 ? pw / 64 : 1); auto at = [&](int x, int y) { return (int)((uint8*)i.GetPixelAddress(x, y) - ram.data()); };
    printf("static const u8 B_%s[%d] = {", n, pw / bw * (ph / bh)); for (int y = 0; y < ph; y += bh) for (int x = 0; x < pw; x += bw) printf("%d,", at(x, y) / 256); printf("};\nstatic const u8 P_%s[%d] = {", n, bw * bh); for (int y = 0; y < bh; y++) for (int x = 0; x < bw; x++) printf("%d,", at(x, y) % 256 / unit); printf("};\n");
}
int main()
{
    printf("/* made by gate6/tables.cpp: B = number of the block in its page, P = place of the point in the block */\n"); one<F::STORAGEPSMCT32>("32", 64, 32, 8, 8, 4); one<F::STORAGEPSMCT16>("16", 64, 64, 16, 8, 2); one<F::STORAGEPSMCT16S>("16S", 64, 64, 16, 8, 2); one<F::STORAGEPSMT8>("8", 128, 64, 16, 16, 1);
    F::CPixelIndexorPSMT4 i(ram.data(), 0, 2); auto find = [&](int x, int y) { i.SetPixel(x, y, 15); int r = -1; for (int k = 0; k < 8192; k++) if (ram[k]) { r = k * 2 + (ram[k] > 15); ram[k] = 0; break; } return r; };
    printf("static const u8 B_4[32] = {"); for (int y = 0; y < 128; y += 16) for (int x = 0; x < 128; x += 32) printf("%d,", find(x, y) / 512); printf("};\nstatic const u16 P_4[512] = {"); for (int y = 0; y < 16; y++) for (int x = 0; x < 32; x++) printf("%d,", find(x, y) % 512); printf("};\n"); return 0;
}
