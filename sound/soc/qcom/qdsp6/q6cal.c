// SPDX-License-Identifier: GPL-2.0-only
/*
 * Qualcomm q6dsp audio calibration client.
 *
 * Userspace (the audio HAL) stores ACDB calibration payloads in shared
 * memory and hands them over through /dev/msm_audio_cal. The q6dsp drivers
 * register callbacks per calibration type; this driver keeps the callbacks,
 * the calibration blocks and the imported dma-buf memory.
 */

#include <linux/compat.h>
#include <linux/debugfs.h>
#include <linux/dma-buf.h>
#include <linux/dma-mapping.h>
#include <linux/fs.h>
#include <linux/iosys-map.h>
#include <linux/kernel.h>
#include <linux/minmax.h>
#include <linux/miscdevice.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/scatterlist.h>
#include <linux/seq_file.h>
#include <linux/slab.h>
#include <linux/types.h>
#include <linux/uaccess.h>

#include "q6cal.h"

struct q6cal_client {
	struct list_head list;
	struct q6cal_registration reg;
};

struct q6cal_block {
	struct list_head list;
	int32_t buffer_number;
	size_t size;
	size_t map_size;
	struct dma_buf *dma_buf;
	struct dma_buf_attachment *attach;
	struct sg_table *sgt;
	struct iosys_map map;
	phys_addr_t paddr;
	void *cal_info;
	void *client_info;
	size_t client_info_size;
	bool stale;
};

struct q6cal_type_data {
	struct mutex ioctl_lock;
	struct mutex block_lock;
	struct list_head clients;
	struct list_head blocks;
};

static struct q6cal_type_data q6cal_types[MAX_CAL_TYPES];
static DEFINE_MUTEX(q6cal_init_lock);
static bool q6cal_initialized;

static DEFINE_MUTEX(q6cal_common_lock);
static int q6cal_ref_count;

static struct miscdevice q6cal_misc = {
	.minor = MISC_DYNAMIC_MINOR,
	.name = "msm_audio_cal",
};

static void q6cal_setup_types(void)
{
	int i;

	mutex_lock(&q6cal_init_lock);
	if (q6cal_initialized)
		goto unlock;

	for (i = 0; i < MAX_CAL_TYPES; i++) {
		mutex_init(&q6cal_types[i].ioctl_lock);
		mutex_init(&q6cal_types[i].block_lock);
		INIT_LIST_HEAD(&q6cal_types[i].clients);
		INIT_LIST_HEAD(&q6cal_types[i].blocks);
	}
	q6cal_initialized = true;
unlock:
	mutex_unlock(&q6cal_init_lock);
}

