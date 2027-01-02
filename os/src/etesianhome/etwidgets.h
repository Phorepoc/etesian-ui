// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only
//
// etwidgets.h -- the Widgets view: widgets flow on a grid of four columns (eight on a lying display), each into the first gap that takes it. There is one
// widget of each kind. Which ones, in what order and size is in widgets.txt in the private directory, one line for each: kind, columns, rows.
#ifndef ETWIDGETS_H
#define ETWIDGETS_H

#include "etshapes.h"
#include "etlit.h"
#include "etevents.h"
#include "etweather.h"
#include "etmusic.h"

class MEtWidgetsOwner
	{
public:
	virtual TInt WidgetApps(TInt aWanted) const = 0;				// how many of the most used applications there are, not more than wanted
	virtual TPtrC WidgetAppName(TInt aI) const = 0;
	virtual void WidgetAppIcon(CBitmapContext& aGc, TInt aI, const TRect& aR) const = 0;
	virtual void WidgetCross(CBitmapContext& aGc, const TRect& aR) const = 0;
	virtual void WidgetOpen(TInt aKind, TInt aPart) = 0;			// aPart: which of the applications, switches or stories
	virtual TInt WidgetSwitches() const = 0;
	virtual void WidgetSwitch(CBitmapContext& aGc, TInt aI, const TRect& aR, const CFont& aFont) const = 0;
	virtual CFont* WidgetFont(TInt aPx, TBool aBold) = 0;			// NULL: there is none
	virtual void WidgetFontEnd(CFont* aFont) = 0;
	};

