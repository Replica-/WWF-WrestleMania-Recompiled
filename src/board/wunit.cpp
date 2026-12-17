// wunit.cpp - Midway Wolf-unit board (see header)
#include "wunit.h"
#include "../recomp/rc_abi.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

static constexpr u32 CPU_CLOCK = 50000000;
static constexpr u32 PIXEL_CLOCK = 8000000;

wunit_machine::wunit_machine(wunit_roms roms, bool wide)
	: m_maincpu(machine_config(), "maincpu", nullptr, CPU_CLOCK)
	, m_video(m_machine)
	, m_dcs(m_machine)
	, m_roms(std::move(roms))
	, m_wide(wide)
{
	m_roms.program.resize(0x100000, 0xff);
	m_roms.gfx.resize(0x2000000, 0);
	m_ram.assign(0x40000, 0);
	m_nvram.assign(0x6000, 0);
	m_palram.assign(0x8000, 0);
	std::fill(std::begin(m_pens), std::end(m_pens), 0);
	m_mixer.init(m_machine, 48000);

	screen_device &scr = m_machine.screen();
	scr.set_raw(PIXEL_CLOCK, 506, 101, 501, 289, 20, 274);
	scr.m_update_ind16 = [this](screen_device &s, bitmap_ind16 &bm, const rectangle &clip) { m_maincpu.tms340x0_ind16(s, bm, clip); };
	scr.on_vblank = [this] { capture_frame(); };

	m_machine.add_cpu(m_maincpu);
	m_maincpu.set_bus(AS_PROGRAM, this);
	m_maincpu.set_halt_on_reset(false);
	m_maincpu.set_pixel_clock(PIXEL_CLOCK);
	m_maincpu.set_pixels_per_clock(1);
	m_maincpu.set_screen(scr);
	m_maincpu.set_scanline_ind16_callback([this](screen_device &s, bitmap_ind16 &b, int line, const tms340x0_device::display_params *p) { m_video.scanline_update(s, b, line, p); });
	m_maincpu.set_shiftreg_in_callback([this](offs_t a, u16 *sr) { m_video.to_shiftreg(a, sr); });
	m_maincpu.set_shiftreg_out_callback([this](offs_t a, u16 *sr) { m_video.from_shiftreg(a, sr); });
	m_maincpu.start();

	m_video.set_gfx_rom_large(true);
	m_video.set_keep_pal_bit15(true);
	if (m_wide)
	{
		// WWF widescreen: the game draws a 640 x 302 screen. With the board's blitter (41 ns a
		// pixel) the 1.9 times bigger screen often takes longer than a frame to draw, and the
		// game shows each picture twice (43.7% of the fight frames, about 27 pictures a second
		// while the camera pans: cattest CAMLOG). A blitter as much faster as the screen is
		// bigger (41 * 400*254 / (640*302) = 21.5 ns) draws it in the board's time again.
		m_video.set_big_vram(true);
		m_video.set_dma_ns_per_pixel(21);
	}
	if (const char *ns = std::getenv("WWF_DMA_NS")) m_video.set_dma_ns_per_pixel(u32(std::atoi(ns)));   // tests
	// tests: WWF_HOLE_CHECK=1 finds fight pixels the game did not draw (status(), stderr)
	m_hole_check = m_wide && std::getenv("WWF_HOLE_CHECK") != nullptr;
	m_video.start(m_roms.gfx.data(), m_roms.gfx.size());
	set_screen_flashes(true);
	m_video.dma_irq_cb = [this](int state) { m_maincpu.set_input_line(0, state); };

	m_dcs.start(m_roms.dcs, m_mixer);

	m_frame.assign(size_t(m_vis_w) * m_vis_h, 0);
	find_camera();
	reset();
}

// The display code (DISPLAY.ASM, before the object list is drawn) reads the camera:
//   movi WORLDTLX,b0 / move *b0+,b3,L / move *b0+,b4,L / srl 16,b3 / movx b3,b4
// The words around the address are the same in every build of it, so the address is found
// by them (rev 1.30 and the widescreen patch of it: 0x01000130).
void wunit_machine::find_camera()
{
	static const u16 tail[] = { 0x9613, 0x9614, 0x2e13, 0xec74 };
	const std::vector<u8> &p = m_roms.program;
	size_t n = p.size() / 2;
	auto word = [&](size_t i) { return u16(p[i * 2] | (p[i * 2 + 1] << 8)); };
	for (size_t i = 0; i + 7 <= n; i++)
	{
		if (word(i) != 0x09f0) continue;                   // movi IL,b0
		bool ok = true;
		for (size_t k = 0; k < 4 && ok; k++) ok = word(i + 3 + k) == tail[k];
		if (!ok) continue;
		u32 a = u32(word(i + 1)) | (u32(word(i + 2)) << 16);
		if (a >= 0x01000000 && a <= 0x013fffc0 && (a & 15) == 0) { m_cam_addr = a; return; }
	}
}