static size_t q6cal_info_size(int32_t cal_type)
{
	size_t size = 0;
	size_t size1, size2;

	switch (cal_type) {
	case CVP_VOC_RX_TOPOLOGY_CAL_TYPE:
	case CVP_VOC_TX_TOPOLOGY_CAL_TYPE:
		size = sizeof(struct audio_cal_info_voc_top);
		break;
	case CVP_VOCPROC_STATIC_CAL_TYPE:
		size = sizeof(struct audio_cal_info_vocproc);
		break;
	case CVP_VOCPROC_DYNAMIC_CAL_TYPE:
		size = sizeof(struct audio_cal_info_vocvol);
		break;
	case CVS_VOCSTRM_STATIC_CAL_TYPE:
		size = 0;
		break;
	case CVP_VOCDEV_CFG_CAL_TYPE:
		size = sizeof(struct audio_cal_info_vocdev_cfg);
		break;
	case CVP_VOCPROC_STATIC_COL_CAL_TYPE:
	case CVP_VOCPROC_DYNAMIC_COL_CAL_TYPE:
	case CVS_VOCSTRM_STATIC_COL_CAL_TYPE:
		size = sizeof(struct audio_cal_info_voc_col);
		break;
	case ADM_TOPOLOGY_CAL_TYPE:
	case ADM_LSM_TOPOLOGY_CAL_TYPE:
		size = sizeof(struct audio_cal_info_adm_top);
		break;
	case ADM_CUST_TOPOLOGY_CAL_TYPE:
	case CORE_CUSTOM_TOPOLOGIES_CAL_TYPE:
		size = 0;
		break;
	case ADM_AUDPROC_CAL_TYPE:
	case ADM_LSM_AUDPROC_CAL_TYPE:
	case ADM_LSM_AUDPROC_PERSISTENT_CAL_TYPE:
	case ADM_AUDPROC_PERSISTENT_CAL_TYPE:
		size = sizeof(struct audio_cal_info_audproc);
		break;
	case ADM_AUDVOL_CAL_TYPE:
	case ADM_RTAC_AUDVOL_CAL_TYPE:
		size = sizeof(struct audio_cal_info_audvol);
		break;
	case ASM_TOPOLOGY_CAL_TYPE:
		size = sizeof(struct audio_cal_info_asm_top);
		break;
	case ASM_CUST_TOPOLOGY_CAL_TYPE:
		size = 0;
		break;
	case ASM_AUDSTRM_CAL_TYPE:
		size = sizeof(struct audio_cal_info_audstrm);
		break;
	case AFE_TOPOLOGY_CAL_TYPE:
	case AFE_LSM_TOPOLOGY_CAL_TYPE:
		size = sizeof(struct audio_cal_info_afe_top);
		break;
	case AFE_CUST_TOPOLOGY_CAL_TYPE:
		size = 0;
		break;
	case AFE_COMMON_RX_CAL_TYPE:
		size = sizeof(struct audio_cal_info_afe);
		break;
	case AFE_COMMON_TX_CAL_TYPE:
	case AFE_LSM_TX_CAL_TYPE:
		size = sizeof(struct audio_cal_info_afe);
		break;
	case AFE_FB_SPKR_PROT_CAL_TYPE:
		size = sizeof(struct audio_cal_info_spk_prot_cfg);
		break;
	case AFE_FB_SPKR_PROT_TH_VI_CAL_TYPE:
		/*
		 * The get and set parameter structures differ in size, use the
		 * largest of them.
		 */
		size1 = max(sizeof(struct audio_cal_info_sp_th_vi_ftm_cfg),
			    sizeof(struct audio_cal_info_sp_th_vi_param));
		size2 = max(sizeof(struct audio_cal_info_sp_th_vi_v_vali_cfg),
			    sizeof(struct audio_cal_info_sp_th_vi_v_vali_param));
		size = max(size1, size2);
		break;
	case AFE_FB_SPKR_PROT_EX_VI_CAL_TYPE:
		size = max(sizeof(struct audio_cal_info_sp_ex_vi_ftm_cfg),
			   sizeof(struct audio_cal_info_sp_ex_vi_param));
		break;
	case AFE_FB_SPKR_PROT_V4_EX_VI_CAL_TYPE:
		size = sizeof(struct audio_cal_info_sp_v4_ex_vi_param);
		break;
	case AFE_ANC_CAL_TYPE:
		size = 0;
		break;
	case AFE_AANC_CAL_TYPE:
		size = sizeof(struct audio_cal_info_aanc);
		break;
	case AFE_HW_DELAY_CAL_TYPE:
		size = sizeof(struct audio_cal_info_hw_delay);
		break;
	case AFE_SIDETONE_CAL_TYPE:
		size = sizeof(struct audio_cal_info_sidetone);
		break;
	case AFE_SIDETONE_IIR_CAL_TYPE:
		size = sizeof(struct audio_cal_info_sidetone_iir);
		break;
	case LSM_CUST_TOPOLOGY_CAL_TYPE:
		size = 0;
		break;
	case LSM_TOPOLOGY_CAL_TYPE:
		size = sizeof(struct audio_cal_info_lsm_top);
		break;
	case LSM_CAL_TYPE:
		size = sizeof(struct audio_cal_info_lsm);
		break;
	case ADM_RTAC_INFO_CAL_TYPE:
	case VOICE_RTAC_INFO_CAL_TYPE:
	case ADM_RTAC_APR_CAL_TYPE:
	case ASM_RTAC_APR_CAL_TYPE:
	case VOICE_RTAC_APR_CAL_TYPE:
	case MAD_CAL_TYPE:
		size = 0;
		break;
	case ULP_AFE_CAL_TYPE:
		size = sizeof(struct audio_cal_info_afe);
		break;
	case ULP_LSM_CAL_TYPE:
		size = sizeof(struct audio_cal_info_lsm);
		break;
	case AUDIO_CORE_METAINFO_CAL_TYPE:
		size = sizeof(struct audio_cal_info_metainfo);
		break;
	case SRS_TRUMEDIA_CAL_TYPE:
		size = 0;
		break;
	default:
		pr_err("q6cal: invalid cal type %d\n", cal_type);
		break;
	}
	return size;
}

