#include <obs-module.h>

#include "obs-nvenc.h"
#include "nvenc-helpers.h"

OBS_DECLARE_MODULE()
OBS_MODULE_USE_DEFAULT_LOCALE("nvenckepler", "en-US")

static bool module_loaded;

MODULE_EXPORT const char *obs_module_description(void)
{
	return "NVIDIA Encoder (NVENC) Plugin";
}

bool obs_module_load(void)
{
	if (!nvenc_supported()) {
		blog(LOG_INFO, "[nvenckepler] NVENC not supported");
		return false;
	}

	obs_nvenc_load();
	obs_cuda_load();
	module_loaded = true;

	return true;
}

void obs_module_post_load(void)
{
	if (module_loaded)
		register_compat_encoders();
}

void obs_module_unload(void)
{
	if (!module_loaded)
		return;
	module_loaded = false;
	obs_cuda_unload();
	obs_nvenc_unload();
}
