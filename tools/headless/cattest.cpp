// cattest.cpp - run a catalogue game headless with a scripted input pattern
#include "games.h"
#include "cheats.h"
#include "recomp/rc_abi.h"
#include "cpu/tms34010/tms34010.h"
#include <algorithm>
#include <cstdio>
#include <chrono>
#include <vector>
#include <dlfcn.h>
int main(int argc, char **argv)
{
	std::string base = argv[1], id = argv[2];
	int frames = atoi(argv[3]);
	const char *out = argv[4];
	game_catalog cat(base);
	for (auto &g : game_list())
	{
		if (id != g.id) continue;
		std::string why, err;
		printf("available=%d %s\n", cat.available(g, why), why.c_str());
		auto m = cat.create(g, err);
		if (!m) { printf("create failed: %s\n", err.c_str()); return 1; }
		dip_settings d; m->set_dips(d); m->reset();
		// RCMOD=<module.so>: run with the statically recompiled program
		if (const char *mod = getenv("RCMOD"))
		{
			void *h = dlopen(mod, RTLD_NOW | RTLD_LOCAL);
			if (!h) { printf("dlopen: %s\n", dlerror()); return 1; }
			auto get = reinterpret_cast<rc_get_module_fn>(dlsym(h, RC_ENTRY_NAME));
			std::string r = get ? m->attach_recomp(get()) : "no entry point";
			printf("recompiled module: %s\n", r.empty() ? "attached" : r.c_str());
			if (!r.empty()) return 1;
		}
		auto t0 = std::chrono::steady_clock::now();
		FILE *hashes = getenv("HASHES") ? fopen(getenv("HASHES"), "w") : nullptr;
		static offs_t tr[4096];
		if (getenv("TRACE") && m->maincpu()) { m->maincpu()->m_trace = tr; m->maincpu()->m_trace_lo = 0xff800000; }
		bool dumped = false;
		static offs_t str[4096];
		if (getenv("STRACE") && m->soundcpu()) { m->soundcpu()->m_trace = str; if (getenv("SFIRST")) m->soundcpu()->m_trace_max = atoi(getenv("SFIRST")); if (getenv("SSKIP2")) { m->soundcpu()->m_skip2_lo = strtol(getenv("SSKIP2"),0,16); m->soundcpu()->m_skip2_hi = strtol(strchr(getenv("SSKIP2"),'-')+1,0,16); } if (getenv("SSKIP")) { m->soundcpu()->m_skip_lo = strtol(getenv("SSKIP"),0,16); m->soundcpu()->m_skip_hi = strtol(strchr(getenv("SSKIP"),'-')+1,0,16); } }
		int stf = getenv("STRACE") ? atoi(getenv("STRACE")) : -1;
		std::vector<float> a; double peak = 0;
		int every = getenv("EVERY") ? atoi(getenv("EVERY")) : 120;
		for (int f = 1; f <= frames; f++)
		{
			cabinet_inputs in{};
			if (f >= 600 && f < 606) in.p[0].shoot = true;            // dismiss error screen
			if (f >= 900 && f < 906) in.p[0].start = true;            // join
			if (f > 960 && (f % 50) < 4) in.p[0].shoot = true;        // confirm everything
			if (f > 1400 && (f % 200) < 60) in.p[0].right = true;     // move around in game
			if (f > 1400 && (f % 90) < 5 && !getenv("NOTURBO")) in.p[0].turbo = true;
			// HOLD=action@from-to: e.g. HOLD=turbo@2000-2600 (player 1) for RAM searches
			if (const char *hd = getenv("HOLD"))
			{
				std::string h = hd; int a0 = atoi(h.c_str() + h.find('@') + 1), a1 = atoi(h.c_str() + h.find('-') + 1);
				std::string act = h.substr(0, h.find('@'));
				if (f >= a0 && f < a1)
				{
					auto &q = in.p[0];
					if (act.find("turbo") != std::string::npos) q.turbo = true;
					if (act.find("shoot") != std::string::npos) q.shoot = true;
					if (act.find("pass") != std::string::npos) q.pass = true;
					if (act.find("right") != std::string::npos) q.right = true;
					if (act.find("left") != std::string::npos) q.left = true;
					if (act.find("up") != std::string::npos) q.up = true;
				}
			}
			m->set_inputs(in);
			// HOLDW=byteaddr=value,...: 16-bit words (MAME-2003 byte addresses) forced every frame
			if (const char *hw = getenv("HOLDW"))
				for (const char *q = hw; *q;)
				{
					char *e; u32 b = u32(strtoul(q, &e, 16)); u16 v = u16(strtoul(e + 1, &e, 0));
					m->cheat_write(b * 8, v, 0xffff);
					if (*e != ',') break;
					q = e + 1;
				}
			// FRAMETIME=1: per-frame emulation time statistics at the end
			static std::vector<double> ftimes;
			auto tf0 = std::chrono::steady_clock::now();
			m->run_frame();
			if (getenv("FRAMETIME")) ftimes.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - tf0).count());
			if (getenv("FRAMETIME") && f == frames && !ftimes.empty())
			{
				std::vector<double> s = ftimes; std::sort(s.begin(), s.end());
				auto pct = [&](double p) { return s[size_t(p * (s.size() - 1))]; };
				int over = 0; for (double t : ftimes) over += t > 1000.0 / 54.7;
				size_t worst = size_t(std::max_element(ftimes.begin(), ftimes.end()) - ftimes.begin()) + 1;
				printf("frame time ms: p50 %.2f p90 %.2f p99 %.2f p99.9 %.2f max %.2f (frame %zu); frames over the 18.3 ms budget: %d of %zu\n",
				       pct(0.5), pct(0.9), pct(0.99), pct(0.999), s.back(), worst, over, ftimes.size());
				// FRAMETIME=<ms>: also list the frames slower than that, as runs of frames
				if (double lim = atof(getenv("FRAMETIME")); lim > 1)
				{
					printf("frames over %.1f ms:", lim);
					for (size_t i = 0; i < ftimes.size(); i++)
						if (ftimes[i] > lim && (i == 0 || ftimes[i - 1] <= lim))
						{
							size_t j = i; while (j + 1 < ftimes.size() && ftimes[j + 1] > lim) j++;
							printf(" %zu-%zu", i + 1, j + 1);
						}
					printf("\n");
				}
			}
			if (f == stf) { auto *c = m->soundcpu(); printf("SND trace pos=%u:", c->m_trace_pos); if (getenv("SFIRST")) { for (u32 i = 0; i < c->m_trace_pos && i < 4096; i++) printf(" %x", str[i]); } else for (int i = 300; i > 0; i--) printf(" %x", str[(c->m_trace_pos - i) & 4095]); printf("\n"); }
			if (m->maincpu() && m->maincpu()->m_trace && !dumped && m->pc() < 0xff800000)
			{
				dumped = true; auto *c = m->maincpu();
				printf("CRASH at frame %d, last PCs:\n", f);
				for (int i = 4000; i > 0; i--) { offs_t p = tr[(c->m_trace_pos - i) & 4095]; if (i < 4000 && p != tr[(c->m_trace_pos - i - 1) & 4095]) printf(" %08x", p); }
				printf("\n");
			}
			// PEEK=a1,a2,...: print those RAM / CMOS words (MAME-2003 cheat byte addresses) every 60 frames
			// POKE=a=v,...: at frame 2 write those low bytes (MAME-2003 cheat addresses), then reset
			if (const char *po = getenv("POKE"); po && f == (getenv("POKEF") ? atoi(getenv("POKEF")) : 2))
			{
				for (const char *q = po; *q;)
				{
					char *e;
					u32 b = u32(strtoul(q, &e, 16));
					u16 v = u16(strtoul(e + 1, &e, 16));
					printf("poke %x=%02x -> %d\n", b, v, m->cheat_write(b * 8, v, 0x00ff));
					if (*e != ',') break;
					q = e + 1;
				}
				// FIXCK=ck_hi_addr: adjust a ~sum checksum (two bytes, hi then lo) for the bytes poked
				if (const char *fc = getenv("FIXCK"))
				{
					(void)fc;
				}
				if (!getenv("NORESET")) m->reset();
			}
			if (const char *pk = getenv("PEEK"); pk && f % 60 == 0)
			{
				printf("f%d", f);
				for (const char *q = pk; *q;)
				{
					u32 b = u32(strtoul(q, nullptr, 16));
					u16 v = 0;
					m->cheat_read(b * 8, v);
					printf(" %x=%04x", b, v);
					const char *c = strchr(q, ',');
					if (!c) break;
					q = c + 1;
				}
				printf("\n");
			}
			// CHEAT=id,id...@frame: CMOS cheats are set at that frame (then reset), the others held
			if (const char *ch = getenv("CHEAT"))
			{
				std::string spec = ch;
				int at = spec.find('@') != std::string::npos ? atoi(spec.c_str() + spec.find('@') + 1) : 2;
				std::string ids = spec.substr(0, spec.find('@'));
				for (auto *c : cheats_for(g.id, cat.version_label(g)))
					if (("," + ids + ",").find("," + std::string(c->id) + ",") != std::string::npos)
					{
						if (c->kind == cheat_kind::cmos) { if (f == at) { printf("cmos %s -> %d\n", c->id, cheat_cmos_set(*m, *c, true)); m->reset(); } }
						else if (c->kind == cheat_kind::hold || f == at) cheat_hold(*m, *c);
					}
			}
			// DUMPRAM=f1,f2,...: work RAM (0x01000000-0x013fffff, 256K words) to <out>_ram_<f>.bin
			if (const char *dr = getenv("DUMPRAM"); dr && ("," + std::string(dr) + ",").find("," + std::to_string(f) + ",") != std::string::npos)
			{
				std::vector<u16> ram(0x40000);
				for (u32 w = 0; w < 0x40000; w++) m->cheat_read(0x01000000 + w * 16, ram[w]);
				char fn[512]; snprintf(fn, sizeof fn, "%s_ram_%d.bin", out, f);
				FILE *o = fopen(fn, "wb"); fwrite(ram.data(), 2, ram.size(), o); fclose(o);
			}
			if (const char *dn = getenv("DUMPNV"); dn && f == atoi(dn))
			{
				FILE *o = fopen("/tmp/rc/nv.bin", "wb");
				auto nv = m->nvram();
				fwrite(nv.data(), 1, nv.size(), o);
				fclose(o);
			}
			if (hashes)
			{
				u64 h = rc_fnv64(reinterpret_cast<const uint8_t *>(m->frame()), size_t(m->width()) * m->height() * 4);
				fprintf(hashes, "%d %016llx %08x %08x\n", f, (unsigned long long)h, m->state_hash(), m->pc());
			}
			m->take_audio(a);
			{ static FILE *wf = getenv("WAVOUT") ? fopen(getenv("WAVOUT"), "wb") : nullptr; if (wf) { for (float v : a) { short x = short(std::max(-1.f, std::min(1.f, v)) * 32767); fwrite(&x, 2, 1, wf); } fflush(wf); } }
			for (float v : a) peak = std::max(peak, double(std::fabs(v)));
			a.clear();
			if (f % every == 0)
			{
				printf("frame %d pc=%08x %s peak=%.3f\n", f, m->pc(), m->status().c_str(), peak); fflush(stdout); peak = 0;
				char fn[512]; snprintf(fn, sizeof fn, "%s_%05d.ppm", out, f);
				FILE *o = fopen(fn, "wb");
				fprintf(o, "P6\n%d %d\n255\n", m->width(), m->height());
				for (int i = 0; i < m->width() * m->height(); i++) { u32 c = m->frame()[i]; u8 px[3] = { u8(c >> 16), u8(c >> 8), u8(c) }; fwrite(px, 1, 3, o); }
				fclose(o);
			}
		}
		double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
		printf("time %.2f s (%.1f fps)\n", secs, frames / secs);
		if (hashes) fclose(hashes);
		if (auto *c = dynamic_cast<tms34010_device *>(m->maincpu()); c && c->recompiled())
		{
			printf("interpreted instructions: %llu, distinct ROM addresses not recompiled: %zu\n", (unsigned long long)c->rc_interpreted, c->rc_misses.size());
			if (const char *mo = getenv("MISSOUT"))
			{
				FILE *o = fopen(mo, "a");
				for (u32 pc : c->rc_misses) fprintf(o, "%08x\n", pc);
				fclose(o);
			}
		}
	}
}
