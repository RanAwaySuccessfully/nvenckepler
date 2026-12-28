#include "../../src/nvenc.c"
#include "mock-common.h"

static bool alive, eos_fail;
static char events[64]; static size_t n;
static void event(char c) { assert(n + 1 < sizeof(events)); events[n++] = c; events[n] = 0; }

static NVENCSTATUS NVENCAPI encode(void *s, NV_ENC_PIC_PARAMS *p)
{
	assert(s && alive && p->encodePicFlags == NV_ENC_PIC_FLAG_EOS);
	event('E'); return eos_fail ? NV_ENC_ERR_GENERIC : NV_ENC_SUCCESS;
}

static NVENCSTATUS NVENCAPI lock(void *s, NV_ENC_LOCK_BITSTREAM *p)
{
	static uint8_t sample = 1;
	assert(s && alive); event('L'); p->bitstreamBufferPtr = &sample; p->bitstreamSizeInBytes = 1;
	return NV_ENC_SUCCESS;
}

static NVENCSTATUS NVENCAPI unlock(void *s, NV_ENC_OUTPUT_PTR ptr)
{
	assert(s && alive && ptr);
	event('U');
	return NV_ENC_SUCCESS;
}

static NVENCSTATUS NVENCAPI bitstream_free(void *s, NV_ENC_OUTPUT_PTR ptr)
{
	assert(s && alive && ptr);
	event('B');
	return NV_ENC_SUCCESS;
}

static NVENCSTATUS NVENCAPI session_free(void *s)
{
	assert(s && alive);
	event('D');
	alive = false;
	return NV_ENC_SUCCESS;
}

void cuda_free_surfaces(struct nvenc_data *enc)
{
	if (enc->surfaces.num)
	{
		assert(alive && enc->session);
		event('S');
	}
}

void cuda_opengl_free(struct nvenc_data *enc)
{
	assert(!alive && !enc->session);
	event('G');
}

void cuda_ctx_free(struct nvenc_data *enc)
{
	assert(!alive && !enc->session);
	event('C');
}

void obs_free_options(struct obs_options opts)
{
	(void)opts;
}

void obs_data_release(obs_data_t *data)
{
	(void)data;
}

static struct nvenc_data *make_enc(bool session, bool started)
{
	struct nvenc_data *enc = bzalloc(sizeof(*enc));
	n = 0; events[0] = 0; alive = session;
	enc->session = session ? (void *)1 : NULL;
	enc->encode_started = started;
	if (session) {
		struct nv_bitstream bs = {.ptr = (void *)1};
		struct nv_cuda_surface surf = {0};
		da_push_back(enc->bitstreams, &bs);
		da_push_back(enc->surfaces, &surf);
		enc->buf_count = 1; enc->buffers_queued = started ? 1 : 0;
	}
	return enc;
}

int main(void)
{
	nv.nvEncEncodePicture = encode;
	nv.nvEncLockBitstream = lock;
	nv.nvEncUnlockBitstream = unlock;
	nv.nvEncDestroyBitstreamBuffer = bitstream_free;
	nv.nvEncDestroyEncoder = session_free;
	nvenc_destroy(make_enc(true, true));
	assert(!strcmp(events, "ELUBSDGC"));
	puts("PASS: EOS/drain, bitstream and surface cleanup precede session destruction");
	eos_fail = true; nvenc_destroy(make_enc(true, true));
	assert(!strcmp(events, "EBSDGC"));
	puts("PASS: failed EOS does not attempt blocking drain");
	eos_fail = false; nvenc_destroy(make_enc(true, false));
	assert(!strcmp(events, "BSDGC"));
	puts("PASS: partial initialized session cleans resources without EOS");
	nvenc_destroy(make_enc(false, false));
	assert(!strcmp(events, "GC"));
	puts("PASS: failure before opening session safely destroys backend");
	return 0;
}
