/*
 * White Album (1998 Chinese build) — Win32 API shims for pcrecomp's win32hle.
 *
 * These are the 12 imports the 1998 exe needs that pcrecomp's HLE did not
 * answer. The GDI/winmm behaviours follow BottleShip's HLE implementations;
 * SetDIBitsToDevice itself is implemented in the HLE's gdidc.c so it can use
 * the real DC, palette and window-surface state.
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <pthread.h>
#include "win32hle.h"
#include "wa1_audio.h"

extern int hle_gdi_dibits_to_device(uint32_t hdc, int xd, int yd, int wd, int hd,
                                    int xs, int ys, uint32_t startscan, uint32_t scanlines,
                                    uint32_t bits_va, uint32_t bmi_va, uint32_t coloruse);
extern uint32_t hle_gdi_glyph_outline(uint32_t hdc, uint32_t ch, uint32_t format,
                                      uint32_t lpgm_va, uint32_t cb, uint32_t buf_va,
                                      uint32_t matrix_va);

static int wa1_log(const char *name) {
    static int seen[16];
    static int n;
    (void)name;
    if (n < 16) { n++; return 1; }
    return 0;
}

typedef struct { uint32_t cb, dev; } mci_notify_arg;
static void *mci_notify_thread(void *vp) {
    mci_notify_arg *a = (mci_notify_arg *)vp;
    for (int i = 0; i < 120; i++) {
        sleep(5);
        hle_post_message(a->cb, 0x03B9u, 1u, a->dev);       /* MM_MCINOTIFY / MCI_NOTIFY_SUCCESSFUL */
    }
    free(a);
    return NULL;
}

/* BOOL WINNLSEnableIME(HWND, BOOL) */
static void w_WINNLSEnableIME(void) {
    if (wa1_log("WINNLSEnableIME"))
        fprintf(stderr, "[wa1] WINNLSEnableIME window=%08x enable=%u (IME goes to the host)\n",
                A32(0), A32(1));
    RET(1, 2);
}

/* LONG ChangeDisplaySettingsA(DEVMODE*, DWORD) — the Android host owns the display. */
static void w_ChangeDisplaySettingsA(void) {
    if (wa1_log("ChangeDisplaySettingsA"))
        fprintf(stderr, "[wa1] ChangeDisplaySettingsA devmode=%08x flags=%08x (ignored)\n",
                A32(0), A32(1));
    RET(0, 2);                                             /* DISP_CHANGE_SUCCESSFUL */
}

/* BOOL EnumWindows(WNDENUMPROC, LPARAM). The fan build only uses this to probe
 * for existing top-level windows; a successful empty enumeration is enough
 * there, and is what BottleShip's HLE does too. */
static void w_EnumWindows(void) {
    if (wa1_log("EnumWindows"))
        fprintf(stderr, "[wa1] EnumWindows callback=%08x lparam=%08x\n", A32(0), A32(1));
    RET(1, 2);
}

/* int SetStretchBltMode(HDC, int) — the HLE's blitters are nearest-neighbour. */
static void w_SetStretchBltMode(void) {
    if (wa1_log("SetStretchBltMode"))
        fprintf(stderr, "[wa1] SetStretchBltMode hdc=%08x mode=%u\n", A32(0), A32(1));
    RET(1, 2);
}

/* int SetDIBitsToDevice(HDC, int,int,DWORD,DWORD,int,int,UINT,UINT,VOID*,BITMAPINFO*,UINT) */
static void w_SetDIBitsToDevice(void) {
    int xd = (int)A32(1), yd = (int)A32(2), wd = (int)A32(3), hd = (int)A32(4);
    int xs = (int)A32(5), ys = (int)A32(6);
    uint32_t startscan = A32(7), scanlines = A32(8);
    uint32_t bits = A32(9), bmi = A32(10), coloruse = A32(11);
    int ok = hle_gdi_dibits_to_device(A32(0), xd, yd, wd, hd, xs, ys,
                                      startscan, scanlines, bits, bmi, coloruse);
    if (wa1_log("SetDIBitsToDevice"))
        fprintf(stderr, "[wa1] SetDIBitsToDevice hdc=%08x dest=(%d,%d) %dx%d src=(%d,%d) scan=%u/%u bits=%08x bmi=%08x coloruse=%u -> %s\n",
                A32(0), xd, yd, wd, hd, xs, ys, startscan, scanlines, bits, bmi, coloruse,
                ok ? "ok" : "miss");
    RET(ok ? scanlines : 0, 12);
}

