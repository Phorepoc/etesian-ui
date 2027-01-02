// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// ettouch.h -- what the finger feels: a short tick when a key or a switch goes down, a longer one when a long press takes effect, nothing for
// rows, scrolling and pages. It is the touch feedback of the system, so it vibrates and clicks as the user has set it, and not at all in the
// silent profile.
#ifndef ETTOUCH_H
#define ETTOUCH_H

#include <touchfeedback.h>

inline void EtFeel(TTouchLogicalFeedback aWhat)
	{
	MTouchFeedback* f = MTouchFeedback::Instance();
	if (!f)
		TRAP_IGNORE(f = MTouchFeedback::CreateInstanceL());
	if (f)
		f->InstantFeedback(aWhat);
	}
inline void EtFeelKey() { EtFeel(ETouchFeedbackBasicButton); }
inline void EtFeelLong() { EtFeel(ETouchFeedbackLongTap); }

#endif
