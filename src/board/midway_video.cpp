// midway_video.cpp - Midway Wolf-unit video + DMA blitter.
// Port of MAME's midtunit_v.cpp (BSD-3-Clause; copyright-holders Alex Pasadyn,
// Zsolt Vasvari, Ernesto Corvi, Aaron Giles). Drawing code is MAME's, verbatim.
#include "midway_video.h"
#include "midtunit_v.ipp"
#include <algorithm>
#include <cstring>

void midtunit_video_device::start(const u8 *gfxrom, size_t gfxrom_size)
{
	// pad the graphics ROM out to the full 256Mbit DMA address range so that
	// stray source addresses read zeros instead of running off the buffer
	m_gfx_padded.assign(std::max<size_t>(gfxrom_size, 0x2000000) + 64, 0);
	std::memcpy(m_gfx_padded.data(), gfxrom, gfxrom_size);
	m_gfxrom = m_gfx_padded.data();
	m_gfxrom_size = gfxrom_size;

	size_t const vram_words = m_big ? size_t(BIG_PITCH) * BIG_ROWS : 0x100000 / 2;
	m_local_videoram = std::make_unique<u16[]>(vram_words);
	std::fill_n(m_local_videoram.get(), vram_words, 0);
	m_dma_timer = m_machine.timer_alloc([this](s32) {
		m_dma_register[DMA_COMMAND] &= ~0x8000; // tell the cpu we're done
		if (dma_irq_cb) dma_irq_cb(ASSERT_LINE);
	});
	memset(&m_dma_state, 0, sizeof(dma_state));
	m_dma_state.gfxrom = m_gfxrom;

	INIT_TEMPLATED_DMA_DRAW_GROUP(m_dma_draw_skip_scale,     true,  true);
	INIT_TEMPLATED_DMA_DRAW_GROUP(m_dma_draw_noskip_scale,   false, true);
	INIT_TEMPLATED_DMA_DRAW_GROUP(m_dma_draw_skip_noscale,   true,  false);
	INIT_TEMPLATED_DMA_DRAW_GROUP(m_dma_draw_noskip_noscale, false, false);
}

u16 midtunit_video_device::midtunit_gfxrom_r(offs_t offset)
{
	u8 const *const base = &m_gfxrom[m_gfxbank_offset[(offset >> 21) & 1]];
	offset = (offset & 0x01fffff) * 2;
	return base[offset] | (base[offset + 1] << 8);
}

u16 midtunit_video_device::midwunit_gfxrom_r(offs_t offset)
{
	u8 const *const base = &m_gfxrom[m_gfxbank_offset[0]];
	offset *= 2;
	return base[offset] | (base[offset + 1] << 8);
}

// CPU accesses: offset*2 is a pixel index in the board's 512-pitch layout; vidx() maps it
// (offset*2 is even, so both pixels of the word are in the same row)
void midtunit_video_device::midtunit_vram_w(offs_t offset, u16 data, u16 mem_mask)
{
	u16 *v = &m_local_videoram[vidx(size_t(offset) * 2)];
	if (m_videobank_select)
	{
		if (ACCESSING_BITS_0_7)
			v[0] = (data & 0xff) | ((m_dma_register[DMA_PALETTE] & 0xff) << 8);
		if (ACCESSING_BITS_8_15)
			v[1] = ((data >> 8) & 0xff) | (m_dma_register[DMA_PALETTE] & 0xff00);
	}
	else
	{
		if (ACCESSING_BITS_0_7)
			v[0] = (v[0] & 0xff) | ((data & 0xff) << 8);
		if (ACCESSING_BITS_8_15)
			v[1] = (v[1] & 0xff) | (data & 0xff00);
	}
}

