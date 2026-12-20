// SPDX-License-Identifier: GPL-2.0
// Copyright (c) 2011-2017, The Linux Foundation. All rights reserved.
// Copyright (c) 2018, Linaro Limited

#include <linux/device.h>
#include <linux/debugfs.h>
#include <linux/dma-mapping.h>
#include <linux/fs.h>
#include <linux/jiffies.h>
#include <linux/kernel.h>
#include <linux/kref.h>
#include <linux/module.h>
#include <linux/mm.h>
#include <linux/of.h>
#include <linux/of_platform.h>
#include <linux/platform_device.h>
#include <linux/sched.h>
#include <linux/slab.h>
#include <linux/soc/qcom/apr.h>
#include <linux/spinlock.h>
#include <linux/uaccess.h>
#include <linux/wait.h>
#include <sound/asound.h>
#include "q6adm.h"
#include "q6afe.h"
#include "q6cal.h"
#include "q6core.h"
#include "q6dsp-common.h"
#include "q6dsp-errno.h"

#define ADM_CMD_DEVICE_OPEN_V5		0x00010326
#define ADM_CMDRSP_DEVICE_OPEN_V5	0x00010329
#define ADM_CMD_DEVICE_OPEN_V8		0x0001036A
#define ADM_CMDRSP_DEVICE_OPEN_V8	0x0001036B
#define ADM_CMD_DEVICE_CLOSE_V5		0x00010327
#define ADM_CMD_MATRIX_MAP_ROUTINGS_V5	0x00010325
#define ADM_CMD_SET_PP_PARAMS_V5	0x00010328
#define ADM_CMD_SHARED_MEM_MAP_REGIONS	0x00010322
#define ADM_CMDRSP_SHARED_MEM_MAP_REGIONS 0x00010323
#define ADM_CMD_SHARED_MEM_UNMAP_REGIONS	0x00010324
#define ADSP_MEMORY_MAP_SHMEM8_4K_POOL	3

#define TIMEOUT_MS 1000
#define RESET_COPP_ID 99
#define INVALID_COPP_ID 0xFF
#define ADSP_ADM_API_VERSION_V3 3
#define ADM_NULL_COPP_TOPOLOGY 0x00010312
/* Definition for a legacy device session. */
#define ADM_LEGACY_DEVICE_SESSION	0
#define ADM_MATRIX_ID_AUDIO_RX		0
#define ADM_MATRIX_ID_AUDIO_TX		1

#define ADM_EVENTS 32

static bool send_pp_cal;
module_param(send_pp_cal, bool, 0644);
MODULE_PARM_DESC(send_pp_cal,
		 "Deliver ACDB audproc/audvol calibration to the ADM (default off)");

/*
 * The routing path opens every COPP with ADM_NULL_COPP_TOPOLOGY, but DAP
 * module parameters can only apply to a COPP whose topology contains those
 * modules. Stock resolves the topology per port (see
 * docs/ADM_TOPOLOGY_GROUND_TRUTH.md evidence 6); this override is the test
 * hook for that, e.g. 0x1000a100 for MiSound.
 */
static uint copp_topology;
module_param(copp_topology, uint, 0644);
MODULE_PARM_DESC(copp_topology,
		 "COPP topology to use instead of the null topology (0 = off)");

struct adm_event {
	u32 seq;
	u32 opcode;
	u32 token;
	int status;
};

struct q6copp {
	int afe_port;
	int copp_idx;
	int id;
	int topology;
	int mode;
	int path;
	int rate;
	int bit_width;
	int channels;
	int app_type;
	int acdb_id;

	struct aprv2_ibasic_rsp_result_t result;
	bool result_ready;
	struct kref refcount;
	wait_queue_head_t wait;
	struct list_head node;
	struct q6adm *adm;
};

struct q6adm {
	struct apr_device *apr;
	struct device *dev;
	struct q6core_svc_api_info ainfo;
	unsigned long copp_bitmap[AFE_MAX_PORTS];
	int copp_topology[AFE_MAX_PORTS][MAX_COPPS_PER_PORT];
	struct list_head copps_list;
	spinlock_t copps_list_lock;
	struct aprv2_ibasic_rsp_result_t result;
	struct mutex lock;
	struct mutex map_lock;
	struct mutex pp_lock;
	wait_queue_head_t matrix_map_wait;
	wait_queue_head_t topo_wait;
	int topo_stat;
	u32 topo_handle;
	struct device *dma_dev;
	void *pp_buf;
	dma_addr_t pp_iova;
	u32 pp_handle;
	bool adm_dead;
	u32 ev_seq;
	u32 ev_idx;
	struct adm_event ev[ADM_EVENTS];
	spinlock_t ev_lock;
};

static struct q6adm *q6adm_ctx;

struct q6adm_cmd_device_open_v5 {
	u16 flags;
	u16 mode_of_operation;
	u16 endpoint_id_1;
	u16 endpoint_id_2;
	u32 topology_id;
	u16 dev_num_channel;
	u16 bit_width;
	u32 sample_rate;
	u8 dev_channel_mapping[8];
} __packed;

struct q6adm_cmd_device_open_v8 {
	u16 flags;
	u16 mode_of_operation;
	u32 topology_id;
	u16 endpoint_id_1;
	u16 endpoint_id_2;
	u16 endpoint_id_3;
	u16 compressed_data_type;
} __packed;

struct q6adm_device_ep_payload_v8 {
	u16 dev_num_channel;
	u16 bit_width;
	u32 sample_rate;
	u8 dev_channel_mapping[];
} __packed;

struct q6adm_cmd_matrix_map_routings_v5 {
	u32 matrix_id;
	u32 num_sessions;
} __packed;

struct q6adm_session_map_node_v5 {
	u16 session_id;
	u16 num_copps;
} __packed;

struct adm_mem_mapping_hdr {
	u32 data_payload_addr_lsw;
	u32 data_payload_addr_msw;
	u32 mem_map_handle;
} __packed;

struct adm_cmd_set_pp_params {
	struct apr_hdr hdr;
	struct adm_mem_mapping_hdr mem_hdr;
	u32 payload_size;
	u8 param_data[];
} __packed;

struct adm_param_hdr {
	u16 module_id;
	u16 param_id;
	u16 param_size;
} __packed;

struct adm_shared_map_region_payload {
	u32 shm_addr_lsw;
	u32 shm_addr_msw;
	u32 mem_size_bytes;
} __packed;

struct adm_cmd_shared_mem_map_regions {
	u16 mem_pool_id;
	u16 num_regions;
	u32 property_flag;
} __packed;

static void q6adm_free_copp(struct kref *ref);
static int adm_map_pp_cal(struct q6adm *adm, const void *data, size_t size);

static void adm_log_event(struct q6adm *adm, u32 opcode, u32 token, int status)
{
	struct adm_event *e;
	unsigned long flags;

	spin_lock_irqsave(&adm->ev_lock, flags);
	e = &adm->ev[adm->ev_idx % ADM_EVENTS];
	adm->ev_idx++;
	e->seq = ++adm->ev_seq;
	e->opcode = opcode;
	e->token = token;
	e->status = status;
	spin_unlock_irqrestore(&adm->ev_lock, flags);
}

