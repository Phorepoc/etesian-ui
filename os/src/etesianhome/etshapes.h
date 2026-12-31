// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etshapes.h -- filled and outlined shapes and lines with smooth edges. The window server's own DrawRoundRect, DrawEllipse, DrawPolygon and thick
// DrawLine set whole pixels only, so every curve and slope has steps. Here each pixel at an edge gets the share of it that the shape covers, worked out
// from its distance to the edge, and is drawn through an alpha mask. A shape's mask is kept: the shell draws the same few again and again.
//
// A rounded rectangle needs a mask for its corners only; the rest of it is plain rectangles, so a card costs the same at any size.
#ifndef ETSHAPES_H
#define ETSHAPES_H

#include <e32base.h>
#include <e32math.h>
#include <fbs.h>
#include <bitstd.h>
#include "etfont.h"
#include "etlit.h"

// text on its line aBase below the top of a box. DrawText cuts at the box, and a box of the font's height is too low for the letters that reach furthest (the
// foot of a g, an accent on a capital): the box grows by what the font needs, the line stays. For a brush that paints nothing
static inline void EtDrawText(CBitmapContext& aGc, const CFont& aFont, const TDesC& aText, const TRect& aR, TInt aBase, CGraphicsContext::TTextAlign aAlign)
	{
	const TInt up = Max(0, aFont.FontMaxAscent() + 1 - aBase), down = Max(0, aBase + aFont.FontMaxDescent() + 1 - aR.Height());
	aGc.DrawText(aText, TRect(aR.iTl.iX, aR.iTl.iY - up, aR.iBr.iX, aR.iBr.iY + down), aBase + up, aAlign);
	}

