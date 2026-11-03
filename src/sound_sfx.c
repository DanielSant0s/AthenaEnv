#include <string.h>
#include <kernel.h>
#include <stdlib.h>
#include <malloc.h>
#include <unistd.h>
#include <stdio.h>
#include <stdbool.h>
#include <macros.h>

#include <sound.h>

typedef struct {
	char magic[4];	//"APCM"
	unsigned char version;
	unsigned char channels;
	unsigned char loop;
	unsigned char reserved;
	unsigned int pitch;
	unsigned int samples;
} adpcm_header_t;

#define adpcm_header(snd) ((adpcm_header_t *)(snd->sound.buffer))

static bool adpcm_started = false;

#define sfx_channels_size 24

Sfx *sfx_channels[sfx_channels_size] = { NULL };

uint8_t sfx_channel_volumes[sfx_channels_size] = { [0 ... (sfx_channels_size-1)] = 100 };
uint8_t sfx_channel_pans[sfx_channels_size] = { 0 };

Sfx* sound_sfx_load(const char* path) {
    if(!adpcm_started) {
        audsrv_adpcm_init();
        adpcm_started = true;
    }

	FILE* adpcm;
	Sfx *snd;
	int size;
	u8* buffer;

	adpcm = fopen(path, "rb");
	if (!adpcm)
		return NULL;

	fseek(adpcm, 0, SEEK_END);
	size = ftell(adpcm);
	fseek(adpcm, 0, SEEK_SET);

	snd = malloc(sizeof(Sfx));
	if (!snd || size <= 16) {
		free(snd);
		fclose(adpcm);
		return NULL;
	}

	// audsrv_load_adpcm SIF-DMAs this buffer to the IOP straight from RAM
	// (sceSifSetDma, no cache writeback). Without the sync, the lines fread
	// left dirty in the 8 KB D-cache -- the sample's tail, with its end/loop
	// flags -- reach the SPU2 as stale bytes: noise, and voices stuck looping
	// garbage. PCSX2 doesn't model the D-cache. The DMA also wants qword
	// alignment and reads whole qwords.
	buffer = (u8*)memalign(64, (size + 63) & ~63);
	if (!buffer) {
		free(snd);
		fclose(adpcm);
		return NULL;
	}

	fread(buffer, 1, size, adpcm);
	fclose(adpcm);

	SyncDCache(buffer, buffer + ((size + 63) & ~63) - 1);

	// Fails when the SPU2 RAM is full (audsrv only appends); the voice would
	// otherwise play nothing, with a pitch read from garbage.
	if (audsrv_load_adpcm(&snd->sound, buffer, size) != AUDSRV_ERR_NOERROR) {
		free(buffer);
		free(snd);
		return NULL;
	}

    snd->sample_rate = (snd->sound.pitch * 48000) / 4096;
    snd->volume = 100;
    snd->pan = 0;

	return snd;
}

void sound_sfx_free(Sfx* snd) {
    // A voice may still be running this sample, and its SPU2 RAM can be
    // handed to the next upload: silence it, and forget the channel.
    for (int i = 0; i < sfx_channels_size; i++) {
        if (sfx_channels[i] == snd) {
            sound_sfx_channel_volume(i, 0, 0);
            sfx_channels[i] = NULL;
        }
    }

    // audsrv keys samples by this struct's EE address. Without the free, a
    // later Sfx malloc'd at the same address is taken as already loaded:
    // nothing is uploaded and the old sound plays.
    audsrv_free_adpcm(&snd->sound);

    free(snd->sound.buffer);
    snd->sound.buffer = NULL;
    free(snd);
}

int sound_sfx_play(int channel, Sfx *snd) {
    if (channel < 0) {
        channel = sound_sfx_find_channel();
    }

    if ((sfx_channel_volumes[channel] != snd->volume) || (sfx_channel_pans[channel] != snd->pan)) 
        sound_sfx_channel_volume(channel, snd->volume, snd->pan);

    audsrv_ch_play_adpcm(channel, &snd->sound);

    sfx_channels[channel] = snd;

    return channel;
}

void sound_sfx_channel_volume(int channel, int volume, int pan) {
    audsrv_adpcm_set_volume_and_pan(channel, volume, pan);

    sfx_channel_volumes[channel] = volume;
    sfx_channel_pans[channel] = pan;
}

static int sound_get_adpcm_duration(Sfx *snd) {
    return (int)(((uint64_t)adpcm_header(snd)->samples * 1000) / snd->sample_rate);
}

int sound_sfx_length(Sfx *snd) {
    return sound_get_adpcm_duration(snd);
}

bool sound_sfx_is_playing(Sfx *snd, int channel) {
    return (bool)audsrv_is_adpcm_playing(channel, &snd->sound);
}

int sound_sfx_find_channel() {
    for (int i = 0; i < sfx_channels_size; i++) {
        if (!sfx_channels[i])
            return i;

        if (!audsrv_is_adpcm_playing(i, &sfx_channels[i]->sound)) {
            sfx_channels[i] = NULL;
            return i;
        }
    }

    return -1;
}

inline float map_pitch_range(int value) {
    return (float)((clamp(value, -100, 100) + 100) / 100.0f);
}

inline int unmap_pitch_range(float value) {
    return clamp((int)((value * 100.0f) - 100), -100, 100);
}

int sound_sfx_get_pitch(Sfx *snd) {
    float mapped_pitch = ((float)snd->sound.pitch * 48000) / (snd->sample_rate * 4096);

    return unmap_pitch_range(mapped_pitch);
}

void sound_sfx_set_pitch(Sfx *snd, int pitch) {
    snd->sound.pitch = (snd->sample_rate * (4096 * map_pitch_range(pitch))) / 48000;
}
