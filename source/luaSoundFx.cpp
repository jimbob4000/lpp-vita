/*---------------------------------------------------------------------------------------------------------------------#
#----------------------------------------------------------------------------------------------------------------------#
#------  This File is Part Of : ---------------------------------------------------------------------------------------#
#------- _  -------------------  ______  _   --------------------------------------------------------------------------#
#------ | | ------------------- (_____ \| |  --------------------------------------------------------------------------#
#------ | | ---  _   _   ____   _____) )| |  ____  _   _   ____   ____   ----------------------------------------------#
#------ | | --- | | | | / _  |  |  ____/| | / _  || | | | / _  ) / ___)  ----------------------------------------------#
#------ | |_____| |_| |( ( | |  | |     | |( ( | || |_| |( (/ / | |  --------------------------------------------------#
#------ |_______)\____| \_||_|  |_|     |_| \_||_| \__  | \____)|_|  --------------------------------------------------#
#------------------------------------------------- (____/ -------------------------------------------------------------#
#------------------------   ______   _   ------------------------------------------------------------------------------#
#------------------------  (_____ \ | |  ------------------------------------------------------------------------------#
#------------------------   _____) )| | _   _   ___   -----------------------------------------------------------------#
#------------------------  |  ____/ | || | | | /___)  -----------------------------------------------------------------#
#------------------------  | |      | || |_| ||___ |  -----------------------------------------------------------------#
#------------------------  |_|      |_| \____|(___/   -----------------------------------------------------------------#
#----------------------------------------------------------------------------------------------------------------------#
#----------------------------------------------------------------------------------------------------------------------#
#- Licensed under the GPL License -------------------------------------------------------------------------------------#
#----------------------------------------------------------------------------------------------------------------------#
#- Copyright (c) Nanni <lpp.nanni@gmail.com> --------------------------------------------------------------------------#
#- Copyright (c) Rinnegatamante <rinnegatamante@gmail.com> ------------------------------------------------------------#
#----------------------------------------------------------------------------------------------------------------------#
#----------------------------------------------------------------------------------------------------------------------#
#- This file :---------------------------------------------------------------------------------------------------------#
#- Created for jimbob4000 by Claude by Anthropic to extend functionality for RetroFlow Launcher: ----------------------#
#- https://github.com/jimbob4000/RetroFlow-Launcher -------------------------------------------------------------------#
#---------------------------------------------------------------------------------------------------------------------*/

/*
 * Short sound effects (menu clicks) for RetroFlow.
 *
 *   id = Sound.openEffect(path)  -- decodes the whole file once to 48 kHz mono PCM
 *   Sound.playEffect(id)         -- non-blocking, no file I/O, no decoder start-up
 *
 * One VOICE port is opened once, set to mono once, and fed continuously
 * (silence when idle), so the hardware never sees a port start, stop, mode
 * change or volume reset per click. Up to FX_VOICES overlapping plays are mixed
 * with clamping; a play beyond that replaces the oldest voice.
 *
 * Sound.play/Sound.open are untouched; this is an additional path.
 */
#include <vitasdk.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "include/luaplayer.h"
#include "include/audiodec/audio_decoder.h"
#include "include/rftrace.h"

#define FX_GRAIN   256  // samples per output (5.3 ms at 48 kHz)
#define FX_MAX     8    // distinct effects
#define FX_VOICES  4    // overlapping plays
#define FX_QUEUE   16

struct fx_sound { char path[256]; int16_t *pcm; int samples; };
static fx_sound fx[FX_MAX];
static int fx_count = 0;

static volatile uint32_t q_head = 0, q_tail = 0;   // play requests: main -> fx thread
static uint8_t q_ids[FX_QUEUE];
static SceUID fx_thid = -1;
static volatile bool fx_exit = false;

