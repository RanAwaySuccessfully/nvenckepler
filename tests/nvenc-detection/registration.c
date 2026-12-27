/* Link the real registration unit with mock OBS and capability results. */
#include "nvenc-helpers.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

#define ENCODER(symbol, identifier, format) 	struct obs_encoder_info symbol = {.id = identifier, .codec = format}
ENCODER(h264_nvenc_info, "obs_nvenc_h264_tex", "h264");
ENCODER(h264_nvenc_soft_info, "obs_nvenc_h264_soft", "h264");
ENCODER(compat_h264_nvenc_info, "jim_nvenc", "h264");
ENCODER(compat_h264_nvenc_soft_info, "obs_nvenc_h264_cuda", "h264");
#if NVENCKEPLER_ENABLE_HEVC
ENCODER(hevc_nvenc_info, "obs_nvenc_hevc_tex", "hevc");
ENCODER(hevc_nvenc_soft_info, "obs_nvenc_hevc_soft", "hevc");
ENCODER(compat_hevc_nvenc_info, "jim_hevc_nvenc", "hevc");
ENCODER(compat_hevc_nvenc_soft_info, "obs_nvenc_hevc_cuda", "hevc");
#endif

static bool h264, hevc;
static const char *ids[10];
static size_t registered;

bool is_codec_supported(enum codec_type codec)
{
	return codec == CODEC_H264 ? h264 : hevc;
}

void obs_register_encoder_s(const struct obs_encoder_info *info, size_t size)
{
	assert(size == sizeof(*info));
	assert(!strcmp(info->codec, "h264") ? h264 : hevc && NVENCKEPLER_ENABLE_HEVC);
	assert(registered < sizeof(ids) / sizeof(ids[0]));
	for (size_t i = 0; i < registered; i++)
		assert(strcmp(ids[i], info->id));
	ids[registered++] = info->id;
}

static bool has_id(const char *id)
{
	for (size_t i = 0; i < registered; i++)
		if (!strcmp(ids[i], id))
			return true;
	return false;
}

static void check(bool h, bool e)
{
	h264 = h;
	hevc = e;
	registered = 0;
	register_encoders();
	register_compat_encoders();
	bool enabled_hevc = e && NVENCKEPLER_ENABLE_HEVC;
#ifdef REGISTER_FFMPEG_IDS
	const size_t per_codec = 5;
	assert(has_id("ffmpeg_nvenc") == h);
	assert(has_id("ffmpeg_hevc_nvenc") == enabled_hevc);
#else
	const size_t per_codec = 4;
	assert(!has_id("ffmpeg_nvenc") && !has_id("ffmpeg_hevc_nvenc"));
#endif
	assert(registered == per_codec * (h + enabled_hevc));
	assert(has_id("obs_nvenc_h264_tex") == h);
	assert(has_id("obs_nvenc_h264_soft") == h);
	assert(has_id("jim_nvenc") == h);
	assert(has_id("obs_nvenc_h264_cuda") == h);
	assert(has_id("obs_nvenc_hevc_tex") == enabled_hevc);
	assert(has_id("obs_nvenc_hevc_soft") == enabled_hevc);
	assert(has_id("jim_hevc_nvenc") == enabled_hevc);
	assert(has_id("obs_nvenc_hevc_cuda") == enabled_hevc);
	puts("PASS: runtime capability registration, including compatibility IDs");
}

int main(void)
{
	check(false, false);
	check(true, false);
	check(false, true);
	check(true, true);
	check(true, true); /* Repeat: optional aliases must not mutate the original IDs. */
	return 0;
}
