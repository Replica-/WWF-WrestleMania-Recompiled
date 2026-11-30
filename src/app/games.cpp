// games.cpp - the NBA JAM saga: game list, where each game's ROM data comes from, and
// construction of the emulated board.
#include "games.h"
#include "lang.h"
#include "tunit.h"
#include "wunit.h"

#include <cstring>

const std::vector<game_info> &game_list()
{
	// ordered by release date
	static const std::vector<game_info> list = {
		{ "nbajam",   "NBA JAM",                      "1993 - rev 3.01 (romset MAME nbajam)",         "1993 - rev 3.01 (MAME romset nbajam)",         "T-Unit",    false },
		{ "nbajamte", "NBA JAM Tournament Edition",   "1994 - rev 4.0 (fuente compilada = ROM)",      "1994 - rev 4.0 (source build = ROM)",          "T-Unit",    true },
		{ "nbajamse", "NBA JAM T.E. Special Edition", "1994/2025 - rev 5.02 de Asure (fuente = ROM)", "1994/2025 - Asure's rev 5.02 (source = ROM)",  "T-Unit",    true },
		{ "nbahangt", "NBA Hangtime",                 "1996 - ver L1.3 o L1.1 (romset MAME)",         "1996 - ver L1.3 or L1.1 (MAME romset)",        "Wolf Unit", false },
		{ "nbamht",   "NBA Maximum Hangtime",         "1996 - ver 1.3 (fuente = ROM) o 1.03",         "1996 - ver 1.3 (source = ROM) or 1.03",        "Wolf Unit", true },
		{ "wwfmania", "WWF WrestleMania",             "1995 - rev 1.30 (fuente = ROM) o 1.20",        "1995 - rev 1.30 (source = ROM) or 1.20",       "Wolf Unit", true },
		{ "wwfmaniaw", "WWF WrestleMania Widescreen",  "1995 - rev 1.30, combates en pantalla ancha", "1995 - rev 1.30, widescreen matches",          "Wolf Unit", true },
	};
	return list;
}

// ---------------------------------------------------------------------------
// ROM descriptions: MAME romsets (names / CRCs from MAME midtunit.cpp, midwunit.cpp) and
// the files of the public source repositories (ROMKIT, rom/ROM5.02, ROMS).  Files are
// matched by CRC32 only, so any file name, folder or ZIP works.
// ---------------------------------------------------------------------------
struct rom_desc { const char *name; uint32_t crc; };

static const rom_desc nbajam_prog[2] = { { "l3_nba_jam_game_rom_uj12.uj12", 0xb93e271c }, { "l3_nba_jam_game_rom_ug12.ug12", 0x407d3390 } };
static const rom_desc nbajam_snd[3] = { { "l2_nba_jam_u3_sound_rom.u3", 0x3a3ea480 }, { "l1_nba_jam_u12_sound_rom.u12", 0xb94847f1 }, { "l1_nba_jam_u13_sound_rom.u13", 0xb6fe24bd } };
static const rom_desc nbajam_gfx[16] = {
	{ "l1_nba_jam_game_rom_ug14.ug14", 0x04bb9f64 }, { "l1_nba_jam_game_rom_uj14.uj14", 0xb34b7af3 }, { "l1_nba_jam_game_rom_ug19.ug19", 0xa8f22fbb }, { "l1_nba_jam_game_rom_uj19.uj19", 0x8130a8a2 },
	{ "l1_nba_jam_game_rom_ug16.ug16", 0x8591c572 }, { "l1_nba_jam_game_rom_uj16.uj16", 0xd2e554f1 }, { "l1_nba_jam_game_rom_ug20.ug20", 0x44fd6221 }, { "l1_nba_jam_game_rom_uj20.uj20", 0xf9cebbb6 },
	{ "l1_nba_jam_game_rom_ug17.ug17", 0x6f921886 }, { "l1_nba_jam_game_rom_uj17.uj17", 0xb2e14981 }, { "l1_nba_jam_game_rom_ug22.ug22", 0xab05ed89 }, { "l1_nba_jam_game_rom_uj22.uj22", 0x59a95878 },
	{ "l1_nba_jam_game_rom_ug18.ug18", 0x5162d3d6 }, { "l1_nba_jam_game_rom_uj18.uj18", 0xfdee0037 }, { "l1_nba_jam_game_rom_ug23.ug23", 0x7b934c7a }, { "l1_nba_jam_game_rom_uj23.uj23", 0x427d2eee } };

static const rom_desc te_prog[2] = { { "l4_nba_jam_tournament_game_rom_uj12.uj12", 0xd7c21bc4 }, { "l4_nba_jam_tournament_game_rom_ug12.ug12", 0x7ad49229 } };
static const rom_desc te_snd[3] = { { "l1_nba_jam_tournament_u3_sound_rom.u3", 0xd4551195 }, { "l1_nba_jam_tournament_u12_sound_rom.u12", 0x4fac97bc }, { "l1_nba_jam_tournament_u13_sound_rom.u13", 0x6f27b202 } };
static const rom_desc te_gfx[16] = {
	{ "l1_nba_jam_tournament_game_rom_ug14.ug14", 0x04bb9f64 }, { "l1_nba_jam_tournament_game_rom_uj14.uj14", 0xb34b7af3 }, { "l1_nba_jam_tournament_game_rom_ug19.ug19", 0xa8f22fbb }, { "l1_nba_jam_tournament_game_rom_uj19.uj19", 0x8130a8a2 },
	{ "l1_nba_jam_tournament_game_rom_ug16.ug16", 0xc7ce74d0 }, { "l1_nba_jam_tournament_game_rom_uj16.uj16", 0x905ad88b }, { "l1_nba_jam_tournament_game_rom_ug20.ug20", 0x8a48728c }, { "l1_nba_jam_tournament_game_rom_uj20.uj20", 0xbf263d61 },
	{ "l1_nba_jam_tournament_game_rom_ug17.ug17", 0x9401be62 }, { "l1_nba_jam_tournament_game_rom_uj17.uj17", 0x8a852b9e }, { "l1_nba_jam_tournament_game_rom_ug22.ug22", 0x3b05133b }, { "l1_nba_jam_tournament_game_rom_uj22.uj22", 0x39791051 },
	{ "l1_nba_jam_tournament_game_rom_ug18.ug18", 0x6fd08f57 }, { "l1_nba_jam_tournament_game_rom_uj18.uj18", 0x4eb73c26 }, { "l1_nba_jam_tournament_game_rom_ug23.ug23", 0x854f73bc }, { "l1_nba_jam_tournament_game_rom_uj23.uj23", 0xf8c30998 } };