/* int EnumFontFamiliesA(HDC, LPCSTR, FONTENUMPROCA, LPARAM) */
static void w_EnumFontFamiliesA(void) {
    if (wa1_log("EnumFontFamiliesA"))
        fprintf(stderr, "[wa1] EnumFontFamiliesA hdc=%08x face=%08x callback=%08x lparam=%08x\n",
                A32(0), A32(1), A32(2), A32(3));
    RET(1, 4);
}

/* DWORD GetGlyphOutlineW(HDC, UINT, UINT, GLYPHMETRICS*, UINT, VOID*, MAT2*) */
static void w_GetGlyphOutlineW(void) {
    static int n;
    if (n < 12) {
        n++;
        fprintf(stderr, "[wa1] GetGlyphOutlineW hdc=%08x ch=%04x format=%08x metrics=%08x cb=%u buf=%08x matrix=%08x\n",
                A32(0), A32(1), A32(2), A32(3), A32(4), A32(5), A32(6));
    }
    RET(hle_gdi_glyph_outline(A32(0), A32(1), A32(2), A32(3), A32(4), A32(5), A32(6)), 7);
}

/* UINT auxGetNumDevs(void) */
static void w_auxGetNumDevs(void) {
    RET(1, 0);                                             /* one emulated CD-audio device */
}

/* MMRESULT auxGetDevCapsA(UINT, LPUINT, UINT) */
static void w_auxGetDevCapsA(void) {
    uint32_t id = A32(0), pac = A32(1), cbac = A32(2);
    if (id != 0) RET(2, 3);                                /* MMSYSERR_BADDEVICEID */
    if (!pac || cbac < 48) RET(11, 3);                     /* MMSYSERR_INVALPARAM */
    size_t n = cbac < 52 ? cbac : 52;
    memset(hle_ptr(pac), 0, n);
    if (n >= 40) memcpy((uint8_t *)hle_ptr(pac) + 8, "CD Audio", 9);
    if (n >= 42) *(uint16_t *)((uint8_t *)hle_ptr(pac) + 40) = 1; /* AUXCAPS_CDAUDIO */
    RET(0, 3);
}

/* MMRESULT auxGetVolume(UINT, LPDWORD) */
static void w_auxGetVolume(void) {
    uint32_t id = A32(0), out = A32(1);
    if (id != 0) RET(2, 2);
    if (!out) RET(11, 2);
    MEM32(out) = 0xFFFFFFFFu;
    RET(0, 2);
}

/* MMRESULT auxSetVolume(UINT, DWORD) */
static void w_auxSetVolume(void) {
    if (A32(0) != 0) RET(2, 2);
    RET(0, 2);
}

/* MCIERROR mciSendCommandA(MCIDEVICEID, UINT, DWORD_PTR, DWORD_PTR). The CD
 * audio path is stubbed for now: the extracted BGM WAVs give us the music
 * without MCI once the visual path is up. */
/* WAMIX.dll's cdaudio emulation uses an unusual TMSF packing: the track
 * number is the LOW byte (minutes, seconds, frames above it).  The sample
 * table below is taken from WAMIX.dll's .rdata at 0x10003118: entries for
 * CD tracks 2..26, in 44.1 kHz samples.  Track numbers 2..25 are the 24
 * audio tracks and 26 is the end sentinel. */
static const uint32_t cd_track[27] = {
    [2] = 0,
    [3] = 714420,
    [4] = 6731424,
    [5] = 14695296,
    [6] = 20756988,
    [7] = 26093088,
    [8] = 32173008,
    [9] = 39173736,
    [10] = 46506096,
    [11] = 54031320,
    [12] = 59071068,
    [13] = 66097668,
    [14] = 72142308,
    [15] = 75391008,
    [16] = 80433108,
    [17] = 89143740,
    [18] = 91826784,
    [19] = 96221496,
    [20] = 101076024,
    [21] = 106854300,
    [22] = 110810952,
    [23] = 116252892,
    [24] = 121766568,
    [25] = 135836232,
    [26] = 143503164,
};
static int mci_cd_open, mci_cd_timefmt;