bool wunit_machine::camera(double &x, double &y) const
{
	if (!m_cam_addr || !m_cam_view) return false;
	x = double(m_cam_x) / 65536.0;
	y = double(m_cam_y) / 65536.0;
	return true;
}

wunit_machine::~wunit_machine() = default;

void wunit_machine::reset()
{
	m_maincpu.reset();
	for (int i = 0; i < 16; i++) m_ioshuffle[i] = u8(i % 8);
	m_dcs.reset_w(0);
	m_dcs.reset_w(1);
	pic_generate(PIC_UPPER);
	pic_reset_w(1);
}

double wunit_machine::refresh_hz() const
{
	return const_cast<running_machine &>(m_machine).screen().frame_period().as_hz();
}

void wunit_machine::run_frame()
{
	u64 start = m_frames;
	attotime limit = m_machine.m_basetime + attotime::from_msec(100);
	while (m_frames == start && m_machine.m_basetime < limit)
		m_machine.run_until(m_machine.m_basetime + attotime::from_usec(500));
}

void wunit_machine::capture_frame()
{
	screen_device &scr = m_machine.screen();
	const rectangle &vis = scr.visible_area();
	int w = vis.width(), h = vis.height();
	if (m_cam_addr)
	{
		size_t i = (m_cam_addr - 0x01000000) >> 4;
		m_cam_x = s32(u32(m_ram[i]) | (u32(m_ram[i + 1]) << 16));
		m_cam_y = s32(u32(m_ram[i + 2]) | (u32(m_ram[i + 3]) << 16));
	}
	if (m_wide)
	{
		// WWF widescreen: the game (widescreen build, tools/wwf/widescreen.py) draws a
		// WIDE_W x WIDE_H screen into the big video RAM: page 0 at row 0, page 1 at row
		// WIDE_PAGE1, screen x 0 at column WIDE_PAD, the original screen at rows 0-253.
		// The display still points at row 0 or 256 for the page it shows.
		w = WIDE_W; h = WIDE_H;
		if (w != m_vis_w || h != m_vis_h) { m_vis_w = w; m_vis_h = h; m_frame.assign(size_t(w) * h, 0); }
		int base = m_video.display_row(vis.min_y) >= 128 ? WIDE_PAGE1 : 0;
		// the whole page during a match; the 4:3 view otherwise and during the tile wipe between
		// rounds (it covers only the original 400 x 254). The view zooms between the two over
		// ZOOM_FRAMES frames instead of jumping.
		constexpr float ZOOM_FRAMES = 20.0f;
		// Out of a match it cuts straight to 4:3, as the game cuts to its next screen.
		const bool match = wide_full_now(), wipe = round_wipe_now();   // both run every frame
		m_zoom = !match ? 0.0f : !wipe ? std::min(1.0f, m_zoom + 1.0f / ZOOM_FRAMES) : std::max(0.0f, m_zoom - 1.0f / ZOOM_FRAMES);
		m_cam_view = m_zoom >= 1.0f;
		auto page = [&](u32 *out) {
			for (int y = 0; y < h; y++)
			{
				const u16 *src = m_video.big_row(base + y);
				u32 *dst = out + size_t(y) * w;
				for (int x = 0; x < w; x++) dst[x] = (src[x] & 0x8000) ? 0xff000000u : m_pens[src[x] & 0x7fff];
				if (m_video.translucent())
					for (int x = 0; x < w; x++)
					{
						u16 bg, col;
						if (m_video.translucent_at(m_video.big_index(base + y, x), src[x], bg, col)) dst[x] = mix(bg, col);
					}
			}
		};
		if (m_cam_view)
		{
			page(m_frame.data());
			if (m_hole_check)
			{
				// tests: the game erases a page by copying video RAM rows 510-511 over it (they
				// lie outside both pages) and then draws the screen. Filling those rows with a
				// marker makes every pixel the game did not draw after the erase show the marker.
				const u16 MARK = 0xfffe;
				for (int r = 510; r <= 511; r++)
				{
					u16 *row = m_video.big_row_w(r);
					for (int x = 0; x < midtunit_video_device::BIG_PITCH; x++) row[x] = MARK;
				}
				u32 n = 0;
				int minx = w, maxx = -1, miny = h, maxy = -1;
				for (int y = 0; y < h; y++)
				{
					const u16 *row = m_video.big_row(base + y);
					for (int x = 0; x < w; x++)
						if (row[x] == MARK)
						{
							n++;
							minx = std::min(minx, x); maxx = std::max(maxx, x); miny = std::min(miny, y); maxy = std::max(maxy, y);
						}
				}
				// sanity: columns 640-1023 of the page are erased but never drawn, so they must
				// hold the marker if the erase copied it
				u32 off = 0;
				for (int y = 0; y < h; y++)
				{
					const u16 *row = m_video.big_row(base + y);
					for (int x = w; x < midtunit_video_device::BIG_PITCH; x++) off += row[x] == MARK;
				}
				m_mark_offscreen = off;
				if (n && m_ingame_frames >= 30)
				{
					if (n < u32(w * h / 4)) m_hole_frames++; else m_skip_frames++;
					std::fprintf(stderr, "undrawn frame=%llu pixels=%u box=%d,%d-%d,%d\n", (unsigned long long)m_frames, n, minx, miny, maxx, maxy);
				}
			}
		}
		else
		{
			// outside the fight: the original 400 x 254 screen, scaled up to the full height
			// (same shape), centred, black or filled at the sides
			constexpr int SW = 400, SH = 254;
			m_pic43.resize(size_t(SW) * SH);
			for (int y = 0; y < SH; y++)
			{
				const u16 *src = m_video.big_row(base + y) + WIDE_PAD;
				u32 *dst = &m_pic43[size_t(y) * SW];
				for (int x = 0; x < SW; x++) dst[x] = (src[x] & 0x8000) ? 0xff000000u : m_pens[src[x] & 0x7fff];
				if (m_video.translucent())
					for (int x = 0; x < SW; x++)
					{
						u16 bg, col;
						if (m_video.translucent_at(m_video.big_index(base + y, x + WIDE_PAD), src[x], bg, col)) dst[x] = mix(bg, col);
					}
			}
			// sharp bilinear: each source pixel stays a solid block, only the seams between
			// blocks are blended (no uneven pixel widths at the non-integer scale)
			const float scale = float(h) / float(SH);
			const int pw = (int(float(SW) * scale + 0.5f) + 1) & ~1, ox = (w - pw) / 2;
			auto axis = [scale](int o, int n, int &i0, int &i1, float &f) {
				const float s = (float(o) + 0.5f) / scale - 0.5f;
				const float fl = std::floor(s);
				i0 = std::clamp(int(fl), 0, n - 1); i1 = std::clamp(int(fl) + 1, 0, n - 1);
				f = std::clamp((s - fl - 0.5f) * scale + 0.5f, 0.0f, 1.0f);
			};
			auto lerp = [](u32 a, u32 b, float f) {
				u32 c = 0xff000000u;
				for (int sh = 0; sh <= 16; sh += 8)
				{
					const float va = float((a >> sh) & 0xff), vb = float((b >> sh) & 0xff);
					c |= u32(int(va + (vb - va) * f + 0.5f)) << sh;
				}
				return c;
			};
			std::fill(m_frame.begin(), m_frame.end(), 0xff000000u);
			for (int y = 0; y < h; y++)
			{
				int y0, y1; float fy;
				axis(y, SH, y0, y1, fy);
				const u32 *r0 = &m_pic43[size_t(y0) * SW], *r1 = &m_pic43[size_t(y1) * SW];
				u32 *dst = &m_frame[size_t(y) * w + ox];
				for (int x = 0; x < pw; x++)
				{
					int x0, x1; float fx;
					axis(x, SW, x0, x1, fx);
					dst[x] = lerp(lerp(r0[x0], r0[x1], fx), lerp(r1[x0], r1[x1], fx), fy);
				}
			}
			if (m_side_fill) fill_sides(ox, pw);
			if (m_zoom > 0.0f)
			{
				// between the 4:3 view (scale s0, the original screen in the middle) and the whole
				// page (scale 1): the page at scale s, page x w/2 kept in the middle and row 0 at
				// the top. Outside the original screen the page (arena; stale or black during the
				// wipe) blends with the 4:3 view's fill at the same page point.
				m_zoom_a = m_frame;
				m_zoom_b.resize(size_t(w) * h);
				page(m_zoom_b.data());
				const float e = m_zoom * m_zoom * (3.0f - 2.0f * m_zoom);   // ease in and out
				const float s0 = float(h) / float(SH), s = s0 + (1.0f - s0) * e, cx = 0.5f * float(w);
				auto sharp = [](float sc, float sz, int n, int &i0, int &i1, float &f) {
					const float fl = std::floor(sc);
					i0 = std::clamp(int(fl), 0, n - 1); i1 = std::clamp(int(fl) + 1, 0, n - 1);
					f = std::clamp((sc - fl - 0.5f) * sz + 0.5f, 0.0f, 1.0f);
				};
				const u32 *b = m_zoom_b.data();
				for (int y = 0; y < h; y++)
				{
					const float py = (float(y) + 0.5f) / s - 0.5f;
					int y0, y1; float fy;
					sharp(py, s, h, y0, y1, fy);
					const int ay = std::clamp(int((py + 0.5f) * s0), 0, h - 1);
					for (int x = 0; x < w; x++)
					{
						const float px = (float(x) + 0.5f - cx) / s + cx - 0.5f;
						int x0, x1; float fx;
						sharp(px, s, w, x0, x1, fx);
						u32 c = lerp(lerp(b[size_t(y0) * w + x0], b[size_t(y0) * w + x1], fx), lerp(b[size_t(y1) * w + x0], b[size_t(y1) * w + x1], fx), fy);
						const bool in43 = px > float(WIDE_PAD) - 0.5f && px < float(WIDE_PAD + SW) - 0.5f && py < float(SH) - 0.5f;
						if (!in43)
						{
							const int ax = std::clamp(int((px + 0.5f - cx) * s0 + cx), 0, w - 1);
							c = lerp(m_zoom_a[size_t(ay) * w + ax], c, e);
						}
						m_frame[size_t(y) * w + x] = c;
					}
				}
			}
		}
		m_video.next_frame();
		m_frames++;
		return;
	}
	if (w != m_vis_w || h != m_vis_h)
	{
		m_vis_w = w; m_vis_h = h;
		m_frame.assign(size_t(w) * h, 0);
	}
	for (int y = 0; y < h; y++)
	{
		const u16 *src = &scr.m_bitmap.pix(vis.min_y + y, vis.min_x);
		u32 *dst = &m_frame[size_t(y) * w];
		// WWF: the video mux (VMUX) shows pixels of palette 128 (bit 15) as the background colour.
		// WWF's boot screen relies on it to hide a "LEVEL 1 SECURITY CHECK" line that only
		// bootleg boards display (DIAG.ASM POWERCMOS: "won't show up ... only on pirate hardware").
		for (int x = 0; x < w; x++) dst[x] = (src[x] & 0x8000) ? 0xff000000u : m_pens[src[x] & 0x7fff];
		if (m_video.translucent())
			for (int x = 0; x < w; x++)
			{
				u16 bg, col;
				if (m_video.scan_translucent(vis.min_y + y, vis.min_x + x, bg, col)) dst[x] = mix(bg, col);
			}
	}
	m_video.next_frame();
	m_frames++;
}

