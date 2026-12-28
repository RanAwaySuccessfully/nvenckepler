#include "nvenc-helpers.h"

extern struct obs_encoder_info h264_nvenc_info;
extern struct obs_encoder_info h264_nvenc_soft_info;
extern struct obs_encoder_info compat_h264_nvenc_info;
extern struct obs_encoder_info compat_h264_nvenc_soft_info;
#if NVENCKEPLER_ENABLE_HEVC
extern struct obs_encoder_info hevc_nvenc_info;
extern struct obs_encoder_info hevc_nvenc_soft_info;
extern struct obs_encoder_info compat_hevc_nvenc_info;
extern struct obs_encoder_info compat_hevc_nvenc_soft_info;
#endif

void register_encoders(void)
{
	if (is_codec_supported(CODEC_H264)) {
		obs_register_encoder(&h264_nvenc_info);
		obs_register_encoder(&h264_nvenc_soft_info);
	}
#if NVENCKEPLER_ENABLE_HEVC
	if (is_codec_supported(CODEC_HEVC)) {
		obs_register_encoder(&hevc_nvenc_info);
		obs_register_encoder(&hevc_nvenc_soft_info);
	}
#endif
}

/* OBS permits registration in post_load. Check individual IDs instead of the
 * presence of a module: another encoder may have registered only one codec.
 */
static void register_legacy_id(const struct obs_encoder_info *info, const char *id)
{
	if (obs_get_encoder_codec(id)) {
		blog(LOG_INFO, "[nvenckepler] Leaving legacy encoder ID '%s' with its existing provider", id);
		return;
	}

	struct obs_encoder_info alias = *info;
	alias.id = id;
	alias.caps |= OBS_ENCODER_CAP_DEPRECATED;
	obs_register_encoder(&alias);
}

void register_compat_encoders(void)
{
	if (is_codec_supported(CODEC_H264)) {
		register_legacy_id(&h264_nvenc_info, "obs_nvenc_h264_tex");
		register_legacy_id(&h264_nvenc_soft_info, "obs_nvenc_h264_soft");
		register_legacy_id(&compat_h264_nvenc_info, "jim_nvenc");
		register_legacy_id(&compat_h264_nvenc_soft_info, "obs_nvenc_h264_cuda");
#ifdef REGISTER_FFMPEG_IDS
		register_legacy_id(&compat_h264_nvenc_soft_info, "ffmpeg_nvenc");
#endif
	}
#if NVENCKEPLER_ENABLE_HEVC
	if (is_codec_supported(CODEC_HEVC)) {
		register_legacy_id(&hevc_nvenc_info, "obs_nvenc_hevc_tex");
		register_legacy_id(&hevc_nvenc_soft_info, "obs_nvenc_hevc_soft");
		register_legacy_id(&compat_hevc_nvenc_info, "jim_hevc_nvenc");
		register_legacy_id(&compat_hevc_nvenc_soft_info, "obs_nvenc_hevc_cuda");
#ifdef REGISTER_FFMPEG_IDS
		register_legacy_id(&compat_hevc_nvenc_soft_info, "ffmpeg_hevc_nvenc");
#endif
	}
#endif
}