/*
 * A DSP that answers with an error is alive; a DSP that never answers is not.
 * Latch the ADM after a no-response timeout so a wedged ADM is never poked
 * again this boot (no reboot loops), and dump the event history while the
 * kernel is still able to print it (the console buffer is what pstore
 * captures on the next boot).
 */
static void adm_latch_dead(struct q6adm *adm, const char *what, int status)
{
	struct adm_event local[ADM_EVENTS];
	unsigned long flags;
	u32 i, n = 0;

	if (adm->adm_dead)
		return;
	adm->adm_dead = true;
	dev_emerg(adm->dev, "ADM latched dead after %s (status %d), no further ADM commands this boot\n",
		  what, status);

	spin_lock_irqsave(&adm->ev_lock, flags);
	for (i = 0; i < ADM_EVENTS; i++) {
		struct adm_event *e = &adm->ev[(adm->ev_idx + i) % ADM_EVENTS];

		if (e->seq)
			local[n++] = *e;
	}
	spin_unlock_irqrestore(&adm->ev_lock, flags);

	for (i = 0; i < n; i++)
		dev_emerg(adm->dev, "ADM ev %u op 0x%x tok 0x%x st %d\n",
			  local[i].seq, local[i].opcode, local[i].token,
			  local[i].status);
}

/* True when an ADM command must not be sent (wedged ADM or ADSP in SSR). */
static bool adm_unusable(struct q6adm *adm)
{
	if (adm->adm_dead)
		return true;
	if (!q6core_is_adsp_ready()) {
		dev_warn(adm->dev, "ADSP not ready, ADM command skipped\n");
		return true;
	}
	return false;
}

static struct q6copp *q6adm_find_copp(struct q6adm *adm, int port_idx,
				  int copp_idx)
{
	struct q6copp *c;
	struct q6copp *ret = NULL;
	unsigned long flags;

	spin_lock_irqsave(&adm->copps_list_lock, flags);
	list_for_each_entry(c, &adm->copps_list, node) {
		if ((port_idx == c->afe_port) && (copp_idx == c->copp_idx)) {
			/*
			 * The last reference may be dropping right now:
			 * q6adm_free_copp() runs before it removes the copp
			 * from this list, so the entry can still be found
			 * with a zero refcount. Never resurrect it.
			 */
			if (kref_get_unless_zero(&c->refcount))
				ret = c;
			break;
		}
	}

	spin_unlock_irqrestore(&adm->copps_list_lock, flags);

	return ret;

}

/*
 * Deliver a basic response to the copp identified by the token without
 * taking a reference. The copp may already be in q6adm_free_copp() waiting
 * for the response to its close command (refcount 0), so reviving it is not
 * an option, but its wait queue must still be woken. The list lock keeps the
 * entry alive while it is touched: q6adm_free_copp() only removes it after
 * the close command has completed.
 */
static void q6adm_signal_copp(struct q6adm *adm, int port_idx, int copp_idx,
			      struct aprv2_ibasic_rsp_result_t *result)
{
	struct q6copp *c;
	unsigned long flags;

	spin_lock_irqsave(&adm->copps_list_lock, flags);
	list_for_each_entry(c, &adm->copps_list, node) {
		if ((port_idx == c->afe_port) && (copp_idx == c->copp_idx)) {
			c->result = *result;
			c->result_ready = true;
			wake_up(&c->wait);
			break;
		}
	}
	spin_unlock_irqrestore(&adm->copps_list_lock, flags);
}

static int q6adm_apr_send_copp_pkt(struct q6adm *adm, struct q6copp *copp,
				   struct apr_pkt *pkt, uint32_t rsp_opcode)
{
	struct device *dev = adm->dev;
	uint32_t opcode = pkt->hdr.opcode;
	int ret;

	mutex_lock(&adm->lock);
	if (adm->adm_dead) {
		ret = -ENODEV;
		goto err;
	}
	copp->result.opcode = 0;
	copp->result.status = 0;
	copp->result_ready = false;
	ret = apr_send_pkt(adm->apr, pkt);
	if (ret < 0) {
		dev_err(dev, "Failed to send APR packet\n");
		adm_log_event(adm, opcode, pkt->hdr.token, ret);
		ret = -EINVAL;
		goto err;
	}

	/*
	 * The response opcode is chosen by the DSP (basic responses echo the
	 * command, open responses use the CMDRSP opcode), so complete on any
	 * response the callback correlated to this copp by token instead of
	 * matching opcodes here.
	 */
	ret = wait_event_timeout(copp->wait, copp->result_ready,
				 msecs_to_jiffies(TIMEOUT_MS));

	if (!ret) {
		dev_err(dev, "ADM copp cmd timedout (opcode 0x%x rsp 0x%x)\n",
			opcode, rsp_opcode);
		adm_log_event(adm, opcode, pkt->hdr.token, -ETIMEDOUT);
		adm_latch_dead(adm, "copp cmd", -ETIMEDOUT);
		ret = -ETIMEDOUT;
	} else if (copp->result.status > 0) {
		dev_err(dev, "DSP returned error[%d] for opcode 0x%x\n",
			copp->result.status, copp->result.opcode);
		adm_log_event(adm, opcode, pkt->hdr.token, copp->result.status);
		/*
		 * Stock maps ENEEDMORE to -ENODATA and does not retry: the
		 * ADM rejects the parameter set, it does not want more data.
		 */
		ret = copp->result.status == ADSP_ENEEDMORE ? -ENODATA : -EINVAL;
	} else {
		adm_log_event(adm, opcode, pkt->hdr.token, 0);
	}

err:
	mutex_unlock(&adm->lock);
	return ret;
}

/*
 * Pack a module/parameter header and its payload the way q6common does for
 * ADM_CMD_SET_PP_PARAMS_V5.
 */
static int q6adm_pack_pp_params(u8 *dst, struct adm_param_hdr *param_hdr,
				u8 *src, u32 *total_size)
{
	struct adm_param_hdr *hdr;
	u32 size = sizeof(*param_hdr);

	if (!dst || !param_hdr)
		return -EINVAL;

	hdr = (struct adm_param_hdr *)dst;
	hdr->module_id = param_hdr->module_id;
	hdr->param_id = param_hdr->param_id;
	hdr->param_size = param_hdr->param_size;

	if (src) {
		memcpy(dst + size, src, param_hdr->param_size);
		size += param_hdr->param_size;
	}

	if (total_size)
		*total_size = size;

	return 0;
}

static int q6adm_send_pp_params(struct q6adm *adm, int port_id, int copp_idx,
				u8 *param_data, u32 param_size)
{
	struct adm_cmd_set_pp_params *params;
	struct q6copp *copp;
	int afe_port;
	u32 pkt_size;
	int ret;

	if (!param_data || !param_size || param_size > U16_MAX)
		return -EINVAL;

	pkt_size = sizeof(*params) + param_size;
	if (pkt_size > U16_MAX)
		return -EINVAL;

	afe_port = q6afe_get_port_id(port_id);
	if (afe_port < 0)
		return -EINVAL;

	copp = q6adm_find_copp(adm, port_id, copp_idx);
	if (!copp)
		return -EINVAL;

	params = kzalloc(pkt_size, GFP_KERNEL);
	if (!params) {
		ret = -ENOMEM;
		goto put_copp;
	}

	params->hdr.hdr_field = APR_HDR_FIELD(APR_MSG_TYPE_SEQ_CMD,
					      APR_HDR_LEN(APR_HDR_SIZE),
					      APR_PKT_VER);
	params->hdr.pkt_size = pkt_size;
	params->hdr.src_port = afe_port;
	params->hdr.dest_port = copp->id;
	params->hdr.token = port_id << 16 | copp_idx;
	params->hdr.opcode = ADM_CMD_SET_PP_PARAMS_V5;
	params->payload_size = param_size;
	memcpy(params->param_data, param_data, param_size);

	ret = q6adm_apr_send_copp_pkt(adm, copp, (struct apr_pkt *)params, 0);
	kfree(params);
put_copp:
	kref_put(&copp->refcount, q6adm_free_copp);

	return ret;
}

