#include "../../src/nvenc.c"
#include "../stability/mock-common.h"

static NVENCSTATUS count_result, list_result;
static uint32_t count, returned;
static GUID offered;
static unsigned int count_calls, list_calls, errors;

static NVENCSTATUS NVENCAPI guid_count(void *session, uint32_t *out)
{
	assert(session);
	count_calls++;
	*out = count;
	return count_result;
}

static NVENCSTATUS NVENCAPI guid_list(void *session, GUID *guids, uint32_t capacity, uint32_t *out)
{
	assert(session && capacity == count && capacity);
	list_calls++;
	guids[0] = offered;
	*out = returned;
	return list_result;
}

bool nv_fail2(obs_encoder_t *encoder, void *session, const char *format, ...)
{
	(void)encoder;
	(void)session;
	(void)format;
	errors++;
	return true;
}

int main(void)
{
	nv.nvEncGetEncodeGUIDCount = guid_count;
	nv.nvEncGetEncodeGUIDs = guid_list;
	struct nvenc_data enc = {.session = (void *)1, .codec = CODEC_HEVC, .codec_guid = NV_ENC_CODEC_HEVC_GUID};
	count = returned = 1;
	offered = NV_ENC_CODEC_HEVC_GUID;
	assert(session_supports_codec(&enc));
	puts("PASS: HEVC supported by the selected session");

	offered = NV_ENC_CODEC_H264_GUID;
	assert(!session_supports_codec(&enc) && errors == 1);
	puts("PASS: HEVC rejected on H264-only selected GPU");
	enc.codec = CODEC_H264;
	enc.codec_guid = NV_ENC_CODEC_H264_GUID;
	assert(session_supports_codec(&enc));
	puts("PASS: H264 accepted on H264-only selected GPU");

	unsigned int before = list_calls;
	count_result = NV_ENC_ERR_GENERIC;
	assert(!session_supports_codec(&enc) && list_calls == before);
	puts("PASS: GUID count failure aborts before list query");
	count_result = NV_ENC_SUCCESS;
	count = 0;
	assert(!session_supports_codec(&enc) && list_calls == before);
	puts("PASS: empty GUID list rejected");

	count = 1;
	list_result = NV_ENC_ERR_GENERIC;
	assert(!session_supports_codec(&enc));
	puts("PASS: failed GUID enumeration rejected");
	list_result = NV_ENC_SUCCESS;
	returned = 2;
	assert(!session_supports_codec(&enc));
	puts("PASS: out-of-bounds returned GUID count rejected");
	returned = 0;
	assert(!session_supports_codec(&enc));
	puts("PASS: empty returned GUID list rejected");
	assert(count_calls == 8);
	return 0;
}
