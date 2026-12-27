#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stddef.h>
#include <ffnvcodec/nvEncodeAPI.h>

typedef int32_t HRESULT;
#define S_OK ((HRESULT)0)
#define E_FAIL ((HRESULT)0x80004005u)
#define WAIT_TIMEOUT ((HRESULT)258)
#define WAIT_ABANDONED ((HRESULT)128)
#define INFINITE UINT32_MAX
#define GS_INVALID_HANDLE UINT32_MAX

typedef struct IDXGIKeyedMutex IDXGIKeyedMutex;
typedef struct ID3D11DeviceContext ID3D11DeviceContext;
typedef struct ID3D11Texture2D { int dummy; } ID3D11Texture2D;
typedef ID3D11Texture2D ID3D11Resource;
struct IDXGIKeyedMutex {
	struct {
		HRESULT (*AcquireSync)(IDXGIKeyedMutex *, uint64_t, uint32_t);
		HRESULT (*ReleaseSync)(IDXGIKeyedMutex *, uint64_t);
	} *lpVtbl;
};

struct ID3D11DeviceContext {
	struct {
		void (*CopyResource)(ID3D11DeviceContext *, ID3D11Resource *, ID3D11Resource *);
	} *lpVtbl;
};

struct encoder_texture { uint32_t handle; };
struct encoder_packet { int unused; };
struct nv_texture { void *res; ID3D11Texture2D *tex; void *mapped_res; };
struct nv_bitstream { void *ptr; };

struct nvenc_data {
	ID3D11DeviceContext *context;
	struct { struct nv_bitstream *array; } bitstreams;
	struct { struct nv_texture *array; } textures;
	size_t next_bitstream;
	void *session;
	int dts_list;
};

static int acquired, copied, released, mapped, encoded, logs, queued;
static HRESULT acquire_result, release_result;
static bool fail_handle, fail_map;
static uint64_t release_key;
static ID3D11Texture2D input_tex, output_tex;
static IDXGIKeyedMutex mutex;
static ID3D11DeviceContext context;

#define error(...) ((void)++logs)
#define error_hr(msg) ((void)++logs)
#define NV_FAILED(call) ((call) != NV_ENC_SUCCESS)

static ID3D11Texture2D *get_tex_from_handle(struct nvenc_data *enc, uint32_t handle, IDXGIKeyedMutex **out)
{
	(void)enc; (void)handle; *out = &mutex;
	return fail_handle ? NULL : &input_tex;
}

static HRESULT acquire(IDXGIKeyedMutex *km, uint64_t key, uint32_t timeout)
{
	assert(km == &mutex && key == 7 && timeout == INFINITE);
	acquired++; return acquire_result;
}

static HRESULT release(IDXGIKeyedMutex *km, uint64_t key)
{
	assert(km == &mutex && copied == 1);
	released++; release_key = key; return release_result;
}

static void copy(ID3D11DeviceContext *ctx, ID3D11Resource *dst, ID3D11Resource *src)
{
	assert(ctx == &context && acquired && acquire_result == S_OK);
	assert(dst == &output_tex && src == &input_tex); copied++;
}

static NVENCSTATUS NVENCAPI map(void *s, NV_ENC_MAP_INPUT_RESOURCE *m)
{
	assert(s && released && release_result == S_OK);
	mapped++;
	if (fail_map) return NV_ENC_ERR_GENERIC;
	m->mappedResource = (void *)3; return NV_ENC_SUCCESS;
}

static NV_ENCODE_API_FUNCTION_LIST nv = {.nvEncMapInputResource = map};

static bool nvenc_encode_base(struct nvenc_data *enc, struct nv_bitstream *bs,
	void *pic, int64_t pts, struct encoder_packet *packet, bool *received)
{
	(void)enc; (void)bs; (void)packet; (void)received;
	assert(pic == (void *)3 && pts == 23 && mapped);
	encoded++;
	queued++; /* Mirrors acceptance in the common encoder, tested separately. */
	return true;
}

#include "d3d11-callback.inc"

static void reset(void)
{
	acquired = copied = released = mapped = encoded = logs = queued = 0;
	acquire_result = release_result = S_OK; fail_handle = fail_map = false;
}

int main(void)
{
	static __typeof__(*mutex.lpVtbl) mt = {acquire, release};
	static __typeof__(*context.lpVtbl) ct = {copy};

	mutex.lpVtbl = &mt; context.lpVtbl = &ct;

	struct nv_texture tex = {.res = (void *)1, .tex = &output_tex};
	struct nv_bitstream bs = {0};
	struct nvenc_data enc = {.context = &context, .bitstreams = {&bs}, .textures = {&tex}, .session = (void *)1};
	struct encoder_texture in = {.handle = 42};
	struct encoder_packet packet = {0}; bool received = false; uint64_t key;

	HRESULT errors[] = {E_FAIL, WAIT_TIMEOUT, WAIT_ABANDONED};

	for (size_t i = 0; i < sizeof(errors)/sizeof(errors[0]); i++) {
		reset(); key = 8; acquire_result = errors[i];
		assert(!d3d11_encode(&enc, &in, 23, 7, &key, &packet, &received));
		assert(acquired == 1 && !copied && !released && !mapped && !encoded && !queued && key == 7 && logs);
		printf("PASS: AcquireSync rejects status 0x%x without touching texture\n", (unsigned)errors[i]);
	}

	reset(); key = 8; release_result = E_FAIL;
	assert(!d3d11_encode(&enc, &in, 23, 7, &key, &packet, &received));
	assert(copied == 1 && released == 1 && !mapped && !encoded && !queued && key == 7 && logs);
	puts("PASS: ReleaseSync failure aborts without NVENC submission");

	reset(); key = 8; fail_map = true;
	assert(!d3d11_encode(&enc, &in, 23, 7, &key, &packet, &received));
	assert(mapped == 1 && !encoded && !queued && key == 8);
	puts("PASS: map failure retains confirmed handoff key, no timestamp");

	reset(); key = 8; fail_handle = true;
	assert(!d3d11_encode(&enc, &in, 23, 7, &key, &packet, &received));
	assert(!acquired && key == 7 && !queued);
	puts("PASS: missing shared texture leaves original key");

	reset(); key = 8; in.handle = GS_INVALID_HANDLE;
	assert(!d3d11_encode(&enc, &in, 23, 7, &key, &packet, &received));
	assert(!acquired && key == 7);
	puts("PASS: invalid shared handle leaves original key");

	reset(); key = 8; in.handle = 42;
	assert(d3d11_encode(&enc, &in, 23, 7, &key, &packet, &received));
	assert(acquired == 1 && copied == 1 && released == 1 && mapped == 1 && encoded == 1 && queued == 1);
	assert(key == 8 && release_key == 8 && !logs);
	puts("PASS: normal D3D11 path preserves handoff and submits one frame");
	return 0;
}
