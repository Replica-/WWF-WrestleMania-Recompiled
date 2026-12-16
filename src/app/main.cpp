// main.cpp - WWF WrestleMania Recompiled: Midway's WWF WrestleMania (1995) arcade game, in
// its original form and in widescreen. SDL2 video / audio / input, the game loop,
// configuration, NVRAM and the statically recompiled program modules. The menus are in
// menu.cpp.
#include "app.h"
#include "recomp/rc_abi.h"
#include "cpu/tms34010/tms34010.h"
#include "lang.h"
#include "miniz.h"
#include "shaders.h"

#ifdef _WIN32
#define RC_EXT ".dll"
#else
#define RC_EXT ".so"
#endif

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fstream>
#include <set>
#include <sstream>
#include <filesystem>
#include <thread>
#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#else
#include <unistd.h>
#endif

// ---------------------------------------------------------------------------
// configuration (wwf_recomp.ini next to the executable)
// ---------------------------------------------------------------------------
static const char *kActKeys[ACT_COUNT] = { "up", "down", "left", "right", "punch", "block", "power_punch", "kick", "power_kick", "run", "start", "coin" };

void config::reset_keys()
{
	static const SDL_Scancode def[4][ACT_COUNT] = {
		// up down left right / punch block power punch / kick power kick / run / start coin
		// P1: WASD + the Ins/Home/PgUp, Del/End/PgDn block laid out like the WWF panel:
		//     Ins punch, Home block, PgUp power punch; Del kick, PgDn power kick; End run.
		// P1: Enter is start and 1 is coin. P2: start and coin on one key (2): it drops a coin,
		//     then presses start (gather_inputs). Run is punch + kick in one key (V between C and B).
		{ SDL_SCANCODE_W, SDL_SCANCODE_S, SDL_SCANCODE_A, SDL_SCANCODE_D, SDL_SCANCODE_INSERT, SDL_SCANCODE_HOME, SDL_SCANCODE_PAGEUP, SDL_SCANCODE_DELETE, SDL_SCANCODE_PAGEDOWN, SDL_SCANCODE_END, SDL_SCANCODE_RETURN, SDL_SCANCODE_1 },
		{ SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT, SDL_SCANCODE_Z, SDL_SCANCODE_X, SDL_SCANCODE_C, SDL_SCANCODE_B, SDL_SCANCODE_N, SDL_SCANCODE_V, SDL_SCANCODE_2, SDL_SCANCODE_2 },
		{ SDL_SCANCODE_KP_8, SDL_SCANCODE_KP_2, SDL_SCANCODE_KP_4, SDL_SCANCODE_KP_6, SDL_SCANCODE_KP_0, SDL_SCANCODE_KP_PERIOD, SDL_SCANCODE_KP_ENTER, SDL_SCANCODE_KP_PLUS, SDL_SCANCODE_KP_MINUS, SDL_SCANCODE_KP_5, SDL_SCANCODE_3, SDL_SCANCODE_7 },
		// (not P: it opens the pause menu)
		{ SDL_SCANCODE_I, SDL_SCANCODE_K, SDL_SCANCODE_J, SDL_SCANCODE_L, SDL_SCANCODE_H, SDL_SCANCODE_SEMICOLON, SDL_SCANCODE_U, SDL_SCANCODE_O, SDL_SCANCODE_Y, SDL_SCANCODE_M, SDL_SCANCODE_4, SDL_SCANCODE_8 },
	};
	std::memcpy(keys, def, sizeof(keys));
}

void config::reset_pad()
{
	// X punch, Y power punch (the top row); A kick, B power kick (the bottom row);
	// LB block, RB run
	static const int def[ACT_COUNT][2] = {
		{ SDL_CONTROLLER_BUTTON_DPAD_UP, PAD_NONE }, { SDL_CONTROLLER_BUTTON_DPAD_DOWN, PAD_NONE },
		{ SDL_CONTROLLER_BUTTON_DPAD_LEFT, PAD_NONE }, { SDL_CONTROLLER_BUTTON_DPAD_RIGHT, PAD_NONE },
		{ SDL_CONTROLLER_BUTTON_X, PAD_NONE }, { SDL_CONTROLLER_BUTTON_LEFTSHOULDER, PAD_NONE }, { SDL_CONTROLLER_BUTTON_Y, PAD_NONE },
		{ SDL_CONTROLLER_BUTTON_A, PAD_NONE }, { SDL_CONTROLLER_BUTTON_B, PAD_NONE },
		{ SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, PAD_NONE },
		{ SDL_CONTROLLER_BUTTON_START, PAD_NONE }, { SDL_CONTROLLER_BUTTON_BACK, PAD_NONE },
	};
	std::memcpy(pad, def, sizeof(pad));
}

bool g_steam_deck = false;

// Steam Deck, first run: fullscreen on its 1280x800 (16:10) screen, the wide picture filling it
// without stretching (a few columns cropped at each side; the status bar stays whole), the
// triggers bound too (L2 block, R2 run: comfortable on the Deck's grips). The face buttons and
// bumpers keep the pad layout (Steam Input presents the Deck as an Xbox-style pad). The Deck has
// no Esc key: its Menu button (Start) opens the pause menu, and View drops a coin and presses
// start (held: coin, then start).
constexpr int DECK_PROFILE = 1;          // raise when the Deck defaults change: applied once more
void config::deck_defaults()
{
	fullscreen = true;
	aspect = 4;
	pad[ACT_BLOCK][1] = PAD_LT;
	pad[ACT_RUN][1] = PAD_RT;
	hk_menu = HKM_START;
	pad[ACT_START][0] = pad[ACT_COIN][0] = SDL_CONTROLLER_BUTTON_BACK;
	pad[ACT_START][1] = pad[ACT_COIN][1] = PAD_NONE;
	deck_profile = DECK_PROFILE;
}

// Steam Deck: Steam's own variables (not always passed on, e.g. a game started from the
// desktop or through some launchers), the hardware (Valve's board in the firmware tables;
// under Proton through Wine's Z: drive), or a gamescope session (SteamOS Game Mode). Returns
// why, or nullptr.
static std::string trim(std::string s);
static std::string first_line(const char *path)
{
	std::ifstream f(path);
	std::string s;
	if (f) std::getline(f, s);
	return trim(s);
}

static const char *detect_steam_deck()
{
	auto env_is = [](const char *n, const char *v) { const char *e = getenv(n); return e && std::strcmp(e, v) == 0; };
	if (env_is("SteamDeck", "1")) return "SteamDeck=1";
	if (env_is("SteamOS", "1")) return "SteamOS=1";
	for (const char *p : { "/sys/devices/virtual/dmi/id/board_vendor", "Z:\\sys\\devices\\virtual\\dmi\\id\\board_vendor" })
		if (first_line(p) == "Valve") return "Valve hardware";
	const char *desk = getenv("XDG_CURRENT_DESKTOP");
	if (getenv("GAMESCOPE_WAYLAND_DISPLAY") || (desk && std::strstr(desk, "gamescope"))) return "gamescope session";
	return nullptr;
}

const char *action_name(int a)
{
	static const char *es[ACT_COUNT] = { "Arriba", "Abajo", "Izquierda", "Derecha", "Punetazo", "Bloqueo", "Punetazo fuerte", "Patada", "Patada fuerte", "Correr", "Start", "Moneda" };
	static const char *en[ACT_COUNT] = { "Up", "Down", "Left", "Right", "Punch", "Block", "Power punch", "Kick", "Power kick", "Run", "Start", "Coin" };
	a = std::clamp(a, 0, ACT_COUNT - 1);
	return g_lang_en ? en[a] : es[a];
}

