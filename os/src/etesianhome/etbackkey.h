// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etbackkey.h -- the Back key of the bar: a lit squircle of 34 x 33 dp with an arrow that has a shaft (the N9's; design HdToolBar, backArrow.ts). Pressed, the light leaves it.
#ifndef ETBACKKEY_H
#define ETBACKKEY_H

#include "etink.h"
#include "etlit.h"
#include "etshapes.h"

class TEtBackKey
	{
public:
	// aUnit: the pixels of 320 dp
	void Make(TInt aUnit, const TEtInk& aInk)
		{
		const TSize s(Dp(34, aUnit), Dp(33, aUnit));
		TRAP_IGNORE(MakeLitL(iBmp[0], iMask, s.iWidth, s.iHeight, 0, ETrue, aInk.keyTop, aInk.keyMid, aInk.keyEnd, aInk.keyRimTop, aInk.keyRimEnd));
		TRAP_IGNORE(MakeLitL(iBmp[1], iMask, s.iWidth, s.iHeight, 0, ETrue, aInk.keyEnd, KNoMid, aInk.keyMid, aInk.keyRimEnd, aInk.keyRimEnd));
		}
	// in the middle of aR
	void Draw(CBitmapContext& aGc, CEtShapes& aShapes, const TRect& aR, TInt aUnit, const TEtInk& aInk, TBool aPressed) const
		{
		const TSize s = iBmp[0].SizeInPixels();
		const TPoint at(aR.iTl + TPoint((aR.Width() - s.iWidth) / 2, (aR.Height() - s.iHeight) / 2));
		aGc.BitBltMasked(at, &iBmp[aPressed ? 1 : 0], TRect(TPoint(0, 0), s), &iMask, ETrue);
		// a 24 box drawn 33 dp wide: the arrow goes from 6.5 to 17.5 both ways, its stroke is 2.6
		const TPoint mid(at + TPoint(s.iWidth / 2, s.iHeight / 2));
		const TInt far = (121 * aUnit + 2560) / 5120, pen = Max(2, (143 * aUnit + 6400) / 12800);
		const TRgb c(EtRgb(aInk.page == 0xE6E6E6 ? 0x1A1A1A : 0xEDEDED));
		aShapes.Line(aGc, mid + TPoint(far, 0), mid - TPoint(far, 0), pen, c);
		aShapes.Line(aGc, mid - TPoint(0, far), mid - TPoint(far, 0), pen, c);
		aShapes.Line(aGc, mid - TPoint(far, 0), mid + TPoint(0, far), pen, c);
		}

private:
	static TInt Dp(TInt aDp, TInt aUnit) { return (aDp * aUnit + 160) / 320; }
	CFbsBitmap iBmp[2], iMask;
	};

#endif
