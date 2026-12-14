/* Native test harness: renders audio to WAV, dumps screens, measures cost. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include "../app/fw/tqb.h"

static void wav_hdr(FILE *f, int sr, int frames) {
    int bytes = frames * 4;
    fwrite("RIFF", 1, 4, f); int v = 36 + bytes; fwrite(&v, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f);
    v = 16; fwrite(&v, 4, 1, f); short s = 1; fwrite(&s, 2, 1, f); s = 2; fwrite(&s, 2, 1, f);
    fwrite(&sr, 4, 1, f); v = sr * 4; fwrite(&v, 4, 1, f); s = 4; fwrite(&s, 2, 1, f); s = 16; fwrite(&s, 2, 1, f);
    fwrite("data", 1, 4, f); fwrite(&bytes, 4, 1, f);
}
static void dump(const char *path, uint16_t *fb) {
    FILE *f = fopen(path, "wb"); fprintf(f, "P6 240 240 255\n");
    for (int i = 0; i < 240 * 240; i++) { uint16_t c = fb[i]; unsigned char p[3] = { (c >> 8) & 0xF8, (c >> 3) & 0xFC, (c << 3) & 0xF8 }; fwrite(p, 1, 3, f); }
    fclose(f);
}

int main(int argc, char **argv) {
    int sr = 48000, secs = argc > 1 ? atoi(argv[1]) : 64;
    fw_init((float)sr);
    static uint16_t fb[240 * 240];
    float L[256], Rr[256];
    int frames = sr * secs;
    short *out = malloc(frames * 4);
    double peak = 0, sum2 = 0; int clips = 0;
    double sec_peak[200] = { 0 };
    clock_t t0 = clock();
    int fpos = 0, drawn = 0;
    for (int pos = 0; pos < frames; pos += 256) {
        double t = (double)pos / sr;
        /* a scripted mission */
        #define AT(x) (t >= (x) && t - 256.0 / sr < (x))
        if (AT(4)) fw_input(TQ_IN_BTN, TQ_BTN_PLAY, 1);
        if (AT(12)) fw_input(TQ_IN_BTN, TQ_BTN_IGNITE, 1);
        if (AT(20)) { fw_input(TQ_IN_KEY, 2, 1); fw_input(TQ_IN_KEY, 9, 1); }
        if (AT(22)) { fw_input(TQ_IN_KEY, 2, 0); fw_input(TQ_IN_KEY, 9, 0); }
        if (AT(24)) fw_input(TQ_IN_BTN, TQ_BTN_LIFTOFF, 1);
        if (AT(28)) { fw_input(TQ_IN_ENC, TQ_ENC_K3, 20); }           /* evolve up */
        if (AT(32)) { T.page = PG_BEAT; fw_input(TQ_IN_ENC, TQ_ENC_K2, 2); } /* SP12 kit */
        if (AT(40)) { fw_input(TQ_IN_BTN, TQ_BTN_FILL, 1); }
        if (AT(42)) { fw_input(TQ_IN_BTN, TQ_BTN_FILL, 0); fw_input(TQ_IN_BTN, TQ_BTN_LIFTOFF, 1); }
        if (AT(44)) { T.page = PG_KEYS; fw_input(TQ_IN_ENC, TQ_ENC_K1, 1); fw_input(TQ_IN_KEY, 14, 1); }
        if (AT(46)) fw_input(TQ_IN_KEY, 14, 0);
        if (AT(48)) { T.page = PG_MISSION; fw_input(TQ_IN_ENC, TQ_ENC_K2, 3); } /* lydian */
        int n = 256; if (pos + n > frames) n = frames - pos;
        fw_audio(L, Rr, n);
        for (int i = 0; i < n; i++) {
            float a = fabsf(L[i]) > fabsf(Rr[i]) ? fabsf(L[i]) : fabsf(Rr[i]);
            if (a > peak) peak = a; if (a > 0.98) clips++;
            if (a > sec_peak[(pos + i) / sr]) sec_peak[(pos + i) / sr] = a;
            sum2 += L[i] * L[i];
            out[(pos + i) * 2] = (short)(L[i] * 32000); out[(pos + i) * 2 + 1] = (short)(Rr[i] * 32000);
            if (isnan(L[i])) { printf("NaN at %d\n", pos + i); return 1; }
        }
        (void)fpos; (void)drawn;
    }
    double el = (double)(clock() - t0) / CLOCKS_PER_SEC;
    printf("rendered %ds in %.2fs  (%.1fx realtime, %.1f%% of one core)\n", secs, el, secs / el, 100 * el / secs);
    printf("peak %.3f  rms %.3f  samples>0.98: %d\n", peak, sqrt(sum2 / frames), clips);
    printf("per-second peak: "); for (int s = 0; s < secs; s++) printf("%.2f ", sec_peak[s]); printf("\n");
    FILE *f = fopen("out.wav", "wb"); wav_hdr(f, sr, frames); fwrite(out, 4, frames, f); fclose(f);
    /* screenshots */
    T.boot = 60; fw_draw(fb); dump("scr_boot.ppm", fb); T.boot = 0;
    const char *names[] = { "mission", "beat", "orbit", "keys", "mix" };
    T.held[4] = 1; T.held[7] = 1;
    for (int p = 0; p < PG_N; p++) {
        T.page = p; T.toast_t = 0;
        for (int k = 0; k < 6; k++) { fw_audio(L, Rr, 256); }
        fw_draw(fb); char nm[64]; sprintf(nm, "scr_%s.ppm", names[p]); dump(nm, fb);
    }
    toast("IGNITION"); T.page = 0; fw_draw(fb); dump("scr_toast.ppm", fb);
    return 0;
}