const char *pad_input_name(int p)
{
	if (g_steam_deck)
		switch (p)
		{
			// the Deck's own labels
			case PAD_LT: return "L2";
			case PAD_RT: return "R2";
			case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: return "L1";
			case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return "R1";
			case SDL_CONTROLLER_BUTTON_BACK: return "View";
			case SDL_CONTROLLER_BUTTON_START: return "Menu";
			case SDL_CONTROLLER_BUTTON_GUIDE: return "Steam";
		}
	switch (p)
	{
		case PAD_NONE: return "-";
		case PAD_LT: return "LT";
		case PAD_RT: return "RT";
		case SDL_CONTROLLER_BUTTON_A: return "A";
		case SDL_CONTROLLER_BUTTON_B: return "B";
		case SDL_CONTROLLER_BUTTON_X: return "X";
		case SDL_CONTROLLER_BUTTON_Y: return "Y";
		case SDL_CONTROLLER_BUTTON_BACK: return "Back";
		case SDL_CONTROLLER_BUTTON_GUIDE: return "Guide";
		case SDL_CONTROLLER_BUTTON_START: return "Start";
		case SDL_CONTROLLER_BUTTON_LEFTSTICK: return "L3";
		case SDL_CONTROLLER_BUTTON_RIGHTSTICK: return "R3";
		case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: return "LB";
		case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return "RB";
		case SDL_CONTROLLER_BUTTON_DPAD_UP: return g_lang_en ? "D-pad up" : "Cruceta arriba";
		case SDL_CONTROLLER_BUTTON_DPAD_DOWN: return g_lang_en ? "D-pad down" : "Cruceta abajo";
		case SDL_CONTROLLER_BUTTON_DPAD_LEFT: return g_lang_en ? "D-pad left" : "Cruceta izq.";
		case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return g_lang_en ? "D-pad right" : "Cruceta der.";
		case SDL_CONTROLLER_BUTTON_MISC1: return "Share";
		case SDL_CONTROLLER_BUTTON_PADDLE1: return "P1";
		case SDL_CONTROLLER_BUTTON_PADDLE2: return "P2";
		case SDL_CONTROLLER_BUTTON_PADDLE3: return "P3";
		case SDL_CONTROLLER_BUTTON_PADDLE4: return "P4";
		case SDL_CONTROLLER_BUTTON_TOUCHPAD: return "Touchpad";
	}
	return "?";
}

static int pad_input_from_name(const std::string &n)
{
	for (int p = -1; p < SDL_CONTROLLER_BUTTON_MAX; p++)
		if (n == pad_input_name(p)) return p;
	if (n == "LT") return PAD_LT;
	if (n == "RT") return PAD_RT;
	int v = atoi(n.c_str());     // numeric form, language independent
	return (v >= 0 && v < SDL_CONTROLLER_BUTTON_MAX) || v == PAD_LT || v == PAD_RT ? v : PAD_NONE;
}

const char *shader_name(int i)
{
	static const char *es[] = { "Nitido (pixel perfect)", "Suavizado", "Scanlines", "CRT", "CRT curvo" };
	static const char *en[] = { "Sharp (pixel perfect)", "Smooth", "Scanlines", "CRT", "Curved CRT" };
	i = std::clamp(i, 0, kNumShaders - 1);
	return g_lang_en ? en[i] : es[i];
}

// version = build date (YYYY.MM.DD), taken from the compiler
std::string app_version()
{
	static const char *months = "JanFebMarAprMayJunJulAugSepOctNovDec";
	const char *d = __DATE__;            // "Mmm dd yyyy"
	int mon = int((strstr(months, std::string(d, 3).c_str()) - months) / 3) + 1;
	int day = atoi(d + 4), year = atoi(d + 7);
	char b[32];
	snprintf(b, sizeof(b), "%04d.%02d.%02d", year, mon, day);
	return b;
}

static std::string trim(std::string s)
{
	size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
	return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}

static void save_config(const std::string &path, config &c)
{
	std::ofstream f(path);
	f << "# WWF WrestleMania Recompiled - configuration / configuracion (also from the menu: Esc / Back+Start)\n[general]\n"
	     "# language: es = castellano, en = English, auto\nlanguage="
	  << (c.lang == 1 ? "en" : c.lang == 0 ? "es" : "auto")
	  << "\n# extra folder with ROMs (roms/ next to the program is always searched)\nrom_dir=" << c.rom_dir
	  << "\n\n[video]\nscale=" << c.scale << "\nfullscreen=" << c.fullscreen
	  << "\n# shader: 0 nitido, 1 suavizado, 2 scanlines, 3 CRT, 4 CRT curvo\nshader=" << c.shader
	  << "\n# aspect: 0 = 4:3 original, 1 = 16:9, 2 = 16:10, 3 = llenar ventana (estirar), 4 = llenar, recortar lados (Steam Deck)\naspect=" << c.aspect << "\ninteger_scale=" << c.integer_scale
	  << "\nscanline_strength=" << c.scan_strength
	  << "\n# smooth_camera=1: present every display refresh (vsync) and move the picture with the camera between game frames;"
	     "\n# 0: one present per game frame (~54.7 Hz, best with G-Sync / FreeSync)\nsmooth_camera=" << c.smooth
	  << "\n# soft_shadows=1: half-transparent shadows; 0: the arcade's checkerboard\nsoft_shadows=" << c.soft_shadows
	  << "\n# side_fill=1: widescreen, fill around the 4:3 screens with their own edges (mirrored, blurred); 0: black\nside_fill=" << c.side_fill
	  << "\n# screen_flashes=0: no full-screen white / red flashes (big hits, knockouts), for photosensitivity\nscreen_flashes=" << c.screen_flashes
	  << "\n# opengl=0 usa el renderizador SDL basico (sin shaders)\nopengl=" << c.use_opengl
	  << "\n\n[audio]\nvolume=" << c.volume
	  << "\n\n[red]\nport=" << c.net_port << "\ninput_delay=" << c.net_delay << "\nlast_host=" << c.net_host
	  << "\n\n[dips]\nfree_play=" << c.dips.free_play
	  << "\n# country: 0 USA, 1 French, 2 German\ncountry=" << c.dips.country << "\n";
	f << "\n[pad]\n# shared by every pad: SDL button names (A B X Y LB RB LT RT Back Start L3 R3 Guide...) or numbers\n";
	for (int i = 0; i < ACT_COUNT; i++)
		f << "pad_" << kActKeys[i] << "=" << c.pad[i][0] << "," << c.pad[i][1] << "\n";
	f << "# menu: 0 Back+Start, 1 Guide, 2 L3+R3   shader: 0 none, 1 R3, 2 L3, 3 Back+RB, 4 Back+LB\nhotkey_menu=" << c.hk_menu
	  << "\nhotkey_shader=" << c.hk_shader
	  << "\n# Steam Deck defaults applied (revision); 0 applies them again on the Deck\ndeck_profile=" << c.deck_profile << "\n\n[keys]\n# nombres de tecla SDL (https://wiki.libsdl.org/SDL2/SDL_Scancode)\n";
	for (int p = 0; p < PLAYERS; p++)
		for (int i = 0; i < ACT_COUNT; i++)
			f << "p" << (p + 1) << "_" << kActKeys[i] << "=" << SDL_GetScancodeName(c.keys[p][i]) << "\n";
}

static void load_config(const std::string &path, config &c)
{
	std::ifstream f(path);
	if (!f) { save_config(path, c); return; }
	std::string line;
	while (std::getline(f, line))
	{
		line = trim(line);
		if (line.empty() || line[0] == '#' || line[0] == '[') continue;
		auto eq = line.find('=');
		if (eq == std::string::npos) continue;
		std::string k = trim(line.substr(0, eq)), v = trim(line.substr(eq + 1));
		int iv = atoi(v.c_str());
		if (k == "language") c.lang = v == "en" ? 1 : v == "es" ? 0 : -1;
		else if (k == "rom_dir") c.rom_dir = v;
		else if (k == "scale") c.scale = std::clamp(iv, 1, 8);
		else if (k == "fullscreen") c.fullscreen = iv != 0;
		else if (k == "shader") c.shader = std::clamp(iv, 0, kNumShaders - 1);
		else if (k == "aspect") c.aspect = std::clamp(iv, 0, ASPECT_COUNT - 1);
		else if (k == "integer_scale") c.integer_scale = iv != 0;
		else if (k == "smooth_camera") c.smooth = iv != 0;
		else if (k == "soft_shadows") c.soft_shadows = iv != 0;
		else if (k == "side_fill") c.side_fill = iv != 0;
		else if (k == "screen_flashes") c.screen_flashes = iv != 0;
		else if (k == "scanline_strength") c.scan_strength = std::clamp(float(atof(v.c_str())), 0.0f, 1.0f);
		else if (k == "opengl") c.use_opengl = iv != 0;
		else if (k == "port") c.net_port = std::clamp(iv, 1024, 65535);
		else if (k == "input_delay") c.net_delay = std::clamp(iv, 1, 10);
		else if (k == "last_host") c.net_host = v;
		else if (k == "volume") c.volume = std::clamp(float(atof(v.c_str())), 0.0f, 1.0f);
		else if (k == "free_play") c.dips.free_play = iv != 0;
		else if (k == "country") c.dips.country = std::clamp(iv, 0, 2);
		else if (k == "hotkey_menu") c.hk_menu = std::clamp(iv, 0, HKM_COUNT - 1);
		else if (k == "hotkey_shader") c.hk_shader = std::clamp(iv, 0, HKS_COUNT - 1);
		else if (k == "deck_profile") c.deck_profile = iv;
		else if (k.rfind("pad_", 0) == 0)
		{
			for (int i = 0; i < ACT_COUNT; i++)
				if (k.substr(4) == kActKeys[i])
				{
					auto comma = v.find(',');
					c.pad[i][0] = pad_input_from_name(trim(v.substr(0, comma)));
					c.pad[i][1] = comma == std::string::npos ? PAD_NONE : pad_input_from_name(trim(v.substr(comma + 1)));
				}
		}
		else if (k.size() > 3 && k[0] == 'p' && k[2] == '_')
		{
			int p = k[1] - '1';
			if (p < 0 || p >= PLAYERS) continue;
			for (int i = 0; i < ACT_COUNT; i++)
				if (k.substr(3) == kActKeys[i])
				{
					SDL_Scancode sc = SDL_GetScancodeFromName(v.c_str());
					if (sc != SDL_SCANCODE_UNKNOWN || v.empty()) c.keys[p][i] = sc;
				}
		}
	}
}