static int q6adm_send_pp_params_mem(struct q6adm *adm, int port_id,
				   int copp_idx, dma_addr_t addr, u32 handle,
				   u32 size)
{
	struct adm_cmd_set_pp_params *params;
	struct q6copp *copp;
	int afe_port;
	u32 pkt_size;
	int ret;

	if (!addr || !handle || !size)
		return -EINVAL;

	afe_port = q6afe_get_port_id(port_id);
	if (afe_port < 0)
		return -EINVAL;

	copp = q6adm_find_copp(adm, port_id, copp_idx);
	if (!copp)
		return -EINVAL;

	pkt_size = sizeof(*params);
	params = kzalloc(pkt_size, GFP_KERNEL);
	if (!params) {
		ret = -ENOMEM;
		goto put_copp;
	}

	params->hdr.hdr_field = APR_HDR_FIELD(APR_MSG_TYPE_SEQ_CMD,
					      APR_HDR_LEN(APR_HDR_SIZE),
					      APR_PKT_VER);
	params->hdr.pkt_size = pkt_size;
	params->hdr.src_port = afe_port;
	params->hdr.dest_port = copp->id;
	params->hdr.token = port_id << 16 | copp_idx;
	params->hdr.opcode = ADM_CMD_SET_PP_PARAMS_V5;
	params->mem_hdr.data_payload_addr_lsw = lower_32_bits(addr);
	params->mem_hdr.data_payload_addr_msw = upper_32_bits(addr);
	params->mem_hdr.mem_map_handle = handle;
	params->payload_size = size;

	ret = q6adm_apr_send_copp_pkt(adm, copp, (struct apr_pkt *)params, 0);
	kfree(params);
put_copp:
	kref_put(&copp->refcount, q6adm_free_copp);
	return ret;
}

/**
 * q6adm_set_pp_params() - send one parameter to an ADM copp
 *
 * @port_id: port index the copp belongs to.
 * @copp_idx: copp index.
 * @module_id: ADM module id.
 * @param_id: module parameter id.
 * @param_data: parameter payload.
 * @param_size: size of the parameter payload.
 *
 * Return: Will be an negative on error or a zero on success.
 */
int q6adm_set_pp_params(int port_id, int copp_idx, u16 module_id,
			u16 param_id, u8 *param_data, u32 param_size)
{
	struct adm_param_hdr param_hdr;
	u8 *packed_data;
	u32 total_size;
	int ret;

	if (!q6adm_ctx)
		return -ENODEV;
	if (!param_data || !param_size || param_size > U16_MAX)
		return -EINVAL;

	param_hdr.module_id = module_id;
	param_hdr.param_id = param_id;
	param_hdr.param_size = param_size;

	total_size = sizeof(param_hdr) + param_size;
	packed_data = kzalloc(total_size, GFP_KERNEL);
	if (!packed_data)
		return -ENOMEM;

	ret = q6adm_pack_pp_params(packed_data, &param_hdr, param_data,
				  &total_size);
	if (!ret)
		ret = q6adm_send_pp_params(q6adm_ctx, port_id, copp_idx,
					   packed_data, total_size);

	kfree(packed_data);
	return ret;
}
EXPORT_SYMBOL_GPL(q6adm_set_pp_params);

struct adm_cal_ctx {
	struct q6adm *adm;
	int port_id;
	int copp_idx;
	int path;
	int app_type;
	int acdb_id;
	int sample_rate;
	int topology;
};

static int adm_get_cal_path(int path)
{
	return path == ADM_PATH_PLAYBACK ? RX_DEVICE : TX_DEVICE;
}

static bool adm_cal_keys_match(struct adm_cal_ctx *ctx, int path,
			       int app_type, int acdb_id, int sample_rate,
			       bool check_rate)
{
	if (path != ctx->path)
		return false;
	/* The mainline routing has no source for these yet: 0 means unknown. */
	if (ctx->app_type && app_type != ctx->app_type)
		return false;
	if (ctx->acdb_id && acdb_id != ctx->acdb_id)
		return false;
	if (check_rate && ctx->sample_rate && sample_rate &&
	    sample_rate != ctx->sample_rate)
		return false;
	return true;
}

static bool adm_match_audproc_cal(struct q6cal_block *cal_block, void *data)
{
	struct audio_cal_info_audproc *info = q6cal_block_info(cal_block);
	struct adm_cal_ctx *ctx = data;
	bool match;

	if (!info || !q6cal_block_size(cal_block))
		return false;

	match = adm_cal_keys_match(ctx, info->path, info->app_type,
				   info->acdb_id, info->sample_rate, true);
	if (!match)
		dev_info(ctx->adm->dev,
			 "audproc miss: blk(p=%d a=%d acdb=%d sr=%d) ctx(p=%d a=%d acdb=%d sr=%d)\n",
			 info->path, info->app_type, info->acdb_id,
			 info->sample_rate, ctx->path, ctx->app_type,
			 ctx->acdb_id, ctx->sample_rate);
	return match;
}

static bool adm_match_audvol_cal(struct q6cal_block *cal_block, void *data)
{
	struct audio_cal_info_audvol *info = q6cal_block_info(cal_block);
	struct adm_cal_ctx *ctx = data;

	if (!info || !q6cal_block_size(cal_block))
		return false;

	return adm_cal_keys_match(ctx, info->path, info->app_type,
				  info->acdb_id, 0, false);
}

static int adm_send_cal_to_dsp(struct q6cal_block *cal_block, void *data)
{
	struct adm_cal_ctx *ctx = data;
	size_t size = q6cal_block_size(cal_block);
	void *kvaddr = q6cal_block_data(cal_block);
	int ret;

	/*
	 * Off by default: deliver the ACDB audproc/audvol calibration to the
	 * ADM only when explicitly enabled (echo 1 >
	 * /sys/module/q6adm/parameters/send_pp_cal). A wedged ADM then cannot
	 * boot-loop the tablet, and the experiment stays reproducible.
	 */
	if (!send_pp_cal)
		return -EOPNOTSUPP;

	if (!kvaddr || !size || size > q6cal_block_map_size(cal_block))
		return -EINVAL;

	mutex_lock(&ctx->adm->pp_lock);
	ret = adm_map_pp_cal(ctx->adm, kvaddr, size);
	if (!ret)
		ret = q6adm_send_pp_params_mem(ctx->adm, ctx->port_id,
					       ctx->copp_idx,
					       ctx->adm->pp_iova,
					       ctx->adm->pp_handle, size);
	mutex_unlock(&ctx->adm->pp_lock);
	return ret;
}

