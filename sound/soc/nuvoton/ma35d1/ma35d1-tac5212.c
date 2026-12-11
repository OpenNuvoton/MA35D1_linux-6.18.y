// SPDX-License-Identifier: GPL-2.0-only

#include <linux/device.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/slab.h>
#include <sound/soc.h>

struct ma35d1_tac5212 {
	struct snd_soc_card card;
	struct snd_soc_dai_link link;
	struct snd_soc_dai_link_component cpu;
	struct snd_soc_dai_link_component codec;
	struct snd_soc_dai_link_component platform;
};

static void ma35d1_tac5212_put_node(void *data)
{
	of_node_put(data);
}

static int ma35d1_tac5212_get_dai(struct device *dev, const char *prop,
				 struct snd_soc_dai_link_component *dlc)
{
	struct of_phandle_args args;
	int ret;

	ret = of_parse_phandle_with_args(dev->of_node, prop, "#sound-dai-cells",
					 0, &args);
	if (ret)
		return dev_err_probe(dev, ret, "invalid %s phandle\n", prop);

	ret = devm_add_action_or_reset(dev, ma35d1_tac5212_put_node, args.np);
	if (ret)
		return ret;

	ret = snd_soc_get_dlc(&args, dlc);
	if (ret)
		return dev_err_probe(dev, ret, "failed to resolve %s DAI\n", prop);

	/* The codec can allocate its DAI name as a device-managed string. */
	dlc->dai_name = devm_kstrdup(dev, dlc->dai_name, GFP_KERNEL);
	if (!dlc->dai_name)
		return -ENOMEM;

	return 0;
}

static int ma35d1_tac5212_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct ma35d1_tac5212 *priv;
	int ret;

	priv = devm_kzalloc(dev, sizeof(*priv), GFP_KERNEL);
	if (!priv)
		return -ENOMEM;

	ret = ma35d1_tac5212_get_dai(dev, "i2s-controller", &priv->cpu);
	if (ret)
		return ret;

	ret = ma35d1_tac5212_get_dai(dev, "audio-codec", &priv->codec);
	if (ret)
		return ret;

	priv->platform.of_node = priv->cpu.of_node;
	priv->link.name = "TAC5212";
	priv->link.cpus = &priv->cpu;
	priv->link.num_cpus = 1;
	priv->link.codecs = &priv->codec;
	priv->link.num_codecs = 1;
	priv->link.platforms = &priv->platform;
	priv->link.num_platforms = 1;
	priv->link.dai_fmt = SND_SOC_DAIFMT_I2S | SND_SOC_DAIFMT_NB_NF |
			     SND_SOC_DAIFMT_CBC_CFC;

	priv->card.name = "MA35D1-TAC5212";
	priv->card.owner = THIS_MODULE;
	priv->card.dev = dev;
	priv->card.dai_link = &priv->link;
	priv->card.num_links = 1;

	ret = snd_soc_of_parse_card_name(&priv->card, "model");
	if (ret)
		return ret;

	ret = devm_snd_soc_register_card(dev, &priv->card);
	if (ret)
		return dev_err_probe(dev, ret, "failed to register sound card\n");

	return 0;
}

static const struct of_device_id ma35d1_tac5212_of_match[] = {
	{ .compatible = "nuvoton,ma35d1-tac5212" },
	{ }
};
MODULE_DEVICE_TABLE(of, ma35d1_tac5212_of_match);

static struct platform_driver ma35d1_tac5212_driver = {
	.probe = ma35d1_tac5212_probe,
	.driver = {
		.name = "ma35d1-tac5212",
		.of_match_table = ma35d1_tac5212_of_match,
	},
};
module_platform_driver(ma35d1_tac5212_driver);

MODULE_DESCRIPTION("Nuvoton MA35D1 sound card with TI TAC5212 codec");
MODULE_LICENSE("GPL");