// half the background colour and half the dither's (translucent shadows)
u32 wunit_machine::mix(u16 bg, u16 col) const
{
	u32 a = (bg & 0x8000) ? 0 : m_pens[bg & 0x7fff], b = (col & 0x8000) ? 0 : m_pens[col & 0x7fff];
	return 0xff000000u | (((a & 0xfefefeu) + (b & 0xfefefeu)) >> 1);
}

void wunit_machine::set_translucent_shadows(bool on) { m_video.set_translucent(on); }

// WWF widescreen, 4:3 screens (menus, records, bios, logos): fill the black beside the
// original 400 x 254 picture (m_pic43, shown scaled up to the frame's height, pw wide at
// column ox) with the picture's own edges, mirrored
// across the border and blurred and darkened more the further out they reach, so the backdrop
// seems to carry on. Picture only. Blur: a box-filtered pyramid of the 4:3 picture (halves),
// sampled bilinearly between two levels, from level 1 at the border to level FAR at the frame
// edge; mirrored text is unreadable from level 1.
void wunit_machine::fill_sides(int ox, int pw)
{
	constexpr int SW = 400, SH = 254, LEVELS = 5;
	constexpr float FAR = 4.0f, DARK_NEAR = 0.78f, DARK_FAR = 0.42f, REACH = 0.5f;
	const int w = m_vis_w, h = m_vis_h;
	const float scale = float(pw) / float(SW);   // frame pixels per picture pixel
	// level 0: the picture as floats; level k: 2x2 box average of level k-1
	int lw[LEVELS], lh[LEVELS];
	lw[0] = SW; lh[0] = SH;
	for (int k = 1; k < LEVELS; k++) { lw[k] = (lw[k - 1] + 1) / 2; lh[k] = (lh[k - 1] + 1) / 2; }
	for (int k = 0; k < LEVELS; k++) m_fill_lv[k].resize(size_t(lw[k]) * lh[k] * 3);
	for (int y = 0; y < SH; y++)
	{
		const u32 *s = &m_pic43[size_t(y) * SW];
		float *d = &m_fill_lv[0][size_t(y) * SW * 3];
		for (int x = 0; x < SW; x++, d += 3)
		{
			d[0] = float((s[x] >> 16) & 0xff); d[1] = float((s[x] >> 8) & 0xff); d[2] = float(s[x] & 0xff);
		}
	}
	for (int k = 1; k < LEVELS; k++)
	{
		const float *a = m_fill_lv[k - 1].data();
		float *d = m_fill_lv[k].data();
		const int pw = lw[k - 1], ph = lh[k - 1];
		for (int y = 0; y < lh[k]; y++)
			for (int x = 0; x < lw[k]; x++)
			{
				const int x0 = 2 * x, x1 = std::min(2 * x + 1, pw - 1), y0 = 2 * y, y1 = std::min(2 * y + 1, ph - 1);
				for (int c = 0; c < 3; c++)
					d[(size_t(y) * lw[k] + x) * 3 + c] = 0.25f * (a[(size_t(y0) * pw + x0) * 3 + c] + a[(size_t(y0) * pw + x1) * 3 + c]
					                                            + a[(size_t(y1) * pw + x0) * 3 + c] + a[(size_t(y1) * pw + x1) * 3 + c]);
			}
	}
	// bilinear sample of level k at picture coordinates (u, v) in level-0 pixels
	auto sample = [&](int k, float u, float v, float *out) {
		const float s = 1.0f / float(1 << k);
		float fx = std::clamp((u + 0.5f) * s - 0.5f, 0.0f, float(lw[k] - 1));
		float fy = std::clamp((v + 0.5f) * s - 0.5f, 0.0f, float(lh[k] - 1));
		const int x0 = int(fx), y0 = int(fy), x1 = std::min(x0 + 1, lw[k] - 1), y1 = std::min(y0 + 1, lh[k] - 1);
		const float tx = fx - float(x0), ty = fy - float(y0);
		const float *p = m_fill_lv[k].data();
		for (int c = 0; c < 3; c++)
		{
			const float top = p[(size_t(y0) * lw[k] + x0) * 3 + c] * (1 - tx) + p[(size_t(y0) * lw[k] + x1) * 3 + c] * tx;
			const float bot = p[(size_t(y1) * lw[k] + x0) * 3 + c] * (1 - tx) + p[(size_t(y1) * lw[k] + x1) * 3 + c] * tx;
			out[c] = top * (1 - ty) + bot * ty;
		}
	};
	// the picture fills the frame's height, so only the sides are filled: full blur and
	// darkness at the frame's edges
	const int side = std::max(ox, 1);
	for (int y = 0; y < h; y++)
	{
		const float v = (float(y) + 0.5f) / scale - 0.5f;
		u32 *row = &m_frame[size_t(y) * w];
		for (int x = 0; x < w; x++)
		{
			const int dx = x < ox ? ox - x : x >= ox + pw ? x - (ox + pw - 1) : 0;
			if (!dx) { x = ox + pw - 1; continue; }   // inside the picture: skip the row's middle
			// mirrored, and stretched REACH times: the fill only reads the strip of the picture
			// nearest the border (usually plain backdrop), not logos further in
			const float m = float(dx - 1) / scale * REACH;
			const float u = x < ox ? m : float(SW - 1) - m;
			const float t = std::min(1.0f, float(dx) / float(side));
			const float lv = 1.0f + (FAR - 1.0f) * t;
			const int k0 = std::min(int(lv), LEVELS - 1), k1 = std::min(k0 + 1, LEVELS - 1);
			const float f = lv - float(k0);
			float a[3], b[3];
			sample(k0, u, v, a);
			sample(k1, u, v, b);
			const float dark = DARK_NEAR + (DARK_FAR - DARK_NEAR) * t;
			u32 c = 0xff000000u;
			for (int i = 0; i < 3; i++)
			{
				const int q = int((a[i] + (b[i] - a[i]) * f) * dark + 0.5f);
				c |= u32(std::clamp(q, 0, 255)) << (16 - 8 * i);
			}
			row[x] = c;
		}
	}
}

