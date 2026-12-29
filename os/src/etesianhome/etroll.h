// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etroll.h -- what makes a long page follow the finger: a picture of the visible part, of which only the strip that comes in is drawn, and the glide after a flick.
// The rows of the picture form a ring: the strip that comes in takes the place of the one that went out, and the picture is shown in two pieces.
#ifndef ETROLL_H
#define ETROLL_H

#include <e32base.h>
#include <e32math.h>
#include <fbs.h>
#include <bitdev.h>
#include <bitstd.h>

class MEtRolled
	{
public:
	virtual void DrawRolled(CFbsBitGc& aGc, const TRect& aStrip) = 0;		// this part of the page at its present place; the clipping is set
	};

class CEtRoll : public CBase
	{
public:
	~CEtRoll() { Free(); }
	void Free()
		{
		delete iGc;
		iGc = NULL;
		delete iDev;
		iDev = NULL;
		delete iBmp;
		iBmp = NULL;
		iGood = EFalse;
		}
	void Stale() { iGood = EFalse; }
	const CFbsBitmap* Picture() const { return iBmp; }

	// brings the picture of aBand to the scroll position aAt; EFalse = no memory, the page has to be drawn itself
	TBool To(MEtRolled& aPage, const TRect& aBand, TInt aAt)
		{
		if (iBmp && iBmp->SizeInPixels() != aBand.Size())
			Free();
		if (!iBmp)
			{
			iBmp = new CFbsBitmap;
			if (!iBmp || iBmp->Create(aBand.Size(), EColor16MU) != KErrNone)
				{
				Free();
				return EFalse;
				}
			TRAPD(r, iDev = CFbsBitmapDevice::NewL(iBmp); User::LeaveIfError(iDev->CreateContext(iGc)));
			if (r != KErrNone)
				{
				Free();
				return EFalse;
				}
			}
		const TInt d = aAt - iAt, h = aBand.Height();
		if (!iGood || d >= h || d <= -h)
			{
			iTop = 0;
			Rows(aPage, aBand, 0, h);
			}
		else if (d > 0)
			{
			iTop = (iTop + d) % h;
			Rows(aPage, aBand, h - d, h);
			}
		else if (d < 0)
			{
			iTop = (iTop + d + h) % h;
			Rows(aPage, aBand, 0, -d);
			}
		iAt = aAt;
		iGood = ETrue;
		return ETrue;
		}
	void Show(CBitmapContext& aGc, const TPoint& aAt) const
		{
		const TSize size = iBmp->SizeInPixels();
		aGc.BitBlt(aAt, iBmp, TRect(0, iTop, size.iWidth, size.iHeight));
		if (iTop)
			aGc.BitBlt(aAt + TPoint(0, size.iHeight - iTop), iBmp, TRect(0, 0, size.iWidth, iTop));
		}

private:
	// draws the rows aFrom .. aTo of the band, in one piece or, over the end of the picture, in two
	void Rows(MEtRolled& aPage, const TRect& aBand, TInt aFrom, TInt aTo)
		{
		const TInt h = aBand.Height();
		while (aFrom < aTo)
			{
			const TInt row = (iTop + aFrom) % h, n = Min(aTo - aFrom, h - row), y = aBand.iTl.iY + aFrom;
			const TRect r(aBand.iTl.iX, y, aBand.iBr.iX, y + n);
			iGc->SetOrigin(TPoint(-aBand.iTl.iX, row - y));		// the page draws in the places of the window
			iGc->SetClippingRect(r);
			aPage.DrawRolled(*iGc, r);
			iGc->CancelClippingRect();
			aFrom += n;
			}
		}
	CFbsBitmap* iBmp;
	CFbsBitmapDevice* iDev;
	CFbsBitGc* iGc;
	TInt iAt;
	TInt iTop = 0;			// the row of the picture that is the top one of the band
	TBool iGood;
	};

// The glide: the speed of the last tenth of a second dies away like exp(-t / 325 ms)
class TEtGlide
	{
public:
	void Down() { iCount = 0; iOn = EFalse; }
	void Move(TInt aY)
		{
		const TUint32 now = User::NTickCount();
		if (iCount == KSamples)
			{
			for (TInt i = 1; i < KSamples; i++)
				{
				iY[i - 1] = iY[i];
				iT[i - 1] = iT[i];
				}
			iCount--;
			}
		iY[iCount] = aY;
		iT[iCount++] = now;
		}
	// the finger left at scroll position aFrom; ETrue = the page goes on (aLeast = pixels per second below which it stands)
	TBool Up(TInt aFrom, TInt aLeast)
		{
		const TUint32 now = User::NTickCount();
		iOn = EFalse;
		if (iCount < 2 || now - iT[iCount - 1] > 60)		// it had come to rest
			return EFalse;
		TInt i = iCount - 1;
		while (i > 0 && iT[iCount - 1] - iT[i - 1] <= 100)
			i--;
		const TInt dt = (TInt)(iT[iCount - 1] - iT[i]);
		if (dt < 8)
			return EFalse;
		iSpeed = (iY[i] - iY[iCount - 1]) * 1000.0 / dt;		// the page moves against the finger
		if (iSpeed < aLeast && iSpeed > -aLeast)
			return EFalse;
		iFrom = aFrom;
		iStart = now;
		iOn = ETrue;
		return ETrue;
		}
	TBool On() const { return iOn; }
	void Stop() { iOn = EFalse; }
	// where the page is now; the glide ends by itself when less than half a pixel is left
	TInt At()
		{
		TReal e = 0;
		Math::Exp(e, (TInt)(User::NTickCount() - iStart) / -325.0);
		const TReal left = iSpeed * 0.325 * e;
		if (left < 0.5 && left > -0.5)
			iOn = EFalse;
		return iFrom + (TInt)(iSpeed * 0.325 - left);
		}

private:
	enum { KSamples = 12 };
	TInt iY[KSamples];
	TUint32 iT[KSamples];
	TInt iCount;
	TInt iFrom;
	TUint32 iStart;
	TReal iSpeed;
	TBool iOn;
	};

#endif
