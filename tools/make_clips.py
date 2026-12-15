#!/usr/bin/env python3
"""Tranquility Bass: turn the sound bites in clips/ into firmware data (app/fw/clips_data.c).

    python3 tools/make_clips.py            # clips/*.wav|mp3|m4a|aif -> app/fw/clips_data.c
    python3 tools/make_clips.py --morse    # no files yet: Morse-code placeholders

Every clip: mono, 8 kHz (radio voice needs no more), 250 Hz - 3.4 kHz, silence trimmed, peak -1 dB, at most 6 s,
4-bit IMA ADPCM (4 KB a second). Order and labels: the file names, sorted; "03 eagle has landed.wav" -> label
"EAGLE HAS LANDED" on key 3. The 11 upper keys play the first 11.
Needs ffmpeg."""
import os, re, subprocess, sys, struct, math

SR = 8000
MAX_S = 15.0
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
SRC = os.path.join(ROOT, "clips")
OUT = os.path.join(ROOT, "app", "fw", "clips_data.c")

STEP = [7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97,
        107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796,
        876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871,
        5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623,
        27086, 29794, 32767]
IDX = [-1, -1, -1, -1, 2, 4, 6, 8]


def adpcm(samples, pred=0, idx=0):
    out, nib = bytearray(), []
    for s in samples:
        step = STEP[idx]
        diff = s - pred
        code = 0
        if diff < 0:
            code = 8; diff = -diff
        d = step >> 3
        if diff >= step: code |= 4; diff -= step; d += step
        step >>= 1
        if diff >= step: code |= 2; diff -= step; d += step
        step >>= 1
        if diff >= step: code |= 1; d += step
        pred = pred - d if code & 8 else pred + d
        pred = max(-32768, min(32767, pred))
        idx = max(0, min(88, idx + IDX[code & 7]))
        nib.append(code)
    if len(nib) & 1:
        nib.append(0)
    for i in range(0, len(nib), 2):
        out.append(nib[i] | (nib[i + 1] << 4))
    return bytes(out)


