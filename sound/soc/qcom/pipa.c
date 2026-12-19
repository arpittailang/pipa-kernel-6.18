// SPDX-License-Identifier: GPL-2.0-only
/* Xiaomi Pad 6: QDSP6 tertiary TDM playback to four AW88261 amplifiers. */
#include <dt-bindings/sound/qcom,q6afe.h>
#include <dt-bindings/sound/qcom,q6asm.h>
#include <linux/module.h>
#include <linux/platform_device.h>
#include <sound/pcm_params.h>
#include <sound/soc.h>
#include "common.h"
#include "sdw.h"
#include "qdsp6/q6afe.h"

struct pipa_data {
	struct sdw_stream_runtime *capture;
	bool prepared;
};

/*
 * Runtime knobs for the speaker TDM link while bringing up the port:
 * the ADSP firmware rejects the AFE TDM config with EBADPARM when a value
 * it validates is off, and rebuilding the kernel for each guess is slow.
 * Defaults are the values used by the current port.  Writable through
 * /sys/module/snd_soc_pipa/parameters/.
 */
static int tdm_slots = 4;
static int tdm_slot_width = 32;
static int tdm_rx_mask = 0xf;
static int tdm_channels = 4;
static int tdm_map[8] = { 0, 1, 2, 3 };
module_param(tdm_slots, int, 0644);
module_param(tdm_slot_width, int, 0644);
module_param(tdm_rx_mask, int, 0644);
module_param(tdm_channels, int, 0644);
module_param_array(tdm_map, int, NULL, 0644);

static int pipa_fixup(struct snd_soc_pcm_runtime *rtd,
		      struct snd_pcm_hw_params *params)
{
	struct snd_interval *rate = hw_param_interval(params, SNDRV_PCM_HW_PARAM_RATE);
	struct snd_interval *channels = hw_param_interval(params, SNDRV_PCM_HW_PARAM_CHANNELS);
	struct snd_mask *format = hw_param_mask(params, SNDRV_PCM_HW_PARAM_FORMAT);

	rate->min = rate->max = 48000;
	if (snd_soc_rtd_to_cpu(rtd, 0)->id == VA_CODEC_DMA_TX_0 ||
	    snd_soc_rtd_to_cpu(rtd, 0)->id == TX_CODEC_DMA_TX_3) {
		/* Select up to four independent physical microphones without HDR. */
		unsigned int count = channels->min;

		if (snd_soc_rtd_to_cpu(rtd, 0)->id == VA_CODEC_DMA_TX_0)
			count = 1;
		else if (count < 1 || count > 4 || count != channels->max)
			return -EINVAL;
		channels->min = channels->max = count;
		snd_mask_none(format);
		snd_mask_set_format(format, SNDRV_PCM_FORMAT_S16_LE);
		return 0;
	}
	if (snd_soc_rtd_to_cpu(rtd, 0)->id == TERTIARY_TDM_RX_0)
		channels->min = channels->max = tdm_channels;
	else
		channels->min = channels->max = 2;
	snd_mask_none(format);
	/*
	 * Keep the COPP at the HAL's 24-bit S24_LE stream; the AFE TDM port
	 * itself runs 32-bit slots (tdm_bit_width), like the stock
	 * TERT_TDM_RX_0 Format=S32_LE control.  A 32-bit backend PCM is
	 * rejected by the ADM.
	 */
	snd_mask_set_format(format, SNDRV_PCM_FORMAT_S24_LE);
	return 0;
}

static int pipa_hw_params(struct snd_pcm_substream *substream,
			  struct snd_pcm_hw_params *params)
{
	struct snd_soc_pcm_runtime *rtd = snd_soc_substream_to_rtd(substream);
	struct snd_soc_dai *cpu = snd_soc_rtd_to_cpu(rtd, 0);
	struct snd_soc_dai *codec;
	unsigned int slots[ARRAY_SIZE(tdm_map)];
	int num, i, ret;

	num = clamp(tdm_channels, 1, (int)ARRAY_SIZE(tdm_map));
	for (i = 0; i < num; i++)
		slots[i] = (tdm_map[i] >= 0 && tdm_map[i] < tdm_slots) ?
			   tdm_map[i] : i;

	ret = snd_soc_dai_set_tdm_slot(cpu, 0, tdm_rx_mask,
				      tdm_slots, tdm_slot_width);
	if (ret)
		return ret;
	ret = snd_soc_dai_set_channel_map(cpu, 0, NULL, num, slots);
	if (ret)
		return ret;

