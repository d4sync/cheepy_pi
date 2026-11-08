// SPDX-License-Identifier: GPL-2.0-only
/*
 * st7789-mosaic: DRM/KMS driver ghep N panel ST7789V (moi panel mot bus SPI)
 * thanh MOT man hinh DRM duy nhat (mac dinh 3 x 320x170 -> 320x510).
 *
 * Kien truc:
 *   compositor -> atomic commit -> plane update (damage) -> chuyen RGB565-BE
 *   -> cat theo tung tile -> N work chay song song, moi work 1 spi_sync rieng.
 *
 * Viet cho kernel 6.18 (Raspberry Pi OS Trixie). Chua duoc bien dich thu
 * trong moi truong cua nguoi viet: xem README.md muc "Neu build loi".
 */

#include <linux/delay.h>
#include <linux/dma-mapping.h>
#include <linux/gpio/consumer.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/property.h>
#include <linux/slab.h>
#include <linux/spi/spi.h>
#include <linux/workqueue.h>

#include <drm/drm_atomic.h>
#include <drm/drm_atomic_helper.h>
#include <drm/drm_connector.h>
#include <drm/drm_damage_helper.h>
#include <drm/drm_drv.h>
#include <drm/drm_encoder.h>
#include <drm/drm_fourcc.h>
#include <drm/drm_format_helper.h>
#if __has_include(<drm/drm_fbdev_shmem.h>)
#include <drm/drm_fbdev_shmem.h>
#endif
#include <drm/drm_framebuffer.h>
#include <drm/drm_gem_atomic_helper.h>
#include <drm/drm_gem_framebuffer_helper.h>
#include <drm/drm_gem_shmem_helper.h>
#include <drm/drm_managed.h>
#include <drm/drm_modes.h>
#include <drm/drm_probe_helper.h>
#include <drm/drm_rect.h>
#if __has_include(<drm/clients/drm_client_setup.h>)
#include <drm/clients/drm_client_setup.h>
#else
#include <drm/drm_client_setup.h>
#endif

#define DRV_NAME	"st7789-mosaic"

/* Hinh hoc tile (phan nhin thay cua panel, theo huong landscape) */
#define ST_TILE_W	320
#define ST_TILE_H	170
#define ST_BPP		2
#define ST_MAX_TILES	4
#define ST_REFRESH_HZ	30	/* chi de bao mode cho compositor */

#define ST_CHUNK	32768	/* byte moi spi_transfer */
#define ST_XFERS	8	/* so transfer toi da moi spi_message */

/* Lenh ST7789V */
#define ST_SWRESET	0x01
#define ST_SLPIN	0x10
#define ST_SLPOUT	0x11
#define ST_INVON	0x21
#define ST_DISPOFF	0x28
#define ST_DISPON	0x29
#define ST_CASET	0x2A
#define ST_RASET	0x2B
#define ST_RAMWR	0x2C
#define ST_MADCTL	0x36
#define ST_COLMOD	0x3A

enum st_op { ST_OP_INIT, ST_OP_FLUSH, ST_OP_OFF };

struct st_mosaic;

struct st_tile {
	struct st_mosaic *m;
	unsigned int index;		/* 0 = tren cung */
	struct spi_device *spi;
	struct gpio_desc *dc;		/* logical 1 = data */
	struct gpio_desc *reset;	/* logical 1 = dang reset (khai bao ACTIVE_LOW) */
	struct gpio_desc *bl;		/* tuy chon */
	u16 x_off, y_off;
	u8 madctl;
	bool invert;
	bool on;
	u8 *txbuf;			/* RGB565-BE da cat cho tile nay */

	struct work_struct work;
	enum st_op op;
	struct drm_rect rect;		/* vung can gui, toa do framebuffer */
	int ret;

	u8 cbuf[8] __aligned(ARCH_DMA_MINALIGN);	/* DMA-safe, de CUOI struct */
};

struct st_mosaic {
	struct drm_device drm;
	struct drm_plane plane;
	struct drm_crtc crtc;
	struct drm_encoder encoder;
	struct drm_connector connector;
	struct drm_display_mode mode;

	struct st_tile tiles[ST_MAX_TILES];
	unsigned int ntiles;
	struct workqueue_struct *wq;
	bool powered;
	bool landscape;	/* bao mode ngang (xoay 90 do) */
	bool flip;		/* dao chieu xoay (180 do so voi landscape) */
};

