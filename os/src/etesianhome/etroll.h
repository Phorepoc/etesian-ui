// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etroll.h -- what makes a long page follow the finger: a picture of the visible part, of which only the strip that comes in is drawn, and the glide after a flick.
// The rows of the picture form a ring: the strip that comes in takes the place of rows that went out, nothing is moved. The ring is made of pictures of 128
// rows, because the display server copies a picture anew when anything in it changed.
#ifndef ETROLL_H
#define ETROLL_H

#include <e32base.h>
#include <e32math.h>
#include <fbs.h>
#include <bitdev.h>
#include <bitstd.h>
#include <coemain.h>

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
		for (TInt i = 0; i < KTiles; i++)
			{
			delete iTile[i].iGc;
			delete iTile[i].iDev;
			delete iTile[i].iBmp;
			iTile[i] = TTile();
			}
		iCount = 0;
		iGood = EFalse;
		}
	void Stale() { iGood = EFalse; }
	TBool There() const { return iCount > 0; }

	// brings the picture of aBand to the scroll position aAt; EFalse = no memory, the page has to be drawn itself
	TBool To(MEtRolled& aPage, const TRect& aBand, TInt aAt)
		{
		if (iCount && iSize != aBand.Size())
			Free();
		if (!iCount)
			{
			iSize = aBand.Size();
			const TInt n = (iSize.iHeight + KRows - 1) / KRows + 2;
			if (n > KTiles)
				return EFalse;
			TRAPD(r, for (; iCount < n; iCount++) MakeL(iTile[iCount]));
			if (r != KErrNone)
				{
				iCount = 0;
				Free();
				return EFalse;
				}
			}
		const TInt d = aAt - iAt, h = iSize.iHeight;
		iAt = aAt;
		if (!iGood || d >= h || d <= -h)
			Rows(aPage, aBand, 0, h);
		else if (d > 0)
			Rows(aPage, aBand, h - d, h);
		else if (d < 0)
			Rows(aPage, aBand, 0, -d);
		iGood = ETrue;
		return ETrue;
		}
	void Show(CBitmapContext& aGc, const TPoint& aAt) const
		{
		for (TInt y = 0; y < iSize.iHeight; )
			{
			const TInt row = Row(y), in = row % KRows, n = Min(iSize.iHeight - y, KRows - in);
			aGc.BitBlt(aAt + TPoint(0, y), iTile[row / KRows].iBmp, TRect(0, in, iSize.iWidth, in + n));
			y += n;
			}
		}

private:
	// 128 rows each; two more than the band needs, so that a row that went out is not drawn over while the frame that showed it may still be on its way
	enum { KRows = 128, KTiles = 24 };
	class TTile
		{
	public:
		CFbsBitmap* iBmp = NULL;
		CFbsBitmapDevice* iDev = NULL;
		CFbsBitGc* iGc = NULL;
		};
	void MakeL(TTile& aTile)
		{
		aTile.iBmp = new (ELeave) CFbsBitmap;
		User::LeaveIfError(aTile.iBmp->Create(TSize(iSize.iWidth, KRows), EColor16MU));
		aTile.iDev = CFbsBitmapDevice::NewL(aTile.iBmp);
		User::LeaveIfError(aTile.iDev->CreateContext(aTile.iGc));
		}
	// the row of the ring for row aY of the band
	TInt Row(TInt aY) const
		{
		const TInt all = iCount * KRows, r = (iAt + aY) % all;
		return r < 0 ? r + all : r;
		}
	// draws the rows aFrom .. aTo of the band, a piece for each picture they lie in
	void Rows(MEtRolled& aPage, const TRect& aBand, TInt aFrom, TInt aTo)
		{
		while (aFrom < aTo)
			{
			const TInt row = Row(aFrom), in = row % KRows, n = Min(aTo - aFrom, KRows - in), y = aBand.iTl.iY + aFrom;
			const TRect r(aBand.iTl.iX, y, aBand.iBr.iX, y + n);
			CFbsBitGc& gc = *iTile[row / KRows].iGc;
			gc.SetOrigin(TPoint(-aBand.iTl.iX, in - y));		// the page draws in the places of the window
			gc.SetClippingRect(r);
			aPage.DrawRolled(gc, r);
			gc.CancelClippingRect();
			aFrom += n;
			}
		}
	TTile iTile[KTiles];
	TInt iCount;
	TSize iSize;
	TInt iAt;
	TBool iGood;
	};

// when the window server saw the touch, in milliseconds. After a stall the touches arrive in one go: the time of their handling would make a flick of any swipe
inline TUint32 EtTouchTime(const TWsEvent& aEvent) { return (TUint32)(aEvent.Time().Int64() / 1000); }
// the same for the touch a control is handling now
inline TUint32 EtTouchTime() { return EtTouchTime(CCoeEnv::Static()->LastEvent()); }

// The glide: the speed of the last tenth of a second dies away like exp(-t / 325 ms)
class TEtGlide
	{
public:
	void Down() { iCount = 0; iOn = EFalse; }
	void Move(TInt aY)
		{
		const TUint32 now = EtTouchTime();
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
		iOn = EFalse;
		if (iCount < 2 || EtTouchTime() - iT[iCount - 1] > 60)		// it had come to rest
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
		iStart = User::NTickCount();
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
