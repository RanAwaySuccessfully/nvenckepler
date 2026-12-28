#include "../../src/nvenc-cuda.c"
#include "mock-common.h"

static int depth, pushes, pops, destroys, registrations, copies, unregs;
static int fail_push, fail_register, fail_copy, fail_unregister, fail_create, fail_nv_register;
static int arrays, array_frees, nv_regs;
static bool pinned[3];
static uint8_t planes[3][64];

static CUresult CUDAAPI push(CUcontext ctx)
{
	assert(ctx);
	pushes++;
	if (fail_push) return (CUresult)1;
	depth++;
	return CUDA_SUCCESS;
}

static CUresult CUDAAPI pop(CUcontext *ctx)
{
	(void)ctx;
	assert(depth > 1); /* Sentinel context belonging to another encoder. */
	depth--; pops++;
	return CUDA_SUCCESS;
}

static CUresult CUDAAPI destroy(CUcontext ctx)
{
	assert(ctx); assert(depth == 1); destroys++;
	return CUDA_SUCCESS;
}

static int plane(void *p)
{
	for (int i = 0; i < 3; i++)
		if (p == planes[i]) return i;
	abort();
}

static CUresult CUDAAPI reg(void *p, size_t bytes, unsigned int flags)
{
	(void)flags; assert(bytes); assert(depth == 2);
	registrations++;
	if (registrations == fail_register) return (CUresult)1;
	assert(!pinned[plane(p)]); pinned[plane(p)] = true;
	return CUDA_SUCCESS;
}

static CUresult CUDAAPI unreg(void *p)
{
	assert(depth == 2); assert(pinned[plane(p)]);
	pinned[plane(p)] = false; unregs++;
	return unregs == fail_unregister ? (CUresult)1 : CUDA_SUCCESS;
}

static CUresult CUDAAPI copy(const CUDA_MEMCPY2D *m)
{
	assert(depth == 2); assert(pinned[plane((void *)m->srcHost)]);
	assert(m->WidthInBytes > 0 && m->Height > 0);
	return ++copies == fail_copy ? (CUresult)1 : CUDA_SUCCESS;
}

static CUresult CUDAAPI array_create(CUarray *out, const CUDA_ARRAY3D_DESCRIPTOR *desc)
{
	assert(depth == 2); assert(desc->Width);
	if (++arrays == fail_create) return (CUresult)1;
	*out = (CUarray)(uintptr_t)arrays;
	return CUDA_SUCCESS;
}

static CUresult CUDAAPI array_destroy(CUarray array)
{
	assert(depth == 2); assert(array); array_frees++;
	return CUDA_SUCCESS;
}

static NVENCSTATUS NVENCAPI nv_register(void *session, NV_ENC_REGISTER_RESOURCE *res)
{
	assert(session && depth == 2 && res->resourceToRegister);
	if (++nv_regs == fail_nv_register) return NV_ENC_ERR_GENERIC;
	res->registeredResource = res->resourceToRegister;
	return NV_ENC_SUCCESS;
}

static NVENCSTATUS NVENCAPI nv_unregister(void *session, NV_ENC_REGISTERED_PTR res)
{
	assert(session && depth == 2 && res);
	return NV_ENC_SUCCESS;
}

static CudaFunctions dispatch = {
	.cuCtxPushCurrent = push, .cuCtxPopCurrent = pop, .cuCtxDestroy = destroy,
	.cuMemHostRegister = reg, .cuMemHostUnregister = unreg, .cuMemcpy2D = copy,
	.cuArray3DCreate = array_create, .cuArrayDestroy = array_destroy,
};

CudaFunctions *cu = &dispatch;

bool cuda_error_check(struct nvenc_data *enc, CUresult res, const char *func, const char *call)
{
	(void)enc; (void)func; (void)call; return res == CUDA_SUCCESS;
}

bool nvenc_video_tex_active(const obs_encoder_t *encoder, enum video_format format)
{
	(void)encoder;
	(void)format;

	return false;
}

static void reset(void)
{
	depth = 1; pushes = pops = destroys = registrations = copies = unregs = 0;
	fail_push = fail_register = fail_copy = fail_unregister = fail_create = fail_nv_register = 0;
	arrays = array_frees = nv_regs = 0;
	memset(pinned, 0, sizeof(pinned));
}

