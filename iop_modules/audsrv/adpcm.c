/*
# _____     ___ ____     ___ ____
#  ____|   |    ____|   |        | |____|
# |     ___|   |____ ___|    ____| |    \    PS2DEV Open Source Project.
#-----------------------------------------------------------------------
# Copyright 2005, ps2dev - http://www.ps2dev.org
# Licenced under GNU Library General Public License version 2
*/

/**
 * @file
 * audsrv adpcm module
 */

#include <stdio.h>
#include <thbase.h>
#include <thsemap.h>
#include <loadcore.h>
#include <sysmem.h>
#include <intrman.h>
#include <libsd.h>
#include <sysclib.h>

#include <audsrv.h>
#include "audsrv_internal.h"
#include "common.h"
#include "rpc_server.h"
#include "spu.h"
#include "debug_printf.h"

typedef struct adpcm_list_t
{
	struct adpcm_list_t *next;

	int id;
	int pitch;
	int loop;
	int channels;
	int size;
	int spu2_addr;
} adpcm_list_t;

/* Sorted by spu2_addr. The free SPU2 RAM is the gaps between neighbours, so
 * a freed sample's space is reused (first fit) and merges with the gaps next
 * to it by itself, with no free list to keep. (Athena change: upstream only
 * appended after the last sample and reclaimed nothing but the tail.) */
static adpcm_list_t *adpcm_list_head = 0;

/* 0x5000 holds libsd's reserved 16-byte block, samples start after it. */
#define ADPCM_SPU2_START 0x5010
#define ADPCM_SPU2_END   2097152

static u32 sbuffer[16] __attribute__((aligned(16)));

/** Allocates memory for a new sample. */
static adpcm_list_t *alloc_new_sample(void)
{
	void *buffer;
	int OldState;

	CpuSuspendIntr(&OldState);
	buffer = AllocSysMemory(ALLOC_FIRST, sizeof(adpcm_list_t), NULL);
	CpuResumeIntr(OldState);

	return buffer;
}

/** Frees up all memory taken by the linked list of samples */
static void free_all_samples()
{
	adpcm_list_t *p, *q;
	int OldState;

	CpuSuspendIntr(&OldState);
	for (p = adpcm_list_head; p != NULL; p = q)
	{
		q = p->next;
		FreeSysMemory(p);
	}

	adpcm_list_head = NULL;
	CpuResumeIntr(OldState);
}

/** Key off every core 1 voice still reading [start, end): its SPU2 RAM is
 * about to be reused. A voice keeps running after its sample ends (a one-shot
 * loops its silent end block), so ENDX alone says nothing about it.
 */
static void adpcm_release_voices(u32 start, u32 end)
{
	int voice;
	u32 mask = 0;

	for (voice = 0; voice < 24; voice++)
	{
		u32 ssa = sceSdGetAddr(SD_CORE_1 | (voice << 1) | SD_VADDR_SSA);
		u32 nax = sceSdGetAddr(SD_CORE_1 | (voice << 1) | SD_VADDR_NAX);
		if ((ssa >= start && ssa < end) || (nax >= start && nax < end))
		{
			sceSdSetParam(SD_CORE_1 | (voice << 1) | SD_VPARAM_VOLL, 0);
			sceSdSetParam(SD_CORE_1 | (voice << 1) | SD_VPARAM_VOLR, 0);
			mask |= 1 << voice;
		}
	}

	if (mask)
		sceSdSetSwitch(SD_CORE_1 | SD_SWITCH_KOFF, mask);
}

/** Remove an adpcm sample uploaded with audsrv_load_adpcm() from the list of loaded sounds
 * @param id    sample identifier, as specified in load()
 *
 * Its SPU2 RAM becomes available to the next load at once.
 */
int free_sample(u32 id)
{
	adpcm_list_t *adpcm = adpcm_list_head;
	adpcm_list_t *parent = NULL;

	while (adpcm != NULL)
	{
		if (adpcm->id == id)
		{
			break;
		}

		parent = adpcm;
		adpcm = adpcm->next;
	}

	if (adpcm == NULL)
	{
		return AUDSRV_ERR_NOERROR;
	}

	if (parent != NULL)
		parent->next = adpcm->next;

	if (adpcm_list_head == adpcm)
		adpcm_list_head = adpcm->next;

	adpcm_release_voices(adpcm->spu2_addr, adpcm->spu2_addr + adpcm->size);

	int OldState;
	CpuSuspendIntr(&OldState);
	FreeSysMemory(adpcm);
	CpuResumeIntr(OldState);

	return AUDSRV_ERR_NOERROR;
}

