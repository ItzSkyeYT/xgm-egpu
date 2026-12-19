// SPDX-License-Identifier: GPL-2.0
/*
 * xgm_egpu_external: tell NVIDIA's driver that the XG Mobile eGPU is an external GPU.
 *
 * NVIDIA's open kernel module only calls a GPU "external" when it sits behind an Intel Thunderbolt 3 bridge it
 * approves (RmCheckForExternalGpu, src/nvidia/arch/nvalloc/unix/src/osinit.c). Every other card, the XG Mobile on
 * its AMD root port included, is treated as built in: when its link drops (Xid 79), nv_pci_remove_helper waits for
 * the card's usage count to reach zero. On the 620 driver that count can leak, so the wait never ends, the PCI
 * hotplug lock stays held, every later eGPU switch and EC event queues behind it, and only a power cycle helps
 * (2026-12-19). For cards it calls external, the same code skips the wait: "For eGPU, fall off the bus along with
 * clients active is a valid scenario."
 *
 * This module puts a kretprobe on RmCheckForExternalGpu and makes it return true. xgm-egpu loads it only while the
 * eGPU is switched on, when the internal GPU has been ejected, so the only NVIDIA GPU it can apply to is the eGPU.
 * NVIDIA's files are not touched; unloading the module restores the stock behaviour for the next card init.
 */
#include <linux/kprobes.h>
#include <linux/module.h>

static int ret_handler(struct kretprobe_instance *ri, struct pt_regs *regs)
{
	unsigned long was = regs_return_value(regs) & 0xff;

	regs_set_return_value(regs, 1);
	pr_info("xgm_egpu_external: RmCheckForExternalGpu returned %lu, now 1 (treated as an external GPU)\n", was);
	return 0;
}

static struct kretprobe probe = {
	.kp.symbol_name = "RmCheckForExternalGpu",
	.handler = ret_handler,
	.maxactive = 4,
};

static int __init xgm_init(void)
{
	int ret = register_kretprobe(&probe);

	if (ret < 0)
		pr_err("xgm_egpu_external: cannot hook RmCheckForExternalGpu (%d): is the nvidia module loaded?\n", ret);
	else
		pr_info("xgm_egpu_external: hooked RmCheckForExternalGpu\n");
	return ret;
}

static void __exit xgm_exit(void)
{
	unregister_kretprobe(&probe);
	pr_info("xgm_egpu_external: unhooked (missed %d calls)\n", probe.nmissed);
}

module_init(xgm_init);
module_exit(xgm_exit);
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Treat the ASUS XG Mobile eGPU as an external GPU in NVIDIA's driver");
