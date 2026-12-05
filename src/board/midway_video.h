// midway_video.h - Midway Wolf-unit video + DMA blitter.
// Port of MAME's midtunit_v.cpp (BSD-3-Clause, Alex Pasadyn, Zsolt Vasvari,
// Ernesto Corvi, Aaron Giles) to the minimame framework.
#pragma once
#include "emu.h"
#include "cpu/tms34010/tms34010.h"
#include <unordered_map>
#include <vector>

class midtunit_video_device
{
public:

	explicit midtunit_video_device(running_machine &m) : m_machine(m) {}

	void start(const u8 *gfxrom, size_t gfxrom_size);
	void set_gfx_rom_large(bool large) { m_gfx_rom_large = large; }
	// keep palette bit 15 (palettes 128-255) through DMA and scanout, for boards whose video
	// mux treats it as "show the background colour" (WWF WrestleMania); off = MAME behaviour
	void set_keep_pal_bit15(bool keep) { m_keep_bit15 = keep; }
	// "Big" video RAM (WWF WrestleMania widescreen): 1024 x 1024 pixels instead of the board's
	// 512 x 1024, with 10-bit DMA Y, so the game can draw a larger screen than the hardware
	// shows. The CPU's view (512 pixel pitch) and the shift registers map onto it row for row;
	// the machine builds its picture from it with big_row(). Call before start().
	static constexpr int BIG_PITCH = 1024, BIG_ROWS = 1024;
	void set_big_vram(bool big) { m_big = big; m_ymask = big ? 0x3ff : 0x1ff; }
	// time the blitter takes per pixel (MAME: 41 ns). The game waits for each blit, so a
	// bigger screen than the board's needs a faster blitter to finish a frame in time.
	void set_dma_ns_per_pixel(u32 ns) { m_dma_ns = ns; }
	// translucent dither (midway_video.cpp): one-colour checkerboard images (the shadows) are
	// shown as a half-dark patch instead of the checkerboard. Picture only; the video RAM and
	// the game are unchanged. Call after start().
	void set_translucent(bool on);
	bool translucent() const { return m_translucent; }
	// WWF screen flashes (WRESTLE2.ASM flash_white / flash_red: one blit of a single colour over
	// the 400 x 256 screen, for a frame). find: recognise them at all (WWF only). on: false
	// skips them (photosensitivity option). wide_dx/w/h: draw them that many pixels further
	// left and that size instead (widescreen: the whole 640 x 302 screen); 0 keeps them as they
	// are. The game's timing is unchanged either way (the blit still takes its original time).
	void set_screen_flash(bool find, bool on, int wide_dx = 0, int wide_w = 0, int wide_h = 0)
	{ m_flash_find = find; m_flash_on = on; m_flash_dx = wide_dx; m_flash_w = wide_w; m_flash_h = wide_h; }
	u32 m_flash_count = 0;                // flashes seen (tests)
	void next_frame() { m_tr_now++; }     // once per captured frame
	// video RAM pixel idx (with its value cur) is inside a dither: mix colours bg and col
	bool translucent_at(size_t idx, u16 cur, u16 &bg, u16 &col) const;
	size_t big_index(int row, int x) const { return size_t(row & (BIG_ROWS - 1)) * BIG_PITCH + size_t(x); }
	// the same for the pixel shown at (scanline, x) of the last scanline_update (board's video
	// RAM size only); false outside dithers
	bool scan_translucent(int scanline, int x, u16 &bg, u16 &col) const
	{
		if (!m_translucent || m_big || scanline < 0 || scanline >= 512 || x < 0 || x >= 512) return false;
		size_t i = size_t(scanline) * 512 + size_t(x);
		if (!m_scan_col[i]) return false;
		bg = m_scan_bg[i]; col = m_scan_col[i];
		return true;
	}
	const u16 *big_row(int row) const { return &m_local_videoram[size_t(row & (BIG_ROWS - 1)) * BIG_PITCH]; }
	u16 *big_row_w(int row) { return &m_local_videoram[size_t(row & (BIG_ROWS - 1)) * BIG_PITCH]; }   // tests
	// video RAM row (512-pitch units) that the display showed on a scanline
	int display_row(int scanline) const { return (scanline >= 0 && scanline < 512) ? m_disp_row[scanline] : 0; }
	std::function<void(int)> dma_irq_cb;

	void to_shiftreg(offs_t address, u16 *shiftreg);
	void from_shiftreg(offs_t address, u16 *shiftreg);
	void scanline_update(screen_device &screen, bitmap_ind16 &bitmap, int scanline, const tms340x0_device::display_params *params);