#define to_st(d) container_of(d, struct st_mosaic, drm)

/* ------------------------------------------------------------------ */
/* SPI helpers                                                         */
/* ------------------------------------------------------------------ */

static int st_cmd(struct st_tile *t, u8 cmd, const u8 *data, size_t len)
{
	int ret;

	t->cbuf[0] = cmd;
	gpiod_set_value_cansleep(t->dc, 0);
	ret = spi_write(t->spi, t->cbuf, 1);
	if (ret || !len)
		return ret;

	memcpy(t->cbuf, data, len);
	gpiod_set_value_cansleep(t->dc, 1);
	return spi_write(t->spi, t->cbuf, len);
}

static int st_cmd1(struct st_tile *t, u8 cmd, u8 val)
{
	return st_cmd(t, cmd, &val, 1);
}

static int st_write_pixels(struct st_tile *t, const u8 *buf, size_t len)
{
	size_t max = min_t(size_t, spi_max_transfer_size(t->spi), ST_CHUNK);
	int ret;

	while (len) {
		struct spi_transfer x[ST_XFERS] = {};
		struct spi_message msg;
		unsigned int n = 0;

		spi_message_init(&msg);
		while (len && n < ST_XFERS) {
			size_t c = min(len, max);

			x[n].tx_buf = buf;
			x[n].len = c;
			spi_message_add_tail(&x[n], &msg);
			buf += c;
			len -= c;
			n++;
		}
		ret = spi_sync(t->spi, &msg);
		if (ret)
			return ret;
	}
	return 0;
}

/* ------------------------------------------------------------------ */
/* Thao tac theo tile (chay trong workqueue, song song giua cac tile)   */
/* ------------------------------------------------------------------ */

static int st_tile_init(struct st_tile *t)
{
	int ret;

	if (t->bl)
		gpiod_set_value_cansleep(t->bl, 0);
	t->on = false;

	if (t->reset) {
		gpiod_set_value_cansleep(t->reset, 1);
		usleep_range(10000, 20000);
		gpiod_set_value_cansleep(t->reset, 0);
		msleep(120);
	}

	ret = st_cmd(t, ST_SWRESET, NULL, 0);
	if (ret)
		return ret;
	msleep(150);

	ret = st_cmd(t, ST_SLPOUT, NULL, 0);
	if (ret)
		return ret;
	msleep(120);

	ret = st_cmd1(t, ST_COLMOD, 0x55);	/* 16 bit/pixel */
	if (ret)
		return ret;
	ret = st_cmd1(t, ST_MADCTL, t->madctl);
	if (ret)
		return ret;
	if (t->invert) {
		ret = st_cmd(t, ST_INVON, NULL, 0);
		if (ret)
			return ret;
	}
	/* DISPON + bat den nen se lam sau khung hinh dau tien (tranh nhieu RAM) */
	return 0;
}

static int st_tile_flush(struct st_tile *t)
{
	unsigned int w = drm_rect_width(&t->rect);
	unsigned int h = drm_rect_height(&t->rect);
	unsigned int ty = t->rect.y1 - t->index * ST_TILE_H;
	u16 x0 = t->rect.x1 + t->x_off, x1 = t->rect.x2 - 1 + t->x_off;
	u16 y0 = ty + t->y_off, y1 = y0 + h - 1;
	u8 b[4];
	int ret;

	b[0] = x0 >> 8; b[1] = x0 & 0xff; b[2] = x1 >> 8; b[3] = x1 & 0xff;
	ret = st_cmd(t, ST_CASET, b, 4);
	if (ret)
		return ret;

	b[0] = y0 >> 8; b[1] = y0 & 0xff; b[2] = y1 >> 8; b[3] = y1 & 0xff;
	ret = st_cmd(t, ST_RASET, b, 4);
	if (ret)
		return ret;

	ret = st_cmd(t, ST_RAMWR, NULL, 0);
	if (ret)
		return ret;

	gpiod_set_value_cansleep(t->dc, 1);
	ret = st_write_pixels(t, t->txbuf, (size_t)w * h * ST_BPP);
	if (ret)
		return ret;

	if (!t->on) {
		ret = st_cmd(t, ST_DISPON, NULL, 0);
		if (ret)
			return ret;
		if (t->bl)
			gpiod_set_value_cansleep(t->bl, 1);
		t->on = true;
	}
	return 0;
}