// ---------------------------------------------------------------------------
// statically recompiled programs: recomp/<game>.dll (Windows) or .so (Linux), built on the
// user's machine from their own ROMs (build_recomp.sh / RECOMPILAR_RECOMPILE.bat)
// ---------------------------------------------------------------------------
std::string app::rc_path(const game_info &g, const char *ext) const
{
	return path_join(path_join(m_base, "recomp"), std::string(g.id) + ext);
}

void app::attach_recomp(const game_info &g)
{
	std::string path = rc_path(g, RC_EXT);
	if (!file_exists(path)) return;
	void *lib = m_rc_libs.count(path) ? m_rc_libs[path] : nullptr;
	if (!lib)
	{
		lib = SDL_LoadObject(path.c_str());
		if (!lib) { std::fprintf(stderr, "recomp: %s\n", SDL_GetError()); message(tr("Modulo recompilado no valido: ", "Invalid recompiled module: ") + std::string(g.id) + RC_EXT, 5000); return; }
		m_rc_libs[path] = lib;
	}
	auto get = reinterpret_cast<rc_get_module_fn>(SDL_LoadFunction(lib, RC_ENTRY_NAME));
	std::string r = get ? m_mach->attach_recomp(get()) : "no entry point";
	std::fprintf(stderr, "recomp %s: %s\n", g.id, r.empty() ? "attached" : r.c_str());
	if (!r.empty())
		message(r == "ROM" ? tr("El modulo recompilado es de otras ROMs: vuelve a generarlo", "The recompiled module was built from other ROMs: build it again")
		                   : tr("Modulo recompilado de otra version del programa: vuelve a generarlo", "Recompiled module from another program version: build it again"), 6000);
}

// program addresses the module did not cover go to recomp/<game>.miss for the next build
void app::save_recomp_misses(const game_info &g)
{
	auto *c = m_mach ? dynamic_cast<tms34010_device *>(m_mach->maincpu()) : nullptr;
	if (!c || !c->recompiled() || c->rc_misses.empty()) return;
	std::string path = rc_path(g, ".miss");
	std::set<u32> all(c->rc_misses.begin(), c->rc_misses.end());
	std::vector<u8> old;
	if (read_whole_file(path, old))
	{
		std::istringstream in(std::string(old.begin(), old.end()));
		std::string line;
		while (std::getline(in, line)) if (!line.empty()) all.insert(u32(std::strtoul(line.c_str(), nullptr, 16)));
	}
	std::string txt;
	char b[16];
	for (u32 a : all) { std::snprintf(b, sizeof b, "%08x\n", a); txt += b; }
	write_whole_file(path, std::vector<u8>(txt.begin(), txt.end()));
}

// ---------------------------------------------------------------------------
void app::refresh_availability()
{
	m_cat = std::make_unique<game_catalog>(m_base, m_cfg.rom_dir);
	m_avail.clear();
	m_why.clear();
	m_has_rc.clear();
	for (const auto &g : game_list())
	{
		std::string why;
		m_avail.push_back(m_cat->available(g, why));
		m_why.push_back(why);
		m_has_rc.push_back(file_exists(rc_path(g, RC_EXT)));
		// a recompiled module only holds the translated code: graphics, sound and the program's
		// data still come from the ROMs (and the module is checked against them)
		if (!m_avail.back() && m_has_rc.back())
			m_why.back() += tr("\nEl modulo REC solo contiene el codigo traducido: los graficos, el sonido y los datos del juego "
			                   "siguen saliendo de las ROMs, asi que tambien hacen falta.",
			                   "\nThe REC module only holds the translated code: the game's graphics, sound and data still "
			                   "come from the ROMs, so they are needed too.");
	}
}

// the release's recompile script (RECOMPILAR_RECOMPILE.bat / build_recomp.sh) in its own console
void app::run_recompile()
{
#ifdef _WIN32
	std::string bat = path_join(m_base, "RECOMPILAR_RECOMPILE.bat");
	if (!file_exists(bat)) { message(tr("No se encuentra RECOMPILAR_RECOMPILE.bat junto al programa", "RECOMPILAR_RECOMPILE.bat is not next to the program"), 5000); return; }
	HINSTANCE r = ShellExecuteA(nullptr, "open", bat.c_str(), nullptr, m_base.c_str(), SW_SHOWNORMAL);
	bool ok = reinterpret_cast<intptr_t>(r) > 32;
#else
	std::string sh = path_join(m_base, "build_recomp.sh");
	if (!file_exists(sh)) { message(tr("No se encuentra build_recomp.sh junto al programa", "build_recomp.sh is not next to the program"), 5000); return; }
	std::string q = "'" + m_base + "'";
	std::string cmd = "cd " + q + " && (x-terminal-emulator -e ./build_recomp.sh || konsole -e ./build_recomp.sh || "
	                  "gnome-terminal -- ./build_recomp.sh || xterm -e ./build_recomp.sh) >/dev/null 2>&1 &";
	bool ok = std::system(cmd.c_str()) == 0;
#endif
	message(ok ? tr("Recompilando en otra ventana. Cuando acabe, vuelve aqui.", "Recompiling in another window. Come back here when it is done.")
	           : tr("No se pudo abrir el recompilador", "Could not start the recompiler"), 6000);
}

