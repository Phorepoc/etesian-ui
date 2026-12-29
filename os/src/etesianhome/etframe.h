// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etframe.h -- the timer for things that move: about 60 ticks a second. CPeriodic counts in the system's ticks of 1/64 s and rounds up, so the 16 ms of one
// frame became two ticks there and everything moved with 32 frames a second.
#ifndef ETFRAME_H
#define ETFRAME_H

#include <e32base.h>

class CEtFrames : public CTimer
	{
public:
	static CEtFrames* NewL(TInt aPriority)
		{
		CEtFrames* const t = new (ELeave) CEtFrames(aPriority);
		CleanupStack::PushL(t);
		t->ConstructL();
		CActiveScheduler::Add(t);
		CleanupStack::Pop(t);
		return t;
		}
	// calls back for every frame until Cancel(); the first time after one frame
	void Start(const TCallBack& aCall)
		{
		Cancel();
		iCall = aCall;
		iNext = User::NTickCount();
		Next();
		}

private:
	explicit CEtFrames(TInt aPriority) : CTimer(aPriority) {}
	void Next()
		{
		const TUint now = User::NTickCount();		// milliseconds
		iNext += iThird ? 17 : 16;					// 16 2/3 ms
		iThird = iThird == 2 ? 0 : iThird + 1;
		TInt wait = (TInt)(iNext - now);
		if (wait < KLeast)							// the drawing takes longer than a frame: the finger and the rest of the program come first
			{
			wait = KLeast;
			iNext = now + KLeast;
			}
		HighRes(wait * 1000);
		}
	void RunL()
		{
		Next();										// first, so that the callback can cancel
		iCall.CallBack();
		}

	enum { KLeast = 4 };
	TCallBack iCall;
	TUint iNext = 0;
	TInt iThird = 0;
	};

#endif