void wunit_machine::set_inputs(const cabinet_inputs &in)
{
	auto pl = [&](int p) -> u16 {
		const auto &q = in.p[p];
		u16 v = 0;
		if (q.up) v |= 0x01;
		if (q.down) v |= 0x02;
		if (q.left) v |= 0x04;
		if (q.right) v |= 0x08;
		if (q.punch) v |= 0x10;
		if (q.block) v |= 0x20;
		if (q.power_punch) v |= 0x40;
		return v;
	};
	// MAME wwfmania ports: IN0 = joysticks + punch / block / power punch,
	// IN1 = kick / power kick (P1 bits 0-1, P2 bits 4-5); two players only
	m_ports[0] = u16(~(pl(0) | (pl(1) << 8)));
	u16 k = 0;
	if (in.p[0].kick) k |= 0x01;
	if (in.p[0].power_kick) k |= 0x02;
	if (in.p[1].kick) k |= 0x10;
	if (in.p[1].power_kick) k |= 0x20;
	m_ports[1] = u16(~k);
	u16 v = 0;
	if (in.p[0].coin) v |= 0x0001;
	if (in.p[1].coin) v |= 0x0002;
	if (in.p[0].start) v |= 0x0004;
	if (in.test) v |= 0x0010;
	if (in.p[1].start) v |= 0x0020;
	if (in.service) v |= 0x0040;
	if (in.p[2].coin) v |= 0x0080;
	if (in.p[3].coin) v |= 0x0100;
	if (in.p[2].start) v |= 0x0200;
	if (in.p[3].start) v |= 0x0400;
	if (in.volume_down) v |= 0x0800;
	if (in.volume_up) v |= 0x1000;
	m_ports[3] = u16(~v);
}