void app::open_rom_folder()
{
	std::string dir = path_join(m_base, "roms");
	std::error_code ec;
	std::filesystem::create_directories(dir, ec);
#ifdef _WIN32
	ShellExecuteA(nullptr, "open", dir.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
#else
	SDL_OpenURL(("file://" + dir).c_str());
#endif
}

void app::set_language(int lang)
{
	m_cfg.lang = lang;
	if (lang < 0)
	{
		// follow the system language (Spanish -> castellano, anything else -> English)
		g_lang_en = true;
		if (SDL_Locale *loc = SDL_GetPreferredLocales())
		{
			if (loc[0].language && std::string(loc[0].language) == "es") g_lang_en = false;
			SDL_free(loc);
		}
	}
	else g_lang_en = lang == 1;
	if (m_cat) refresh_availability();
}

void app::apply_fullscreen()
{
	SDL_SetWindowFullscreen(m_win, m_cfg.fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
}

void app::next_shader(int d)
{
	m_cfg.shader = (m_cfg.shader + d + kNumShaders) % kNumShaders;
	message(std::string("Video: ") + shader_name(m_cfg.shader) + (m_gl.ok() ? "" : tr(" (sin OpenGL: aproximado)", " (no OpenGL: approximate)")), 1800);
}

void app::open_window()
{
	int w = 400 * m_cfg.scale, h = 300 * m_cfg.scale;
	Uint32 fs = m_cfg.fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0;
	if (m_cfg.use_opengl)
	{
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
		SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
		m_win = SDL_CreateWindow("WWF WrestleMania Recompiled", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, w, h,
			SDL_WINDOW_RESIZABLE | SDL_WINDOW_OPENGL | SDL_WINDOW_ALLOW_HIGHDPI | fs);
		std::string err;
		if (m_win && m_gl.init(m_win, err)) return;
		if (m_win) SDL_DestroyWindow(m_win);
		m_win = nullptr;
		message(tr("OpenGL no disponible: sin shaders (", "OpenGL not available: no shaders (") + err.substr(0, 60) + ")", 8000);
		SDL_Log("OpenGL: %s", err.c_str());
	}
	m_win = SDL_CreateWindow("WWF WrestleMania Recompiled", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, w, h, SDL_WINDOW_RESIZABLE | fs);
	m_ren = SDL_CreateRenderer(m_win, -1, SDL_RENDERER_ACCELERATED);
	if (!m_ren) m_ren = SDL_CreateRenderer(m_win, -1, SDL_RENDERER_SOFTWARE);
}

// How the game picture is fitted to the window. A widescreen game (WWF WrestleMania
// Widescreen, about 1.71:1) fills the screen with the "4:3 original" setting: no integer
// scaling, and the window's own shape when it is within 7% of the game's (16:9 and 16:10).
// The other aspect settings, and every other game, use the settings as they are.
void app::fit_params(int ww, int wh, bool &integer, float &aspect) const
{
	integer = m_cfg.integer_scale;
	aspect = aspect_value();
	if (m_cfg.aspect == 4) { integer = false; return; }   // fill, crop: covers the window
	if (!m_mach || m_cfg.aspect != 0 || ww <= 0 || wh <= 0) return;
	float ma = m_mach->display_aspect();
	if (ma < 1.5f) return;
	integer = false;
	float wa = float(ww) / float(wh);
	if (std::fabs(wa / ma - 1.0f) <= 0.07f) aspect = wa;
}

// the game picture (with the shader) and the menu layer on top; either may be missing
void app::present(const u32 *px, int w, int h, const ui_canvas *ui, const picture_shift *shift, bool upload_px, bool upload_ui)
{
	if (m_shot && ui && getenv("WWF_SHOT_UI")) save_screenshot(ui->px.data(), ui->w, ui->h);   // tests: the menu layer
	else if (m_shot && px) save_screenshot(px, w, h);
	else if (m_shot && ui) save_screenshot(ui->px.data(), ui->w, ui->h);
	// no mouse pointer over a fullscreen game (it comes back with the menus)
	int cursor = (m_cfg.fullscreen && m_screen == screen::game && !m_menu_open) ? SDL_DISABLE : SDL_ENABLE;
	if (SDL_ShowCursor(SDL_QUERY) != cursor) SDL_ShowCursor(cursor);
	bool integer;
	float aspect;
	if (m_gl.ok())
	{
		int gw = 0, gh = 0;
		SDL_GL_GetDrawableSize(m_win, &gw, &gh);
		fit_params(gw, gh, integer, aspect);
		m_gl.present(px, w, h, m_cfg.shader, integer, m_cfg.scan_strength, aspect,
		             ui ? ui->px.data() : nullptr, ui ? ui->w : 0, ui ? ui->h : 0, shift, upload_px, upload_ui);
		return;
	}
	int ww, wh;
	SDL_GetRendererOutputSize(m_ren, &ww, &wh);
	fit_params(ww, wh, integer, aspect);
	SDL_SetRenderDrawColor(m_ren, 0, 0, 0, 255);
	SDL_RenderClear(m_ren);
	if (px)
	{
		bool smooth = m_cfg.shader == 1;
		if (!m_tex || w != m_texw || h != m_texh)
		{
			if (m_tex) SDL_DestroyTexture(m_tex);
			SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, smooth ? "1" : "0");
			m_tex = SDL_CreateTexture(m_ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, w, h);
			m_texw = w; m_texh = h;
		}
		SDL_UpdateTexture(m_tex, nullptr, px, w * 4);
		SDL_Rect dst;
		output_rect(ww, wh, w, h, integer, aspect, dst.x, dst.y, dst.w, dst.h);
		SDL_RenderCopy(m_ren, m_tex, nullptr, &dst);
		if (m_cfg.shader >= 2 && dst.h >= h * 2)
		{
			SDL_SetRenderDrawBlendMode(m_ren, SDL_BLENDMODE_BLEND);
			SDL_SetRenderDrawColor(m_ren, 0, 0, 0, Uint8(140 * m_cfg.scan_strength));
			for (int y = 0; y < h; y++)
			{
				int yy = dst.y + (y * dst.h) / h + (dst.h / h) - 1;
				SDL_RenderDrawLine(m_ren, dst.x, yy, dst.x + dst.w, yy);
			}
		}
	}
	if (ui)
	{
		if (!m_uitex || ui->w != m_uiw || ui->h != m_uih)
		{
			if (m_uitex) SDL_DestroyTexture(m_uitex);
			SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
			m_uitex = SDL_CreateTexture(m_ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, ui->w, ui->h);
			// premultiplied alpha
			SDL_SetTextureBlendMode(m_uitex, SDL_ComposeCustomBlendMode(SDL_BLENDFACTOR_ONE, SDL_BLENDFACTOR_ONE_MINUS_SRC_ALPHA, SDL_BLENDOPERATION_ADD,
			                                                            SDL_BLENDFACTOR_ONE, SDL_BLENDFACTOR_ONE_MINUS_SRC_ALPHA, SDL_BLENDOPERATION_ADD));
			m_uiw = ui->w; m_uih = ui->h;
		}
		SDL_UpdateTexture(m_uitex, nullptr, ui->px.data(), ui->w * 4);
		SDL_RenderCopy(m_ren, m_uitex, nullptr, nullptr);
	}
	SDL_RenderPresent(m_ren);
}

void app::save_screenshot(const u32 *px, int w, int h)
{
	m_shot = false;
	std::vector<u8> rgb(size_t(w) * h * 3);
	for (size_t i = 0; i < size_t(w) * h; i++)
	{
		rgb[i * 3] = u8(px[i] >> 16); rgb[i * 3 + 1] = u8(px[i] >> 8); rgb[i * 3 + 2] = u8(px[i]);
	}
	size_t len = 0;
	void *png = tdefl_write_image_to_png_file_in_memory(rgb.data(), w, h, 3, &len);
	if (!png) { message(tr("No se pudo crear la captura", "Could not create the screenshot"), 3000); return; }
	std::time_t t = std::time(nullptr);
	char stamp[32];
	std::strftime(stamp, sizeof(stamp), "%Y%m%d_%H%M%S", std::localtime(&t));
	std::string name = std::string(m_cur_game >= 0 ? game_list()[size_t(m_cur_game)].id : "menu") + "_" + stamp;
	std::string dir = path_join(m_base, "screenshots"), path;
	for (int n = 0; n < 100; n++)
	{
		path = path_join(dir, name + (n ? "_" + std::to_string(n) : std::string()) + ".png");
		if (!file_exists(path)) break;
	}
	bool ok = write_whole_file(path, std::vector<u8>(static_cast<u8 *>(png), static_cast<u8 *>(png) + len));
	mz_free(png);
	message(ok ? std::string(tr("Captura guardada: screenshots/", "Screenshot saved: screenshots/")) + path.substr(dir.size() + 1)
	           : std::string(tr("No se pudo guardar ", "Could not save ")) + path, 3000);
}

// ---------------------------------------------------------------------------
// input
// ---------------------------------------------------------------------------
bool app::pad_input_down(SDL_GameController *c, int p) const
{
	if (p == PAD_NONE) return false;
	if (p == PAD_LT) return SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_TRIGGERLEFT) > 12000;
	if (p == PAD_RT) return SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > 12000;
	return SDL_GameControllerGetButton(c, SDL_GameControllerButton(p)) != 0;
}

