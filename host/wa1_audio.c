/*
 * White Album 1 (1998) host audio.
 *
 * WAMIX.dll normally turns the game's MCI "cdaudio" requests into plays of
 * WhiteAlbum-CD.wav (24 concatenated 44.1 kHz CD tracks).  This file is the
 * equivalent for the recompiled host: one SDL2 mixer plays ranges of that WAV
 * and the PCM buffers handed to waveOut.
 *
 * The file also supports a raw-PCM capture (WA1_AUDIO_CAPTURE=/path.raw) so
 * audio can be checked on this machine, which has no sound device.  The raw
 * output is S16LE, stereo, 44.1 kHz.
 */
#define _GNU_SOURCE
#include <SDL2/SDL.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include "wa1_audio.h"

#define OUT_RATE 44100
#define OUT_CHANNELS 2
#define OUT_FRAME_BYTES 4
#define MIX_FRAMES 1024
#define MAX_WAVES 32

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static int g_init_done, g_running;
static SDL_AudioDeviceID g_dev;
static FILE *g_capture;

static struct {
    int used;
    uint32_t hwo;
    SDL_AudioStream *stream;
} g_wave[MAX_WAVES];

/* --- WhiteAlbum-CD.wav, mapped read-only --- */
static int g_cd_load_tried;
static int g_cd_loaded;
static void *g_cd_map;
static size_t g_cd_map_size;
static const int16_t *g_cd_samples;      /* stereo frames */
static uint32_t g_cd_total;
static uint32_t g_cd_start, g_cd_end, g_cd_pos;
static int g_cd_playing, g_cd_paused, g_cd_loop;