	/*
	 * The amps are I2S slave-only and latch the slot of their own
	 * awinic,audio-channel, so they get the frame geometry here instead of
	 * from the ACF firmware defaults.
	 */
	for_each_rtd_codec_dais(rtd, i, codec) {
		ret = snd_soc_dai_set_tdm_slot(codec, 0, tdm_rx_mask,
					      tdm_slots, tdm_slot_width);
		if (ret)
			return ret;
		ret = snd_soc_dai_set_fmt(codec, SND_SOC_DAIFMT_DSP_A |
					 SND_SOC_DAIFMT_NB_NF |
					 SND_SOC_DAIFMT_CBC_CFC);
		if (ret)
			return ret;
	}

	dev_info(rtd->dev, "speaker TDM: %d slots of %d bits, mask 0x%x, %d channels\n",
		 tdm_slots, tdm_slot_width, tdm_rx_mask, num);
	return snd_soc_dai_set_sysclk(cpu, Q6AFE_LPASS_CLK_ID_TER_TDM_IBIT,
				      48000 * tdm_slots * tdm_slot_width,
				      SNDRV_PCM_STREAM_PLAYBACK);
}

static void pipa_shutdown(struct snd_pcm_substream *substream)
{
	struct snd_soc_pcm_runtime *rtd = snd_soc_substream_to_rtd(substream);

	snd_soc_dai_set_sysclk(snd_soc_rtd_to_cpu(rtd, 0),
			      Q6AFE_LPASS_CLK_ID_TER_TDM_IBIT, 0,
			      SNDRV_PCM_STREAM_PLAYBACK);
}

static const struct snd_soc_ops pipa_ops = {
	.hw_params = pipa_hw_params,
	.shutdown = pipa_shutdown,
};

static int pipa_capture_params(struct snd_pcm_substream *substream,
			       struct snd_pcm_hw_params *params)
{
	struct snd_soc_pcm_runtime *rtd = snd_soc_substream_to_rtd(substream);
	unsigned int tx_num = 0, tx_mask = 0, rx_num = 0, rx_mask = 0;
	int ret;

	ret = snd_soc_dai_get_channel_map(snd_soc_rtd_to_codec(rtd, 0),
					 &tx_num, &tx_mask, &rx_num, &rx_mask);
	if (ret)
		return ret;
	/*
	 * The macro reports its active decimators from DAPM state, which is
	 * still off when the BE hw_params runs.  Fall back to the requested
	 * stream setup in that case instead of failing the whole capture.
	 */
	if (!tx_num || !tx_mask) {
		tx_num = params_channels(params);
		tx_mask = (1 << tx_num) - 1;
	}
	if (tx_num != params_channels(params) || !tx_mask)
		return -EINVAL;
	return snd_soc_dai_set_channel_map(snd_soc_rtd_to_cpu(rtd, 0),
					 tx_num, &tx_mask, 0, NULL);
}

static const struct snd_soc_ops pipa_capture_ops = {
	.hw_params = pipa_capture_params,
};

static int pipa_wcd_params(struct snd_pcm_substream *substream,
			   struct snd_pcm_hw_params *params)
{
	struct snd_soc_pcm_runtime *rtd = snd_soc_substream_to_rtd(substream);
	struct snd_soc_dai *macro = snd_soc_rtd_to_codec(rtd, 2);
	unsigned int tx_num = 0, tx_mask = 0, rx_num = 0, rx_mask = 0;
	int ret;

	ret = 0;
	if (ret)
		return ret;
	ret = snd_soc_dai_get_channel_map(macro, &tx_num, &tx_mask,
					 &rx_num, &rx_mask);
	if (ret)
		return ret;
	if (tx_num != params_channels(params) || !tx_mask)
		return -EINVAL;
	return snd_soc_dai_set_channel_map(snd_soc_rtd_to_cpu(rtd, 0),
					 tx_num, &tx_mask, 0, NULL);
}

static int pipa_wcd_prepare(struct snd_pcm_substream *substream)
{
	struct snd_soc_pcm_runtime *rtd = snd_soc_substream_to_rtd(substream);
	struct pipa_data *data = snd_soc_card_get_drvdata(rtd->card);

	return qcom_snd_sdw_prepare(substream, &data->prepared);
}

static int pipa_wcd_free(struct snd_pcm_substream *substream)
{
	struct snd_soc_pcm_runtime *rtd = snd_soc_substream_to_rtd(substream);
	struct pipa_data *data = snd_soc_card_get_drvdata(rtd->card);

	return qcom_snd_sdw_hw_free(substream, &data->prepared);
}

