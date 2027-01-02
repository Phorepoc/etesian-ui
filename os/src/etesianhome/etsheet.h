// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only
//
// etsheet.h -- the selection sheet of the Etesian design: a light panel near the bottom of the display with bold rows between hairlines. The
// chosen row has the accent colour and a tick. A touch beside the panel closes it. Drawn into the owner's picture, as the status menu is.
#ifndef ETSHEET_H
#define ETSHEET_H

#include "etframe.h"
#include "etlit.h"
#include "etshapes.h"
#include "ettouch.h"

class MEtSheet
	{
public:
	virtual void SheetPicked(TInt aSheet, TInt aRow) = 0;
	virtual TBool SheetFrame() { return EFalse; }		// draw again, the sheet is on its way up. EFalse = it is shown in its place at once
	};

class CEtSheet : public CBase
	{
public:
	enum { KRows = 12, KNone = -1 };

	CEtSheet(MEtSheet& aOwner, CEtShapes& aShapes) : iOwner(aOwner), iShapes(aShapes) {}
	~CEtSheet() { delete iFrames; }

	TBool Visible() const { return iVisible; }
	void Hide()
		{
		iVisible = EFalse;
		iHeld = KNone;
		Rest();
		}

	void Begin(TInt aSheet, const TDesC& aTitle, TInt aChosen = KNone)
		{
		iSheet = aSheet;
		iTitle = aTitle.Left(iTitle.MaxLength());
		iChosen = aChosen;
		iCount = 0;
		iHarm = 0;
		iHeld = KNone;
		}
	// aHarm: in a question, this answer takes something away
	void Row(const TDesC& aText, TBool aHarm = EFalse)
		{
		if (aHarm && iCount < KRows)
			iHarm |= 1 << iCount;
		if (iCount < KRows)
			iRow[iCount++] = aText.Left(iRow[0].MaxLength());
		}
	// the fonts of a question (a sheet whose title ends with a question mark): its text and its buttons. They belong to the caller
	void Asking(const CFont& aBig, const CFont& aKey)
		{
		iBigFont = &aBig;
		iKeyFont = &aKey;
		}
	// aUnit: 1 dp in 1/256 pixel. The fonts belong to the caller
	void Show(const TRect& aPage, TInt aUnit, const CFont& aTitle, const CFont& aRow)
		{
		iTouched = EFalse;
		Move(aPage, aUnit, aTitle, aRow);
		iFocus = iChosen;
		iVisible = iCount > 0;
		Rise();
		}
	void Move(const TRect& aPage, TInt aUnit, const CFont& aTitle, const CFont& aRow)
		{
		iPage = aPage;
		iUnit = aUnit;
		iTitleFont = &aTitle;
		iRowFont = &aRow;
		if (Asks())
			{
			PlaceQuestion();
			return;
			}
		const TInt w = Min(aPage.Width() - 2 * Dp(8), Dp(340));
		iTitleH = iTitle.Length() ? Dp(32) : 0;
		iRowH = Max(iRowFont->HeightInPixels() + Dp(6), Min(Dp(52), (aPage.Height() - 2 * Dp(8) - iTitleH) / Max(1, iCount)));
		const TInt h = iTitleH + iCount * iRowH;
		const TInt x = aPage.iTl.iX + (aPage.Width() - w) / 2;
		iPanel = TRect(TPoint(x, aPage.iBr.iY - Dp(8) - h), TSize(w, h));
		}

	// ETrue: draw again
	TBool Pointer(const TPointerEvent& aE)
		{
		const TInt at = At(aE.iPosition);
		switch (aE.iType)
			{
		case TPointerEvent::EButton1Down:
			iTouched = ETrue;
			iHeld = at;
			iDownInside = iPanel.Contains(aE.iPosition);
			if (at != KNone)
				EtFeelKey();
			return ETrue;
		case TPointerEvent::EDrag:
			if (iHeld == KNone || at == iHeld)
				return EFalse;
			iHeld = KNone;
			return ETrue;
		case TPointerEvent::EButton1Up:
			{
			if (!iTouched)			// the finger whose long press opened the sheet
				return EFalse;
			const TInt held = iHeld;
			iHeld = KNone;
			if (held != KNone && held == at)
				Pick(held);
			else if (!iDownInside && !iPanel.Contains(aE.iPosition))
				Hide();
			return ETrue;
			}
		default:
			return EFalse;
			}
		}
	void Key(TInt aCode)
		{
		switch (aCode)
			{
		case EKeyUpArrow:
			iFocus = iFocus <= 0 ? iCount - 1 : iFocus - 1;
			break;
		case EKeyDownArrow:
			iFocus = iFocus >= iCount - 1 ? 0 : iFocus + 1;
			break;
		case EKeyEnter:
		case EKeyDevice3:
			if (iFocus != KNone)
				Pick(iFocus);
			break;
		case EKeyEscape:
		case EKeyBackspace:
			Hide();
			break;
		default:
			break;
			}
		}

	// on its way up the panel is lower by iBelow and the page behind it is not as dark yet
	void Draw(CBitmapContext& aGc) const
		{
		if (Asks())
			{
			DrawQuestion(aGc);
			return;
			}
		CEtSheet* const self = const_cast<CEtSheet*>(this);
		const TRect place = iPanel;
		self->iPanel.Move(0, place.Height() * iBelow / KFull);
		DrawPanel(aGc);
		self->iPanel = place;
		}

private:
	enum { KFull = 1024, KRiseTime = 220, KFadeTime = 200, KLines = 4 };

	// ---- a question ------------------------------------------------------------------------------------------------------------------------------------------------
	TBool Asks() const { return iBigFont && iTitle.Length() && iTitle[iTitle.Length() - 1] == '?'; }
	void PlaceQuestion()
		{
		// the lines of the question, broken between words
		const TInt wide = Min(iPage.Width() - 2 * Dp(16), Dp(420));
		TPtrC rest(iTitle);
		iLines = 0;
		while (rest.Length() && iLines < KLines)
			{
			TInt n = iBigFont->TextCount(rest, wide);
			if (n < rest.Length())
				{
				const TInt gap = rest.Left(n + 1).LocateReverse(' ');
				if (gap > 0)
					n = gap;
				}
			n = Max(1, n);
			iLine[iLines++].Set(rest.Left(n));
			rest.Set(rest.Mid(n));
			while (rest.Length() && rest[0] == ' ')
				rest.Set(rest.Mid(1));
			}
		iRowH = Dp(40);
		iTitleH = iLines * Dp(25) + Dp(16);
		const TSize key(Min(Dp(215), wide), iRowH);
		const TInt h = iTitleH + iCount * iRowH + (iCount - 1) * Dp(8);
		iPanel = TRect(TPoint(iPage.iTl.iX + (iPage.Width() - wide) / 2, iPage.iTl.iY + (iPage.Height() - h) / 2), TSize(wide, h));
		if (iKeySize != key)
			{
			iKeySize = key;
			TRAP_IGNORE(MakeKeyL(0, 0xFFFFFF));
			TRAP_IGNORE(MakeKeyL(1, 0xDA201E));
			iShade = -1;
			}
		}
	// the picture of a button, and under the finger: the light comes from below
	void MakeKeyL(TInt aAt, TUint32 aColour)
		{
		const TUint32 top = EtMix(0xFFFFFF, aColour, 26), end = EtMix(0, aColour, 31), rim = EtMix(0, aColour, 77);
		MakeLitL(iKey[aAt][0], iKeyMask, iKeySize.iWidth, iKeySize.iHeight, 0, 2, top, aColour, end, EtMix(0xFFFFFF, aColour, 102), rim);
		MakeLitL(iKey[aAt][1], iKeyMask, iKeySize.iWidth, iKeySize.iHeight, 0, 2, end, KNoMid, aColour, rim, rim);
		}
	TRect KeyPlace(TInt aI) const
		{
		return TRect(TPoint(iPanel.iTl.iX + (iPanel.Width() - iKeySize.iWidth) / 2, iPanel.iTl.iY + iTitleH + aI * (iRowH + Dp(8))), iKeySize);
		}
	// the mask of the buttons while the question comes: as much of it as there is light
	const CFbsBitmap& Shaded(TInt aLight) const
		{
		if (aLight >= KFull)
			return iKeyMask;
		if (iShade < 0 && (iFadeMask.Handle() == 0 || iFadeMask.SizeInPixels() != iKeySize))
			{
			iFadeMask.Reset();
			if (iFadeMask.Create(iKeySize, EGray256) != KErrNone)
				return iKeyMask;
			}
		if (iShade != aLight)
			{
			iShade = aLight;
			iFadeMask.LockHeap();
			const TUint8* const from = (const TUint8*)iKeyMask.DataAddress();
			TUint8* const to = (TUint8*)iFadeMask.DataAddress();
			for (TInt i = CFbsBitmap::ScanLineLength(iKeySize.iWidth, EGray256) * iKeySize.iHeight - 1; i >= 0; i--)
				to[i] = (TUint8)(from[i] * aLight / KFull);
			iFadeMask.UnlockHeap();
			}
		return iFadeMask;
		}
	void DrawQuestion(CBitmapContext& aGc) const
		{
		const TInt light = KFull - iBelow, mid = iPage.iTl.iY + iPage.Height() / 2;
		const TInt size = 922 + 102 * light / KFull;			// the parts stand closer to the middle at first: 0.9 to 1
		aGc.SetPenStyle(CGraphicsContext::ENullPen);
		aGc.SetBrushStyle(CGraphicsContext::ESolidBrush);
		aGc.SetBrushColor(TRgb(0, 0, 0, 0xE0 * light / KFull));
		aGc.DrawRect(iPage);
		for (TInt i = 0; i < iLines; i++)
			{
			TRect r(iPanel.iTl.iX, iPanel.iTl.iY + i * Dp(25), iPanel.iBr.iX, iPanel.iTl.iY + (i + 1) * Dp(25));
			r.Move(0, (r.iTl.iY - mid) * size / KFull - (r.iTl.iY - mid));
			Centred(aGc, *iBigFont, iLine[i], r, TRgb(0xFF, 0xFF, 0xFF, 0xFF * light / KFull));
			}
		const CFbsBitmap& mask = Shaded(light);
		for (TInt i = 0; i < iCount; i++)
			{
			TRect r = KeyPlace(i);
			r.Move(0, (r.iTl.iY - mid) * size / KFull - (r.iTl.iY - mid));
			const TBool red = (iHarm >> i) & 1, down = i == iHeld;
			aGc.SetBrushStyle(CGraphicsContext::ENullBrush);
			aGc.BitBltMasked(r.iTl, &iKey[red ? 1 : 0][down ? 1 : 0], TRect(TPoint(0, 0), iKeySize), &mask, EFalse);
			if (i == iFocus && !iBelow)
				{
				TRect ring(r);
				ring.Grow(Dp(3), Dp(3));
				iShapes.Ends(aGc, ring, ring.Height() / 2, Max(1, Dp(2)), TRgb(0x45, 0x91, 0xFF));
				}
			if (!iBelow || light > KFull / 2)
				Centred(aGc, *iKeyFont, iRow[i], r, down ? (red ? TRgb(0xF0, 0xBC, 0xBB) : TRgb(0x8C, 0x8C, 0x8C)) : red ? TRgb(0xFF, 0xFF, 0xFF) : TRgb(0, 0, 0));
			}
		}
	static void Centred(CBitmapContext& aGc, const CFont& aFont, const TDesC& aText, const TRect& aR, TRgb aColour)
		{
		aGc.UseFont(&aFont);
		aGc.SetBrushStyle(CGraphicsContext::ENullBrush);
		aGc.SetPenStyle(CGraphicsContext::ESolidPen);
		aGc.SetPenColor(aColour);
		EtDrawText(aGc, aFont, aText, aR, (aR.Height() + aFont.AscentInPixels() - aFont.DescentInPixels()) / 2, CGraphicsContext::ECenter);
		aGc.DiscardFont();
		aGc.SetPenStyle(CGraphicsContext::ENullPen);
		}

	// ---- the way up -----------------------------------------------------------------------------------------------------------------------------------------------

	void Rise()
		{
		Rest();
		if (!iVisible)
			return;
		if (!iFrames)
			TRAP_IGNORE(iFrames = CEtFrames::NewL(CActive::EPriorityStandard));
		if (!iFrames)
			return;
		iBelow = KFull;
		iStart = User::NTickCount();
		iFrames->Start(TCallBack(Tick, this));
		}
	void Rest()
		{
		iBelow = 0;
		if (iFrames)
			iFrames->Cancel();
		}
	static TInt Tick(TAny* aSelf)
		{
		static_cast<CEtSheet*>(aSelf)->Step();
		return 0;
		}
	void Step()
		{
		const TReal f = (TReal)(User::NTickCount() - iStart) / (TReal)(Asks() ? KFadeTime : KRiseTime);
		if (f >= 1.0)
			Rest();
		else
			{
			const TReal left = 1.0 - f;
			iBelow = (TInt)(left * left * left * KFull);
			}
		if (!iOwner.SheetFrame())
			Rest();
		}
	void DrawPanel(CBitmapContext& aGc) const
		{
		aGc.SetPenStyle(CGraphicsContext::ENullPen);
		aGc.SetBrushStyle(CGraphicsContext::ESolidBrush);
		aGc.SetBrushColor(TRgb(0, 0, 0, 0x99 * (KFull - iBelow) / KFull));
		aGc.DrawRect(iPage);
		const TInt line = Max(1, Dp(1));
		iShapes.Fill(aGc, iPanel, Dp(8), TRgb(0xF4, 0xF3, 0xF6));
		if (iTitleH)
			{
			Text(aGc, *iTitleFont, iTitle, TRect(iPanel.iTl.iX + Dp(16), iPanel.iTl.iY, iPanel.iBr.iX - Dp(16), iPanel.iTl.iY + iTitleH), TRgb(0x6E, 0x6E, 0x6E));
			Line(aGc, iPanel.iTl.iY + iTitleH, line);
			}
		for (TInt i = 0; i < iCount; i++)
			{
			const TRect r = RowRect(i);
			const TBool lit = i == iHeld || i == iFocus;
			if (lit || i == iChosen)
				{
				const TRgb colour = lit ? TRgb(0xD6, 0xE6, 0xF7) : TRgb(0xE3, 0xEE, 0xF9);
				const TBool first = i == 0 && !iTitleH, last = i == iCount - 1;
				TRect wash = r;
				if (!first)
					wash.iTl.iY += line;
				if (first || last)		// at the end of the panel: its round corners, and straight on the other side
					{
					iShapes.Fill(aGc, wash, Dp(8), colour);
					if (first)
						wash.iTl.iY += Dp(8);
					if (last)
						wash.iBr.iY -= Dp(8);
					}
				aGc.SetPenStyle(CGraphicsContext::ENullPen);
				aGc.SetBrushStyle(CGraphicsContext::ESolidBrush);
				aGc.SetBrushColor(colour);
				aGc.DrawRect(wash);
				}
			if (i)
				Line(aGc, r.iTl.iY, line);
			const TRgb ink = i == iChosen ? TRgb(0x1C, 0x6F, 0xC0) : TRgb(0x1A, 0x1A, 0x1A);
			Text(aGc, *iRowFont, iRow[i], TRect(r.iTl.iX + Dp(16), r.iTl.iY, r.iBr.iX - Dp(44), r.iBr.iY), ink);
			if (i == iChosen)
				{
				const TInt x = r.iBr.iX - Dp(34), y = (r.iTl.iY + r.iBr.iY) / 2;
				iShapes.Line(aGc, TPoint(x, y), TPoint(x + Dp(5), y + Dp(5)), Dp(2), ink);
				iShapes.Line(aGc, TPoint(x + Dp(5), y + Dp(5)), TPoint(x + Dp(15), y - Dp(6)), Dp(2), ink);
				}
			}
		}

	TInt Dp(TInt aN) const { return (aN * iUnit + 128) >> 8; }
	TRect RowRect(TInt aI) const
		{
		return TRect(TPoint(iPanel.iTl.iX, iPanel.iTl.iY + iTitleH + aI * iRowH), TSize(iPanel.Width(), iRowH));
		}
	TInt At(const TPoint& aP) const
		{
		for (TInt i = 0; i < iCount; i++)
			if ((Asks() ? KeyPlace(i) : RowRect(i)).Contains(aP))
				return i;
		return KNone;
		}
	void Pick(TInt aRow)
		{
		Hide();
		iOwner.SheetPicked(iSheet, aRow);
		}
	void Line(CBitmapContext& aGc, TInt aY, TInt aH) const
		{
		aGc.SetPenStyle(CGraphicsContext::ENullPen);
		aGc.SetBrushStyle(CGraphicsContext::ESolidBrush);
		aGc.SetBrushColor(TRgb(0xD6, 0xD5, 0xD9));
		aGc.DrawRect(TRect(iPanel.iTl.iX, aY, iPanel.iBr.iX, aY + aH));
		}
	static void Text(CBitmapContext& aGc, const CFont& aFont, const TDesC& aText, const TRect& aR, TRgb aColour)
		{
		aGc.UseFont(&aFont);
		aGc.SetBrushStyle(CGraphicsContext::ENullBrush);
		aGc.SetPenStyle(CGraphicsContext::ESolidPen);
		aGc.SetPenColor(aColour);
		EtDrawText(aGc, aFont, aText, aR, (aR.Height() + aFont.AscentInPixels() - aFont.DescentInPixels()) / 2, CGraphicsContext::ELeft);
		aGc.DiscardFont();
		aGc.SetPenStyle(CGraphicsContext::ENullPen);
		}

	MEtSheet& iOwner;
	CEtShapes& iShapes;
	CEtFrames* iFrames = NULL;			// owned; there from the first sheet on
	TUint iStart = 0;
	TInt iBelow = 0;					// of KFull: how far the panel still has to go
	const CFont* iTitleFont = NULL;		// not owned
	const CFont* iRowFont = NULL;		// not owned
	const CFont* iBigFont = NULL;		// not owned; a question's
	const CFont* iKeyFont = NULL;		// not owned
	TPtrC iLine[KLines];				// the lines of the question, in iTitle
	TInt iLines = 0;
	TUint iHarm = 0;					// a bit for each answer that takes something away
	mutable CFbsBitmap iKey[2][2], iKeyMask, iFadeMask;	// white and red; as it is and pressed
	TSize iKeySize;
	mutable TInt iShade = -1;
	TBuf<48> iTitle;
	TBuf<48> iRow[KRows];
	TInt iCount = 0, iChosen = KNone, iFocus = KNone, iHeld = KNone, iSheet = 0;
	TInt iUnit = 256, iTitleH = 0, iRowH = 0;
	TRect iPage, iPanel;
	TBool iVisible = EFalse, iDownInside = EFalse, iTouched = EFalse;
	};

#endif
