// tms34010_cpu.h - MAME's TMS34010 core with a few internals exposed for diagnostics
#pragma once
#include "cpu/tms34010/tms34010.h"

class tms34010_cpu : public tms34010_device
{
public:
	using tms34010_device::tms34010_device;
	u32 state_pc() const { return m_pc; }
	u32 reg(int n) const { return u32(m_regs[n].reg); }
};