void app::poll_events()
{
	SDL_Event e;
	bool in_game = m_screen == screen::game && !m_menu_open;
	while (SDL_PollEvent(&e))
	{
		switch (e.type)
		{
			case SDL_QUIT: m_quit = true; break;
			case SDL_WINDOWEVENT:
				if (e.window.event == SDL_WINDOWEVENT_FOCUS_GAINED && m_screen == screen::setup) refresh_availability();
				if (e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) std::fprintf(stderr, "window size %dx%d\n", e.window.data1, e.window.data2);
				break;
			case SDL_CONTROLLERDEVICEADDED:
				if (SDL_GameController *c = SDL_GameControllerOpen(e.cdevice.which)) m_pads.push_back(c);
				break;
			case SDL_CONTROLLERDEVICEREMOVED:
				for (size_t i = 0; i < m_pads.size(); i++)
					if (SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(m_pads[i])) == e.cdevice.which)
					{
						SDL_GameControllerClose(m_pads[i]);
						m_pads.erase(m_pads.begin() + long(i));
						break;
					}
				break;
			case SDL_CONTROLLERAXISMOTION:
				if (ui_capturing() && e.caxis.value > 20000)
				{
					if (e.caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERLEFT) ui_capture_pad(PAD_LT);
					if (e.caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERRIGHT) ui_capture_pad(PAD_RT);
				}
				break;
			case SDL_CONTROLLERBUTTONDOWN:
			{
				int b = e.cbutton.button;
				SDL_GameController *gc = SDL_GameControllerFromInstanceID(e.cbutton.which);
				auto held = [&](SDL_GameControllerButton x) { return gc && SDL_GameControllerGetButton(gc, x); };
				if (ui_capturing()) { ui_capture_pad(b); break; }
				// shortcuts (also while playing)
				bool menu_combo = (m_cfg.hk_menu == HKM_BACK_START && (b == SDL_CONTROLLER_BUTTON_START || b == SDL_CONTROLLER_BUTTON_BACK) &&
				                   held(SDL_CONTROLLER_BUTTON_START) && held(SDL_CONTROLLER_BUTTON_BACK)) ||
				                  (m_cfg.hk_menu == HKM_GUIDE && b == SDL_CONTROLLER_BUTTON_GUIDE) ||
				                  (m_cfg.hk_menu == HKM_L3_R3 && (b == SDL_CONTROLLER_BUTTON_LEFTSTICK || b == SDL_CONTROLLER_BUTTON_RIGHTSTICK) &&
				                   held(SDL_CONTROLLER_BUTTON_LEFTSTICK) && held(SDL_CONTROLLER_BUTTON_RIGHTSTICK)) ||
				                  (m_cfg.hk_menu == HKM_START && b == SDL_CONTROLLER_BUTTON_START);
				bool shader_combo = (m_cfg.hk_shader == HKS_R3 && b == SDL_CONTROLLER_BUTTON_RIGHTSTICK && !held(SDL_CONTROLLER_BUTTON_LEFTSTICK)) ||
				                    (m_cfg.hk_shader == HKS_L3 && b == SDL_CONTROLLER_BUTTON_LEFTSTICK && !held(SDL_CONTROLLER_BUTTON_RIGHTSTICK)) ||
				                    (m_cfg.hk_shader == HKS_BACK_RB && b == SDL_CONTROLLER_BUTTON_RIGHTSHOULDER && held(SDL_CONTROLLER_BUTTON_BACK)) ||
				                    (m_cfg.hk_shader == HKS_BACK_LB && b == SDL_CONTROLLER_BUTTON_LEFTSHOULDER && held(SDL_CONTROLLER_BUTTON_BACK));
				if (in_game)
				{
					if (menu_combo) open_pause_menu();
					else if (shader_combo) next_shader(1);
					break;
				}
				if (menu_combo && m_screen == screen::game) { close_menu(); break; }
				if (shader_combo && m_screen == screen::game) { next_shader(1); break; }
				// menu navigation
				switch (b)
				{
					case SDL_CONTROLLER_BUTTON_DPAD_UP: ui_key(UK_UP); break;
					case SDL_CONTROLLER_BUTTON_DPAD_DOWN: ui_key(UK_DOWN); break;
					case SDL_CONTROLLER_BUTTON_DPAD_LEFT: ui_key(UK_LEFT); break;
					case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: ui_key(UK_RIGHT); break;
					case SDL_CONTROLLER_BUTTON_A: ui_key(UK_OK); break;
					case SDL_CONTROLLER_BUTTON_START: if (!held(SDL_CONTROLLER_BUTTON_BACK)) ui_key(UK_OK); break;
					case SDL_CONTROLLER_BUTTON_B: case SDL_CONTROLLER_BUTTON_GUIDE: ui_key(UK_BACK); break;
					case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: ui_key(UK_PREV); break;
					case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: ui_key(UK_NEXT); break;
					case SDL_CONTROLLER_BUTTON_Y: ui_key(UK_NET); break;
				}
				break;
			}
			case SDL_TEXTINPUT:
				if (ui_editing())
					for (const char *c = e.text.text; *c; c++)
						if (m_edit.size() < 200 && (unsigned char)*c >= 32) m_edit += *c;
				break;
			case SDL_KEYDOWN:
			{
				SDL_Keycode k = e.key.keysym.sym;
				bool alt = (e.key.keysym.mod & KMOD_ALT) != 0;
				if (ui_capturing()) { if (!e.key.repeat) ui_capture_key(e.key.keysym.scancode); break; }
				if (ui_editing())
				{
					if (k == SDLK_BACKSPACE && !m_edit.empty())
					{
						m_edit.pop_back();
						while (!m_edit.empty() && (static_cast<unsigned char>(m_edit.back()) & 0xc0) == 0x80) m_edit.pop_back();
					}
					if (k == SDLK_v && (e.key.keysym.mod & KMOD_CTRL))
						if (char *t = SDL_GetClipboardText()) { for (char *c = t; *c && m_edit.size() < 200; c++) if (*c != '\n' && *c != '\r') m_edit += *c; SDL_free(t); }
					if (k == SDLK_RETURN || k == SDLK_KP_ENTER) ui_key(UK_OK);
					if (k == SDLK_ESCAPE) ui_key(UK_BACK);
					break;
				}
				if (k == SDLK_F11 || (k == SDLK_RETURN && alt)) { m_cfg.fullscreen = !m_cfg.fullscreen; apply_fullscreen(); break; }
				if (k == SDLK_F12 || k == SDLK_PRINTSCREEN) { m_shot = true; break; }
				if (k == SDLK_F4) { next_shader((e.key.keysym.mod & KMOD_SHIFT) ? -1 : 1); break; }
				if (k == SDLK_F5) { m_cfg.integer_scale = !m_cfg.integer_scale; message(m_cfg.integer_scale ? tr("Escalado entero: SI", "Integer scaling: ON") : tr("Escalado entero: NO", "Integer scaling: OFF")); break; }
				if (k == SDLK_F7) { m_cfg.aspect = (m_cfg.aspect + 1) % ASPECT_COUNT; message(tr("Aspecto cambiado (menu > Video)", "Aspect changed (menu > Video)"), 1500); break; }
				if (k == SDLK_MINUS || k == SDLK_KP_MINUS) { m_cfg.volume = std::max(0.0f, m_cfg.volume - 0.1f); message(tr("Volumen ", "Volume ") + std::to_string(int(m_cfg.volume * 100 + 0.5f)) + "%", 1200); break; }
				if (k == SDLK_EQUALS || k == SDLK_PLUS || k == SDLK_KP_PLUS) { m_cfg.volume = std::min(1.0f, m_cfg.volume + 0.1f); message(tr("Volumen ", "Volume ") + std::to_string(int(m_cfg.volume * 100 + 0.5f)) + "%", 1200); break; }
				if (in_game)
				{
					if (k == SDLK_ESCAPE || k == SDLK_F1 || k == SDLK_p || k == SDLK_PAUSE) open_pause_menu();
					if (m_mach && !m_net_game)
					{
						if (k == SDLK_F2) { m_test = !m_test; message(m_test ? tr("Interruptor TEST: ON (menu de servicio)", "TEST switch: ON (service menu)") : tr("Interruptor TEST: OFF", "TEST switch: OFF"), 2000); }
						if (k == SDLK_F3) { m_mach->reset(); message("Reset", 1500); }
					}
					break;
				}
				if (k == SDLK_F1 && m_screen == screen::game) { close_menu(); break; }
				switch (k)
				{
					case SDLK_UP: ui_key(UK_UP); break;
					case SDLK_DOWN: ui_key(UK_DOWN); break;
					case SDLK_LEFT: ui_key(UK_LEFT); break;
					case SDLK_RIGHT: ui_key(UK_RIGHT); break;
					case SDLK_RETURN: case SDLK_KP_ENTER: case SDLK_SPACE: ui_key(UK_OK); break;
					case SDLK_ESCAPE: case SDLK_BACKSPACE: ui_key(UK_BACK); break;
					case SDLK_TAB: ui_key((e.key.keysym.mod & KMOD_SHIFT) ? UK_PREV : UK_NEXT); break;
					case SDLK_PAGEUP: case SDLK_q: ui_key(UK_PREV); break;
					case SDLK_PAGEDOWN: case SDLK_e: ui_key(UK_NEXT); break;
					case SDLK_n: ui_key(UK_NET); break;
				}
				break;
			}
		}
	}
	// menus: the left stick moves like the d-pad, with repeat
	if (!in_game && !ui_capturing())
	{
		int dir = -1;
		for (auto *c : m_pads)
		{
			int ax = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_LEFTX), ay = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_LEFTY);
			if (ay < -20000) dir = UK_UP;
			else if (ay > 20000) dir = UK_DOWN;
			else if (ax < -20000) dir = UK_LEFT;
			else if (ax > 20000) dir = UK_RIGHT;
		}
		u32 now = SDL_GetTicks();
		if (dir < 0) m_stick_dir = -1;
		else if (dir != m_stick_dir) { m_stick_dir = dir; m_stick_next = now + 380; ui_key(dir); }
		else if (now >= m_stick_next) { m_stick_next = now + 110; ui_key(dir); }
	}
}