static uint16_t rd16(const uint8_t *p) { return (uint16_t)(p[0] | (uint16_t)p[1] << 8); }
static uint32_t rd32(const uint8_t *p) {
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static void cd_load_locked(void) {
    if (g_cd_load_tried) return;
    g_cd_load_tried = 1;
    const char *path = getenv("WA1_CD_WAV");
    if (!path || !*path) path = "WhiteAlbum-CD.wav";
    int fd = open(path, O_RDONLY);
    if (fd < 0) {
        fprintf(stderr, "[audio] cannot open %s: %s\n", path, strerror(errno));
        return;
    }
    struct stat st;
    if (fstat(fd, &st) != 0 || st.st_size < 44) {
        close(fd);
        fprintf(stderr, "[audio] cannot stat %s\n", path);
        return;
    }
    uint8_t *head = malloc(4096);
    if (!head) { close(fd); return; }
    ssize_t got = pread(fd, head, 4096, 0);
    if (got < 12 || memcmp(head, "RIFF", 4) || memcmp(head + 8, "WAVE", 4)) {
        free(head); close(fd);
        fprintf(stderr, "[audio] %s is not a WAV file\n", path);
        return;
    }
    uint16_t tag = 0, channels = 0, bits = 0;
    uint32_t rate = 0, data_size = 0;
    off_t data_off = -1, off = 12;
    while (off + 8 <= got) {
        const uint8_t *h = head + off;
        uint32_t size = rd32(h + 4);
        if (!memcmp(h, "fmt ", 4) && off + 8 + 16 <= got) {
            const uint8_t *f = h + 8;
            tag = rd16(f);
            channels = rd16(f + 2);
            rate = rd32(f + 4);
            bits = rd16(f + 14);
        } else if (!memcmp(h, "data", 4)) {
            data_off = off + 8;
            data_size = size;
            break;
        }
        off += 8 + (off_t)size + (size & 1u);
    }
    free(head);
    if (data_off < 0 || tag != 1 || channels != 2 || rate != 44100 || bits != 16) {
        close(fd);
        fprintf(stderr, "[audio] %s: unsupported WAV fmt tag=%u ch=%u rate=%u bits=%u\n",
                path, tag, channels, rate, bits);
        return;
    }
    size_t map_size = (size_t)st.st_size;
    void *map = mmap(NULL, map_size, PROT_READ, MAP_PRIVATE, fd, 0);
    close(fd);
    if (map == MAP_FAILED) {
        fprintf(stderr, "[audio] cannot map %s: %s\n", path, strerror(errno));
        return;
    }
    if ((size_t)data_off + data_size > map_size) {
        munmap(map, map_size);
        fprintf(stderr, "[audio] %s: truncated data chunk\n", path);
        return;
    }
    uint32_t frames = data_size / OUT_FRAME_BYTES;
    g_cd_map = map;
    g_cd_map_size = map_size;
    g_cd_samples = (const int16_t *)((const uint8_t *)map + data_off);
    g_cd_total = frames;
    g_cd_loaded = 1;
    fprintf(stderr, "[audio] loaded %s: %u frames (%.1f s)\n",
            path, frames, (double)frames / OUT_RATE);
}

static void mix_callback(void *userdata, Uint8 *out, int len) {
    (void)userdata;
    if (len <= 0) return;
    int frames = len / OUT_FRAME_BYTES;
    if (frames <= 0) return;
    uint8_t *dst = out;
    pthread_mutex_lock(&g_lock);
    while (frames > 0) {
        int n = frames > MIX_FRAMES ? MIX_FRAMES : frames;
        int32_t acc[MIX_FRAMES * 2];
        memset(acc, 0, sizeof(int32_t) * (size_t)n * 2);

        if (g_cd_playing && !g_cd_paused && g_cd_samples && g_cd_end > g_cd_start) {
            int k = 0;
            while (k < n) {
                if (g_cd_pos >= g_cd_end) {
                    if (g_cd_loop) g_cd_pos = g_cd_start;
                    else { g_cd_playing = 0; break; }
                }
                uint32_t avail = g_cd_end - g_cd_pos;
                int chunk = (uint32_t)(n - k) < avail ? (n - k) : (int)avail;
                const int16_t *src = g_cd_samples + (size_t)g_cd_pos * 2;
                for (int j = 0; j < chunk * 2; j++) acc[k * 2 + j] += src[j];
                g_cd_pos += (uint32_t)chunk;
                k += chunk;
            }
        }

        for (int w = 0; w < MAX_WAVES; w++) {
            if (!g_wave[w].used || !g_wave[w].stream) continue;
            int16_t tmp[MIX_FRAMES * 2];
            memset(tmp, 0, (size_t)n * OUT_FRAME_BYTES);
            int got = SDL_AudioStreamGet(g_wave[w].stream, tmp, n * OUT_FRAME_BYTES);
            if (got > 0) {
                int got_frames = got / OUT_FRAME_BYTES;
                if (got_frames > n) got_frames = n;
                for (int j = 0; j < got_frames * 2; j++) acc[j] += tmp[j];
            }
        }

        for (int i = 0; i < n * 2; i++) {
            int32_t v = acc[i];
            if (v > 32767) v = 32767;
            else if (v < -32768) v = -32768;
            ((int16_t *)dst)[i] = (int16_t)v;
        }
        dst += (size_t)n * OUT_FRAME_BYTES;
        frames -= n;
    }
    pthread_mutex_unlock(&g_lock);
    if (g_capture) fwrite(out, 1, (size_t)len, g_capture);
}

void wa1_audio_init(void) {
    if (g_init_done) return;
    g_init_done = 1;
    if (getenv("WA1_AUDIO_OFF")) return;
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
        fprintf(stderr, "[audio] SDL audio init failed: %s\n", SDL_GetError());
        return;
    }
    SDL_AudioSpec want, have;
    SDL_zero(want);
    want.freq = OUT_RATE;
    want.format = AUDIO_S16SYS;
    want.channels = OUT_CHANNELS;
    want.samples = MIX_FRAMES;
    want.callback = mix_callback;
    g_dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (!g_dev) {
        fprintf(stderr, "[audio] SDL_OpenAudioDevice failed: %s\n", SDL_GetError());
        return;
    }
    if (have.freq != OUT_RATE || have.format != AUDIO_S16SYS || have.channels != OUT_CHANNELS) {
        fprintf(stderr, "[audio] device changed format to %d Hz fmt=0x%x ch=%d; disabling\n",
                have.freq, have.format, have.channels);
        SDL_CloseAudioDevice(g_dev);
        g_dev = 0;
        return;
    }
    const char *cap = getenv("WA1_AUDIO_CAPTURE");
    if (cap && *cap) {
        g_capture = fopen(cap, "wb");
        if (g_capture) setvbuf(g_capture, NULL, _IONBF, 0);
        else fprintf(stderr, "[audio] cannot open capture %s: %s\n", cap, strerror(errno));
    }
    SDL_PauseAudioDevice(g_dev, 0);
    g_running = 1;
    fprintf(stderr, "[audio] device opened: driver=%s %d Hz S16 stereo, %d-frame buffer%s\n",
            SDL_GetCurrentAudioDriver(), have.freq, have.samples,
            g_capture ? " (capturing raw PCM)" : "");
}

void wa1_audio_wave_open(uint32_t hwo, uint32_t tag, uint32_t channels,
                         uint32_t rate, uint32_t bits) {
    wa1_audio_init();
    if (!g_running) return;
    SDL_AudioFormat fmt = 0;
    if (tag == 1 && bits == 8) fmt = AUDIO_U8;
    else if (tag == 1 && bits == 16) fmt = AUDIO_S16LSB;
    else if (tag == 1 && bits == 32) fmt = AUDIO_S32LSB;
    else if (tag == 3 && bits == 32) fmt = AUDIO_F32LSB;
    if (!fmt || channels == 0 || channels > 8 || rate == 0) {
        fprintf(stderr, "[audio] waveOut open hwo=%08x unsupported format tag=%u ch=%u rate=%u bits=%u\n",
                hwo, tag, channels, rate, bits);
        return;
    }
    pthread_mutex_lock(&g_lock);
    int slot = -1;
    for (int i = 0; i < MAX_WAVES; i++) if (!g_wave[i].used) { slot = i; break; }
    if (slot >= 0) {
        SDL_AudioStream *st = SDL_NewAudioStream(fmt, (Uint8)channels, (int)rate,
                                                 AUDIO_S16SYS, OUT_CHANNELS, OUT_RATE);
        if (st) {
            g_wave[slot].used = 1;
            g_wave[slot].hwo = hwo;
            g_wave[slot].stream = st;
            fprintf(stderr, "[audio] waveOut open hwo=%08x tag=%u ch=%u rate=%u bits=%u\n",
                    hwo, tag, channels, rate, bits);
        } else {
            fprintf(stderr, "[audio] SDL_NewAudioStream failed: %s\n", SDL_GetError());
        }
    }
    pthread_mutex_unlock(&g_lock);
}

