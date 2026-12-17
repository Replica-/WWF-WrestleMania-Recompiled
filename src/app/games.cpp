// games.cpp - WWF WrestleMania: the game list (original and widescreen), where the ROM data
// comes from, and construction of the emulated board.
#include "games.h"
#include "lang.h"
#include "wunit.h"

#include <cstring>

const std::vector<game_info> &game_list()
{
	// the widescreen game first: the program starts it when the ROMs are there
	static const std::vector<game_info> list = {
		{ "wwfmaniaw", "WWF WrestleMania Widescreen", "1995 - rev 1.30, combates en pantalla ancha", "1995 - rev 1.30, widescreen matches",    "Wolf Unit", true },
		{ "wwfmania",  "WWF WrestleMania",            "1995 - rev 1.30 (fuente = ROM) o 1.20",       "1995 - rev 1.30 (source = ROM) or 1.20", "Wolf Unit", true },
	};
	return list;
}

// ---------------------------------------------------------------------------
// ROM descriptions: the MAME romset wwfmania (names / CRCs from MAME midwunit.cpp). Files
// are matched by CRC32 only, so any file name, folder or ZIP works.
// ---------------------------------------------------------------------------
struct rom_desc { const char *name; uint32_t crc; };

// program versions
struct prog_version { const char *label; rom_desc u54, u63; };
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

// CRC-only lookups: any file name works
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

static bool wwf_gfx_ok(rom_pool &p)
{
	for (auto &x : wwf_gfx) if (!have(p, x.r)) return false;
	return true;
}

static bool is_wwf(const std::string &id) { return id == "wwfmania" || id == "wwfmaniaw"; }
// program the game uses: any known version for the original, rev 1.30 for widescreen
static const prog_version *wwf_version(rom_pool &p, const std::string &id)
{
	if (id == "wwfmaniaw") return have(p, wwf_versions[0].u54) && have(p, wwf_versions[0].u63) ? &wwf_versions[0] : nullptr;
	return find_version(p, wwf_versions);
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
	{ 0x0d328, 0xe5, 0xdb },   // FF869940 WRESTLE.ASM:6694
	{ 0x0d33a, 0xe9, 0xdf },   // FF8699D0 WRESTLE.ASM:6698
	{ 0x0daa8, 0xdd, 0x55 },   // FF86D540 WRESTLE2.ASM:1016
	{ 0x0daa9, 0x00, 0x01 },   // FF86D540 WRESTLE2.ASM:1016
	{ 0x0db10, 0xdd, 0x55 },   // FF86D880 WRESTLE2.ASM:1058
	{ 0x0db11, 0x00, 0x01 },   // FF86D880 WRESTLE2.ASM:1058
	{ 0x0db7a, 0xad, 0xf5 },   // FF86DBD0 WRESTLE2.ASM:1103 (getup meter on screen: 173+120-48)
	{ 0x0db7b, 0x00, 0x00 },   // FF86DBD0 WRESTLE2.ASM:1103
	{ 0x0e1c2, 0x27, 0x1d },   // FF870E10 WRESTLE2.ASM:2116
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
	{ 0x2a136, 0x38, 0x78 },   // FF9509B0 DIAG.ASM:4008
	{ 0x2a14c, 0x38, 0x78 },   // FF950A60 DIAG.ASM:4033
	{ 0x2a192, 0xc7, 0x87 },   // FF950C90 DIAG.ASM:4058
	{ 0x2a198, 0x38, 0x78 },   // FF950CC0 DIAG.ASM:4075
	{ 0x2a1d2, 0x38, 0x78 },   // FF950E90 DIAG.ASM:4123
	{ 0x2a1d6, 0x38, 0x78 },   // FF950EB0 DIAG.ASM:4124
	{ 0x2a270, 0x38, 0x78 },   // FF951380 DIAG.ASM:4211
	{ 0x2a320, 0x38, 0x78 },   // FF951900 DIAG.ASM:4324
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
	// older widescreen builds parked the getup meters at the very edges (173+120 = 0x125),
	// where a Steam Deck's fill crop hides them: they count as widescreen and get the new value
	auto old_wide = [](u32 off, u8 v) { return (off == 0x0db7a && v == 0x25) || (off == 0x0db7b && v == 0x01); };
	bool orig = true, wide = true;
	for (auto &x : wwf_wide_patch)
	{
		if (x.off >= program.size()) return false;
		orig = orig && program[x.off] == x.from;
		wide = wide && (program[x.off] == x.to || old_wide(x.off, program[x.off]));
	}
	if (!orig && !wide) return false;
	for (auto &x : wwf_wide_patch) program[x.off] = x.to;
	return true;
}