cabinet_inputs app::gather_inputs()
{
	cabinet_inputs in{};
	if (m_menu_open) return in;          // the menu has the controls
	const Uint8 *ks = SDL_GetKeyboardState(nullptr);
	for (int p = 0; p < PLAYERS; p++)
	{
		bool v[ACT_COUNT] = {};
		for (int a = 0; a < ACT_COUNT; a++) v[a] = m_cfg.keys[p][a] != SDL_SCANCODE_UNKNOWN && ks[m_cfg.keys[p][a]];
		if (size_t(p) < m_pads.size())
		{
			SDL_GameController *c = m_pads[size_t(p)];
			// Start alone opens the menu (HKM_START): it is no game input then
			auto down = [&](int in) { return !(m_cfg.hk_menu == HKM_START && in == SDL_CONTROLLER_BUTTON_START) && pad_input_down(c, in); };
			for (int a = 0; a < ACT_COUNT; a++) v[a] = v[a] || down(m_cfg.pad[a][0]) || down(m_cfg.pad[a][1]);
			// start and coin on the same pad button (Steam Deck: View): one tap drops a coin,
			// then presses start by itself (the sequence finishes after the button is let go)
			int ps = m_cfg.pad[ACT_START][0];
			if (ps != PAD_NONE && ps == m_cfg.pad[ACT_COIN][0])
			{
				bool held = down(ps);
				if (held || (m_pad_hold[p] > 0 && m_pad_hold[p] < 20))
				{
					int t = m_pad_hold[p]++;
					v[ACT_COIN] = t < 6;
					v[ACT_START] = t >= 12 && t < 20;
				}
				else { m_pad_hold[p] = 0; v[ACT_COIN] = v[ACT_START] = false; }
			}
			else m_pad_hold[p] = 0;
			int ax = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_LEFTX), ay = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_LEFTY);
			v[ACT_UP] |= ay < -12000; v[ACT_DOWN] |= ay > 12000; v[ACT_LEFT] |= ax < -12000; v[ACT_RIGHT] |= ax > 12000;
			// the menu shortcut is not a coin + start
			if (m_cfg.hk_menu == HKM_BACK_START && SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_BACK) && SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_START))
				v[ACT_START] = v[ACT_COIN] = false;
		}
		// start and coin on the same key: a press drops a coin, then presses start while held
		SDL_Scancode sk = m_cfg.keys[p][ACT_START];
		if (sk != SDL_SCANCODE_UNKNOWN && sk == m_cfg.keys[p][ACT_COIN] && ks[sk])
		{
			int t = m_start_hold[p]++;
			bool pad_coin = size_t(p) < m_pads.size() && (pad_input_down(m_pads[size_t(p)], m_cfg.pad[ACT_COIN][0]) || pad_input_down(m_pads[size_t(p)], m_cfg.pad[ACT_COIN][1]));
			bool pad_start = size_t(p) < m_pads.size() && (pad_input_down(m_pads[size_t(p)], m_cfg.pad[ACT_START][0]) || pad_input_down(m_pads[size_t(p)], m_cfg.pad[ACT_START][1]));
			v[ACT_COIN] = t < 6 || pad_coin;
			v[ACT_START] = t >= 12 || pad_start;
		}
		else m_start_hold[p] = 0;
		// run: the game runs when punch and kick are pressed together (each wrestler's move
		// table, entry 9 = PLAYER_PUNCH_VAL | PLAYER_KICK_VAL: start_run_anim)
		if (v[ACT_RUN]) v[ACT_PUNCH] = v[ACT_KICK] = true;
		auto &q = in.p[p];
		q.up = v[ACT_UP]; q.down = v[ACT_DOWN]; q.left = v[ACT_LEFT]; q.right = v[ACT_RIGHT];
		q.punch = v[ACT_PUNCH]; q.block = v[ACT_BLOCK]; q.power_punch = v[ACT_POWER_PUNCH];
		q.kick = v[ACT_KICK]; q.power_kick = v[ACT_POWER_KICK];
		q.start = v[ACT_START]; q.coin = v[ACT_COIN];
	}
	in.test = m_test;
	in.service = ks[SDL_SCANCODE_9] != 0;
	return in;
}

// ---------------------------------------------------------------------------
// games
// ---------------------------------------------------------------------------
bool app::start_game(int index, bool net_client)
{
	const game_info &g = game_list()[size_t(index)];
	std::string err;
	SDL_SetWindowTitle(m_win, (std::string(tr("Cargando ", "Loading ")) + g.title + "...").c_str());
	m_mach = m_cat->create(g, err);
	if (!m_mach)
	{
		message("Error: " + err, 5000);
		SDL_SetWindowTitle(m_win, "WWF WrestleMania Recompiled");
		return false;
	}
	m_mach->set_translucent_shadows(m_cfg.soft_shadows);
	m_mach->set_side_fill(m_cfg.side_fill);
	m_mach->set_screen_flashes(m_cfg.screen_flashes);
	m_version = m_cat->version_label(g);
	if (!net_client)
	{
		std::vector<u8> nv;
		if (read_whole_file(nv_path(g), nv)) m_mach->set_nvram(nv);
		m_mach->set_dips(m_cfg.dips);
	}
	m_mach->reset();
	attach_recomp(g);
	m_cur_game = index;
	m_test = false;
	m_menu_open = false;
	m_screen = screen::game;
	m_next_frame = 0;
	m_scam.reset();
	m_pic_new = true;
	SDL_SetWindowTitle(m_win, (std::string(g.title) + (m_net_game ? tr("   [EN RED]", "   [ONLINE]") : "")).c_str());
	if (m_audio) SDL_ClearQueuedAudio(m_audio);
	if (!m_net_game)
		message(m_pads.empty() ? tr("Esc: menu (controles, video)", "Esc: menu (controls, video)")
		                       : tr("Esc o ", "Esc or ") + std::string(hk_menu_name(m_cfg.hk_menu)) + tr(": menu (controles, video)", ": menu (controls, video)"), 3500);
	return true;
}

void app::stop_game()
{
	// a netplay client never overwrites its own NVRAM with the host's
	bool save = !(m_net_game && m_net.role() == netplay::mode::client);
	if (m_mach && m_cur_game >= 0 && save)
		write_whole_file(nv_path(game_list()[size_t(m_cur_game)]), m_mach->nvram());
	if (m_mach && m_cur_game >= 0) save_recomp_misses(game_list()[size_t(m_cur_game)]);
	m_mach.reset();
	m_cur_game = -1;
	m_menu_open = false;
	if (m_net_game)
	{
		std::string err = m_net.error();
		m_net.stop();
		m_net_game = false;
		if (!err.empty()) message(tr("Red: ", "Network: ") + err, 6000);
	}
	m_screen = screen::launcher;
	if (m_audio) SDL_ClearQueuedAudio(m_audio);
	SDL_SetWindowTitle(m_win, "WWF WrestleMania Recompiled");
	save_config(m_cfgpath, m_cfg);
}