class CEtShapes : public CBase
	{
public:
	~CEtShapes() { iMasks.ResetAndDestroy(); }

	// a rounded rectangle; a radius of half its height gives round ends, a square one a circle
	void Fill(CBitmapContext& aGc, const TRect& aR, TInt aRadius, TRgb aColour) { Round(aGc, aR, aRadius, 0, aColour); }
	void Outline(CBitmapContext& aGc, const TRect& aR, TInt aRadius, TInt aWidth, TRgb aColour) { Round(aGc, aR, aRadius, aWidth, aColour); }

	// fields, buttons, counts and highlights (guide 05-shape): a squircle as tall as the shape, cut in half and pulled apart. A shape taller than twice aMost
	// keeps the corners of one that tall. aWidth 0 = filled
	void Ends(CBitmapContext& aGc, const TRect& aR, TInt aMost, TInt aWidth, TRgb aColour) { Round(aGc, aR, aMost, aWidth, aColour, ESquircle); }

	// the superellipse of the design language, n = 2.8; aWidth 0 = filled
	void Squircle(CBitmapContext& aGc, const TRect& aR, TInt aWidth, TRgb aColour)
		{
		const CMask* const m = Mask(ESquircle, aR.Width(), aR.Height(), aWidth, aColour);
		if (m)
			Blit(aGc, aR.iTl, *m, TRect(TPoint(0, 0), aR.Size()));
		}

	// the mask of a filled one, for a picture of that size; good until the next shape is drawn
	const CFbsBitmap* SquircleMask(TInt aSide)
		{
		const CMask* const m = Mask(ESquircle, aSide, aSide, 0, KRgbBlack);
		return m ? &m->iMask : NULL;
		}

	// a star with five points, slightly rounded, in the square aR; aWidth 0 = filled
	void Star(CBitmapContext& aGc, const TRect& aR, TInt aWidth, TRgb aColour)
		{
		const CMask* const m = Mask(EStar, aR.Width(), aR.Width(), aWidth, aColour);
		if (m)
			Blit(aGc, aR.iTl, *m, TRect(TPoint(0, 0), m->iMask.SizeInPixels()));
		}

	// the way round of the refresh sign, in the square aR: a circle of two fifths of its side, open on the right above the middle, with round ends
	void Turn(CBitmapContext& aGc, const TRect& aR, TInt aWidth, TRgb aColour)
		{
		const CMask* const m = Mask(ETurn, aR.Width(), aR.Width(), aWidth, aColour);
		if (m)
			Blit(aGc, aR.iTl, *m, TRect(TPoint(0, 0), m->iMask.SizeInPixels()));
		}

	// a line with round ends
	void Line(CBitmapContext& aGc, const TPoint& aFrom, const TPoint& aTo, TInt aWidth, TRgb aColour)
		{
		const TPoint d = aTo - aFrom;
		const CMask* const m = Mask(ELine, d.iX, d.iY, aWidth, aColour);
		if (m)
			Blit(aGc, TPoint(Min(aFrom.iX, aTo.iX) - aWidth, Min(aFrom.iY, aTo.iY) - aWidth), *m, TRect(TPoint(0, 0), m->iMask.SizeInPixels()));
		}

private:
	enum TKind { ECorners, ESquircle, ELine, EStar, ETurn };
	class CMask : public CBase
		{
	public:
		TInt iKind, iA, iB, iWidth;
		TUint32 iColour;
		CFbsBitmap iBmp;
		CFbsBitmap iMask;
		};
	enum { KMasks = 64 };

	static TReal Abs(TReal a) { return a < 0 ? -a : a; }
	static TReal Root(TReal a) { TReal r = 0; return a > 0 && Math::Sqrt(r, a) == KErrNone ? r : 0; }

	// how far a pixel's centre is outside the shape (negative = inside), in pixels
	static TReal Distance(const CMask& aM, TReal aX, TReal aY)
		{
		switch (aM.iKind)
			{
		case ECorners:			// a circle: the four corners side by side
			return Root((aX - aM.iA) * (aX - aM.iA) + (aY - aM.iA) * (aY - aM.iA)) - aM.iA;
		case ETurn:
			{
			// the opening lies between these two directions, clockwise from 27 degrees above to 20 degrees below the horizontal
			static const TReal ax = 0.891, ay = -0.454, bx = 0.940, by = 0.342;
			const TReal x = aX - aM.iA / 2.0, y = aY - aM.iA / 2.0, r = aM.iA / 5.0;
			TReal d;
			if (ax * y - ay * x > 0 && x * by - y * bx > 0)
				{
				const TReal da = Root((x - r * ax) * (x - r * ax) + (y - r * ay) * (y - r * ay)), db = Root((x - r * bx) * (x - r * bx) + (y - r * by) * (y - r * by));
				d = da < db ? da : db;
				}
			else
				d = Abs(Root(x * x + y * y) - r);
			return d - aM.iWidth / 2.0;
			}
		case EStar:
			{
			// the corners around the middle: points at 38 % of the side, notches at 17 %; 3 % more all around rounds the points
			static const TReal px[] = { 0, 0.1, 0.361, 0.162, 0.223, 0, -0.223, -0.162, -0.361, -0.1 }, py[] = { -0.38, -0.138, -0.117, 0.053, 0.307, 0.17, 0.307, 0.053, -0.117, -0.138 };
			const TReal x = aX / aM.iA - 0.5, y = aY / aM.iA - 0.52;
			TReal best = 4;
			TBool in = EFalse;
			for (TInt i = 0, j = 9; i < 10; j = i++)
				{
				const TReal dx = px[j] - px[i], dy = py[j] - py[i], wx = x - px[i], wy = y - py[i];
				TReal t = (wx * dx + wy * dy) / (dx * dx + dy * dy);
				t = t < 0 ? 0 : (t > 1 ? 1 : t);
				const TReal d2 = (wx - t * dx) * (wx - t * dx) + (wy - t * dy) * (wy - t * dy);
				best = d2 < best ? d2 : best;
				if ((py[i] > y) != (py[j] > y) && x < px[i] + dx * (y - py[i]) / dy)
					in = !in;
				}
			best = Root(best);
			return ((in ? -best : best) - 0.03) * aM.iA;
			}
		default:
			{
			const TReal dx = aM.iA, dy = aM.iB, w = aM.iWidth;
			const TReal x = aX - w - (dx < 0 ? -dx : 0), y = aY - w - (dy < 0 ? -dy : 0);
			const TReal l2 = dx * dx + dy * dy;
			TReal t = l2 > 0 ? (x * dx + y * dy) / l2 : 0;
			t = t < 0 ? 0 : (t > 1 ? 1 : t);
			return Root((x - t * dx) * (x - t * dx) + (y - t * dy) * (y - t * dy)) - w / 2;
			}
			}
		}

	const CMask* Mask(TInt aKind, TInt aA, TInt aB, TInt aWidth, TRgb aColour)
		{
		const TUint32 colour = aColour.Color16MU();
		for (TInt i = 0; i < iMasks.Count(); i++)
			{
			CMask* const m = iMasks[i];
			if (m->iKind == aKind && m->iA == aA && m->iB == aB && m->iWidth == aWidth && m->iColour == colour)
				return m;
			}
		CMask* m = NULL;
		TRAPD(err, m = MakeL(aKind, aA, aB, aWidth, colour));
		return err == KErrNone ? m : NULL;
		}

	CMask* MakeL(TInt aKind, TInt aA, TInt aB, TInt aWidth, TUint32 aColour)
		{
		CMask* const m = new (ELeave) CMask;
		CleanupStack::PushL(m);
		m->iKind = aKind;
		m->iA = aA;
		m->iB = aB;
		m->iWidth = aWidth;
		m->iColour = aColour;
		const TSize s = aKind == ECorners ? TSize(2 * aA, 2 * aA) : (aKind == ESquircle || aKind == EStar || aKind == ETurn ? TSize(aA, aB) : TSize((aA < 0 ? -aA : aA) + 2 * aWidth, (aB < 0 ? -aB : aB) + 2 * aWidth));
		if (s.iWidth <= 0 || s.iHeight <= 0)
			User::Leave(KErrArgument);
		User::LeaveIfError(m->iBmp.Create(s, EColor16MU));
		User::LeaveIfError(m->iMask.Create(s, EGray256));
		const TInt strideB = CFbsBitmap::ScanLineLength(s.iWidth, EColor16MU);
		const TInt strideM = CFbsBitmap::ScanLineLength(s.iWidth, EGray256);
		const TReal* outer = NULL;
		const TReal* inner = NULL;
		if (aKind == ESquircle)
			{
			outer = EtEdgeLC(aA, aB, 0, 1, 0);
			inner = EtEdgeLC(aA, aB, 0, 1, aWidth);
			}
		m->iBmp.LockHeap();
		TUint8* const b = (TUint8*)m->iBmp.DataAddress();
		TUint8* const a = (TUint8*)m->iMask.DataAddress();
		for (TInt y = 0; y < s.iHeight; y++)
			for (TInt x = 0; x < s.iWidth; x++)
				{
				((TUint32*)(b + y * strideB))[x] = 0xFF000000 | aColour;
				if (outer)
					{
					a[y * strideM + x] = (TUint8)(EtCover(outer, aA, aB, x, y) - (aWidth ? EtCover(inner, aA, aB, x, y) : 0));
					continue;
					}
				TReal d = Distance(*m, x + 0.5, y + 0.5);
				if (aWidth && aKind != ELine && aKind != ETurn)
					d = Abs(d + aWidth / 2.0) - aWidth / 2.0;		// the ring of that width inside the edge
				const TReal cover = 0.5 - d;
				a[y * strideM + x] = (TUint8)(cover <= 0 ? 0 : (cover >= 1 ? 255 : (TInt)(cover * 255 + 0.5)));
				}
		m->iBmp.UnlockHeap();
		if (outer)
			CleanupStack::PopAndDestroy(2);
		if (iMasks.Count() >= KMasks)
			{
			delete iMasks[0];
			iMasks.Remove(0);
			}
		iMasks.AppendL(m);
		CleanupStack::Pop(m);
		return m;
		}

	static void Blit(CBitmapContext& aGc, const TPoint& aAt, const CMask& aM, const TRect& aPart)
		{
		aGc.SetBrushStyle(CGraphicsContext::ENullBrush);
		aGc.BitBltMasked(aAt, &aM.iBmp, aPart, &aM.iMask, ETrue);
		}

	void Round(CBitmapContext& aGc, const TRect& aR, TInt aRadius, TInt aWidth, TRgb aColour, TKind aKind = ECorners)
		{
		const TInt w = aR.Width(), h = aR.Height();
		const TInt r = Min(aRadius, Min(w, h) / 2);
		const CMask* const m = r <= 0 ? NULL : aKind == ESquircle ? Mask(ESquircle, 2 * r, 2 * r, aWidth, aColour) : Mask(ECorners, r, 0, aWidth, aColour);
		const TInt c = m ? r : 0;
		aGc.SetPenStyle(CGraphicsContext::ENullPen);
		aGc.SetBrushStyle(CGraphicsContext::ESolidBrush);
		aGc.SetBrushColor(aColour);
		const TInt t = aWidth ? aWidth : c;
		// top, bottom, and between them the whole middle or the two sides
		Box(aGc, TRect(aR.iTl.iX + c, aR.iTl.iY, aR.iBr.iX - c, aR.iTl.iY + t));
		Box(aGc, TRect(aR.iTl.iX + c, aR.iBr.iY - t, aR.iBr.iX - c, aR.iBr.iY));
		if (aWidth)
			{
			Box(aGc, TRect(aR.iTl.iX, aR.iTl.iY + c, aR.iTl.iX + aWidth, aR.iBr.iY - c));
			Box(aGc, TRect(aR.iBr.iX - aWidth, aR.iTl.iY + c, aR.iBr.iX, aR.iBr.iY - c));
			}
		else
			Box(aGc, TRect(aR.iTl.iX, aR.iTl.iY + c, aR.iBr.iX, aR.iBr.iY - c));
		if (m)
			{
			const TSize q(r, r);
			Blit(aGc, aR.iTl, *m, TRect(TPoint(0, 0), q));
			Blit(aGc, TPoint(aR.iBr.iX - r, aR.iTl.iY), *m, TRect(TPoint(r, 0), q));
			Blit(aGc, TPoint(aR.iTl.iX, aR.iBr.iY - r), *m, TRect(TPoint(0, r), q));
			Blit(aGc, TPoint(aR.iBr.iX - r, aR.iBr.iY - r), *m, TRect(TPoint(r, r), q));
			}
		}

	static void Box(CBitmapContext& aGc, const TRect& aR)
		{
		if (aR.iTl.iX < aR.iBr.iX && aR.iTl.iY < aR.iBr.iY)
			aGc.DrawRect(aR);
		}

	RPointerArray<CMask> iMasks;
	};

#endif
