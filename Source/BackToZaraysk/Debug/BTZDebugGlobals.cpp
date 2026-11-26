#include "BackToZaraysk/Debug/BTZDebugGlobals.h"

namespace
{
	bool GBTZDebugEnabled = false;
}

namespace BTZDebug
{
	bool IsEnabled()
	{
		return GBTZDebugEnabled;
	}

	void SetEnabled(const bool bEnabled)
	{
		GBTZDebugEnabled = bEnabled;
	}
}