// netplay lobby: the host starts the game, the client follows
void app::net_lobby_step()
{
	m_net.poll();
	if (!m_net.active()) return;
	bool host = m_net.role() == netplay::mode::host;
	if (host || !m_net.start_received()) return;
	int idx = -1;
	for (size_t i = 0; i < game_list().size(); i++) if (m_net.start_game_id() == game_list()[i].id) idx = int(i);
	std::string why;
	if (idx < 0) why = tr("juego desconocido: ", "unknown game: ") + m_net.start_game_id();
	else if (!m_avail[size_t(idx)]) why = std::string(tr("no tienes ", "you don't have ")) + game_list()[size_t(idx)].title;
	if (why.empty())
	{
		m_net_game = true;
		if (!start_game(idx, true)) why = tr("no se pudo cargar el juego", "the game could not be loaded");
		else if (m_mach->fingerprint() != m_net.start_fingerprint()) why = tr("tus ROMs no coinciden con las del anfitrion", "your ROMs are not the same as the host's");
	}
	if (!why.empty())
	{
		m_net.client_ready(false, why);
		m_net.poll();
		m_mach.reset();
		m_net_game = false;
		m_net.stop(why.c_str());
		message(tr("Red: ", "Network: ") + why, 6000);
		m_screen = screen::net;
		return;
	}
	m_mach->set_nvram(m_net.start_nvram());
	m_mach->set_dips(m_net.start_dips());
	m_mach->reset();
	m_net.client_ready(true, "");
}

// runs one emulated frame when it is due; true when it ran
bool app::game_step()
{
	bool ran = false;
	if (m_net_game)
	{
		m_net.poll();
		if (!m_net.active()) { stop_game(); return false; }
		if (m_net.can_run())
		{
			cabinet_inputs local = gather_inputs();
			cabinet_inputs in = m_net.frame_inputs(local.p[0]);
			m_mach->set_inputs(in);
			m_mach->run_frame();
			m_net.frame_done(m_mach->state_hash());
			ran = true;
		}
	}
	else if (!m_menu_open)
	{
		m_mach->set_inputs(gather_inputs());
		m_mach->run_frame();
		ran = true;
	}
	if (ran)
	{
		if (m_scam.track(*m_mach)) m_pic_new = true;
		m_abuf.clear();
		m_mach->take_audio(m_abuf);
		if (m_audio && !m_abuf.empty())
		{
			for (float &v : m_abuf) v = std::clamp(v * m_cfg.volume * 1.6f, -1.0f, 1.0f);
			// keep latency bounded (about 120 ms)
			if (SDL_GetQueuedAudioSize(m_audio) < 48000 * 4 / 8)
				SDL_QueueAudio(m_audio, m_abuf.data(), Uint32(m_abuf.size() * sizeof(float)));
		}
	}
	return ran;
}

// Wait until time t (seconds, performance counter). A plain sleep lands up to a timer tick late
// (15.6 ms on Windows without timeBeginPeriod, ~1 ms with it), which makes a ~54.7 Hz game
// alternate between short and long frames. Sleep until ~2 ms before t, then yield until t:
// frames land within about 0.2 ms (tools/headless/pacetest.cpp measures the variants).
static void pace_wait(double t)
{
	auto now = [] { return double(SDL_GetPerformanceCounter()) / double(SDL_GetPerformanceFrequency()); };
	double wait = t - now();
	if (wait > 0.002) std::this_thread::sleep_for(std::chrono::duration<double>(wait - 0.002));
	while (now() < t) std::this_thread::yield();
}

// The game loop with smooth camera: the buffer swap waits for each display refresh (vsync),
// the game runs the frames that are due by its own clock (~54.7 Hz) and every refresh shows
// the newest picture, moved with the camera (smooth_cam.h)
void app::smooth_frame(double now, bool show_ui)
{
	double hz = m_menu_open ? 60.0 : m_mach->refresh_hz();
	if (hz < 30 || hz > 120) hz = 60;
	// first frame, or after a stall (window dragged, breakpoint): start again from now rather
	// than run a burst of frames to catch up
	if (m_next_frame <= 0 || now - m_next_frame > 0.25) m_next_frame = now;
	bool stepped = false;
	for (int n = 0; n < 4 && now >= m_next_frame; n++)
	{
		double t0 = double(SDL_GetPerformanceCounter()) / double(SDL_GetPerformanceFrequency());
		bool ran = game_step();
		if (m_screen != screen::game || !m_mach) return;
		double t_emu = double(SDL_GetPerformanceCounter()) / double(SDL_GetPerformanceFrequency());
		if (ran) frame_stats(t0, t_emu);
		else m_scam.hold();           // paused (menu): the picture stays where it is
		m_frame_time = m_next_frame;
		m_next_frame += 1.0 / hz;
		stepped = true;
	}
	// the menu layer is drawn again when a game frame was due (~55-60 times a second), and
	// reused on the refreshes in between
	static bool ui_shown = false;
	const ui_canvas *ui = nullptr;
	bool draw_ui = show_ui && (stepped || !ui_shown);
	if (draw_ui) ui_draw(m_ui);
	if (show_ui) ui = &m_ui;
	ui_shown = show_ui;
	picture_shift s = m_scam.shift(*m_mach, now - m_frame_time, m_mach->refresh_hz());
	present(m_mach->frame(), m_mach->width(), m_mach->height(), ui, &s, m_pic_new, draw_ui);
	m_pic_new = false;
	// a driver that ignores vsync would spin: keep to 360 presents a second at most
	double t = double(SDL_GetPerformanceCounter()) / double(SDL_GetPerformanceFrequency());
	if (t - m_last_present < 1.0 / 360) pace_wait(m_last_present + 1.0 / 360);
	m_last_present = double(SDL_GetPerformanceCounter()) / double(SDL_GetPerformanceFrequency());
	// WWF_FRAME_STATS: also the presents a second (the display's refresh rate with vsync)
	static const bool stats = getenv("WWF_FRAME_STATS") != nullptr;
	static double since = 0;
	static int presents = 0;
	if (stats)
	{
		if (since <= 0) since = m_last_present;
		presents++;
		if (m_last_present - since >= 5.0)
		{
			std::fprintf(stderr, "smooth camera: %.1f presents a second\n", presents / (m_last_present - since));
			since = m_last_present;
			presents = 0;
		}
	}
}

// WWF_FRAME_STATS=1: every 300 game frames, print to stderr the frame rate, the spread of the
// intervals between frames, and the time spent emulating and presenting a frame
void app::frame_stats(double t_start, double t_emu)
{
	static const bool on = getenv("WWF_FRAME_STATS") != nullptr;
	if (!on) return;
	static std::vector<double> gaps, emu, pres;
	static double last = 0;
	double t_end = double(SDL_GetPerformanceCounter()) / double(SDL_GetPerformanceFrequency());
	if (last > 0) gaps.push_back((t_start - last) * 1000.0);
	last = t_start;
	emu.push_back((t_emu - t_start) * 1000.0);
	pres.push_back((t_end - t_emu) * 1000.0);
	if (gaps.size() < 300) return;
	auto pct = [](std::vector<double> v, double p) { std::sort(v.begin(), v.end()); return v[size_t(p * (v.size() - 1))]; };
	double sum = 0; for (double g : gaps) sum += g;
	int late = 0; for (double g : gaps) late += g > 1000.0 / m_mach->refresh_hz() * 1.5;
	std::fprintf(stderr, "frames: %.2f fps (target %.2f) | interval ms p1 %.1f p50 %.1f p99 %.1f max %.1f, %d of %zu over 1.5x | emulate p50 %.2f p99 %.2f | present p50 %.2f p99 %.2f\n",
		1000.0 * gaps.size() / sum, m_mach->refresh_hz(), pct(gaps, 0.01), pct(gaps, 0.5), pct(gaps, 0.99), pct(gaps, 1.0), late, gaps.size(),
		pct(emu, 0.5), pct(emu, 0.99), pct(pres, 0.5), pct(pres, 0.99));
	gaps.clear(); emu.clear(); pres.clear();
}

