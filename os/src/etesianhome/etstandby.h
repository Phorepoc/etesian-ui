// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etstandby.h -- the standby screen: on a black screen the battery, the time, what is new and the date, in one block that moves to another place
// every minute. The lock screen shows it instead of a dark display while the phone is on its charger.
//
// The display's light is the system program's: it keeps it on while a program asks for it (the request a video call makes), and gives it back to
// the usual time-out afterwards. The light is then turned down here, and the screensaver, which would switch it off, is held back.
#ifndef ETSTANDBY_H
#define ETSTANDBY_H

#include <e32base.h>
#include <e32property.h>
#include <hal.h>
#include <gdi.h>
#include "etshapes.h"

const TInt KEtStandbyCounts = 3;		// missed calls, messages, mails

class TEtStandbyLight
	{
public:
	// what the charger does: 0 none connected, 1 charging, 4 full, others: connected
	static TInt Charge()
		{
		TInt v = 0;
		const TUid KPower = { 0x10205041 };
		return RProperty::Get(KPower, 3, v) == KErrNone && v > 0 ? v : 0;
		}
	static TInt Percent()
		{
		TInt v = 0;
		const TUid KPower = { 0x10205041 };
		return RProperty::Get(KPower, 1, v) == KErrNone && v >= 0 ? Min(100, v * 100 / 7) : -1;
		}
	void On()
		{
		HoldSaver(ETrue);
		Ask(ETrue);
		}
	void Again() { Ask(ETrue); }
	void Off()
		{
		if (iBefore > 0)
			HAL::Set(HAL::EDisplayBrightness, iBefore);
		iBefore = 0;
		Ask(EFalse);
		HoldSaver(EFalse);
		}
	// the light is on: turned down, also after somebody turned it up. A display without a light of its own (a PC) stays as it is
	void Dim()
		{
		TInt b = 0;
		if (HAL::Get(HAL::EDisplayBrightness, b) != KErrNone || b <= KLevel)
			return;
		iBefore = b;
		HAL::Set(HAL::EDisplayBrightness, KLevel);
		}
	static TBool Lit()
		{
		TInt on = 1, b = 0, light = 1;
		HAL::Get(HAL::EDisplayState, on);
		if (on && HAL::Get(HAL::EDisplayBrightness, b) == KErrNone && b > 0)
			HAL::Get(HAL::EBacklightState, light);
		return on && light;
		}

private:
	enum { KLevel = 5 };
	static void Ask(TBool aOn)
		{
		const TUid KCoreUis = { 0x101F8767 };
		const TInt r = RProperty::Set(KCoreUis, 0x202, aOn ? 2 : 1);			// KLightsVTForcedLightsOn
		if (r != KErrNone)
			RDebug::Printf("PH: [etesianlock] standby: the light request failed %d", r);
		}
	void HoldSaver(TBool aHold)
		{
		if (aHold == iHeld)
			return;
		iHeld = aHold;
		const TUid KSaver = { 0x101F8771 };
		TInt v = 0;
		RProperty::Get(KSaver, 2, v);									// KScreenSaverAllowScreenSaver: how many hold it back
		RProperty::Set(KSaver, 2, aHold ? v + 1 : Max(0, v - 1));
		}

	TInt iBefore = 0;
	TBool iHeld = EFalse;
	};

