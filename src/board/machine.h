// machine.h - interface between the emulated board (Wolf-unit) and the application
#pragma once
#include "emu.h"
#include <string>
#include <vector>

// Player/cabinet inputs, active-high booleans from the frontend
struct cabinet_inputs
{
	// the WWF WrestleMania panel: punch, block, power punch, kick, power kick
	struct player { bool up, down, left, right, punch, block, power_punch, kick, power_kick, start, coin; } p[4] = {};
	bool service = false;     // service credit
	bool test = false;        // test switch (dip)
	bool volume_up = false, volume_down = false;
};

struct dip_settings
{
	bool free_play = true;
	int country = 0;          // 0=USA 1=French 2=German
	bool powerup_test = false;
	bool test_switch = false;
};

inline u32 fnv1a(const void *d, size_t n, u32 h = 2166136261u)
{
	const u8 *p = static_cast<const u8 *>(d);
	for (size_t i = 0; i < n; i++) { h ^= p[i]; h *= 16777619u; }
	return h;
}

class arcade_machine
{
public:
	virtual ~arcade_machine() = default;
	virtual void reset() = 0;
	virtual void run_frame() = 0;                       // run one video frame
	virtual int width() const = 0;
	virtual int height() const = 0;
	virtual const u32 *frame() const = 0;               // XRGB8888, width*height
	virtual double refresh_hz() const = 0;
	// shape of the picture on the original monitor ("4:3 original" aspect setting);
	// wider for widescreen modes that show more of the game's video RAM
	virtual float display_aspect() const { return 4.0f / 3.0f; }
	virtual void set_inputs(const cabinet_inputs &in) = 0;
	virtual void set_dips(const dip_settings &d) = 0;
	virtual int audio_rate() const { return 48000; }
	virtual void take_audio(std::vector<float> &out) = 0;  // mono samples since last call
	virtual std::vector<u8> nvram() const = 0;
	virtual void set_nvram(const std::vector<u8> &d) = 0;
	virtual std::string status() const { return {}; }
	virtual u32 pc() const { return 0; }
	virtual cpu_device *maincpu() { return nullptr; }
	virtual cpu_device *soundcpu() { return nullptr; }
	virtual u32 state_hash() const { return 0; }        // main RAM hash (netplay desync check)
	virtual u32 fingerprint() const { return 0; }       // ROM identity (netplay)
	// statically recompiled main CPU program (tools/recomp); "" on success, else the reason
	virtual std::string attach_recomp(const struct rc_module *) { return "not supported"; }
	virtual bool recompiled() const { return false; }
	virtual u64 interpreted_instructions() const { return 0; }
	// debugging / tests: 16-bit access to work RAM and CMOS only (bit addresses); false outside them
	virtual bool ram_read(u32 bitaddr, u16 &v) { (void)bitaddr; (void)v; return false; }
	virtual bool ram_write(u32 bitaddr, u16 data, u16 mask) { (void)bitaddr; (void)data; (void)mask; return false; }
	// the game's camera when frame() was taken: the world position of the screen's top left
	// corner in pixels, with the fraction the game keeps (the picture is drawn at the whole
	// pixels, rounded down). false when the program's camera variable is not known.
	virtual bool camera(double &x, double &y) const { (void)x; (void)y; return false; }
	// frames between a camera() value and the picture drawn with it (the game draws into one
	// page while it shows the other)
	virtual int camera_lag() const { return 0; }
	// the part of the picture drawn at a fixed place on the screen (the status bar), which does
	// not move with the camera; false if none
	virtual bool hud_rect(int &x0, int &y0, int &x1, int &y1) const { (void)x0; (void)y0; (void)x1; (void)y1; return false; }
	// show the game's dithered see-through effects (shadows) as real half-transparent ones;
	// picture only, the game runs the same
	virtual void set_translucent_shadows(bool on) { (void)on; }
	// widescreen: fill the black around screens the game draws 4:3 (menus, records, logos)
	// with their own edges, mirrored, blurred and darkened; picture only
	virtual void set_side_fill(bool on) { (void)on; }
	// the game's full-screen white / red flashes; false: not shown (photosensitivity).
	// Picture only, the game runs the same
	virtual void set_screen_flashes(bool on) { (void)on; }
	virtual u32 screen_flash_count() const { return 0; }   // tests
};