void midtunit_video_device::midtunit_vram_data_w(offs_t offset, u16 data, u16 mem_mask)
{
	u16 *v = &m_local_videoram[vidx(size_t(offset) * 2)];
	if (ACCESSING_BITS_0_7)
		v[0] = (data & 0xff) | ((m_dma_register[DMA_PALETTE] & 0xff) << 8);
	if (ACCESSING_BITS_8_15)
		v[1] = ((data >> 8) & 0xff) | (m_dma_register[DMA_PALETTE] & 0xff00);
}

void midtunit_video_device::midtunit_vram_color_w(offs_t offset, u16 data, u16 mem_mask)
{
	u16 *v = &m_local_videoram[vidx(size_t(offset) * 2)];
	if (ACCESSING_BITS_0_7)
		v[0] = (v[0] & 0xff) | ((data & 0xff) << 8);
	if (ACCESSING_BITS_8_15)
		v[1] = (v[1] & 0xff) | (data & 0xff00);
}

u16 midtunit_video_device::midtunit_vram_r(offs_t offset)
{
	const u16 *v = &m_local_videoram[vidx(size_t(offset) * 2)];
	if (m_videobank_select)
		return (v[0] & 0x00ff) | (v[1] << 8);
	else
		return (v[0] >> 8) | (v[1] & 0xff00);
}

u16 midtunit_video_device::midtunit_vram_data_r(offs_t offset)
{
	const u16 *v = &m_local_videoram[vidx(size_t(offset) * 2)];
	return (v[0] & 0x00ff) | (v[1] << 8);
}

u16 midtunit_video_device::midtunit_vram_color_r(offs_t offset)
{
	const u16 *v = &m_local_videoram[vidx(size_t(offset) * 2)];
	return (v[0] >> 8) | (v[1] & 0xff00);
}

// shift register transfers: two 512-pixel rows of the board's layout. With the big video RAM
// a transfer moves two whole 1024 pixel rows: the CPU's shift register buffer gets the first
// 512 pixels of each, and m_big_sr keeps the full rows, so row copies and page erases cover
// the extra columns too. If the buffer was changed in between, its 512 pixels are repeated.
void midtunit_video_device::to_shiftreg(offs_t address, u16 *shiftreg)
{
	u32 idx = std::min<u32>(address >> 3, 0x80000 - 1024);
	if (!m_big) { memcpy(shiftreg, &m_local_videoram[idx], 2 * 512 * sizeof(u16)); return; }
	size_t row = idx >> 9;
	for (int k = 0; k < 2; k++)
	{
		memcpy(&m_big_sr[k * BIG_PITCH], &m_local_videoram[(row + k) * BIG_PITCH], BIG_PITCH * sizeof(u16));
		memcpy(shiftreg + k * 512, &m_big_sr[k * BIG_PITCH], 512 * sizeof(u16));
	}
}

void midtunit_video_device::from_shiftreg(offs_t address, u16 *shiftreg)
{
	u32 idx = std::min<u32>(address >> 3, 0x80000 - 1024);
	if (!m_big)
	{
		memcpy(&m_local_videoram[idx], shiftreg, 2 * 512 * sizeof(u16));
		if (m_translucent) std::fill_n(&m_tr_stamp[idx], 1024, 0u);   // page erase: no dithers left
		return;
	}
	size_t row = idx >> 9;
	for (int k = 0; k < 2; k++)
	{
		u16 *dst = &m_local_videoram[(row + k) * BIG_PITCH];
		if (m_translucent) std::fill_n(&m_tr_stamp[(row + k) * BIG_PITCH], size_t(BIG_PITCH), 0u);
		if (memcmp(shiftreg + k * 512, &m_big_sr[k * BIG_PITCH], 512 * sizeof(u16)) == 0)
			memcpy(dst, &m_big_sr[k * BIG_PITCH], BIG_PITCH * sizeof(u16));
		else
			for (int half = 0; half < BIG_PITCH / 512; half++)
				memcpy(dst + half * 512, shiftreg + k * 512, 512 * sizeof(u16));
	}
}