void wunit_machine::set_dips(const dip_settings &d)
{
	u16 v = 0x7ffd;   // WWF DSW defaults (MAME wwfmania input ports)
	if (d.test_switch) v &= ~0x0001;
	if (d.powerup_test) v |= 0x0002;
	v &= ~0x0c00;
	v |= (d.country == 1) ? 0x0800 : (d.country == 2) ? 0x0400 : 0x0c00;
	if (d.free_play) v = (v & ~0x7000) | 0x8000;
	m_ports[2] = v;
}

void wunit_machine::take_audio(std::vector<float> &out) { m_mixer.render(out); }

std::vector<u8> wunit_machine::nvram() const
{
	std::vector<u8> d(m_nvram.size() * 2);
	for (size_t i = 0; i < m_nvram.size(); i++) { d[i * 2] = u8(m_nvram[i]); d[i * 2 + 1] = u8(m_nvram[i] >> 8); }
	return d;
}

void wunit_machine::set_nvram(const std::vector<u8> &d)
{
	for (size_t i = 0; i < m_nvram.size() && i * 2 + 1 < d.size(); i++)
		m_nvram[i] = u16(d[i * 2] | (d[i * 2 + 1] << 8));
}

std::string wunit_machine::status() const
{
	auto &d = const_cast<dcs_audio &>(m_dcs);
	std::string s = string_format("frames=%llu dma=%llu dcs in=%u out=%u dacirq=%u cyc=%llu", (unsigned long long)m_frames, (unsigned long long)m_video.m_dma_count,
		d.m_dbg_in, d.m_dbg_out, d.m_dbg_irq, (unsigned long long)d.cpu().get_pc());
	if (m_hole_check)
		s += string_format(" hole_frames=%u skipped_frames=%u marker_offscreen=%u", m_hole_frames, m_skip_frames, m_mark_offscreen);
	return s;
}

