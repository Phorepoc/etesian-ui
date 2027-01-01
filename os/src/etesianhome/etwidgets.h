// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only
//
// etwidgets.h -- the Widgets view: widgets flow on a grid of four columns (eight on a lying display), each into the first gap that takes it. There is one
// widget of each kind. Which ones, in what order and size is in widgets.txt in the private directory, one line for each: kind, columns, rows.
#ifndef ETWIDGETS_H
#define ETWIDGETS_H

#include "etshapes.h"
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
	virtual void WidgetOpen(TInt aKind, TInt aPart) = 0;			// aPart: which of the applications
	};

class CEtWidgets : public CBase
	{
public:
	enum TKind { EClock, EHands, EWeather, ECalendar, EMusic, EMostUsed, EKinds };
	enum TFace { EBig, EDay, ETitle, EText, EMeta, EFaces };
	enum { KNone = -1, KSizes = 3 };

	CEtWidgets(MEtWidgetsOwner& aOwner, CEtShapes& aShapes, CEtEvents& aEvents, CEtWeather& aWeather, CEtMusic& aMusic)
		: iOwner(aOwner), iShapes(aShapes), iEvents(aEvents), iWeather(aWeather), iMusic(aMusic) { Load(); }

	static TPtrC Name(TInt aKind)
		{
		static const TText* const KNames[EKinds] = { _S("Clock"), _S("Clock with hands"), _S("Weather"), _S("Calendar"), _S("Music"), _S("Most used") };
		return TPtrC(KNames[aKind]);
		}
	// the sizes of a kind in cells, from the smallest; 0 wide = no more
	static TSize Size(TInt aKind, TInt aI)
		{
		static const TInt8 KCells[EKinds][KSizes][2] =
			{
			{ { 2, 1 }, { 4, 2 }, { 0, 0 } }, { { 2, 2 }, { 4, 4 }, { 0, 0 } }, { { 2, 1 }, { 4, 1 }, { 0, 0 } },
			{ { 4, 2 }, { 4, 3 }, { 4, 4 } }, { { 4, 1 }, { 0, 0 }, { 0, 0 } }, { { 4, 1 }, { 4, 2 }, { 0, 0 } }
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

	void Add(TInt aKind)
		{
		if (iCount >= EKinds || Has(aKind))
			return;
		iW[iCount].iKind = aKind;
		iW[iCount++].iSize = Size(aKind, Size(aKind, 1).iWidth && aKind != ECalendar && aKind != EMostUsed && aKind != EHands ? 1 : 0);
		Changed();
		}
	void Remove(TInt aI)
		{
		for (TInt i = aI; i + 1 < iCount; i++)
			iW[i] = iW[i + 1];
		iCount--;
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
		iOwner.WidgetOpen(iW[i].iKind, part);
		}

private:
	enum { KWide = 8, KMaxRows = 32 };
	struct TWidget { TInt iKind; TSize iSize; TPoint iAt; };

	TInt Dp(TInt aDp) const { return (aDp * iUnit + 128) >> 8; }
	TSize Slots(TInt aI) const { return TSize(Min(iW[aI].iSize.iWidth, iCols), iW[aI].iSize.iHeight); }
	TRect Inner(const TRect& aR) const { return TRect(aR.iTl.iX + Dp(10), aR.iTl.iY, aR.iBr.iX - Dp(6), aR.iBr.iY); }
	TRect CrossOf(const TRect& aR) const { return TRect(TPoint(aR.iBr.iX - iCross * 3 / 4, aR.iTl.iY - iCross / 4), TSize(iCross, iCross)); }

	void Changed()
		{
		Pack();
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
		if (kind != EClock && kind != EHands)
			iShapes.Fill(aGc, r, Dp(12), Colour(0x1C1C1C));
		switch (kind)
			{
		case EClock: DrawClock(aGc, r); break;
		case EHands: DrawHands(aGc, r); break;
		case EWeather: DrawWeather(aGc, r); break;
		case ECalendar: DrawCalendar(aGc, r); break;
		case EMusic: iMusic.Draw(aGc, Inner(r), iUnit, Dp(44), *iFace[ETitle], *iFace[EText]); break;
		default: DrawApps(aGc, r, Slots(aI)); break;
			}
		if (aEdit)
			{
			iShapes.Outline(aGc, r, Dp(14), Max(1, Dp(2)), Colour(0x4591FF));
			iOwner.WidgetCross(aGc, CrossOf(r));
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
	};

#endif