void midtunit_video_device::midtunit_control_w(offs_t offset, u16 data, u16 mem_mask)
{
	COMBINE_DATA(&m_midtunit_control);
	if (!(m_midtunit_control & 0x0080) || !m_gfx_rom_large)
		m_gfxbank_offset[0] = 0x000000;
	else
		m_gfxbank_offset[0] = 0x800000;
	m_videobank_select = (m_midtunit_control >> 5) & 1;
}

void midtunit_video_device::midwunit_control_w(offs_t offset, u16 data, u16 mem_mask)
{
	COMBINE_DATA(&m_midtunit_control);
	m_gfxbank_offset[0] = 0x800000 * ((m_midtunit_control >> 8) & 3);
	m_videobank_select = (m_midtunit_control >> 11) & 1;
}

/*** fast pixel extractors ***/
#if !defined(ALIGN_SHORTS) && defined(LSB_FIRST)
#define EXTRACTGEN(m)   ((*(uint16_t *)&base[o >> 3] >> (o & 7)) & (m))
#elif defined(powerc)
#define EXTRACTGEN(m)   ((__lhbrx(base, o >> 3) >> (o & 7)) & (m))
#else
#define EXTRACTGEN(m)   (((base[o >> 3] | (base[(o >> 3) + 1] << 8)) >> (o & 7)) & (m))
#endif

/*** core blitter routine macro ***/
template <int BitsPerPixel, bool XFlip, bool Skip, bool Scale, midtunit_video_device::op_type_t Zero, midtunit_video_device::op_type_t NonZero>
void midtunit_video_device::dma_draw()
{
	int const height = m_dma_state.height << 8;
	uint8_t const *const base = m_dma_state.gfxrom;
	uint32_t offset = m_dma_state.offset;
	uint16_t pal = m_dma_state.palette;
	uint16_t color = pal | m_dma_state.color;
	int sy = m_dma_state.ypos;
	int iy = 0;
	int ty;
	int const mask = (1 << BitsPerPixel) - 1;
	int const xstep = Scale ? m_dma_state.xstep : 0x100;

	// loop over the height
	while (iy < height)
	{
		int const startskip = m_dma_state.startskip << 8;
		[[maybe_unused]] int endskip = m_dma_state.endskip << 8;
		int width = m_dma_state.width << 8;
		int sx = m_dma_state.xpos;
		int ix = 0;
		int tx;
		uint32_t o = offset;
		int pre, post;
		uint16_t *d;

		// handle skipping
		if (Skip)
		{
			uint8_t const value = EXTRACTGEN(0xff);
			o += 8;

			// adjust for preskip
			pre = (value & 0x0f) << (m_dma_state.preskip + 8);
			tx = pre / xstep;
			if (XFlip)
				sx = (sx - tx) & XPOSMASK;
			else
				sx = (sx + tx) & XPOSMASK;
			ix += tx * xstep;

			// adjust for postskip
			post = ((value >> 4) & 0x0f) << (m_dma_state.postskip + 8);
			width -= post;
			endskip -= post;
		}

		// handle Y clipping
		if (sy < m_dma_state.topclip || sy > m_dma_state.botclip)
			goto clipy;

		// handle start skip
		if (ix < startskip)
		{
			tx = ((startskip - ix) / xstep) * xstep;
			ix += tx;
			o += (tx >> 8) * BitsPerPixel;
		}

		// handle end skip
		if ((width >> 8) > m_dma_state.width - m_dma_state.endskip)
			width = (m_dma_state.width - m_dma_state.endskip) << 8;

		// determine destination pointer
		d = &m_local_videoram[size_t(sy) * (m_big ? BIG_PITCH : 512)];

		// loop until we draw the entire width
		while (ix < width)
		{
			// only process if not clipped
			if (sx >= m_dma_state.leftclip && sx <= m_dma_state.rightclip)
			{
				if (Zero == NonZero)
				{
					// special case similar handling of zero/non-zero
					if (Zero == PIXEL_COLOR)
						d[sx] = color;
					else if (Zero == PIXEL_COPY)
						d[sx] = (EXTRACTGEN(mask)) | pal;
				}
				else
				{
					// otherwise, read the pixel and look
					int pixel = (EXTRACTGEN(mask));

					// non-zero pixel case
					if (pixel)
					{
						if (NonZero == PIXEL_COLOR)
							d[sx] = color;
						else if (NonZero == PIXEL_COPY)
							d[sx] = pixel | pal;
					}

					// zero pixel case
					else
					{
						if (Zero == PIXEL_COLOR)
							d[sx] = color;
						else if (Zero == PIXEL_COPY)
							d[sx] = pal;
					}
				}
			}

			// update pointers
			if (XFlip)
				sx = (sx - 1) & XPOSMASK;
			else
				sx = (sx + 1) & XPOSMASK;

			// advance to the next pixel
			if (!Scale)
			{
				ix += 0x100;
				o += BitsPerPixel;
			}
			else
			{
				tx = ix >> 8;
				ix += xstep;
				tx = (ix >> 8) - tx;
				o += BitsPerPixel * tx;
			}
		}

	clipy:
		// advance to the next row
		if (m_dma_state.yflip)
			sy = (sy - 1) & m_ymask;
		else
			sy = (sy + 1) & m_ymask;
		if (!Scale)
		{
			iy += 0x100;
			width = m_dma_state.width;
			if (Skip)
			{
				offset += 8;
				width -= (pre + post) >> 8;
				if (width > 0) offset += width * BitsPerPixel;
			}
			else
			{
				offset += width * BitsPerPixel;
			}
		}
		else
		{
			ty = iy >> 8;
			iy += m_dma_state.ystep;
			ty = (iy >> 8) - ty;
			if (!Skip)
			{
				offset += ty * m_dma_state.width * BitsPerPixel;
			}
			else if (ty--)
			{
				o = offset + 8;
				width = m_dma_state.width - ((pre + post) >> 8);
				if (width > 0) o += width * BitsPerPixel;
				while (ty--)
				{
					uint8_t const value = EXTRACTGEN(0xff);
					o += 8;
					pre = (value & 0x0f) << m_dma_state.preskip;
					post = ((value >> 4) & 0x0f) << m_dma_state.postskip;
					width = m_dma_state.width - pre - post;
					if (width > 0) o += width * BitsPerPixel;
				}
				offset = o;
			}
		}
	}
}