static int st_tile_off(struct st_tile *t)
{
	if (t->bl)
		gpiod_set_value_cansleep(t->bl, 0);
	st_cmd(t, ST_DISPOFF, NULL, 0);
	st_cmd(t, ST_SLPIN, NULL, 0);
	msleep(5);
	t->on = false;
	return 0;
}

static void st_tile_work(struct work_struct *w)
{
	struct st_tile *t = container_of(w, struct st_tile, work);

	switch (t->op) {
	case ST_OP_INIT:
		t->ret = st_tile_init(t);
		break;
	case ST_OP_FLUSH:
		t->ret = st_tile_flush(t);
		break;
	case ST_OP_OFF:
		t->ret = st_tile_off(t);
		break;
	}
}

static void st_run_all(struct st_mosaic *m, enum st_op op)
{
	unsigned int i;

	for (i = 0; i < m->ntiles; i++) {
		m->tiles[i].op = op;
		queue_work(m->wq, &m->tiles[i].work);
	}
	for (i = 0; i < m->ntiles; i++) {
		flush_work(&m->tiles[i].work);
		if (m->tiles[i].ret)
			drm_err_ratelimited(&m->drm, "tile %u op %d loi: %d\n",
					    i, op, m->tiles[i].ret);
	}
}

/* ------------------------------------------------------------------ */
/* Flush: chuyen dinh dang + cat theo tile + gui song song              */
/* ------------------------------------------------------------------ */

/*
 * Che do landscape: framebuffer L co kich thuoc W x H (510 x 320), con buffer
 * "panel" P (320 x 510) la cac tile xep doc. Quan he:
 *   thuong: P(x, y) = L(W-1-y, x)
 *   flip  : P(x, y) = L(y, H-1-x)
 */
static void st_rot_rect(const struct st_mosaic *m, const struct drm_rect *c,
			struct drm_rect *p)
{
	int W = m->mode.hdisplay, H = m->mode.vdisplay;

	if (m->flip) {
		p->x1 = H - c->y2;
		p->x2 = H - c->y1;
		p->y1 = c->x1;
		p->y2 = c->x2;
	} else {
		p->x1 = c->y1;
		p->x2 = c->y2;
		p->y1 = W - c->x2;
		p->y2 = W - c->x1;
	}
}

static bool st_convert_rot(struct st_mosaic *m, struct drm_plane_state *ps,
			   const struct drm_rect *r, u8 *dstbuf)
{
	struct drm_shadow_plane_state *sps = to_drm_shadow_plane_state(ps);
	struct drm_framebuffer *fb = ps->fb;
	const u8 *base = sps->data[0].vaddr;
	unsigned int pitch = fb->pitches[0];
	int W = m->mode.hdisplay, H = m->mode.vdisplay;
	__be16 *out = (__be16 *)dstbuf;
	bool xrgb = fb->format->format == DRM_FORMAT_XRGB8888;
	int x, y;

	if (!base)
		return false;
	if (!xrgb && fb->format->format != DRM_FORMAT_RGB565)
		return false;

	for (y = r->y1; y < r->y2; y++) {
		unsigned int X = m->flip ? y : (W - 1 - y);

		for (x = r->x1; x < r->x2; x++) {
			unsigned int Y = m->flip ? (H - 1 - x) : x;
			u16 c;

			if (xrgb) {
				u32 px = *(const u32 *)(base + Y * pitch + X * 4);

				c = ((px >> 8) & 0xF800) | ((px >> 5) & 0x07E0) |
				    ((px >> 3) & 0x001F);
			} else {
				c = *(const u16 *)(base + Y * pitch + X * 2);
			}
			*out++ = cpu_to_be16(c);
		}
	}
	return true;
}