static const rom_desc ht_dcs[4] = {
	{ "l1.0_nba_hangtime_u_2_music_spch.u2", 0x3f0b0d0a }, { "l1.0_nba_hangtime_u_3_music_spch.u3", 0xec1db988 },
	{ "l1.0_nba_hangtime_u_4_music_spch.u4", 0xc7f847a3 }, { "l1.0_nba_hangtime_u_5_music_spch.u5", 0xef19316a } };
static const struct { rom_desc r; uint32_t off; } ht_gfx[20] = {
	{ { "l1.0_nba_hangtime_u_133_image_rom.u133", 0x3163feed }, 0x0000000 }, { { "l1.0_nba_hangtime_u_132_image_rom.u132", 0x428eaf44 }, 0x0000001 },
	{ { "l1.0_nba_hangtime_u_131_image_rom.u131", 0x5f7c5111 }, 0x0000002 }, { { "l1.0_nba_hangtime_u_130_image_rom.u130", 0xc7c0c514 }, 0x0000003 },
	{ { "l1.0_nba_hangtime_u_129_image_rom.u129", 0xb3d0daa0 }, 0x0400000 }, { { "l1.0_nba_hangtime_u_128_image_rom.u128", 0x3704ee69 }, 0x0400001 },
	{ { "l1.0_nba_hangtime_u_127_image_rom.u127", 0x4ea64d5a }, 0x0400002 }, { { "l1.0_nba_hangtime_u_126_image_rom.u126", 0x0c5c19b7 }, 0x0400003 },
	{ { "l1.0_nba_hangtime_u_125_image_rom.u125", 0x46c43d67 }, 0x0800000 }, { { "l1.0_nba_hangtime_u_124_image_rom.u124", 0xed495156 }, 0x0800001 },
	{ { "l1.0_nba_hangtime_u_123_image_rom.u123", 0xb48aa5da }, 0x0800002 }, { { "l1.0_nba_hangtime_u_122_image_rom.u122", 0xb18cd181 }, 0x0800003 },
	{ { "l1.0_nba_hangtime_u_121_image_rom.u121", 0x5acb267a }, 0x0c00000 }, { { "l1.0_nba_hangtime_u_120_image_rom.u120", 0x28e05f86 }, 0x0c00001 },
	{ { "l1.0_nba_hangtime_u_119_image_rom.u119", 0xb4f604ea }, 0x0c00002 }, { { "l1.0_nba_hangtime_u_118_image_rom.u118", 0xa257b973 }, 0x0c00003 },
	{ { "l1.0_nba_hangtime_u_113_image_rom.u113", 0xd712a779 }, 0x1400000 }, { { "l1.0_nba_hangtime_u_112_image_rom.u112", 0x644e1bca }, 0x1400001 },
	{ { "l1.0_nba_hangtime_u_111_image_rom.u111", 0x10d3b768 }, 0x1400002 }, { { "l1.0_nba_hangtime_u_110_image_rom.u110", 0x8575aeb2 }, 0x1400003 } };


// NBA JAM T.E. Special Edition rev 5.02 (Asure): rom/l4_* and rom/ROM5.02 of the SE repository
static const rom_desc se_prog[2] = { { "l4_nba_jam_tournament_game_rom_uj12.uj12 (SE)", 0xbe473944 }, { "l4_nba_jam_tournament_game_rom_ug12.ug12 (SE)", 0x688cffc4 } };
static const rom_desc se_snd[3] = { { "l1_nba_jam_tournament_u3_sound_rom.u3", 0xd4551195 }, { "l1_nba_jam_tournament_u12_sound_rom.u12 (SE)", 0x7be1622b }, { "l1_nba_jam_tournament_u13_sound_rom.u13 (SE)", 0xf939bfcb } };
static const rom_desc se_gfx[16] = {
	{ "l1_nba_jam_special_game_rom_ug14.ug14", 0x04bb9f64 }, { "l1_nba_jam_special_game_rom_uj14.uj14", 0xb34b7af3 }, { "l1_nba_jam_special_game_rom_ug19.ug19", 0xa8f22fbb }, { "l1_nba_jam_special_game_rom_uj19.uj19", 0x8130a8a2 },
	{ "l1_nba_jam_special_game_rom_ug16.ug16", 0xc8da980e }, { "l1_nba_jam_special_game_rom_uj16.uj16", 0x205c5fb7 }, { "l1_nba_jam_special_game_rom_ug20.ug20", 0x9cd4f985 }, { "l1_nba_jam_special_game_rom_uj20.uj20", 0x7a47f364 },
	{ "l1_nba_jam_special_game_rom_ug17.ug17", 0x1b7ddbe9 }, { "l1_nba_jam_special_game_rom_uj17.uj17", 0xcb08465f }, { "l1_nba_jam_special_game_rom_ug22.ug22", 0x5427ca82 }, { "l1_nba_jam_special_game_rom_uj22.uj22", 0x569b1ae5 },
	{ "l1_nba_jam_special_game_rom_ug18.ug18", 0xa182457b }, { "l1_nba_jam_special_game_rom_uj18.uj18", 0xed6b08a5 }, { "l1_nba_jam_special_game_rom_ug23.ug23", 0x7755db95 }, { "l1_nba_jam_special_game_rom_uj23.uj23", 0xa659b604 } };
