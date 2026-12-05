// cattest.cpp - run a catalogue game headless with a scripted input pattern
#include "games.h"
#include "smooth_cam.h"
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
		// SHADOWS=1: translucent shadows (the app's "soft shadows")
		if (getenv("SHADOWS")) m->set_translucent_shadows(atoi(getenv("SHADOWS")) != 0);
		// SIDEFILL=0: black around the 4:3 screens (the app's "Fill 4:3 screens" off)
		if (getenv("SIDEFILL")) m->set_side_fill(atoi(getenv("SIDEFILL")) != 0);
		// FLASHES=0: no full-screen flashes (the app's "Screen flashes" off)
		if (getenv("FLASHES")) m->set_screen_flashes(atoi(getenv("FLASHES")) != 0);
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
		// DUMPFROM=n: write pictures only from frame n on (with EVERY=1 for a close look)
		const int dump_from = getenv("DUMPFROM") ? atoi(getenv("DUMPFROM")) : 0;
		for (int f = 1; f <= frames; f++)
		{
			cabinet_inputs in{};
			if (f >= 600 && f < 606) in.p[0].punch = true;            // dismiss error screen
			const bool join = !getenv("NOJOIN");                       // NOJOIN=1: watch attract mode
			if (join && f >= 900 && f < 906) in.p[0].start = true;    // join
			// PLAY=1: from frame 1400, a varied player 1 for videos (fixed seed, so every run is
			// the same): walks every way, punches, kicks, power moves, blocks and runs, and taps
			// Start every 300 frames so a lost match goes on into a new one
			static const bool play = getenv("PLAY") != nullptr;
			if (play && f > 1400)
			{
				static u32 seed = 12345;
				static int until = 0, move = 0, act = 0;
				auto rnd = [&](int n) { seed = seed * 1103515245u + 12345u; return int((seed >> 16) % u32(n)); };
				if (f >= until)
				{
					move = rnd(9);   // 0-3 one way, 4-7 diagonals/still, 8 still
					act = rnd(10);   // 0 punch 1 kick 2 power punch 3 power kick 4 run 5 block 6-9 none
					until = f + 20 + rnd(40);
				}
				auto &q = in.p[0];
				switch (move)
				{
					case 0: case 4: q.right = true; break;
					case 1: case 5: q.left = true; break;
					case 2: q.up = true; break;
					case 3: q.down = true; break;
					case 6: q.right = q.up = true; break;
					case 7: q.left = q.down = true; break;
				}
				const bool tap = (f % 12) < 3;   // attacks are presses, not holds
				switch (act)
				{
					case 0: q.punch = tap; break;
					case 1: q.kick = tap; break;
					case 2: q.power_punch = tap; break;
					case 3: q.power_kick = tap; break;
					case 4: q.punch = q.kick = (f % 40) < 4; break;   // run (punch + kick)
					case 5: q.block = true; break;
				}
				if (f % 300 < 4) q.start = true;
			}
			else
			{
				if (join && f > 960 && (f % 50) < 4) in.p[0].punch = true; // confirm everything
				if (f > 1400 && (f % 200) < 60) in.p[0].right = true;     // move around in game
				if (f > 1400 && (f % 90) < 5 && !getenv("NOPOWER")) in.p[0].power_punch = true;
			}
			// HOLD=action@from-to: e.g. HOLD=kick@2000-2600 (player 1) for RAM searches
			if (const char *hd = getenv("HOLD"))
			{
				std::string h = hd; int a0 = atoi(h.c_str() + h.find('@') + 1), a1 = atoi(h.c_str() + h.find('-') + 1);
				std::string act = h.substr(0, h.find('@'));
				if (f >= a0 && f < a1)
				{
					auto &q = in.p[0];
					if (act.find("power_punch") != std::string::npos) q.power_punch = true;
					else if (act.find("punch") != std::string::npos) q.punch = true;
					if (act.find("block") != std::string::npos) q.block = true;
					if (act.find("power_kick") != std::string::npos) q.power_kick = true;
					else if (act.find("kick") != std::string::npos) q.kick = true;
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
					m->ram_write(b * 8, v, 0xffff);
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
			// CAMLOG=<file>: per frame the camera (machine::camera) and how far the picture moved
			// since the previous frame (best match of a band of the crowd), to check which
			// camera value a picture was drawn with
			// SMOOTHTEST=<display Hz> (e.g. 120): also replays the frames on a display of that
			// refresh rate, as the app's smooth camera (smooth_cam.h) presents them, and prints how
			// evenly the scenery moves from refresh to refresh with and without it (from frame
			// 1500); SMOOTHCSV=<file>: the scenery position at every refresh, both ways
			const char *cl = getenv("CAMLOG"), *st = getenv("SMOOTHTEST");
			if (cl || st)
			{
				static FILE *cf = cl ? fopen(cl, "w") : nullptr;
				static std::vector<u32> prev;
				double cx = 0, cy = 0;
				bool has = m->camera(cx, cy);
				int w = m->width(), h = m->height(), bx = 0, by = 0;
				const u32 *cur = m->frame();
				if (prev.size() == size_t(w) * h)
				{
					long best = -1;
					for (int dy = -4; dy <= 4; dy++)
						for (int dx = -6; dx <= 6; dx++)
						{
							long s = 0;
							// content moved by (dx,dy): cur(x,y) == prev(x-dx,y-dy)
							for (int y = h / 5; y < h / 2; y += 2)
								for (int x = 40; x < w - 40; x += 2)
								{
									u32 a = cur[size_t(y) * w + x], b = prev[size_t(y - dy) * w + (x - dx)];
									s += std::abs(int(a & 0xff) - int(b & 0xff)) + std::abs(int((a >> 8) & 0xff) - int((b >> 8) & 0xff)) + std::abs(int((a >> 16) & 0xff) - int((b >> 16) & 0xff));
								}
							if (best < 0 || s < best) { best = s; bx = dx; by = dy; }
						}
				}
				bool same = prev.size() == size_t(w) * h && std::equal(prev.begin(), prev.end(), cur);
				if (cf) fprintf(cf, "%d %d %.5f %.5f %d %d %d\n", f, has, cx, cy, bx, by, same);
				prev.assign(cur, cur + size_t(w) * h);
				if (st)
				{
					static smooth_camera sc;
					static double scen = 0;                // scenery x in the picture (screen pixels)
					static long j = 0;                     // display refresh number
					static std::vector<double> o, s;       // scenery x seen at each refresh: plain, smooth
					double hz = m->refresh_hz(), disp = std::max(30.0, atof(st));
					sc.track(*m);
					scen += bx;
					// game frame f is due at f/hz; its picture is the newest one until (f+1)/hz
					for (; j / disp < (f + 1) / hz; j++)
					{
						double t = j / disp;
						if (t < f / hz || f <= 1500) continue;
						picture_shift ps = sc.shift(*m, t - f / hz, hz);
						o.push_back(scen);
						s.push_back(scen + ps.dx);
					}
					if (f == frames && o.size() > 20)
					{
						// unevenness: how far each refresh's step is from the average step around it
						// (13 refreshes), in game pixels; only where the scenery moves
						auto judder = [&](const std::vector<double> &v, double &rms, double &worst, size_t &n) {
							rms = worst = 0; n = 0;
							for (size_t k = 7; k + 7 < v.size(); k++)
							{
								double avg = (v[k + 6] - v[k - 7]) / 13.0, step = v[k] - v[k - 1];
								if (std::fabs(avg) < 0.2) continue;
								double e = step - avg;
								rms += e * e; worst = std::max(worst, std::fabs(e)); n++;
							}
							rms = n ? std::sqrt(rms / double(n)) : 0;
						};
						double r1, w1, r2, w2; size_t n1, n2;
						judder(o, r1, w1, n1);
						judder(s, r2, w2, n2);
						printf("smooth test at %.0f Hz, %zu refreshes, scenery moving on %zu: step error rms %.3f max %.2f px plain, rms %.3f max %.2f px smooth camera\n",
						       disp, o.size(), n1, r1, w1, r2, w2);
						if (const char *csv = getenv("SMOOTHCSV"))
							if (FILE *c = fopen(csv, "w"))
							{
								fprintf(c, "refresh,plain,smooth\n");
								for (size_t k = 0; k < o.size(); k++) fprintf(c, "%zu,%.3f,%.3f\n", k, o[k], s[k]);
								fclose(c);
							}
					}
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
			// PEEK=a1,a2,...: print those RAM / CMOS words (MAME-2003 byte addresses) every 60 frames
			// POKE=a=v,...: at frame 2 write those low bytes (MAME-2003 byte addresses), then reset
			if (const char *po = getenv("POKE"); po && f == (getenv("POKEF") ? atoi(getenv("POKEF")) : 2))
			{
				for (const char *q = po; *q;)
				{
					char *e;
					u32 b = u32(strtoul(q, &e, 16));
					u16 v = u16(strtoul(e + 1, &e, 16));
					printf("poke %x=%02x -> %d\n", b, v, m->ram_write(b * 8, v, 0x00ff));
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
					m->ram_read(b * 8, v);
					printf(" %x=%04x", b, v);
					const char *c = strchr(q, ',');
					if (!c) break;
					q = c + 1;
				}
				printf("\n");
			}
			// DUMPRAM=f1,f2,...: work RAM (0x01000000-0x013fffff, 256K words) to <out>_ram_<f>.bin
			if (const char *dr = getenv("DUMPRAM"); dr && ("," + std::string(dr) + ",").find("," + std::to_string(f) + ",") != std::string::npos)
			{
				std::vector<u16> ram(0x40000);
				for (u32 w = 0; w < 0x40000; w++) m->ram_read(0x01000000 + w * 16, ram[w]);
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
			// screen flashes: print each; FLASHSHOT=n also writes the pictures of the first n
			// flashes (that frame and the two after it, the flash shows on the next page)
			static u32 flashes_seen = 0; static int flash_shot_until = 0, flash_shots = 0;
			if (u32 fc = m->screen_flash_count(); fc != flashes_seen)
			{
				flashes_seen = fc;
				printf("flash %u at frame %d\n", fc, f);
				if (getenv("FLASHSHOT") && flash_shots++ < atoi(getenv("FLASHSHOT"))) flash_shot_until = f + 2;
			}
			if ((f % every == 0 && f >= dump_from) || f <= flash_shot_until)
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