/** Looks up the given identifier in list of loaded samples
 * @param id    sample identifier
 * @returns node entry from container, NULL on failure
 */
static adpcm_list_t *adpcm_loaded(int id)
{
	adpcm_list_t *cur = adpcm_list_head;

	while (cur != NULL)
	{
		if (cur->id == id)
		{
			return cur;
		}

		cur = cur->next;
	}

	return NULL;
}

/** Extracts adpcm parameters from header
 * @param adpcm   node entry
 * @param buffer  pointer to adpcm header
 */
static void audsrv_read_adpcm_header(adpcm_list_t *adpcm, const u32 *buffer)
{
	adpcm->pitch = buffer[2];
	adpcm->loop = (buffer[1] >> 16) & 0xFF;
	adpcm->channels = (buffer[1] >> 8) & 0xFF;
}

/** Uploads a sample to SPU2 memory
 * @param buffer    pointer to adpcm sample header
 * @param size      size of sample in bytes
 * @param id        sample identifier (to be later used in play())
 * @returns         pointer to local adpcm buffer
 */
void *audsrv_load_adpcm(u32 *buffer, int size, int id)
{
	adpcm_list_t *adpcm;

	adpcm = adpcm_loaded(id);
	if (adpcm == NULL)
	{
		/* ADPCM blocks are 16 bytes; keep every sample block aligned. */
		int data_size = (size - 16 + 15) & ~15; /* header is 16 bytes */
		int spu2_addr = ADPCM_SPU2_START;
		adpcm_list_t *prev = NULL, *cur = adpcm_list_head;

		if (size <= 16)
		{
			sbuffer[0] = -AUDSRV_ERR_ARGS;
			return sbuffer;
		}

		/* first gap that fits */
		while (cur != NULL && cur->spu2_addr - spu2_addr < data_size)
		{
			spu2_addr = cur->spu2_addr + cur->size;
			prev = cur;
			cur = cur->next;
		}

		if (spu2_addr + data_size > ADPCM_SPU2_END)
		{
			sbuffer[0] = -AUDSRV_ERR_OUT_OF_MEMORY;
			return sbuffer;
		}

		adpcm = alloc_new_sample();
		if (adpcm == NULL)
		{
			sbuffer[0] = -AUDSRV_ERR_OUT_OF_MEMORY;
			return sbuffer;
		}
		adpcm->id = id;
		adpcm->spu2_addr = spu2_addr;
		adpcm->size = data_size;

		audsrv_read_adpcm_header(adpcm, buffer);

		adpcm->next = cur;
		if (prev == NULL)
			adpcm_list_head = adpcm;
		else
			prev->next = adpcm;

		/* A voice of an earlier, freed sample may still run in this gap. */
		adpcm_release_voices(spu2_addr, spu2_addr + data_size);

		/* DMA from IOP to SPU2 */
		sceSdVoiceTrans(AUDSRV_VOICE_DMA_CH, SD_TRANS_WRITE | SD_TRANS_MODE_DMA, ((u8*)buffer)+16, (u32*)adpcm->spu2_addr, size - 16);
		sceSdVoiceTransStatus(AUDSRV_VOICE_DMA_CH, 1);
	}

	sbuffer[0] = 0;
	sbuffer[1] = adpcm->pitch;
	sbuffer[2] = adpcm->loop;
	sbuffer[3] = adpcm->channels;
	return sbuffer;
}

int audsrv_is_adpcm_playing(int ch, u32 id)
{
	u32 endx;
	adpcm_list_t *a;

	if (ch > 24)
		return 0;

	endx = sceSdGetSwitch(SD_CORE_1 | SD_SWITCH_ENDX);
	if ((endx & (1 << ch)) != 0)
		return 0;

	a = adpcm_loaded(id);
	if (a == NULL)
	{
		/* bad joke */
		return AUDSRV_ERR_ARGS;
	}

	return a->spu2_addr == sceSdGetAddr(SD_CORE_1 | (ch << 1) | SD_VOICE_START);
}