static size_t q6cal_user_type_size(int32_t cal_type)
{
	size_t size = 0;

	switch (cal_type) {
	case CVP_VOC_RX_TOPOLOGY_CAL_TYPE:
	case CVP_VOC_TX_TOPOLOGY_CAL_TYPE:
		size = sizeof(struct audio_cal_type_voc_top);
		break;
	case CVP_VOCPROC_STATIC_CAL_TYPE:
		size = sizeof(struct audio_cal_type_vocproc);
		break;
	case CVP_VOCPROC_DYNAMIC_CAL_TYPE:
		size = sizeof(struct audio_cal_type_vocvol);
		break;
	case CVS_VOCSTRM_STATIC_CAL_TYPE:
		size = sizeof(struct audio_cal_type_basic);
		break;
	case CVP_VOCDEV_CFG_CAL_TYPE:
		size = sizeof(struct audio_cal_type_vocdev_cfg);
		break;
	case CVP_VOCPROC_STATIC_COL_CAL_TYPE:
	case CVP_VOCPROC_DYNAMIC_COL_CAL_TYPE:
	case CVS_VOCSTRM_STATIC_COL_CAL_TYPE:
		size = sizeof(struct audio_cal_type_voc_col);
		break;
	case ADM_TOPOLOGY_CAL_TYPE:
	case ADM_LSM_TOPOLOGY_CAL_TYPE:
		size = sizeof(struct audio_cal_type_adm_top);
		break;
	case ADM_CUST_TOPOLOGY_CAL_TYPE:
	case CORE_CUSTOM_TOPOLOGIES_CAL_TYPE:
		size = sizeof(struct audio_cal_type_basic);
		break;
	case ADM_AUDPROC_CAL_TYPE:
	case ADM_LSM_AUDPROC_CAL_TYPE:
	case ADM_LSM_AUDPROC_PERSISTENT_CAL_TYPE:
	case ADM_AUDPROC_PERSISTENT_CAL_TYPE:
		size = sizeof(struct audio_cal_type_audproc);
		break;
	case ADM_AUDVOL_CAL_TYPE:
	case ADM_RTAC_AUDVOL_CAL_TYPE:
		size = sizeof(struct audio_cal_type_audvol);
		break;
	case ASM_TOPOLOGY_CAL_TYPE:
		size = sizeof(struct audio_cal_type_asm_top);
		break;
	case ASM_CUST_TOPOLOGY_CAL_TYPE:
		size = sizeof(struct audio_cal_type_basic);
		break;
	case ASM_AUDSTRM_CAL_TYPE:
		size = sizeof(struct audio_cal_type_audstrm);
		break;
	case AFE_TOPOLOGY_CAL_TYPE:
	case AFE_LSM_TOPOLOGY_CAL_TYPE:
		size = sizeof(struct audio_cal_type_afe_top);
		break;
	case AFE_CUST_TOPOLOGY_CAL_TYPE:
		size = sizeof(struct audio_cal_type_basic);
		break;
	case AFE_COMMON_RX_CAL_TYPE:
	case AFE_COMMON_TX_CAL_TYPE:
	case AFE_LSM_TX_CAL_TYPE:
		size = sizeof(struct audio_cal_type_afe);
		break;
	case AFE_FB_SPKR_PROT_CAL_TYPE:
		size = sizeof(struct audio_cal_type_fb_spk_prot_cfg);
		break;
	case AFE_FB_SPKR_PROT_TH_VI_CAL_TYPE:
		size = max(sizeof(struct audio_cal_type_sp_th_vi_ftm_cfg),
			   sizeof(struct audio_cal_type_sp_th_vi_param));
		break;
	case AFE_FB_SPKR_PROT_EX_VI_CAL_TYPE:
		size = max(sizeof(struct audio_cal_type_sp_ex_vi_ftm_cfg),
			   sizeof(struct audio_cal_type_sp_ex_vi_param));
		break;
	case AFE_FB_SPKR_PROT_V4_EX_VI_CAL_TYPE:
		size = sizeof(struct audio_cal_type_sp_v4_ex_vi_param);
		break;
	case AFE_ANC_CAL_TYPE:
		size = 0;
		break;
	case AFE_AANC_CAL_TYPE:
		size = sizeof(struct audio_cal_type_aanc);
		break;
	case AFE_HW_DELAY_CAL_TYPE:
		size = sizeof(struct audio_cal_type_hw_delay);
		break;
	case AFE_SIDETONE_CAL_TYPE:
		size = sizeof(struct audio_cal_type_sidetone);
		break;
	case AFE_SIDETONE_IIR_CAL_TYPE:
		size = sizeof(struct audio_cal_type_sidetone_iir);
		break;
	case LSM_CUST_TOPOLOGY_CAL_TYPE:
		size = sizeof(struct audio_cal_type_basic);
		break;
	case LSM_TOPOLOGY_CAL_TYPE:
	case ULP_LSM_TOPOLOGY_ID_CAL_TYPE:
		size = sizeof(struct audio_cal_type_lsm_top);
		break;
	case LSM_CAL_TYPE:
		size = sizeof(struct audio_cal_type_lsm);
		break;
	case ADM_RTAC_INFO_CAL_TYPE:
	case VOICE_RTAC_INFO_CAL_TYPE:
	case ADM_RTAC_APR_CAL_TYPE:
	case ASM_RTAC_APR_CAL_TYPE:
	case VOICE_RTAC_APR_CAL_TYPE:
	case MAD_CAL_TYPE:
		size = 0;
		break;
	case ULP_AFE_CAL_TYPE:
		size = sizeof(struct audio_cal_type_afe);
		break;
	case ULP_LSM_CAL_TYPE:
		size = sizeof(struct audio_cal_type_lsm);
		break;
	case AUDIO_CORE_METAINFO_CAL_TYPE:
		size = sizeof(struct audio_cal_type_metainfo);
		break;
	case SRS_TRUMEDIA_CAL_TYPE:
		size = 0;
		break;
	default:
		pr_err("q6cal: invalid cal type %d\n", cal_type);
		break;
	}
	return size;
}

static int q6cal_map_memory(struct q6cal_block *cal_block, int fd)
{
	struct dma_buf_attachment *attach;
	struct sg_table *sgt;
	struct dma_buf *dma_buf;
	int ret;

	dma_buf = dma_buf_get(fd);
	if (IS_ERR(dma_buf)) {
		pr_err("q6cal: failed to get dma_buf for fd %d: %ld\n", fd,
		       PTR_ERR(dma_buf));
		return PTR_ERR(dma_buf);
	}

	attach = dma_buf_attach(dma_buf, q6cal_misc.this_device);
	if (IS_ERR(attach)) {
		ret = PTR_ERR(attach);
		goto err_put;
	}

	sgt = dma_buf_map_attachment_unlocked(attach, DMA_BIDIRECTIONAL);
	if (IS_ERR(sgt)) {
		ret = PTR_ERR(sgt);
		goto err_detach;
	}
	if (!sgt) {
		ret = -ENOMEM;
		goto err_detach;
	}

	ret = dma_buf_vmap_unlocked(dma_buf, &cal_block->map);
	if (ret) {
		pr_err("q6cal: failed to vmap dma_buf: %d\n", ret);
		goto err_unmap;
	}
	if (cal_block->map.is_iomem) {
		pr_err("q6cal: iomem dma_buf mappings are not supported\n");
		ret = -EINVAL;
		goto err_vunmap;
	}

	cal_block->dma_buf = dma_buf;
	cal_block->attach = attach;
	cal_block->sgt = sgt;
	cal_block->paddr = sg_dma_address(sgt->sgl);
	cal_block->map_size = dma_buf->size;

	return 0;

err_vunmap:
	dma_buf_vunmap_unlocked(dma_buf, &cal_block->map);
	memset(&cal_block->map, 0, sizeof(cal_block->map));
err_unmap:
	dma_buf_unmap_attachment_unlocked(attach, sgt, DMA_BIDIRECTIONAL);
err_detach:
	dma_buf_detach(dma_buf, attach);
err_put:
	dma_buf_put(dma_buf);
	return ret;
}

