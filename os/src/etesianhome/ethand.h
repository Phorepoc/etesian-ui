// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// ethand.h -- single hand mode: the whole screen smaller, in a corner within reach of the thumb. The display itself makes the picture smaller, so every
// program works in it as it is. A tap beside it moves it to the nearest corner, a double tap makes it whole again (both in the display's driver); locking
// the phone ends it. The size in percent is a setting (developer menu repository, key 26). Only on displays that can do it.
#ifndef ETHAND_H
#define ETHAND_H

#include <e32svr.h>
#include <u32hal.h>
#include <centralrepository.h>

class TEtHand
	{
public:
	enum { KKey = 26, KUsual = 70, KLeast = 50, KMost = 90, KStep = 10 };

	// 0 the whole screen, else its size in percent; < 0 = this display has no small picture
	static TInt Now() { return Hal(-1); }
	static TInt Set(TInt aPercent) { return Hal(aPercent); }
	static TInt Size()
		{
		TInt v = KUsual;
		CRepository* repo = NULL;
		TRAP_IGNORE(repo = CRepository::NewL(TUid::Uid(0xE7015A01)));
		if (repo && repo->Get(KKey, v) != KErrNone)
			v = KUsual;
		delete repo;
		return v < KLeast || v > KMost ? (TInt)KUsual : v;
		}
	static TInt NextSize(TInt aSize) { return aSize + KStep > KMost ? (TInt)KLeast : aSize + KStep; }

private:
	enum { KDisplaySmallPicture = 0x7111 };		// a function of the display's driver
	static TInt Hal(TInt aValue) { return UserSvr::HalFunction(EHalGroupDisplay, KDisplaySmallPicture, reinterpret_cast<TAny*>((long)aValue), NULL); }
	};

#endif
