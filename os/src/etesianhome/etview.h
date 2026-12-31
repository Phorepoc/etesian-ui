// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etview.h -- what every application of the Etesian design has in common: one custom-drawn window at the size of the display, its fonts and measures, a page that scrolls
// under the finger and glides, the lit keys and their signs, one text field, the question sheet, a short note, long press; and the application around it (RunEtesian<View>).
#ifndef ETVIEW_H
#define ETVIEW_H

#include <e32debug.h>
#include <eikstart.h>
#include <aknapp.h>
#include <akndoc.h>
#include <aknappui.h>
#include <aknutils.h>
#include <coecntrl.h>
#include <eikenv.h>
#include <eikappui.h>
#include <eikedwin.h>
#include <avkon.hrh>
#include <aknedsts.h>
#include <aknedstsobs.h>
#include <fbs.h>
#include <gdi.h>
#include <w32std.h>
#include "etshapes.h"
#include "etframe.h"
#include "etroll.h"
#include "etsheet.h"
#include "etnative.h"
#include "etlit.h"

_LIT(KEtFont, "Fira Sans");
_LIT(KEtFontLight, "Fira Sans Light");
const TUint32 KEtAccent = 0x4591FF, KEtField = 0x262626, KEtLine = 0x393839, KEtDim = 0xC8C8C8, KEtFaint = 0x8C8C8C, KEtHeld = 0x1F3F6E;
inline TRgb EtRgb(TUint32 a) { return TRgb((a >> 16) & 0xFF, (a >> 8) & 0xFF, a & 0xFF); }

class TEtFieldGround : public MCoeControlBackground
	{
public:
	void Draw(CWindowGc& aGc, const CCoeControl&, const TRect& aRect) const
		{
		aGc.SetPenStyle(CGraphicsContext::ENullPen);
		aGc.SetBrushStyle(CGraphicsContext::ESolidBrush);
		aGc.SetBrushColor(EtRgb(KEtField));
		aGc.DrawRect(aRect);
		}
	};