DEFINE_TEMPLATED_DMA_DRAW_GROUP(true,  true);
DEFINE_TEMPLATED_DMA_DRAW_GROUP(false, true);
DEFINE_TEMPLATED_DMA_DRAW_GROUP(true,  false);
DEFINE_TEMPLATED_DMA_DRAW_GROUP(false, false);


u16 midtunit_video_device::dma_r(offs_t offset)
{
	if (offset == 0)
		offset = 1;
	return m_dma_register[offset];
}

void midtunit_video_device::dma_w(offs_t offset, u16 data, u16 mem_mask)
{
	static const u8 register_map[2][16] =
	{
		{ 0,1,2,3,4,5,6,7,8,9,10,11,16,17,14,15 },
		{ 0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15 }
	};
	int const regbank = (m_dma_register[DMA_CONFIG] >> 5) & 1;
	int pixels = 0;

	int regnum = register_map[regbank][offset & 15];
	COMBINE_DATA(&m_dma_register[regnum]);
	if (regnum != DMA_COMMAND)
		return;

	int const command = m_dma_register[DMA_COMMAND];
	if (dma_irq_cb) dma_irq_cb(CLEAR_LINE);
	if (!(command & 0x8000))
		return;
	m_dma_count++;

	int const bpp = (command >> 12) & 7;
	m_dma_state.xpos = m_dma_register[DMA_XSTART] & XPOSMASK;
	m_dma_state.ypos = m_dma_register[DMA_YSTART] & m_ymask;
	m_dma_state.width = m_dma_register[DMA_WIDTH] & 0x3ff;
	m_dma_state.height = m_dma_register[DMA_HEIGHT] & 0x3ff;
	m_dma_state.palette = m_dma_register[DMA_PALETTE] & (m_keep_bit15 ? 0xff00 : 0x7f00);
	m_dma_state.color = m_dma_register[DMA_COLOR] & 0xff;
	m_dma_state.yflip = (command & 0x20) >> 5;
	m_dma_state.preskip = (command >> 8) & 3;
	m_dma_state.postskip = (command >> 10) & 3;
	m_dma_state.xstep = m_dma_register[DMA_SCALE_X] ? m_dma_register[DMA_SCALE_X] : 0x100;
	m_dma_state.ystep = m_dma_register[DMA_SCALE_Y] ? m_dma_register[DMA_SCALE_Y] : 0x100;
	m_dma_state.topclip = m_dma_register[DMA_TOPCLIP] & m_ymask;
	m_dma_state.botclip = m_dma_register[DMA_BOTCLIP] & m_ymask;
	m_dma_state.leftclip = m_dma_register[DMA_LEFTCLIP] & 0x3ff;
	m_dma_state.rightclip = m_dma_register[DMA_RIGHTCLIP] & 0x3ff;

	u32 gfxoffset = m_dma_register[DMA_OFFSETLO] | (m_dma_register[DMA_OFFSETHI] << 16);
	if ((command & 0x0f) == 0x0c)
		gfxoffset = 0;
	if (!m_gfx_rom_large && gfxoffset >= 0x2000000)
		gfxoffset -= 0x2000000;
	if (gfxoffset >= 0xf8000000)
		gfxoffset -= 0xf8000000;
	if (gfxoffset < 0x10000000)
		m_dma_state.offset = gfxoffset;
	else
		goto skipdma;
	if (command & 0x40)
	{
		m_dma_state.startskip = m_dma_register[DMA_LRSKIP] & 0xff;
		m_dma_state.endskip = m_dma_register[DMA_LRSKIP] >> 8;
	}
	else
	{
		m_dma_state.startskip = 0;
		m_dma_state.endskip = m_dma_register[DMA_LRSKIP];
	}

	if (m_flash_find && m_dma_state.width == 400 && m_dma_state.height == 256 && m_dma_state.palette == 0
		&& (m_dma_state.color == 0x11 || m_dma_state.color == 0x1b)
		&& m_dma_state.xstep == 0x100 && m_dma_state.ystep == 0x100 && !(command & 0x80))
	{
		// a screen flash (set_screen_flash): skipped, or widened to the whole screen; it takes
		// the blitter its original time
		m_flash_count++;
		pixels = 400 * 256;
		if (m_flash_on)
		{
			if (m_flash_w)
			{
				m_dma_state.xpos = (m_dma_state.xpos - m_flash_dx) & XPOSMASK;
				m_dma_state.width = m_flash_w;
				m_dma_state.height = m_flash_h;
			}
			draw(command, bpp);
		}
		goto skipdma;
	}
	if (m_translucent && dither_candidate(gfxoffset))
		draw_dither(command, bpp, gfxoffset);
	else
		draw(command, bpp);
	if (m_dma_state.xstep == 0x100 && m_dma_state.ystep == 0x100)
		pixels = m_dma_state.width * m_dma_state.height;
	else if (m_dma_state.xstep && m_dma_state.ystep)
		pixels = ((m_dma_state.width << 8) / m_dma_state.xstep) * ((m_dma_state.height << 8) / m_dma_state.ystep);
	else
		pixels = 0;

skipdma:
	m_dma_timer->adjust(attotime::from_nsec(s64(m_dma_ns) * pixels));
}

