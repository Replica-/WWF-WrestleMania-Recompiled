// wunit.h - Midway Wolf-unit board as WWF WrestleMania uses it.
// Memory map, I/O and serial PIC follow MAME midwunit.cpp / midwunit_m.cpp /
// midwayic.cpp (BSD-3-Clause).
#pragma once
#include "machine.h"
#include "midway_video.h"
#include "dcs.h"
#include "tms34010_cpu.h"

struct wunit_roms
{
	std::vector<u8> program;  // 0x100000 bytes, interleaved little-endian words
	std::vector<u8> gfx;      // up to 0x2000000 bytes (3 banks of 8MB)
	std::vector<u16> dcs;     // DCS data ROM, one ROM byte per word
};

class wunit_machine : public arcade_machine, private mem_bus
{
public:
	// WWF WrestleMania: I/O address shuffling, 5-button panel, its own DIP defaults.
	// wide: widescreen (program patched to draw a 640 x 302 screen into a bigger video
	// RAM than the board's): all of it is shown during a fight, the original 400 x 254 otherwise
	explicit wunit_machine(wunit_roms roms, bool wide = false);
	~wunit_machine() override;

	void reset() override;
	void run_frame() override;
	int width() const override { return m_vis_w; }
	int height() const override { return m_vis_h; }
	const u32 *frame() const override { return m_frame.data(); }
	double refresh_hz() const override;
	// the board's pixels are (4/3) * 254 / 400 wide (400 x 254 fills a 4:3 monitor)
	float display_aspect() const override { return m_wide ? (4.0f / 3.0f) * (254.0f / 400.0f) * float(WIDE_W) / float(WIDE_H) : 4.0f / 3.0f; }
	// WWF widescreen screen (tools/wwf/widescreen.py): 120 more pixels each side, 48 more
	// lines at the top; page 1 starts at video RAM row 512 (row 510 must stay blank: the
	// game's page erase copies it)
	static constexpr int WIDE_W = 640, WIDE_H = 302, WIDE_PAD = 120, WIDE_PAGE1 = 512;
	void set_inputs(const cabinet_inputs &in) override;
	void set_dips(const dip_settings &d) override;
	void take_audio(std::vector<float> &out) override;
	std::vector<u8> nvram() const override;
	void set_nvram(const std::vector<u8> &d) override;
	std::string status() const override;
	u32 pc() const override { return m_maincpu.state_pc(); }
	u32 state_hash() const override { return fnv1a(m_ram.data(), m_ram.size() * 2); }
	u32 fingerprint() const override
	{
		u32 h = fnv1a(m_roms.program.data(), m_roms.program.size());
		return fnv1a(m_roms.dcs.data(), m_roms.dcs.size() * 2, h);
	}
	cpu_device *maincpu() override { return &m_maincpu; }
	std::string attach_recomp(const rc_module *m) override;
	bool recompiled() const override { return m_maincpu.recompiled() != nullptr; }
	u64 interpreted_instructions() const override { return m_maincpu.rc_interpreted; }
	bool ram_read(u32 a, u16 &v) override;
	bool ram_write(u32 a, u16 data, u16 mask) override;
	bool camera(double &x, double &y) const override;
	void set_translucent_shadows(bool on) override;
	void set_side_fill(bool on) override { m_side_fill = on; }
	// widescreen: the flashes cover the whole 640 x 302 screen, not the original 400 x 256
	void set_screen_flashes(bool on) override
	{
		if (m_wide) m_video.set_screen_flash(true, on, WIDE_PAD, WIDE_W, WIDE_H);
		else m_video.set_screen_flash(true, on);
	}
	u32 screen_flash_count() const override { return m_video.m_flash_count; }
	// measured with cattest CAMLOG: a picture shows the camera of two frames before
	int camera_lag() const override { return 2; }
	// the status bar (names, energy bars, clock): the top 46 lines of the original 400 pixel
	// wide screen, which is centred in the widescreen picture
	bool hud_rect(int &x0, int &y0, int &x1, int &y1) const override
	{
		x0 = (m_vis_w - 400) / 2; x1 = x0 + 400; y0 = 0; y1 = 46;
		return true;
	}
	cpu_device *soundcpu() override { return &m_dcs.cpu(); }

private:
	u64 read(offs_t addr, u64 mem_mask) override;
	void write(offs_t addr, u64 data, u64 mem_mask) override;
	u16 read16(offs_t a, u16 mask);
	void write16(offs_t a, u16 data, u16 mask);
	void capture_frame();

