/* Linux regression harness. Uses real OBS pipe/config/string implementations. */
#include "obs-nvenc.h"
#include "nvenc-helpers.h"

#include <assert.h>
#include <stdlib.h>
#include <unistd.h>

static const char *module_path;

obs_module_t *obs_current_module(void)
{
	return NULL;
}

const char *obs_get_module_binary_path(obs_module_t *module)
{
	UNUSED_PARAMETER(module);
	return module_path;
}

/* Force the library-presence gate open so the actual probe is exercised. */
void *os_dlopen(const char *path)
{
	UNUSED_PARAMETER(path);
	return (void *)1;
}

bool os_file_exists(const char *path)
{
	return access(path, F_OK) == 0;
}

void profile_start(const char *name)
{
	UNUSED_PARAMETER(name);
}

void profile_end(const char *name)
{
	UNUSED_PARAMETER(name);
}

void os_breakpoint(void)
{
	abort();
}

int main(int argc, char **argv)
{
	assert(argc == 3 || argc == 5 || argc == 6);
	module_path = strcmp(argv[1], "-") ? argv[1] : NULL;
	bool expected = atoi(argv[2]) != 0;
	assert(nvenc_supported() == expected);
	if (expected) {
		assert(num_encoder_devices() == 1);
		bool h264 = argc == 3 || atoi(argv[3]) != 0;
		bool hevc = argc >= 5 && atoi(argv[4]) != 0;
		assert(is_codec_supported(CODEC_H264) == h264);
		assert(is_codec_supported(CODEC_HEVC) == hevc);
		if (h264)
			assert(get_encoder_caps(CODEC_H264)->bframes == 2);
		if (argc == 6) {
			module_path = argv[5];
			assert(!nvenc_supported());
			assert(!is_codec_supported(CODEC_H264));
			assert(!is_codec_supported(CODEC_HEVC));
			assert(num_encoder_devices() == 0);
			assert(get_encoder_caps(CODEC_H264)->bframes == 0);
		}
	} else {
		assert(!is_codec_supported(CODEC_H264));
		assert(!is_codec_supported(CODEC_HEVC));
		assert(num_encoder_devices() == 0);
	}
	return 0;
}