// ---------------------------------------------------------------------------
// serial PIC (simulation; MAME midway_serial_pic_device)
// ---------------------------------------------------------------------------
void wunit_machine::pic_generate(int upper)
{
	int year = 1996, month = 12, day = 11;
	u32 serial_number = 123450 + u32(upper) * 1000000;
	u8 d[9];
	d[0] = (serial_number / 100000000) % 10; d[1] = (serial_number / 10000000) % 10; d[2] = (serial_number / 1000000) % 10;
	d[3] = (serial_number / 100000) % 10; d[4] = (serial_number / 10000) % 10; d[5] = (serial_number / 1000) % 10;
	d[6] = (serial_number / 100) % 10; d[7] = (serial_number / 10) % 10; d[8] = serial_number % 10;
	m_pic_data[12] = u8(m_machine.rand());
	m_pic_data[13] = u8(m_machine.rand());
	m_pic_data[14] = 0;
	m_pic_data[15] = 0;
	u32 temp = 0x174 * (year - 1980) + 0x1f * (month - 1) + day;
	m_pic_data[10] = (temp >> 8) & 0xff;
	m_pic_data[11] = temp & 0xff;
	temp = d[4] + d[7] * 10 + d[1] * 100;
	temp = (temp + 5 * m_pic_data[13]) * 0x1bcd + 0x1f3f0;
	m_pic_data[7] = temp & 0xff; m_pic_data[8] = (temp >> 8) & 0xff; m_pic_data[9] = (temp >> 16) & 0xff;
	temp = d[6] + d[8] * 10 + d[0] * 100 + d[2] * 10000;
	temp = (temp + 2 * m_pic_data[13] + m_pic_data[12]) * 0x107f + 0x71e259;
	m_pic_data[3] = temp & 0xff; m_pic_data[4] = (temp >> 8) & 0xff; m_pic_data[5] = (temp >> 16) & 0xff; m_pic_data[6] = (temp >> 24) & 0xff;
	temp = d[5] * 10 + d[3] * 100;
	temp = (temp + m_pic_data[12]) * 0x245 + 0x3d74;
	m_pic_data[0] = temp & 0xff; m_pic_data[1] = (temp >> 8) & 0xff; m_pic_data[2] = (temp >> 16) & 0xff;
}

void wunit_machine::pic_write(u8 data)
{
	m_pic_status = (data >> 4) & 1;
	if (!m_pic_status)
	{
		if (data & 0x0f)
			m_pic_buff = data & 0xf;
		else
			m_pic_buff = m_pic_data[m_pic_idx++ % sizeof(m_pic_data)];
	}
}

// WWF widescreen: the whole page is shown during the fight itself: GAMSTATE (WRESTLE.ASM BSSX,
// 0x010F27E0 in rev 1.30) == INGAME (4, "actual battle" - GAME.EQU). The get-ready states
// (INPREGAME 3, INPREGAME2 9) also run menus (title question, ladder screen): kept 4:3.
// INGAME is set while the "VS" doors are still closed; they take ~13 frames to open, so the
// view widens once INGAME has held for WIDE_DELAY frames (the doors open in the 4:3 view, as
// on the cabinet). Attract mode's demo match (ATTRACT.ASM: GAMSTATE stays INAMODE 1) runs
// the same fight code and draws the whole page too; it is the stretch where SHOW_CRD_FLAG
// (0x011172B0, set just before start_match, cleared after the fade) is on.
// Display only: the game never sees it. Called once per frame.
bool wunit_machine::wide_full_now()
{
	static constexpr int WIDE_DELAY = 24;   // doors fully out of the 512 wide page after ~16
	const u16 state = m_ram[(0x010F27E0 - 0x01000000) >> 4];
	const bool demo = state == 1 && m_ram[(0x011172B0 - 0x01000000) >> 4] != 0;
	if (state == 4 || demo)
	{
		if (m_ingame_frames < WIDE_DELAY) m_ingame_frames++;
	}
	else m_ingame_frames = 0;
	return m_ingame_frames >= WIDE_DELAY;
}

