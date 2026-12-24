// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "ProfilingDebugging/CpuProfilerTrace.h"

/**
 * Names the parts of one long function in a recording of the game, each from its name to the next one's, without a scope for
 * each. Issue #3032: damage handling is one function of 3,400 lines, and a recording showed it as one figure.
 *
 *     FCataclysmTraceParts Parts;
 *     CATACLYSM_TRACE_PART(Parts, "CataclysmBlowPriced");
 *     ...
 *     CATACLYSM_TRACE_PART(Parts, "CataclysmBlowFollows");
 *
 * The last part ends with the object, so an early return ends it too. Nothing is done while nobody records, and nothing is
 * compiled where the engine has no recording.
 */
struct FCataclysmTraceParts
{
	FCataclysmTraceParts() = default;
	FCataclysmTraceParts(const FCataclysmTraceParts&) = delete;
	FCataclysmTraceParts& operator=(const FCataclysmTraceParts&) = delete;
	~FCataclysmTraceParts() { End(); }

	void End()
	{
		if (bOpen)
		{
			bOpen = false;
			TRACE_CPUPROFILER_EVENT_MANUAL_END();
		}
	}

	bool bOpen = false;
};

#define CATACLYSM_TRACE_PART(Parts, Name)               \
	do                                                  \
	{                                                   \
		(Parts).End();                                  \
		if (TRACE_CPUPROFILER_EVENT_MANUAL_IS_ENABLED()) \
		{                                               \
			TRACE_CPUPROFILER_EVENT_MANUAL_START(Name); \
			(Parts).bOpen = true;                       \
		}                                               \
	} while (false)
