// SPDX-License-Identifier: GPL-2.0-only
/*
 * MA35D1 system control driver
 *
 * Copyright (C) 2020 Nuvoton Technology Corp.
 */

#include <linux/err.h>
#include <linux/init.h>
#include <linux/export.h>
#include <linux/mfd/syscon.h>
#include <linux/of.h>
#include <linux/of_device.h>
#include <linux/platform_device.h>
#include <linux/spinlock.h>
#include <linux/mfd/ma35d1-sys.h>

struct reg_protect {
	int rec;
	struct regmap *regmap;
	spinlock_t lock;	/* protects rec and the register unlock sequence */
};

static struct reg_protect rp;

bool ma35d1_sysctrl_ready(void)
{
	/* Pair with probe's release store so the lock is initialized. */
	return smp_load_acquire(&rp.regmap) != NULL;
}

void ma35d1_reg_unlock(void)
{
	unsigned long flags;
	unsigned int reg;

	spin_lock_irqsave(&rp.lock, flags);

	rp.rec++;
	while (1) {
		regmap_read(rp.regmap, REG_SYS_RLKTZNS, &reg);
		if (reg == 1)
			break;

		regmap_write(rp.regmap, REG_SYS_RLKTZNS, 0x59);
		regmap_write(rp.regmap, REG_SYS_RLKTZNS, 0x16);
		regmap_write(rp.regmap, REG_SYS_RLKTZNS, 0x88);
	}

	spin_unlock_irqrestore(&rp.lock, flags);
}
EXPORT_SYMBOL(ma35d1_reg_unlock);

void ma35d1_reg_lock(void)
{
	unsigned long flags;

	spin_lock_irqsave(&rp.lock, flags);
	if (--rp.rec == 0)
		regmap_write(rp.regmap, REG_SYS_RLKTZNS, 1);

	spin_unlock_irqrestore(&rp.lock, flags);
}
EXPORT_SYMBOL(ma35d1_reg_lock);

static int ma35d1_sysctrl_probe(struct platform_device *pdev)
{
	struct device_node *np = pdev->dev.of_node;
	struct regmap *regmap;

	if (!np) {
		dev_err(&pdev->dev, "Device tree node not found\n");
		return -EINVAL;
	}

	platform_set_drvdata(pdev, &rp);

	regmap = syscon_regmap_lookup_by_phandle(np, "nuvoton,ma35d1-sys");
	if (IS_ERR(regmap))
		regmap = syscon_regmap_lookup_by_phandle(np, "nuvoton,ma35d0-sys");
	if (IS_ERR(regmap))
		regmap = syscon_regmap_lookup_by_phandle(np, "nuvoton,ma35h0-sys");
	if (IS_ERR(regmap)) {
		dev_err(&pdev->dev, "Failed to get SYS register base\n");
		return -ENODEV;
	}
	spin_lock_init(&rp.lock);
	rp.rec = 0;
	/* Publish the regmap only after the protection state is ready. */
	smp_store_release(&rp.regmap, regmap);

	return 0;
}

static void ma35d1_sysctrl_remove(struct platform_device *pdev)
{
}

static const struct of_device_id ma35d1_sysctrl_match[] = {
	{ .compatible = "nuvoton,ma35d1-sysctrl", },
	{ .compatible = "nuvoton,ma35d0-sysctrl", },
	{ .compatible = "nuvoton,ma35h0-sysctrl", },
	{}
};

static struct platform_driver ma35d1_sysctrl_driver = {
	.driver = {
		.name = "ma35d1-sysctrl",
		.of_match_table = ma35d1_sysctrl_match,
	},
	.probe = ma35d1_sysctrl_probe,
	.remove = ma35d1_sysctrl_remove,
};

/* Register early: reset and clock drivers call ma35d1_reg_unlock() from their probe */
static int __init ma35d1_sysctrl_init(void)
{
	return platform_driver_register(&ma35d1_sysctrl_driver);
}
postcore_initcall(ma35d1_sysctrl_init);
