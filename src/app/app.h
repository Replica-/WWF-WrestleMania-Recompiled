// app.h - WWF WrestleMania Recompiled application: configuration, input mapping, the game loop
// (main.cpp) and the menus (menu.cpp).
#pragma once
#include "games.h"
#include "gl_present.h"
#include "netplay.h"
#include "ui_draw.h"

#include <SDL.h>
#include <algorithm>
#include <map>
#include <memory>
#include <string>
#include <vector>

// arcade panel actions (the WWF WrestleMania panel)
// ACT_RUN: not a cabinet button; it presses punch and kick together, the game's run
enum { ACT_UP, ACT_DOWN, ACT_LEFT, ACT_RIGHT, ACT_PUNCH, ACT_BLOCK, ACT_POWER_PUNCH, ACT_KICK, ACT_POWER_KICK, ACT_RUN, ACT_START, ACT_COIN, ACT_COUNT };
// players with keys (the game is for two)
constexpr int PLAYERS = 2;
// pad inputs: SDL_GameControllerButton values, plus the triggers
enum { PAD_NONE = -1, PAD_LT = 100, PAD_RT = 101 };
// pad shortcuts
// HKM_START: Start alone (the Steam Deck's Menu button); the game's coin + start move to Back (View)
enum { HKM_BACK_START, HKM_GUIDE, HKM_L3_R3, HKM_START, HKM_COUNT };
enum { HKS_NONE, HKS_R3, HKS_L3, HKS_BACK_RB, HKS_BACK_LB, HKS_COUNT };
// picture shapes (config::aspect)
constexpr int ASPECT_COUNT = 5;
// running on a Steam Deck (Steam sets SteamDeck=1, also for Proton games), or --deck:
// first-run defaults for its 1280x800 screen and its controls, and its button names
extern bool g_steam_deck;

struct config
{
	int scale = 3;
	bool fullscreen = false;
	int shader = 3;               // 0 sharp, 1 smooth, 2 scanlines, 3 CRT, 4 CRT curved
	bool integer_scale = true;
	float scan_strength = 0.6f;
	// present every display refresh (vsync) and move the picture with the game's camera in
	// between game frames; off = one present per game frame (best with G-Sync / FreeSync)
	bool smooth = true;
	// shadows as real half-transparent patches instead of the arcade's flickering checkerboard
	bool soft_shadows = true;
	// widescreen: fill around the 4:3 screens (menus, records, logos) with their own edges
	bool side_fill = true;
	// WWF: the game's full-screen white / red flashes (off: photosensitivity)
	bool screen_flashes = true;
	int aspect = 0;               // 0 = 4:3, 1 = 16:9, 2 = 16:10, 3 = fill window (stretch), 4 = fill, crop the sides
	bool use_opengl = true;
	float volume = 0.8f;
	int net_port = 7845;
	int net_delay = 4;
	int lang = -1;                // -1 = system language, 0 = Spanish, 1 = English
	std::string net_host;
	std::string rom_dir;          // extra ROM folder (besides roms/ next to the program)
	dip_settings dips;
	SDL_Scancode keys[4][ACT_COUNT];
	int pad[ACT_COUNT][2];        // two pad inputs per action, shared by every pad
	int hk_menu = HKM_BACK_START;
	int hk_shader = HKS_R3;
	int deck_profile = 0;         // Steam Deck defaults applied (revision; deck_defaults() when older)
	config() { reset_keys(); reset_pad(); }
	void reset_keys();
	void reset_pad();
	void deck_defaults();         // Steam Deck: fullscreen, fill the 16:10 screen, triggers bound
};

const char *action_name(int a);          // localised
const char *pad_input_name(int p);       // "A", "RB", "LT"...
const char *shader_name(int i);
const char *hk_menu_name(int v);         // the pad's menu shortcut, as shown
std::string app_version();

class app
{
public:
	int run();
	std::string m_start_game;            // --game <id>

