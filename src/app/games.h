// games.h - the game list (WWF WrestleMania, original and widescreen) and machine construction
#pragma once
#include "machine.h"
#include "romload.h"
#include <memory>
#include <string>
#include <vector>

struct game_info
{
	const char *id;          // short id (nvram / config names)
	const char *title;
	const char *subtitle;    // Spanish
	const char *subtitle_en; // English
	const char *hardware;    // "Wolf Unit"
	bool from_source;        // our build from the original source code is identical to this ROM
};

const std::vector<game_info> &game_list();

// Games are loaded from the user's own ROM files (the MAME romset wwfmania, put in roms/ and
// found by CRC32); if they are not there, from data/<id>/ when the user has built the game
// from source with tools/wwf/build_wwf.sh --data.
// No game data ships with the program.
class game_catalog
{
public:
	explicit game_catalog(const std::string &base_dir, const std::string &extra_rom_dir = "");
	// availability check (fast) and a human-readable reason when missing (in the UI language)
	bool available(const game_info &g, std::string &why);
	std::unique_ptr<arcade_machine> create(const game_info &g, std::string &err);
	std::string data_dir(const game_info &g) const;
	bool uses_data_dir(const game_info &g) const;        // data/<id>/ holds an own build
	void rescan() { m_pool = rom_pool(); m_pool_scanned = false; }
	std::string base() const { return m_base; }
	// the main CPU program image (0x100000 bytes, little-endian words) as the board sees it
	bool program_image(const game_info &g, std::vector<u8> &out, std::string &err);
	// program revision that create() uses ("4.0", "L1.3", "1.3"...), "" if not available
	std::string version_label(const game_info &g);
private:
	std::string m_base, m_extra;
	rom_pool m_pool;
	bool m_pool_scanned = false;
	rom_pool &pool();
	bool from_roms(const game_info &g, std::string &why);   // everything found in roms/
};