static int fx_thread(SceSize, void *) {
	int port = sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_VOICE, FX_GRAIN, 48000, SCE_AUDIO_OUT_MODE_MONO);
	if (port < 0) { rft_log(RFT_FX_PORT, port, 0, 0); return sceKernelExitDeleteThread(0); }
	int vol[2] = {SCE_AUDIO_VOLUME_0DB, SCE_AUDIO_VOLUME_0DB};
	sceAudioOutSetVolume(port, (SceAudioOutChannelFlag)(SCE_AUDIO_VOLUME_FLAG_L_CH | SCE_AUDIO_VOLUME_FLAG_R_CH), vol);
	rft_log(RFT_FX_PORT, port, FX_GRAIN, 0);
	static int16_t bufs[2][FX_GRAIN];
	int cur = 0;
	int v_id[FX_VOICES], v_pos[FX_VOICES];
	uint32_t v_age[FX_VOICES], age = 0;
	for (int i = 0; i < FX_VOICES; i++) v_id[i] = -1;
	bool was_active = false;
	uint32_t last_ret = rft_now();
	while (!fx_exit) {
		// take new play requests
		uint32_t head = __atomic_load_n(&q_head, __ATOMIC_ACQUIRE);
		while (q_tail != head) {
			int id = q_ids[q_tail % FX_QUEUE];
			q_tail++;
			int slot = -1;
			for (int i = 0; i < FX_VOICES; i++) if (v_id[i] < 0) { slot = i; break; }
			if (slot < 0) { slot = 0; for (int i = 1; i < FX_VOICES; i++) if (v_age[i] < v_age[slot]) slot = i; }
			v_id[slot] = id; v_pos[slot] = 0; v_age[slot] = ++age;
		}
		// mix
		int16_t *out = bufs[cur]; cur ^= 1;
		int32_t mix[FX_GRAIN];
		memset(mix, 0, sizeof(mix));
		int active = 0;
		for (int v = 0; v < FX_VOICES; v++) {
			if (v_id[v] < 0) continue;
			fx_sound *s = &fx[v_id[v]];
			int n = s->samples - v_pos[v];
			if (n > FX_GRAIN) n = FX_GRAIN;
			const int16_t *src = s->pcm + v_pos[v];
			for (int i = 0; i < n; i++) mix[i] += src[i];
			v_pos[v] += n;
			if (n > 0) active++;
			if (v_pos[v] >= s->samples) v_id[v] = -1;
		}
		for (int i = 0; i < FX_GRAIN; i++) {
			int32_t x = mix[i];
			out[i] = (int16_t)(x > 32767 ? 32767 : (x < -32768 ? -32768 : x));
		}
		// a starved port while a click is sounding would be an audible gap
		// Output blocks until the port can take the next grain, so returns come
		// every 5.33 ms. A return-to-return gap well over one grain means the port
		// played silence in between (an audible gap if a click was sounding).
		uint32_t now = rft_now();
		if (was_active && now - last_ret > FX_GRAIN * 1000000 / 48000 * 3 / 2)
			rft_log(RFT_FX_UNDER, active, (int32_t)(now - last_ret), 0);
		was_active = active > 0;
		sceAudioOutOutput(port, out); // blocks ~5.3 ms: paces the thread
		last_ret = rft_now();
	}
	sceAudioOutOutput(port, NULL);
	sceAudioOutReleasePort(port);
	return sceKernelExitDeleteThread(0);
}

static int decode_all(const char *path, int16_t **pcm_out, int *samples_out) {
	FILE *f = fopen(path, "rb");
	if (!f) return -1;
	std::unique_ptr<AudioDecoder> dec = AudioDecoder::Create(f, "Effect");
	if (!dec) { fclose(f); return -2; }
	dec->Open(f);
	dec->SetLooping(false);
	dec->SetFormat(48000, AudioDecoder::Format::S16, 1);
	int rate, chns; AudioDecoder::Format fmt;
	dec->GetFormat(rate, fmt, chns);
	if (rate != 48000 || fmt != AudioDecoder::Format::S16 || chns < 1 || chns > 2) return -3;
	int cap = 48000, n = 0; // samples (mono)
	int16_t *pcm = (int16_t *)malloc(cap * 2);
	int16_t tmp[2048];
	while (!dec->IsFinished()) {
		int got = dec->Decode((uint8_t *)tmp, sizeof(tmp));
		if (got <= 0) break;
		int frames = got / 2 / chns;
		if (n + frames > cap) { cap = (n + frames) * 2; pcm = (int16_t *)realloc(pcm, cap * 2); }
		for (int i = 0; i < frames; i++)
			pcm[n + i] = chns == 1 ? tmp[i] : (int16_t)(((int32_t)tmp[2 * i] + tmp[2 * i + 1]) / 2);
		n += frames;
		if (n > 48000 * 5) break; // effects only: cap at 5 s
	}
	// trim trailing digital silence, keep 1 ms so the tail stays smooth
	while (n > 48 && pcm[n - 1] == 0) n--;
	*pcm_out = pcm; *samples_out = n;
	return 0;
}

static int lua_openeffect(lua_State *L) {
	const char *path = luaL_checkstring(L, 1);
	for (int i = 0; i < fx_count; i++)
		if (!strcmp(fx[i].path, path)) { lua_pushinteger(L, i); return 1; } // reuse across script restarts
	if (fx_count == FX_MAX) return luaL_error(L, "too many sound effects");
	int16_t *pcm; int samples;
	int r = decode_all(path, &pcm, &samples);
	if (r < 0) return luaL_error(L, "cannot decode sound effect (%d)", r);
	fx_sound *s = &fx[fx_count];
	strncpy(s->path, path, sizeof(s->path) - 1);
	s->pcm = pcm; s->samples = samples;
	rft_log(RFT_FX_OPEN, fx_count, samples, 0);
	if (fx_thid < 0) {
		fx_exit = false;
		fx_thid = sceKernelCreateThread("RF Effect Thread", fx_thread, 0x10000100, 0x10000, 0, 0, NULL);
		if (fx_thid >= 0) sceKernelStartThread(fx_thid, 0, NULL);
	}
	lua_pushinteger(L, fx_count++);
	return 1;
}

static int lua_playeffect(lua_State *L) {
	int id = luaL_checkinteger(L, 1);
	if (id < 0 || id >= fx_count || fx_thid < 0) return 0;
	uint32_t head = q_head;
	if (head - q_tail >= FX_QUEUE) return 0; // queue full: drop
	q_ids[head % FX_QUEUE] = (uint8_t)id;
	__atomic_store_n(&q_head, head + 1, __ATOMIC_RELEASE);
	rft_log(RFT_FX_PLAY, id, 0, 0);
	return 0;
}

void luaSoundFx_init(lua_State *L) {
	lua_getglobal(L, "Sound");
	lua_pushcfunction(L, lua_openeffect); lua_setfield(L, -2, "openEffect");
	lua_pushcfunction(L, lua_playeffect); lua_setfield(L, -2, "playEffect");
	lua_pop(L, 1);
}