	// ---- menu.cpp
	enum class screen { setup, launcher, settings, net, about, game };
	enum { UK_UP, UK_DOWN, UK_LEFT, UK_RIGHT, UK_OK, UK_BACK, UK_PREV, UK_NEXT, UK_NET };
	void ui_key(int k);
	void ui_draw(ui_canvas &c);
	bool ui_capturing() const { return m_capture_act >= 0; }
	void ui_capture_key(SDL_Scancode sc);
	void ui_capture_pad(int p);
	bool ui_editing() const { return m_edit_field != 0; }
	void open_pause_menu();
	void close_menu();

private:
	// ---- main.cpp
	void open_window();
	void present(const u32 *game_px, int w, int h, const ui_canvas *ui, const picture_shift *shift = nullptr,
	             bool upload_px = true, bool upload_ui = true);
	void frame();                         // one pass of the main loop
	void smooth_frame(double now, bool show_ui);   // the game loop with m_cfg.smooth
	bool game_step();                     // runs one emulated frame if due; true when it ran
	bool start_game(int index, bool net_client = false);
	void stop_game();
	void poll_events();
	cabinet_inputs gather_inputs();
	void fit_params(int ww, int wh, bool &integer, float &aspect) const;
	void frame_stats(double t_start, double t_emu);
	// "4:3 original" follows the machine (WWF widescreen is wider than 4:3)
	// "fill, crop" (4): negative = the game's own shape, covering the window (output_rect)
	float aspect_value() const
	{
		static const float a[ASPECT_COUNT] = { 4.0f / 3.0f, 16.0f / 9.0f, 16.0f / 10.0f, 0.0f, -4.0f / 3.0f };
		int i = std::clamp(m_cfg.aspect, 0, ASPECT_COUNT - 1);
		if (i == 0 && m_mach) return m_mach->display_aspect();
		if (i == 4 && m_mach) return -m_mach->display_aspect();
		return a[i];
	}
	void save_screenshot(const u32 *px, int w, int h);
	void refresh_availability();
	void message(const std::string &m, u32 ms = 2500) { m_message = m; m_message_until = SDL_GetTicks() + ms; }
	std::string nv_path(const game_info &g) const { return path_join(path_join(m_base, "saves"), std::string(g.id) + ".nv"); }
	std::string rc_path(const game_info &g, const char *ext) const;
	void attach_recomp(const game_info &g);
	void save_recomp_misses(const game_info &g);
	void next_shader(int d);
	void apply_fullscreen();
	void set_language(int lang);
	bool pad_input_down(SDL_GameController *c, int p) const;
	void net_lobby_step();               // netplay lobby (host / client waiting)

	// ---- menu.cpp
	void draw_backdrop(ui_canvas &c, bool over_game);
	void draw_launcher(ui_canvas &c);
	void draw_title(ui_canvas &c, float x);
	void draw_pages(ui_canvas &c);
	void draw_net(ui_canvas &c);
	void draw_about(ui_canvas &c);
	void draw_toast(ui_canvas &c);
	void draw_footer(ui_canvas &c, bool tabs);
	void launcher_key(int k);
	void setup_key(int k);
	void draw_setup(ui_canvas &c);
	std::vector<int> setup_items() const;
	void run_recompile();                // starts the release's recompile script in a console
	void open_rom_folder();
	void pages_key(int k);
	void net_key(int k);
	struct row;
	std::vector<row> page_rows(int page);
	std::vector<int> page_list() const;
	void row_change(const row &r, int dir);
	void row_activate(const row &r);

	std::string m_base, m_cfgpath;
	config m_cfg;
	SDL_Window *m_win = nullptr;
	SDL_Renderer *m_ren = nullptr;
	SDL_Texture *m_tex = nullptr, *m_uitex = nullptr;
	gl_presenter m_gl;
	int m_texw = 0, m_texh = 0, m_uiw = 0, m_uih = 0;
	SDL_AudioDeviceID m_audio = 0;
	std::vector<SDL_GameController *> m_pads;
	std::unique_ptr<game_catalog> m_cat;
	std::unique_ptr<arcade_machine> m_mach;
	std::string m_version;                // program revision of the running game
	screen m_screen = screen::launcher;
	bool m_menu_open = false;             // pause menu over the running game
	int m_cur_game = -1;
	int m_sel = 0;                        // launcher: selected entry (games, then the other items)
	int m_setup_row = 0;                  // setup screen: selected item
	bool m_quit = false, m_test = false, m_shot = false;
	std::string m_message;
	u32 m_message_until = 0;
	std::vector<bool> m_avail, m_has_rc;
	std::vector<std::string> m_why;
	std::map<std::string, void *> m_rc_libs;
	std::vector<float> m_abuf;
	ui_canvas m_ui;
	double m_next_frame = 0;              // seconds (SDL performance counter)

	// smooth camera (m_cfg.smooth, smooth_cam.h)
	smooth_camera m_scam;
	bool m_pic_new = true;                // upload the picture again
	double m_frame_time = 0;              // when the newest game frame was due
	double m_last_present = 0;
	int m_start_hold[4] = {};             // frames the start key is held (start = coin key: coin, then start)
	int m_pad_hold[4] = {};               // the same for a pad button bound to both

	// menu state
	int m_page = 0, m_row = 0, m_scroll = 0;
	// settings: false = the category tabs have the focus (left / right change the category),
	// true = the rows of the category (down or Enter from the tabs; up from the top row returns)
	bool m_in_rows = false;
	int m_capture_act = -1, m_capture_player = 0;   // rebinding
	u32 m_capture_until = 0;
	int m_ctrl_player = 0;                // controls page: player shown
	int m_edit_field = 0;                 // 0 none, 1 IP, 2 ROM folder
	std::string m_edit;
	int m_stick_dir = -1;                 // menu navigation with the stick
	u32 m_stick_next = 0;

	// netplay
	netplay m_net;
	int m_net_row = 0;
	bool m_net_game = false;
	std::vector<std::string> m_local_ips;
};