static void q6cal_unmap_memory(struct q6cal_block *cal_block)
{
	if (!cal_block->dma_buf)
		return;

	if (cal_block->map.vaddr)
		dma_buf_vunmap_unlocked(cal_block->dma_buf, &cal_block->map);
	if (cal_block->sgt)
		dma_buf_unmap_attachment_unlocked(cal_block->attach,
						  cal_block->sgt,
						  DMA_BIDIRECTIONAL);
	if (cal_block->attach)
		dma_buf_detach(cal_block->dma_buf, cal_block->attach);
	dma_buf_put(cal_block->dma_buf);

	cal_block->dma_buf = NULL;
	cal_block->attach = NULL;
	cal_block->sgt = NULL;
	memset(&cal_block->map, 0, sizeof(cal_block->map));
	cal_block->paddr = 0;
	cal_block->map_size = 0;
}

static struct q6cal_block *q6cal_find_block(struct q6cal_type_data *type,
					   int32_t buffer_number)
{
	struct q6cal_block *cal_block;

	list_for_each_entry(cal_block, &type->blocks, list)
		if (cal_block->buffer_number == buffer_number)
			return cal_block;

	return NULL;
}

static struct q6cal_block *q6cal_create_block(struct q6cal_type_data *type,
					      int32_t cal_type,
					      struct audio_cal_type_basic *basic,
					      size_t client_info_size,
					      void *client_info)
{
	struct q6cal_block *cal_block;
	int ret = 0;

	cal_block = kzalloc(sizeof(*cal_block), GFP_KERNEL);
	if (!cal_block)
		return ERR_PTR(-ENOMEM);

	INIT_LIST_HEAD(&cal_block->list);
	cal_block->buffer_number = basic->cal_hdr.buffer_number;

	if (basic->cal_data.mem_handle > 0) {
		ret = q6cal_map_memory(cal_block, basic->cal_data.mem_handle);
		if (ret)
			goto err_free;
	}

	cal_block->cal_info = kzalloc(q6cal_info_size(cal_type), GFP_KERNEL);
	if (!cal_block->cal_info) {
		ret = -ENOMEM;
		goto err_unmap;
	}

	if (client_info_size) {
		cal_block->client_info = kmalloc(client_info_size, GFP_KERNEL);
		if (!cal_block->client_info) {
			ret = -ENOMEM;
			goto err_info;
		}
		cal_block->client_info_size = client_info_size;
		if (client_info)
			memcpy(cal_block->client_info, client_info,
			       client_info_size);
	}

	list_add_tail(&cal_block->list, &type->blocks);
	return cal_block;

err_info:
	kfree(cal_block->cal_info);
err_unmap:
	q6cal_unmap_memory(cal_block);
err_free:
	kfree(cal_block);
	return ERR_PTR(ret);
}

static void q6cal_delete_block(struct q6cal_block *cal_block)
{
	list_del(&cal_block->list);
	q6cal_unmap_memory(cal_block);
	kfree(cal_block->cal_info);
	kfree(cal_block->client_info);
	kfree(cal_block);
}

static void q6cal_destroy_all_blocks(struct q6cal_type_data *type)
{
	struct q6cal_block *cal_block, *next;

	list_for_each_entry_safe(cal_block, next, &type->blocks, list)
		q6cal_delete_block(cal_block);
}

int q6cal_alloc_cal(size_t data_size, void *data, int32_t cal_type,
		    size_t client_info_size, void *client_info)
{
	struct audio_cal_type_alloc *alloc_data = data;
	struct audio_cal_type_basic *basic_data = data;
	struct q6cal_type_data *type;
	struct q6cal_block *cal_block;
	int ret = 0;

	if (cal_type < 0 || cal_type >= MAX_CAL_TYPES)
		return -EINVAL;
	if (!alloc_data || data_size < sizeof(*alloc_data))
		return -EINVAL;
	if (client_info_size && !client_info)
		return -EINVAL;
	if (alloc_data->cal_data.mem_handle < 0)
		return -EINVAL;

	type = &q6cal_types[cal_type];

	mutex_lock(&type->block_lock);
	cal_block = q6cal_find_block(type, alloc_data->cal_hdr.buffer_number);
	if (cal_block) {
		q6cal_unmap_memory(cal_block);
		cal_block->size = 0;
		if (alloc_data->cal_data.mem_handle > 0)
			ret = q6cal_map_memory(cal_block,
					       alloc_data->cal_data.mem_handle);
	} else {
		cal_block = q6cal_create_block(type, cal_type, basic_data,
					       client_info_size, client_info);
		if (IS_ERR(cal_block))
			ret = PTR_ERR(cal_block);
	}
	mutex_unlock(&type->block_lock);

	return ret;
}