void midtunit_video_device::draw(int command, int bpp)
{
	int const i = (command & 0x1f) * 8 + bpp;
	if (m_dma_state.xstep == 0x100 && m_dma_state.ystep == 0x100)
	{
		if (command & 0x80) ((this)->*(m_dma_draw_skip_noscale[i]))();
		else ((this)->*(m_dma_draw_noskip_noscale[i]))();
	}
	else
	{
		if (command & 0x80) ((this)->*(m_dma_draw_skip_scale[i]))();
		else ((this)->*(m_dma_draw_noskip_scale[i]))();
	}
}

// ---------------------------------------------------------------------------
// Translucent dither (set_translucent): the game fakes see-through effects (the wrestlers'
// shadows) with one-colour checkerboard images, and moves them a pixel every other frame, so
// that on an arcade monitor they blur into a half-dark patch. Each image is checked the first
// time it is drawn: the video RAM rows it covers are compared before and after the blit. A
// one-colour checkerboard is marked as a dither, and every time it is drawn its area (each
// row from its first to its last pixel, widened to whole pixel pairs so the one-pixel shake
// does not show) is recorded with the colour that was under it. The video RAM keeps what the
// game drew (the game runs exactly as before); the picture shows those pixels, if nothing
// was drawn over them since, as half the background colour and half the dither's colour.
// ---------------------------------------------------------------------------