// NBA JAM T.E. rev 4.0 graphics as LOAD2 image files (ROMKIT of the T.E. repository)
static const rom_desc te_irw[4] = { { "ROMKIT/BB.IRW", 0xbc4487c4 }, { "ROMKIT/BB2.IRW", 0x7d49d40f }, { "ROMKIT/BB3.IRW", 0x33a4e464 }, { "ROMKIT/BBMUG.IRW", 0x1289e1a2 } };

// Wolf Unit program versions
struct prog_version { const char *label; rom_desc u54, u63; };
static const prog_version ht_versions[] = {
	{ "L1.3", { "l1.3_nba_hangtime_u_54_game_rom.u54 / ROMS/7M_13L.U54", 0xfd9ccca2 }, { "l1.3_nba_hangtime_u_63_game_rom.u63", 0x57de886f } },
	{ "L1.1", { "htime54.bin (L1.1)", 0xc2875d98 }, { "htime63.bin (L1.1)", 0x6f4728c3 } },
};
static const prog_version mht_versions[] = {
	{ "1.3", { "ROMS/7M_13M.U54 (nba-hangtime repo)", 0x3ee3a9f4 }, { "ROMS/7M_13M.U63", 0x42e6aeca } },
	{ "1.03", { "mhtu54_v103.bin (MAME nbamht)", 0x21b0d9e1 }, { "mhtu63_v103.bin", 0xc6fdbb97 } },
};

// WWF WrestleMania (MAME wwfmania): same Wolf-unit image layout as Hangtime, without u110-u113
static const prog_version wwf_versions[] = {
	{ "1.30", { "wwf_game_rom_l1.30.u54", 0xeeb7bf58 }, { "wwf_game_rom_l1.30.u63", 0x09759529 } },
	{ "1.20", { "wwf_game_rom_l1.20.u54 (MAME wwfmaniab)", 0x1b2dce48 }, { "wwf_game_rom_l1.20.u63", 0x1262f0bb } },
};
static const rom_desc wwf_dcs[4] = {
	{ "wwf_music-spch_l1.u2", 0xa9acb250 }, { "wwf_music-spch_l1.u3", 0x9442b6c9 },
	{ "wwf_music-spch_l1.u4", 0xcee78fac }, { "wwf_music-spch_l1.u5", 0x5b31fd40 } };
struct gfx_desc { rom_desc r; uint32_t off; };
static const gfx_desc wwf_gfx[16] = {
	{ { "wwf_image_rom_l1.u133", 0x5e1b1e3d }, 0x0000000 }, { { "wwf_image_rom_l1.u132", 0x5943b3b2 }, 0x0000001 },
	{ { "wwf_image_rom_l1.u131", 0x0815db22 }, 0x0000002 }, { { "wwf_image_rom_l1.u130", 0x9ee9a145 }, 0x0000003 },
	{ { "wwf_image_rom_l1.u129", 0xc644c2f4 }, 0x0400000 }, { { "wwf_image_rom_l1.u128", 0xfcda4e9a }, 0x0400001 },
	{ { "wwf_image_rom_l1.u127", 0x45be7428 }, 0x0400002 }, { { "wwf_image_rom_l1.u126", 0xeaa276a8 }, 0x0400003 },
	{ { "wwf_image_rom_l1.u125", 0xa19ebeed }, 0x0800000 }, { { "wwf_image_rom_l1.u124", 0xdc7d3dbb }, 0x0800001 },
	{ { "wwf_image_rom_l1.u123", 0xe0ade56f }, 0x0800002 }, { { "wwf_image_rom_l1.u122", 0x2800c78d }, 0x0800003 },
	{ { "wwf_image_rom_l1.u121", 0xa28ffcba }, 0x0c00000 }, { { "wwf_image_rom_l1.u120", 0x3a05d371 }, 0x0c00001 },
	{ { "wwf_image_rom_l1.u119", 0x97ffa659 }, 0x0c00002 }, { { "wwf_image_rom_l1.u118", 0x46668e97 }, 0x0c00003 } };

// ---------------------------------------------------------------------------
game_catalog::game_catalog(const std::string &base_dir, const std::string &extra_rom_dir) : m_base(base_dir), m_extra(extra_rom_dir) {}

rom_pool &game_catalog::pool()
{
	if (!m_pool_scanned)
	{
		m_pool.add_tree(path_join(m_base, "roms"));
		if (!m_extra.empty()) m_pool.add_tree(m_extra);
		m_pool_scanned = true;
	}
	return m_pool;
}

std::string game_catalog::data_dir(const game_info &g) const
{
	return path_join(path_join(m_base, "data"), g.id);
}

bool game_catalog::uses_data_dir(const game_info &g) const
{
	std::string d = data_dir(g);
	return file_exists(path_join(d, "program.bin")) && file_exists(path_join(d, "gfx.bin"));
}

