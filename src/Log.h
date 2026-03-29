#pragma once

#include <cstdarg>

namespace ERSMSLog
{
	void Init();
	void Line(const char* msg);
	void LineF(const char* fmt, ...);
}