class TEtStandbyBlock
	{
public:
	TInt iUnit;						// the short side of the screen, for sizes in dp
	const CFont* iClock;
	const CFont* iLine;
	TInt iPercent, iCharge;
	TInt iCount[KEtStandbyCounts];
	TPtrC iTime, iDate;

	// aMinute picks the place
	void Draw(CBitmapContext& aGc, CEtShapes& aShapes, const TSize& aScreen, TInt aMinute) const
		{
		if (!iClock || !iLine)
			return;
		const TInt glyphW = D(270), glyphH = D(165), icon = D(180), line = iLine->HeightInPixels(), clock = iClock->HeightInPixels();
		TInt icons = 0;
		for (TInt i = 0; i < KEtStandbyCounts; i++)
			if (iCount[i] > 0)
				icons += (icons ? D(140) : 0) + icon + D(40) + CountWidth(i);
		const TInt h = glyphH + D(40) + clock + (icons ? D(80) + Max(icon, line) : 0) + D(300) + line;
		const TInt w = Max(Max(glyphW, icons), Max(iClock->TextWidthInPixels(iTime), iLine->TextWidthInPixels(iDate)));
		const TInt edge = D(160);
		const TInt freeW = Max(0, aScreen.iWidth - w - 2 * edge), freeH = Max(0, aScreen.iHeight - h - 2 * edge);
		// two steps without a common rhythm: neighbouring minutes lie far apart and no place comes back soon
		TPoint p(edge + freeW * (aMinute * 37 % 101) / 100, edge + freeH * (aMinute * 61 % 103) / 102);
		Battery(aGc, aShapes, p, glyphH);
		p.iY += glyphH + D(40);
		Text(aGc, *iClock, iTime, p);
		p.iY += clock;
		if (icons)
			{
			p.iY += D(80);
			const TInt rh = Max(icon, line);
			TInt x = p.iX;
			for (TInt i = 0; i < KEtStandbyCounts; i++)
				{
				if (iCount[i] <= 0)
					continue;
				Sign(aGc, aShapes, i, TRect(TPoint(x, p.iY + (rh - icon) / 2), TSize(icon, icon)));
				x += icon + D(40);
				TBuf<8> n;
				n.Num(iCount[i]);
				Text(aGc, *iLine, n, TPoint(x, p.iY + (rh - line) / 2));
				x += CountWidth(i) + D(140);
				}
			p.iY += rh;
			}
		p.iY += D(300);
		Text(aGc, *iLine, iDate, p);
		}

private:
	TInt D(TInt aTenths) const { return (aTenths * iUnit + 1600) / 3200; }
	TInt CountWidth(TInt aI) const
		{
		TBuf<8> n;
		n.Num(iCount[aI]);
		return iLine->TextWidthInPixels(n);
		}
	static void Text(CBitmapContext& aGc, const CFont& aFont, const TDesC& aText, const TPoint& aAt)
		{
		aGc.SetBrushStyle(CGraphicsContext::ENullBrush);
		aGc.SetPenStyle(CGraphicsContext::ESolidPen);
		aGc.SetPenColor(KRgbWhite);
		aGc.UseFont(&aFont);
		aGc.DrawText(aText, TPoint(aAt.iX, aAt.iY + aFont.AscentInPixels()));
		aGc.DiscardFont();
		}
	static void Box(CBitmapContext& aGc, const TRect& aR, TRgb aColour)
		{
		if (aR.Width() <= 0 || aR.Height() <= 0)
			return;
		aGc.SetPenStyle(CGraphicsContext::ENullPen);
		aGc.SetBrushStyle(CGraphicsContext::ESolidBrush);
		aGc.SetBrushColor(aColour);
		aGc.DrawRect(aR);
		}
	// a body of 33 x 22 units with an outline of 3 and a nub of 3 x 7; inside the charge, and a plug (or a tick when it is full) cut out of it
	void Battery(CBitmapContext& aGc, CEtShapes& aShapes, const TPoint& aAt, TInt aH) const
		{
		const TInt u = Max(1, (aH + 11) / 22);
		Box(aGc, At(aAt, u, 0, 0, 33, 22), KRgbWhite);
		Box(aGc, At(aAt, u, 3, 3, 30, 19), KRgbBlack);
		Box(aGc, At(aAt, u, 33, 8, 36, 15), KRgbWhite);
		if (iPercent < 0)
			return;
		TRect in = At(aAt, u, 4, 4, 29, 18);
		const TInt split = in.iTl.iX + in.Width() * iPercent / 100;
		Box(aGc, TRect(in.iTl, TPoint(split, in.iBr.iY)), KRgbWhite);
		if (iCharge == 4)
			{
			const TInt pen = Max(2, 5 * u / 2);
			const TPoint low = aAt + TPoint(14 * u, 14 * u);
			aShapes.Line(aGc, aAt + TPoint(10 * u, 21 * u / 2), low, pen, KRgbBlack);
			aShapes.Line(aGc, low, aAt + TPoint(21 * u, 7 * u), pen, KRgbBlack);
			}
		else if (iCharge > 0)
			{
			Cut(aGc, At(aAt, u, 6, 10, 11, 12), split);		// the cord
			Cut(aGc, At(aAt, u, 11, 7, 19, 15), split);		// the plug
			Cut(aGc, At(aAt, u, 19, 8, 24, 10), split);		// its pins
			Cut(aGc, At(aAt, u, 19, 12, 24, 14), split);
			}
		}
	static TRect At(const TPoint& aAt, TInt aU, TInt aX1, TInt aY1, TInt aX2, TInt aY2) { return TRect(aAt.iX + aX1 * aU, aAt.iY + aY1 * aU, aAt.iX + aX2 * aU, aAt.iY + aY2 * aU); }
	// black where it lies on the charge, white beyond it
	static void Cut(CBitmapContext& aGc, const TRect& aR, TInt aSplit)
		{
		Box(aGc, TRect(aR.iTl, TPoint(Min(aR.iBr.iX, aSplit), aR.iBr.iY)), KRgbBlack);
		Box(aGc, TRect(TPoint(Max(aR.iTl.iX, aSplit), aR.iTl.iY), aR.iBr), KRgbWhite);
		}
	static void Way(CBitmapContext& aGc, CEtShapes& aShapes, const TRect& aR, const TInt8* aPoints, TInt aCount, TInt aPen)
		{
		const TInt w = aR.Width();
		for (TInt i = 1; i < aCount; i++)
			aShapes.Line(aGc, aR.iTl + TPoint(aPoints[2 * i - 2] * w / 100, aPoints[2 * i - 1] * w / 100), aR.iTl + TPoint(aPoints[2 * i] * w / 100, aPoints[2 * i + 1] * w / 100), aPen, KRgbWhite);
		}
	void Sign(CBitmapContext& aGc, CEtShapes& aShapes, TInt aKind, const TRect& aR) const
		{
		static const TInt8 phone[] = { 17, 10, 32, 6, 41, 31, 30, 41, 60, 71, 70, 60, 95, 69, 91, 85, 76, 95, 41, 79, 21, 60, 6, 25, 17, 10 },
			bubble[] = { 8, 14, 92, 14, 92, 70, 46, 70, 26, 90, 26, 70, 8, 70, 8, 14 },
			letter[] = { 6, 18, 94, 18, 94, 82, 6, 82, 6, 18 }, flap[] = { 6, 20, 50, 56, 94, 20 };
		const TInt pen = Max(1, D(15));
		switch (aKind)
			{
		case 0: Way(aGc, aShapes, aR, phone, 13, pen); break;
		case 1: Way(aGc, aShapes, aR, bubble, 8, pen); break;
		default: Way(aGc, aShapes, aR, letter, 5, pen); Way(aGc, aShapes, aR, flap, 3, pen); break;
			}
		}
	};

#endif