	// serial PIC simulation (MAME midway_serial_pic_device)
	void pic_generate(int upper);
	u8 pic_read() { m_pic_status = 1; return m_pic_buff; }
	void pic_write(u8 data);
	void pic_reset_w(int state) { if (state) { m_pic_idx = 0; m_pic_status = 0; m_pic_buff = 0; } }
	// WWF WrestleMania I/O shuffling (MAME midwunit_state::wwfmania_io_0_w)
	void wwf_io_shuffle_w(u16 data);

	running_machine m_machine;
	tms34010_cpu m_maincpu;
	midtunit_video_device m_video;
	dcs_audio m_dcs;
	audio_mixer m_mixer;
	wunit_roms m_roms;

	std::vector<u16> m_ram;      // 0x40000 words
	std::vector<u16> m_nvram;    // 0x6000 words
	std::vector<u16> m_palram;   // 0x8000 words
	u32 m_pens[0x8000];
	u16 m_iodata[8] = {};
	u16 m_ports[4] = { 0xffff, 0xffff, 0x7ffd, 0xffff };  // IN0, IN1, DSW, IN2
	int m_cmos_write_enable = 0;

	u8 m_pic_data[16] = {};
	u8 m_pic_buff = 0, m_pic_idx = 0, m_pic_status = 0;
	static constexpr int PIC_UPPER = 528;   // serial PIC game number

	bool m_wide = false;
	bool wide_full_now();         // WWF widescreen: is a match on (show the whole page)?
	int m_ingame_frames = 0;
	bool round_wipe_now();        // WWF widescreen: the tile wipe between rounds (4:3 only)
	int m_wipe_hold = 0;
	// 0 = the 4:3 view, 1 = the whole page; moves a step a frame, so the view zooms between
	// them instead of jumping (display only)
	float m_zoom = 0.0f;
	std::vector<u32> m_zoom_a, m_zoom_b;   // the 4:3 frame and the whole page while zooming
	// widescreen 4:3 screens: fill around the picture with its mirrored, blurred edges
	bool m_side_fill = true;
	std::vector<float> m_fill_lv[5];   // blur pyramid of the 4:3 picture (RGB floats)
	std::vector<u32> m_pic43;          // the 4:3 picture, 400 x 254, before it is scaled up
	void fill_sides(int ox, int pw);
	// tests (WWF_HOLE_CHECK): fight frames with undrawn pixels (holes) / not redrawn at all
	bool m_hole_check = false;
	u32 m_hole_frames = 0, m_skip_frames = 0, m_mark_offscreen = 0;
	u8 m_ioshuffle[16] = { 0, 1, 2, 3, 4, 5, 6, 7, 0, 1, 2, 3, 4, 5, 6, 7 };

	// the camera (WORLDTLX then WORLDTLY, 16.16 each) when the last frame was captured; the
	// address comes from the program's display code (find_camera), 0 when it is not there
	u32 m_cam_addr = 0;
	s32 m_cam_x = 0, m_cam_y = 0;
	bool m_cam_view = true;       // the picture is the camera's view (widescreen: a match)
	void find_camera();
	u32 mix(u16 bg, u16 col) const;

	std::vector<u32> m_frame;
	int m_vis_w = 400, m_vis_h = 254;
	u64 m_frames = 0;
};
