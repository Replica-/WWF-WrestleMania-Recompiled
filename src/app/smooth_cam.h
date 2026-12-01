// smooth_cam.h - smooth camera: move the game picture with the game's camera between game
// frames, so a display refreshing faster than the game (120 Hz for a ~54.7 Hz game) shows
// the scenery moving at its own rate. Used by the app (main.cpp) and tools/headless/cattest.
//
// The game draws ~54.7 pictures a second; a display refreshes 60, 120, 144... times a second,
// so a picture stays up for an uneven number of refreshes (2, 2, 3, 2, 2, 3... at 120 Hz) and
// a camera pan judders. The game keeps its camera with a fraction (WWF: WORLDTLX/Y, 16.16) and
// draws each picture at the whole pixels. A picture shows the camera of camera_lag() frames
// before it (the game draws one page while it shows the other), so when a picture is shown,
// the camera of the next picture is already known. Presenting at every refresh, the picture
// is moved from its own camera towards the next one by the time passed since its game frame:
// the scenery then moves smoothly, at the display's rate and by fractions of a pixel. The
// wrestlers still move at the game's rate, and the status bar (hud_rect) is not moved.
#pragma once
#include "machine.h"
#include <algorithm>
#include <cmath>
#include <vector>

// how far to move the game picture (game pixels, + = right / down), except the rectangle
// [x0,x1) x [y0,y1) (game pixels; the status bar), which stays put
struct picture_shift
{
	float dx = 0, dy = 0;
	int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
};

class smooth_camera
{
public:
	void reset() { *this = smooth_camera(); }

	// after each game frame that ran: which camera the picture on show was drawn with, and the
	// next one. Returns true if the picture changed (it must be uploaded again).
	bool track(const arcade_machine &m)
	{
		pos c;
		c.ok = m.camera(c.x, c.y);
		m_hist.push_back(c);
		if (m_hist.size() > 8) m_hist.erase(m_hist.begin());
		const u32 *px = m.frame();
		size_t n = size_t(m.width()) * m.height();
		bool changed = m_prev.size() != n || !std::equal(m_prev.begin(), m_prev.end(), px);
		if (changed) m_prev.assign(px, px + n);
		int lag = std::max(1, m.camera_lag());
		auto back = [&](int k) { return m_hist.size() > size_t(k) ? m_hist[m_hist.size() - 1 - size_t(k)] : pos{}; };
		// a repeated picture (the game did not finish the next one in time) keeps its camera
		if (changed) m_pic = back(lag);
		m_next = back(lag - 1);
		// move only between two pictures of a steady pan: not after a repeat, not across a cut
		// (a new scene, the camera jumping)
		m_move = changed && m_pic.ok && m_next.ok && std::fabs(m_next.x - m_pic.x) < 12 && std::fabs(m_next.y - m_pic.y) < 12;
		return changed;
	}

	// the game is paused (menu): the picture stays where it is
	void hold() { m_move = false; }

	// where to put the picture t seconds after its game frame was due (game frames at hz)
	picture_shift shift(const arcade_machine &m, double t, double hz) const
	{
		picture_shift s;
		if (!m_pic.ok) return s;
		double a = m_move ? std::clamp(t * hz, 0.0, 1.0) : 0.0;
		double cx = m_pic.x + a * (m_next.x - m_pic.x);
		double cy = m_pic.y + a * (m_next.y - m_pic.y);
		// drawn at floor(camera): a point the camera sees at x - cx is in the picture at
		// x - floor(pic.x), so the picture moves by floor(pic.x) - cx
		s.dx = float(std::floor(m_pic.x) - cx);
		s.dy = float(std::floor(m_pic.y) - cy);
		if (!m.hud_rect(s.x0, s.y0, s.x1, s.y1)) s.x0 = s.y0 = s.x1 = s.y1 = 0;
		return s;
	}

private:
	struct pos { bool ok = false; double x = 0, y = 0; };
	std::vector<pos> m_hist;      // camera after each game frame, newest last
	std::vector<u32> m_prev;      // last picture
	pos m_pic, m_next;
	bool m_move = false;
};