static void adm_send_cal_type(struct q6adm *adm, int32_t cal_type,
			      q6cal_match_t match, struct adm_cal_ctx *ctx)
{
	int ret;

	ret = q6cal_process_block(cal_type, match, adm_send_cal_to_dsp, ctx,
				  false);
	dev_info(adm->dev, "cal type %d send: %d\n", cal_type, ret);
}

static void adm_send_cal(struct q6adm *adm, int port_id, int copp_idx,
			 int path, int app_type, int acdb_id, int sample_rate)
{
	struct adm_cal_ctx ctx = {
		.adm = adm,
		.port_id = port_id,
		.copp_idx = copp_idx,
		.path = adm_get_cal_path(path),
		.app_type = app_type,
		.acdb_id = acdb_id,
		.sample_rate = sample_rate,
	};

	adm_send_cal_type(adm, ADM_AUDPROC_CAL_TYPE, adm_match_audproc_cal,
			  &ctx);
	adm_send_cal_type(adm, ADM_AUDPROC_PERSISTENT_CAL_TYPE,
			  adm_match_audproc_cal, &ctx);
	adm_send_cal_type(adm, ADM_AUDVOL_CAL_TYPE, adm_match_audvol_cal, &ctx);
}

/*
 * Debugfs helper that sends a stored cal block in record-aligned chunks,
 * in band or through the shared-memory path, for bisecting which record
 * wedges the ADM.
 * Input: "<port> <copp_idx> <block_size> <chunk_size> [start_rec] [max_recs] [mem]"
 * mem=1 sends the selected records as one shared-memory SET_PP_PARAMS, the
 * same way the automatic cal send does; mem=0 sends them in band.
 */
struct adm_inband_ctx {
	struct q6adm *adm;
	int port_id;
	int copp_idx;
	size_t block_size;
	size_t chunk_size;
	int start;
	int max;
	int use_mem;
	int packets;
	int records;
	int ret;
};

static bool adm_match_block_size(struct q6cal_block *cal_block, void *data)
{
	struct adm_inband_ctx *ctx = data;

	return q6cal_block_size(cal_block) == ctx->block_size;
}

static int adm_flush_chunk(struct adm_inband_ctx *ctx, const u8 *data,
			   size_t len)
{
	if (!len)
		return 0;
	ctx->ret = q6adm_send_pp_params(ctx->adm, ctx->port_id, ctx->copp_idx,
					(u8 *)data, len);
	ctx->packets++;
	return ctx->ret;
}

static int adm_send_block_mem(struct adm_inband_ctx *ctx,
			      struct q6cal_block *cal_block)
{
	const u8 *d = q6cal_block_data(cal_block);
	size_t size = q6cal_block_size(cal_block);
	size_t pos = 0, sel_len = 0;
	u8 *sel;
	int rec = 0, ret;

	sel = kmalloc(size, GFP_KERNEL);
	if (!sel)
		return -ENOMEM;

	while (pos + 16 <= size) {
		u32 psz;
		size_t rec_len;

		memcpy(&psz, d + pos + 12, sizeof(psz));
		rec_len = ALIGN(16 + psz, 4);
		if (pos + rec_len > size) {
			ret = -EINVAL;
			goto out;
		}
		rec++;
		if (rec <= ctx->start) {
			pos += rec_len;
			continue;
		}
		if (ctx->max && ctx->records >= ctx->max)
			break;
		memcpy(sel + sel_len, d + pos, rec_len);
		sel_len += rec_len;
		pos += rec_len;
		ctx->records++;
	}

	if (!sel_len) {
		ret = 0;
		goto out;
	}

	mutex_lock(&ctx->adm->pp_lock);
	ret = adm_map_pp_cal(ctx->adm, sel, sel_len);
	if (!ret)
		ret = q6adm_send_pp_params_mem(ctx->adm, ctx->port_id,
					       ctx->copp_idx,
					       ctx->adm->pp_iova,
					       ctx->adm->pp_handle,
					       sel_len);
	mutex_unlock(&ctx->adm->pp_lock);
	ctx->packets++;
out:
	ctx->ret = ret;
	kfree(sel);
	return ret;
}

static int adm_send_block_chunks(struct q6cal_block *cal_block, void *data)
{
	struct adm_inband_ctx *ctx = data;
	const u8 *d = q6cal_block_data(cal_block);
	size_t size = q6cal_block_size(cal_block);
	size_t pos = 0, pkt_start = 0, pkt_len = 0;
	int rec = 0;

	if (ctx->use_mem)
		return adm_send_block_mem(ctx, cal_block);

	while (pos + 16 <= size) {
		u32 psz;
		size_t rec_len;

		memcpy(&psz, d + pos + 12, sizeof(psz));
		rec_len = ALIGN(16 + psz, 4);
		if (pos + rec_len > size)
			return -EINVAL;
		rec++;
		if (rec <= ctx->start) {
			pos += rec_len;
			continue;
		}
		if (ctx->max && ctx->records >= ctx->max)
			break;
		if (pkt_len && pkt_len + rec_len > ctx->chunk_size) {
			if (adm_flush_chunk(ctx, d + pkt_start, pkt_len))
				return ctx->ret;
			pkt_len = 0;
		}
		if (!pkt_len)
			pkt_start = pos;
		pkt_len += rec_len;
		pos += rec_len;
		ctx->records++;
	}
	return adm_flush_chunk(ctx, d + pkt_start, pkt_len);
}

static ssize_t adm_pp_send_write(struct file *file,
				 const char __user *ubuf, size_t count,
				 loff_t *ppos)
{
	struct q6adm *adm = file->private_data;
	struct adm_inband_ctx ctx = { .adm = adm, .chunk_size = 3584 };
	char buf[80];
	int port, copp, block, chunk, start = 0, max = 0, mem = 0;

	if (count >= sizeof(buf))
		return -EINVAL;
	if (copy_from_user(buf, ubuf, count))
		return -EFAULT;
	buf[count] = 0;
	if (sscanf(buf, "%d %d %d %d %d %d %d", &port, &copp, &block, &chunk,
		   &start, &max, &mem) < 4)
		return -EINVAL;

	ctx.port_id = port;
	ctx.copp_idx = copp;
	ctx.block_size = block;
	ctx.chunk_size = chunk ?: 3584;
	ctx.start = start;
	ctx.max = max;
	ctx.use_mem = mem;

	dev_info(adm->dev,
		 "pp_send: port %d copp %d block %d chunk %zu start %d max %d mem %d\n",
		 port, copp, block, ctx.chunk_size, start, max, mem);
	q6cal_process_block(ADM_AUDPROC_CAL_TYPE, adm_match_block_size,
			    adm_send_block_chunks, &ctx, false);
	dev_info(adm->dev, "pp_send done: packets %d records %d ret %d\n",
		 ctx.packets, ctx.records, ctx.ret);

	return count;
}

static const struct file_operations adm_pp_send_fops = {
	.owner = THIS_MODULE,
	.open = simple_open,
	.write = adm_pp_send_write,
	.llseek = noop_llseek,
};