class CEtView : public CCoeControl, public MEtRolled, public MEtSheet, public MEikEdwinObserver
	{
public:
	enum TFont { EFHead, EFName, EFRow, EFBody, EFSum, EFLetter, EFBig, EFonts };
	enum TSign { EBack, EPlus, EPen, EBin, EHandset, ESearch, ECross, ERefresh };

	~CEtView()
		{
		delete iGlideTimer;
		delete iNoteTimer;
		delete iLongTimer;
		delete iRoll;
		delete iField;
		delete iSheet;
		delete iShapes;
		FreeFonts();
		}
	virtual void AskedL(const TDesC8&) {}					// something else is to be shown: what, is the program's own matter
	virtual void Front(TBool) {}							// the program comes to the front or leaves it
	void Relayout(const TRect& aRect)
		{
		SetRect(aRect);
		Layout(aRect);
		if (iSheet->Visible())
			iSheet->Move(Rect(), iUnit * 256 / 320, *iF[EFRow], *iF[EFBody]);
		iScroll = Max(0, Min(iScroll, MaxScroll()));
		if (FieldThere())
			TRAP_IGNORE(LayFieldL());
		DrawNow();
		}
	// one step out; EFalse = this was the first page
	TBool Back()
		{
		if (iSheet->Visible())
			{
			iSheet->Hide();
			SheetGone();
			}
		else if (!StepBack())
			return EFalse;
		DrawNow();
		return ETrue;
		}

protected:
	// ---- what an application says ------------------------------------------------------------------------------------------------------------------------------
	virtual TRect Band() const = 0;														// the part that scrolls
	virtual TInt PageHeight() const = 0;
	virtual void DrawFrame(CWindowGc& aGc) const = 0;									// around the band; the ground is black already
	virtual void DrawPage(CBitmapContext& aGc, const TRect& aStrip) const = 0;			// this strip of the band; the ground is black already
	virtual void DrawOver(CWindowGc&, const TRect&) const {}							// on top of the band, does not scroll
	virtual TBool Rolls() const { return ETrue; }										// the picture of the page can be moved (no field in it)
	virtual void LaidOut() {}															// new measures
	virtual TBool StepBack() = 0;
	virtual TInt Hit(const TPoint&) const { return -1; }								// the row under the finger
	virtual void TappedL(const TPoint& aAt, TInt aHeld) = 0;
	virtual TBool LongL(TInt) { return EFalse; }										// a row held for a while; ETrue = done with it
	virtual TBool Grab(const TPoint&) { return EFalse; }								// takes the finger for itself (the letters at the edge)
	virtual void Grabbed(const TPoint&) {}
	virtual void Released() {}
	virtual TBool KeyL(TUint) { return EFalse; }
	virtual TBool FieldWanted() const { return EFalse; }
	virtual TRect FieldBox() const { return TRect(); }
	virtual TInt FieldEnd() const { return Sc(14); }									// kept free at the right side of the field
	virtual TBool FieldTall() const { return EFalse; }
	virtual void FieldChanged() {}

	void StartL(const TRect& aRect)
		{
		iShapes = new (ELeave) CEtShapes;
		iRoll = new (ELeave) CEtRoll;
		iGlideTimer = CEtFrames::NewL(CActive::EPriorityStandard);
		iLongTimer = CPeriodic::NewL(CActive::EPriorityStandard);
		iNoteTimer = CPeriodic::NewL(CActive::EPriorityStandard);
		iSheet = new (ELeave) CEtSheet(*this, *iShapes);
		CreateWindowL();
		Window().SetPointerGrab(ETrue);
		EnableDragEvents();
		SetRect(aRect);
		Layout(aRect);
		}
	void Leave() { CEikonEnv::Static()->EikAppUi()->HandleCommandL(EEikCmdExit); }

	// ---- measures ----------------------------------------------------------------------------------------------------------------------------------------------
	TInt Sc(TInt aDp) const { return (aDp * iUnit + 160) / 320; }
	TInt Baseline(const CFont* aF, const TRect& aR) const { return (aR.Height() + aF->AscentInPixels() - aF->DescentInPixels()) / 2; }
	TRect LeftKey() const { return TRect(TPoint(Sc(11), iH - iToolH + Sc(4)), TSize(iTb, iTb)); }
	TRect RightKey() const { return TRect(TPoint(iW - Sc(11) - iTb, iH - iToolH + Sc(4)), TSize(iTb, iTb)); }
	TRect MidKey() const { return TRect(TPoint((iW - iTb) / 2, iH - iToolH + Sc(4)), TSize(iTb, iTb)); }
	TRect GoKey() const { return TRect(TPoint((iW - Sc(112)) / 2, iH - iToolH + Sc(4)), TSize(Sc(112), iTb)); }
	TRect SearchRect() const { return TRect(Sc(11), iHeadH + Sc(4), iW - Sc(11), iHeadH + Sc(40)); }
	TRect SearchEnd() const { const TRect r = SearchRect(); return TRect(r.iBr.iX - r.Height(), r.iTl.iY, r.iBr.iX, r.iBr.iY); }
	TInt MaxScroll() const { return Max(0, PageHeight() - Band().Height()); }

	// ---- scrolling ---------------------------------------------------------------------------------------------------------------------------------------------
	void ScrollTo(TInt aY)
		{
		aY = Max(0, Min(aY, MaxScroll()));
		if (aY == iScroll)
			return;
		iScroll = aY;
		if (FieldThere())
			TRAP_IGNORE(LayFieldL());
		DrawBand();
		}
	// brings a part of the page into the band
	void Show(TInt aTop, TInt aEnd)
		{
		const TInt h = Band().Height();
		if (aEnd > iScroll + h)
			iScroll = aEnd - h;
		if (aTop < iScroll)
			iScroll = aTop;
		iScroll = Max(0, Min(iScroll, MaxScroll()));
		}
	void Still()
		{
		iGlide.Stop();
		iGlideTimer->Cancel();
		}
	void DrawBand() const
		{
		iMoving = ETrue;
		DrawNow(Band());
		iMoving = EFalse;
		}
	void Hold(TInt aRow)
		{
		iLongTimer->Cancel();
		if (aRow == iHeld)
			return;
		iHeld = aRow;
		iRoll->Stale();
		DrawBand();
		}

	// ---- the sheet ---------------------------------------------------------------------------------------------------------------------------------------------
	void ShowSheet()
		{
		iSheet->Show(Rect(), iUnit * 256 / 320, *iF[EFRow], *iF[EFBody]);
		if (iField)
			iField->SetFocus(EFalse);
		}
	// closed without a choice: the field goes on where it was
	void SheetGone()
		{
		if (FieldThere())
			iField->SetFocus(ETrue);
		}

	// ---- the text field ----------------------------------------------------------------------------------------------------------------------------------------
	TBool FieldThere() const { return iField && !iSheet->Visible() && FieldWanted(); }
	// a new one for every kind of input: a field that took digits keeps their letter case for the text that follows
	// aAsk: with the on-screen keyboard, which covers the page. Not when a page comes back with what was typed before
	void OpenFieldL(const TDesC& aText, TInt aLimit, TInt aCase, TBool aNumber = EFalse, TBool aAsk = ETrue)
		{
		CloseField();
		CEikEdwin* const f = new (ELeave) CEikEdwin;
		CleanupStack::PushL(f);
		f->SetContainerWindowL(*this);
		f->ConstructL(CEikEdwin::EResizable, 0, aLimit, 1);
		f->OverrideColorL(EColorControlText, KRgbWhite);
		f->OverrideColorL(EColorControlBackground, EtRgb(KEtField));
		f->OverrideColorL(EColorWindowText, KRgbWhite);
		f->OverrideColorL(EColorWindowBackground, EtRgb(KEtField));
		f->SetBorder(TGulBorder::ENone);
		f->SetBackground(&iGround);
		f->SetAknEditorFlags(EAknEditorFlagNoT9 | EAknEditorFlagNoEditIndicators);
		f->SetAknEditorInputMode(aNumber ? EAknEditorNumericInputMode : EAknEditorTextInputMode);
		f->SetAknEditorAllowedInputModes(aNumber ? EAknEditorNumericInputMode : EAknEditorAllInputModes);
		f->SetAknEditorCase(aCase);
		f->SetTextLimit(aLimit);
		CleanupStack::Pop(f);
		iField = f;
		LayFieldL();
		iField->ActivateL();
		iField->SetTextL(&aText);
		LayFieldL();
		iField->SetEdwinObserver(this);
		iField->SetFocus(ETrue);
		iField->SetCursorPosL(aText.Length(), EFalse);
		if (aAsk)
			AskKeyboard();
		}
	void CloseField()
		{
		if (iField)
			iField->SetFocus(EFalse);
		delete iField;
		iField = NULL;
		}
	void LayFieldL()
		{
		TCharFormat format;
		TCharFormatMask mask;
		format.iFontSpec = iF[EFBody]->FontSpecInTwips();
		format.iFontPresentation.iTextColor = KRgbWhite;
		mask.SetAttrib(EAttFontTypeface);
		mask.SetAttrib(EAttFontHeight);
		mask.SetAttrib(EAttColor);
		iField->SetCharFormatLayer(CCharFormatLayer::NewL(format, mask));		// takes it
		TRect r(FieldBox());
		r.iTl.iX += Sc(14);
		r.iBr.iX -= FieldEnd();
		if (FieldTall())
			r.Shrink(0, Sc(8));
		else
			{
			const TInt h = Min(r.Height(), iF[EFBody]->HeightInPixels() + Sc(6));
			r.iTl.iY += (r.Height() - h) / 2 + Sc(1);
			r.iBr.iY = r.iTl.iY + h;
			}
		iField->SetRect(r);
		}

	// ---- drawing -----------------------------------------------------------------------------------------------------------------------------------------------
	void Text(CBitmapContext& aGc, TInt aFont, const TDesC& aText, const TRect& aR, TRgb aColour, CGraphicsContext::TTextAlign aAlign = CGraphicsContext::ELeft) const
		{
		TBuf<258> t(aText.Left(256));
		AknTextUtils::ClipToFit(t, *iF[aFont], aR.Width());
		aGc.SetBrushStyle(CGraphicsContext::ENullBrush);
		aGc.SetPenStyle(CGraphicsContext::ESolidPen);
		aGc.SetPenColor(aColour);
		aGc.UseFont(iF[aFont]);
		EtDrawText(aGc, *iF[aFont], t, aR, Baseline(iF[aFont], aR), aAlign);
		aGc.DiscardFont();
		aGc.SetPenStyle(CGraphicsContext::ENullPen);
		}
	void Bar(CBitmapContext& aGc, const TRect& aR, TRgb aColour) const
		{
		aGc.SetPenStyle(CGraphicsContext::ENullPen);
		aGc.SetBrushStyle(CGraphicsContext::ESolidBrush);
		aGc.SetBrushColor(aColour);
		aGc.DrawRect(aR);
		aGc.SetBrushStyle(CGraphicsContext::ENullBrush);
		}
	// the ground of a row that is chosen with the keys or under the finger
	void Ground(CBitmapContext& aGc, TInt aRow, const TRect& aR) const
		{
		if (aRow == iSel || aRow == iHeld)
			iShapes->Ends(aGc, TRect(Sc(4), aR.iTl.iY + Sc(2), iW - Sc(4), aR.iBr.iY - Sc(2)), Sc(22), 0, EtRgb(aRow == iHeld ? KEtHeld : KEtField));
		}
	// a rule with a word at its right end, above a group
	void Rule(CBitmapContext& aGc, const TDesC& aText, TInt aY, TInt aH) const
		{
		const TInt w = Max(Sc(28), iF[EFLetter]->TextWidthInPixels(aText) + Sc(4));
		Bar(aGc, TRect(Sc(11), aY + aH / 2, iW - Sc(16) - w, aY + aH / 2 + Max(1, Sc(1))), EtRgb(KEtLine));
		Text(aGc, EFLetter, aText, TRect(iW - Sc(12) - w, aY, iW - Sc(12), aY + aH), EtRgb(KEtFaint), CGraphicsContext::ECenter);
		}
	void Head(CBitmapContext& aGc, const TDesC& aText) const { Text(aGc, EFHead, aText, TRect(Sc(11), 0, iW - Sc(11), iHeadH), KRgbWhite); }
	void SearchField(CBitmapContext& aGc, TBool aOpen) const
		{
		const TRect r = SearchRect(), e = SearchEnd();
		iShapes->Ends(aGc, r, Sc(22), 0, EtRgb(KEtField));
		if (!aOpen)
			Text(aGc, EFBody, _L("Search"), TRect(r.iTl.iX + Sc(14), r.iTl.iY, e.iTl.iX, r.iBr.iY), EtRgb(KEtFaint));
		Sign(aGc, e, aOpen ? ECross : ESearch, EtRgb(KEtDim));
		}
	static void Initials(const TDesC& aName, TDes& aOut)
		{
		aOut.Zero();
		if (!aName.Length())
			return;
		aOut.Append(User::UpperCase(aName[0]));
		const TInt last = aName.LocateReverse(' ');
		if (last > 0 && last + 1 < aName.Length() && TChar(aName[0]).IsAlpha())
			aOut.Append(User::UpperCase(aName[last + 1]));
		}
	// a person: the picture if there is one, else the initials on a lit plate
	void Plate(CBitmapContext& aGc, const TPoint& aAt, const TDesC& aName, TBool aBig, const CFbsBitmap* aFace = NULL) const
		{
		if (aFace)
			{
			aGc.BitBltMasked(aAt, aFace, TRect(TPoint(0, 0), aFace->SizeInPixels()), aBig ? &iBigMask : &iPlateMask, ETrue);
			return;
			}
		const CFbsBitmap& b = aBig ? iBigBmp : iPlateBmp;
		const TSize s = b.SizeInPixels();
		aGc.BitBltMasked(aAt, &b, TRect(TPoint(0, 0), s), aBig ? &iBigMask : &iPlateMask, ETrue);
		TBuf<2> i;
		Initials(aName, i);
		Text(aGc, aBig ? EFBig : EFRow, i, TRect(aAt, s), KRgbWhite, CGraphicsContext::ECenter);
		}
	void Key(CBitmapContext& aGc, const TRect& aR, TSign aSign) const
		{
		KeyGround(aGc, aR);
		Sign(aGc, aR, aSign, KRgbWhite);
		}
	void KeyGround(CBitmapContext& aGc, const TRect& aR) const { aGc.BitBltMasked(aR.iTl, &iKeyBmp, TRect(TPoint(0, 0), aR.Size()), &iKeyMask, ETrue); }
	void Go(CBitmapContext& aGc, const TDesC& aText) const
		{
		const TRect g = GoKey();
		aGc.BitBltMasked(g.iTl, &iGoBmp, TRect(TPoint(0, 0), g.Size()), &iGoMask, ETrue);
		Text(aGc, EFRow, aText, g, KRgbWhite, CGraphicsContext::ECenter);
		}
	// a way of lines with round ends, its points in hundredths of the square
	void Way(CBitmapContext& aGc, const TRect& aR, const TInt8* aPoints, TInt aCount, TInt aPen, TRgb aColour) const
		{
		const TInt w = aR.Width();
		for (TInt i = 1; i < aCount; i++)
			iShapes->Line(aGc, aR.iTl + TPoint(aPoints[2 * i - 2] * w / 100, aPoints[2 * i - 1] * w / 100), aR.iTl + TPoint(aPoints[2 * i] * w / 100, aPoints[2 * i + 1] * w / 100), aPen, aColour);
		}
	void Star(CBitmapContext& aGc, const TRect& aR, TBool aFull, TRgb aColour) const { iShapes->Star(aGc, aR, aFull ? 0 : Max(1, Sc(3) / 2), aColour); }
	void Sign(CBitmapContext& aGc, const TRect& aR, TSign aSign, TRgb aColour) const
		{
		static const TInt8 back[] = { 60, 25, 40, 50, 60, 75 }, plusA[] = { 25, 50, 75, 50 }, plusB[] = { 50, 25, 50, 75 }, crossA[] = { 36, 36, 64, 64 }, crossB[] = { 36, 64, 64, 36 },
			pen[] = { 30, 62, 66, 26, 75, 35, 37, 71, 28, 72, 30, 62 }, binA[] = { 27, 34, 73, 34 }, binB[] = { 43, 27, 57, 27 }, binC[] = { 32, 34, 36, 74, 64, 74, 68, 34 }, binD[] = { 50, 43, 50, 65 },
			glass[] = { 59, 59, 71, 71 }, tip[] = { 68, 27, 68, 41, 54, 41 }, phone[] = { 32, 29, 40, 27, 45, 40, 39, 45, 55, 61, 60, 55, 73, 60, 71, 68, 63, 73, 45, 65, 35, 55, 27, 37, 32, 29 };
		const TInt thick = Sc(2), thin = Max(1, Sc(3) / 2);
		switch (aSign)
			{
		case EBack: Way(aGc, aR, back, 3, thick, aColour); break;
		case EPlus: Way(aGc, aR, plusA, 2, thick, aColour); Way(aGc, aR, plusB, 2, thick, aColour); break;
		case ECross: Way(aGc, aR, crossA, 2, thick, aColour); Way(aGc, aR, crossB, 2, thick, aColour); break;
		case ERefresh: iShapes->Turn(aGc, aR, thick, aColour); Way(aGc, aR, tip, 3, thick, aColour); break;
		case EPen: Way(aGc, aR, pen, 6, thin, aColour); break;
		case EHandset: Way(aGc, aR, phone, 13, thin, aColour); break;
		case ESearch:
			{
			const TInt q = aR.Width();
			const TRect g(aR.iTl + TPoint(q * 28 / 100, q * 28 / 100), TSize(q * 34 / 100, q * 34 / 100));
			iShapes->Outline(aGc, g, g.Width() / 2, thick, aColour);
			Way(aGc, aR, glass, 2, thick, aColour);
			break;
			}
		default:
			Way(aGc, aR, binA, 2, thin, aColour);
			Way(aGc, aR, binB, 2, thin, aColour);
			Way(aGc, aR, binC, 4, thin, aColour);
			Way(aGc, aR, binD, 2, thin, aColour);
			break;
			}
		}

private:
	CFont* Font(const TDesC& aName, TInt aPx, TBool aBold)
		{
		TFontSpec spec = EtFontSpec(aName, aPx);
		if (aBold)
			spec.iFontStyle.SetStrokeWeight(EStrokeWeightBold);
		CFont* f = NULL;
		iCoeEnv->ScreenDevice()->GetNearestFontInPixels(f, spec);
		return f;
		}
	void FreeFonts()
		{
		for (TInt i = 0; i < EFonts; i++)
			if (iF[i])
				{
				iCoeEnv->ScreenDevice()->ReleaseFont(iF[i]);
				iF[i] = NULL;
				}
		}
	void Layout(const TRect& aRect)
		{
		iW = aRect.Width();
		iH = aRect.Height();
		iUnit = Min(iW, iH);
		FreeFonts();
		iF[EFHead] = Font(KEtFontLight, Sc(21), EFalse);
		iF[EFName] = Font(KEtFontLight, Sc(26), EFalse);
		iF[EFRow] = Font(KEtFont, Sc(16), ETrue);
		iF[EFBody] = Font(KEtFont, Sc(16), EFalse);
		iF[EFSum] = Font(KEtFont, Sc(13), EFalse);
		iF[EFLetter] = Font(KEtFont, Sc(13), ETrue);
		iF[EFBig] = Font(KEtFont, Sc(28), ETrue);
		iHeadH = Sc(iW > iH ? 42 : 48);
		iToolH = Sc(48);
		iPlate = Sc(40);
		iBigPlate = Sc(64);
		iTb = iToolH - Sc(8);
		TRAP_IGNORE(MakeLitL(iPlateBmp, iPlateMask, iPlate, iPlate, 0, ETrue, 0x4A4A4A, KNoMid, 0x1C1C1C, 0x6A6A6A, 0x393839));
		TRAP_IGNORE(MakeLitL(iBigBmp, iBigMask, iBigPlate, iBigPlate, 0, ETrue, 0x4A4A4A, KNoMid, 0x1C1C1C, 0x6A6A6A, 0x393839));
		TRAP_IGNORE(MakeLitL(iKeyBmp, iKeyMask, iTb, iTb, 0, ETrue, 0x2A2A2A, KNoMid, 0x080808, 0x505050, 0x393839));
		TRAP_IGNORE(MakeLitL(iGoBmp, iGoMask, Sc(112), iTb, 0, 2, 0x5AA0FF, KNoMid, 0x2B6CD6, 0x9CC6FF, 0x1D4FA6));
		iRoll->Free();
		LaidOut();
		}

	void DrawRolled(CFbsBitGc& aGc, const TRect& aStrip)
		{
		Bar(aGc, aStrip, KRgbBlack);
		DrawPage(aGc, aStrip);
		}
	void Draw(const TRect&) const
		{
		CWindowGc& gc = SystemGc();
		const TRect b = Band();
		if (!iMoving)
			{
			Bar(gc, TRect(0, 0, iW, b.iTl.iY), KRgbBlack);
			Bar(gc, TRect(0, b.iBr.iY, iW, iH), KRgbBlack);
			if (b.iTl.iX > 0)
				Bar(gc, TRect(0, b.iTl.iY, b.iTl.iX, b.iBr.iY), KRgbBlack);
			if (b.iBr.iX < iW)
				Bar(gc, TRect(b.iBr.iX, b.iTl.iY, iW, b.iBr.iY), KRgbBlack);
			DrawFrame(gc);
			}
		gc.SetClippingRect(b);
		CEtView* const self = const_cast<CEtView*>(this);
		if (Rolls() && iRoll->To(*self, b, iScroll))
			iRoll->Show(gc, b.iTl);
		else
			{
			Bar(gc, b, KRgbBlack);
			DrawPage(gc, b);
			}
		const TInt page = PageHeight();
		if (page > b.Height() && (iGrabbed || iGlide.On() || iDragging))
			{
			const TInt h = Max(Sc(24), b.Height() * b.Height() / page), y = b.iTl.iY + (b.Height() - h) * iScroll / Max(1, MaxScroll());
			iShapes->Fill(gc, TRect(iW - Sc(6), y, iW - Sc(3), y + h), Sc(1), EtRgb(KEtFaint));
			}
		DrawOver(gc, b);
		if (iNote.Length())
			{
			const TRect r(b.iTl.iX + Sc(11), b.iBr.iY - Sc(40), b.iBr.iX - Sc(11), b.iBr.iY - Sc(6));
			iShapes->Ends(gc, r, Sc(22), 0, EtRgb(KEtLine));
			Text(gc, EFBody, iNote, r, KRgbWhite, CGraphicsContext::ECenter);
			}
		self->TimeNote();
		gc.CancelClippingRect();
		if (iSheet->Visible())
			iSheet->Draw(gc);
		}
	// a note that has just been shown for the first time stays five seconds
	void TimeNote()
		{
		if (iNote == iNoted)
			return;
		iNoted = iNote;
		iNoteTimer->Cancel();
		if (iNote.Length())
			iNoteTimer->Start(5000000, 5000000, TCallBack(NoteGone, this));
		}
	static TInt NoteGone(TAny* aSelf)
		{
		CEtView* const v = (CEtView*)aSelf;
		v->iNoteTimer->Cancel();
		v->iNote.Zero();
		v->iNoted.Zero();
		v->DrawBand();
		return EFalse;
		}
	TInt CountComponentControls() const { return FieldThere() ? 1 : 0; }
	CCoeControl* ComponentControl(TInt) const { return iField; }

	void AskKeyboard()
		{
		CCoeEnv::Static()->SyncNotifyFocusObserversOfChangeInFocus();			// or the input method hears of the field after the request, and drops it
		MCoeFepAwareTextEditor* const text = iField->InputCapabilities().FepAwareTextEditor();
		MCoeFepAwareTextEditor_Extension1* const ext = text ? text->Extension1() : NULL;
		CAknEdwinState* const state = ext ? static_cast<CAknEdwinState*>(ext->State(KNullUid)) : NULL;
		if (state)
			TRAP_IGNORE(state->ReportAknEdStateEventL(MAknEdStateObserver::EAknActivatePenInputRequest));
		}
	void HandleEdwinEventL(CEikEdwin*, TEdwinEvent aEvent)
		{
		if (aEvent == EEventTextUpdate)
			FieldChanged();
		}

	static TInt GlideTick(TAny* aSelf) { ((CEtView*)aSelf)->Glide(); return ETrue; }
	void Glide()
		{
		if (iGlide.On())
			{
			const TInt to = iGlide.At();
			ScrollTo(to);
			if (iScroll != to)		// the end of the page
				iGlide.Stop();
			}
		if (!iGlide.On())
			{
			iGlideTimer->Cancel();
			DrawBand();				// without the mark of the place
			}
		}
	static TInt LongTick(TAny* aSelf) { ((CEtView*)aSelf)->Long(); return EFalse; }
	void Long()
		{
		const TInt row = iHeld;
		iLongTimer->Cancel();
		TBool done = EFalse;
		TRAPD(r, done = LongL(row));
		if (r == KErrNone && done)
			{
			iLongDone = ETrue;
			Hold(-1);
			DrawNow();
			}
		}

	TKeyResponse OfferKeyEventL(const TKeyEvent& aKey, TEventCode aType)
		{
		if (aType == EEventKey)
			{
			if (iSheet->Visible())
				{
				iSheet->Key(aKey.iCode);
				SheetGone();
				DrawNow();
				return EKeyWasConsumed;
				}
			if (aKey.iCode == EKeyEscape)
				{
				if (!Back())
					Leave();
				return EKeyWasConsumed;
				}
			if (KeyL(aKey.iCode))
				return EKeyWasConsumed;
			}
		return FieldThere() ? iField->OfferKeyEventL(aKey, aType) : EKeyWasNotConsumed;
		}
	void HandlePointerEventL(const TPointerEvent& aE)
		{
		if (iSheet->Visible())
			{
			if (iSheet->Pointer(aE))
				{
				SheetGone();
				DrawNow();
				}
			return;
			}
		const TPoint p = aE.iPosition;
		if (FieldThere() && (iInField || (aE.iType == TPointerEvent::EButton1Down && iField->Rect().Contains(p))))
			{
			iInField = aE.iType != TPointerEvent::EButton1Up;
			CCoeControl::HandlePointerEventL(aE);
			return;
			}
		const TRect b = Band();
		switch (aE.iType)
			{
		case TPointerEvent::EButton1Down:
			iDown = p;
			iFrom = iScroll;
			iCaught = iGlide.On();
			iDragging = iLongDone = iSideways = EFalse;
			iGlide.Down();
			iGlide.Move(p.iY);
			if (iNote.Length())
				{
				iNote.Zero();
				DrawBand();
				}
			iGrabbed = b.Contains(p) && Grab(p);
			if (iGrabbed)
				Grabbed(p);
			else if (b.Contains(p) && !iCaught)
				{
				Hold(Hit(p));
				if (iHeld >= 0)
					iLongTimer->Start(600000, 600000, TCallBack(LongTick, this));
				}
			break;
		case TPointerEvent::EDrag:
			if (iGrabbed)
				{
				Grabbed(p);
				break;
				}
			if (!b.Contains(iDown) || iLongDone)
				break;
			iGlide.Move(p.iY);
			if (!iDragging && !iSideways && Abs(p.iX - iDown.iX) > Sc(16) && Abs(p.iX - iDown.iX) > Abs(p.iY - iDown.iY))
				{
				iSideways = ETrue;			// a stroke across the page: it stays where it is, however the finger ends up
				Hold(-1);
				}
			if (!iDragging && !iSideways && Abs(p.iY - iDown.iY) > Sc(8) && Abs(p.iY - iDown.iY) >= Abs(p.iX - iDown.iX))
				{
				iDragging = ETrue;
				Hold(-1);
				iFrom = iScroll + (p.iY - iDown.iY);
				}
			if (iDragging)
				ScrollTo(iFrom - (p.iY - iDown.iY));
			break;
		case TPointerEvent::EButton1Up:
			{
			if (iGrabbed)
				{
				iGrabbed = EFalse;
				Released();
				DrawBand();
				break;
				}
			const TInt held = iHeld;
			Hold(-1);
			if (iDragging)
				{
				iDragging = EFalse;
				if (iGlide.Up(iScroll, Sc(60)))
					{
					iGlideTimer->Cancel();
					iGlideTimer->Start(TCallBack(GlideTick, this));
					}
				else
					DrawBand();
				break;
				}
			if (iCaught || iLongDone)
				break;
			if (LeftKey().Contains(p) && LeftKey().Contains(iDown))
				{
				if (!Back())
					Leave();
				break;
				}
			TappedL(p, held);
			break;
			}
		default:
			break;
			}
		}
	static TInt Abs(TInt a) { return a < 0 ? -a : a; }

protected:
	CEtShapes* iShapes = NULL;
	CEtRoll* iRoll = NULL;
	CEtSheet* iSheet = NULL;
	CEikEdwin* iField = NULL;
	CFont* iF[EFonts];
	TInt iW = 0, iH = 0, iUnit = 0, iHeadH = 0, iToolH = 0, iPlate = 0, iBigPlate = 0, iTb = 0;
	TInt iScroll = 0, iSel = -1, iHeld = -1;
	TPoint iDown;
	TBuf<64> iNote;			// what became of something; gone with the next touch, or after a few seconds
	TBuf<64> iNoted;		// the one the time runs for

private:
	TEtFieldGround iGround;
	CEtFrames* iGlideTimer = NULL;
	CPeriodic* iLongTimer = NULL;
	CPeriodic* iNoteTimer = NULL;
	TEtGlide iGlide;
	CFbsBitmap iPlateBmp, iPlateMask, iBigBmp, iBigMask, iKeyBmp, iKeyMask, iGoBmp, iGoMask;
	TInt iFrom = 0;
	TBool iDragging = EFalse, iCaught = EFalse, iInField = EFalse, iGrabbed = EFalse, iLongDone = EFalse, iSideways = EFalse;
	mutable TBool iMoving = EFalse;
	};