// WWF widescreen: the tile wipe between rounds (LIFEBAR.ASM: CLOSE_VERT_SCREEN_LINE, then
// OPEN_VERT_SCREEN_LINE) draws 8 strips of 50 x 256 over the original 400 x 254 screen only;
// the rest of the wide page is left stale or black. It runs while WHICH_SCREEN (SCREEN.ASM BSSX,
// 0x011640F0 in rev 1.30) points at LINES_VERT (0xFF9C64B0). The view keeps 4:3 for WIPE_HOLD
// frames after it, so the short gap between closing and opening does not zoom out and back.
// Display only. Called once per frame.
bool wunit_machine::round_wipe_now()
{
	static constexpr int WIPE_HOLD = 40;
	constexpr size_t i = (0x011640F0 - 0x01000000) >> 4;
	const u32 which = u32(m_ram[i]) | (u32(m_ram[i + 1]) << 16);
	if (which == 0xFF9C64B0u) m_wipe_hold = WIPE_HOLD;
	else if (m_wipe_hold > 0) m_wipe_hold--;
	return m_wipe_hold > 0;
}

// WWF WrestleMania: the board reorders its I/O words depending on the value written to the
// first one; only WWF's code uses it (MAME midwunit_m.cpp, wwfmania_io_0_w)
void wunit_machine::wwf_io_shuffle_w(u16 data)
{
	for (int i = 0; i < 16; i++) m_ioshuffle[i] = u8(i % 8);
	switch (data)
	{
		case 1: m_ioshuffle[4] = 0; m_ioshuffle[8] = 1; m_ioshuffle[1] = 2; m_ioshuffle[9] = 3; m_ioshuffle[2] = 4; break;
		case 2: m_ioshuffle[8] = 0; m_ioshuffle[2] = 1; m_ioshuffle[4] = 2; m_ioshuffle[6] = 3; m_ioshuffle[1] = 4; break;
		case 3: m_ioshuffle[1] = 0; m_ioshuffle[8] = 1; m_ioshuffle[2] = 2; m_ioshuffle[10] = 3; m_ioshuffle[5] = 4; break;
		case 4: m_ioshuffle[2] = 0; m_ioshuffle[4] = 1; m_ioshuffle[1] = 2; m_ioshuffle[7] = 3; m_ioshuffle[8] = 4; break;
		default: break;
	}
}

// ---------------------------------------------------------------------------
// memory map (bit addresses)
// ---------------------------------------------------------------------------
u64 wunit_machine::read(offs_t addr, u64 mem_mask) { return read16(addr, u16(mem_mask)); }
void wunit_machine::write(offs_t addr, u64 data, u64 mem_mask) { write16(addr, u16(data), u16(mem_mask)); }

#define IN_RANGE(a, s, e) ((a) >= (s) && (a) <= (e))
#define WOFF(a, s) (((a) - (s)) >> 4)

u16 wunit_machine::read16(offs_t a, u16 mask)
{
	if (a >= 0xff800000) { offs_t w = WOFF(a, 0xff800000); return u16(m_roms.program[w * 2] | (m_roms.program[w * 2 + 1] << 8)); }
	if (IN_RANGE(a, 0x01000000, 0x013fffff)) return m_ram[WOFF(a, 0x01000000)];
	if (a < 0x00400000) return m_video.midtunit_vram_r(WOFF(a, 0));
	if (IN_RANGE(a, 0x02000000, 0x06ffffff)) return m_video.midwunit_gfxrom_r(WOFF(a, 0x02000000));
	if (IN_RANGE(a, 0x01400000, 0x0145ffff)) return m_nvram[WOFF(a, 0x01400000)];
	if (IN_RANGE(a, 0x01600000, 0x0160001f)) return pic_read();
	if (IN_RANGE(a, 0x01680000, 0x0168001f)) return m_dcs.data_r() & 0xff;
	if (IN_RANGE(a, 0x01800000, 0x0187ffff))
	{
		offs_t o = m_ioshuffle[WOFF(a, 0x01800000) % 16];
		if (o < 4) return m_ports[o];
		if (o == 4) return u16((m_pic_status << 12) | m_dcs.control_r());
		return 0xffff;
	}
	if (IN_RANGE(a, 0x01880000, 0x018fffff)) return m_palram[WOFF(a, 0x01880000) & 0x7fff];
	if (IN_RANGE(a, 0x01a00000, 0x01a000ff) || IN_RANGE(a, 0x01a80000, 0x01a800ff)) return m_video.dma_r(WOFF(a & ~0x80000u, 0x01a00000));
	if (IN_RANGE(a, 0x01b00000, 0x01b0001f)) return m_video.midwunit_control_r();
	if (IN_RANGE(a, 0xc0000000, 0xc00001ff)) return m_maincpu.io_register_r(WOFF(a, 0xc0000000));
	return 0xffff;
}