// CRC-only lookups: names such as BB.IRW exist in several repositories with other contents
static bool have(rom_pool &p, const rom_desc &d) { return p.has("", d.crc); }
static bool have_all(rom_pool &p, const rom_desc *d, int n)
{
	for (int i = 0; i < n; i++)
		if (!have(p, d[i])) return false;
	return true;
}
static bool load_desc(rom_pool &p, const rom_desc &d, std::vector<u8> &out, std::string &err)
{
	if (!p.get("", d.crc, out)) { err = std::string(tr("no se encuentra ", "missing ")) + d.name; return false; }
	return true;
}
template <size_t N>
static const prog_version *find_version(rom_pool &p, const prog_version (&v)[N])
{
	for (auto &x : v)
		if (have(p, x.u54) && have(p, x.u63)) return &x;
	return nullptr;
}

static bool wolf_gfx_ok(rom_pool &p)
{
	for (auto &x : ht_gfx) if (!have(p, x.r)) return false;
	return true;
}
static bool wwf_gfx_ok(rom_pool &p)
{
	for (auto &x : wwf_gfx) if (!have(p, x.r)) return false;
	return true;
}

static bool is_wwf(const std::string &id) { return id == "wwfmania" || id == "wwfmaniaw"; }
static bool is_wolf(const std::string &id) { return id == "nbahangt" || id == "nbamht" || is_wwf(id); }
static const prog_version *wolf_version(rom_pool &p, const std::string &id)
{
	if (id == "nbahangt") return find_version(p, ht_versions);
	if (id == "wwfmania") return find_version(p, wwf_versions);
	if (id == "wwfmaniaw") return have(p, wwf_versions[0].u54) && have(p, wwf_versions[0].u63) ? &wwf_versions[0] : nullptr;
	return find_version(p, mht_versions);
}