static int adm_wait_for_topo(struct q6adm *adm, const char *what)
{
	int ret;

	ret = wait_event_timeout(adm->topo_wait, adm->topo_stat >= 0,
				 msecs_to_jiffies(1000));
	if (!ret) {
		dev_err(adm->dev, "%s timed out\n", what);
		adm_latch_dead(adm, what, -ETIMEDOUT);
		return -ETIMEDOUT;
	}
	if (adm->topo_stat > 0) {
		dev_err(adm->dev, "%s DSP error %d\n", what, adm->topo_stat);
		adm_log_event(adm, 0, 0, adm->topo_stat);
		return -EIO;
	}
	return 0;
}

static struct device *adm_get_dma_dev(struct q6adm *adm)
{
	struct device_node *apr, *svc, *child, *dais = NULL;
	struct platform_device *pdev;

	if (adm->dma_dev)
		return adm->dma_dev;

	apr = of_get_parent(adm->dev->of_node);
	if (!apr)
		return NULL;

	for_each_child_of_node(apr, svc)
		for_each_child_of_node(svc, child)
			if (!dais &&
			    of_device_is_compatible(child, "qcom,q6asm-dais"))
				dais = of_node_get(child);
	of_node_put(apr);

	if (!dais)
		return NULL;

	pdev = of_find_device_by_node(dais);
	of_node_put(dais);
	if (!pdev)
		return NULL;

	if (dma_set_mask_and_coherent(&pdev->dev, DMA_BIT_MASK(32)))
		return NULL;

	adm->dma_dev = &pdev->dev;
	return adm->dma_dev;
}

static int adm_map_cal_regions(struct q6adm *adm, phys_addr_t paddr,
			       size_t size, u32 *handle)
{
	struct adm_cmd_shared_mem_map_regions *cmd;
	struct adm_shared_map_region_payload *region;
	struct apr_pkt *pkt;
	int ret, pkt_size;
	void *p;

	size = ALIGN(size, 4096);
	if (adm->adm_dead)
		return -ENODEV;
	pkt_size = APR_HDR_SIZE + sizeof(*cmd) + sizeof(*region);
	p = kzalloc(pkt_size, GFP_KERNEL);
	if (!p)
		return -ENOMEM;

	pkt = p;
	pkt->hdr.hdr_field = APR_HDR_FIELD(APR_MSG_TYPE_SEQ_CMD,
					  APR_HDR_LEN(APR_HDR_SIZE),
					  APR_PKT_VER);
	pkt->hdr.pkt_size = pkt_size;
	pkt->hdr.token = 0;
	pkt->hdr.opcode = ADM_CMD_SHARED_MEM_MAP_REGIONS;

	cmd = p + APR_HDR_SIZE;
	region = p + APR_HDR_SIZE + sizeof(*cmd);
	cmd->mem_pool_id = ADSP_MEMORY_MAP_SHMEM8_4K_POOL & 0xff;
	cmd->num_regions = 1;
	cmd->property_flag = 0;
	region->shm_addr_lsw = lower_32_bits(paddr);
	region->shm_addr_msw = upper_32_bits(paddr);
	region->mem_size_bytes = size;

	mutex_lock(&adm->map_lock);
	adm->topo_stat = -1;
	ret = apr_send_pkt(adm->apr, pkt);
	if (ret < 0) {
		dev_err(adm->dev, "map regions send failed %d\n", ret);
		goto unlock;
	}
	ret = adm_wait_for_topo(adm, "map regions");
	if (!ret && handle)
		*handle = adm->topo_handle;
unlock:
	mutex_unlock(&adm->map_lock);
	kfree(p);
	return ret;
}

#define ADM_PP_BUF_SIZE (16 * 1024)

static int adm_map_pp_cal(struct q6adm *adm, const void *data, size_t size)
{
	struct device *dma_dev;

	if (size > ADM_PP_BUF_SIZE)
		return -E2BIG;

	if (adm_unusable(adm))
		return -ENODEV;

	dma_dev = adm_get_dma_dev(adm);
	if (!dma_dev)
		return -ENODEV;

	if (!adm->pp_buf) {
		adm->pp_buf = dma_alloc_coherent(dma_dev, ADM_PP_BUF_SIZE,
						&adm->pp_iova, GFP_KERNEL);
		if (!adm->pp_buf)
			return -ENOMEM;
	}

	memcpy(adm->pp_buf, data, size);

	if (adm->pp_handle)
		return 0;

	return adm_map_cal_regions(adm, adm->pp_iova, ADM_PP_BUF_SIZE,
				   &adm->pp_handle);
}

static int adm_alloc_cal(int32_t cal_type, size_t data_size, void *data)
{
	int ret = q6cal_alloc_cal(data_size, data, cal_type, 0, NULL);

	if (ret < 0)
		dev_err(q6adm_ctx->dev, "alloc cal failed for type %d: %d\n",
			cal_type, ret);

	return ret;
}

static int adm_dealloc_cal(int32_t cal_type, size_t data_size, void *data)
{
	int ret = q6cal_dealloc_cal(data_size, data, cal_type);

	if (ret < 0)
		dev_err(q6adm_ctx->dev, "dealloc cal failed for type %d: %d\n",
			cal_type, ret);

	return ret;
}

static int adm_set_cal(int32_t cal_type, size_t data_size, void *data)
{
	int ret = q6cal_set_cal(data_size, data, cal_type, 0, NULL);

	if (ret < 0)
		dev_err(q6adm_ctx->dev, "set cal failed for type %d: %d\n",
			cal_type, ret);

	return ret;
}

static int adm_get_cal(int32_t cal_type, size_t data_size, void *data)
{
	return q6cal_get_cal(data_size, data, cal_type);
}

static struct q6cal_registration adm_cal_registrations[] = {
	{
		.cal_type = ADM_TOPOLOGY_CAL_TYPE,
		.alloc = adm_alloc_cal,
		.dealloc = adm_dealloc_cal,
		.set_cal = adm_set_cal,
		.get_cal = adm_get_cal,
	},
	{
		.cal_type = ADM_AUDPROC_CAL_TYPE,
		.alloc = adm_alloc_cal,
		.dealloc = adm_dealloc_cal,
		.set_cal = adm_set_cal,
		.get_cal = adm_get_cal,
	},
	{
		.cal_type = ADM_AUDPROC_PERSISTENT_CAL_TYPE,
		.alloc = adm_alloc_cal,
		.dealloc = adm_dealloc_cal,
		.set_cal = adm_set_cal,
		.get_cal = adm_get_cal,
	},
	{
		.cal_type = ADM_AUDVOL_CAL_TYPE,
		.alloc = adm_alloc_cal,
		.dealloc = adm_dealloc_cal,
		.set_cal = adm_set_cal,
		.get_cal = adm_get_cal,
	},
	{
		.cal_type = CORE_CUSTOM_TOPOLOGIES_CAL_TYPE,
		.alloc = adm_alloc_cal,
		.dealloc = adm_dealloc_cal,
		.set_cal = adm_set_cal,
		.get_cal = adm_get_cal,
	},
};