bool game_catalog::available(const game_info &g, std::string &why)
{
	if (from_roms(g, why)) return true;
	return uses_data_dir(g);           // own build from the sources (tools/wwf/build_wwf.sh --data)
}

bool game_catalog::from_roms(const game_info &g, std::string &why)
{
	std::string id = g.id;
	rom_pool &p = pool();
	if (!is_wwf(id)) { why = tr("juego desconocido", "unknown game"); return false; }
	const prog_version *v = wwf_version(p, id);
	if (v && wwf_gfx_ok(p) && have_all(p, wwf_dcs, 4)) return true;
	if (id == "wwfmaniaw" && find_version(p, wwf_versions))
	{
		why = tr("El modo panoramico necesita el programa rev 1.30 (wwf_game_rom_l1.30.u54 / u63 de wwfmania.zip)",
		         "Widescreen needs the rev 1.30 program (wwf_game_rom_l1.30.u54 / u63 of wwfmania.zip)");
		return false;
	}
	why = tr("Copia el romset de MAME wwfmania.zip en roms/, tal cual.", "Copy the MAME romset wwfmania.zip to roms/, as it is.");
	return false;
}

static void interleave(const std::vector<u8> &lo, const std::vector<u8> &hi, std::vector<u8> &out)
{
	out.assign(0x100000, 0xff);
	for (size_t i = 0; i < 0x80000 && i < lo.size() && i < hi.size(); i++) { out[i * 2] = lo[i]; out[i * 2 + 1] = hi[i]; }
}

static void load_dcs_words(rom_pool &p, std::vector<u16> &dcs)
{
	dcs.assign(0x400000, 0xff);
	std::vector<u8> d;
	for (int k = 0; k < 4; k++)
		if (p.get("", wwf_dcs[k].crc, d))
			for (size_t j = 0; j < d.size() && j < 0x100000; j++) dcs[k * 0x100000 + j] = d[j];
}

static bool load_wwf_gfx(rom_pool &p, std::vector<u8> &gfx, std::string &err)
{
	std::vector<u8> d;
	gfx.assign(0x2000000, 0);
	for (auto &x : wwf_gfx)
	{
		if (!load_desc(p, x.r, d, err)) return false;
		u32 base = x.off & ~3u, lane = x.off & 3u;
		for (size_t k = 0; k < d.size() && k < 0x100000; k++) gfx[base + k * 4 + lane] = d[k];
	}
	return true;
}

std::unique_ptr<arcade_machine> game_catalog::create(const game_info &g, std::string &err)
{
	std::string id = g.id;
	rom_pool &p = pool();
	bool wide = id == "wwfmaniaw";
	std::string why;
	wunit_roms r;
	if (!from_roms(g, why))
	{
		if (!uses_data_dir(g)) { err = why; return nullptr; }
		// own build from the sources (tools/wwf/build_wwf.sh --data)
		std::string d = data_dir(g);
		if (!read_whole_file(path_join(d, "program.bin"), r.program) || !read_whole_file(path_join(d, "gfx.bin"), r.gfx))
		{
			err = tr("no se pueden leer los ficheros de ", "cannot read the files in ") + d;
			return nullptr;
		}
		if (wide && !wwf_make_wide(r.program)) { err = tr("data/: no es el programa WWF rev 1.30", "data/: not the WWF rev 1.30 program"); return nullptr; }
		load_dcs_words(p, r.dcs);     // music/speech ROMs are not part of the source release
		return std::make_unique<wunit_machine>(std::move(r), wide);
	}
	std::vector<u8> lo, hi;
	const prog_version *v = wwf_version(p, id);
	if (!v) { err = why; return nullptr; }
	if (!load_desc(p, v->u54, lo, err) || !load_desc(p, v->u63, hi, err)) return nullptr;
	interleave(lo, hi, r.program);
	if (wide && !wwf_make_wide(r.program)) { err = "WWF widescreen: unexpected program bytes"; return nullptr; }
	if (!load_wwf_gfx(p, r.gfx, err)) return nullptr;
	load_dcs_words(p, r.dcs);
	return std::make_unique<wunit_machine>(std::move(r), wide);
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
	const prog_version *v = wwf_version(p, id);
	if (!v || !load_desc(p, v->u54, lo, err) || !load_desc(p, v->u63, hi, err)) return false;
	interleave(lo, hi, out);
	if (id == "wwfmaniaw" && !wwf_make_wide(out)) { err = "WWF widescreen: unexpected program bytes"; return false; }
	return true;
}

std::string game_catalog::version_label(const game_info &g)
{
	std::string why;
	rom_pool &p = pool();
	if (from_roms(g, why))
	{
		const prog_version *v = wwf_version(p, g.id);
		return v ? v->label : "";
	}
	return uses_data_dir(g) ? "1.30" : "";
}