static void st_flush(struct st_mosaic *m, struct drm_plane_state *ps,
		     const struct drm_rect *clip)
{
	struct drm_shadow_plane_state *sps = to_drm_shadow_plane_state(ps);
	struct drm_framebuffer *fb = ps->fb;
	unsigned int i;
	bool queued[ST_MAX_TILES] = {};

	if (drm_gem_fb_begin_cpu_access(fb, DMA_FROM_DEVICE))
		return;

	for (i = 0; i < m->ntiles; i++) {
		struct st_tile *t = &m->tiles[i];
		struct drm_rect r;
		struct drm_rect tr = DRM_RECT_INIT(0, i * ST_TILE_H,
						   ST_TILE_W, ST_TILE_H);
		struct iosys_map dst = IOSYS_MAP_INIT_VADDR(t->txbuf);

		if (m->landscape)
			st_rot_rect(m, clip, &r);
		else
			r = *clip;

		if (!drm_rect_intersect(&r, &tr))
			continue;

		if (m->landscape) {
			if (!st_convert_rot(m, ps, &r, t->txbuf))
				continue;
		} else {
			switch (fb->format->format) {
			case DRM_FORMAT_RGB565:
				drm_fb_swab(&dst, NULL, sps->data, fb, &r,
					    !fb->obj[0]->import_attach,
					    &sps->fmtcnv_state);
				break;
			case DRM_FORMAT_XRGB8888:
				drm_fb_xrgb8888_to_rgb565be(&dst, NULL, sps->data, fb, &r,
							    &sps->fmtcnv_state);
				break;
			default:
				continue;
			}
		}

		t->rect = r;	/* toa do P (tile), dung cho CASET/RASET */
		t->op = ST_OP_FLUSH;
		queue_work(m->wq, &t->work);
		queued[i] = true;
	}

	for (i = 0; i < m->ntiles; i++) {
		if (!queued[i])
			continue;
		flush_work(&m->tiles[i].work);
		if (m->tiles[i].ret)
			drm_err_ratelimited(&m->drm, "tile %u flush loi: %d\n",
					    i, m->tiles[i].ret);
	}

	drm_gem_fb_end_cpu_access(fb, DMA_FROM_DEVICE);
}

/* ------------------------------------------------------------------ */
/* KMS: plane / crtc / encoder / connector                              */
/* ------------------------------------------------------------------ */

static int st_plane_atomic_check(struct drm_plane *plane,
				 struct drm_atomic_state *state)
{
	struct drm_plane_state *ps = drm_atomic_get_new_plane_state(state, plane);
	struct drm_crtc_state *cs = NULL;

	if (ps->crtc)
		cs = drm_atomic_get_new_crtc_state(state, ps->crtc);

	return drm_atomic_helper_check_plane_state(ps, cs,
						   DRM_PLANE_NO_SCALING,
						   DRM_PLANE_NO_SCALING,
						   false, false);
}

static void st_plane_atomic_update(struct drm_plane *plane,
				   struct drm_atomic_state *state)
{
	struct st_mosaic *m = to_st(plane->dev);
	struct drm_plane_state *ps = drm_atomic_get_new_plane_state(state, plane);
	struct drm_plane_state *old = drm_atomic_get_old_plane_state(state, plane);
	struct drm_rect rect;
	int idx;

	/* Neu panel chua bat, crtc_enable se tu flush toan khung */
	if (!ps->fb || !m->powered)
		return;
	if (!drm_dev_enter(plane->dev, &idx))
		return;

	if (drm_atomic_helper_damage_merged(old, ps, &rect))
		st_flush(m, ps, &rect);

	drm_dev_exit(idx);
}

static const struct drm_plane_helper_funcs st_plane_helper_funcs = {
	DRM_GEM_SHADOW_PLANE_HELPER_FUNCS,
	.atomic_check = st_plane_atomic_check,
	.atomic_update = st_plane_atomic_update,
};

static const struct drm_plane_funcs st_plane_funcs = {
	.update_plane = drm_atomic_helper_update_plane,
	.disable_plane = drm_atomic_helper_disable_plane,
	.destroy = drm_plane_cleanup,
	DRM_GEM_SHADOW_PLANE_FUNCS,
};

static const u32 st_formats[] = { DRM_FORMAT_RGB565, DRM_FORMAT_XRGB8888 };

static enum drm_mode_status
st_crtc_mode_valid(struct drm_crtc *crtc, const struct drm_display_mode *mode)
{
	struct st_mosaic *m = to_st(crtc->dev);

	return drm_crtc_helper_mode_valid_fixed(crtc, mode, &m->mode);
}

static int st_crtc_atomic_check(struct drm_crtc *crtc,
				struct drm_atomic_state *state)
{
	struct drm_crtc_state *cs = drm_atomic_get_new_crtc_state(state, crtc);

	/* Khi bat, mat phang chinh phai gan vao crtc */
	if (cs->enable && !(cs->plane_mask & drm_plane_mask(crtc->primary)))
		return -EINVAL;
	return 0;
}