void wunit_machine::write16(offs_t a, u16 data, u16 mask)
{
	if (IN_RANGE(a, 0x01000000, 0x013fffff)) { u16 &r = m_ram[WOFF(a, 0x01000000)]; r = u16((r & ~mask) | (data & mask)); return; }
	if (a < 0x00400000) { m_video.midtunit_vram_w(WOFF(a, 0), data, mask); return; }
	if (IN_RANGE(a, 0x01400000, 0x0145ffff))
	{
		if (m_cmos_write_enable)
		{
			u16 &r = m_nvram[WOFF(a, 0x01400000)];
			r = u16((r & ~mask) | (data & mask));
			m_cmos_write_enable = 0;
		}
		return;
	}
	if (IN_RANGE(a, 0x01480000, 0x014fffff)) { m_cmos_write_enable = 1; return; }
	if (IN_RANGE(a, 0x01600000, 0x0160001f)) { if (WOFF(a, 0x01600000) == 0 && (mask & 0xff)) pic_write(u8(data)); return; }
	if (IN_RANGE(a, 0x01680000, 0x0168001f)) { if (WOFF(a, 0x01680000) == 0 && (mask & 0xff)) m_dcs.data_w(data & 0xff); return; }
	// WWF: a write to the first I/O word selects the I/O address shuffle (MAME init_wwfmania)
	if (IN_RANGE(a, 0x01800000, 0x0180000f)) { wwf_io_shuffle_w(data); return; }
	if (IN_RANGE(a, 0x01800000, 0x0187ffff))
	{
		offs_t o = m_ioshuffle[WOFF(a, 0x01800000) % 16] % 8;
		u16 nw = u16((m_iodata[o] & ~mask) | (data & mask));
		if (o == 1)
		{
			m_dcs.reset_w(~nw & 0x10);
			pic_reset_w(nw & 0x20);
		}
		m_iodata[o] = nw;
		return;
	}
	if (IN_RANGE(a, 0x01880000, 0x018fffff))
	{
		offs_t o = WOFF(a, 0x01880000) & 0x7fff;
		u16 &r = m_palram[o];
		r = u16((r & ~mask) | (data & mask));
		u32 rr = (r >> 10) & 0x1f, gg = (r >> 5) & 0x1f, bb = r & 0x1f;
		rr = (rr << 3) | (rr >> 2); gg = (gg << 3) | (gg >> 2); bb = (bb << 3) | (bb >> 2);
		m_pens[o] = 0xff000000 | (rr << 16) | (gg << 8) | bb;
		return;
	}
	if (IN_RANGE(a, 0x01a00000, 0x01a000ff) || IN_RANGE(a, 0x01a80000, 0x01a800ff)) { m_video.dma_w(WOFF(a & ~0x80000u, 0x01a00000), data, mask); return; }
	if (IN_RANGE(a, 0x01b00000, 0x01b0001f)) { m_video.midwunit_control_w(0, data, mask); return; }
	if (IN_RANGE(a, 0xc0000000, 0xc00001ff)) { m_maincpu.io_register_w(WOFF(a, 0xc0000000), data, mask); return; }
}

std::string wunit_machine::attach_recomp(const rc_module *m)
{
	if (!m) { m_maincpu.set_recompiled(nullptr); return {}; }
	if (m->abi != RC_ABI_VERSION) return "ABI";
	if (m->rom_hash != rc_fnv64(m_roms.program.data(), m_roms.program.size())) return "ROM";
	m_maincpu.set_recompiled(m);
	return {};
}

bool wunit_machine::ram_read(u32 a, u16 &v)
{
	if (IN_RANGE(a, 0x01000000, 0x013fffff)) { v = m_ram[WOFF(a, 0x01000000)]; return true; }
	if (IN_RANGE(a, 0x01400000, 0x0145ffff)) { v = m_nvram[WOFF(a, 0x01400000)]; return true; }
	return false;
}

bool wunit_machine::ram_write(u32 a, u16 data, u16 mask)
{
	u16 *r = nullptr;
	if (IN_RANGE(a, 0x01000000, 0x013fffff)) r = &m_ram[WOFF(a, 0x01000000)];
	else if (IN_RANGE(a, 0x01400000, 0x0145ffff)) r = &m_nvram[WOFF(a, 0x01400000)];
	if (!r) return false;
	*r = u16((*r & ~mask) | (data & mask));
	return true;
}