void midtunit_video_device::set_translucent(bool on)
{
	m_translucent = on;
	if (!on) return;
	size_t const n = m_big ? size_t(BIG_PITCH) * BIG_ROWS : 0x100000 / 2;
	if (m_tr_stamp.size() != n) { m_tr_stamp.assign(n, 0); m_tr_bg.assign(n, 0); m_tr_col.assign(n, 0); }
	if (m_scan_col.empty()) { m_scan_bg.assign(512 * 512, 0); m_scan_col.assign(512 * 512, 0); }
}

bool midtunit_video_device::dither_candidate(u32 gfxoffset)
{
	auto it = m_dither.find(gfxoffset);
	if (it != m_dither.end()) return it->second;
	// only small images are looked at (shadows are about 60 x 15)
	int const w = m_dma_state.width, h = m_dma_state.height;
	return w > 0 && h > 0 && w <= 256 && h <= 96 && m_dma_state.xstep >= 0x80 && m_dma_state.ystep >= 0x80;
}

bool midtunit_video_device::translucent_at(size_t idx, u16 cur, u16 &bg, u16 &col) const
{
	if (idx >= m_tr_stamp.size()) return false;
	u32 s = m_tr_stamp[idx];
	if (!s || s + 3 < m_tr_now) return false;           // not marked in the last frames
	if (cur != m_tr_bg[idx] && cur != m_tr_col[idx]) return false;   // drawn over since
	bg = m_tr_bg[idx];
	col = m_tr_col[idx];
	return true;
}