int q6cal_dealloc_cal(size_t data_size, void *data, int32_t cal_type)
{
	struct audio_cal_type_dealloc *dealloc_data = data;
	struct q6cal_type_data *type;
	struct q6cal_block *cal_block;
	int ret = 0;

	if (cal_type < 0 || cal_type >= MAX_CAL_TYPES)
		return -EINVAL;
	if (!dealloc_data || data_size < sizeof(*dealloc_data))
		return -EINVAL;

	type = &q6cal_types[cal_type];

	mutex_lock(&type->block_lock);
	if ((dealloc_data->cal_data.mem_handle == -1) &&
	    (dealloc_data->cal_hdr.buffer_number == ALL_CAL_BLOCKS)) {
		q6cal_destroy_all_blocks(type);
		goto unlock;
	}
	if (dealloc_data->cal_data.mem_handle < 0) {
		ret = -EINVAL;
		goto unlock;
	}

	cal_block = q6cal_find_block(type, dealloc_data->cal_hdr.buffer_number);
	if (!cal_block) {
		pr_err("q6cal: no allocation for buffer number %d\n",
		       dealloc_data->cal_hdr.buffer_number);
		ret = -EINVAL;
		goto unlock;
	}

	q6cal_delete_block(cal_block);
unlock:
	mutex_unlock(&type->block_lock);

	return ret;
}

int q6cal_set_cal(size_t data_size, void *data, int32_t cal_type,
		  size_t client_info_size, void *client_info)
{
	struct audio_cal_type_basic *basic_data = data;
	struct q6cal_type_data *type;
	struct q6cal_block *cal_block;
	int ret = 0;

	if (cal_type < 0 || cal_type >= MAX_CAL_TYPES)
		return -EINVAL;
	if (!basic_data || data_size < sizeof(*basic_data))
		return -EINVAL;
	if (data_size > q6cal_user_type_size(cal_type))
		return -EINVAL;
	if (data_size - sizeof(*basic_data) > q6cal_info_size(cal_type))
		return -EINVAL;
	if (client_info_size && !client_info)
		return -EINVAL;

	type = &q6cal_types[cal_type];

	mutex_lock(&type->block_lock);
	cal_block = q6cal_find_block(type, basic_data->cal_hdr.buffer_number);
	if (!cal_block) {
		if (basic_data->cal_data.mem_handle > 0) {
			pr_err("q6cal: no allocation for buffer number %d\n",
			       basic_data->cal_hdr.buffer_number);
			ret = -EINVAL;
			goto unlock;
		}
		cal_block = q6cal_create_block(type, cal_type, basic_data,
					       client_info_size, client_info);
		if (IS_ERR(cal_block)) {
			ret = PTR_ERR(cal_block);
			goto unlock;
		}
	}

	cal_block->size = basic_data->cal_data.cal_size;
	if (client_info_size) {
		if (!cal_block->client_info) {
			ret = -EINVAL;
			goto unlock;
		}
		memcpy(cal_block->client_info, client_info, client_info_size);
	}

	memcpy(cal_block->cal_info, (u8 *)data + sizeof(*basic_data),
	       data_size - sizeof(*basic_data));
	cal_block->stale = false;
unlock:
	mutex_unlock(&type->block_lock);

	return ret;
}

int q6cal_get_cal(size_t data_size, void *data, int32_t cal_type)
{
	struct audio_cal_type_basic *basic_data = data;
	struct q6cal_type_data *type;
	struct q6cal_block *cal_block;
	int ret = 0;

	if (cal_type < 0 || cal_type >= MAX_CAL_TYPES)
		return -EINVAL;
	if (!basic_data || data_size < sizeof(*basic_data))
		return -EINVAL;
	if (data_size - sizeof(*basic_data) > q6cal_info_size(cal_type))
		return -EINVAL;

	type = &q6cal_types[cal_type];

	mutex_lock(&type->block_lock);
	cal_block = q6cal_find_block(type, basic_data->cal_hdr.buffer_number);
	if (!cal_block) {
		ret = -EINVAL;
		goto unlock;
	}
	memcpy((u8 *)data + sizeof(*basic_data), cal_block->cal_info,
	       data_size - sizeof(*basic_data));
unlock:
	mutex_unlock(&type->block_lock);

	return ret;
}

size_t q6cal_block_size(struct q6cal_block *cal_block)
{
	return cal_block->size;
}

size_t q6cal_block_map_size(struct q6cal_block *cal_block)
{
	return cal_block->map_size;
}

phys_addr_t q6cal_block_paddr(struct q6cal_block *cal_block)
{
	return cal_block->paddr;
}

void *q6cal_block_data(struct q6cal_block *cal_block)
{
	return cal_block->map.vaddr;
}

void *q6cal_block_info(struct q6cal_block *cal_block)
{
	return cal_block->cal_info;
}

int q6cal_process_block(int32_t cal_type, q6cal_match_t match,
			q6cal_process_t process, void *data, bool mark_used)
{
	struct q6cal_type_data *type;
	struct q6cal_block *cal_block;
	int ret = -ENOENT;

	if (cal_type < 0 || cal_type >= MAX_CAL_TYPES || !match || !process)
		return -EINVAL;

	type = &q6cal_types[cal_type];

	mutex_lock(&type->block_lock);
	list_for_each_entry(cal_block, &type->blocks, list) {
		if (cal_block->stale)
			continue;
		if (!match(cal_block, data))
			continue;

		ret = process(cal_block, data);
		if (mark_used && !ret)
			cal_block->stale = true;
		break;
	}
	mutex_unlock(&type->block_lock);

	return ret;
}

typedef int (*q6cal_callback_t)(int32_t cal_type, size_t data_size,
			       void *data);

enum q6cal_op {
	Q6CAL_ALLOC,
	Q6CAL_DEALLOC,
	Q6CAL_PRE,
	Q6CAL_SET,
	Q6CAL_GET,
	Q6CAL_POST,
};