// ---------------------------------------------------------------------------
// main loop
// ---------------------------------------------------------------------------
void app::frame()
{
	poll_events();
	// WWF_UI_SCRIPT: automated menu walk for tests, e.g. "size1280x800,wait30,shot,down,ok,wait90,shot,quit"
	if (static const char *script = getenv("WWF_UI_SCRIPT"); script)
	{
		static std::vector<std::string> steps;
		static size_t pos = 0;
		static int wait = 0;
		if (steps.empty()) { std::stringstream ss(script); std::string t; while (std::getline(ss, t, ',')) steps.push_back(t); }
		if (wait > 0) wait--;
		else if (pos < steps.size())
		{
			std::string st = steps[pos++];
			static const std::map<std::string, int> keys = { { "up", UK_UP }, { "down", UK_DOWN }, { "left", UK_LEFT }, { "right", UK_RIGHT },
			                                                 { "ok", UK_OK }, { "back", UK_BACK }, { "prev", UK_PREV }, { "next", UK_NEXT }, { "net", UK_NET } };
			if (keys.count(st)) ui_key(keys.at(st));
			else if (st.rfind("wait", 0) == 0) wait = atoi(st.c_str() + 4);
			else if (st == "shot") m_shot = true;
			else if (st == "menu") open_pause_menu();
			else if (st == "quit") m_quit = true;
			else if (st.rfind("size", 0) == 0) { int w = atoi(st.c_str() + 4), h = atoi(st.c_str() + st.find('x') + 1); SDL_SetWindowSize(m_win, w, h); }
		}
	}
	if (m_quit) return;
	double now = double(SDL_GetPerformanceCounter()) / double(SDL_GetPerformanceFrequency());
	bool show_ui = m_screen != screen::game || m_menu_open || (!m_message.empty() && SDL_GetTicks() < m_message_until) || m_net_game;
	if (m_screen == screen::net && m_net.active()) net_lobby_step();
	if (m_screen == screen::game && m_mach)
	{
		// smooth camera: local games with OpenGL and a working vsync (netplay keeps its own pacing)
		bool smooth = m_cfg.smooth && m_gl.ok() && !m_net_game;
		m_gl.set_vsync(smooth);
		if (smooth && m_gl.vsync()) { smooth_frame(now, show_ui); return; }
		bool ran = game_step();
		if (m_screen != screen::game || !m_mach) return;
		if (m_net_game && !ran)
		{
			std::this_thread::sleep_for(std::chrono::milliseconds(1));
			return;
		}
		double t_emu = double(SDL_GetPerformanceCounter()) / double(SDL_GetPerformanceFrequency());
		if (ran || m_menu_open)
		{
			const ui_canvas *ui = nullptr;
			if (show_ui) { ui_draw(m_ui); ui = &m_ui; }
			present(m_mach->frame(), m_mach->width(), m_mach->height(), ui);
		}
		if (ran) frame_stats(now, t_emu);
		// pace to the game's own refresh rate (~54.7 Hz on these boards); menus at ~60 Hz
		double hz = m_menu_open && !m_net_game ? 60.0 : m_mach->refresh_hz();
		if (hz < 30 || hz > 120) hz = 60;
		if (m_next_frame <= 0) m_next_frame = now;
		m_next_frame += 1.0 / hz;
		double wait = m_next_frame - double(SDL_GetPerformanceCounter()) / double(SDL_GetPerformanceFrequency());
		bool behind = m_net_game && m_net.buffered() > m_net.delay() + 1;
		if (wait > 0 && !behind) pace_wait(m_next_frame);
		else if (wait < -0.1) m_next_frame = now;
		return;
	}
	m_gl.set_vsync(false);
	ui_draw(m_ui);
	present(nullptr, 0, 0, &m_ui);
	SDL_Delay(m_screen == screen::net ? 10 : 15);
}

int app::run()
{
	SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
	// 1 ms system timer (Windows timeBeginPeriod) for even frame pacing; see pace_wait()
	SDL_SetHint(SDL_HINT_TIMER_RESOLUTION, "1");
	// a fullscreen game stays on screen when another window takes the focus (SDL would
	// minimize it, and a minimized window can stall the loop in the buffer swap)
	SDL_SetHint(SDL_HINT_VIDEO_MINIMIZE_ON_FOCUS_LOSS, "0");
	if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_TIMER) != 0)
	{
		std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
		SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "WWF WrestleMania Recompiled", SDL_GetError(), nullptr);
		return 1;
	}
	// no sound is not fatal (e.g. a system without a supported audio server)
	if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) std::fprintf(stderr, "audio: %s\n", SDL_GetError());
	std::fprintf(stderr, "WWF WrestleMania Recompiled %s - video: %s, audio: %s\n", app_version().c_str(), SDL_GetCurrentVideoDriver(),
	             SDL_GetCurrentAudioDriver() ? SDL_GetCurrentAudioDriver() : "none");
	char *bp = SDL_GetBasePath();
	m_base = bp ? bp : ".";
	SDL_free(bp);
	m_cfgpath = path_join(m_base, "wwf_recomp.ini");
	const char *deck_why = detect_steam_deck();
	if (deck_why) g_steam_deck = true;
	std::fprintf(stderr, "Steam Deck: %s\n", g_steam_deck ? (deck_why ? deck_why : "--deck") : "no");
	load_config(m_cfgpath, m_cfg);
	// on a Steam Deck: its defaults, once (also over an ini from before they existed)
	if (g_steam_deck && m_cfg.deck_profile < DECK_PROFILE)
	{
		m_cfg.deck_defaults();
		save_config(m_cfgpath, m_cfg);
	}
	set_language(m_cfg.lang);

	open_window();
	{
		int ww = 0, wh = 0, dw = 0, dh = 0;
		SDL_GetWindowSize(m_win, &ww, &wh);
		if (m_gl.ok()) SDL_GL_GetDrawableSize(m_win, &dw, &dh);
		else if (m_ren) SDL_GetRendererOutputSize(m_ren, &dw, &dh);
		SDL_DisplayMode dm{};
		SDL_GetDesktopDisplayMode(0, &dm);
		std::fprintf(stderr, "window %dx%d, drawable %dx%d, desktop %dx%d, fullscreen %d, aspect setting %d, %s\n", ww, wh, dw, dh,
		             dm.w, dm.h, int(m_cfg.fullscreen), m_cfg.aspect, m_gl.ok() ? "OpenGL" : "SDL renderer");
	}
	SDL_StopTextInput();
	SDL_AudioSpec want{}, have{};
	want.freq = 48000;
	want.format = AUDIO_F32SYS;
	want.channels = 1;
	want.samples = 1024;
	m_audio = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
	if (m_audio) SDL_PauseAudioDevice(m_audio, 0);
	else std::fprintf(stderr, "audio device: %s\n", SDL_GetError());

	refresh_availability();
	// straight into a game: --game <id> (e.g. a Steam launch option), else the widescreen game
	// (the first in the list). Without its ROMs, the setup screen: where the ROMs go, the
	// recompiler, the source build.
	if (m_start_game.empty()) m_start_game = game_list()[0].id;
	bool started = false;
	for (size_t i = 0; i < game_list().size() && !started; i++)
		if (m_start_game == game_list()[i].id && m_avail[i]) { m_sel = int(i); started = start_game(int(i)); }
	if (!started) m_screen = screen::setup;

	while (!m_quit) frame();

	if (m_screen == screen::game) stop_game();
	m_net.stop();
	save_config(m_cfgpath, m_cfg);
	for (auto *c : m_pads) SDL_GameControllerClose(c);
	if (m_audio) SDL_CloseAudioDevice(m_audio);
	if (m_tex) SDL_DestroyTexture(m_tex);
	if (m_uitex) SDL_DestroyTexture(m_uitex);
	m_gl.shutdown();
	if (m_ren) SDL_DestroyRenderer(m_ren);
	SDL_DestroyWindow(m_win);
	SDL_Quit();
	return 0;
}

int main(int argc, char **argv)
{
	SDL_SetMainReady();
#ifdef _WIN32
	// a GUI program has no stderr (started from Explorer, Steam or Proton): keep the messages
	// in a log next to the program, unless they are redirected
	{
		HANDLE h = GetStdHandle(STD_ERROR_HANDLE);
		if (h == nullptr || h == INVALID_HANDLE_VALUE || GetFileType(h) == FILE_TYPE_UNKNOWN)
			if (char *bp = SDL_GetBasePath())
			{
				std::string log = std::string(bp) + "wwf_recomp.log";
				SDL_free(bp);
				if (std::freopen(log.c_str(), "w", stderr)) std::setvbuf(stderr, nullptr, _IONBF, 0);
			}
	}
#else
	// started from a file manager or Steam: keep the messages in a log next to the program
	if (!isatty(2))
		if (char *bp = SDL_GetBasePath())
		{
			std::string log = std::string(bp) + "wwf_recomp.log";
			SDL_free(bp);
			if (std::freopen(log.c_str(), "w", stderr)) std::setvbuf(stderr, nullptr, _IOLBF, 0);
		}
#endif
	try
	{
		app a;
		for (int i = 1; i < argc; i++)
		{
			if (std::string(argv[i]) == "--game" && i + 1 < argc) a.m_start_game = argv[i + 1];
			if (std::string(argv[i]) == "--deck") g_steam_deck = true;   // Steam Deck profile anywhere
		}
		return a.run();
	}
	catch (const std::exception &e)
	{
		SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "WWF WrestleMania Recompiled", e.what(), nullptr);
		return 1;
	}
}