// WWF WrestleMania widescreen: rev 1.30 rebuilt from source with tools/wwf/build_wwf.sh
// --widescreen (edits and reasons: tools/wwf/widescreen.py). The game draws a 640 x 302
// screen (120 more pixels each side, 48 more lines at the top) into the bigger video RAM that
// wunit emulates for it: page padding, screen window, page positions, DMA windows, page erase,
// camera height and getup meter positions. All are constants, so the code keeps its layout;
// these are all the bytes that build changes. The graphics are unchanged.
// { offset in the interleaved program (u54 = even, u63 = odd bytes), rev 1.30, widescreen }
static const struct { u32 off; u8 from, to; } wwf_wide_patch[] = {
	{ 0x00274, 0x38, 0x78 },   // FF8013A0 DISPLAY.ASM:802
	{ 0x00277, 0x01, 0x02 },   // FF8013B0 DISPLAY.ASM:802
	{ 0x0027b, 0x01, 0x02 },   // FF8013D0 DISPLAY.ASM:803
	{ 0x0027c, 0xfd, 0x2d },   // FF8013E0 DISPLAY.ASM:803
	{ 0x0027d, 0x01, 0x03 },   // FF8013E0 DISPLAY.ASM:803
	{ 0x00288, 0x38, 0x78 },   // FF801440 DISPLAY.ASM:807
	{ 0x0028e, 0xfd, 0x2d },   // FF801470 DISPLAY.ASM:808
	{ 0x0028f, 0x00, 0x01 },   // FF801470 DISPLAY.ASM:808
	{ 0x0029a, 0x38, 0x78 },   // FF8014D0 DISPLAY.ASM:812
	{ 0x0029d, 0x01, 0x02 },   // FF8014E0 DISPLAY.ASM:812
	{ 0x002a1, 0x01, 0x02 },   // FF801500 DISPLAY.ASM:813
	{ 0x002a2, 0xfd, 0x2d },   // FF801510 DISPLAY.ASM:813
	{ 0x002a3, 0x01, 0x03 },   // FF801510 DISPLAY.ASM:813
	{ 0x002ac, 0x70, 0x00 },   // FF801560 DISPLAY.ASM:817
	{ 0x002ad, 0xaf, 0x7b },   // FF801560 DISPLAY.ASM:817
	{ 0x002ae, 0x04, 0x2a },   // FF801570 DISPLAY.ASM:817
	{ 0x00510, 0xff, 0x7f },   // FF802880 DISPLAY.ASM:1355
	{ 0x00511, 0x01, 0x02 },   // FF802880 DISPLAY.ASM:1355
	{ 0x00526, 0xfd, 0x2d },   // FF802930 DISPLAY.ASM:1359
	{ 0x00527, 0x01, 0x03 },   // FF802930 DISPLAY.ASM:1359
	{ 0x00598, 0xff, 0x7f },   // FF802CC0 DISPLAY.ASM:1395
	{ 0x00599, 0x01, 0x02 },   // FF802CC0 DISPLAY.ASM:1395
	{ 0x005ae, 0xfd, 0x2d },   // FF802D70 DISPLAY.ASM:1399
	{ 0x005af, 0x01, 0x03 },   // FF802D70 DISPLAY.ASM:1399
	{ 0x00640, 0xe0, 0x68 },   // FF803200 DISPLAY.ASM:1444
	{ 0x0064c, 0xb0, 0x28 },   // FF803260 DISPLAY.ASM:1446
	{ 0x0064d, 0x01, 0x02 },   // FF803260 DISPLAY.ASM:1446
	{ 0x0064e, 0xfe, 0x2e },   // FF803270 DISPLAY.ASM:1446
	{ 0x0064f, 0x00, 0x01 },   // FF803270 DISPLAY.ASM:1446
	{ 0x00664, 0x30, 0x00 },   // FF803320 DISPLAY.ASM:1452
	{ 0x00665, 0x02, 0x00 },   // FF803320 DISPLAY.ASM:1452
	{ 0x00666, 0x00, 0x20 },   // FF803330 DISPLAY.ASM:1452
	{ 0x00670, 0x5e, 0xbc },   // FF803380 DISPLAY.ASM:1454
	{ 0x00671, 0x01, 0x02 },   // FF803380 DISPLAY.ASM:1454
	{ 0x00d91, 0x01, 0x03 },   // FF806C80 DISPLAY.ASM:2563
	{ 0x00e1d, 0x03, 0x05 },   // FF8070E0 DISPLAY.ASM:2652
	{ 0x00e85, 0x03, 0x05 },   // FF807420 DISPLAY.ASM:2713
	{ 0x00f0d, 0x08, 0x0a },   // FF807860 DISPLAY.ASM:2783
	{ 0x016c4, 0x10, 0x20 },   // FF80B620 MAIN.ASM:658
	{ 0x01722, 0x7f, 0x97 },   // FF80B910 MAIN.ASM:706
	{ 0x0d328, 0xe5, 0xb5 },   // FF869940 WRESTLE.ASM:6694
	{ 0x0d33a, 0xe9, 0xb9 },   // FF8699D0 WRESTLE.ASM:6698
	{ 0x0daa8, 0xdd, 0x55 },   // FF86D540 WRESTLE2.ASM:1016
	{ 0x0daa9, 0x00, 0x01 },   // FF86D540 WRESTLE2.ASM:1016
	{ 0x0db10, 0xdd, 0x55 },   // FF86D880 WRESTLE2.ASM:1058
	{ 0x0db11, 0x00, 0x01 },   // FF86D880 WRESTLE2.ASM:1058
	{ 0x0db7a, 0xad, 0x25 },   // FF86DBD0 WRESTLE2.ASM:1103
	{ 0x0db7b, 0x00, 0x01 },   // FF86DBD0 WRESTLE2.ASM:1103
	{ 0x0e1c2, 0x27, 0xf7 },   // FF870E10 WRESTLE2.ASM:2116
	{ 0x0e1c3, 0xff, 0xfe },   // FF870E10 WRESTLE2.ASM:2116
	{ 0x0e228, 0x68, 0x98 },   // FF871140 WRESTLE2.ASM:2164
	{ 0x1e29e, 0xb0, 0x28 },   // FF8F14F0 ATTRACT.ASM:288
	{ 0x1e29f, 0x01, 0x02 },   // FF8F14F0 ATTRACT.ASM:288
	{ 0x1e2a0, 0xfe, 0x2e },   // FF8F1500 ATTRACT.ASM:288
	{ 0x1e2a1, 0x00, 0x01 },   // FF8F1500 ATTRACT.ASM:288
	{ 0x1ec7a, 0xb0, 0x28 },   // FF8F63D0 ATTRACT.ASM:1106
	{ 0x1ec7b, 0x01, 0x02 },   // FF8F63D0 ATTRACT.ASM:1106
	{ 0x1ec7c, 0xfe, 0x2e },   // FF8F63E0 ATTRACT.ASM:1106
	{ 0x1ec7d, 0x00, 0x01 },   // FF8F63E0 ATTRACT.ASM:1106
	{ 0x1f94a, 0xb0, 0x28 },   // FF8FCA50 ATTRACT.ASM:1687
	{ 0x1f94b, 0x01, 0x02 },   // FF8FCA50 ATTRACT.ASM:1687
	{ 0x1f94c, 0xfe, 0x2e },   // FF8FCA60 ATTRACT.ASM:1687
	{ 0x1f94d, 0x00, 0x01 },   // FF8FCA60 ATTRACT.ASM:1687
	{ 0x1fb16, 0xb0, 0x28 },   // FF8FD8B0 ATTRACT.ASM:1859
	{ 0x1fb17, 0x01, 0x02 },   // FF8FD8B0 ATTRACT.ASM:1859
	{ 0x1fb18, 0xfe, 0x2e },   // FF8FD8C0 ATTRACT.ASM:1859
	{ 0x1fb19, 0x00, 0x01 },   // FF8FD8C0 ATTRACT.ASM:1859
	{ 0x20d58, 0xb0, 0x28 },   // FF906AC0 ATTRACT.ASM:3325
	{ 0x20d59, 0x01, 0x02 },   // FF906AC0 ATTRACT.ASM:3325
	{ 0x20d5a, 0xfe, 0x2e },   // FF906AD0 ATTRACT.ASM:3325
	{ 0x20d5b, 0x00, 0x01 },   // FF906AD0 ATTRACT.ASM:3325
	{ 0x20dd6, 0xb0, 0x28 },   // FF906EB0 ATTRACT.ASM:3404
	{ 0x20dd7, 0x01, 0x02 },   // FF906EB0 ATTRACT.ASM:3404
	{ 0x20dd8, 0xfe, 0x2e },   // FF906EC0 ATTRACT.ASM:3404
	{ 0x20dd9, 0x00, 0x01 },   // FF906EC0 ATTRACT.ASM:3404
	{ 0x21a82, 0xb0, 0x28 },   // FF90D410 ATTRACT.ASM:3864
	{ 0x21a83, 0x01, 0x02 },   // FF90D410 ATTRACT.ASM:3864
	{ 0x21a84, 0xfe, 0x2e },   // FF90D420 ATTRACT.ASM:3864
	{ 0x21a85, 0x00, 0x01 },   // FF90D420 ATTRACT.ASM:3864
	{ 0x24a0a, 0xb0, 0x28 },   // FF925050 AUDIT.ASM:1016
	{ 0x24a0b, 0x01, 0x02 },   // FF925050 AUDIT.ASM:1016
	{ 0x24a0c, 0xfe, 0x2e },   // FF925060 AUDIT.ASM:1016
	{ 0x24a0d, 0x00, 0x01 },   // FF925060 AUDIT.ASM:1016
	{ 0x388b2, 0xb0, 0x28 },   // FF9C4590 SCREEN.ASM:106
	{ 0x388b3, 0x01, 0x02 },   // FF9C4590 SCREEN.ASM:106
	{ 0x388b4, 0xfe, 0x2e },   // FF9C45A0 SCREEN.ASM:106
	{ 0x388b5, 0x00, 0x01 },   // FF9C45A0 SCREEN.ASM:106
	{ 0x388d2, 0xb0, 0x28 },   // FF9C4690 SCREEN.ASM:115
	{ 0x388d3, 0x01, 0x02 },   // FF9C4690 SCREEN.ASM:115
	{ 0x388d4, 0xfe, 0x2e },   // FF9C46A0 SCREEN.ASM:115
	{ 0x388d5, 0x00, 0x01 },   // FF9C46A0 SCREEN.ASM:115
	{ 0x3ad38, 0xb0, 0x28 },   // FF9D69C0 PROGRESS.ASM:2617
	{ 0x3ad39, 0x01, 0x02 },   // FF9D69C0 PROGRESS.ASM:2617
	{ 0x3ad3a, 0xfe, 0x2e },   // FF9D69D0 PROGRESS.ASM:2617
	{ 0x3ad3b, 0x00, 0x01 },   // FF9D69D0 PROGRESS.ASM:2617
};
// True if program is now the widescreen program (patched from rev 1.30, or already built
// with build_wwf.sh --widescreen); false for any other program, which is left alone.
static bool wwf_make_wide(std::vector<u8> &program)
{
	bool orig = true, wide = true;
	for (auto &x : wwf_wide_patch)
	{
		if (x.off >= program.size()) return false;
		orig = orig && program[x.off] == x.from;
		wide = wide && program[x.off] == x.to;
	}
	if (!orig && !wide) return false;
	for (auto &x : wwf_wide_patch) program[x.off] = x.to;
	return true;
}

