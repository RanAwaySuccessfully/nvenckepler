#include "../../src/nvenc.c"
#include "mock-common.h"

#include <strings.h>
int astrcmpi(const char *a, const char *b) { return strcasecmp(a, b); }
static int64_t requested_bitrate = 6000, requested_max = 9000;
static uint32_t expected_avg, expected_max, expected_vbv;
static int updates;
static bool reject_update;
static struct nvenc_data *active;
static NVENCSTATUS picture_result;
static unsigned int pictures;
static bool output_ready;

long long obs_data_get_int(obs_data_t *data, const char *name)
{
	(void)data;
	return !strcmp(name, "bitrate") ? requested_bitrate : requested_max;
}
static NVENCSTATUS NVENCAPI reconfigure(void *session, NV_ENC_RECONFIGURE_PARAMS *p)
{
	assert(session && p->version == NV_ENC_RECONFIGURE_PARAMS_VER);
	assert(p->reInitEncodeParams.encodeConfig != &active->config);
	assert(p->reInitEncodeParams.encodeConfig->rcParams.averageBitRate == expected_avg);
	assert(p->reInitEncodeParams.encodeConfig->rcParams.maxBitRate == expected_max);
	assert(p->reInitEncodeParams.encodeConfig->rcParams.vbvBufferSize == expected_vbv);
	assert(p->resetEncoder && p->forceIDR);
	updates++;
	return reject_update ? NV_ENC_ERR_GENERIC : NV_ENC_SUCCESS;
}
bool obs_p010_tex_active(void) { return false; }
bool obs_encoder_has_roi(const obs_encoder_t *e) { (void)e; return false; }
uint32_t obs_encoder_get_roi_increment(const obs_encoder_t *e) { (void)e; return 0; }
void obs_encoder_enum_roi(obs_encoder_t *e, void (*cb)(void *, struct obs_encoder_roi *), void *p)
{ (void)e; (void)cb; (void)p; assert(0); }
static NVENCSTATUS NVENCAPI encode(void *session, NV_ENC_PIC_PARAMS *p)
{
	assert(session && p->inputBuffer && p->outputBitstream);
	pictures++;
	return picture_result;
}
static NVENCSTATUS NVENCAPI lock(void *session, NV_ENC_LOCK_BITSTREAM *p)
{
	static uint8_t sample = 0x42;
	assert(session && output_ready);
	p->bitstreamBufferPtr = &sample; p->bitstreamSizeInBytes = 1;
	p->outputTimeStamp = 20; p->pictureType = NV_ENC_PIC_TYPE_IDR;
	return NV_ENC_SUCCESS;
}
static NVENCSTATUS NVENCAPI unlock(void *session, NV_ENC_OUTPUT_PTR ptr)
{ assert(session && ptr); return NV_ENC_SUCCESS; }

int main(void)
{
	nv.nvEncReconfigureEncoder = reconfigure;
	struct nvenc_data enc = {0};
	active = &enc; enc.session = (void *)1; enc.params.encodeConfig = &enc.config;
	enc.can_change_bitrate = true;
	enc.config.rcParams.rateControlMode = NV_ENC_PARAMS_RC_VBR;
	enc.props.rate_control = "CQVBR"; expected_max = 9000000;
	assert(nvenc_update(&enc, NULL));
	assert(updates == 1 && enc.config.rcParams.averageBitRate == 0 && enc.config.rcParams.vbvBufferSize == 0);
	assert(enc.config.rcParams.maxBitRate == expected_max && enc.props.bitrate == 6000);
	puts("PASS: CQVBR retains zero average bitrate and VBV");
	enc.config.rcParams.averageBitRate = expected_avg = 123456;
	enc.config.rcParams.vbvBufferSize = expected_vbv = 234567;
	assert(nvenc_update(&enc, NULL)); assert(enc.config.rcParams.averageBitRate == expected_avg);
	puts("PASS: CQVBR preserves explicit advanced average/VBV overrides");
	enc.props.rate_control = "VBR"; expected_avg = 6000000;
	assert(nvenc_update(&enc, NULL)); assert(enc.config.rcParams.averageBitRate == expected_avg);
	puts("PASS: ordinary VBR still updates average and maximum bitrate");
	enc.props.rate_control = "CBR"; enc.config.rcParams.rateControlMode = NV_ENC_PARAMS_RC_CBR;
	expected_max = expected_avg;
	assert(nvenc_update(&enc, NULL)); assert(enc.config.rcParams.maxBitRate == expected_avg);
	puts("PASS: CBR still updates both bitrate fields");
	NV_ENC_CONFIG before = enc.config;
	reject_update = true; requested_bitrate = 7000; requested_max = 11000; expected_avg = expected_max = 7000000;
	assert(!nvenc_update(&enc, NULL));
	assert(!memcmp(&before, &enc.config, sizeof(before)) && enc.props.bitrate == 6000 && enc.props.max_bitrate == 9000);
	assert(enc.params.encodeConfig == &enc.config);
	puts("PASS: rejected reconfigure preserves all cached live values");
	enc.can_change_bitrate = false; int calls = updates;
	assert(nvenc_update(&enc, NULL) && updates == calls);
	puts("PASS: CQP or unsupported dynamic bitrate avoids driver update");

	nv.nvEncEncodePicture = encode; nv.nvEncLockBitstream = lock; nv.nvEncUnlockBitstream = unlock;
	enc = (struct nvenc_data){0};
	enc.session = (void *)1; enc.non_texture = true; enc.buf_count = 3; enc.output_delay = 2;
	enc.surface_format = NV_ENC_BUFFER_FORMAT_NV12; enc.cx = enc.cy = 16;
	struct nv_bitstream bs = {.ptr = (void *)2};
	struct nv_cuda_surface surf = {0};
	for (int i = 0; i < 3; i++) { da_push_back(enc.bitstreams, &bs); da_push_back(enc.surfaces, &surf); }
	struct encoder_packet pkt = {.timebase_num = 1}; bool received = false;
	picture_result = NV_ENC_ERR_GENERIC;
	assert(!nvenc_encode_base(&enc, &bs, (void *)3, 5, &pkt, &received));
	assert(!enc.dts_list.size && !enc.buffers_queued && !enc.next_bitstream && !enc.encode_started);
	puts("PASS: rejected input does not enqueue DTS or advance buffer");
	picture_result = NV_ENC_ERR_NEED_MORE_INPUT;
	assert(nvenc_encode_base(&enc, &bs, (void *)3, 10, &pkt, &received));
	assert(!received && enc.dts_list.size == sizeof(int64_t) && enc.buffers_queued == 1 && enc.next_bitstream == 1);
	puts("PASS: NEED_MORE_INPUT enqueues exactly one timestamp");
	picture_result = NV_ENC_SUCCESS; output_ready = true;
	assert(nvenc_encode_base(&enc, &bs, (void *)3, 20, &pkt, &received));
	assert(received && pkt.dts == 10 && pkt.pts == 20 && enc.dts_list.size == sizeof(int64_t));
	assert(enc.buffers_queued == 1 && enc.next_bitstream == 2 && pictures == 3);
	puts("PASS: accepted input and output retain FIFO DTS order");
	deque_free(&enc.dts_list); da_free(enc.bitstreams); da_free(enc.surfaces); da_free(enc.packet_data);
	return 0;
}
