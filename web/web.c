/* WebAssembly glue: the same firmware, with a browser as the "board". */
#include "../app/fw/tqb.h"
static float bufL[1024], bufR[1024];
static uint16_t fbuf[SCR * SCR];
float *web_L(void) { return bufL; }
float *web_R(void) { return bufR; }
uint16_t *web_fb(void) { return fbuf; }
void web_init(float sr) { fw_init(sr); }
void web_audio(int n) { fw_audio(bufL, bufR, n); }
void web_draw(void) { fw_draw(fbuf); }
void web_input(int t, int id, int v) { fw_input(t, id, v); }
int web_state(void) {
    return (T.playing ? 1 : 0) | (T.armed ? 2 : 0) | (T.liftoff ? 4 : 0) | (T.lock ? 8 : 0)
         | (T.page << 4) | (T.shift ? 128 : 0) | (T.fill_held ? 256 : 0) | (T.boot > 0 ? 512 : 0);
}