static q6cal_callback_t q6cal_get_callback(struct q6cal_registration *reg,
					   int op)
{
	switch (op) {
	case Q6CAL_ALLOC:
		return reg->alloc;
	case Q6CAL_DEALLOC:
		return reg->dealloc;
	case Q6CAL_PRE:
		return reg->pre_cal;
	case Q6CAL_SET:
		return reg->set_cal;
	case Q6CAL_GET:
		return reg->get_cal;
	case Q6CAL_POST:
		return reg->post_cal;
	default:
		return NULL;
	}
}

static int q6cal_call_clients(int32_t cal_type, int op, size_t data_size,
			      void *data)
{
	struct q6cal_client *client;
	q6cal_callback_t callback;
	int ret = 0;
	int ret2;

	list_for_each_entry(client, &q6cal_types[cal_type].clients, list) {
		callback = q6cal_get_callback(&client->reg, op);
		if (!callback)
			continue;

		ret2 = callback(cal_type, data_size, data);
		if (ret2 < 0) {
			pr_err("q6cal: callback failed for cal type %d: %d\n",
			       cal_type, ret2);
			ret = ret2;
		}
	}

	return ret;
}

static bool q6cal_registration_equal(const struct q6cal_registration *reg1,
				     const struct q6cal_registration *reg2)
{
	return (reg1->alloc == reg2->alloc) &&
	       (reg1->dealloc == reg2->dealloc) &&
	       (reg1->pre_cal == reg2->pre_cal) &&
	       (reg1->set_cal == reg2->set_cal) &&
	       (reg1->get_cal == reg2->get_cal) &&
	       (reg1->post_cal == reg2->post_cal);
}

int q6cal_register(int num_cal_types, struct q6cal_registration *reg_data)
{
	struct q6cal_client *client;
	int i;
	int ret = 0;

	q6cal_setup_types();

	if (!reg_data)
		return -EINVAL;
	if (num_cal_types <= 0 || num_cal_types > MAX_CAL_TYPES)
		return -EINVAL;

	for (i = 0; i < num_cal_types; i++) {
		if (reg_data[i].cal_type < 0 ||
		    reg_data[i].cal_type >= MAX_CAL_TYPES) {
			pr_err("q6cal: invalid cal type %d at index %d\n",
			       reg_data[i].cal_type, i);
			ret = -EINVAL;
			goto err;
		}

		client = kzalloc(sizeof(*client), GFP_KERNEL);
		if (!client) {
			ret = -ENOMEM;
			goto err;
		}

		client->reg = reg_data[i];

		mutex_lock(&q6cal_types[reg_data[i].cal_type].ioctl_lock);
		list_add_tail(&client->list,
			      &q6cal_types[reg_data[i].cal_type].clients);
		mutex_unlock(&q6cal_types[reg_data[i].cal_type].ioctl_lock);
	}

	return 0;
err:
	q6cal_deregister(num_cal_types, reg_data);
	return ret;
}

int q6cal_deregister(int num_cal_types, struct q6cal_registration *reg_data)
{
	struct q6cal_client *client, *tmp;
	int i;
	int ret = 0;

	q6cal_setup_types();

	if (!reg_data)
		return -EINVAL;
	if (num_cal_types <= 0 || num_cal_types > MAX_CAL_TYPES)
		return -EINVAL;

	for (i = 0; i < num_cal_types; i++) {
		if (reg_data[i].cal_type < 0 ||
		    reg_data[i].cal_type >= MAX_CAL_TYPES) {
			ret = -EINVAL;
			continue;
		}

		mutex_lock(&q6cal_types[reg_data[i].cal_type].ioctl_lock);
		list_for_each_entry_safe(client, tmp,
					 &q6cal_types[reg_data[i].cal_type].clients,
					 list) {
			if (!q6cal_registration_equal(&client->reg,
						      &reg_data[i]))
				continue;
			list_del(&client->list);
			kfree(client);
			break;
		}
		mutex_unlock(&q6cal_types[reg_data[i].cal_type].ioctl_lock);
	}

	return ret;
}

static int q6cal_open(struct inode *inode, struct file *file)
{
	mutex_lock(&q6cal_common_lock);
	q6cal_ref_count++;
	mutex_unlock(&q6cal_common_lock);

	return 0;
}

static void q6cal_dealloc_all_clients(void)
{
	struct audio_cal_type_dealloc dealloc_data;
	int i;

	memset(&dealloc_data, 0, sizeof(dealloc_data));
	dealloc_data.cal_hdr.version = VERSION_0_0;
	dealloc_data.cal_hdr.buffer_number = ALL_CAL_BLOCKS;
	dealloc_data.cal_data.mem_handle = -1;

	for (i = 0; i < MAX_CAL_TYPES; i++) {
		mutex_lock(&q6cal_types[i].ioctl_lock);
		q6cal_call_clients(i, Q6CAL_DEALLOC, sizeof(dealloc_data),
				   &dealloc_data);
		mutex_unlock(&q6cal_types[i].ioctl_lock);
	}
}

static int q6cal_release(struct inode *inode, struct file *file)
{
	mutex_lock(&q6cal_common_lock);
	q6cal_ref_count--;
	if (q6cal_ref_count <= 0) {
		q6cal_ref_count = 0;
		q6cal_dealloc_all_clients();
	}
	mutex_unlock(&q6cal_common_lock);

	return 0;
}