static struct nvenc_data make_enc(void)
{
	struct nvenc_data enc = {0};
	enc.cx = 4; enc.cy = 4; enc.cu_ctx = (CUcontext)1; enc.session = (void *)1;
	enc.non_texture = true; enc.buf_count = 3; enc.in_format = VIDEO_FORMAT_NV12;
	return enc;
}

int main(void)
{
	nv.nvEncRegisterResource = nv_register;
	nv.nvEncUnregisterResource = nv_unregister;

	const NV_ENC_BUFFER_FORMAT formats[] = {
		NV_ENC_BUFFER_FORMAT_NV12, NV_ENC_BUFFER_FORMAT_YUV420_10BIT, NV_ENC_BUFFER_FORMAT_YUV444
	};

	struct encoder_frame frame = {0};

	for (int i = 0; i < 3; i++) { frame.data[i] = planes[i]; frame.linesize[i] = 8; }

	struct nv_cuda_surface surf = {.tex = (CUarray)1};

	for (int f = 0; f < 3; f++) {
		int count = f == 2 ? 3 : 2;

		struct nvenc_data enc = make_enc(); enc.surface_format = formats[f];

		reset(); assert(copy_frame(&enc, &frame, &surf));
		assert(depth == 1 && unregs == count && copies == count && pops == 1);
		printf("PASS: format %d successful copy and balanced cleanup\n", f);

		for (int i = 1; i <= count; i++) {
			reset(); fail_register = i;
			assert(!copy_frame(&enc, &frame, &surf));
			assert(depth == 1 && unregs == i - 1 && copies == 0 && pops == 1);
			printf("PASS: format %d registration failure at plane %d\n", f, i);

			reset(); fail_copy = i;
			assert(!copy_frame(&enc, &frame, &surf));
			assert(depth == 1 && unregs == count && copies == i && pops == 1);
			printf("PASS: format %d copy failure at plane %d\n", f, i);
		}

		reset(); fail_unregister = 1;
		assert(!copy_frame(&enc, &frame, &surf));
		assert(depth == 1 && unregs == count && pops == 1);
		printf("PASS: format %d unregister failure still cleans other planes\n", f);
	}

	reset(); struct nvenc_data enc = make_enc(); fail_push = 1;
	assert(!copy_frame(&enc, &frame, &surf));
	assert(depth == 1 && !pops && !registrations);
	puts("PASS: failed push never pops foreign context");

	for (int i = 1; i <= 3; i++) {
		reset(); enc = make_enc(); fail_nv_register = i;
		assert(!cuda_init_surfaces(&enc));
		assert(depth == 1 && enc.surfaces.num == (size_t)(i - 1) && array_frees == 1);

		cuda_free_surfaces(&enc); assert(depth == 1 && array_frees == i);
		cuda_ctx_free(&enc); assert(destroys == 1 && pops == 2);
		da_free(enc.surfaces);
		printf("PASS: NVENC registration failure at surface %d cleans every array\n", i);

		reset(); enc = make_enc(); fail_create = i;
		assert(!cuda_init_surfaces(&enc)); assert(depth == 1);

		cuda_free_surfaces(&enc); assert(array_frees == i - 1 && depth == 1);
		da_free(enc.surfaces);
		printf("PASS: CUDA array creation failure at surface %d\n", i);
	}

	reset(); enc = make_enc(); assert(cuda_init_surfaces(&enc));
	assert(depth == 1 && enc.surfaces.num == 3);

	cuda_free_surfaces(&enc); cuda_ctx_free(&enc);
	assert(depth == 1 && array_frees == 3 && pops == 2 && destroys == 1);

	da_free(enc.surfaces);
	puts("PASS: normal surface teardown preserves foreign context");

	reset(); enc = make_enc(); fail_push = 1;
	assert(!cuda_init_surfaces(&enc)); cuda_free_surfaces(&enc);
	assert(!pops && !arrays && depth == 1);
	puts("PASS: failed surface init/free push never pops foreign context");
	return 0;
}