static void pipa_wcd_shutdown(struct snd_pcm_substream *substream)
{
	struct snd_soc_pcm_runtime *rtd = snd_soc_substream_to_rtd(substream);
	struct pipa_data *data = snd_soc_card_get_drvdata(rtd->card);
	struct sdw_stream_runtime *stream = qcom_snd_sdw_get_stream(substream);

	data->capture = NULL;
	if (!IS_ERR_OR_NULL(stream))
		sdw_release_stream(stream);
}

static const struct snd_soc_ops pipa_wcd_ops = {
	.startup = qcom_snd_sdw_startup,
	.hw_params = pipa_wcd_params,
	.prepare = pipa_wcd_prepare,
	.hw_free = pipa_wcd_free,
	.shutdown = pipa_wcd_shutdown,
};

/* The QTI audio HAL reads "CVD Version" as a byte array (string). The
 * downstream voice driver provided it; without it acdb_init_v2() fails and
 * the HAL dereferences a NULL ACDB handle. Report the DSP default version.
 */
#define PIPA_CVD_VERSION_STRING_MAX_SIZE 20
static const char pipa_cvd_version[] = "0.0";

static int pipa_cvd_version_info(struct snd_kcontrol *kcontrol,
				 struct snd_ctl_elem_info *uinfo)
{
	uinfo->type = SNDRV_CTL_ELEM_TYPE_BYTES;
	uinfo->count = PIPA_CVD_VERSION_STRING_MAX_SIZE;
	return 0;
}

static int pipa_cvd_version_get(struct snd_kcontrol *kcontrol,
				struct snd_ctl_elem_value *ucontrol)
{
	memset(ucontrol->value.bytes.data, 0, PIPA_CVD_VERSION_STRING_MAX_SIZE);
	memcpy(ucontrol->value.bytes.data, pipa_cvd_version,
	       sizeof(pipa_cvd_version) - 1);
	return 0;
}

static const struct snd_kcontrol_new pipa_controls[] = {
	{
		.iface = SNDRV_CTL_ELEM_IFACE_MIXER,
		.name = "CVD Version",
		.access = SNDRV_CTL_ELEM_ACCESS_READ,
		.info = pipa_cvd_version_info,
		.get = pipa_cvd_version_get,
	},
};

/*
 * PCM device ids the vendor HAL opens (audio_platform_info.xml pcm_ids) and
 * the frontend that must back each one, in downstream kona dai-link order:
 * MultiMedia1 -> 0 (deep buffer), MultiMedia2 -> 1, MultiMedia6 -> 2,
 * MultiMedia7 -> 3, MultiMedia3 -> 4, MultiMedia8 -> 5, MultiMedia9 -> 6,
 * MultiMedia4 -> 7 (offload), MultiMedia10 -> 8, MultiMedia5 -> 9 (low
 * latency).  The rtd index is the PCM number, so the links are placed in
 * this order before the backends.
 */
static const u32 pipa_fe_order[] = {
	MSM_FRONTEND_DAI_MULTIMEDIA1,
	MSM_FRONTEND_DAI_MULTIMEDIA2,
	MSM_FRONTEND_DAI_MULTIMEDIA6,
	MSM_FRONTEND_DAI_MULTIMEDIA7,
	MSM_FRONTEND_DAI_MULTIMEDIA3,
	MSM_FRONTEND_DAI_MULTIMEDIA8,
	MSM_FRONTEND_DAI_MULTIMEDIA9,
	MSM_FRONTEND_DAI_MULTIMEDIA4,
	MSM_FRONTEND_DAI_MULTIMEDIA10,
	MSM_FRONTEND_DAI_MULTIMEDIA5,
};

/*
 * The pipa DTB cannot be rebuilt, so its sound node may list only some of the
 * frontends.  q6asm registers all of them now; add a DPCM frontend link for
 * every missing one and put all frontends first so their rtd index (the PCM
 * device id) follows pipa_fe_order.
 */
