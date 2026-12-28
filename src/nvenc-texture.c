#ifndef _WIN32
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <dlfcn.h>
#endif

#include "nvenc-helpers.h"
#include <util/threading.h>

/* OBS 31.0 does not export the per-encoder query. Resolve optional symbols
 * without adding a hard import dependency on a newer libobs. */
typedef bool (*texture_query_fn)(const obs_encoder_t *, enum video_format);
typedef bool (*legacy_query_fn)(void);

static texture_query_fn encoder_query;
static legacy_query_fn nv12_query;
static legacy_query_fn p010_query;
static pthread_once_t texture_once = PTHREAD_ONCE_INIT;

#ifdef _WIN32
static FARPROC lookup_obs(const char *symbol)
{
	HMODULE module = GetModuleHandleA("obs.dll");
	return module ? GetProcAddress(module, symbol) : NULL;
}
#else
static void *lookup_obs(const char *symbol)
{
	return dlsym(RTLD_DEFAULT, symbol);
}
#endif

static void init_texture_query(void)
{
	encoder_query = (texture_query_fn)lookup_obs("obs_encoder_video_tex_active");
	if (encoder_query)
		return;

	/* Preserve the original canvas-wide behavior with older libobs. */
	nv12_query = (legacy_query_fn)lookup_obs("obs_nv12_tex_active");
	p010_query = (legacy_query_fn)lookup_obs("obs_p010_tex_active");
}

bool nvenc_video_tex_active(const obs_encoder_t *encoder, enum video_format format)
{
	pthread_once(&texture_once, init_texture_query);
	if (encoder_query)
		return encoder_query(encoder, format);

	if (format == VIDEO_FORMAT_NV12)
		return nv12_query && nv12_query();
	if (format == VIDEO_FORMAT_P010)
		return p010_query && p010_query();
	return false;
}
