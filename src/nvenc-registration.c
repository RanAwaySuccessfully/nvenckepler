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

void register_compat_encoders(void)
{
	if (is_codec_supported(CODEC_H264)) {
		obs_register_encoder(&compat_h264_nvenc_info);
		obs_register_encoder(&compat_h264_nvenc_soft_info);
#ifdef REGISTER_FFMPEG_IDS
		struct obs_encoder_info alias = compat_h264_nvenc_soft_info;
		alias.id = "ffmpeg_nvenc";
		obs_register_encoder(&alias);
#endif
	}
#if NVENCKEPLER_ENABLE_HEVC
	if (is_codec_supported(CODEC_HEVC)) {
		obs_register_encoder(&compat_hevc_nvenc_info);
		obs_register_encoder(&compat_hevc_nvenc_soft_info);
#ifdef REGISTER_FFMPEG_IDS
		struct obs_encoder_info alias = compat_hevc_nvenc_soft_info;
		alias.id = "ffmpeg_hevc_nvenc";
		obs_register_encoder(&alias);
#endif
	}
#endif
}