bool game_catalog::available(const game_info &g, std::string &why)
{
	if (from_roms(g, why)) return true;
	return uses_data_dir(g);           // own build from the sources (tools/build_roms.sh)
}

bool game_catalog::from_roms(const game_info &g, std::string &why)
{
	std::string id = g.id;
	rom_pool &p = pool();
	if (id == "nbajam")
	{
		if (have_all(p, nbajam_prog, 2) && have_all(p, nbajam_gfx, 16) && have_all(p, nbajam_snd, 3)) return true;
		why = tr("Copia el romset MAME nbajam.zip en roms/ (o en la carpeta de ROMs extra). Este juego no tiene codigo fuente "
		         "publicado, asi que no se puede crear en data/: siempre necesita su romset.",
		         "Copy the MAME romset nbajam.zip to roms/ (or to the extra ROM folder). This game's source code was never "
		         "published, so it cannot be built into data/: it always needs its romset.");
		return false;
	}
	if (id == "nbajamte")
	{
		bool prog = have_all(p, te_prog, 2), gfx = have_all(p, te_gfx, 16) || have_all(p, te_irw, 4);
		bool snd = have_all(p, te_snd, 3) || have_all(p, se_snd, 3);
		if (prog && gfx && snd) return true;
		why = prog && gfx ? tr("Faltan las ROMs de sonido: copia nbajamte.zip (MAME) en roms/", "Sound ROMs missing: copy nbajamte.zip (MAME) to roms/")
		                  : tr("Copia nbajamte.zip (MAME) o el ZIP del repositorio nba-jam-tournament-edition en roms/",
		                       "Copy nbajamte.zip (MAME) or the ZIP of the nba-jam-tournament-edition repository to roms/");
		return false;
	}
	if (id == "nbajamse")
	{
		if (have_all(p, se_prog, 2) && have_all(p, se_gfx, 16) && have_all(p, se_snd, 3)) return true;
		why = tr("Copia el ZIP del repositorio nba-jam-tournament-edition-SE (Asure) en roms/",
		         "Copy the ZIP of the nba-jam-tournament-edition-SE repository (Asure) to roms/");
		return false;
	}
	bool ht = id == "nbahangt";
	if (ht || id == "nbamht")
	{
		const prog_version *v = ht ? find_version(p, ht_versions) : find_version(p, mht_versions);
		bool rest = wolf_gfx_ok(p) && have_all(p, ht_dcs, 4);
		if (v && rest) return true;
		if (!v)
			why = ht ? tr("Copia el romset MAME nbahangt.zip en roms/", "Copy the MAME romset nbahangt.zip to roms/")
			         : tr("Copia el ZIP del repositorio nba-hangtime (ROMS/7M_13M) o nbamht.zip (MAME) en roms/",
			              "Copy the ZIP of the nba-hangtime repository (ROMS/7M_13M) or nbamht.zip (MAME) to roms/");
		else
			why = tr("Faltan graficos/sonido: copia nbahangt.zip (MAME) en roms/", "Graphics/sound missing: copy nbahangt.zip (MAME) to roms/");
		return false;
	}
	if (is_wwf(id))
	{
		const prog_version *v = wolf_version(p, id);
		if (v && wwf_gfx_ok(p) && have_all(p, wwf_dcs, 4)) return true;
		if (id == "wwfmaniaw" && find_version(p, wwf_versions))
		{
			why = tr("El modo panoramico necesita el programa rev 1.30 (wwf_game_rom_l1.30.u54 / u63 de wwfmania.zip)",
			         "Widescreen needs the rev 1.30 program (wwf_game_rom_l1.30.u54 / u63 of wwfmania.zip)");
			return false;
		}
		why = tr("Copia el romset MAME wwfmania.zip en roms/ (o compila el juego desde el codigo fuente en data/wwfmania/; "
		         "la musica y las voces siempre salen de wwf_music-spch_l1.u2-u5)",
		         "Copy the MAME romset wwfmania.zip to roms/ (or build the game from its source code into data/wwfmania/; "
		         "music and speech always come from wwf_music-spch_l1.u2-u5)");
		return false;
	}
	why = tr("juego desconocido", "unknown game");
	return false;
}

