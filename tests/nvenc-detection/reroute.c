/* Exercise the real compatibility rerouter and the shared fallback route. */
#include "../../src/nvenc-compat.c"

#include <assert.h>
#include <stdio.h>

static const char *expected_id;
static unsigned int calls, migrations;

const char *obs_data_get_string(obs_data_t *data, const char *name)
{
	(void)data;
	assert(!strcmp(name, "preset2"));
	return "p4";
}

void obs_data_set_string(obs_data_t *data, const char *name, const char *value)
{
	(void)data;
	assert(!strcmp(name, "preset") && !strcmp(value, "p4"));
	migrations++;
}

bool obs_data_get_bool(obs_data_t *data, const char *name)
{
	(void)data;
	assert(!strcmp(name, "psycho_aq"));
	return true;
}

void obs_data_set_bool(obs_data_t *data, const char *name, bool value)
{
	(void)data;
	assert(!strcmp(name, "adaptive_quantization") && value);
}

bool obs_data_has_user_value(obs_data_t *data, const char *name)
{
	(void)data;
	assert(!strcmp(name, "gpu"));
	return false;
}

long long obs_data_get_int(obs_data_t *data, const char *name)
{
	(void)data;
	(void)name;
	assert(false);
	return 0;
}

void obs_data_set_int(obs_data_t *data, const char *name, long long value)
{
	(void)data;
	(void)name;
	(void)value;
	assert(false);
}

int num_encoder_devices(void)
{
	return 1;
}

void *obs_encoder_create_rerouted(obs_encoder_t *encoder, const char *id)
{
	assert(encoder && expected_id && !strcmp(id, expected_id));
	assert(strncmp(id, "nvenckepler_", 12) == 0);
	calls++;
	return (void *)1;
}

int main(void)
{
	obs_encoder_t *encoder = (void *)1;
	obs_data_t *settings = (void *)2;
	expected_id = "nvenckepler_h264_tex";
	assert(nvenc_reroute(CODEC_H264, settings, encoder, true));
	expected_id = "nvenckepler_h264_soft";
	assert(nvenc_reroute(CODEC_H264, settings, encoder, false));
	assert(nvenc_reroute_to_encoder(encoder, CODEC_H264, false));
	puts("PASS: H264 compatibility and texture fallback use plugin-owned IDs");

#if NVENCKEPLER_ENABLE_HEVC
	expected_id = "nvenckepler_hevc_tex";
	assert(nvenc_reroute(CODEC_HEVC, settings, encoder, true));
	expected_id = "nvenckepler_hevc_soft";
	assert(nvenc_reroute(CODEC_HEVC, settings, encoder, false));
	assert(nvenc_reroute_to_encoder(encoder, CODEC_HEVC, false));
	puts("PASS: HEVC compatibility and texture fallback use plugin-owned IDs");
#else
	assert(!nvenc_reroute_to_encoder(encoder, CODEC_HEVC, true));
	assert(!nvenc_reroute_to_encoder(encoder, CODEC_HEVC, false));
	puts("PASS: disabled HEVC cannot route into an official encoder");
#endif
	assert(!nvenc_reroute_to_encoder(encoder, (enum codec_type)999, false));
	assert(calls == (NVENCKEPLER_ENABLE_HEVC ? 6 : 3));
	assert(migrations == (NVENCKEPLER_ENABLE_HEVC ? 4 : 2));
	return 0;
}
