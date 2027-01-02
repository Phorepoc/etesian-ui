// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etmove.h -- applications that come and go. The application's own window moves, with what it shows at that moment, and the home screen lies behind it: small and
// dark while the application covers it, full size and full light when the application is gone (design guide 23, "Edge swipes" and "Launch and restore").
// The window server moves the window (phorepoc/phewgplace.h). On a phone whose window server cannot, Grab and ComeIn say no and everything happens at once, as before.
#ifndef ETMOVE_H
#define ETMOVE_H

#include <apgtask.h>
#include <apgwgnam.h>
#include <e32math.h>
#include <w32std.h>
#include <phorepoc/phewgplace.h>
#include "etframe.h"

class MEtBehind
	{
public:
	virtual void Behind(TInt aShare, const TRect& aSeen) = 0;		// draw the home screen in this part of the display; aShare 0 (far away) .. 1024 (here)
	virtual void Placed(TInt aShare, const TRect& aSeen) = 0;		// the window of the application has moved there
	virtual void Placed(TInt aShare, const TRect& aSeen) = 0;		// the window of the application has moved there
	virtual void BehindEnd() = 0;									// the motion is over
	virtual void Moved(TInt aWhat) = 0;								// TEtMove::TEnd
	};

class CEtMove : public CBase
	{
public:
	enum TWay { EToRight, EToLeft, EToTop, EToBottom };				// the way an application leaves
	enum TEnd { EBack, EGone, ECome };								// it stays in front | it has left the display | it has come in

	static CEtMove* NewL(MEtBehind& aHome, RWsSession& aWs, TInt aHomeGroup)
		{
		CEtMove* const m = new (ELeave) CEtMove(aHome, aWs, aHomeGroup);
		CleanupStack::PushL(m);
		m->iFrames = CEtFrames::NewL(CActive::EPriorityHigh);
		CleanupStack::Pop(m);
		return m;
		}
	~CEtMove()
		{
		delete iFrames;
		if (iGroup)
			PheWgPlace::Reset(iWs, iGroup);
		}
	TBool On() const { return iGroup != 0; }
	TInt Group() const { return iGroup; }
	TWay Last() const { return iLast; }

	// takes hold of the application in front. aScreen: the display as it stands now, aHome: the size of the home screen; an application that turned the
	// display does not move, the home screen behind it would lie across
	TBool Grab(TInt aGroup, TWay aWay, const TSize& aScreen, const TSize& aHome)
		{
		if (!Hold(aGroup, aWay, aScreen, aHome))
			return EFalse;
		iAt = 0;
		return ETrue;
		}
	// the finger: how far the application has left its place, in pixels
	void To(TInt aFar)
		{
		if (!iGroup || iFrames->IsActive())
			return;
		Set(aFar);
		}
	// let go: it leaves, or goes back. The time grows with the way that is left. aSide: the next application comes in from there
	void LetGo(TBool aLeave, TBool aSide = ETrue)
		{
		if (!iGroup)
			return;
		const TInt rest = aLeave ? iSpan - iAt : iAt;
		if (aLeave && aSide)
			iLast = iWay;
		Run(aLeave ? iSpan : 0, 220 + 180 * rest / Max(1, iSpan), aLeave ? EGone : EBack);
		}
	// an application comes in from the side the last one left by; it is put beside the display at once, the motion starts with Start()
	TBool ComeIn(TInt aGroup, const TSize& aScreen, const TSize& aHome)
		{
		if (!Hold(aGroup, iLast, aScreen, aHome))
			return EFalse;
		Place(iSpan);
		iAt = iSpan;
		return ETrue;
		}
	void Start() { if (iGroup && !iFrames->IsActive()) Run(0, 300, ECome); }
	// to the end at once
	void Finish()
		{
		if (!iGroup)
			return;
		if (iFrames->IsActive())
			End();
		else
			{
			iEnd = EBack;
			End();
			}
		}
	// the application is gone, or another one is in front: nothing is moved any more
	void Drop()
		{
		iFrames->Cancel();
		if (!iGroup)
			return;
		PheWgPlace::Reset(iWs, iGroup);
		iGroup = 0;
		iHome.BehindEnd();
		}

private:
	CEtMove(MEtBehind& aHome, RWsSession& aWs, TInt aHomeGroup) : iHome(aHome), iWs(aWs), iHomeGroup(aHomeGroup) {}
	TBool Hold(TInt aGroup, TWay aWay, const TSize& aScreen, const TSize& aHome)
		{
		if (iGroup)
			Finish();
		if (aGroup <= 0 || aGroup == iHomeGroup || aScreen != aHome)
			return EFalse;
		// a program that a window manager has given a place stays there; an enlarged one (360 x 640 on a display of twice the size) covers the display
		TRect place;
		if (PheWgPlace::Rect(iWs, aGroup, place) != KErrNone || place != TRect(aScreen))
			return EFalse;
		PheWgPlace::TInfo info;
		iScale = KPheWgPlaceOne;
		if (PheWgPlace::Info(iWs, aGroup, info) == KErrNone && info.iScreen.iWidth > 0 && info.iScreen.iWidth < aScreen.iWidth)
			iScale = (TInt)(((TInt64)aScreen.iWidth << 16) / info.iScreen.iWidth);
		iGroup = aGroup;
		iWay = aWay;
		iScreen = aScreen;
		iSpan = aWay == EToTop || aWay == EToBottom ? aScreen.iHeight : aScreen.iWidth;
		if (Place(0) != KErrNone)
			{
			iGroup = 0;
			return EFalse;
			}
		iCount = iDrawn = 0;
		return ETrue;
		}
	TPoint Way(TInt aFar) const
		{
		switch (iWay)
			{
			case EToRight: return TPoint(aFar, 0);
			case EToLeft: return TPoint(-aFar, 0);
			case EToTop: return TPoint(0, -aFar);
			default: return TPoint(0, aFar);
			}
		}
	TInt Place(TInt aFar)
		{
		const TRect r(Way(aFar), iScreen);
		return iScale == KPheWgPlaceOne ? PheWgPlace::Place(iWs, iGroup, r) : PheWgPlace::Enlarge(iWs, iGroup, r, iScale);
		}
	void Set(TInt aFar)
		{
		const TInt far = aFar < 0 ? 0 : aFar > iSpan ? iSpan : aFar;
		if (far == iAt && iDrawn)
			return;
		iAt = far;
		iShare = far * 1024 / Max(1, iSpan);
		// what the application leaves free
		TRect seen(iScreen);
		switch (iWay)
			{
			case EToRight: seen.iBr.iX = far; break;
			case EToLeft: seen.iTl.iX = iScreen.iWidth - far; break;
			case EToTop: seen.iTl.iY = iScreen.iHeight - far; break;
			default: seen.iBr.iY = far; break;
			}
		iDrawn++;
		// the home screen first: what the window uncovers is there already
		if (!seen.IsEmpty())
			iHome.Behind(iShare, seen);
		Place(far);
		iHome.Placed(iShare, seen);
		iHome.Placed(iShare, seen);
		}
	void Run(TInt aTo, TInt aMs, TEnd aEnd)
		{
		iFrom = iAt;
		iTo = aTo;
		iMs = Max(1, aMs);
		iEnd = aEnd;
		iBegun = iSeen = User::NTickCount();
		iFirst = iGap = iCount = 0;
		iFrames->Start(TCallBack(Tick, this));
		}
	static TInt Tick(TAny* aThis)
		{
		static_cast<CEtMove*>(aThis)->Step();
		return 0;
		}
	void Step()
		{
		if (!iCount++)
			{
			// the first picture makes the page behind, that takes longer than a frame: the way begins after it
			iDrawn = 0;
			const TUint was = User::NTickCount();
			iHome.Behind(iShare, TRect());			// nothing to see of it yet, but its picture is ready
			iHome.Behind(iShare, TRect());			// nothing to see of it yet, but its picture is ready
			Set(iFrom);
			iWs.Finish();
			iBegun = iSeen = User::NTickCount();
			iFirst = (TInt)(iBegun - was);
			return;
			}
		const TUint now = User::NTickCount();
		const TInt since = (TInt)(now - iSeen);
		iGap = Max(iGap, since);
		if (since > KMostAtOnce)
			iBegun += since - KMostAtOnce;		// held up (a program that starts for the first time loads much): it goes on from where it was
		iSeen = now;
		const TInt ms = (TInt)(now - iBegun);
		if (ms >= iMs)
			{
			End();
			return;
			}
		TReal left = 0;
		Math::Pow(left, 1.0 - (TReal)ms / iMs, 3.2);				// Decelerate(1.6)
		Set(iFrom + (TInt)((iTo - iFrom) * (1.0 - left)));
		}
	void End()
		{
		iFrames->Cancel();
		if (iCount)
			RDebug::Printf("PH: [etesianhome] motion %d: %d frames in %d ms, longest gap %d ms, first %d ms", iEnd, iCount, (TInt)(User::NTickCount() - iBegun), iGap, iFirst);
		const TInt group = iGroup;
		if (iEnd == EGone)
			{
			Set(iSpan);
			iHome.Moved(EGone);						// the home screen comes to the front, then the window goes back to its place under it
			}
		iGroup = 0;
		PheWgPlace::Reset(iWs, group);
		iWs.Flush();
		iHome.BehindEnd();
		if (iEnd != EGone)
			iHome.Moved(iEnd);
		}

	MEtBehind& iHome;
	RWsSession& iWs;
	TInt iHomeGroup;
	CEtFrames* iFrames = NULL;
	enum { KMostAtOnce = 50 };			// milliseconds
	TInt iGroup = 0, iScale = KPheWgPlaceOne, iSpan = 0, iAt = 0, iShare = 0, iFrom = 0, iTo = 0, iMs = 1, iCount = 0, iDrawn = 0, iFirst = 0, iGap = 0;
	TUint iBegun = 0, iSeen = 0;
	TSize iScreen;
	TWay iWay = EToRight;
	TWay iLast = EToLeft;							// "from the left until the first swipe"
	TEnd iEnd = EBack;
	};

#endif
