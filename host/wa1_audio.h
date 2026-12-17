#ifndef WA1_AUDIO_H
#define WA1_AUDIO_H

#include <stdint.h>

/* One SDL2 mixer for the game's MCI CD audio and waveOut PCM streams.
 * Output is fixed 44.1 kHz, signed 16-bit, stereo. */

void wa1_audio_init(void);

void wa1_audio_wave_open(uint32_t hwo, uint32_t tag, uint32_t channels,
                         uint32_t rate, uint32_t bits);
void wa1_audio_wave_write(uint32_t hwo, const void *data, uint32_t len);
void wa1_audio_wave_reset(uint32_t hwo);
void wa1_audio_wave_close(uint32_t hwo);

void wa1_audio_cd_open(void);
void wa1_audio_cd_play(uint32_t start_frame, uint32_t end_frame, int loop);
void wa1_audio_cd_stop(void);
void wa1_audio_cd_pause(int pause);
void wa1_audio_cd_seek(uint32_t frame);
int wa1_audio_cd_is_playing(void);
uint32_t wa1_audio_cd_position(void);
uint32_t wa1_audio_cd_total_frames(void);

#endif
