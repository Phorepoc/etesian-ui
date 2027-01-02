// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etdeck.h -- what a swipe from an edge of the screen does: the choices and the keys they are kept under (CenRep E7015A01). Without a choice an edge does what it
// did on the N9: the application goes to the open applications, the top edge closes it.
#ifndef ETDECK_H
#define ETDECK_H

#include <centralrepository.h>

class TEtDeck
	{
public:
	enum TDoes { EAsN9, EEvents, EApps, EPrevious, ELock, ETorch, ESilent, EBack, EDoes };			// Back: from the sides only
	enum TSide { ELeft, ERight, EBottom, ETop, ESides };
	enum { KKey = 36 };				// and the three after it
	static TInt Does(CRepository& aFrom, TInt aSide)
		{
		TInt v = 0;
		if (aFrom.Get(KKey + aSide, v) != KErrNone)
			{
			// the setting before this one: Back from the left (1) or the right edge (2)
			TInt back = 0;
			aFrom.Get(21, back);
			v = (aSide == ELeft && back == 1) || (aSide == ERight && back == 2) ? EBack : EAsN9;
			}
		return v < 0 || v >= (aSide == ELeft || aSide == ERight ? (TInt)EDoes : (TInt)EBack) ? (TInt)EAsN9 : v;
		}
	};

#endif