static void interleave(const std::vector<u8> &lo, const std::vector<u8> &hi, std::vector<u8> &out)
{
	out.assign(0x100000, 0xff);
	for (size_t i = 0; i < 0x80000 && i < lo.size() && i < hi.size(); i++) { out[i * 2] = lo[i]; out[i * 2 + 1] = hi[i]; }
}

static bool load_tunit_lanes(rom_pool &p, const rom_desc *gfx, std::vector<u8> &out, std::string &err)
{
	std::vector<u8> d;
	out.assign(0xc00000, 0);
	for (int b = 0; b < 4; b++)
		for (int l = 0; l < 4; l++)
		{
			if (!load_desc(p, gfx[b * 4 + l], d, err)) return false;
			for (size_t k = 0; k < 0x80000 && k < d.size(); k++) out[b * 0x200000 + k * 4 + l] = d[k];
		}
	return true;
}

// LOAD2 .IRW files: records of { header (bit address at 0x2c, byte length at 0x30), data at 0x44 }
static bool load_tunit_irw(rom_pool &p, const rom_desc *irw, int n, std::vector<u8> &out, std::string &err)
{
	out.assign(0xc00000, 0);
	std::vector<u8> d;
	for (int i = 0; i < n; i++)
	{
		if (!load_desc(p, irw[i], d, err)) return false;
		size_t pos = 0;
		while (pos + 0x44 <= d.size())
		{
			u32 addr, len;
			std::memcpy(&addr, &d[pos + 0x2c], 4);
			std::memcpy(&len, &d[pos + 0x30], 4);
			size_t off = (addr - 0x2000000u) / 8;
			if (addr < 0x2000000u || pos + 0x44 + len > d.size() || off + len > out.size()) { err = std::string(tr("fichero IRW no valido: ", "bad IRW file: ")) + irw[i].name; return false; }
			std::memcpy(&out[off], &d[pos + 0x44], len);
			pos += 0x44 + len;
		}
	}
	return true;
}

static bool load_snd(rom_pool &p, const rom_desc *snd, tunit_roms &r, std::string &err)
{
	if (!load_desc(p, snd[0], r.snd_u3, err) || !load_desc(p, snd[1], r.snd_u12, err) || !load_desc(p, snd[2], r.snd_u13, err)) return false;
	r.snd_u3.resize(0x20000, 0xff); r.snd_u12.resize(0x80000, 0); r.snd_u13.resize(0x80000, 0);
	return true;
}

static void load_dcs_words(rom_pool &p, std::vector<u16> &dcs, const rom_desc *tbl = ht_dcs)
{
	dcs.assign(0x400000, 0xff);
	std::vector<u8> d;
	for (int k = 0; k < 4; k++)
		if (p.get("", tbl[k].crc, d))
			for (size_t j = 0; j < d.size() && j < 0x100000; j++) dcs[k * 0x100000 + j] = d[j];
}

template <class T, size_t N>
static bool load_wolf_gfx_tbl(rom_pool &p, const T (&tbl)[N], std::vector<u8> &gfx, std::string &err)
{
	std::vector<u8> d;
	gfx.assign(0x2000000, 0);
	for (auto &x : tbl)
	{
		if (!load_desc(p, x.r, d, err)) return false;
		u32 base = x.off & ~3u, lane = x.off & 3u;
		for (size_t k = 0; k < d.size() && k < 0x100000; k++) gfx[base + k * 4 + lane] = d[k];
	}
	return true;
}
static bool load_wolf_gfx(rom_pool &p, const std::string &id, std::vector<u8> &gfx, std::string &err)
{
	return is_wwf(id) ? load_wolf_gfx_tbl(p, wwf_gfx, gfx, err) : load_wolf_gfx_tbl(p, ht_gfx, gfx, err);
}