static long q6cal_shared_ioctl(struct file *file, unsigned int cmd,
			       void __user *arg)
{
	struct audio_cal_basic *data = NULL;
	size_t max_cal_type_size;
	int32_t cal_type_size;
	int32_t size;
	int ret = 0;

	switch (cmd) {
	case AUDIO_ALLOCATE_CALIBRATION:
	case AUDIO_DEALLOCATE_CALIBRATION:
	case AUDIO_PREPARE_CALIBRATION:
	case AUDIO_SET_CALIBRATION:
	case AUDIO_GET_CALIBRATION:
	case AUDIO_POST_CALIBRATION:
		break;
	default:
		pr_err("q6cal: unknown ioctl 0x%x\n", cmd);
		return -EFAULT;
	}

	if (copy_from_user(&size, arg, sizeof(size))) {
		pr_err("q6cal: could not copy size from user\n");
		return -EFAULT;
	}
	if (size < (int32_t)sizeof(struct audio_cal_basic) ||
	    size > MAX_IOCTL_CMD_SIZE) {
		pr_err("q6cal: invalid size %d, min %zu max %d\n", size,
		       sizeof(struct audio_cal_basic), MAX_IOCTL_CMD_SIZE);
		return -EINVAL;
	}

	data = kmalloc(size, GFP_KERNEL);
	if (!data)
		return -ENOMEM;

	if (copy_from_user(data, arg, size)) {
		pr_err("q6cal: could not copy data from user\n");
		ret = -EFAULT;
		goto done;
	}
	if (data->hdr.cal_type < 0 || data->hdr.cal_type >= MAX_CAL_TYPES) {
		pr_err("q6cal: invalid cal type %d\n", data->hdr.cal_type);
		ret = -EINVAL;
		goto done;
	}

	cal_type_size = data->hdr.cal_type_size;
	max_cal_type_size = q6cal_user_type_size(data->hdr.cal_type);
	pr_info("q6cal: ioctl cmd=%u cal_type=%d size=%d buf=%d mem=%d cal_size=%d\n",
		_IOC_NR(cmd), data->hdr.cal_type, cal_type_size,
		data->cal_type.cal_hdr.buffer_number,
		data->cal_type.cal_data.mem_handle,
		data->cal_type.cal_data.cal_size);
	if (cal_type_size < (int32_t)sizeof(struct audio_cal_type_basic) ||
	    (size_t)cal_type_size > max_cal_type_size) {
		pr_err("q6cal: invalid cal type size %d, max %zu\n",
		       cal_type_size, max_cal_type_size);
		ret = -EINVAL;
		goto done;
	}
	if (data->cal_type.cal_hdr.buffer_number < 0) {
		pr_err("q6cal: invalid buffer number %d for cal type %d\n",
		       data->cal_type.cal_hdr.buffer_number,
		       data->hdr.cal_type);
		ret = -EINVAL;
		goto done;
	}
	if (cal_type_size + (int32_t)sizeof(data->hdr) > size) {
		pr_err("q6cal: cal type size %d exceeds user buffer size %d\n",
		       cal_type_size, size);
		ret = -EFAULT;
		goto done;
	}

	mutex_lock(&q6cal_types[data->hdr.cal_type].ioctl_lock);

	switch (cmd) {
	case AUDIO_ALLOCATE_CALIBRATION:
		ret = q6cal_call_clients(data->hdr.cal_type, Q6CAL_ALLOC,
					 data->hdr.cal_type_size,
					 &data->cal_type);
		break;
	case AUDIO_DEALLOCATE_CALIBRATION:
		ret = q6cal_call_clients(data->hdr.cal_type, Q6CAL_DEALLOC,
					 data->hdr.cal_type_size,
					 &data->cal_type);
		break;
	case AUDIO_PREPARE_CALIBRATION:
		ret = q6cal_call_clients(data->hdr.cal_type, Q6CAL_PRE,
					 data->hdr.cal_type_size,
					 &data->cal_type);
		break;
	case AUDIO_SET_CALIBRATION:
		ret = q6cal_call_clients(data->hdr.cal_type, Q6CAL_SET,
					 data->hdr.cal_type_size,
					 &data->cal_type);
		break;
	case AUDIO_GET_CALIBRATION:
		ret = q6cal_call_clients(data->hdr.cal_type, Q6CAL_GET,
					 data->hdr.cal_type_size,
					 &data->cal_type);
		break;
	case AUDIO_POST_CALIBRATION:
		ret = q6cal_call_clients(data->hdr.cal_type, Q6CAL_POST,
					 data->hdr.cal_type_size,
					 &data->cal_type);
		break;
	}

	if (cmd == AUDIO_GET_CALIBRATION && data->hdr.cal_type_size > 0) {
		if (copy_to_user(arg, data,
				 sizeof(data->hdr) + data->hdr.cal_type_size)) {
			pr_err("q6cal: could not copy cal type to user\n");
			ret = -EFAULT;
		}
	}

	mutex_unlock(&q6cal_types[data->hdr.cal_type].ioctl_lock);
done:
	kfree(data);
	return ret;
}

static long q6cal_ioctl(struct file *file, unsigned int cmd, unsigned long arg)
{
	return q6cal_shared_ioctl(file, cmd, (void __user *)arg);
}

#ifdef CONFIG_COMPAT
#define AUDIO_ALLOCATE_CALIBRATION32	_IOWR(CAL_IOCTL_MAGIC, 200, compat_uptr_t)
#define AUDIO_DEALLOCATE_CALIBRATION32	_IOWR(CAL_IOCTL_MAGIC, 201, compat_uptr_t)
#define AUDIO_PREPARE_CALIBRATION32	_IOWR(CAL_IOCTL_MAGIC, 202, compat_uptr_t)
#define AUDIO_SET_CALIBRATION32		_IOWR(CAL_IOCTL_MAGIC, 203, compat_uptr_t)
#define AUDIO_GET_CALIBRATION32		_IOWR(CAL_IOCTL_MAGIC, 204, compat_uptr_t)
#define AUDIO_POST_CALIBRATION32	_IOWR(CAL_IOCTL_MAGIC, 205, compat_uptr_t)