static int q6adm_device_close(struct q6adm *adm, struct q6copp *copp,
			      int port_id, int copp_idx)
{
	struct apr_pkt close;

	close.hdr.hdr_field = APR_HDR_FIELD(APR_MSG_TYPE_SEQ_CMD,
					APR_HDR_LEN(APR_HDR_SIZE),
					APR_PKT_VER);
	close.hdr.pkt_size = sizeof(close);
	close.hdr.src_port = port_id;
	close.hdr.dest_port = copp->id;
	close.hdr.token = port_id << 16 | copp_idx;
	close.hdr.opcode = ADM_CMD_DEVICE_CLOSE_V5;

	return q6adm_apr_send_copp_pkt(adm, copp, &close, 0);
}

static void q6adm_free_copp(struct kref *ref)
{
	struct q6copp *c = container_of(ref, struct q6copp, refcount);
	struct q6adm *adm = c->adm;
	unsigned long flags;
	int ret;

	ret = q6adm_device_close(adm, c, c->afe_port, c->copp_idx);
	if (ret < 0)
		dev_err(adm->dev, "Failed to close copp %d\n", ret);

	spin_lock_irqsave(&adm->copps_list_lock, flags);
	clear_bit(c->copp_idx, &adm->copp_bitmap[c->afe_port]);
	adm->copp_topology[c->afe_port][c->copp_idx] = 0;
	list_del(&c->node);
	spin_unlock_irqrestore(&adm->copps_list_lock, flags);
	kfree(c);
}

static int q6adm_callback(struct apr_device *adev, struct apr_resp_pkt *data)
{
	struct aprv2_ibasic_rsp_result_t *result = data->payload;
	int port_idx, copp_idx;
	struct apr_hdr *hdr = &data->hdr;
	struct q6copp *copp;
	struct q6adm *adm = dev_get_drvdata(&adev->dev);

	if (!data->payload_size)
		return 0;

	copp_idx = (hdr->token) & 0XFF;
	port_idx = ((hdr->token) >> 16) & 0xFF;
	if (port_idx < 0 || port_idx >= AFE_MAX_PORTS) {
		dev_err(&adev->dev, "Invalid port idx %d token %d\n",
		       port_idx, hdr->token);
		return 0;
	}
	if (copp_idx < 0 || copp_idx >= MAX_COPPS_PER_PORT) {
		dev_err(&adev->dev, "Invalid copp idx %d token %d\n",
			copp_idx, hdr->token);
		return 0;
	}

	dev_info(adm->dev, "rsp opcode 0x%x token 0x%x size %d\n",
		 hdr->opcode, hdr->token, data->payload_size);

	switch (hdr->opcode) {
	case APR_BASIC_RSP_RESULT: {
		if (result->status != 0) {
			dev_err(&adev->dev, "cmd = 0x%x return error = 0x%x\n",
				result->opcode, result->status);
		}

		/*
		 * The token already identifies the copp; do not gate the wakeup
		 * on the opcode the DSP echoes back, or an unexpected echo turns
		 * a delivered response into a timeout. Deliver it without taking
		 * a reference: the copp may be waiting for this response while
		 * already being freed (close).
		 */
		q6adm_signal_copp(adm, port_idx, copp_idx, result);

		if (result->opcode == ADM_CMD_MATRIX_MAP_ROUTINGS_V5) {
			adm->result = *result;
			wake_up(&adm->matrix_map_wait);
		}
		return 0;
	}
	case ADM_CMDRSP_DEVICE_OPEN_V5:
	case ADM_CMDRSP_DEVICE_OPEN_V8: {
		struct adm_cmd_rsp_device_open_v5 {
			u32 status;
			u16 copp_id;
			u16 reserved;
		} __packed *open = data->payload;

		copp = q6adm_find_copp(adm, port_idx, copp_idx);
		if (!copp)
			return 0;

		if (open->copp_id == INVALID_COPP_ID) {
			dev_err(&adev->dev, "Invalid coppid rxed %d\n",
				open->copp_id);
			copp->result.status = ADSP_EBADPARAM;
			copp->result_ready = true;
			wake_up(&copp->wait);
			kref_put(&copp->refcount, q6adm_free_copp);
			break;
		}
		copp->result.opcode = hdr->opcode;
		copp->result_ready = true;
		copp->id = open->copp_id;
		wake_up(&copp->wait);
		kref_put(&copp->refcount, q6adm_free_copp);
	}
	break;
	case ADM_CMDRSP_SHARED_MEM_MAP_REGIONS: {
		u32 *handle = data->payload;

		dev_info(adm->dev, "map rsp payload[0]=0x%x size %d\n",
			 handle[0], data->payload_size);
		adm->topo_handle = *handle;
		adm->topo_stat = 0;
		wake_up(&adm->topo_wait);
	}
	break;
	default:
		dev_err(&adev->dev, "Unknown cmd:0x%x\n",
		       hdr->opcode);
		break;
	}

	return 0;
}

static struct q6copp *q6adm_alloc_copp(struct q6adm *adm, int port_idx)
{
	struct q6copp *c;
	int idx;

	idx = find_first_zero_bit(&adm->copp_bitmap[port_idx],
				  MAX_COPPS_PER_PORT);

	if (idx >= MAX_COPPS_PER_PORT)
		return ERR_PTR(-EBUSY);

	c = kzalloc(sizeof(*c), GFP_ATOMIC);
	if (!c)
		return ERR_PTR(-ENOMEM);

	set_bit(idx, &adm->copp_bitmap[port_idx]);
	c->copp_idx = idx;
	c->afe_port = port_idx;
	c->adm = adm;

	init_waitqueue_head(&c->wait);

	return c;
}

static struct q6copp *q6adm_find_matching_copp(struct q6adm *adm,
					       int port_id, int topology,
					       int mode, int rate,
					       int channel_mode, int bit_width,
					       int app_type)
{
	struct q6copp *c;
	struct q6copp *ret = NULL;
	unsigned long flags;

	spin_lock_irqsave(&adm->copps_list_lock, flags);

	list_for_each_entry(c, &adm->copps_list, node) {
		if ((port_id == c->afe_port) && (topology == c->topology) &&
		    (mode == c->mode) && (rate == c->rate) &&
		    (bit_width == c->bit_width) && (app_type == c->app_type)) {
			if (kref_get_unless_zero(&c->refcount))
				ret = c;
		}
	}
	spin_unlock_irqrestore(&adm->copps_list_lock, flags);

	return ret;
}