def load(path):
    raw = subprocess.run(["ffmpeg", "-v", "error", "-i", path, "-ac", "1", "-ar", str(SR),
                          "-af", "highpass=f=250,lowpass=f=3400", "-f", "s16le", "-"],
                         check=True, capture_output=True).stdout
    x = list(struct.unpack("<%dh" % (len(raw) // 2), raw))
    if not x:
        return x
    pk = max(abs(v) for v in x) or 1
    th = pk * 0.06                                   # trim what's quieter than -24 dB of the peak at both ends
    a = next(i for i, v in enumerate(x) if abs(v) > th)
    b = len(x) - next(i for i, v in enumerate(reversed(x)) if abs(v) > th)
    x = x[max(0, a - 160):min(len(x), b + 400)][:int(MAX_S * SR)]
    g = 29000.0 / pk
    return [int(max(-32768, min(32767, v * g))) for v in x]


MORSE = {"A": ".-", "B": "-...", "C": "-.-.", "D": "-..", "E": ".", "F": "..-.", "G": "--.", "H": "....", "I": "..",
         "J": ".---", "K": "-.-", "L": ".-..", "M": "--", "N": "-.", "O": "---", "P": ".--.", "Q": "--.-", "R": ".-.",
         "S": "...", "T": "-", "U": "..-", "V": "...-", "W": ".--", "X": "-..-", "Y": "-.--", "Z": "--..",
         "1": ".----", "2": "..---", "3": "...--", "4": "....-", "5": ".....", "6": "-....", "7": "--...",
         "8": "---..", "9": "----.", "0": "-----"}


def morse(text, f=700.0, unit=0.045):
    out = []
    def tone(n):
        for i in range(int(n * unit * SR)):
            env = min(1.0, i / 40.0, (n * unit * SR - i) / 40.0)
            out.append(int(20000 * env * math.sin(2 * math.pi * f * i / SR)))
    def gap(n):
        out.extend([0] * int(n * unit * SR))
    for w, word in enumerate(text.split()):
        if w: gap(4)
        for c in word:
            for j, s in enumerate(MORSE.get(c, "")):
                tone(1 if s == "." else 3); gap(1)
            gap(2)
    return out[:int(3.0 * SR)]


PAD_S, FADE_S = 10.0, 0.6


def pad_lines():
    """clips/pad/*: the first file becomes the looping key sound (VAN-ALLEN CHORUS): the busiest 10 s, evened out,
    its end crossfaded into its start, the decoder's state at the loop point stored so the loop doesn't click."""
    d = os.path.join(SRC, "pad")
    files = sorted(f for f in os.listdir(d) if re.search(r"\.(wav|mp3|m4a|aiff?|flac|ogg)$", f, re.I)) if os.path.isdir(d) else []
    if not files:
        return ["const tqb_clip_t TQB_PAD = { \"\", 0, 0u, 0, 0 };"]
    raw = subprocess.run(["ffmpeg", "-v", "error", "-i", os.path.join(d, files[0]), "-ac", "1", "-ar", str(SR),
                          "-af", "highpass=f=120,lowpass=f=3800", "-f", "s16le", "-"], check=True, capture_output=True).stdout
    x = [v / 32768.0 for v in struct.unpack("<%dh" % (len(raw) // 2), raw)]
    n, f = int(PAD_S * SR), int(FADE_S * SR)
    best, at = -1.0, 0
    for st in range(0, max(1, len(x) - n - f), SR // 2):       # the 10 s with the most going on
        e = sum(abs(v) for v in x[st:st + n:8])
        if e > best: best, at = e, st
    seg = x[at:at + n + f]
    # even out: a slow envelope, gently pulled towards its average
    env, out, a = 0.0, [], 1.0 / (0.25 * SR)
    for v in seg:
        env += (abs(v) - env) * a; out.append(v)
    envs, env = [], 0.0
    for v in seg:
        env += (abs(v) - env) * a; envs.append(env)
    mean = sum(envs) / len(envs)
    seg = [v * (mean / max(e, mean * 0.15)) ** 0.5 for v, e in zip(seg, envs)]
    # loop: the extra tail fades into the head
    loop = seg[:n]
    for i in range(f):
        g = i / f
        loop[i] = loop[i] * g + seg[n + i] * (1 - g)
    pk = max(abs(v) for v in loop) or 1
    pcm = [int(v / pk * 29000) for v in loop]
    pred0 = pcm[0]
    b = adpcm(pcm, pred0, 24)
    lines = ["static const uint8_t pad0[%d] = {" % len(b)]
    for j in range(0, len(b), 24):
        lines.append("    " + ",".join(str(v) for v in b[j:j + 24]) + ",")
    lines.append("};")
    label = re.sub(r"[^A-Za-z0-9 -]+", " ", os.path.splitext(files[0])[0]).upper().strip()[:24]
    lines.append('const tqb_clip_t TQB_PAD = { "%s", pad0, %du, %d, 24 };' % (label, len(pcm), pred0))
    print("pad: %s, %.1f s from %.1f s, %d KB" % (label, PAD_S, at / SR, len(b) // 1024))
    return lines


def main():
    clips = []
    files = sorted(f for f in os.listdir(SRC) if re.search(r"\.(wav|mp3|m4a|aiff?|flac|ogg|morse)$", f, re.I)) \
        if os.path.isdir(SRC) else []
    if files and "--morse" not in sys.argv:
        for f in files[:16]:
            label = re.sub(r"^\d+[\s._-]*", "", os.path.splitext(f)[0])
            label = re.sub(r"[^A-Za-z0-9 ]+", " ", label).upper().strip()[:24] or "CLIP"
            if f.lower().endswith(".morse"):          # a text file: its words, in Morse code
                clips.append((label, morse(open(os.path.join(SRC, f)).read().strip().upper())))
            else:
                clips.append((label, load(os.path.join(SRC, f))))
    else:
        for w in ["APOLLO 11", "EAGLE", "HOUSTON", "TRANQUILITY", "GO", "CONTACT", "LIFTOFF", "COLUMBIA", "SEA",
                  "MOON", "HOME"]:
            clips.append((w + " (MORSE)", morse(w)))
    lines = ["/* Generated by tools/make_clips.py: do not edit. %d clips, 8 kHz IMA ADPCM. */" % len(clips),
             '#include "clips.h"', ""]
    total = 0
    for i, (label, x) in enumerate(clips):
        b = adpcm(x)
        total += len(b)
        lines.append("static const uint8_t c%d[%d] = {" % (i, len(b)))
        for j in range(0, len(b), 24):
            lines.append("    " + ",".join(str(v) for v in b[j:j + 24]) + ",")
        lines.append("};")
    lines.append("const tqb_clip_t TQB_CLIPS[] = {")
    for i, (label, x) in enumerate(clips):
        lines.append('    { "%s", c%d, %du, 0, 0 },' % (label, i, len(x)))
    lines.append("};")
    lines.append("const int TQB_NCLIPS = %d;" % len(clips))
    lines += pad_lines()
    open(OUT, "w").write("\n".join(lines) + "\n")
    print("%d clips, %.1f s, %d KB -> %s" % (len(clips), sum(len(x) for _, x in clips) / SR, total // 1024, OUT))
    for label, x in clips:
        print("  %-26s %.2f s" % (label, len(x) / SR))


if __name__ == "__main__":
    main()
