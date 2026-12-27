#pragma once
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

NV_ENCODE_API_FUNCTION_LIST nv = {NV_ENCODE_API_FUNCTION_LIST_VER};

void *bmalloc(size_t size)
{
	void *p = malloc(size ? size : 1);
	assert(p);
	return p;
}

void *brealloc(void *ptr, size_t size)
{
	void *p = realloc(ptr, size ? size : 1);
	assert(p);
	return p;
}

void bfree(void *ptr)
{
	free(ptr);
}

void *bmemdup(const void *ptr, size_t size)
{
	return memcpy(bmalloc(size), ptr, size);
}

void blog(int level, const char *fmt, ...)
{
	(void)level;
	(void)fmt;
}

const char *obs_encoder_get_name(const obs_encoder_t *encoder)
{
	(void)encoder;
	return "stability-test";
}

bool nv_failed2(obs_encoder_t *encoder, void *session, NVENCSTATUS err, const char *func, const char *call)
{
	(void)encoder;
	(void)session;
	(void)func;
	(void)call;

	return err != NV_ENC_SUCCESS;
}