static long q6cal_compat_ioctl(struct file *file, unsigned int cmd,
			      unsigned long arg)
{
	unsigned int cmd64;

	switch (cmd) {
	case AUDIO_ALLOCATE_CALIBRATION32:
		cmd64 = AUDIO_ALLOCATE_CALIBRATION;
		break;
	case AUDIO_DEALLOCATE_CALIBRATION32:
		cmd64 = AUDIO_DEALLOCATE_CALIBRATION;
		break;
	case AUDIO_PREPARE_CALIBRATION32:
		cmd64 = AUDIO_PREPARE_CALIBRATION;
		break;
	case AUDIO_SET_CALIBRATION32:
		cmd64 = AUDIO_SET_CALIBRATION;
		break;
	case AUDIO_GET_CALIBRATION32:
		cmd64 = AUDIO_GET_CALIBRATION;
		break;
	case AUDIO_POST_CALIBRATION32:
		cmd64 = AUDIO_POST_CALIBRATION;
		break;
	default:
		pr_err("q6cal: unknown compat ioctl 0x%x\n", cmd);
		return -EFAULT;
	}

	return q6cal_shared_ioctl(file, cmd64, compat_ptr(arg));
}
#endif

static const struct file_operations q6cal_fops = {
	.owner = THIS_MODULE,
	.open = q6cal_open,
	.release = q6cal_release,
	.unlocked_ioctl = q6cal_ioctl,
#ifdef CONFIG_COMPAT
	.compat_ioctl = q6cal_compat_ioctl,
#endif
};

static int q6cal_debug_show(struct seq_file *s, void *unused)
{
	int i;

	for (i = 0; i < MAX_CAL_TYPES; i++) {
		struct q6cal_type_data *type = &q6cal_types[i];
		struct q6cal_block *block;
		size_t info_size = q6cal_info_size(i);

		mutex_lock(&type->block_lock);
		list_for_each_entry(block, &type->blocks, list) {
			const u8 *info = block->cal_info;
			const u8 *data = iosys_map_vaddr(&block->map);
			size_t size = min_t(size_t, block->size, SZ_32K);
			size_t j;

			seq_printf(s, "type %d buffer %d size %zu map %zu paddr %pa stale %d\n",
				   i, block->buffer_number, block->size,
				   block->map_size, &block->paddr, block->stale);
			if (info && info_size) {
				seq_puts(s, " info:");
				for (j = 0; j < info_size; j++)
					seq_printf(s, " %02x", info[j]);
				seq_putc(s, '\n');
			}
			if (!data)
				continue;
			for (j = 0; j < size; j += 16) {
				size_t k, n = min_t(size_t, 16, size - j);

				seq_printf(s, " %04zx:", j);
				for (k = 0; k < n; k++)
					seq_printf(s, " %02x", data[j + k]);
				seq_putc(s, '\n');
			}
		}
		mutex_unlock(&type->block_lock);
	}
	return 0;
}
DEFINE_SHOW_ATTRIBUTE(q6cal_debug);

static struct dentry *q6cal_debugfs;

static int __init q6cal_init(void)
{
	struct device *dev;
	int ret;

	q6cal_misc.fops = &q6cal_fops;
	q6cal_setup_types();

	ret = misc_register(&q6cal_misc);
	if (ret)
		return ret;

	q6cal_debugfs = debugfs_create_file("q6cal_blocks", 0400, NULL, NULL,
					   &q6cal_debug_fops);
	if (IS_ERR(q6cal_debugfs))
		q6cal_debugfs = NULL;

	/*
	 * The dma-buf exporters map the calibration buffers for the device
	 * that imports them, so the misc device needs a DMA mask.
	 */
	dev = q6cal_misc.this_device;
	ret = dma_coerce_mask_and_coherent(dev, DMA_BIT_MASK(64));
	if (ret)
		ret = dma_coerce_mask_and_coherent(dev, DMA_BIT_MASK(32));
	if (ret) {
		dev_err(dev, "failed to set DMA mask: %d\n", ret);
		misc_deregister(&q6cal_misc);
		debugfs_remove(q6cal_debugfs);
		return ret;
	}

	return 0;
}

static void __exit q6cal_exit(void)
{
	struct q6cal_client *client, *client_next;
	int i;

	misc_deregister(&q6cal_misc);
	debugfs_remove(q6cal_debugfs);

	for (i = 0; i < MAX_CAL_TYPES; i++) {
		mutex_lock(&q6cal_types[i].block_lock);
		q6cal_destroy_all_blocks(&q6cal_types[i]);
		mutex_unlock(&q6cal_types[i].block_lock);

		mutex_lock(&q6cal_types[i].ioctl_lock);
		list_for_each_entry_safe(client, client_next,
					 &q6cal_types[i].clients, list) {
			list_del(&client->list);
			kfree(client);
		}
		mutex_unlock(&q6cal_types[i].ioctl_lock);
	}
}

module_init(q6cal_init);
module_exit(q6cal_exit);

MODULE_IMPORT_NS("DMA_BUF");
MODULE_DESCRIPTION("Qualcomm q6dsp audio calibration driver");
MODULE_LICENSE("GPL");