std::unique_ptr<arcade_machine> game_catalog::create(const game_info &g, std::string &err)
{
	std::string id = g.id;
	rom_pool &p = pool();
	bool wolf = is_wolf(id);
	bool wwf = is_wwf(id), wide = id == "wwfmaniaw";
	std::string why;
	if (!from_roms(g, why))
	{
		if (!uses_data_dir(g)) { err = why; return nullptr; }
		// own build from the sources (tools/build_roms.sh)
		std::string d = data_dir(g);
		std::vector<u8> prog, gfx;
		if (!read_whole_file(path_join(d, "program.bin"), prog) || !read_whole_file(path_join(d, "gfx.bin"), gfx))
		{
			err = tr("no se pueden leer los ficheros de ", "cannot read the files in ") + d;
			return nullptr;
		}
		if (wolf)
		{
			wunit_roms r;
			r.program = std::move(prog);
			r.gfx = std::move(gfx);
			if (wide && !wwf_make_wide(r.program)) { err = tr("data/: no es el programa WWF rev 1.30", "data/: not the WWF rev 1.30 program"); return nullptr; }
			load_dcs_words(p, r.dcs, wwf ? wwf_dcs : ht_dcs);     // music/speech ROMs are not part of the source release
			return std::make_unique<wunit_machine>(std::move(r), 528, wwf, wide);
		}
		tunit_roms r;
		r.program = std::move(prog);
		r.gfx = std::move(gfx);
		std::string sd = path_join(d, "sound");
		const rom_desc *snd = id == "nbajamse" ? se_snd : id == "nbajam" ? nbajam_snd : te_snd;
		if (!have_all(p, snd, 3) && id == "nbajamte") snd = se_snd;
		if (have_all(p, snd, 3)) { if (!load_snd(p, snd, r, err)) return nullptr; }
		else if (!read_whole_file(path_join(sd, "u3.bin"), r.snd_u3) || !read_whole_file(path_join(sd, "u12.bin"), r.snd_u12) ||
			!read_whole_file(path_join(sd, "u13.bin"), r.snd_u13))
		{
			err = tr("faltan las ROMs de sonido en ", "sound ROMs missing in ") + sd;
			return nullptr;
		}
		r.snd_u3.resize(0x20000, 0xff); r.snd_u12.resize(0x80000, 0); r.snd_u13.resize(0x80000, 0);
		return std::make_unique<tunit_machine>(std::move(r), id == "nbajam" ? tunit_protection::nbajam : tunit_protection::nbajamte);
	}
	std::vector<u8> lo, hi;
	if (id == "nbajam" || id == "nbajamte" || id == "nbajamse")
	{
		tunit_roms r;
		const rom_desc *prog = id == "nbajam" ? nbajam_prog : id == "nbajamte" ? te_prog : se_prog;
		if (!load_desc(p, prog[0], lo, err) || !load_desc(p, prog[1], hi, err)) return nullptr;
		interleave(lo, hi, r.program);
		if (id == "nbajam") { if (!load_tunit_lanes(p, nbajam_gfx, r.gfx, err)) return nullptr; }
		else if (id == "nbajamse") { if (!load_tunit_lanes(p, se_gfx, r.gfx, err)) return nullptr; }
		else if (have_all(p, te_gfx, 16)) { if (!load_tunit_lanes(p, te_gfx, r.gfx, err)) return nullptr; }
		else if (!load_tunit_irw(p, te_irw, 4, r.gfx, err)) return nullptr;
		const rom_desc *snd = id == "nbajam" ? nbajam_snd : id == "nbajamse" ? se_snd : have_all(p, te_snd, 3) ? te_snd : se_snd;
		if (!load_snd(p, snd, r, err)) return nullptr;
		return std::make_unique<tunit_machine>(std::move(r), id == "nbajam" ? tunit_protection::nbajam : tunit_protection::nbajamte);
	}
	if (wolf)
	{
		const prog_version *v = wolf_version(p, id);
		wunit_roms r;
		if (!v) { err = why; return nullptr; }
		if (!load_desc(p, v->u54, lo, err) || !load_desc(p, v->u63, hi, err)) return nullptr;
		interleave(lo, hi, r.program);
		if (wide && !wwf_make_wide(r.program)) { err = "WWF widescreen: unexpected program bytes"; return nullptr; }
		if (!load_wolf_gfx(p, id, r.gfx, err)) return nullptr;
		load_dcs_words(p, r.dcs, wwf ? wwf_dcs : ht_dcs);
		return std::make_unique<wunit_machine>(std::move(r), 528, wwf, wide);
	}
	err = tr("juego desconocido", "unknown game");
	return nullptr;
}

// the main CPU program as create() loads it (the static recompiler reads it from here)
bool game_catalog::program_image(const game_info &g, std::vector<u8> &out, std::string &err)
{
	std::string id = g.id, why;
	rom_pool &p = pool();
	if (!from_roms(g, why))
	{
		if (!uses_data_dir(g)) { err = why; return false; }
		if (!read_whole_file(path_join(data_dir(g), "program.bin"), out)) { err = "data/" + id + "/program.bin"; return false; }
		out.resize(0x100000, 0xff);
		if (id == "wwfmaniaw" && !wwf_make_wide(out)) { err = "data/wwfmaniaw: not the WWF rev 1.30 program"; return false; }
		return true;
	}
	std::vector<u8> lo, hi;
	if (id == "nbajam" || id == "nbajamte" || id == "nbajamse")
	{
		const rom_desc *prog = id == "nbajam" ? nbajam_prog : id == "nbajamte" ? te_prog : se_prog;
		if (!load_desc(p, prog[0], lo, err) || !load_desc(p, prog[1], hi, err)) return false;
	}
	else
	{
		const prog_version *v = wolf_version(p, id);
		if (!v || !load_desc(p, v->u54, lo, err) || !load_desc(p, v->u63, hi, err)) return false;
	}
	interleave(lo, hi, out);
	if (id == "wwfmaniaw" && !wwf_make_wide(out)) { err = "WWF widescreen: unexpected program bytes"; return false; }
	return true;
}

std::string game_catalog::version_label(const game_info &g)
{
	std::string id = g.id, why;
	if (id == "nbajam") return "3.01";
	if (id == "nbajamte") return "4.0";
	if (id == "nbajamse") return "5.02";
	rom_pool &p = pool();
	if (from_roms(g, why))
	{
		const prog_version *v = wolf_version(p, id);
		return v ? v->label : "";
	}
	if (!uses_data_dir(g)) return "";
	return id == "nbahangt" ? "L1.3" : is_wwf(id) ? "1.30" : "1.3";
}