void midtunit_video_device::draw_dither(int command, int bpp, u32 gfxoffset)
{
	size_t const pitch = m_big ? BIG_PITCH : 512;
	int const rows = std::min<int>(int(m_ymask) + 1, ((m_dma_state.height << 8) / std::max<int>(1, m_dma_state.ystep)) + 2);
	m_snap.resize(size_t(rows) * pitch);
	m_snap_rows.resize(size_t(rows));
	int sy = m_dma_state.ypos;
	for (int r = 0; r < rows; r++)
	{
		m_snap_rows[size_t(r)] = sy;
		std::memcpy(&m_snap[size_t(r) * pitch], &m_local_videoram[size_t(sy) * pitch], pitch * sizeof(u16));
		sy = (m_dma_state.yflip ? sy - 1 : sy + 1) & int(m_ymask);
	}
	draw(command, bpp);

	// what changed, row by row
	auto found = m_dither.find(gfxoffset);
	bool const known = found != m_dither.end();
	int changed = 0, adjacent = 0, rows_hit = 0, flips = 0, prev_phase = -1;
	u16 colour = 0;
	bool one_colour = true;
	for (int r = 0; r < rows; r++)
	{
		const u16 *before = &m_snap[size_t(r) * pitch];
		const u16 *after = &m_local_videoram[size_t(m_snap_rows[size_t(r)]) * pitch];
		int first = -1, last = -2;
		for (size_t x = 0; x < pitch; x++)
		{
			if (before[x] == after[x]) continue;
			if (changed == 0) colour = after[x];
			else if (after[x] != colour) one_colour = false;
			if (int(x) == last + 1) adjacent++;
			if (first < 0) first = int(x);
			last = int(x);
			changed++;
		}
		if (first < 0) { prev_phase = -1; continue; }
		rows_hit++;
		if (prev_phase >= 0 && (first & 1) != prev_phase) flips++;
		prev_phase = first & 1;
	}
	if (!known)
	{
		// a one-colour checkerboard: no two pixels side by side, rows alternating
		bool dither = changed >= 12 && one_colour && adjacent * 10 <= changed && rows_hit >= 3 && flips * 10 >= (rows_hit - 1) * 7;
		m_dither[gfxoffset] = dither;
		if (!dither) return;
	}
	else if (!found->second || changed == 0)
		return;

	// record the area: each row from its first to its last pixel, in whole pixel pairs
	for (int r = 0; r < rows; r++)
	{
		size_t const row = size_t(m_snap_rows[size_t(r)]) * pitch;
		const u16 *before = &m_snap[size_t(r) * pitch];
		const u16 *after = &m_local_videoram[row];
		int first = -1, last = -1;
		for (size_t x = 0; x < pitch; x++)
			if (before[x] != after[x]) { if (first < 0) first = int(x); last = int(x); }
		if (first < 0) continue;
		first = std::max<int>(first & ~1, m_dma_state.leftclip);
		last = std::min<int>({ last | 1, m_dma_state.rightclip, int(pitch) - 1 });
		for (int x = first; x <= last; x++)
		{
			size_t const i = row + size_t(x);
			u16 bg = before[x];
			// over another dither drawn this frame: keep the colour under that one
			if (m_tr_stamp[i] == m_tr_now && bg == m_tr_col[i]) bg = m_tr_bg[i];
			m_tr_stamp[i] = m_tr_now;
			m_tr_bg[i] = bg;
			m_tr_col[i] = colour;
		}
	}
}

void midtunit_video_device::scanline_update(screen_device &screen, bitmap_ind16 &bitmap, int scanline, const tms340x0_device::display_params *params)
{
	u16 const *const src = &m_local_videoram[vidx((params->rowaddr << 9) & 0x3fe00)];
	u16 *const dest = &bitmap.pix(scanline);
	int coladdr = params->coladdr << 1;
	u16 const pmask = m_keep_bit15 ? 0xffff : 0x7fff;
	if (scanline >= 0 && scanline < 512) m_disp_row[scanline] = u16(params->rowaddr & 0x1ff);
	if (m_translucent && !m_big && scanline >= 0 && scanline < 512)
	{
		// translucent dither: what each pixel of the line mixes (scan_translucent)
		size_t const base = vidx((params->rowaddr << 9) & 0x3fe00);
		u16 *sb = &m_scan_bg[size_t(scanline) * 512], *sc = &m_scan_col[size_t(scanline) * 512];
		for (int x = params->heblnk; x < params->hsblnk && x < 512; x++)
		{
			size_t const i = base + (size_t(coladdr + (x - params->heblnk)) & 0x1ff);
			u16 bg, col;
			if (translucent_at(i, m_local_videoram[i], bg, col)) { sb[x] = bg; sc[x] = col; }
			else sc[x] = 0;
		}
	}
	for (int x = params->heblnk; x < params->hsblnk; x++)
		dest[x] = src[coladdr++ & 0x1ff] & pmask;
}