class CEtWidgets : public CBase
	{
public:
	enum TKind { EClock, EHands, EWeather, ECalendar, EMusic, EMostUsed, ESwitches, EFlip, ELcd, EWords, EFeeds, EKinds };
	enum TFace { EBig, EDay, ETitle, EText, EMeta, EFaces };
	enum { KNone = -1, KSizes = 3 };

	CEtWidgets(MEtWidgetsOwner& aOwner, CEtShapes& aShapes, CEtEvents& aEvents, CEtWeather& aWeather, CEtMusic& aMusic)
		: iOwner(aOwner), iShapes(aShapes), iEvents(aEvents), iWeather(aWeather), iMusic(aMusic) { Load(); }
	~CEtWidgets() { EndFonts(); }

	static TPtrC Name(TInt aKind)
		{
		static const TText* const KNames[EKinds] = { _S("Clock"), _S("Clock with hands"), _S("Weather"), _S("Calendar"), _S("Music"), _S("Most used"),
			_S("Switches"), _S("Flip clock"), _S("LCD clock"), _S("Clock in words"), _S("Feeds") };
		return TPtrC(KNames[aKind]);
		}
	// the sizes of a kind in cells, from the smallest; 0 wide = no more
	static TSize Size(TInt aKind, TInt aI)
		{
		static const TInt8 KCells[EKinds][KSizes][2] =
			{
			{ { 2, 1 }, { 4, 2 }, { 0, 0 } }, { { 2, 2 }, { 4, 4 }, { 0, 0 } }, { { 2, 1 }, { 4, 1 }, { 0, 0 } },
			{ { 4, 2 }, { 4, 3 }, { 4, 4 } }, { { 4, 1 }, { 0, 0 }, { 0, 0 } }, { { 4, 1 }, { 4, 2 }, { 0, 0 } },
			{ { 4, 1 }, { 0, 0 }, { 0, 0 } }, { { 4, 2 }, { 0, 0 }, { 0, 0 } }, { { 4, 2 }, { 0, 0 }, { 0, 0 } },
			{ { 4, 2 }, { 0, 0 }, { 0, 0 } }, { { 4, 2 }, { 4, 3 }, { 4, 4 } }
			};
		return aI < 0 || aI >= KSizes ? TSize(0, 0) : TSize(KCells[aKind][aI][0], KCells[aKind][aI][1]);
		}

	// aUnit: 1 dp in 1/256 pixel; aCross: the size of the cross in edit mode
	void Lay(const TSize& aPage, TInt aTop, TInt aUnit, TInt aCross, const CFont* const* aFaces)
		{
		iTop = aTop;
		iUnit = aUnit;
		iCross = aCross;
		iCols = aPage.iWidth > aPage.iHeight ? KWide : KWide / 2;
		iCell = (aPage.iWidth - 2 * Dp(8)) / iCols;
		iLeft = (aPage.iWidth - iCols * iCell) / 2;
		for (TInt i = 0; i < EFaces; i++)
			iFace[i] = aFaces[i];
		Pack();
		Prepare();
		}
	TInt Bottom() const { return iTop + iRows * iCell; }
	TInt Count() const { return iCount; }
	TInt Kind(TInt aI) const { return iW[aI].iKind; }
	TBool Has(TInt aKind) const
		{
		for (TInt i = 0; i < iCount; i++)
			if (iW[i].iKind == aKind)
				return ETrue;
		return EFalse;
		}
	TInt SizeOf(TInt aI) const			// which of the sizes of its kind it has
		{
		for (TInt s = 0; s < KSizes; s++)
			if (Size(iW[aI].iKind, s) == iW[aI].iSize)
				return s;
		return KNone;
		}
	// the place of a widget on the page
	TRect Rect(TInt aI) const
		{
		const TInt gap = Dp(6);
		const TWidget& w = iW[aI];
		return TRect(TPoint(iLeft + w.iAt.iX * iCell + gap, iTop + w.iAt.iY * iCell + gap),
			TSize(Min(w.iSize.iWidth, iCols) * iCell - 2 * gap, w.iSize.iHeight * iCell - 2 * gap));
		}
	TInt At(const TPoint& aP) const
		{
		for (TInt i = 0; i < iCount; i++)
			if (Rect(i).Contains(aP))
				return i;
		return KNone;
		}
	TInt CrossAt(const TPoint& aP) const
		{
		for (TInt i = 0; i < iCount; i++)
			if (CrossOf(Rect(i)).Contains(aP))
				return i;
		return KNone;
		}

	// ---- in edit mode the widget touched last has handles: top left, bottom left, bottom right (the cross has the fourth corner)
	void Pick(TInt aI) { iPicked = aI; }
	TInt Picked() const { return iPicked; }
	TInt HandleAt(const TPoint& aP) const
		{
		for (TInt h = 0; Handled(iPicked) && h < KHandles; h++)
			if (HandleRect(Rect(iPicked), h, Dp(44)).Contains(aP))
				return h;
		return KNone;
		}
	// which of its sizes is the nearest when the handle has come this far; aFrom: the size in cells when it was taken
	TInt SizeBy(TInt aHandle, const TSize& aFrom, const TPoint& aBy) const
		{
		const TInt w = aFrom.iWidth * iCell + (aHandle == EBottomRight ? aBy.iX : -aBy.iX), h = aFrom.iHeight * iCell + (aHandle == ETopLeft ? -aBy.iY : aBy.iY);
		TInt best = KNone, least = KMaxTInt;
		for (TInt s = 0; s < KSizes && Size(iW[iPicked].iKind, s).iWidth; s++)
			{
			const TSize n(Size(iW[iPicked].iKind, s));
			const TInt away = Abs(n.iWidth * iCell - w) + Abs(n.iHeight * iCell - h);
			if (away < least)
				{
				least = away;
				best = s;
				}
			}
		return best;
		}
	TSize Cells(TInt aI) const { return iW[aI].iSize; }

	void Add(TInt aKind)
		{
		if (iCount >= EKinds || Has(aKind))
			return;
		iW[iCount].iKind = aKind;
		iW[iCount++].iSize = Size(aKind, Size(aKind, 1).iWidth && aKind != ECalendar && aKind != EMostUsed && aKind != EHands && aKind != EFeeds ? 1 : 0);
		Changed();
		}
	void Remove(TInt aI)
		{
		for (TInt i = aI; i + 1 < iCount; i++)
			iW[i] = iW[i + 1];
		iCount--;
		iPicked = KNone;
		Changed();
		}
	void SetSize(TInt aI, TInt aSize)
		{
		if (!Size(iW[aI].iKind, aSize).iWidth)
			return;
		iW[aI].iSize = Size(iW[aI].iKind, aSize);
		Changed();
		}
	void Move(TInt aFrom, TInt aTo)
		{
		const TWidget w = iW[aFrom];
		for (TInt i = aFrom; i < aTo; i++)
			iW[i] = iW[i + 1];
		for (TInt i = aFrom; i > aTo; i--)
			iW[i] = iW[i - 1];
		iW[aTo] = w;
		iPicked = aTo;
		Changed();
		}

	// aDragged is drawn last, moved by aBy
	void Draw(CBitmapContext& aGc, TInt aScroll, TInt aFrom, TInt aTo, TBool aEdit, TInt aDragged, const TPoint& aBy) const
		{
		for (TInt i = 0; i < iCount; i++)
			if (i != aDragged)
				DrawOne(aGc, i, TPoint(0, -aScroll), aFrom, aTo, aEdit);
		if (aDragged >= 0 && aDragged < iCount)
			DrawOne(aGc, aDragged, aBy - TPoint(0, aScroll), aFrom, aTo, aEdit);
		}
	void Tap(const TPoint& aP)
		{
		const TInt i = At(aP);
		if (i == KNone)
			return;
		const TRect r(Rect(i));
		TInt part = 0;
		if (iW[i].iKind == EMusic && iMusic.There())
			{
			const TInt b = iMusic.At(aP, Inner(r), iUnit);
			if (b >= 0)
				{
				iMusic.Tap(b);
				return;
				}
			}
		if (iW[i].iKind == EMostUsed)
			{
			const TSize n(Slots(i));
			part = (aP.iY - r.iTl.iY) * n.iHeight / r.Height() * n.iWidth + (aP.iX - r.iTl.iX) * n.iWidth / r.Width();
			if (part >= iOwner.WidgetApps(n.iWidth * n.iHeight))
				return;
			}
		if (iW[i].iKind == ESwitches)
			{
			const TInt n = iOwner.WidgetSwitches();
			part = (aP.iX - r.iTl.iX) * Max(1, n) / r.Width();
			if (part >= n)
				return;
			}
		if (iW[i].iKind == EFeeds)
			{
			// the story under the finger; the head and the empty place open the program
			const TRect in(Inside(r));
			part = aP.iY < StoryTop(in) ? KNone : (aP.iY - StoryTop(in)) / StoryHeight();
			if (part >= 0 && (!iEvents.Feed(part) || StoryTop(in) + (part + 1) * StoryHeight() > in.iBr.iY))
				part = KNone;
			}
		iOwner.WidgetOpen(iW[i].iKind, part);
		}

private:
	enum { KWide = 8, KMaxRows = 32, KHandles = 3 };
	enum { ETopLeft, EBottomLeft, EBottomRight };
	struct TWidget { TInt iKind; TSize iSize; TPoint iAt; };

	TInt Dp(TInt aDp) const { return (aDp * iUnit + 128) >> 8; }
	TSize Slots(TInt aI) const { return TSize(Min(iW[aI].iSize.iWidth, iCols), iW[aI].iSize.iHeight); }
	TRect Inner(const TRect& aR) const { return TRect(aR.iTl.iX + Dp(10), aR.iTl.iY, aR.iBr.iX - Dp(6), aR.iBr.iY); }
	TRect CrossOf(const TRect& aR) const { return TRect(TPoint(aR.iBr.iX - iCross * 3 / 4, aR.iTl.iY - iCross / 4), TSize(iCross, iCross)); }

	TBool Handled(TInt aI) const { return aI >= 0 && aI < iCount && Size(iW[aI].iKind, 1).iWidth; }
	static TRect HandleRect(const TRect& aR, TInt aHandle, TInt aSide)
		{
		const TPoint c(aHandle == EBottomRight ? aR.iBr.iX : aR.iTl.iX, aHandle == ETopLeft ? aR.iTl.iY : aR.iBr.iY);
		return TRect(c - TPoint(aSide / 2, aSide / 2), TSize(aSide, aSide));
		}

	void Changed()
		{
		Pack();
		Prepare();
		Save();
		}
	void Pack()
		{
		TUint32 taken[KMaxRows];
		Mem::FillZ(taken, sizeof(taken));
		iRows = 0;
		for (TInt i = 0; i < iCount; i++)
			{
			TWidget& w = iW[i];
			const TInt cols = Min(w.iSize.iWidth, iCols), rows = w.iSize.iHeight;
			TBool placed = EFalse;
			for (TInt y = 0; y + rows <= KMaxRows && !placed; y++)
				for (TInt x = 0; x + cols <= iCols && !placed; x++)
					{
					const TUint32 bits = ((1u << cols) - 1) << x;
					TBool free = ETrue;
					for (TInt r = y; r < y + rows; r++)
						free = free && !(taken[r] & bits);
					if (!free)
						continue;
					for (TInt r = y; r < y + rows; r++)
						taken[r] |= bits;
					w.iAt = TPoint(x, y);
					iRows = Max(iRows, y + rows);
					placed = ETrue;
					}
			}
		}

	// ---- what the clocks with a body of their own need: the lit plates in their size and large digits
	struct TPlate { CFbsBitmap iBmp, iMask; TSize iSize; };
	void Plate(TInt aI, const TSize& aSize, TInt aRadius, TUint32 aTop, TUint32 aMid, TUint32 aBottom, TUint32 aRim)
		{
		TPlate& p = iPlate[aI];
		if (p.iSize == aSize)
			return;
		p.iSize = TSize();
		TRAPD(r, MakeLitL(p.iBmp, p.iMask, aSize.iWidth, aSize.iHeight, aRadius, 0, aTop, aMid, aBottom, aRim, aRim));
		if (r == KErrNone)
			p.iSize = aSize;
		}
	void DrawPlate(CBitmapContext& aGc, TInt aI, const TPoint& aAt) const
		{
		const TPlate& p = iPlate[aI];
		if (!p.iSize.iWidth)
			return;
		aGc.SetBrushStyle(CGraphicsContext::ENullBrush);
		aGc.BitBltMasked(aAt, &p.iBmp, TRect(p.iSize), &p.iMask, ETrue);
		}
	void Font(TInt aI, TInt aPx, TBool aBold)
		{
		if (iOwnPx[aI] == aPx)
			return;
		if (iOwn[aI])
			iOwner.WidgetFontEnd(iOwn[aI]);
		iOwn[aI] = iOwner.WidgetFont(aPx, aBold);
		iOwnPx[aI] = aPx;
		}
	void EndFonts()
		{
		for (TInt i = 0; i < EOwn; i++)
			if (iOwn[i])
				iOwner.WidgetFontEnd(iOwn[i]);
		}
	const CFont* Own(TInt aI) const { return iOwn[aI] ? iOwn[aI] : iFace[EDay]; }
	void Prepare()
		{
		for (TInt i = 0; i < iCount; i++)
			{
			const TSize s(Rect(i).Size());
			switch (iW[i].iKind)
				{
			case EFlip:
				Plate(EPFlip, FlipTile(s), Dp(16), 0x484A4F, 0x111214, 0x000000, 0x000000);
				Font(EOFlip, Min(s.iHeight * 50 / 100, s.iWidth * 242 / 1000), ETrue);
				break;
			case ELcd:
				Plate(EPFrame, s, Dp(14), 0x5A5B60, 0x2A2B2E, 0x0E0E10, 0x000000);
				Plate(EPGlass, TSize(s.iWidth - 2 * Dp(8), s.iHeight - 2 * Dp(8)), Dp(8), 0x2A2B2E, KNoMid, 0x050506, 0x46474B);
				Font(EOLcd, Min(Min(s.iHeight * 334 / 1000, s.iWidth * 161 / 1000), Dp(56)), EFalse);
				Plate(EPDigit, LcdTile(), Dp(6), 0x1E1F22, 0x111214, 0x1A1B1D, 0x050506);
				break;
			case EWords:
				Font(EOHour, Min(Min(s.iHeight * 43 / 100, s.iWidth / 5), Dp(72)), EFalse);
				Font(EOMinute, Min(Min(s.iHeight * 24 / 100, s.iWidth * 115 / 1000), Dp(40)), EFalse);
				Font(EODate, Min(Min(s.iHeight * 155 / 1000, s.iWidth * 75 / 1000), Dp(26)), EFalse);
				break;
			default:
				break;
				}
			}
		}
	TSize FlipTile(const TSize& aAll) const { return TSize((aAll.iWidth - 2 * Dp(2) - Dp(6)) / 2, aAll.iHeight - Dp(2) - Dp(5)); }
	TSize LcdTile() const
		{
		const CFont* const f = Own(EOLcd);
		return TSize(2 * f->TextWidthInPixels(_L("0")) + 2 * Dp(8), f->HeightInPixels() + Dp(6));
		}
	TRect Inside(const TRect& aR) const { return TRect(aR.iTl.iX + Dp(14), aR.iTl.iY + Dp(8), aR.iBr.iX - Dp(14), aR.iBr.iY - Dp(8)); }
	TInt StoryTop(const TRect& aIn) const { return aIn.iTl.iY + iFace[EMeta]->HeightInPixels() + Dp(9); }
	TInt StoryHeight() const { return iFace[EText]->HeightInPixels() + iFace[EMeta]->HeightInPixels() + Dp(5); }

	static void File(TFileName& aName)
		{
		CCoeEnv::Static()->FsSession().PrivatePath(aName);
		aName.Insert(0, _L("C:"));
		aName.Append(_L("widgets.txt"));
		}
	void Load()
		{
		RFs& fs = CCoeEnv::Static()->FsSession();
		TFileName name;
		File(name);
		RFile f;
		TBuf8<256> t;
		if (f.Open(fs, name, EFileRead) == KErrNone)
			{
			f.Read(t);
			f.Close();
			}
		else
			t.Copy(_L8("0 4 2\n2 4 1\n3 4 2\n4 4 1\n5 4 1\n"));
		TLex8 lex(t);
		TInt kind = 0, cols = 0, rows = 0;
		for (;;)
			{
			lex.SkipSpace();
			if (lex.Val(kind) != KErrNone) break;
			lex.SkipSpace();
			if (lex.Val(cols) != KErrNone) break;
			lex.SkipSpace();
			if (lex.Val(rows) != KErrNone) break;
			if (kind < 0 || kind >= EKinds || Has(kind))
				continue;
			TSize s(0, 0);
			for (TInt i = 0; i < KSizes; i++)
				if (Size(kind, i) == TSize(cols, rows))
					s = TSize(cols, rows);
			iW[iCount].iKind = kind;
			iW[iCount++].iSize = s.iWidth ? s : Size(kind, 0);
			}
		}
	void Save()
		{
		RFs& fs = CCoeEnv::Static()->FsSession();
		TFileName name;
		File(name);
		fs.MkDirAll(name);
		TBuf8<256> t;
		for (TInt i = 0; i < iCount; i++)
			t.AppendFormat(_L8("%d %d %d\n"), iW[i].iKind, iW[i].iSize.iWidth, iW[i].iSize.iHeight);
		RFile f;
		if (f.Replace(fs, name, EFileWrite) != KErrNone)
			return;
		f.Write(t);
		f.Close();
		}

	// one line of text, cut with dots where it is too long
	static void Text(CBitmapContext& aGc, const CFont* aFont, const TDesC& aText, const TRect& aR, TUint32 aColour, CGraphicsContext::TTextAlign aAlign = CGraphicsContext::ELeft)
		{
		TBuf<128> t(aText.Left(128));
		if (aFont->TextWidthInPixels(t) > aR.Width())
			{
			const TInt dots = aFont->CharWidthInPixels(0x2026);
			t.SetLength(Max(0, aFont->TextCount(t, aR.Width() - dots)));
			if (t.Length() < t.MaxLength())
				t.Append(TChar(0x2026));
			}
		aGc.UseFont(aFont);
		aGc.SetBrushStyle(CGraphicsContext::ENullBrush);
		aGc.SetPenStyle(CGraphicsContext::ESolidPen);
		aGc.SetPenColor(Colour(aColour));
		EtDrawText(aGc, *aFont, t, aR, (aR.Height() - aFont->HeightInPixels()) / 2 + aFont->AscentInPixels(), aAlign);
		aGc.DiscardFont();
		aGc.SetPenStyle(CGraphicsContext::ENullPen);
		}
	static TRgb Colour(TUint32 aRgb) { return TRgb((aRgb >> 16) & 0xFF, (aRgb >> 8) & 0xFF, aRgb & 0xFF); }
	static TRect Row(const TRect& aR, TInt& aY, const CFont* aFont)
		{
		const TRect r(aR.iTl.iX, aY, aR.iBr.iX, aY + aFont->HeightInPixels());
		aY = r.iBr.iY;
		return r;
		}
	static void Now(TTime& aNow, TDes& aTime, TDes& aDate)
		{
		aNow.HomeTime();
		TRAP_IGNORE(aNow.FormatL(aTime, _L("%J%:1%T%+B")));
		TRAP_IGNORE(aNow.FormatL(aDate, _L("%F%E %*D %N")));
		}

	void DrawOne(CBitmapContext& aGc, TInt aI, const TPoint& aBy, TInt aFrom, TInt aTo, TBool aEdit) const
		{
		TRect r(Rect(aI));
		r.Move(aBy);
		if (r.iBr.iY <= aFrom || r.iTl.iY - iCross >= aTo)
			return;
		const TInt kind = iW[aI].iKind;
		if (kind != EClock && kind != EHands && kind != EFlip && kind != ELcd && kind != EWords)
			iShapes.Fill(aGc, r, Dp(12), Colour(0x1C1C1C));
		switch (kind)
			{
		case EClock: DrawClock(aGc, r); break;
		case EHands: DrawHands(aGc, r); break;
		case EWeather: DrawWeather(aGc, r); break;
		case ECalendar: DrawCalendar(aGc, r); break;
		case EMusic: iMusic.Draw(aGc, Inner(r), iUnit, Dp(44), *iFace[ETitle], *iFace[EText]); break;
		case ESwitches: DrawSwitches(aGc, r); break;
		case EFlip: DrawFlip(aGc, r); break;
		case ELcd: DrawLcd(aGc, r); break;
		case EWords: DrawWords(aGc, r); break;
		case EFeeds: DrawFeeds(aGc, r); break;
		default: DrawApps(aGc, r, Slots(aI)); break;
			}
		if (aEdit)
			{
			iShapes.Outline(aGc, r, Dp(14), Max(1, Dp(2)), Colour(0x4591FF));
			iOwner.WidgetCross(aGc, CrossOf(r));
			for (TInt h = 0; aI == iPicked && Handled(aI) && h < KHandles; h++)
				{
				iShapes.Squircle(aGc, HandleRect(r, h, Dp(22)), 0, Colour(0xFFFFFF));
				iShapes.Squircle(aGc, HandleRect(r, h, Dp(22) - 2 * Max(1, Dp(2))), 0, Colour(0x4591FF));
				}
			}
		}
	void DrawClock(CBitmapContext& aGc, const TRect& aR) const
		{
		TTime now;
		TBuf<16> time;
		TBuf<48> date;
		Now(now, time, date);
		const TBool big = aR.Height() >= iFace[EBig]->HeightInPixels() + iFace[ETitle]->HeightInPixels() && aR.Width() >= iFace[EBig]->TextWidthInPixels(time);
		const CFont* const f = iFace[big ? EBig : EDay];
		const CFont* const g = iFace[big ? EText : EMeta];
		TInt y = aR.iTl.iY + (aR.Height() - f->HeightInPixels() - g->HeightInPixels()) / 2;
		Text(aGc, f, time, Row(aR, y, f), 0xFFFFFF, CGraphicsContext::ECenter);
		Text(aGc, g, date, Row(aR, y, g), 0xD0D0D0, CGraphicsContext::ECenter);
		}
	static TPoint Hand(const TPoint& aC, TInt aLength, TReal aTurn)
		{
		TReal s = 0, c = 0;
		Math::Sin(s, aTurn * 2 * KPi);
		Math::Cos(c, aTurn * 2 * KPi);
		return TPoint(aC.iX + (TInt)(s * aLength + (s < 0 ? -0.5 : 0.5)), aC.iY - (TInt)(c * aLength + (c < 0 ? -0.5 : 0.5)));
		}
	void DrawHands(CBitmapContext& aGc, const TRect& aR) const
		{
		TTime now;
		TBuf<16> time;
		TBuf<48> date;
		Now(now, time, date);
		const CFont* const f = iFace[EMeta];
		if (f->TextWidthInPixels(date) > aR.Width() - Dp(12))
			{
			TRAP_IGNORE(now.FormatL(date, _L("%F%*E %*D %*N")));
			}
		const TInt label = f->HeightInPixels() + Dp(6), d = Min(aR.Width() - Dp(8), aR.Height() - label - Dp(4)), half = d / 2;
		const TPoint c(aR.iTl.iX + aR.Width() / 2, aR.iTl.iY + Dp(4) + half);
		iShapes.Outline(aGc, TRect(c - TPoint(half, half), TSize(2 * half, 2 * half)), half, Max(1, Dp(2)), Colour(0x505050));
		for (TInt i = 0; i < 12; i++)
			iShapes.Line(aGc, Hand(c, half - Dp(i % 3 ? 9 : 12), i / 12.0), Hand(c, half - Dp(6), i / 12.0), Max(1, Dp(i % 3 ? 1 : 2)), Colour(i % 3 ? 0x8C8C8C : 0xFFFFFF));
		const TDateTime t(now.DateTime());
		iShapes.Line(aGc, c, Hand(c, half * 50 / 100, (t.Hour() % 12 + t.Minute() / 60.0) / 12), Dp(4), Colour(0xFFFFFF));
		iShapes.Line(aGc, c, Hand(c, half * 74 / 100, t.Minute() / 60.0), Dp(3), Colour(0xFFFFFF));
		iShapes.Fill(aGc, TRect(c - TPoint(Dp(4), Dp(4)), TSize(2 * Dp(4), 2 * Dp(4))), Dp(4), Colour(0x4591FF));
		Text(aGc, f, date, TRect(aR.iTl.iX, aR.iBr.iY - f->HeightInPixels() - Dp(2), aR.iBr.iX, aR.iBr.iY - Dp(2)), 0xD0D0D0, CGraphicsContext::ECenter);
		}
	void DrawWeather(CBitmapContext& aGc, const TRect& aR) const
		{
		const TInt side = Dp(aR.Width() > Dp(240) ? 16 : 8);
		TInt right = aR.iBr.iX - side, left = aR.iTl.iX + side;
		if (iWeather.Known())
			{
			TBuf<16> deg;
			deg.Format(_L("%d\x00B0"), iWeather.Degrees());
			const TInt w = iFace[EDay]->TextWidthInPixels(deg), icon = Min(aR.Height() - Dp(12), Dp(56));
			Text(aGc, iFace[EDay], deg, TRect(right - w, aR.iTl.iY, right, aR.iBr.iY), 0xFFFFFF);
			iWeather.DrawSky(aGc, TPoint(left, aR.iTl.iY + (aR.Height() - icon) / 2), icon);
			right -= w + Dp(8);
			left += icon + Dp(14);
			}
		if (right - left < Dp(40))
			return;
		if (iWeather.HasPlace())
			Text(aGc, iFace[ETitle], iWeather.PlaceName(), TRect(left, aR.iTl.iY, right, aR.iBr.iY), 0xFFFFFF);
		else
			Text(aGc, iFace[ETitle], _L("Set the place"), TRect(left, aR.iTl.iY, right, aR.iBr.iY), 0x8C8C8C);
		}
	void DrawCalendar(CBitmapContext& aGc, const TRect& aR) const
		{
		TTime now;
		TBuf<16> time;
		TBuf<48> date;
		Now(now, time, date);
		const TRect in(aR.iTl.iX + Dp(14), aR.iTl.iY + Dp(8), aR.iBr.iX - Dp(14), aR.iBr.iY - Dp(8));
		TInt y = in.iTl.iY;
		Text(aGc, iFace[EMeta], date, Row(in, y, iFace[EMeta]), 0x8C8C8C);
		y += Dp(4);
		aGc.SetBrushStyle(CGraphicsContext::ESolidBrush);
		aGc.SetBrushColor(Colour(0x393839));
		aGc.DrawRect(TRect(in.iTl.iX, y, in.iBr.iX, y + Max(1, Dp(1))));
		y += Dp(5);
		const TInt high = iFace[EText]->HeightInPixels() + iFace[EMeta]->HeightInPixels();
		if (!iEvents.OfDay(0))
			{
			Text(aGc, iFace[EText], _L("No events"), TRect(in.iTl.iX, y, in.iBr.iX, in.iBr.iY), 0x8C8C8C, CGraphicsContext::ECenter);
			return;
			}
		for (TInt i = 0; y + high <= in.iBr.iY; i++)
			{
			const CEtEvent* const e = iEvents.OfDay(i);
			if (!e)
				break;
			Text(aGc, iFace[EText], e->iTitle, Row(in, y, iFace[EText]), 0xFFFFFF);
			TBuf<32> when(_L("All day"));
			if (!e->iAllDay)
				{
				TRAP_IGNORE(e->iTime.FormatL(when, _L("%J%:1%T%+B")));
				}
			Text(aGc, iFace[EMeta], when, Row(in, y, iFace[EMeta]), 0x8C8C8C);
			y += Dp(5);
			}
		}
	void DrawSwitches(CBitmapContext& aGc, const TRect& aR) const
		{
		const TInt n = iOwner.WidgetSwitches();
		for (TInt i = 0; i < n; i++)
			iOwner.WidgetSwitch(aGc, i, TRect(aR.iTl.iX + aR.Width() * i / n, aR.iTl.iY, aR.iTl.iX + aR.Width() * (i + 1) / n, aR.iBr.iY), *iFace[EMeta]);
		}
	// the hours as the phone is set, 12 or 24; the minutes always in two digits
	static void Digits(TBuf<8>& aHours, TBuf<8>& aMinutes)
		{
		TTime now;
		now.HomeTime();
		const TDateTime t(now.DateTime());
		TInt h = t.Hour();
		if (TLocale().TimeFormat() == ETime12)
			h = h % 12 ? h % 12 : 12;
		aHours.Format(_L("%02d"), h);
		aMinutes.Format(_L("%02d"), t.Minute());
		}
	void Middle(CBitmapContext& aGc, const CFont* aFont, const TDesC& aText, const TRect& aR, TUint32 aColour) const
		{
		// digits have no descent: what is seen stands in the middle
		aGc.UseFont(aFont);
		aGc.SetBrushStyle(CGraphicsContext::ENullBrush);
		aGc.SetPenStyle(CGraphicsContext::ESolidPen);
		aGc.SetPenColor(Colour(aColour));
		EtDrawText(aGc, *aFont, aText, aR, (aR.Height() + aFont->AscentInPixels() * 9 / 10) / 2, CGraphicsContext::ECenter);
		aGc.DiscardFont();
		aGc.SetPenStyle(CGraphicsContext::ENullPen);
		}
	void DrawFlip(CBitmapContext& aGc, const TRect& aR) const
		{
		TBuf<8> part[2];
		Digits(part[0], part[1]);
		const TSize tile(FlipTile(aR.Size()));
		for (TInt i = 0; i < 2; i++)
			{
			const TRect t(TPoint(aR.iTl.iX + Dp(2) + i * (tile.iWidth + Dp(6)), aR.iTl.iY + Dp(2)), tile);
			DrawPlate(aGc, EPFlip, t.iTl);
			Middle(aGc, Own(EOFlip), part[i], t, 0xFFFFFF);
			// the hinge and its pins
			const TInt mid = (t.iTl.iY + t.iBr.iY) / 2;
			aGc.SetBrushStyle(CGraphicsContext::ESolidBrush);
			aGc.SetBrushColor(Colour(0x000000));
			aGc.DrawRect(TRect(t.iTl.iX, mid, t.iBr.iX, mid + Max(1, Dp(1))));
			aGc.SetBrushColor(Colour(0xC8C9CE));
			aGc.DrawRect(TRect(TPoint(t.iTl.iX, mid - Dp(6)), TSize(Dp(4), Dp(12))));
			aGc.DrawRect(TRect(TPoint(t.iBr.iX - Dp(4), mid - Dp(6)), TSize(Dp(4), Dp(12))));
			if (i)
				{
				TTime now;
				now.HomeTime();
				TBuf<48> date;
				TRAP_IGNORE(now.FormatL(date, _L("%F%*E %*N %*D")));
				const TInt h = iFace[EMeta]->HeightInPixels(), low = t.iBr.iY - Min(Dp(10), t.Height() * 6 / 100);
				Text(aGc, iFace[EMeta], date, TRect(t.iTl.iX + Dp(6), low - h, t.iBr.iX - Dp(6), low), 0x9A9BA0, CGraphicsContext::ECenter);
				}
			}
		}
	void DrawLcd(CBitmapContext& aGc, const TRect& aR) const
		{
		TBuf<8> part[2];
		Digits(part[0], part[1]);
		TTime now;
		now.HomeTime();
		TBuf<48> date;
		TRAP_IGNORE(now.FormatL(date, _L("%D%M%Y%/0%1%/1%2%/2%3")));
		DrawPlate(aGc, EPFrame, aR.iTl);
		DrawPlate(aGc, EPGlass, aR.iTl + TPoint(Dp(8), Dp(8)));
		const CFont* const f = Own(EOLcd);
		const TSize tile(LcdTile());
		const TInt colon = f->TextWidthInPixels(_L(":")) + 2 * Dp(3), small = iFace[EMeta]->TextWidthInPixels(date) + 2 * Dp(5);
		const TBool dated = aR.Width() > Dp(300) && 2 * tile.iWidth + colon + Dp(10) + small <= aR.Width() - 2 * Dp(18);
		const TInt all = 2 * tile.iWidth + colon + (dated ? Dp(10) + small : 0);
		TInt x = aR.iTl.iX + (aR.Width() - all) / 2;
		const TInt y = aR.iTl.iY + (aR.Height() - tile.iHeight) / 2;
		const TUint32 green = 0x23B14D;
		DrawPlate(aGc, EPDigit, TPoint(x, y));
		Middle(aGc, f, part[0], TRect(TPoint(x, y), tile), green);
		x += tile.iWidth;
		Middle(aGc, f, _L(":"), TRect(TPoint(x, y), TSize(colon, tile.iHeight)), green);
		x += colon;
		DrawPlate(aGc, EPDigit, TPoint(x, y));
		Middle(aGc, f, part[1], TRect(TPoint(x, y), tile), green);
		if (dated)
			{
			const TInt h = iFace[EMeta]->HeightInPixels() + 2 * Dp(2);
			const TRect d(TPoint(x + tile.iWidth + Dp(10), y + tile.iHeight - h), TSize(small, h));
			iShapes.Fill(aGc, d, Dp(3), Colour(0x0B140D));
			Text(aGc, iFace[EMeta], date, d, green, CGraphicsContext::ECenter);
			}
		}
	static void Words(TInt aN, TDes& aOut)
		{
		static const TText* const KOnes[20] = { _S("Zero"), _S("One"), _S("Two"), _S("Three"), _S("Four"), _S("Five"), _S("Six"), _S("Seven"), _S("Eight"), _S("Nine"), _S("Ten"),
			_S("Eleven"), _S("Twelve"), _S("Thirteen"), _S("Fourteen"), _S("Fifteen"), _S("Sixteen"), _S("Seventeen"), _S("Eighteen"), _S("Nineteen") };
		static const TText* const KTens[6] = { _S(""), _S(""), _S("Twenty"), _S("Thirty"), _S("Forty"), _S("Fifty") };
		aOut.Copy(TPtrC(aN < 20 ? KOnes[aN] : KTens[aN / 10]));
		if (aN >= 20 && aN % 10)
			{
			TBuf<12> one(TPtrC(KOnes[aN % 10]));
			one.LowerCase();
			aOut.Append('-');
			aOut.Append(one);
			}
		}
	void DrawWords(CBitmapContext& aGc, const TRect& aR) const
		{
		TTime now;
		now.HomeTime();
		const TDateTime t(now.DateTime());
		TBuf<24> hour, minute(_L("O'clock"));
		Words(t.Hour() % 12 ? t.Hour() % 12 : 12, hour);
		if (t.Minute())
			Words(t.Minute(), minute);
		TBuf<48> date;
		TRAP_IGNORE(now.FormatL(date, _L("%F%E %*D %N")));
		const CFont* const h = Own(EOHour);
		const CFont* const m = Own(EOMinute);
		const CFont* const d = Own(EODate);
		const TInt gap = Min(Dp(10), aR.Height() * 6 / 100);
		const TRect in(aR.iTl.iX + Dp(16), aR.iTl.iY, aR.iBr.iX, aR.iBr.iY);
		TInt y = in.iTl.iY + Max(0, (in.Height() - h->HeightInPixels() - m->HeightInPixels() - gap - d->HeightInPixels()) / 2);
		Text(aGc, h, hour, Row(in, y, h), 0xFFFFFF);
		Text(aGc, m, minute, Row(in, y, m), 0xE0287A);
		y += gap;
		Text(aGc, d, date, Row(in, y, d), 0xFFFFFF);
		}
	// the unread stories of Etesian Feeds, the newest first
	void DrawFeeds(CBitmapContext& aGc, const TRect& aR) const
		{
		const TRect in(Inside(aR));
		TInt y = in.iTl.iY;
		Text(aGc, iFace[EMeta], _L("Feeds"), Row(in, y, iFace[EMeta]), 0x8C8C8C);
		y += Dp(4);
		aGc.SetBrushStyle(CGraphicsContext::ESolidBrush);
		aGc.SetBrushColor(Colour(0x393839));
		aGc.DrawRect(TRect(in.iTl.iX, y, in.iBr.iX, y + Max(1, Dp(1))));
		y = StoryTop(in);
		if (!iEvents.Feed(0))
			{
			Text(aGc, iFace[EText], _L("No posts yet"), TRect(in.iTl.iX, y, in.iBr.iX, in.iBr.iY), 0x8C8C8C, CGraphicsContext::ECenter);
			return;
			}
		TTime now;
		now.HomeTime();
		for (TInt i = 0; y + StoryHeight() <= in.iBr.iY; i++)
			{
			const CEtEvent* const e = iEvents.Feed(i);
			if (!e)
				break;
			TInt at = y;
			Text(aGc, iFace[EText], e->iText, Row(in, at, iFace[EText]), 0xFFFFFF);
			TBuf<32> when;
			const TBool today = e->iTime.DayNoInYear() == now.DayNoInYear() && e->iTime.DateTime().Year() == now.DateTime().Year();
			TRAP_IGNORE(e->iTime.FormatL(when, today ? _L("%J%:1%T%+B") : _L("%F%*D %*N")));
			TBuf<128> meta(e->iTitle.Left(90));
			meta.Append(_L(" \x00B7 "));
			meta.Append(when);
			Text(aGc, iFace[EMeta], meta, Row(in, at, iFace[EMeta]), 0x8C8C8C);
			y += StoryHeight();
			}
		}
	void DrawApps(CBitmapContext& aGc, const TRect& aR, const TSize& aN) const
		{
		const TInt there = iOwner.WidgetApps(aN.iWidth * aN.iHeight), w = aR.Width() / aN.iWidth, h = aR.Height() / aN.iHeight;
		const TInt label = Dp(2) + iFace[EMeta]->HeightInPixels(), icon = Min(Dp(40), h - label - Dp(10)), all = icon + label;
		for (TInt i = 0; i < there; i++)
			{
			const TRect cell(TPoint(aR.iTl.iX + i % aN.iWidth * w, aR.iTl.iY + i / aN.iWidth * h), TSize(w, h));
			const TInt y = cell.iTl.iY + (h - all) / 2;
			iOwner.WidgetAppIcon(aGc, i, TRect(TPoint(cell.iTl.iX + (w - icon) / 2, y), TSize(icon, icon)));
			Text(aGc, iFace[EMeta], iOwner.WidgetAppName(i), TRect(cell.iTl.iX + Dp(3), y + icon + Dp(2), cell.iBr.iX - Dp(3), y + all), 0xFFFFFF, CGraphicsContext::ECenter);
			}
		}

	MEtWidgetsOwner& iOwner;
	CEtShapes& iShapes;
	CEtEvents& iEvents;
	CEtWeather& iWeather;
	CEtMusic& iMusic;
	TWidget iW[EKinds];
	TInt iCount = 0, iRows = 0, iCols = KWide / 2, iCell = 1, iLeft = 0, iTop = 0, iUnit = 256, iCross = 0;
	const CFont* iFace[EFaces];
	enum { EPFlip, EPFrame, EPGlass, EPDigit, EPlates };
	enum { EOFlip, EOLcd, EOHour, EOMinute, EODate, EOwn };
	TPlate iPlate[EPlates];
	CFont* iOwn[EOwn] = {};
	TInt iOwnPx[EOwn] = {};
	TInt iPicked = KNone;
	};

#endif
