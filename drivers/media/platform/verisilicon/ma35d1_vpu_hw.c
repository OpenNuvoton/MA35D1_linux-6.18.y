// SPDX-License-Identifier: GPL-2.0
/*
 * Hantro VPU driver - Nuvoton MA35D1 VC8000NanoD variant
 *
 * H.264 stateless decode. The decoder outputs NV12 directly, or through
 * the G1 post-processor (see the postproc formats below).  Register layout
 * is G1-compatible, so the mainline G1 H.264 code is reused unchanged.
 */

#include <linux/module.h>

#include "hantro.h"
#include "hantro_hw.h"
#include "hantro_g1_regs.h"

/*
 * Debug aid: route every decode through the post-processor at 1:1 so its
 * output can be compared with the native one. Takes effect on the next
 * open of the video device.
 */
static bool ma35d1_force_pp;
module_param_named(ma35d1_force_pp, ma35d1_force_pp, bool, 0644);
MODULE_PARM_DESC(ma35d1_force_pp, "Run the decoder through the post-processor (default 0)");

#define MA35D1_PP_MAX_WIDTH		4096
#define MA35D1_PP_MAX_HEIGHT	4096

#define MA35D1_PP_FRMSIZE { \
	.min_width = FMT_MIN_WIDTH, .max_width = MA35D1_PP_MAX_WIDTH, .step_width = MB_DIM, \
	.min_height = FMT_MIN_HEIGHT, .max_height = MA35D1_PP_MAX_HEIGHT, .step_height = MB_DIM, \
}

static const struct hantro_fmt ma35d1_vpu_postproc_fmts[] = {
	{
		.fourcc = V4L2_PIX_FMT_NV12,
		.codec_mode = HANTRO_MODE_NONE,
		.postprocessed = true,
		.frmsize = MA35D1_PP_FRMSIZE,
	},
	{
		.fourcc = V4L2_PIX_FMT_XRGB32,
		.codec_mode = HANTRO_MODE_NONE,
		.postprocessed = true,
		.frmsize = MA35D1_PP_FRMSIZE,
	},
	{
		.fourcc = V4L2_PIX_FMT_RGB565,
		.codec_mode = HANTRO_MODE_NONE,
		.postprocessed = true,
		.frmsize = MA35D1_PP_FRMSIZE,
	},
};

static const struct hantro_fmt ma35d1_vpu_fmts[] = {
	{
		.fourcc = V4L2_PIX_FMT_NV12,
		.codec_mode = HANTRO_MODE_NONE,
		.frmsize = {
			.min_width = FMT_MIN_WIDTH,
			.max_width = FMT_FHD_WIDTH,
			.step_width = MB_DIM,
			.min_height = FMT_MIN_HEIGHT,
			.max_height = FMT_FHD_HEIGHT,
			.step_height = MB_DIM,
		},
	},
	{
		.fourcc = V4L2_PIX_FMT_H264_SLICE,
		.codec_mode = HANTRO_MODE_H264_DEC,
		.max_depth = 2,
		.frmsize = {
			.min_width = FMT_MIN_WIDTH,
			.max_width = FMT_FHD_WIDTH,
			.step_width = MB_DIM,
			.min_height = FMT_MIN_HEIGHT,
			.max_height = FMT_FHD_HEIGHT,
			.step_height = MB_DIM,
		},
	},
	{
		.fourcc = V4L2_PIX_FMT_JPEG,
		.codec_mode = HANTRO_MODE_JPEG_DEC,
		.max_depth = 2,
		.frmsize = MA35D1_PP_FRMSIZE,
	},
};

static void ma35d1_vpu_reset(struct hantro_ctx *ctx)
{
	struct hantro_dev *vpu = ctx->dev;

	vdpu_write(vpu, G1_REG_INTERRUPT_DEC_IRQ_DIS, G1_REG_INTERRUPT);
	vdpu_write(vpu, G1_REG_CONFIG_DEC_CLK_GATE_E, G1_REG_CONFIG);
}

static const struct hantro_codec_ops ma35d1_vpu_codec_ops[] = {
	[HANTRO_MODE_H264_DEC] = {
		.run = hantro_g1_h264_dec_run,
		.reset = ma35d1_vpu_reset,
		.init = hantro_h264_dec_init,
		.exit = hantro_h264_dec_exit,
	},
	[HANTRO_MODE_JPEG_DEC] = {
		.run = hantro_g1_jpeg_dec_run,
		.reset = ma35d1_vpu_reset,
		.init = hantro_jpeg_dec_init,
		.exit = hantro_jpeg_dec_exit,
	},
};

static const struct hantro_irq ma35d1_vpu_irqs[] = {
	{ "vpu", hantro_g1_irq },
};

static const char * const ma35d1_vpu_clk_names[] = { "vpu" };

const struct hantro_variant ma35d1_vpu_variant = {
	.dec_fmts = ma35d1_vpu_fmts,
	.num_dec_fmts = ARRAY_SIZE(ma35d1_vpu_fmts),
	.postproc_fmts = ma35d1_vpu_postproc_fmts,
	.num_postproc_fmts = ARRAY_SIZE(ma35d1_vpu_postproc_fmts),
	.postproc_ops = &hantro_g1_postproc_ops,
	.force_postproc = &ma35d1_force_pp,
	.pp_scaler = 1,
	.codec = HANTRO_H264_DECODER | HANTRO_JPEG_DECODER,
	.codec_ops = ma35d1_vpu_codec_ops,
	.irqs = ma35d1_vpu_irqs,
	.num_irqs = ARRAY_SIZE(ma35d1_vpu_irqs),
	.clk_names = ma35d1_vpu_clk_names,
	.num_clocks = ARRAY_SIZE(ma35d1_vpu_clk_names),
};