static int pipa_reorder_fe_links(struct device *dev, struct snd_soc_card *card)
{
	struct snd_soc_dai_link *links, *link, *fe = NULL, *found;
	int old_links = card->num_links;
	int num_be = 0, i, j, n;

	for_each_card_prelinks(card, i, link) {
		if (link->no_pcm)
			num_be++;
		else if (!fe)
			fe = link;
	}
	if (!fe)
		return -EINVAL;

	links = devm_kcalloc(dev, ARRAY_SIZE(pipa_fe_order) + num_be,
			     sizeof(*links), GFP_KERNEL);
	if (!links)
		return -ENOMEM;

	n = 0;
	for (i = 0; i < ARRAY_SIZE(pipa_fe_order); i++) {
		found = NULL;
		for_each_card_prelinks(card, j, link) {
			if (!link->no_pcm && link->id == pipa_fe_order[i]) {
				found = link;
				break;
			}
		}
		if (found) {
			links[n] = *found;
		} else {
			struct snd_soc_dai_link_component *cpus, *platforms;

			cpus = devm_kcalloc(dev, 1, sizeof(*cpus), GFP_KERNEL);
			platforms = devm_kcalloc(dev, 1, sizeof(*platforms),
						GFP_KERNEL);
			if (!cpus || !platforms)
				return -ENOMEM;
			links[n] = *fe;
			links[n].name = devm_kasprintf(dev, GFP_KERNEL,
						      "mm%u-dai-link",
						      pipa_fe_order[i] + 1);
			links[n].stream_name = devm_kasprintf(dev, GFP_KERNEL,
							     "MultiMedia%u",
							     pipa_fe_order[i] + 1);
			if (!links[n].name || !links[n].stream_name)
				return -ENOMEM;
			cpus[0].of_node = fe->cpus->of_node;
			cpus[0].dai_name = devm_kasprintf(dev, GFP_KERNEL,
							 "MultiMedia%u",
							 pipa_fe_order[i] + 1);
			if (!cpus[0].dai_name)
				return -ENOMEM;
			platforms[0].of_node = fe->platforms->of_node;
			links[n].cpus = cpus;
			links[n].num_cpus = 1;
			links[n].platforms = platforms;
			links[n].num_platforms = 1;
			links[n].codecs = &snd_soc_dummy_dlc;
			links[n].num_codecs = 1;
			links[n].dynamic = 1;
			links[n].ignore_suspend = 1;
			links[n].nonatomic = 1;
			links[n].ignore_pmdown_time = 0;
		}
		links[n].id = pipa_fe_order[i];
		n++;
	}
	for_each_card_prelinks(card, i, link)
		if (link->no_pcm)
			links[n++] = *link;

	card->dai_link = links;
	card->num_links = n;
	dev_info(dev, "registered %d frontend and %d backend links (%d from DT)\n",
		 (int)ARRAY_SIZE(pipa_fe_order), num_be, old_links);
	return 0;
}

static int pipa_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct snd_soc_dai_link *link;
	struct snd_soc_card *card;
	struct pipa_data *data;
	int ret, i, j;

	card = devm_kzalloc(dev, sizeof(*card), GFP_KERNEL);
	if (!card)
		return -ENOMEM;
	card->dev = dev;
	card->owner = THIS_MODULE;
	card->driver_name = "pipa";
	data = devm_kzalloc(dev, sizeof(*data), GFP_KERNEL);
	if (!data)
		return -ENOMEM;
	snd_soc_card_set_drvdata(card, data);
	card->controls = pipa_controls;
	card->num_controls = ARRAY_SIZE(pipa_controls);
	ret = qcom_snd_parse_of(card);
	if (ret)
		return ret;
	ret = pipa_reorder_fe_links(dev, card);
	if (ret)
		return ret;
	for_each_card_prelinks(card, i, link) {
		if (!link->no_pcm)
			continue;
		link->be_hw_params_fixup = pipa_fixup;
		if (!strcmp(link->name, "WCD Microphone Capture")) {
			link->ops = &pipa_wcd_ops;
			continue;
		}
		/* Digital microphones use the TX macro, not speaker TDM clocks. */
		if (link->num_codecs == 1 &&
		    !strcmp(link->name, "Digital Microphone Capture")) {
			link->ops = &pipa_capture_ops;
			continue;
		}
		link->ops = &pipa_ops;
		card->num_configs = link->num_codecs;
		card->codec_conf = devm_kcalloc(dev, card->num_configs,
					      sizeof(*card->codec_conf), GFP_KERNEL);
		if (!card->codec_conf)
			return -ENOMEM;
		for (j = 0; j < link->num_codecs; j++) {
			card->codec_conf[j].dlc.of_node = link->codecs[j].of_node;
			card->codec_conf[j].name_prefix = devm_kasprintf(dev, GFP_KERNEL,
								       "SPK%d", j);
			if (!card->codec_conf[j].name_prefix)
				return -ENOMEM;
		}
	}
	return devm_snd_soc_register_card(dev, card);
}

static const struct of_device_id pipa_match[] = {
	{ .compatible = "xiaomi,pipa-sndcard" },
	{ }
};
MODULE_DEVICE_TABLE(of, pipa_match);

static struct platform_driver pipa_driver = {
	.probe = pipa_probe,
	.driver = {
		.name = "pipa-audio",
		.of_match_table = pipa_match,
	},
};
module_platform_driver(pipa_driver);
MODULE_DESCRIPTION("Xiaomi Pad 6 QDSP6 audio machine driver");
MODULE_LICENSE("GPL");
