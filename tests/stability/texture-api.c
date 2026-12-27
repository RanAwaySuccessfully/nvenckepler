/* Test real dlsym resolution with exported fake OBS functions. Each case runs
 * in a separate executable to exercise the once-initialized resolver. */
#include "../../src/nvenc-helpers.h"
#include <assert.h>
#include <stdio.h>

#if TEST_LEGACY
bool obs_nv12_tex_active(void) { return true; }
bool obs_p010_tex_active(void) { return false; }
#endif

#if TEST_MODERN
bool obs_encoder_video_tex_active(const obs_encoder_t *encoder, enum video_format format)
{
	assert(encoder == (obs_encoder_t *)1 || encoder == (obs_encoder_t *)2);
	return encoder == (obs_encoder_t *)1 ? format == VIDEO_FORMAT_P010 : format == VIDEO_FORMAT_NV12;
}
#endif

int main(void)
{
	const obs_encoder_t *a = (obs_encoder_t *)1, *b = (obs_encoder_t *)2;
#if TEST_MODERN
	assert(nvenc_video_tex_active(a, VIDEO_FORMAT_P010));
	assert(!nvenc_video_tex_active(a, VIDEO_FORMAT_NV12));
	assert(nvenc_video_tex_active(b, VIDEO_FORMAT_NV12));
	assert(!nvenc_video_tex_active(b, VIDEO_FORMAT_P010));
	puts("PASS: modern exported API takes precedence over legacy and uses each encoder");
#elif TEST_LEGACY
	assert(nvenc_video_tex_active(a, VIDEO_FORMAT_NV12));
	assert(nvenc_video_tex_active(b, VIDEO_FORMAT_NV12));
	assert(!nvenc_video_tex_active(a, VIDEO_FORMAT_P010));
	puts("PASS: OBS without modern symbol preserves legacy canvas queries");
#else
	assert(!nvenc_video_tex_active(a, VIDEO_FORMAT_NV12));
	assert(!nvenc_video_tex_active(b, VIDEO_FORMAT_P010));
	puts("PASS: missing optional texture symbols safely select non-texture path");
#endif
	assert(!nvenc_video_tex_active(a, VIDEO_FORMAT_I444));
	return 0;
}
