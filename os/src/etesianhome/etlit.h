// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etlit.h -- the lit shapes of the design language (keys, buttons, the plate behind a person's initials): a gradient, a rim that is lighter at the top and a
// soft mask; and the edge they, the focus ring and the plain squircles share.
//
// All of these shapes are symmetrical and have one left and one right edge in every line, so the edge is worked out once for each eighth of a line (EtEdgeLC)
// and a pixel's share of the shape follows from it (EtCover). A power function for every pixel took seconds on a phone.
#ifndef ETLIT_H
#define ETLIT_H

#include <e32base.h>
#include <e32math.h>
#include <fbs.h>

static inline TInt Chan(TUint32 aRgb, TInt aShift) { return (aRgb >> aShift) & 0xFF; }

enum { KEtSub = 8 };		// parts of a line

static inline TReal EtPower(TReal a, TReal aE) { TReal r = 0; return a > 0 && Math::Pow(r, a, aE) == KErrNone ? r : 0; }

// half the width of a w x h shape inset by aInset px, aDy above or below its middle; negative = the shape does not reach there. aSquircle 1: the n = 2.8
// superellipse; 2: squircle-half ends (guide 05-shape), a squircle as tall as the shape cut in two and pulled apart, joined by straight lines; 0: a rounded
// rectangle of radius aRadius
static inline TReal EtHalfWidth(TReal aDy, TInt aW, TInt aH, TReal aRadius, TInt aSquircle, TReal aInset)
	{
	const TReal hw = aW / 2.0 - aInset, hh = aH / 2.0 - aInset;
	if (hw <= 0 || hh <= 0 || aDy >= hh)
		return -1;
	if (aSquircle)
		{
		const TReal end = aSquircle == 2 && hw > hh ? hh : hw;
		return hw - end + end * EtPower(1 - EtPower(aDy / hh, 2.8), 1 / 2.8);
		}
	const TReal in = aDy - (hh - aRadius);
	if (in <= 0)
		return hw;
	TReal root = 0;
	Math::Sqrt(root, aRadius * aRadius - in * in);
	return hw - aRadius + root;
	}

// the edge of the shape, one entry for each part of a line of its upper half, left on the cleanup stack (CleanupStack::PopAndDestroy)
static inline TReal* EtEdgeLC(TInt aW, TInt aH, TReal aRadius, TInt aSquircle, TReal aInset)
	{
	const TInt n = (aH * KEtSub + 1) / 2;
	TReal* const e = (TReal*)User::AllocLC(Max(n, 1) * sizeof(TReal));
	for (TInt i = 0; i < n; i++)
		e[i] = EtHalfWidth(aH / 2.0 - (i + 0.5) / KEtSub, aW, aH, aRadius, aSquircle, aInset);
	return e;
	}

// how much of the pixel the shape covers, 0..255
static inline TInt EtCover(const TReal* aEdge, TInt aW, TInt aH, TInt aX, TInt aY)
	{
	const TReal mid = aW / 2.0;
	const TReal x = aX + 0.5 < mid ? mid - aX : aX + 1 - mid;		// the pixel's far side, from the middle
	TReal sum = 0;
	for (TInt s = 0; s < KEtSub; s++)
		{
		const TInt i = aY * KEtSub + s;
		const TReal in = aEdge[Min(i, aH * KEtSub - 1 - i)] - x + 1;
		sum += in <= 0 ? 0 : (in >= 1 ? 1 : in);
		}
	return (TInt)(sum * 255 / KEtSub + 0.5);
	}

static inline TUint32 EtMix(TUint32 aA, TUint32 aB, TInt aShareOfA)
	{
	TUint32 c = 0;
	for (TInt sh = 0; sh <= 16; sh += 8)
		c |= (TUint32)((Chan(aA, sh) * aShareOfA + Chan(aB, sh) * (255 - aShareOfA) + 127) / 255) << sh;
	return c;
	}

// a top-lit shape (guide 06b / 20 section 6): a vertical gradient aTop -> aBottom (and aMid in the middle when it is not KNoMid) with a
// 1.4 px rim (aRimTop above, going over into aRimBottom between a sixth and a half of the height) and its antialiased alpha mask (EGray256, drawn with BitBltMasked ... ETrue)
const TUint32 KNoMid = 0xFF000000;
static inline void MakeLitL(CFbsBitmap& aBmp, CFbsBitmap& aMask, TInt aW, TInt aH, TInt aRadius, TInt aSquircle,
					 TUint32 aTop, TUint32 aMid, TUint32 aBottom, TUint32 aRimTop, TUint32 aRimBottom)
	{
	aBmp.Reset();
	aMask.Reset();
	User::LeaveIfError(aBmp.Create(TSize(aW, aH), EColor16MU));
	User::LeaveIfError(aMask.Create(TSize(aW, aH), EGray256));
	const TReal* const outer = EtEdgeLC(aW, aH, aRadius, aSquircle, 0);
	const TReal* const inner = EtEdgeLC(aW, aH, aRadius, aSquircle, 1.4);
	const TInt strideT = CFbsBitmap::ScanLineLength(aW, EColor16MU);
	const TInt strideM = CFbsBitmap::ScanLineLength(aW, EGray256);
	aBmp.LockHeap();
	aMask.LockHeap();
	TUint8* t = (TUint8*)aBmp.DataAddress();
	TUint8* m = (TUint8*)aMask.DataAddress();
	for (TInt y = 0; y < aH; y++)
		{
		// colour of this row
		const TInt f = aH > 1 ? y * 1000 / (aH - 1) : 0;		// 0..1000
		TUint32 col = 0;
		for (TInt sh = 0; sh <= 16; sh += 8)
			{
			TInt c;
			if (aMid == KNoMid)
				c = Chan(aTop, sh) + (Chan(aBottom, sh) - Chan(aTop, sh)) * f / 1000;
			else if (f < 500)
				c = Chan(aTop, sh) + (Chan(aMid, sh) - Chan(aTop, sh)) * f / 500;
			else
				c = Chan(aMid, sh) + (Chan(aBottom, sh) - Chan(aMid, sh)) * (f - 500) / 500;
			col |= (TUint32)c << sh;
			}
		const TUint32 rim = EtMix(aRimBottom, aRimTop, Max(0, Min(255, (f - 167) * 255 / 333)));
		for (TInt x = 0; x < aW; x++)
			{
			m[y * strideM + x] = (TUint8)EtCover(outer, aW, aH, x, y);
			*(TUint32*)(t + y * strideT + x * 4) = 0xFF000000 | EtMix(col, rim, EtCover(inner, aW, aH, x, y));		// opaque: a film behind the window must not shine through
			}
		}
	aMask.UnlockHeap();
	aBmp.UnlockHeap();
	CleanupStack::PopAndDestroy(2);
	}

#endif