static int q6adm_device_open_v8(struct q6adm *adm, struct q6copp *copp,
				int port_id, int path, int topology,
				int channel_mode, int bit_width, int rate)
{
	struct q6adm_cmd_device_open_v8 *open;
	struct q6adm_device_ep_payload_v8 *ep;
	struct apr_pkt *pkt;
	int afe_port = q6afe_get_port_id(port_id);
	int ep_size, ret, pkt_size;
	void *p;

	if (afe_port < 0)
		return -EINVAL;

	ep_size = 8 + roundup(channel_mode & 0x00FF, 4);
	pkt_size = APR_HDR_SIZE + sizeof(*open) + ep_size;
	p = kzalloc(pkt_size, GFP_KERNEL);
	if (!p)
		return -ENOMEM;

	pkt = p;
	open = p + APR_HDR_SIZE;
	ep = (void *)open + sizeof(*open);
	pkt->hdr.hdr_field = APR_HDR_FIELD(APR_MSG_TYPE_SEQ_CMD,
					  APR_HDR_LEN(APR_HDR_SIZE),
					  APR_PKT_VER);
	pkt->hdr.pkt_size = pkt_size;
	pkt->hdr.src_port = afe_port;
	pkt->hdr.dest_port = afe_port;
	pkt->hdr.token = port_id << 16 | copp->copp_idx;
	pkt->hdr.opcode = ADM_CMD_DEVICE_OPEN_V8;
	open->flags = ADM_LEGACY_DEVICE_SESSION;
	open->mode_of_operation = path;
	open->topology_id = topology;
	open->endpoint_id_1 = afe_port;
	open->endpoint_id_2 = 0xFFFF;
	open->endpoint_id_3 = 0xFFFF;
	ep->dev_num_channel = channel_mode & 0x00FF;
	ep->bit_width = bit_width;
	ep->sample_rate = rate;

	ret = q6dsp_map_channels(&ep->dev_channel_mapping[0], channel_mode);
	if (ret)
		goto err;

	ret = q6adm_apr_send_copp_pkt(adm, copp, pkt, ADM_CMDRSP_DEVICE_OPEN_V8);
err:
	kfree(p);
	return ret;
}

static int q6adm_device_open(struct q6adm *adm, struct q6copp *copp,
			     int port_id, int path, int topology,
			     int channel_mode, int bit_width, int rate)
{
	struct q6adm_cmd_device_open_v5 *open;
	int afe_port = q6afe_get_port_id(port_id);
	struct apr_pkt *pkt;
	void *p;
	int ret, pkt_size;

	if (adm->ainfo.api_version >= ADSP_ADM_API_VERSION_V3)
		return q6adm_device_open_v8(adm, copp, port_id, path, topology,
					    channel_mode, bit_width, rate);

	pkt_size = APR_HDR_SIZE + sizeof(*open);
	p = kzalloc(pkt_size, GFP_KERNEL);
	if (!p)
		return -ENOMEM;

	pkt = p;
	open = p + APR_HDR_SIZE;
	pkt->hdr.hdr_field = APR_HDR_FIELD(APR_MSG_TYPE_SEQ_CMD,
					   APR_HDR_LEN(APR_HDR_SIZE),
					   APR_PKT_VER);
	pkt->hdr.pkt_size = pkt_size;
	pkt->hdr.src_port = afe_port;
	pkt->hdr.dest_port = afe_port;
	pkt->hdr.token = port_id << 16 | copp->copp_idx;
	pkt->hdr.opcode = ADM_CMD_DEVICE_OPEN_V5;
	open->flags = ADM_LEGACY_DEVICE_SESSION;
	open->mode_of_operation = path;
	open->endpoint_id_1 = afe_port;
	open->topology_id = topology;
	open->dev_num_channel = channel_mode & 0x00FF;
	open->bit_width = bit_width;
	open->sample_rate = rate;

	ret = q6dsp_map_channels(&open->dev_channel_mapping[0],
				 channel_mode);
	if (ret)
		goto err;

	ret = q6adm_apr_send_copp_pkt(adm, copp, pkt,
				      ADM_CMDRSP_DEVICE_OPEN_V5);

err:
	kfree(pkt);
	return ret;
}

/**
 * q6adm_open() - open adm and grab a free copp
 *
 * @dev: Pointer to adm child device.
 * @port_id: port id
 * @path: playback or capture path.
 * @rate: rate at which copp is required.
 * @channel_mode: channel mode
 * @topology: adm topology id
 * @perf_mode: performace mode.
 * @bit_width: audio sample bit width
 * @app_type: Application type.
 * @acdb_id: ACDB id
 *
 * Return: Will be an negative on error or a valid copp pointer on success.
 */
struct q6copp *q6adm_open(struct device *dev, int port_id, int path, int rate,
	       int channel_mode, int topology, int perf_mode,
	       uint16_t bit_width, int app_type, int acdb_id)
{
	struct q6adm *adm = dev_get_drvdata(dev->parent);
	struct q6copp *copp;
	unsigned long flags;
	int ret = 0;
	int default_topology = topology;

	if (port_id < 0 || port_id >= AFE_MAX_PORTS) {
		dev_err(dev, "Invalid port_id %d\n", port_id);
		return ERR_PTR(-EINVAL);
	}

	if (copp_topology && topology == ADM_NULL_COPP_TOPOLOGY) {
		dev_info(dev, "copp topology override 0x%x (was 0x%x)\n",
			 copp_topology, topology);
		topology = copp_topology;
	}

	if (adm->adm_dead) {
		dev_err(dev, "ADM is dead, refusing to open\n");
		return ERR_PTR(-ENODEV);
	}

	copp = q6adm_find_matching_copp(adm, port_id, topology, perf_mode,
				      rate, channel_mode, bit_width, app_type);
	if (copp) {
		dev_err(dev, "Found Matching Copp 0x%x\n", copp->copp_idx);
		return copp;
	}

	spin_lock_irqsave(&adm->copps_list_lock, flags);
	copp = q6adm_alloc_copp(adm, port_id);
	if (IS_ERR(copp)) {
		spin_unlock_irqrestore(&adm->copps_list_lock, flags);
		return ERR_CAST(copp);
	}

	adm->copp_topology[port_id][copp->copp_idx] = topology;
	list_add_tail(&copp->node, &adm->copps_list);
	spin_unlock_irqrestore(&adm->copps_list_lock, flags);

	kref_init(&copp->refcount);
	copp->topology = topology;
	copp->mode = perf_mode;
	copp->path = path;
	copp->rate = rate;
	copp->channels = channel_mode;
	copp->bit_width = bit_width;
	copp->app_type = app_type;
	copp->acdb_id = acdb_id;

	ret = q6adm_device_open(adm, copp, port_id, path, topology,
				channel_mode, bit_width, rate);
	if (ret < 0 && topology != default_topology && !adm->adm_dead) {
		dev_warn(adm->dev,
			 "open with topology 0x%x failed %d, retry 0x%x\n",
			 topology, ret, default_topology);
		topology = default_topology;
		copp->topology = topology;
		adm->copp_topology[port_id][copp->copp_idx] = topology;
		ret = q6adm_device_open(adm, copp, port_id, path, topology,
					channel_mode, bit_width, rate);
	}
	if (ret < 0) {
		kref_put(&copp->refcount, q6adm_free_copp);
		return ERR_PTR(ret);
	}

	return copp;
}
EXPORT_SYMBOL_GPL(q6adm_open);

/**
 * q6adm_get_copp_id() - get copp index
 *
 * @copp: Pointer to valid copp
 *
 * Return: Will be an negative on error or a valid copp index on success.
 **/
int q6adm_get_copp_id(struct q6copp *copp)
{
	if (!copp)
		return -EINVAL;

	return copp->copp_idx;
}
EXPORT_SYMBOL_GPL(q6adm_get_copp_id);

/**
 * q6adm_matrix_map() - Map asm streams and afe ports using payload
 *
 * @dev: Pointer to adm child device.
 * @path: playback or capture path.
 * @payload_map: map between session id and afe ports.
 * @perf_mode: Performace mode.
 *
 * Return: Will be an negative on error or a zero on success.
 */