void wa1_audio_wave_write(uint32_t hwo, const void *data, uint32_t len) {
    if (!data || !len) return;
    pthread_mutex_lock(&g_lock);
    for (int i = 0; i < MAX_WAVES; i++) {
        if (g_wave[i].used && g_wave[i].hwo == hwo && g_wave[i].stream) {
            int rc = SDL_AudioStreamPut(g_wave[i].stream, data, (int)len);
            if (rc != 0)
                fprintf(stderr, "[audio] waveOut put hwo=%08x len=%u failed: %s\n",
                        hwo, len, SDL_GetError());
            break;
        }
    }
    pthread_mutex_unlock(&g_lock);
}

void wa1_audio_wave_reset(uint32_t hwo) {
    pthread_mutex_lock(&g_lock);
    for (int i = 0; i < MAX_WAVES; i++) {
        if (g_wave[i].used && g_wave[i].hwo == hwo && g_wave[i].stream) {
            SDL_AudioStreamClear(g_wave[i].stream);
            break;
        }
    }
    pthread_mutex_unlock(&g_lock);
}

void wa1_audio_wave_close(uint32_t hwo) {
    pthread_mutex_lock(&g_lock);
    for (int i = 0; i < MAX_WAVES; i++) {
        if (g_wave[i].used && g_wave[i].hwo == hwo) {
            if (g_wave[i].stream) SDL_FreeAudioStream(g_wave[i].stream);
            g_wave[i].used = 0;
            g_wave[i].hwo = 0;
            g_wave[i].stream = NULL;
            break;
        }
    }
    pthread_mutex_unlock(&g_lock);
}

void wa1_audio_cd_open(void) {
    wa1_audio_init();
    pthread_mutex_lock(&g_lock);
    cd_load_locked();
    pthread_mutex_unlock(&g_lock);
}

void wa1_audio_cd_play(uint32_t start_frame, uint32_t end_frame, int loop) {
    wa1_audio_init();
    pthread_mutex_lock(&g_lock);
    cd_load_locked();
    if (!g_cd_loaded) {
        pthread_mutex_unlock(&g_lock);
        return;
    }
    if (end_frame > g_cd_total) end_frame = g_cd_total;
    if (start_frame >= g_cd_total) start_frame = g_cd_total ? g_cd_total - 1 : 0;
    if (end_frame <= start_frame) end_frame = g_cd_total;
    g_cd_start = start_frame;
    g_cd_end = end_frame;
    g_cd_pos = start_frame;
    g_cd_playing = 1;
    g_cd_paused = 0;
    g_cd_loop = loop;
    fprintf(stderr, "[audio] CD play frames %u..%u (%.1f s) loop=%d\n",
            start_frame, end_frame, (double)(end_frame - start_frame) / OUT_RATE, loop);
    pthread_mutex_unlock(&g_lock);
}

void wa1_audio_cd_stop(void) {
    pthread_mutex_lock(&g_lock);
    g_cd_playing = 0;
    g_cd_paused = 0;
    pthread_mutex_unlock(&g_lock);
}

void wa1_audio_cd_pause(int pause) {
    pthread_mutex_lock(&g_lock);
    g_cd_paused = pause ? 1 : 0;
    pthread_mutex_unlock(&g_lock);
}

void wa1_audio_cd_seek(uint32_t frame) {
    pthread_mutex_lock(&g_lock);
    cd_load_locked();
    if (g_cd_loaded) {
        if (frame > g_cd_total) frame = g_cd_total;
        g_cd_pos = frame;
    }
    pthread_mutex_unlock(&g_lock);
}

int wa1_audio_cd_is_playing(void) {
    int r;
    pthread_mutex_lock(&g_lock);
    r = g_cd_playing && !g_cd_paused;
    pthread_mutex_unlock(&g_lock);
    return r;
}

uint32_t wa1_audio_cd_position(void) {
    uint32_t p;
    pthread_mutex_lock(&g_lock);
    p = g_cd_pos;
    pthread_mutex_unlock(&g_lock);
    return p;
}

uint32_t wa1_audio_cd_total_frames(void) {
    uint32_t n;
    pthread_mutex_lock(&g_lock);
    cd_load_locked();
    n = g_cd_total;
    pthread_mutex_unlock(&g_lock);
    return n;
}
