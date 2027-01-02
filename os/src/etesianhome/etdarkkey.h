// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etdarkkey.h -- the ground of a dark button (design HdButton, "dark"): lit from the top, #1C1C1C over #101010 to #080808 with a rim of #393839. Under the finger the
// light leaves it and its label turns grey. One picture for all buttons of the same size.
#ifndef ETDARKKEY_H
#define ETDARKKEY_H

#include "etlit.h"

class TEtDarkKey
	{
public:
	void Draw(CBitmapContext& aGc, const TRect& aR, TBool aDown) const
		{
		if (iSize != aR.Size())
			{
			iSize = aR.Size();
			TRAP_IGNORE(MakeLitL(iBmp[0], iMask, iSize.iWidth, iSize.iHeight, 0, 2, 0x1C1C1C, 0x101010, 0x080808, 0x393839, 0x393839));
			TRAP_IGNORE(MakeLitL(iBmp[1], iMask, iSize.iWidth, iSize.iHeight, 0, 2, 0x080808, KNoMid, 0x0C0C0C, 0x393839, 0x393839));
			}
		aGc.SetBrushStyle(CGraphicsContext::ENullBrush);
		aGc.BitBltMasked(aR.iTl, &iBmp[aDown ? 1 : 0], TRect(TPoint(0, 0), aR.Size()), &iMask, ETrue);
		}
	static TRgb Label(TBool aDown) { return aDown ? TRgb(0x8C, 0x8C, 0x8C) : TRgb(0xFF, 0xFF, 0xFF); }

private:
	mutable CFbsBitmap iBmp[2], iMask;
	mutable TSize iSize;
	};

#endif