// ---- the application around a view: V has ConstructL(const TRect&), Relayout, Back and "enum { KUid = 0x... }" ------------------------------------------------------
template <class V> class CEtAppUi : public CAknAppUi
	{
public:
	~CEtAppUi()
		{
		if (iView)
			RemoveFromStack(iView);
		delete iView;
		}
	void ConstructL()
		{
		BaseConstructL(EAknEnableSkin);
		UseNativeMode(*iCoeEnv->ScreenDevice());
		if (StatusPane())
			StatusPane()->MakeVisible(EFalse);
		iView = new (ELeave) V;
		iView->ConstructL(NativeRect());
		AddToStackL(iView);
		RDebug::Printf("PH: [%x] up", (TUint)V::KUid);
		}
	void HandleCommandL(TInt aCommand)
		{
		if (aCommand == EAknSoftkeyExit || aCommand == EEikCmdExit)
			Exit();
		}
	// what the shell wants to see: with the start, or as a message when the program runs already
	TBool ProcessCommandParametersL(CApaCommandLine& aLine)
		{
		const TBool r = CAknAppUi::ProcessCommandParametersL(aLine);
		if (iView && aLine.TailEnd().Length())
			iView->AskedL(aLine.TailEnd());
		return r;
		}
	MCoeMessageObserver::TMessageResponse HandleMessageL(TUint32 aFrom, TUid aMessage, const TDesC8& aText)
		{
		if (aMessage.iUid != (TInt)V::KUid)
			return CAknAppUi::HandleMessageL(aFrom, aMessage, aText);
		if (iView)
			iView->AskedL(aText);
		return MCoeMessageObserver::EMessageHandled;
		}
	void HandleForegroundEventL(TBool aFront)
		{
		CAknAppUi::HandleForegroundEventL(aFront);
		if (iView)
			iView->Front(aFront);
		}
	void HandleResourceChangeL(TInt aType)
		{
		CAknAppUi::HandleResourceChangeL(aType);
		if (aType == KEikDynamicLayoutVariantSwitch && iView)
			{
			UseNativeMode(*iCoeEnv->ScreenDevice());
			iView->Relayout(NativeRect());
			}
		}
private:
	TRect NativeRect() const { return TRect(TPoint(0, 0), iCoeEnv->ScreenDevice()->SizeInPixels()); }
	V* iView = NULL;
	};

template <class V> class CEtDocument : public CAknDocument
	{
public:
	CEtDocument(CEikApplication& aApp) : CAknDocument(aApp) {}
	CEikAppUi* CreateAppUiL() { return new (ELeave) CEtAppUi<V>; }
	};

template <class V> class CEtApplication : public CAknApplication
	{
public:
	TUid AppDllUid() const { return TUid::Uid((TInt)V::KUid); }
	CApaDocument* CreateDocumentL() { return new (ELeave) CEtDocument<V>(*this); }
	static CApaApplication* New() { return new CEtApplication<V>; }
	};

template <class V> TInt RunEtesian() { return EikStart::RunApplication(CEtApplication<V>::New); }

#endif