int q6adm_matrix_map(struct device *dev, int path,
		     struct route_payload payload_map, int perf_mode)
{
	struct q6adm *adm = dev_get_drvdata(dev->parent);
	struct q6adm_cmd_matrix_map_routings_v5 *route;
	struct q6adm_session_map_node_v5 *node;
	struct apr_pkt *pkt;
	uint16_t *copps_list;
	int pkt_size, ret, i, copp_idx;
	void *matrix_map;
	struct q6copp *copp;

	/* Assumes port_ids have already been validated during adm_open */
	pkt_size = (APR_HDR_SIZE + sizeof(*route) +  sizeof(*node) +
		    (sizeof(uint32_t) * payload_map.num_copps));

	matrix_map = kzalloc(pkt_size, GFP_KERNEL);
	if (!matrix_map)
		return -ENOMEM;

	pkt = matrix_map;
	route = matrix_map + APR_HDR_SIZE;
	node = matrix_map + APR_HDR_SIZE + sizeof(*route);
	copps_list = matrix_map + APR_HDR_SIZE + sizeof(*route) + sizeof(*node);

	pkt->hdr.hdr_field = APR_HDR_FIELD(APR_MSG_TYPE_SEQ_CMD,
					   APR_HDR_LEN(APR_HDR_SIZE),
					   APR_PKT_VER);
	pkt->hdr.pkt_size = pkt_size;
	pkt->hdr.token = 0;
	pkt->hdr.opcode = ADM_CMD_MATRIX_MAP_ROUTINGS_V5;
	route->num_sessions = 1;

	switch (path) {
	case ADM_PATH_PLAYBACK:
		route->matrix_id = ADM_MATRIX_ID_AUDIO_RX;
		break;
	case ADM_PATH_LIVE_REC:
		route->matrix_id = ADM_MATRIX_ID_AUDIO_TX;
		break;
	default:
		dev_err(dev, "Wrong path set[%d]\n", path);
		break;
	}

	node->session_id = payload_map.session_id;
	node->num_copps = payload_map.num_copps;

	for (i = 0; i < payload_map.num_copps; i++) {
		int port_idx = payload_map.port_id[i];

		if (port_idx < 0) {
			dev_err(dev, "Invalid port_id %d\n",
				payload_map.port_id[i]);
			kfree(pkt);
			return -EINVAL;
		}
		copp_idx = payload_map.copp_idx[i];

		copp = q6adm_find_copp(adm, port_idx, copp_idx);
		if (!copp) {
			kfree(pkt);
			return -EINVAL;
		}

		copps_list[i] = copp->id;
		kref_put(&copp->refcount, q6adm_free_copp);
	}

	mutex_lock(&adm->lock);
	adm->result.status = 0;
	adm->result.opcode = 0;

	ret = apr_send_pkt(adm->apr, pkt);
	if (ret < 0) {
		dev_err(dev, "routing for stream %d failed ret %d\n",
		       payload_map.session_id, ret);
		goto fail_cmd;
	}
	ret = wait_event_timeout(adm->matrix_map_wait,
				 adm->result.opcode == pkt->hdr.opcode,
				 msecs_to_jiffies(TIMEOUT_MS));
	if (!ret) {
		dev_err(dev, "routing for stream %d failed\n",
		       payload_map.session_id);
		ret = -ETIMEDOUT;
		goto fail_cmd;
	} else if (adm->result.status > 0) {
		dev_err(dev, "DSP returned error[%d]\n",
			adm->result.status);
		ret = -EINVAL;
		goto fail_cmd;
	}

fail_cmd:
	mutex_unlock(&adm->lock);
	kfree(pkt);

	/*
	 * Stock sends the audproc/persistent/audvol PP calibration only
	 * after the ADM acknowledged the routing. Sending it before the
	 * matrix map is set up makes the ADM reject the parameter set.
	 */
	if (ret >= 0) {
		for (i = 0; i < payload_map.num_copps; i++) {
			copp = q6adm_find_copp(adm, payload_map.port_id[i],
					       payload_map.copp_idx[i]);
			if (!copp)
				continue;
			adm_send_cal(adm, payload_map.port_id[i],
				     payload_map.copp_idx[i], copp->path,
				     copp->app_type, copp->acdb_id, copp->rate);
			kref_put(&copp->refcount, q6adm_free_copp);
		}
	}

	return ret;
}
EXPORT_SYMBOL_GPL(q6adm_matrix_map);

/**
 * q6adm_close() - Close adm copp
 *
 * @dev: Pointer to adm child device.
 * @copp: pointer to previously opened copp
 *
 * Return: Will be an negative on error or a zero on success.
 */
int q6adm_close(struct device *dev, struct q6copp *copp)
{
	kref_put(&copp->refcount, q6adm_free_copp);

	return 0;
}
EXPORT_SYMBOL_GPL(q6adm_close);

static int q6adm_probe(struct apr_device *adev)
{
	struct device *dev = &adev->dev;
	struct q6adm *adm;
	int ret;

	adm = devm_kzalloc(dev, sizeof(*adm), GFP_KERNEL);
	if (!adm)
		return -ENOMEM;

	adm->apr = adev;
	dev_set_drvdata(dev, adm);
	adm->dev = dev;
	q6adm_ctx = adm;
	q6core_get_svc_api_info(adev->svc_id, &adm->ainfo);
	dev_info(&adev->dev, "ADM api version %u\n", adm->ainfo.api_version);
	mutex_init(&adm->lock);
	mutex_init(&adm->map_lock);
	mutex_init(&adm->pp_lock);
	init_waitqueue_head(&adm->matrix_map_wait);
	init_waitqueue_head(&adm->topo_wait);

	INIT_LIST_HEAD(&adm->copps_list);
	spin_lock_init(&adm->copps_list_lock);
	spin_lock_init(&adm->ev_lock);

	debugfs_create_file("adm_pp_send", 0200, NULL, adm,
			    &adm_pp_send_fops);

	ret = q6cal_register(ARRAY_SIZE(adm_cal_registrations),
			     adm_cal_registrations);
	if (ret) {
		dev_err(dev, "failed to register calibration clients: %d\n",
			ret);
		q6adm_ctx = NULL;
		return ret;
	}

	ret = devm_of_platform_populate(dev);
	if (ret) {
		q6cal_deregister(ARRAY_SIZE(adm_cal_registrations),
				 adm_cal_registrations);
		q6adm_ctx = NULL;
	}

	return ret;
}

static void q6adm_remove(struct apr_device *adev)
{
	q6cal_deregister(ARRAY_SIZE(adm_cal_registrations),
			 adm_cal_registrations);
	q6adm_ctx = NULL;
}

#ifdef CONFIG_OF
static const struct of_device_id q6adm_device_id[]  = {
	{ .compatible = "qcom,q6adm" },
	{},
};
MODULE_DEVICE_TABLE(of, q6adm_device_id);
#endif

static struct apr_driver qcom_q6adm_driver = {
	.probe = q6adm_probe,
	.remove = q6adm_remove,
	.callback = q6adm_callback,
	.driver = {
		.name = "qcom-q6adm",
		.of_match_table = of_match_ptr(q6adm_device_id),
	},
};

module_apr_driver(qcom_q6adm_driver);
MODULE_DESCRIPTION("Q6 Audio Device Manager");
MODULE_LICENSE("GPL v2");