static uint32_t cd_decode_time(uint32_t v) {
    if (mci_cd_timefmt == 10) {                  /* WAMIX's little-endian TMSF */
        unsigned track = v & 0xFF;
        if (track >= 2 && track <= 26) {
            uint64_t min = (v >> 8) & 0xFF, sec = (v >> 16) & 0xFF, frame = (v >> 24) & 0xFF;
            uint64_t pos = (uint64_t)cd_track[track] + ((min * 60 + sec) * 75 + frame) * 588;
            return pos > 0xFFFFFFFFu ? 0xFFFFFFFFu : (uint32_t)pos;
        }
        return v;                                /* not a valid track: never saw this */
    }
    if (mci_cd_timefmt == 9) return v;           /* samples */
    if (mci_cd_timefmt == 2)                     /* MSF */
        return ((v >> 16 & 0xFF) * 60 + (v >> 8 & 0xFF)) * 44100 + (v & 0xFF) * 588;
    return (uint32_t)((uint64_t)v * 44100 / 1000); /* milliseconds */
}

static uint32_t cd_encode_time(uint32_t pos) {
    if (mci_cd_timefmt == 9) return pos;
    if (mci_cd_timefmt == 10) {
        unsigned track = 2;
        for (unsigned t = 2; t <= 25; t++)
            if (pos >= cd_track[t]) track = t;
        uint32_t rem = pos > cd_track[track] ? pos - cd_track[track] : 0;
        uint32_t f75 = rem / 588;
        return ((f75 % 75) << 24) | (((f75 / 75) % 60) << 16) |
               ((((f75 / 75) / 60)) << 8) | track;
    }
    if (mci_cd_timefmt == 2)
        return ((pos / 44100 / 60) << 16) | (((pos / 44100) % 60) << 8) |
               ((pos / 588) % 75);
    return (uint32_t)((uint64_t)pos * 1000 / 44100);
}

static uint32_t cd_encode_duration(uint32_t frames) {
    if (mci_cd_timefmt == 9) return frames;
    if (mci_cd_timefmt == 10) {
        uint32_t f75 = frames / 588;
        return (((f75 / 75) / 60) << 8) | (((f75 / 75) % 60) << 16) |
               ((f75 % 75) << 24);
    }
    if (mci_cd_timefmt == 2)
        return (((frames / 44100) / 60) << 16) | (((frames / 44100) % 60) << 8) |
               ((frames / 588) % 75);
    return (uint32_t)((uint64_t)frames * 1000 / 44100);
}

