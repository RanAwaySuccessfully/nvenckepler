/* Exercise the actual encoder initialization helpers with a mocked driver. */
#include "../../src/nvenc.c"

#include <assert.h>
#include <stdio.h>

NV_ENCODE_API_FUNCTION_LIST nv = {NV_ENCODE_API_FUNCTION_LIST_VER};

static int lookahead_cap;
static int temporal_aq_cap;
static bool query_fails;
static bool skip_failed_output;
static bool custom_depth;
static unsigned int query_count;
static unsigned int warnings;

static NVENCSTATUS NVENCAPI get_cap(void *session, GUID codec, NV_ENC_CAPS_PARAM *param, int *value)
{
	UNUSED_PARAMETER(codec);
	assert(session);
	assert(param->version == NV_ENC_CAPS_PARAM_VER);
	query_count++;

	if (query_fails) {
		/* A driver may return an error without writing the output, or
		 * leave an unusable value in it. Neither is a valid capability. */
		if (!skip_failed_output)
			*value = 99;
		return NV_ENC_ERR_UNSUPPORTED_PARAM;
	}

	switch (param->capsToQuery) {
	case NV_ENC_CAPS_SUPPORT_LOOKAHEAD:
		*value = lookahead_cap;
		break;
	case NV_ENC_CAPS_SUPPORT_TEMPORAL_AQ:
		*value = temporal_aq_cap;
		break;
	default:
		*value = 4;
		break;
	}
	return NV_ENC_SUCCESS;
}

const char *obs_encoder_get_name(const obs_encoder_t *encoder)
{
	UNUSED_PARAMETER(encoder);
	return "runtime-options-test";
}

void blog(int level, const char *format, ...)
{
	UNUSED_PARAMETER(format);
	if (level == LOG_WARNING)
		warnings++;
}

bool get_user_arg_int(struct nvenc_data *enc, const char *name, int *val)
{
	UNUSED_PARAMETER(enc);
	assert(strcmp(name, "lookaheadDepth") == 0);
	if (!custom_depth)
		return false;
	*val = 12;
	return true;
}

static struct nvenc_data preset_options(void)
{
	struct nvenc_data enc = {0};
	enc.session = (void *)1;
	enc.config.frameIntervalP = 3;
	enc.config.rcParams.enableLookahead = 1;
	enc.config.rcParams.lookaheadDepth = 8;
	enc.config.rcParams.enableAQ = 1;
	enc.config.rcParams.aqStrength = 10;
	enc.config.rcParams.enableTemporalAQ = 1;
	return enc;
}

int main(void)
{
	nv.nvEncGetEncodeCaps = get_cap;
	struct nvenc_data enc = preset_options();

	assert(nv_get_cap(&enc, NV_ENC_CAPS_NUM_MAX_BFRAMES) == 4);
	puts("PASS: successful capability query preserves the reported value");

	query_fails = true;
	assert(nv_get_cap(&enc, NV_ENC_CAPS_NUM_MAX_BFRAMES) == 0);
	assert(warnings == 1);
	puts("PASS: failed capability query returns zero instead of an invalid value");
	skip_failed_output = true;
	assert(nv_get_cap(&enc, NV_ENC_CAPS_NUM_MAX_BFRAMES) == 0);
	assert(warnings == 2);
	skip_failed_output = false;
	query_fails = false;
	puts("PASS: failed capability query without an output returns zero");

	enc.session = NULL;
	unsigned int count = query_count;
	assert(nv_get_cap(&enc, NV_ENC_CAPS_NUM_MAX_BFRAMES) == 0);
	assert(query_count == count);
	puts("PASS: no session avoids driver call");

	enc = preset_options();
	lookahead_cap = 1;
	assert(!configure_lookahead(&enc));
	assert(!enc.config.rcParams.enableLookahead && !enc.config.rcParams.lookaheadDepth);
	assert(enc.buf_count == 12 && enc.output_delay == 11);
	puts("PASS: disabled lookahead clears preset flags and uses the existing base buffering");

	enc = preset_options();
	enc.props.lookahead = true;
	lookahead_cap = 0;
	assert(!configure_lookahead(&enc));
	assert(!enc.config.rcParams.enableLookahead && !enc.config.rcParams.lookaheadDepth);
	assert(enc.buf_count == 12 && enc.output_delay == 11);
	puts("PASS: unsupported lookahead cannot remain enabled from the preset");

	enc = preset_options();
	enc.props.lookahead = true;
	query_fails = true;
	assert(!configure_lookahead(&enc));
	assert(!enc.config.rcParams.enableLookahead && !enc.config.rcParams.lookaheadDepth);
	query_fails = false;
	puts("PASS: failed lookahead query clears preset flags");

	enc = preset_options();
	enc.props.lookahead = true;
	lookahead_cap = 1;
	assert(configure_lookahead(&enc));
	assert(enc.config.rcParams.enableLookahead && enc.config.rcParams.lookaheadDepth == 8);
	assert(enc.buf_count == 16 && enc.output_delay == 15);
	puts("PASS: supported enabled lookahead preserves the existing queue calculation");

	enc = preset_options();
	enc.props.lookahead = true;
	enc.config.rcParams.enableLookahead = 0;
	enc.config.rcParams.lookaheadDepth = 0;
	assert(configure_lookahead(&enc));
	assert(enc.config.rcParams.enableLookahead && enc.config.rcParams.lookaheadDepth == 8);
	assert(enc.buf_count == 16 && enc.output_delay == 15);
	puts("PASS: requested supported lookahead uses the existing default depth");

	enc = preset_options();
	enc.props.lookahead = true;
	enc.props.disable_scenecut = true;
	custom_depth = true;
	assert(configure_lookahead(&enc));
	assert(enc.config.rcParams.lookaheadDepth == 12 && enc.config.rcParams.disableIadapt);
	assert(enc.buf_count == 20 && enc.output_delay == 19);
	custom_depth = false;
	puts("PASS: valid custom lookahead depth and scene-cut setting remain supported");

	enc = preset_options();
	configure_adaptive_quantization(&enc);
	assert(!enc.config.rcParams.enableAQ && !enc.config.rcParams.enableTemporalAQ);
	assert(!enc.config.rcParams.aqStrength);
	puts("PASS: disabled adaptive quantization clears spatial and temporal preset flags");

	enc = preset_options();
	enc.props.adaptive_quantization = true;
	temporal_aq_cap = 0;
	configure_adaptive_quantization(&enc);
	assert(enc.config.rcParams.enableAQ && enc.config.rcParams.aqStrength == 8);
	assert(!enc.config.rcParams.enableTemporalAQ);
	puts("PASS: spatial AQ remains selectable while unsupported temporal AQ is disabled");

	enc = preset_options();
	enc.props.adaptive_quantization = true;
	temporal_aq_cap = 1;
	configure_adaptive_quantization(&enc);
	assert(enc.config.rcParams.enableAQ && enc.config.rcParams.enableTemporalAQ);
	puts("PASS: supported temporal AQ remains enabled");

	enc = preset_options();
	enc.props.adaptive_quantization = true;
	query_fails = true;
	configure_adaptive_quantization(&enc);
	assert(enc.config.rcParams.enableAQ && !enc.config.rcParams.enableTemporalAQ);
	puts("PASS: a failed temporal AQ query cannot enable an unsupported feature");
}