	u16 midtunit_vram_r(offs_t offset);
	void midtunit_vram_w(offs_t offset, u16 data, u16 mem_mask = 0xffff);
	u16 midtunit_gfxrom_r(offs_t offset);
	u16 midwunit_gfxrom_r(offs_t offset);
	void midtunit_vram_data_w(offs_t offset, u16 data, u16 mem_mask = 0xffff);
	void midtunit_vram_color_w(offs_t offset, u16 data, u16 mem_mask = 0xffff);
	u16 midtunit_vram_data_r(offs_t offset);
	u16 midtunit_vram_color_r(offs_t offset);
	u16 dma_r(offs_t offset);
	void dma_w(offs_t offset, u16 data, u16 mem_mask = 0xffff);
	void midtunit_control_w(offs_t offset, u16 data, u16 mem_mask = 0xffff);
	void midwunit_control_w(offs_t offset, u16 data, u16 mem_mask = 0xffff);
	u16 midwunit_control_r() { return m_midtunit_control; }

	enum op_type_t { PIXEL_SKIP = 0, PIXEL_COLOR = 1, PIXEL_COPY = 2 };

	// counters for diagnostics
	u64 m_dma_count = 0;

private:
	running_machine &m_machine;
	const u8 *m_gfxrom = nullptr;
	size_t m_gfxrom_size = 0;
	emu_timer *m_dma_timer = nullptr;

	static constexpr u32 XPOSMASK = 0x3ff;
	static constexpr u32 YPOSMASK = 0x1ff;   // the board's; dma_draw uses m_ymask

	// index of a pixel given in the board's 512-pitch layout
	size_t vidx(size_t i512) const { return m_big ? ((i512 >> 9) * BIG_PITCH + (i512 & 511)) : i512; }

	template <int BitsPerPixel, bool XFlip, bool Skip, bool Scale, op_type_t Zero, op_type_t NonZero> void dma_draw();
	void dma_draw_none() {}
	void draw(int command, int bpp);
	bool dither_candidate(u32 gfxoffset);
	void draw_dither(int command, int bpp, u32 gfxoffset);
	bool m_translucent = false;
	bool m_flash_find = false, m_flash_on = true;
	int m_flash_dx = 0, m_flash_w = 0, m_flash_h = 0;
	u32 m_tr_now = 1;
	std::unordered_map<u32, bool> m_dither;          // image (ROM offset) -> is a dither
	std::vector<u32> m_tr_stamp;                     // per video RAM pixel: frame it was marked
	std::vector<u16> m_tr_bg, m_tr_col;              // colour under the dither, dither colour
	std::vector<u16> m_scan_bg, m_scan_col;          // per displayed pixel (board's video RAM)
	std::vector<u16> m_snap;
	std::vector<int> m_snap_rows;
	typedef void (midtunit_video_device::*draw_func)();
	draw_func m_dma_draw_skip_scale[8 * 32];
	draw_func m_dma_draw_noskip_scale[8 * 32];
	draw_func m_dma_draw_skip_noscale[8 * 32];
	draw_func m_dma_draw_noskip_noscale[8 * 32];

	enum
	{
		DMA_LRSKIP = 0, DMA_COMMAND, DMA_OFFSETLO, DMA_OFFSETHI, DMA_XSTART, DMA_YSTART,
		DMA_WIDTH, DMA_HEIGHT, DMA_PALETTE, DMA_COLOR, DMA_SCALE_X, DMA_SCALE_Y,
		DMA_TOPCLIP, DMA_BOTCLIP, DMA_UNKNOWN_E, DMA_CONFIG, DMA_LEFTCLIP, DMA_RIGHTCLIP
	};

	u16 m_midtunit_control = 0;
	bool m_gfx_rom_large = false;
	bool m_keep_bit15 = false;
	bool m_big = false;
	u16 m_big_sr[2 * BIG_PITCH] = {};   // shift register contents as full big rows
	u32 m_ymask = 0x1ff;
	u32 m_dma_ns = 41;
	u16 m_disp_row[512] = {};
	u32 m_gfxbank_offset[2] = { 0, 0x400000 };
	std::unique_ptr<u16[]> m_local_videoram;
	u8 m_videobank_select = 0;
	u16 m_dma_register[18] = {};

	struct dma_state
	{
		const u8 *gfxrom;
		u32 offset;
		s32 rowbits;
		s32 xpos, ypos, width, height;
		u16 palette, color;
		u8 yflip, preskip, postskip;
		s32 topclip, botclip, leftclip, rightclip;
		s32 startskip, endskip;
		u16 xstep, ystep;
	};
	dma_state m_dma_state;
	std::vector<u8> m_gfx_padded;   // gfx rom + guard bytes for the bit extractor
};