static void st_crtc_atomic_enable(struct drm_crtc *crtc,
				  struct drm_atomic_state *state)
{
	struct st_mosaic *m = to_st(crtc->dev);
	struct drm_plane_state *ps = drm_atomic_get_new_plane_state(state, &m->plane);
	struct drm_rect full = DRM_RECT_INIT(0, 0, m->mode.hdisplay,
					     m->mode.vdisplay);
	int idx;

	if (!drm_dev_enter(crtc->dev, &idx))
		return;

	st_run_all(m, ST_OP_INIT);
	m->powered = true;
	if (ps && ps->fb)
		st_flush(m, ps, &full);

	drm_dev_exit(idx);
}

static void st_crtc_atomic_disable(struct drm_crtc *crtc,
				   struct drm_atomic_state *state)
{
	struct st_mosaic *m = to_st(crtc->dev);

	m->powered = false;
	st_run_all(m, ST_OP_OFF);
}

static const struct drm_crtc_helper_funcs st_crtc_helper_funcs = {
	.mode_valid = st_crtc_mode_valid,
	.atomic_check = st_crtc_atomic_check,
	.atomic_enable = st_crtc_atomic_enable,
	.atomic_disable = st_crtc_atomic_disable,
};

static const struct drm_crtc_funcs st_crtc_funcs = {
	.reset = drm_atomic_helper_crtc_reset,
	.destroy = drm_crtc_cleanup,
	.set_config = drm_atomic_helper_set_config,
	.page_flip = drm_atomic_helper_page_flip,
	.atomic_duplicate_state = drm_atomic_helper_crtc_duplicate_state,
	.atomic_destroy_state = drm_atomic_helper_crtc_destroy_state,
};

static const struct drm_encoder_funcs st_encoder_funcs = {
	.destroy = drm_encoder_cleanup,
};

static int st_connector_get_modes(struct drm_connector *connector)
{
	struct st_mosaic *m = to_st(connector->dev);

	return drm_connector_helper_get_modes_fixed(connector, &m->mode);
}

static const struct drm_connector_helper_funcs st_connector_helper_funcs = {
	.get_modes = st_connector_get_modes,
};

static const struct drm_connector_funcs st_connector_funcs = {
	.reset = drm_atomic_helper_connector_reset,
	.fill_modes = drm_helper_probe_single_connector_modes,
	.destroy = drm_connector_cleanup,
	.atomic_duplicate_state = drm_atomic_helper_connector_duplicate_state,
	.atomic_destroy_state = drm_atomic_helper_connector_destroy_state,
};

static const struct drm_mode_config_funcs st_mode_config_funcs = {
	.fb_create = drm_gem_fb_create_with_dirty,
	.atomic_check = drm_atomic_helper_check,
	.atomic_commit = drm_atomic_helper_commit,
};

DEFINE_DRM_GEM_FOPS(st_fops);

static const struct drm_driver st_drm_driver = {
	.driver_features = DRIVER_GEM | DRIVER_MODESET | DRIVER_ATOMIC,
	.fops = &st_fops,
	DRM_GEM_SHMEM_DRIVER_OPS,
#ifdef DRM_FBDEV_SHMEM_DRIVER_OPS
	DRM_FBDEV_SHMEM_DRIVER_OPS,
#endif
	.name = DRV_NAME,
	.desc = "ST7789V multi-SPI mosaic",
	.major = 1,
	.minor = 0,
};

/* ------------------------------------------------------------------ */
/* Probe                                                               */
/* ------------------------------------------------------------------ */

static void st_put_spi(void *data)
{
	put_device(&((struct spi_device *)data)->dev);
}

static void st_destroy_wq(struct drm_device *drm, void *data)
{
	destroy_workqueue(data);
}

static struct gpio_desc *st_get_gpio(struct device *dev, struct device_node *tnp,
				     const char *name, enum gpiod_flags flags,
				     bool optional)
{
	struct gpio_desc *g;

	g = devm_fwnode_gpiod_get_index(dev, of_fwnode_handle(tnp), name, 0,
					flags, name);
	if (optional && IS_ERR(g) && PTR_ERR(g) == -ENOENT)
		return NULL;
	return g;
}