static int audsrv_adpcm_alloc_channel(void)
{
	int i, channel;
	u32 endx;

	endx = sceSdGetSwitch(SD_CORE_1 | SD_SWITCH_ENDX);
	if (endx == 0)
	{
		/* all channels are occupied */
		return -AUDSRV_ERR_NO_MORE_CHANNELS;
	}

	/* find first channel available */
	i = 1;
	channel = -1;
	while ((channel < 0) && (i < 24))
	{
		if (endx & (1 << i))
		{
			channel = i;
		}

		i++;
	}

	if (channel == -1)
	{
		/* cannot find a single channel free */
		return -AUDSRV_ERR_NO_MORE_CHANNELS;
	}

	return channel;
}

/** Plays an adpcm sample already uploaded with audsrv_load_adpcm()
 * @param ch    channel identifier. Specifies one of the 24 voice channel to play the ADPCM channel on. If set to an invalid channel ID, an unoccupied channel will be selected.
 * @param id    sample identifier, as specified in load()
 * @returns channel identifier on success, negative value on error
 *
 * When ch is set to an invalid channel ID, the sample will be played in an unoccupied channel.
 * If all 24 channels are used, then -AUDSRV_ERR_NO_MORE_CHANNELS is returned.
 * When ch is set to a valid channel ID, -AUDSRV_ERR_NO_MORE_CHANNELS is returned if the channel is currently in use.
 * Trying to play a sample which is unavailable will result in -AUDSRV_ERR_ARGS
 */
int audsrv_ch_play_adpcm(int ch, u32 id)
{
	int channel;
	u32 endx;
	adpcm_list_t *a;

	a = adpcm_loaded(id);
	if (a == NULL)
	{
		/* bad joke */
		return AUDSRV_ERR_ARGS;
	}

	/* sample was loaded */
	if (ch >= 0 && ch < 24)
	{
		endx = sceSdGetSwitch(SD_CORE_1 | SD_SWITCH_ENDX);
		if (!(endx & (1 << ch)))
		{
			/* Channel in use. */
			return -AUDSRV_ERR_NO_MORE_CHANNELS;
		}

		channel = ch;
	}
	else
	{
		channel = audsrv_adpcm_alloc_channel();
		if (channel < 0)
			return channel;
	}

	sceSdSetParam(SD_CORE_1 | (channel << 1) | SD_VPARAM_PITCH, a->pitch);
	sceSdSetAddr(SD_CORE_1 | (channel << 1) | SD_VOICE_START, a->spu2_addr);
	sceSdSetSwitch(SD_CORE_1 | SD_SWITCH_KON, (1 << channel));
	return channel;
}

/** Initializes adpcm unit of audsrv
 *
 * @returns zero on success, negative value on error
 */
int audsrv_adpcm_init()
{
	int voice;

	printf("audsrv_adpcm_init()\n");

	for (voice = 0; voice < 24; voice++)
	{
		sceSdSetSwitch(SD_CORE_1 | SD_SWITCH_KOFF, (1 << voice));
		sceSdSetParam(SD_CORE_1 | (voice << 1) | SD_VPARAM_VOLL, 0x3fff);
		sceSdSetParam(SD_CORE_1 | (voice << 1) | SD_VPARAM_VOLR, 0x3fff);
	}

	if (adpcm_list_head != NULL)
	{
		/* called second time, after samples were already uploaded */
		free_all_samples();
	}

	return AUDSRV_ERR_NOERROR;
}

/** Sets output volume for the specified voice channel.
 * @param ch       Voice channel ID
 * @param voll     left volume in SPU2 units [0 .. 0x3fff]
 * @param volr     right volume in SPU2 units [0 .. 0x3fff]
 * @returns 0 on success, negative otherwise
 */
int audsrv_adpcm_set_volume(int ch, int voll, int volr)
{
	if (voll < 0 || voll > MAX_VOLUME || volr < 0 || volr > MAX_VOLUME)
	{
		/* bad joke */
		return AUDSRV_ERR_ARGS;
	}

	sceSdSetParam(SD_CORE_1 | (ch << 1) | SD_VPARAM_VOLL, voll);
	sceSdSetParam(SD_CORE_1 | (ch << 1) | SD_VPARAM_VOLR, volr);

	return AUDSRV_ERR_NOERROR;
}

