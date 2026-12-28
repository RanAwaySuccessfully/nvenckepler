/* Exercise the real adapter probe with mocked driver entry points. */
#define main nvenc_tester_main
#include "../../src/tester/tester.cpp"
#undef main

#include <cassert>

static bool fail_context;
static bool fail_session;
static bool unknown_codec;
static uint32_t driver_api_version;
static bool fail_driver_version;
static int contexts_destroyed, sessions_destroyed;

static CUresult CUDAAPI get_device(CUdevice *out, int idx)
{
	*out = idx;
	return CUDA_SUCCESS;
}

static CUresult CUDAAPI create_context(CUcontext *out, unsigned int, CUdevice)
{
	if (fail_context) {
		*out = reinterpret_cast<CUcontext>(1);
		return CUDA_ERROR_UNKNOWN;
	}
	*out = reinterpret_cast<CUcontext>(1);
	return CUDA_SUCCESS;
}

static CUresult CUDAAPI destroy_context(CUcontext ctx)
{
	assert(ctx);
	++contexts_destroyed;
	return CUDA_SUCCESS;
}

static CUresult CUDAAPI current_device(CUdevice *out)
{
	*out = 0;
	return CUDA_SUCCESS;
}

static CUresult CUDAAPI old_uuid(CUuuid *out, CUdevice)
{
	memset(out->bytes, 0xab, sizeof(out->bytes));
	return CUDA_SUCCESS;
}

static CUresult CUDAAPI pci_bus_id(char *out, int size, CUdevice)
{
	snprintf(out, size, "0000:01:00.0");
	return CUDA_SUCCESS;
}

static nvmlReturn_t nvml_handle(const char *id, nvmlDevice_t *out)
{
	assert(strcmp(id, "0000:01:00.0") == 0);
	*out = reinterpret_cast<nvmlDevice_t>(1);
	return NVML_SUCCESS;
}

static NVENCSTATUS NVENCAPI get_driver_version(uint32_t *out)
{
	if (fail_driver_version)
		return NV_ENC_ERR_GENERIC;
	*out = driver_api_version;
	return NV_ENC_SUCCESS;
}

static NVENCSTATUS NVENCAPI open_session(NV_ENC_OPEN_ENCODE_SESSION_EX_PARAMS *params, void **out)
{
	assert(params->apiVersion == NVENCAPI_VERSION);
	assert(params->version == NV_ENC_OPEN_ENCODE_SESSION_EX_PARAMS_VER);
	if (fail_session) {
		*out = reinterpret_cast<void *>(1);
		return NV_ENC_ERR_UNSUPPORTED_DEVICE;
	}
	*out = reinterpret_cast<void *>(1);
	return NV_ENC_SUCCESS;
}

static NVENCSTATUS NVENCAPI destroy_session(void *ptr)
{
	assert(ptr);
	++sessions_destroyed;
	return NV_ENC_SUCCESS;
}

static NVENCSTATUS NVENCAPI guid_count(void *, uint32_t *out)
{
	*out = 1;
	return NV_ENC_SUCCESS;
}

static NVENCSTATUS NVENCAPI guids(void *, GUID *out, uint32_t size, uint32_t *count)
{
	assert(size == 1);
	*out = unknown_codec ? GUID{} : NV_ENC_CODEC_H264_GUID;
	*count = 1;
	return NV_ENC_SUCCESS;
}

static NVENCSTATUS NVENCAPI get_caps(void *, GUID, NV_ENC_CAPS_PARAM *, int *out)
{
	*out = 2;
	return NV_ENC_SUCCESS;
}

int main()
{
	NvencFunctions nvenc_functions = {};
	nvenc_functions.NvEncodeAPIGetMaxSupportedVersion = get_driver_version;

	/* Driver 456.71 exports NVENC API 11.0; 471.41+ exports at least 11.1. */
	driver_api_version = (11 << 4);
	assert(check_nvenc_version(&nvenc_functions) == (NVENCAPI_MINOR_VERSION == 0));
	puts("PASS: driver API 11.0 accepted only by SDK 11.0");

	driver_api_version = (11 << 4) | 1;
	assert(check_nvenc_version(&nvenc_functions));
	puts("PASS: driver API 11.1 accepted by both SDK versions");

	driver_api_version = (10 << 4);
	assert(!check_nvenc_version(&nvenc_functions));
	puts("PASS: driver API below minimum rejected");

	fail_driver_version = true;
	assert(!check_nvenc_version(&nvenc_functions));
	puts("PASS: failed driver API query rejected");
	fail_driver_version = false;

	CudaFunctions cuda = {};
	cu = &cuda;
	cuda.cuDeviceGet = get_device;
	cuda.cuCtxCreate = create_context;
	cuda.cuCtxDestroy = destroy_context;
	cuda.cuCtxGetDevice = current_device;
	cuda.cuDeviceGetUuid = old_uuid;
	/* No UUID v2, PCI bus ID or NVML entry points. */
	nv.nvEncOpenEncodeSessionEx = open_session;
	nv.nvEncDestroyEncoder = destroy_session;
	nv.nvEncGetEncodeGUIDCount = guid_count;
	nv.nvEncGetEncodeGUIDs = guids;
	nv.nvEncGetEncodeCaps = get_caps;

	codec_caps_map caps;
	device_info info = {};
	assert(get_adapter_caps(0, caps, info, nullptr));
	assert(info.cuda_uuid == "abababababababababababababababab");
	assert(info.pci_id.empty());
	assert(caps["h264"]["codec_supported"] == 1);
	assert(caps["h264"]["bframes"] == 2);
	assert(contexts_destroyed == 1 && sessions_destroyed == 1);
	puts("PASS: legacy UUID and missing optional metadata");

	cuda.cuDeviceGetUuid = nullptr;
	info = {};
	assert(get_adapter_caps(0, caps, info, nullptr));
	assert(info.cuda_uuid.empty());
	assert(contexts_destroyed == 2 && sessions_destroyed == 2);
	puts("PASS: no UUID exports");

	fail_context = true;
	assert(!get_adapter_caps(0, caps, info, nullptr));
	assert(contexts_destroyed == 2 && sessions_destroyed == 2);
	puts("PASS: failed context is not destroyed");
	fail_context = false;

	fail_session = true;
	assert(!get_adapter_caps(0, caps, info, nullptr));
	assert(contexts_destroyed == 3 && sessions_destroyed == 2);
	puts("PASS: failed session is not destroyed");

	fail_session = false;
	unknown_codec = true;
	caps.clear();
	assert(!get_adapter_caps(0, caps, info, nullptr));
	assert(caps.empty());
	assert(contexts_destroyed == 4 && sessions_destroyed == 3);
	puts("PASS: unknown codec does not count as supported");

	unknown_codec = false;
	cuda.cuDeviceGetPCIBusId = pci_bus_id;
	NVML nvml{};
	nvml.getDeviceHandleByPCIBusId = nvml_handle;
	info = {};
	assert(get_adapter_caps(0, caps, info, &nvml));
	assert(info.pci_id == "0000:01:00.0");
	assert(info.name.empty() && info.nvml_uuid.empty());
	assert(contexts_destroyed == 5 && sessions_destroyed == 4);
	puts("PASS: partial NVML exports");
}