static int st_tile_setup(struct st_mosaic *m, struct spi_device *master,
			 unsigned int i)
{
	struct device *dev = &master->dev;
	struct st_tile *t = &m->tiles[i];
	struct device_node *tnp;
	u32 v;
	int ret;

	tnp = of_parse_phandle(dev->of_node, "tiles", i);
	if (!tnp)
		return dev_err_probe(dev, -EINVAL, "thieu phandle tiles[%u]\n", i);

	t->m = m;
	t->index = i;
	INIT_WORK(&t->work, st_tile_work);

	{
		struct device *sdev = bus_find_device_by_fwnode(&spi_bus_type,
							of_fwnode_handle(tnp));

		t->spi = sdev ? to_spi_device(sdev) : NULL;	/* da giu ref */
	}
	if (!t->spi) {
		ret = -EPROBE_DEFER;
		goto out;
	}
	ret = devm_add_action_or_reset(dev, st_put_spi, t->spi);
	if (ret)
		goto out;

	t->dc = st_get_gpio(dev, tnp, "dc", GPIOD_OUT_LOW, false);
	if (IS_ERR(t->dc)) {
		ret = dev_err_probe(dev, PTR_ERR(t->dc), "tile %u: dc-gpios\n", i);
		goto out;
	}
	t->reset = st_get_gpio(dev, tnp, "reset", GPIOD_OUT_LOW, true);
	if (IS_ERR(t->reset)) {
		ret = dev_err_probe(dev, PTR_ERR(t->reset), "tile %u: reset-gpios\n", i);
		goto out;
	}
	t->bl = st_get_gpio(dev, tnp, "backlight", GPIOD_OUT_LOW, true);
	if (IS_ERR(t->bl)) {
		ret = dev_err_probe(dev, PTR_ERR(t->bl), "tile %u: backlight-gpios\n", i);
		goto out;
	}

	t->x_off = 0;
	t->y_off = 35;
	t->madctl = 0x60;
	if (!of_property_read_u32(tnp, "x-offset", &v))
		t->x_off = v;
	if (!of_property_read_u32(tnp, "y-offset", &v))
		t->y_off = v;
	if (!of_property_read_u32(tnp, "madctl", &v))
		t->madctl = v;
	t->invert = !of_property_read_bool(tnp, "no-invert");

	t->spi->mode = SPI_MODE_0;
	t->spi->bits_per_word = 8;
	ret = spi_setup(t->spi);
	if (ret) {
		dev_err_probe(dev, ret, "tile %u: spi_setup\n", i);
		goto out;
	}

	t->txbuf = devm_kmalloc(dev, ST_TILE_W * ST_TILE_H * ST_BPP, GFP_KERNEL);
	if (!t->txbuf)
		ret = -ENOMEM;
out:
	of_node_put(tnp);
	return ret;
}