static void w_mciSendCommandA(void) {
    static int n;
    uint32_t dev = A32(0), msg = A32(1), p1 = A32(2), p2 = A32(3);
    uint32_t cb = p2 ? MEM32(p2) : 0;
    if (n < 60) {
        n++;
        fprintf(stderr, "[wa1] mciSendCommandA dev=%08x msg=%08x flags=%08x parms=%08x",
                dev, msg, p1, p2);
        if (p2) {
            if (msg == 0x0803u)                           /* MCI_OPEN */
                fprintf(stderr, " cb=%08x devid=%08x type=%08x elem=%08x alias=%08x type=",
                        cb, MEM32(p2 + 4), MEM32(p2 + 8), MEM32(p2 + 12), MEM32(p2 + 16));
            else if (msg == 0x0814u)                      /* MCI_STATUS */
                fprintf(stderr, " cb=%08x ret=%08x item=%08x track=%08x",
                        cb, MEM32(p2 + 4), MEM32(p2 + 8), MEM32(p2 + 12));
            else if (msg == 0x0806u)                      /* MCI_PLAY */
                fprintf(stderr, " cb=%08x from=%08x to=%08x", cb, MEM32(p2 + 4), MEM32(p2 + 8));
            else if (msg == 0x0807u)                      /* MCI_SEEK */
                fprintf(stderr, " cb=%08x to=%08x", cb, MEM32(p2 + 4));
            else if (msg == 0x080du)                      /* MCI_SET */
                fprintf(stderr, " cb=%08x timefmt=%08x audio=%08x",
                        cb, MEM32(p2 + 4), MEM32(p2 + 8));
            else
                fprintf(stderr, " cb=%08x", cb);
        }
        if (msg == 0x0803u && p2) {
            uint32_t tpv = MEM32(p2 + 8);
            if (tpv >= 0x10000u) fprintf(stderr, " [type=%.40s]", (char *)hle_ptr(tpv));
        }
        fprintf(stderr, "\n");
    }
    if (msg == 0x0803u) {                          /* MCI_OPEN */
        mci_cd_open = 1;
        wa1_audio_cd_open();
    } else if (msg == 0x0804u) {                   /* MCI_CLOSE */
        wa1_audio_cd_stop();
        mci_cd_open = 0;
    } else if (msg == 0x080du) {                   /* MCI_SET */
        if (p1 & 0x400u) mci_cd_timefmt = (int)MEM32(p2 + 4);
    } else if (msg == 0x0806u) {                   /* MCI_PLAY */
        uint32_t start = (p1 & 4u) ? cd_decode_time(MEM32(p2 + 4)) : wa1_audio_cd_position();
        uint32_t end = (p1 & 8u) ? cd_decode_time(MEM32(p2 + 8)) : 0;
        if (!end) end = wa1_audio_cd_total_frames();
        wa1_audio_cd_play(start, end, 0);
    } else if (msg == 0x0807u) {                   /* MCI_SEEK */
        wa1_audio_cd_seek((p1 & 8u) ? cd_decode_time(MEM32(p2 + 4)) :
                          (p1 & 4u) ? cd_decode_time(MEM32(p2 + 4)) : 0);
    } else if (msg == 0x0808u) {                   /* MCI_STOP */
        wa1_audio_cd_stop();
    } else if (msg == 0x0809u) {                   /* MCI_PAUSE */
        wa1_audio_cd_pause(1);
    } else if (msg == 0x080au) {                   /* MCI_RESUME */
        wa1_audio_cd_pause(0);
    } else if (msg == 0x0814u) {                   /* MCI_STATUS */
        uint32_t item = MEM32(p2 + 8);
        uint32_t tr = MEM32(p2 + 12);
        uint32_t ret = 0;
        switch (item) {
            case 1: ret = (tr >= 2 && tr <= 25) ? cd_encode_duration(cd_track[tr + 1] - cd_track[tr]) : 0; break;
            case 2: ret = cd_encode_time(wa1_audio_cd_position()); break;
            case 3: ret = 25; break;               /* 1 data + 24 audio tracks */
            case 4: {
                uint32_t mode = wa1_audio_cd_is_playing() ? 0x20Eu : 0x20Du;
                static uint32_t last_mode = 0xFFFFFFFFu;
                if (mode != last_mode) {
                    fprintf(stderr, "[wa1] MCI mode -> %03x\n", mode);
                    last_mode = mode;
                }
                ret = mode;
                break;
            }
            case 5: ret = 1; break;
            case 6: ret = (uint32_t)mci_cd_timefmt; break;
            case 7: ret = 1; break;
            case 8: {
                uint32_t pos = wa1_audio_cd_position();
                uint32_t t = 2;
                for (uint32_t k = 2; k <= 25; k++) if (pos >= cd_track[k]) t = k;
                ret = t;
                break;
            }
            default: break;
        }
        MEM32(p2 + 4) = ret;
    }
    /* MCI_PLAY with MCI_NOTIFY: the game waits for MM_MCINOTIFY before it
     * leaves the opening. There is no audio device here yet, so report the
     * playback as finished immediately. */
    if (msg == 0x0806u && (p1 & 1u) && cb) {
        fprintf(stderr, "[wa1] MCI_PLAY -> posting MM_MCINOTIFY(SUCCESSFUL) to %08x\n", cb);
        hle_post_message(cb, 0x03B9u, 1u, dev);
        if (getenv("WA1_MCI_SPAM")) {
            mci_notify_arg *a = (mci_notify_arg *)malloc(sizeof *a);
            if (a) {
                a->cb = cb; a->dev = dev;
                pthread_t th;
                if (pthread_create(&th, NULL, mci_notify_thread, a) == 0) pthread_detach(th);
                else free(a);
            }
        }
    }
    RET(0, 4);
}

const win32hle_shim wa1_shims[] = {
    { "WINNLSEnableIME",       w_WINNLSEnableIME },
    { "ChangeDisplaySettingsA", w_ChangeDisplaySettingsA },
    { "EnumWindows",           w_EnumWindows },
    { "SetStretchBltMode",     w_SetStretchBltMode },
    { "SetDIBitsToDevice",     w_SetDIBitsToDevice },
    { "EnumFontFamiliesA",     w_EnumFontFamiliesA },
    { "GetGlyphOutlineW",      w_GetGlyphOutlineW },
    { "auxGetNumDevs",         w_auxGetNumDevs },
    { "auxGetDevCapsA",        w_auxGetDevCapsA },
    { "auxGetVolume",          w_auxGetVolume },
    { "auxSetVolume",          w_auxSetVolume },
    { "mciSendCommandA",       w_mciSendCommandA },
    { 0, 0 }
};

int wa1_register_shims(void) {
    return win32hle_register(wa1_shims);
}
