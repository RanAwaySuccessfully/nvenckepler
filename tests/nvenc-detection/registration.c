/* Exercise registration and the actual module load/post-load entry points. */
#include "nvenc-helpers.h"
#include "obs-nvenc.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

#define ENCODER(symbol, identifier, format, flags) \
	struct obs_encoder_info symbol = {.id = identifier, .codec = format, .caps = flags}
ENCODER(h264_nvenc_info, NVENCKEPLER_H264_TEX_ID, "h264", OBS_ENCODER_CAP_PASS_TEXTURE);
ENCODER(h264_nvenc_soft_info, NVENCKEPLER_H264_SOFT_ID, "h264", OBS_ENCODER_CAP_INTERNAL);
ENCODER(compat_h264_nvenc_info, "jim_nvenc", "h264", OBS_ENCODER_CAP_DEPRECATED);
ENCODER(compat_h264_nvenc_soft_info, "obs_nvenc_h264_cuda", "h264", OBS_ENCODER_CAP_DEPRECATED);
#if NVENCKEPLER_ENABLE_HEVC
ENCODER(hevc_nvenc_info, NVENCKEPLER_HEVC_TEX_ID, "hevc", OBS_ENCODER_CAP_PASS_TEXTURE);
ENCODER(hevc_nvenc_soft_info, NVENCKEPLER_HEVC_SOFT_ID, "hevc", OBS_ENCODER_CAP_INTERNAL);
ENCODER(compat_hevc_nvenc_info, "jim_hevc_nvenc", "hevc", OBS_ENCODER_CAP_DEPRECATED);
ENCODER(compat_hevc_nvenc_soft_info, "obs_nvenc_hevc_cuda", "hevc", OBS_ENCODER_CAP_DEPRECATED);
#endif

static bool h264, hevc, native_registering;
static size_t registered;
static unsigned int loads, unloads;
static struct entry {
	struct obs_encoder_info info;
	bool native;
} entries[20];

static const char *const old_h264[] = {
	"obs_nvenc_h264_tex", "obs_nvenc_h264_soft", "jim_nvenc", "obs_nvenc_h264_cuda", "ffmpeg_nvenc",
};
static const char *const old_hevc[] = {
	"obs_nvenc_hevc_tex", "obs_nvenc_hevc_soft", "jim_hevc_nvenc", "obs_nvenc_hevc_cuda", "ffmpeg_hevc_nvenc",
};

static struct entry *find_id(const char *id)
{
	for (size_t i = 0; i < registered; i++)
		if (!strcmp(entries[i].info.id, id))
			return &entries[i];
	return NULL;
}

const char *obs_get_encoder_codec(const char *id)
{
	struct entry *entry = find_id(id);
	return entry ? entry->info.codec : NULL;
}

bool is_codec_supported(enum codec_type codec)
{
	return codec == CODEC_H264 ? h264 : hevc;
}

bool nvenc_supported(void)
{
	return h264 || (hevc && NVENCKEPLER_ENABLE_HEVC);
}

void obs_nvenc_load(void)
{
	loads++;
	register_encoders();
}

void obs_nvenc_unload(void)
{
	unloads++;
}

void obs_cuda_load(void) {}

void obs_cuda_unload(void) {}

void blog(int level, const char *format, ...)
{
	(void)level;
	(void)format;
}

void obs_register_encoder_s(const struct obs_encoder_info *info, size_t size)
{
	assert(size == sizeof(*info));
	assert(!find_id(info->id)); /* Neither load order may register a duplicate. */
	assert(registered < sizeof(entries) / sizeof(entries[0]));
	if (!native_registering)
		assert(!strcmp(info->codec, "h264") ? h264 : hevc && NVENCKEPLER_ENABLE_HEVC);
	entries[registered].info = *info;
	entries[registered++].native = native_registering;
}

static void native_load(const char *const *ids, size_t count, const char *codec)
{
	native_registering = true;
	for (size_t i = 0; i < count; i++) {
		struct obs_encoder_info info = {.id = ids[i], .codec = codec};
		obs_register_encoder(&info);
	}
	native_registering = false;
}

static void check_id(const char *id, bool exists, bool native, bool deprecated)
{
	struct entry *entry = find_id(id);
	assert((entry != NULL) == exists);
	if (entry) {
		assert(entry->native == native);
		assert(!!(entry->info.caps & OBS_ENCODER_CAP_DEPRECATED) == deprecated);
	}
}

static void check(bool h, bool e, size_t native_h, size_t native_e, bool native_first)
{
	h264 = h;
	hevc = e;
	registered = 0;
	loads = unloads = 0;
	bool enabled_hevc = e && NVENCKEPLER_ENABLE_HEVC;
	bool expected = h || enabled_hevc;

	if (native_first) {
		native_load(old_h264, native_h, "h264");
		native_load(old_hevc, native_e, "hevc");
	}
	assert(obs_module_load() == expected);
	assert(loads == (unsigned int)expected);
	assert(registered == (native_first ? native_h + native_e : 0) + 2 * (h + enabled_hevc));
	check_id(NVENCKEPLER_H264_TEX_ID, h, false, false);
	check_id(NVENCKEPLER_H264_SOFT_ID, h, false, false);
	check_id(NVENCKEPLER_HEVC_TEX_ID, enabled_hevc, false, false);
	check_id(NVENCKEPLER_HEVC_SOFT_ID, enabled_hevc, false, false);
	for (size_t i = 0; i < 5; i++) {
		check_id(old_h264[i], native_first && i < native_h, true, false);
		check_id(old_hevc[i], native_first && i < native_e, true, false);
	}
	if (!native_first) {
		native_load(old_h264, native_h, "h264");
		native_load(old_hevc, native_e, "hevc");
	}

	obs_module_post_load();
	size_t before = registered;
	obs_module_post_load(); /* Repeated callbacks must not register duplicates. */
	assert(registered == before);

	for (size_t i = 0; i < 5; i++) {
#ifdef REGISTER_FFMPEG_IDS
		bool alias_enabled = true;
#else
		bool alias_enabled = i < 4;
#endif
		bool native = i < native_h;
		bool alias = !native && h && alias_enabled;
		check_id(old_h264[i], native || alias, native, alias);
		native = i < native_e;
		alias = !native && enabled_hevc && alias_enabled;
		check_id(old_hevc[i], native || alias, native, alias);
	}

	struct entry *old = find_id(old_h264[0]);
	if (old && !old->native)
		assert(old->info.caps & OBS_ENCODER_CAP_PASS_TEXTURE);
	old = find_id(old_h264[1]);
	if (old && !old->native)
		assert(old->info.caps & OBS_ENCODER_CAP_INTERNAL);
	assert(!strcmp(h264_nvenc_info.id, NVENCKEPLER_H264_TEX_ID));
	assert(!strcmp(compat_h264_nvenc_soft_info.id, "obs_nvenc_h264_cuda"));
	obs_module_unload();
	assert(unloads == (unsigned int)expected);
	puts("PASS: codec-aware registration, native ownership and deferred legacy aliases");
}

int main(void)
{
	check(false, false, 0, 0, false);
	check(true, false, 0, 0, false);
	check(false, true, 0, 0, false);
	check(true, true, 0, 0, false);
	check(true, true, 5, 5, true);
	check(true, true, 5, 5, false);
	check(true, true, 5, 0, true);
	check(true, true, 0, 5, false);
	check(true, true, 1, 2, false);
	check(false, false, 5, 5, true);
	check(true, false, 5, 5, false);
	return 0;
}
