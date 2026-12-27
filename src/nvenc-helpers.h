#pragma once

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

#include <obs-module.h>
#include <ffnvcodec/nvEncodeAPI.h>

/* Use a plugin-owned definition: libobs may export ENABLE_HEVC independently. */
#ifndef NVENCKEPLER_ENABLE_HEVC
#define NVENCKEPLER_ENABLE_HEVC 0
#endif

/* Stable, plugin-owned IDs; never route a Kepler encoder into OBS's NVENC. */
#define NVENCKEPLER_H264_TEX_ID "nvenckepler_h264_tex"
#define NVENCKEPLER_H264_SOFT_ID "nvenckepler_h264_soft"
#define NVENCKEPLER_HEVC_TEX_ID "nvenckepler_hevc_tex"
#define NVENCKEPLER_HEVC_SOFT_ID "nvenckepler_hevc_soft"

#define NVCODEC_CONFIGURED_VERSION ((NVENCAPI_MAJOR_VERSION << 4) | NVENCAPI_MINOR_VERSION)

#if NVENCAPI_MAJOR_VERSION > 12 || NVENCAPI_MINOR_VERSION >= 1
#define NVENC_12_1_OR_LATER
#endif

#if NVENCAPI_MAJOR_VERSION > 12 || NVENCAPI_MINOR_VERSION >= 2
#define NVENC_12_2_OR_LATER
#endif

enum codec_type {
	CODEC_H264,
	CODEC_HEVC,
};

/* All fallback and compatibility routes must stay inside this plugin. */
static inline void *nvenc_reroute_to_encoder(obs_encoder_t *encoder, enum codec_type codec, bool texture)
{
	switch (codec) {
	case CODEC_H264:
		return obs_encoder_create_rerouted(encoder,
						   texture ? NVENCKEPLER_H264_TEX_ID : NVENCKEPLER_H264_SOFT_ID);
	case CODEC_HEVC:
#if NVENCKEPLER_ENABLE_HEVC
		return obs_encoder_create_rerouted(encoder,
						   texture ? NVENCKEPLER_HEVC_TEX_ID : NVENCKEPLER_HEVC_SOFT_ID);
#else
		return NULL;
#endif
	}

	return NULL;
}

static const char *get_codec_name(enum codec_type type)
{
	switch (type) {
	case CODEC_H264:
		return "H264";
	case CODEC_HEVC:
		return "HEVC";
	}

	return "Unknown";
}

struct encoder_caps {
	int bframes;
	int bref_modes;
	int engines;

	int max_width;
	int max_height;

	/* These don't seem to work correctly, thanks NVIDIA. */
	int temporal_filter;
	int lookahead_level;

	bool dyn_bitrate;
	bool lookahead;
	bool lossless;
	bool temporal_aq;

	/* Yeah... */
	bool ten_bit;
	bool four_four_four;
};

typedef NVENCSTATUS(NVENCAPI *NV_CREATE_INSTANCE_FUNC)(NV_ENCODE_API_FUNCTION_LIST *);

extern NV_ENCODE_API_FUNCTION_LIST nv;
extern NV_CREATE_INSTANCE_FUNC nv_create_instance;

const char *nv_error_name(NVENCSTATUS err);

bool init_nvenc(obs_encoder_t *encoder);
bool nv_fail2(obs_encoder_t *encoder, void *session, const char *format, ...);
bool nv_failed2(obs_encoder_t *encoder, void *session, NVENCSTATUS err, const char *func, const char *call);

struct encoder_caps *get_encoder_caps(enum codec_type codec);
int num_encoder_devices(void);
bool is_codec_supported(enum codec_type codec);
bool has_broken_split_encoding(void);

/* Use per-encoder texture state when the running OBS exports it. */
bool nvenc_video_tex_active(const obs_encoder_t *encoder, enum video_format format);

void register_encoders(void);
/* Register unclaimed old IDs only after all modules have loaded. */
void register_compat_encoders(void);

#define nv_fail(encoder, format, ...) nv_fail2(encoder, enc->session, format, ##__VA_ARGS__)

#define nv_failed(encoder, err, func, call) nv_failed2(encoder, enc->session, err, func, call)
