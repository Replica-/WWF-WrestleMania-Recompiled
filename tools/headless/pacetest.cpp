// pacetest.cpp - headless test of the app's frame pacing on this machine (no window).
// Runs the main loop's timing logic (main.cpp app::frame) at the Wolf-unit rate (~54.7 Hz)
// with a stand-in for a frame of emulation, in three variants, and prints how evenly spaced
// the frames are:
//   A  as the app did: std::this_thread::sleep_for with the default system timer
//   B  the same after timeBeginPeriod(1) (Windows: 1 ms timer resolution)
//   C  pace_wait(): timeBeginPeriod(1), sleep until ~2 ms before the deadline, then yield
// Build (Windows, from Linux): x86_64-w64-mingw32-g++ -O2 -std=c++17 pacetest.cpp -o pacetest.exe -lwinmm
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <vector>
#ifdef _WIN32
#include <windows.h>
#include <timeapi.h>
#endif

using clk = std::chrono::steady_clock;
static double now_s() { return std::chrono::duration<double>(clk::now().time_since_epoch()).count(); }

static void work(double ms)   // stand-in for emulating one frame (busy, like the CPU core)
{
	double end = now_s() + ms / 1000.0;
	while (now_s() < end) {}
}

static void wait_until(double t, char mode)
{
	double wait = t - now_s();
	if (wait <= 0) return;
	if (mode == 'C')
	{
		if (wait > 0.002) std::this_thread::sleep_for(std::chrono::duration<double>(wait - 0.002));
		while (now_s() < t) std::this_thread::yield();
	}
	else
		std::this_thread::sleep_for(std::chrono::duration<double>(wait));
}

static void run(char mode, int frames, double hz, double work_ms)
{
#ifdef _WIN32
	if (mode != 'A') timeBeginPeriod(1);
#endif
	std::vector<double> gaps;
	double next = 0, last = 0;
	for (int f = 0; f < frames; f++)
	{
		double now = now_s();
		if (last > 0) gaps.push_back((now - last) * 1000.0);
		last = now;
		work(work_ms);
		// main.cpp pacing: next frame time, sleep for the rest, resync when far behind
		if (next <= 0) next = now;
		next += 1.0 / hz;
		double wait = next - now_s();
		if (wait > 0) wait_until(next, mode);
		else if (wait < -0.1) next = now;
	}
#ifdef _WIN32
	if (mode != 'A') timeEndPeriod(1);
#endif
	std::vector<double> s = gaps; std::sort(s.begin(), s.end());
	auto pct = [&](double p) { return s[size_t(p * (s.size() - 1))]; };
	double sum = 0; for (double g : gaps) sum += g;
	double target = 1000.0 / hz;
	int off = 0; for (double g : gaps) off += std::abs(g - target) > 2.0;
	std::printf("%c: %.2f fps (target %.2f) | interval ms p1 %.2f p50 %.2f p99 %.2f max %.2f | %d of %zu frames more than 2 ms off %.2f ms\n",
		mode, 1000.0 * gaps.size() / sum, hz, pct(0.01), pct(0.5), pct(0.99), pct(1.0), off, gaps.size(), target);
	std::fflush(stdout);
}

int main(int argc, char **argv)
{
	int frames = argc > 1 ? std::atoi(argv[1]) : 600;
	double hz = 54.7, work_ms = 2.0;   // Wolf-unit refresh; emulation measured at ~2 ms a frame
	for (char m : { 'A', 'B', 'C' }) run(m, frames, hz, work_ms);
	return 0;
}
