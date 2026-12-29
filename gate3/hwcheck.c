/* rules of the real graphics chip that the emulator does not enforce, checked on the PC. usage: hwcheck room.shbin skin.shbin recv.shbin */
#include "wii_pica_vsh.h"
#include <stdio.h>
#include <string.h>
int main(int c, char** v) { int bad = 0; for (int i = 1; i < c; i++) { static PicaShbin s; char e[200] = ""; memset(&s, 0, sizeof s); int r = pica_shbin_load(&s, v[i], 0, e, sizeof e); static PicaVshUniforms u; memset(&u, 0, sizeof u); pica_vsh_apply_consts(&s, &u); float in[16][4] = {{1, 2, 3, 6}, {1, 2, 0, 1}, {9, 9, 9, 9}}, out[16][4]; if (!r) r = pica_vsh_run(&s, &u, in, out, NULL, e, sizeof e); printf("%s: %s\n", strrchr(v[i], '/') ? strrchr(v[i], '/') + 1 : v[i], r ? e : "ok"); bad |= r != 0; } return bad; }
