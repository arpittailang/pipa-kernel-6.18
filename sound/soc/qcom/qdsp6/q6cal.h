/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef __Q6CAL_H__
#define __Q6CAL_H__

#include <linux/compiler.h>
#include <linux/msm_audio_calibration.h>
#include <linux/types.h>

/*
 * Used by clients in the buffer_number field to notify the driver that every
 * calibration block of a type should be addressed, for example to free all
 * of them at once.
 */
#define ALL_CAL_BLOCKS		-1

/*
 * Calibration types used by the q6dsp drivers. The values are part of the
 * uapi ABI defined in msm_audio_calibration.h and must never change.
 */
enum q6cal_type {
	Q6CAL_ADM_TOPOLOGY		= ADM_TOPOLOGY_CAL_TYPE,
	Q6CAL_ADM_AUDPROC		= ADM_AUDPROC_CAL_TYPE,
	Q6CAL_ADM_AUDVOL		= ADM_AUDVOL_CAL_TYPE,
	Q6CAL_ADM_AUDPROC_PERSISTENT	= ADM_AUDPROC_PERSISTENT_CAL_TYPE,
	Q6CAL_TYPE_MAX			= MAX_CAL_TYPES,
};

struct q6cal_registration {
	int32_t cal_type;
	int (*alloc)(int32_t cal_type, size_t data_size, void *data);
	int (*dealloc)(int32_t cal_type, size_t data_size, void *data);
	int (*pre_cal)(int32_t cal_type, size_t data_size, void *data);
	int (*set_cal)(int32_t cal_type, size_t data_size, void *data);
	int (*get_cal)(int32_t cal_type, size_t data_size, void *data);
	int (*post_cal)(int32_t cal_type, size_t data_size, void *data);
};

int q6cal_register(int num_cal_types, struct q6cal_registration *reg_data);
int q6cal_deregister(int num_cal_types, struct q6cal_registration *reg_data);

struct q6cal_block;

/* Helpers for the callbacks of registered clients. */
int q6cal_alloc_cal(size_t data_size, void *data, int32_t cal_type,
		    size_t client_info_size, void *client_info);
int q6cal_dealloc_cal(size_t data_size, void *data, int32_t cal_type);
int q6cal_set_cal(size_t data_size, void *data, int32_t cal_type,
		  size_t client_info_size, void *client_info);
int q6cal_get_cal(size_t data_size, void *data, int32_t cal_type);

size_t q6cal_block_size(struct q6cal_block *cal_block);
size_t q6cal_block_map_size(struct q6cal_block *cal_block);
phys_addr_t q6cal_block_paddr(struct q6cal_block *cal_block);
void *q6cal_block_data(struct q6cal_block *cal_block);
void *q6cal_block_info(struct q6cal_block *cal_block);

typedef bool (*q6cal_match_t)(struct q6cal_block *cal_block, void *data);
typedef int (*q6cal_process_t)(struct q6cal_block *cal_block, void *data);

/*
 * Find the first block of cal_type that matches and hand it to process. The
 * block cannot be freed while process runs. When mark_used is set the block is
 * marked stale afterwards so that it is not sent to the DSP a second time.
 */
int q6cal_process_block(int32_t cal_type, q6cal_match_t match,
			q6cal_process_t process, void *data, bool mark_used);

#endif /* __Q6CAL_H__ */