static int st_probe(struct spi_device *spi)
{
	static const u32 ext_dflt[2] = { 43, 23 };	/* mm moi tile, chinh trong DT */
	struct device *dev = &spi->dev;
	struct st_mosaic *m;
	struct drm_device *drm;
	unsigned int i, hd, vd, wmm, hmm;
	int n, ret;
	u32 v;

	n = of_count_phandle_with_args(dev->of_node, "tiles", NULL);
	if (n < 1 || n > ST_MAX_TILES)
		return dev_err_probe(dev, -EINVAL, "'tiles' phai co 1..%d phan tu\n",
				     ST_MAX_TILES);

	m = devm_drm_dev_alloc(dev, &st_drm_driver, struct st_mosaic, drm);
	if (IS_ERR(m))
		return PTR_ERR(m);
	drm = &m->drm;
	m->ntiles = n;

	for (i = 0; i < m->ntiles; i++) {
		ret = st_tile_setup(m, spi, i);
		if (ret)
			return ret;
	}

	m->wq = alloc_workqueue(DRV_NAME, WQ_UNBOUND | WQ_HIGHPRI, ST_MAX_TILES);
	if (!m->wq)
		return -ENOMEM;
	ret = drmm_add_action_or_reset(drm, st_destroy_wq, m->wq);
	if (ret)
		return ret;

	hd = ST_TILE_W;
	vd = ST_TILE_H * m->ntiles;
	wmm = ext_dflt[0];
	hmm = ext_dflt[1] * m->ntiles;
	m->landscape = of_property_read_bool(dev->of_node, "landscape");
	m->flip = of_property_read_bool(dev->of_node, "landscape-flip");
	if (m->landscape) {
		swap(hd, vd);		/* mode ngang: 510 x 320 */
		swap(wmm, hmm);
	}
	if (!of_property_read_u32(dev->of_node, "width-mm", &v))
		wmm = v;
	if (!of_property_read_u32(dev->of_node, "height-mm", &v))
		hmm = v;

	m->mode = (struct drm_display_mode) {
		.clock = hd * vd * ST_REFRESH_HZ / 1000,
		.hdisplay = hd, .hsync_start = hd, .hsync_end = hd, .htotal = hd,
		.vdisplay = vd, .vsync_start = vd, .vsync_end = vd, .vtotal = vd,
		.width_mm = wmm, .height_mm = hmm,
		.type = DRM_MODE_TYPE_DRIVER | DRM_MODE_TYPE_PREFERRED,
	};
	drm_mode_set_name(&m->mode);

	ret = drmm_mode_config_init(drm);
	if (ret)
		return ret;
	drm->mode_config.min_width = hd;
	drm->mode_config.max_width = hd;
	drm->mode_config.min_height = vd;
	drm->mode_config.max_height = vd;
	drm->mode_config.preferred_depth = 16;
	drm->mode_config.funcs = &st_mode_config_funcs;

	ret = drm_universal_plane_init(drm, &m->plane, 0, &st_plane_funcs,
				       st_formats, ARRAY_SIZE(st_formats), NULL,
				       DRM_PLANE_TYPE_PRIMARY, NULL);
	if (ret)
		return ret;
	drm_plane_helper_add(&m->plane, &st_plane_helper_funcs);
	drm_plane_enable_fb_damage_clips(&m->plane);

	ret = drm_crtc_init_with_planes(drm, &m->crtc, &m->plane, NULL,
					&st_crtc_funcs, NULL);
	if (ret)
		return ret;
	drm_crtc_helper_add(&m->crtc, &st_crtc_helper_funcs);

	ret = drm_encoder_init(drm, &m->encoder, &st_encoder_funcs,
			       DRM_MODE_ENCODER_NONE, NULL);
	if (ret)
		return ret;
	m->encoder.possible_crtcs = drm_crtc_mask(&m->crtc);

	ret = drm_connector_init(drm, &m->connector, &st_connector_funcs,
				 DRM_MODE_CONNECTOR_SPI);
	if (ret)
		return ret;
	drm_connector_helper_add(&m->connector, &st_connector_helper_funcs);
	ret = drm_connector_attach_encoder(&m->connector, &m->encoder);
	if (ret)
		return ret;

	drm_mode_config_reset(drm);

	spi_set_drvdata(spi, m);

	ret = drm_dev_register(drm, 0);
	if (ret)
		return ret;

	drm_client_setup(drm, NULL);	/* fbdev emulation -> fbcon tu luc boot */
	dev_info(dev, "mosaic %ux%u tu %u tile\n", hd, vd, m->ntiles);
	return 0;
}

static void st_remove(struct spi_device *spi)
{
	struct st_mosaic *m = spi_get_drvdata(spi);

	drm_dev_unplug(&m->drm);
	drm_atomic_helper_shutdown(&m->drm);
}

static void st_shutdown(struct spi_device *spi)
{
	drm_atomic_helper_shutdown(&((struct st_mosaic *)spi_get_drvdata(spi))->drm);
}

static const struct of_device_id st_of_match[] = {
	{ .compatible = "mosaic,st7789-master" },
	{ }
};
MODULE_DEVICE_TABLE(of, st_of_match);

static const struct spi_device_id st_spi_ids[] = {
	{ "st7789-master" },
	{ }
};
MODULE_DEVICE_TABLE(spi, st_spi_ids);

static struct spi_driver st_spi_driver = {
	.driver = {
		.name = DRV_NAME,
		.of_match_table = st_of_match,
	},
	.id_table = st_spi_ids,
	.probe = st_probe,
	.remove = st_remove,
	.shutdown = st_shutdown,
};
module_spi_driver(st_spi_driver);

/* Neu modpost bao thieu namespace cua shmem helper, them dong:
 * MODULE_IMPORT_NS("DRM_GEM_SHMEM_HELPER");
 */
MODULE_DESCRIPTION("DRM driver ghep nhieu panel ST7789V qua nhieu bus SPI");
MODULE_LICENSE("GPL");
