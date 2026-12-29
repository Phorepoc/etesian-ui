// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etesiancontacts.cpp -- Etesian Contacts: the people of the phone in the look of the design language, one custom-drawn window.
//   * the list: a search field, a rule with the letter above each group, the initials on a lit plate, the name; the right edge jumps by letter;
//   * a person: the name, the numbers (a touch calls, the sign beside it writes a message), e-mail, web page, address, dates, note;
//   * the editor: first and last name, company, numbers, e-mail, web page, note;
//   * a message to a number, sent from here.
// Data: etbook.h (the contacts engine; the same people as in the stock Phonebook).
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
#include <apgcli.h>
#include <badesca.h>
#include <bitdev.h>
#include <fbs.h>
#include <gdi.h>
#include <w32std.h>
#include "etbook.h"
#include "../etesianhome/etshapes.h"
#include "../etesianhome/etroll.h"
#include "../etesianhome/etsheet.h"
#include "../etesianhome/etnative.h"
#include "../etesianhome/etcall.h"
#include "../etesianhome/etanswer.h"
#include "../etesianhome/etlit.h"

const TUid KEtesianContactsUid = { 0xE7016B57 };
_LIT(KFiraRegular, "Fira Sans");
_LIT(KFiraLight, "Fira Sans Light");

const TUint32 KAccent = 0x4591FF, KField = 0x262626, KLine = 0x393839, KDim = 0xC8C8C8, KFaint = 0x8C8C8C;
static TRgb Rgb(TUint32 a) { return TRgb((a >> 16) & 0xFF, (a >> 8) & 0xFF, a & 0xFF); }

class TEtFieldGround : public MCoeControlBackground
	{
public:
	void Draw(CWindowGc& aGc, const CCoeControl&, const TRect& aRect) const
		{
		aGc.SetPenStyle(CGraphicsContext::ENullPen);
		aGc.SetBrushStyle(CGraphicsContext::ESolidBrush);
		aGc.SetBrushColor(Rgb(KField));
		aGc.DrawRect(aRect);
		}
	};

class CEtContactsView : public CCoeControl, public MEtBook, public MEtCaller, public MEtRolled, public MEtSheet, public MEikEdwinObserver
	{
public:
	enum TPage { EList, ECard, EEdit, EWrite };
	enum TSheet { ESheetDelete = 1, ESheetDiscard };
	enum TFont { EFHead, EFName, EFRow, EFBody, EFSum, EFLetter, EFBig, EFonts };

	~CEtContactsView()
		{
		delete iGlideTimer;
		delete iRoll;
		delete iField;
		delete iSheet;
		delete iCall;
		delete iAnswer;
		delete iBook;
		delete iTexts;
		delete iShapes;
		iLines.ResetAndDestroy();
		iRows.Close();
		FreeFonts();
		}
	void ConstructL(const TRect& aRect)
		{
		iShapes = new (ELeave) CEtShapes;
		iRoll = new (ELeave) CEtRoll;
		iGlideTimer = CPeriodic::NewL(CActive::EPriorityStandard);
		iSheet = new (ELeave) CEtSheet(*this, *iShapes);
		CreateWindowL();
		Window().SetPointerGrab(ETrue);
		EnableDragEvents();
		SetRect(aRect);
		Layout(aRect);
		iBook = new (ELeave) CEtBook(*this);
		TRAP(iError, iBook->OpenL());
		if (iError != KErrNone)
			RDebug::Printf("PH: [etesiancontacts] the contacts do not open: %d", iError);
		ActivateL();
		}
	void Relayout(const TRect& aRect)
		{
		SetRect(aRect);
		Layout(aRect);
		if (iSheet->Visible())
			iSheet->Move(Rect(), iUnit * 256 / 320, *iF[EFRow], *iF[EFBody]);
		MakeRows();
		if (iField)
			TRAP_IGNORE(LayFieldL());
		DrawNow();
		}
	// the key that leads out of a page; EFalse = this was the last one
	TBool Back()
		{
		if (iSheet->Visible())
			{
			iSheet->Hide();
			SheetGone();
			}
		else if (iPage == EList && iSearching)
			CloseSearch();
		else if (iPage == ECard)
			Go(EList);
		else if (iPage == EWrite)
			Go(ECard);
		else if (iPage == EEdit)
			{
			KeepField();
			if (iDirty)
				{
				iSheet->Begin(ESheetDiscard, _L("Changes are not saved"));
				iSheet->Row(_L("Save"));
				iSheet->Row(_L("Discard"));
				ShowSheet();
				}
			else
				Go(iId == KNullContactId ? EList : ECard);
			}
		else
			return EFalse;
		DrawNow();
		return ETrue;
		}

private:
	// ---- measures -------------------------------------------------------------------------------------------------------------------------------------------
	TInt Sc(TInt aDp) const { return (aDp * iUnit + 160) / 320; }
	CFont* Font(const TDesC& aName, TInt aPx, TBool aBold)
		{
		TFontSpec spec(aName, aPx);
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
		iF[EFHead] = Font(KFiraLight, Sc(21), EFalse);
		iF[EFName] = Font(KFiraLight, Sc(26), EFalse);
		iF[EFRow] = Font(KFiraRegular, Sc(16), ETrue);
		iF[EFBody] = Font(KFiraRegular, Sc(16), EFalse);
		iF[EFSum] = Font(KFiraRegular, Sc(13), EFalse);
		iF[EFLetter] = Font(KFiraRegular, Sc(13), ETrue);
		iF[EFBig] = Font(KFiraRegular, Sc(28), ETrue);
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
		}
	TInt Baseline(const CFont* aF, const TRect& aR) const { return (aR.Height() + aF->AscentInPixels() - aF->DescentInPixels()) / 2; }
	TInt RowH() const { return Sc(53); }
	TRect Band() const { return TRect(0, iPage == EList ? iHeadH + Sc(48) : iHeadH, iW, iH - iToolH); }
	TRect SearchRect() const { return TRect(Sc(11), iHeadH + Sc(4), iW - Sc(11), iHeadH + Sc(40)); }
	TRect SearchEnd() const { const TRect r = SearchRect(); return TRect(r.iBr.iX - r.Height(), r.iTl.iY, r.iBr.iX, r.iBr.iY); }
	TRect LeftKey() const { return TRect(TPoint(Sc(11), iH - iToolH + Sc(4)), TSize(iTb, iTb)); }
	TRect RightKey() const { return TRect(TPoint(iW - Sc(11) - iTb, iH - iToolH + Sc(4)), TSize(iTb, iTb)); }
	TRect MidKey() const { return TRect(TPoint((iW - iTb) / 2, iH - iToolH + Sc(4)), TSize(iTb, iTb)); }
	TRect GoKey() const { return TRect(TPoint((iW - Sc(112)) / 2, iH - iToolH + Sc(4)), TSize(Sc(112), iTb)); }

	// ---- the list -------------------------------------------------------------------------------------------------------------------------------------------
	struct TRow { TInt iY; TInt iAt; TText iLetter; };		// iAt: the place in the book; -1 = the rule with a letter
	void BookChanged()
		{
		MakeRows();
		if (iPage == ECard && !iOwnChange)
			{
			TRAPD(r, ReadCardL());
			if (r != KErrNone)		// deleted elsewhere
				Go(EList);
			}
		DrawNow();
		}
	static TText Letter(const TDesC& aName)
		{
		const TChar c(aName.Length() ? User::UpperCase(User::Fold(aName[0], TChar::EFoldAccents)) : TUint('#'));
		return c.IsAlpha() ? (TText)(TUint)c : (TText)'#';
		}
	// a word of the name begins with what is searched for
	static TBool Matches(const TDesC& aName, const TDesC& aQuery)
		{
		if (!aQuery.Length())
			return ETrue;
		TBool start = ETrue;
		for (TInt i = 0; i + aQuery.Length() <= aName.Length(); i++)
			{
			if (start && aName.Mid(i, aQuery.Length()).CompareF(aQuery) == 0)
				return ETrue;
			start = aName[i] == ' ' || aName[i] == '-';
			}
		return EFalse;
		}
	void MakeRows()
		{
		TRAPD(r, MakeRowsL());
		if (r != KErrNone)
			RDebug::Printf("PH: [etesiancontacts] list: %d", r);
		iScroll = Max(0, Min(iScroll, MaxScroll()));
		if (iSel >= iRows.Count())
			iSel = -1;
		iRoll->Stale();
		}
	void MakeRowsL()
		{
		iRows.Reset();
		iListH = 0;
		const TInt n = iBook ? iBook->CountL() : 0;
		TBuf<CEtBook::KName> name;
		TText last = 0;
		for (TInt i = 0; i < n; i++)
			{
			const TBool named = iBook->NameL(i, name);
			if (!Matches(name, iQuery) || (iQuery.Length() && !named))
				continue;
			const TText l = Letter(name);
			if (l != last)
				{
				TRow h = { iListH, -1, l };
				iRows.AppendL(h);
				iListH += Sc(28);
				last = l;
				}
			TRow w = { iListH, i, l };
			iRows.AppendL(w);
			iListH += RowH();
			}
		iListH += Sc(8);
		}
	TInt PageHeight() const
		{
		if (iPage == EList)
			return iListH;
		if (iPage == ECard)
			return CardTop() + iLines.Count() * RowH() + Sc(8);
		return iPage == EEdit ? ESlotCount * SlotH() + Sc(8) : Band().Height();
		}
	TInt MaxScroll() const { return Max(0, PageHeight() - Band().Height()); }
	void ScrollTo(TInt aY)
		{
		aY = Max(0, Min(aY, MaxScroll()));
		if (aY == iScroll)
			return;
		iScroll = aY;
		if (iPage == EEdit && iField && iSlot >= 0)
			TRAP_IGNORE(LayFieldL());
		iMoving = ETrue;
		DrawNow(Band());
		iMoving = EFalse;
		}
	static TInt GlideTick(TAny* aSelf) { return ((CEtContactsView*)aSelf)->Glide(); }
	TInt Glide()
		{
		if (iGlide.On())
			{
			const TInt to = iGlide.At();
			ScrollTo(to);
			if (iScroll != to)		// the end of the page
				iGlide.Stop();
			}
		if (!iGlide.On())
			iGlideTimer->Cancel();
		return ETrue;
		}
	TInt RowAt(TInt aY) const
		{
		const TInt y = aY - Band().iTl.iY + iScroll;
		for (TInt i = 0; i < iRows.Count(); i++)
			if (iRows[i].iAt >= 0 && y >= iRows[i].iY && y < iRows[i].iY + RowH())
				return i;
		return -1;
		}
	// the finger on the right edge: the group at that part of the list
	void Jump(TInt aY)
		{
		const TRect b = Band();
		const TInt to = (TInt)((TInt64)Max(0, Min(aY - b.iTl.iY, b.Height() - 1)) * iListH / b.Height());
		TInt at = 0;
		for (TInt i = 0; i < iRows.Count() && iRows[i].iY <= to; i++)
			if (iRows[i].iAt < 0)
				at = i;
		if (!iRows.Count())
			return;
		iJump = iRows[at].iLetter;
		iScroll = Max(0, Min(iRows[at].iY, MaxScroll()));
		DrawNow(b);
		}
	void Select(TInt aBy)
		{
		TInt i = iSel;
		do
			i += aBy;
		while (i >= 0 && i < iRows.Count() && iRows[i].iAt < 0);
		if (i < 0 || i >= iRows.Count())
			return;
		iSel = i;
		iRoll->Stale();
		const TInt top = iRows[i].iY - (i && iRows[i - 1].iAt < 0 ? Sc(28) : 0), end = iRows[i].iY + RowH();
		if (top < iScroll)
			iScroll = top;
		else if (end > iScroll + Band().Height())
			iScroll = end - Band().Height();
		DrawNow(Band());
		}

	// ---- pages --------------------------------------------------------------------------------------------------------------------------------------------
	void Go(TPage aPage)
		{
		iGlide.Stop();
		iGlideTimer->Cancel();
		if (iPage == EList && aPage != EList)
			iListAt = iScroll;
		if (iField)
			iField->SetFocus(EFalse);
		iSearching = aPage == EList && iQuery.Length() > 0;
		iPage = aPage;
		iSel = -1;
		iSlot = -1;
		iNote.Zero();
		iScroll = aPage == EList ? Min(iListAt, MaxScroll()) : 0;
		iRoll->Stale();
		DrawNow();
		}
	void ReadCardL() { iBook->ReadL(iId, iName, iCompany, iLines); }
	void OpenCard(TContactItemId aId)
		{
		iId = aId;
		TRAPD(r, ReadCardL());
		if (r != KErrNone)
			{
			RDebug::Printf("PH: [etesiancontacts] card %d: %d", aId, r);
			return;
			}
		Go(ECard);
		RDebug::Printf("PH: [etesiancontacts] card: %d lines", iLines.Count());
		}
	void OpenRow(TInt aRow)
		{
		TContactItemId id = KNullContactId;
		TRAP_IGNORE(id = iBook->IdL(iRows[aRow].iAt));
		if (id != KNullContactId)
			OpenCard(id);
		}
	void OpenEditorL(TContactItemId aId)
		{
		CDesCArrayFlat* const t = new (ELeave) CDesCArrayFlat(ESlotCount);
		CleanupStack::PushL(t);
		if (aId != KNullContactId)
			iBook->SlotsL(aId, *t);
		else
			for (TInt i = 0; i < ESlotCount; i++)
				t->AppendL(KNullDesC);
		CleanupStack::Pop(t);
		delete iTexts;
		iTexts = t;
		iId = aId;
		iDirty = EFalse;
		Go(EEdit);
		if (aId == KNullContactId)
			EditSlotL(ESlotGiven);
		}
	TInt SlotH() const { return Sc(62); }
	TRect SlotRect(TInt aSlot) const
		{
		const TInt y = Band().iTl.iY + aSlot * SlotH() + Sc(20) - iScroll;
		return TRect(Sc(11), y, iW - Sc(11), y + Sc(38));
		}
	void KeepField()
		{
		if (iPage != EEdit || iSlot < 0 || !iField || !iTexts)
			return;
		TBuf<CEtBook::KText> now;
		iField->GetText(now);
		now.Trim();
		if (now == (*iTexts)[iSlot])
			return;
		TRAP_IGNORE(iTexts->InsertL(iSlot, now); iTexts->Delete(iSlot + 1));
		iDirty = ETrue;
		}
	void EditSlotL(TInt aSlot)
		{
		KeepField();
		iSlot = aSlot;
		// the field stands in the upper part of the page, above an on-screen keyboard
		iScroll = Max(0, Min(aSlot * SlotH() - Sc(40), Max(0, ESlotCount * SlotH() + Sc(8) - Sc(120))));
		MakeFieldL();
		const TPtrC text((*iTexts)[aSlot]);
		const TBool number = aSlot >= ESlotMobile && aSlot <= ESlotPhone;
		iField->SetAknEditorInputMode(number ? EAknEditorNumericInputMode : EAknEditorTextInputMode);
		iField->SetAknEditorAllowedInputModes(number ? EAknEditorNumericInputMode : EAknEditorAllInputModes);
		iField->SetAknEditorCase(aSlot <= ESlotCompany ? EAknEditorTextCase : EAknEditorLowerCase);
		ShowFieldL(text, CEtBook::KText);
		DrawNow();
		}
	void Save()
		{
		KeepField();
		TBool any = EFalse;
		for (TInt i = 0; i < iTexts->Count(); i++)
			any = any || (*iTexts)[i].Length();
		if (!any)
			{
			Go(iId == KNullContactId ? EList : ECard);
			return;
			}
		iOwnChange = ETrue;
		TRAPD(r, iId = iBook->SaveL(iId, *iTexts));
		iOwnChange = EFalse;
		RDebug::Printf("PH: [etesiancontacts] saved: %d", r);
		if (r != KErrNone)
			{
			iNote.Format(r == KErrDiskFull ? _L("Not saved: the disk is full") : _L("Not saved (%d)"), r);
			DrawNow();
			return;
			}
		OpenCard(iId);
		}
	void WriteL(const TDesC& aNumber)
		{
		MakeFieldL();
		Go(EWrite);
		iNumber = aNumber.Left(iNumber.MaxLength());
		iField->SetAknEditorInputMode(EAknEditorTextInputMode);
		iField->SetAknEditorAllowedInputModes(EAknEditorAllInputModes);
		iField->SetAknEditorCase(EAknEditorTextCase);
		ShowFieldL(KNullDesC, CEtAnswer::KLetters);
		DrawNow();
		}
	void Send()
		{
		TBuf<CEtAnswer::KLetters> text;
		iField->GetText(text);
		text.Trim();
		if (!text.Length())
			return;
		TRAPD(r, if (!iAnswer) iAnswer = new (ELeave) CEtAnswer; iAnswer->SendL(iNumber, text));
		RDebug::Printf("PH: [etesiancontacts] message: %d", r);
		if (r == KErrNone)
			{
			Go(ECard);
			iNote = _L("Message sent");
			}
		else
			iNote.Format(_L("Not sent (%d)"), r);
		DrawNow();
		}
	void Act(TInt aLine)
		{
		const CEtLine& l = *iLines[aLine];
		TInt r = KErrNone;
		if (l.iKind == CEtLine::EPhone)
			{
			TBuf<CEtBook::KText> n;
			for (TInt i = 0; i < l.iText->Length(); i++)		// written with spaces or lines between the digits
				{
				const TText c = (*l.iText)[i];
				if ((c >= '0' && c <= '9') || c == '+' || c == '*' || c == '#' || c == 'p' || c == 'w')
					n.Append(c);
				}
			TRAP(r, if (!iCall) iCall = new (ELeave) CEtCall(*this); iCall->DialL(n));
			if (r == KErrNone)
				iNote = _L("Calling ...");
			else
				CallResult(r);
			}
		else if (l.iKind == CEtLine::EMail || l.iKind == CEtLine::EUrl)
			{
			TBuf<CEtBook::KText + 16> url;
			if (l.iKind == CEtLine::EMail)
				url = _L("mailto:");
			else if (l.iText->Find(_L("://")) < 0)
				url = _L("http://");
			url.Append(*l.iText);
			TRAP(r, OpenUrlL(url));
			if (r != KErrNone)
				iNote.Format(_L("Nothing opens this address (%d)"), r);
			}
		RDebug::Printf("PH: [etesiancontacts] line of kind %d: %d", l.iKind, r);
		DrawNow();
		}
	void OpenUrlL(const TDesC& aUrl)
		{
		RApaLsSession ls;
		User::LeaveIfError(ls.Connect());
		CleanupClosePushL(ls);
		TUid app = KNullUid;
		const TPtrC8 type(aUrl.Left(7) == _L("mailto:") ? _L8("x-epoc-url/mailto") : aUrl.Left(5) == _L("https") ? _L8("x-epoc-url/https") : _L8("x-epoc-url/http"));
		User::LeaveIfError(ls.AppForDataType(TDataType(type), app));
		if (app == KNullUid)
			User::Leave(KErrNotFound);
		TThreadId id;
		User::LeaveIfError(ls.StartDocument(aUrl, app, id));
		CleanupStack::PopAndDestroy(&ls);
		}
	void CallResult(TInt aErr)
		{
		RDebug::Printf("PH: [etesiancontacts] call: %d", aErr);
		if (aErr == KErrNone)
			iNote.Zero();
		else
			iNote.Format(_L("Call failed (%d)"), aErr);
		DrawNow();
		}
	void SheetPicked(TInt aSheet, TInt aRow)
		{
		iSheet->Hide();
		if (aSheet == ESheetDelete && aRow == 0)
			{
			iOwnChange = ETrue;
			TRAPD(r, iBook->DeleteL(iId));
			iOwnChange = EFalse;
			RDebug::Printf("PH: [etesiancontacts] deleted: %d", r);
			if (r == KErrNone)
				{
				MakeRows();
				Go(EList);
				}
			else
				iNote.Format(_L("Not deleted (%d)"), r);
			}
		else if (aSheet == ESheetDiscard)
			{
			if (aRow == 0)
				Save();
			else
				Go(iId == KNullContactId ? EList : ECard);
			}
		DrawNow();
		}

	// ---- the text field ----------------------------------------------------------------------------------------------------------------------------------------
	void MakeFieldL()
		{
		// a new one for every kind of input: a field that took digits keeps their letter case for the text that follows
		if (iField)
			iField->SetFocus(EFalse);
		delete iField;
		iField = NULL;
		CEikEdwin* const f = new (ELeave) CEikEdwin;
		CleanupStack::PushL(f);
		f->SetContainerWindowL(*this);
		f->ConstructL(CEikEdwin::EResizable, 0, CEtBook::KText, 1);
		f->OverrideColorL(EColorControlText, KRgbWhite);
		f->OverrideColorL(EColorControlBackground, Rgb(KField));
		f->OverrideColorL(EColorWindowText, KRgbWhite);
		f->OverrideColorL(EColorWindowBackground, Rgb(KField));
		f->SetBorder(TGulBorder::ENone);
		f->SetBackground(&iGround);
		f->SetAknEditorFlags(EAknEditorFlagNoT9 | EAknEditorFlagNoEditIndicators);
		f->SetEdwinObserver(this);
		CleanupStack::Pop(f);
		iField = f;
		LayFieldL();
		iField->ActivateL();
		}
	TBool FieldThere() const { return iField && !iSheet->Visible() && ((iPage == EList && iSearching) || (iPage == EEdit && iSlot >= 0) || iPage == EWrite); }
	TInt CountComponentControls() const { return FieldThere() ? 1 : 0; }
	CCoeControl* ComponentControl(TInt) const { return iField; }
	TRect WriteRect() const { const TRect b = Band(); return TRect(Sc(11), b.iTl.iY + Sc(8), iW - Sc(11), Min(b.iBr.iY - Sc(28), b.iTl.iY + Sc(132))); }
	TRect FieldBox() const { return iPage == EList ? SearchRect() : iPage == EWrite ? WriteRect() : SlotRect(Max(0, iSlot)); }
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
		r.iBr.iX -= iPage == EList ? r.Height() : Sc(14);
		if (iPage == EWrite)
			r.Shrink(0, Sc(8));
		else
			{
			const TInt h = Min(r.Height(), iF[EFBody]->HeightInPixels() + Sc(6));
			r.iTl.iY += (r.Height() - h) / 2 + Sc(1);
			r.iBr.iY = r.iTl.iY + h;
			}
		iField->SetRect(r);
		}
	void ShowFieldL(const TDesC& aText, TInt aLimit)
		{
		iField->SetTextLimit(aLimit);
		iField->SetTextL(&aText);
		LayFieldL();
		iField->SetFocus(ETrue);
		iField->SetCursorPosL(aText.Length(), EFalse);
		AskKeyboard();
		}
	void AskKeyboard()
		{
		MCoeFepAwareTextEditor* const text = iField->InputCapabilities().FepAwareTextEditor();
		MCoeFepAwareTextEditor_Extension1* const ext = text ? text->Extension1() : NULL;
		CAknEdwinState* const state = ext ? static_cast<CAknEdwinState*>(ext->State(KNullUid)) : NULL;
		if (state)
			TRAP_IGNORE(state->ReportAknEdStateEventL(MAknEdStateObserver::EAknActivatePenInputRequest));
		}
	void HandleEdwinEventL(CEikEdwin*, TEdwinEvent aEvent)
		{
		if (aEvent != EEventTextUpdate || iPage != EList || !iSearching)
			return;
		TBuf<KQuery> now;
		iField->GetText(now);
		now.TrimLeft();
		if (now == iQuery)
			return;
		iQuery = now;
		iScroll = 0;
		iSel = -1;
		MakeRows();
		DrawNow();
		}
	void OpenSearchL()
		{
		MakeFieldL();
		iSearching = ETrue;
		iField->SetAknEditorInputMode(EAknEditorTextInputMode);
		iField->SetAknEditorAllowedInputModes(EAknEditorAllInputModes);
		iField->SetAknEditorCase(EAknEditorLowerCase);
		const TBuf<KQuery> was(iQuery);
		ShowFieldL(was, KQuery);
		DrawNow();
		}
	void CloseSearch()
		{
		iSearching = EFalse;
		iField->SetFocus(EFalse);
		iQuery.Zero();
		iScroll = 0;
		iSel = -1;
		MakeRows();
		}

	// ---- drawing ------------------------------------------------------------------------------------------------------------------------------------------
	void Text(CBitmapContext& aGc, TInt aFont, const TDesC& aText, const TRect& aR, TRgb aColour, CGraphicsContext::TTextAlign aAlign = CGraphicsContext::ELeft) const
		{
		TBuf<CEtBook::KText + 2> t(aText.Left(CEtBook::KText));
		AknTextUtils::ClipToFit(t, *iF[aFont], aR.Width());
		aGc.SetBrushStyle(CGraphicsContext::ENullBrush);
		aGc.SetPenStyle(CGraphicsContext::ESolidPen);
		aGc.SetPenColor(aColour);
		aGc.UseFont(iF[aFont]);
		aGc.DrawText(t, aR, Baseline(iF[aFont], aR), aAlign);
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
	static void Initials(const TDesC& aName, TDes& aOut)
		{
		aOut.Zero();
		if (!aName.Length())
			return;
		aOut.Append(User::UpperCase(aName[0]));
		const TInt last = aName.LocateReverse(' ');
		if (last > 0 && last + 1 < aName.Length())
			aOut.Append(User::UpperCase(aName[last + 1]));
		}
	void Plate(CBitmapContext& aGc, const TPoint& aAt, const TDesC& aName, TBool aBig) const
		{
		const CFbsBitmap& b = aBig ? iBigBmp : iPlateBmp;
		const TSize s = b.SizeInPixels();
		aGc.BitBltMasked(aAt, &b, TRect(TPoint(0, 0), s), aBig ? &iBigMask : &iPlateMask, ETrue);
		TBuf<2> i;
		Initials(aName, i);
		Text(aGc, aBig ? EFBig : EFRow, i, TRect(aAt, s), KRgbWhite, CGraphicsContext::ECenter);
		}
	void DrawRolled(CFbsBitGc& aGc, const TRect& aStrip) { DrawList(aGc, aStrip); }
	void DrawList(CBitmapContext& aGc, const TRect& aStrip) const
		{
		Bar(aGc, aStrip, KRgbBlack);
		const TRect b = Band();
		if (!iRows.Count())
			{
			Text(aGc, EFBody, iError != KErrNone ? _L("The contacts cannot be opened") : !iBook || !iBook->Ready() ? _L("Loading ...") : iQuery.Length() ? _L("Nobody of this name") : _L("No contacts"),
				b, Rgb(KDim), CGraphicsContext::ECenter);
			return;
			}
		TBuf<CEtBook::KName> name;
		for (TInt i = 0; i < iRows.Count(); i++)
			{
			const TRow& w = iRows[i];
			const TInt y = b.iTl.iY + w.iY - iScroll, h = w.iAt < 0 ? Sc(28) : RowH();
			if (y >= aStrip.iBr.iY)
				break;
			if (y + h <= aStrip.iTl.iY)
				continue;
			if (w.iAt < 0)
				{
				TBuf<1> l;
				l.Append(w.iLetter);
				Bar(aGc, TRect(Sc(11), y + h / 2, iW - Sc(44), y + h / 2 + Max(1, Sc(1))), Rgb(KLine));
				Text(aGc, EFLetter, l, TRect(iW - Sc(40), y, iW - Sc(12), y + h), Rgb(KFaint), CGraphicsContext::ECenter);
				continue;
				}
			TBool named = EFalse;
			TRAP_IGNORE(named = iBook->NameL(w.iAt, name));
			if (i == iSel || i == iHeld)
				iShapes->Fill(aGc, TRect(Sc(4), y + Sc(2), iW - Sc(4), y + h - Sc(2)), Sc(12), Rgb(i == iHeld ? 0x1F3F6E : KField));
			Plate(aGc, TPoint(Sc(11), y + (h - iPlate) / 2), name, EFalse);
			Text(aGc, EFRow, named ? (const TDesC&)name : (const TDesC&)KNoName, TRect(Sc(11) + iPlate + Sc(12), y, iW - Sc(28), y + h), named ? KRgbWhite : Rgb(KFaint));
			}
		}
	TInt CardTop() const { return iBigPlate + Sc(24); }
	TRect LineRect(TInt aLine) const { const TInt y = Band().iTl.iY + CardTop() + aLine * RowH() - iScroll; return TRect(0, y, iW, y + RowH()); }
	TRect MessageKey(TInt aLine) const { const TRect r = LineRect(aLine); return TRect(TPoint(iW - Sc(11) - iTb, r.iTl.iY + (r.Height() - iTb) / 2), TSize(iTb, iTb)); }
	void DrawCard(CBitmapContext& aGc) const
		{
		const TInt y = Band().iTl.iY + Sc(8) - iScroll, x = Sc(11) + iBigPlate + Sc(14);
		Plate(aGc, TPoint(Sc(11), y), iName, ETrue);
		const TInt lines = iCompany.Length() ? Sc(20) : 0, nh = Sc(34), top = y + (iBigPlate - nh - lines) / 2;
		Text(aGc, EFName, iName.Length() ? (const TDesC&)iName : (const TDesC&)KNoName, TRect(x, top, iW - Sc(11), top + nh), KRgbWhite);
		if (lines)
			Text(aGc, EFBody, iCompany, TRect(x, top + nh, iW - Sc(11), top + nh + lines), Rgb(KDim));
		for (TInt i = 0; i < iLines.Count(); i++)
			{
			const CEtLine& l = *iLines[i];
			const TRect r = LineRect(i);
			if (i == iSel || i == iHeld)
				iShapes->Fill(aGc, TRect(Sc(4), r.iTl.iY + Sc(2), iW - Sc(4), r.iBr.iY - Sc(2)), Sc(12), Rgb(i == iHeld ? 0x1F3F6E : KField));
			Bar(aGc, TRect(Sc(11), r.iTl.iY, iW - Sc(11), r.iTl.iY + Max(1, Sc(1))), Rgb(KLine));
			const TInt right = l.iKind == CEtLine::EPhone ? MessageKey(i).iTl.iX - Sc(8) : iW - Sc(11);
			Text(aGc, EFSum, l.iLabel, TRect(Sc(11), r.iTl.iY + Sc(6), right, r.iTl.iY + Sc(23)), Rgb(KFaint));
			Text(aGc, EFBody, *l.iText, TRect(Sc(11), r.iTl.iY + Sc(23), right, r.iBr.iY - Sc(5)), l.iKind == CEtLine::EPlain ? KRgbWhite : Rgb(KAccent));
			if (l.iKind == CEtLine::EPhone)
				{
				const TRect k = MessageKey(i);
				aGc.BitBltMasked(k.iTl, &iKeyBmp, TRect(TPoint(0, 0), k.Size()), &iKeyMask, ETrue);
				Bubble(aGc, k);
				}
			}
		}
	void DrawEditor(CBitmapContext& aGc) const
		{
		for (TInt i = 0; iTexts && i < ESlotCount; i++)
			{
			const TRect r = SlotRect(i);
			Text(aGc, EFSum, CEtBook::Label(i), TRect(r.iTl.iX + Sc(4), r.iTl.iY - Sc(18), r.iBr.iX, r.iTl.iY - Sc(1)), Rgb(KFaint));
			iShapes->Fill(aGc, r, Sc(12), Rgb(KField));
			if (i == iSlot)
				iShapes->Outline(aGc, r, Sc(12), Max(1, Sc(1)), Rgb(KAccent));
			if (i != iSlot || !FieldThere())
				Text(aGc, EFBody, (*iTexts)[i], TRect(r.iTl.iX + Sc(14), r.iTl.iY, r.iBr.iX - Sc(14), r.iBr.iY), KRgbWhite);
			}
		}
	void DrawWriter(CBitmapContext& aGc) const
		{
		const TRect r = WriteRect();
		iShapes->Fill(aGc, r, Sc(12), Rgb(KField));
		Text(aGc, EFSum, iNumber, TRect(r.iTl.iX + Sc(4), r.iBr.iY + Sc(4), r.iBr.iX, r.iBr.iY + Sc(24)), Rgb(KFaint));
		}
	// the signs, lines with round ends
	void Bubble(CBitmapContext& aGc, const TRect& aR) const
		{
		const TInt w = aR.Width() * 50 / 100, h = aR.Height() * 34 / 100, s = Max(1, Sc(3) / 2);
		const TInt x0 = aR.iTl.iX + (aR.Width() - w) / 2, y0 = aR.iTl.iY + aR.Height() * 28 / 100, x1 = x0 + w, y1 = y0 + h, t = h * 45 / 100;
		iShapes->Line(aGc, TPoint(x0, y0), TPoint(x1, y0), s, KRgbWhite);
		iShapes->Line(aGc, TPoint(x1, y0), TPoint(x1, y1), s, KRgbWhite);
		iShapes->Line(aGc, TPoint(x1, y1), TPoint(x0 + 2 * t, y1), s, KRgbWhite);
		iShapes->Line(aGc, TPoint(x0 + 2 * t, y1), TPoint(x0 + t, y1 + t), s, KRgbWhite);
		iShapes->Line(aGc, TPoint(x0 + t, y1 + t), TPoint(x0 + t, y1), s, KRgbWhite);
		iShapes->Line(aGc, TPoint(x0 + t, y1), TPoint(x0, y1), s, KRgbWhite);
		iShapes->Line(aGc, TPoint(x0, y1), TPoint(x0, y0), s, KRgbWhite);
		}
	enum TSign { EBack, EPlus, EPen, EBin };
	void Key(CBitmapContext& aGc, const TRect& aR, TSign aSign) const
		{
		aGc.BitBltMasked(aR.iTl, &iKeyBmp, TRect(TPoint(0, 0), aR.Size()), &iKeyMask, ETrue);
		const TInt w = aR.Width(), s = Sc(2), x = aR.iTl.iX, y = aR.iTl.iY;
		const TPoint c(x + w / 2, y + w / 2);
		if (aSign == EBack)
			{
			const TPoint mid(x + w * 4 / 10, c.iY);
			iShapes->Line(aGc, TPoint(x + w * 6 / 10, y + w / 4), mid, s, KRgbWhite);
			iShapes->Line(aGc, mid, TPoint(x + w * 6 / 10, y + w * 3 / 4), s, KRgbWhite);
			}
		else if (aSign == EPlus)
			{
			iShapes->Line(aGc, TPoint(c.iX - w / 4, c.iY), TPoint(c.iX + w / 4, c.iY), s, KRgbWhite);
			iShapes->Line(aGc, TPoint(c.iX, c.iY - w / 4), TPoint(c.iX, c.iY + w / 4), s, KRgbWhite);
			}
		else if (aSign == EPen)
			{
			const TPoint a(x + w * 28 / 100, y + w * 72 / 100), b(x + w * 66 / 100, y + w * 26 / 100), d(x + w * 75 / 100, y + w * 35 / 100), e(x + w * 37 / 100, y + w * 71 / 100);
			const TPoint f(x + w * 30 / 100, y + w * 62 / 100);
			const TInt t = Max(1, Sc(3) / 2);
			iShapes->Line(aGc, f, b, t, KRgbWhite);
			iShapes->Line(aGc, b, d, t, KRgbWhite);
			iShapes->Line(aGc, d, e, t, KRgbWhite);
			iShapes->Line(aGc, e, a, t, KRgbWhite);
			iShapes->Line(aGc, a, f, t, KRgbWhite);
			}
		else
			{
			const TInt t = Max(1, Sc(3) / 2), l = x + w * 32 / 100, r = x + w * 68 / 100, u = y + w * 34 / 100, d = y + w * 74 / 100;
			iShapes->Line(aGc, TPoint(l - w * 5 / 100, u), TPoint(r + w * 5 / 100, u), t, KRgbWhite);
			iShapes->Line(aGc, TPoint(c.iX - w * 7 / 100, y + w * 27 / 100), TPoint(c.iX + w * 7 / 100, y + w * 27 / 100), t, KRgbWhite);
			iShapes->Line(aGc, TPoint(l, u), TPoint(l + w * 4 / 100, d), t, KRgbWhite);
			iShapes->Line(aGc, TPoint(l + w * 4 / 100, d), TPoint(r - w * 4 / 100, d), t, KRgbWhite);
			iShapes->Line(aGc, TPoint(r - w * 4 / 100, d), TPoint(r, u), t, KRgbWhite);
			iShapes->Line(aGc, TPoint(c.iX, u + w * 9 / 100), TPoint(c.iX, d - w * 9 / 100), t, KRgbWhite);
			}
		}
	// a pointer in every branch: "?:" between a buffer and a literal would cut the text off
	TPtrC Head() const
		{
		switch (iPage)
			{
		case EList: return _L("Contacts");
		case ECard: return _L("Contact");
		case EWrite: return TPtrC(iName);
		default: return iId == KNullContactId ? _L("New contact") : _L("Edit contact");
			}
		}
	void DrawBand(CWindowGc& gc) const
		{
		const TRect b = Band();
		gc.SetClippingRect(b);
		if (iPage == EList)
			{
			CEtContactsView* const self = const_cast<CEtContactsView*>(this);
			if (iRoll->To(*self, b, iScroll))
				gc.BitBlt(b.iTl, iRoll->Picture());
			else
				DrawList(gc, b);
			if (iJump)
				{
				const TInt s = Sc(84);
				const TRect r(TPoint((iW - s) / 2, b.iTl.iY + (b.Height() - s) / 2), TSize(s, s));
				iShapes->Squircle(gc, r, 0, Rgb(KAccent));
				TBuf<1> l;
				l.Append(iJump);
				Text(gc, EFBig, l, r, KRgbWhite, CGraphicsContext::ECenter);
				}
			if (iListH > b.Height() && (iJump || iGlide.On() || iDragging))
				{
				const TInt h = Max(Sc(24), b.Height() * b.Height() / iListH), y = b.iTl.iY + (b.Height() - h) * iScroll / Max(1, MaxScroll());
				iShapes->Fill(gc, TRect(iW - Sc(6), y, iW - Sc(3), y + h), Sc(1), Rgb(KFaint));
				}
			}
		else
			{
			Bar(gc, b, KRgbBlack);
			if (iPage == ECard)
				DrawCard(gc);
			else if (iPage == EEdit)
				DrawEditor(gc);
			else
				DrawWriter(gc);
			}
		if (iNote.Length())
			{
			const TRect r(Sc(11), b.iBr.iY - Sc(40), iW - Sc(11), b.iBr.iY - Sc(6));
			iShapes->Fill(gc, r, Sc(12), Rgb(KLine));
			Text(gc, EFBody, iNote, r, KRgbWhite, CGraphicsContext::ECenter);
			}
		gc.CancelClippingRect();
		}
	void Draw(const TRect&) const
		{
		CWindowGc& gc = SystemGc();
		if (!iMoving)
			{
			Bar(gc, TRect(0, 0, iW, Band().iTl.iY), KRgbBlack);
			const TRect head(Sc(11), 0, iW - Sc(11), iHeadH);
			Text(gc, EFHead, Head(), head, KRgbWhite);
			if (iPage == EList)
				{
				const TRect r = SearchRect(), e = SearchEnd();
				iShapes->Fill(gc, r, r.Height() / 2, Rgb(KField));
				if (!iSearching)
					Text(gc, EFBody, _L("Search"), TRect(r.iTl.iX + Sc(14), r.iTl.iY, e.iTl.iX, r.iBr.iY), Rgb(KFaint));
				const TInt q = e.Width();
				if (iSearching)
					{
					iShapes->Line(gc, e.iTl + TPoint(q * 36 / 100, q * 36 / 100), e.iTl + TPoint(q * 64 / 100, q * 64 / 100), Sc(2), Rgb(KDim));
					iShapes->Line(gc, e.iTl + TPoint(q * 36 / 100, q * 64 / 100), e.iTl + TPoint(q * 64 / 100, q * 36 / 100), Sc(2), Rgb(KDim));
					}
				else
					{
					const TRect g(e.iTl + TPoint(q * 28 / 100, q * 28 / 100), TSize(q * 34 / 100, q * 34 / 100));
					iShapes->Outline(gc, g, g.Width() / 2, Sc(2), Rgb(KDim));
					iShapes->Line(gc, e.iTl + TPoint(q * 59 / 100, q * 59 / 100), e.iTl + TPoint(q * 71 / 100, q * 71 / 100), Sc(2), Rgb(KDim));
					}
				}
			Bar(gc, TRect(0, iH - iToolH, iW, iH), KRgbBlack);
			Key(gc, LeftKey(), EBack);
			if (iPage == EList)
				Key(gc, RightKey(), EPlus);
			else if (iPage == ECard)
				{
				Key(gc, MidKey(), EPen);
				Key(gc, RightKey(), EBin);
				}
			else
				{
				const TRect g = GoKey();
				gc.BitBltMasked(g.iTl, &iGoBmp, TRect(TPoint(0, 0), g.Size()), &iGoMask, ETrue);
				Text(gc, EFRow, iPage == EEdit ? _L("Save") : _L("Send"), g, KRgbWhite, CGraphicsContext::ECenter);
				}
			}
		DrawBand(gc);
		if (iSheet->Visible())
			iSheet->Draw(gc);
		}

	// ---- touches and keys --------------------------------------------------------------------------------------------------------------------------------------
	void ShowSheet()
		{
		iSheet->Show(Rect(), iUnit * 256 / 320, *iF[EFRow], *iF[EFBody]);
		if (iField)
			iField->SetFocus(EFalse);
		}
	// closed without a choice: the editor goes on where it was
	void SheetGone()
		{
		if (!iSheet->Visible() && iPage == EEdit && iSlot >= 0)
			iField->SetFocus(ETrue);
		}
	void AskDelete()
		{
		TBuf<48> t;
		iShort = iName.Left(iShort.MaxLength());
		t.Format(_L("Delete %S?"), &iShort);
		iSheet->Begin(ESheetDelete, t);
		iSheet->Row(_L("Delete"));
		iSheet->Row(_L("Cancel"));
		ShowSheet();
		DrawNow();
		}
	void Leave() { CEikonEnv::Static()->EikAppUi()->HandleCommandL(EEikCmdExit); }
	TKeyResponse OfferKeyEventL(const TKeyEvent& aKey, TEventCode aType)
		{
		const TUint c = aKey.iCode;
		if (aType == EEventKey && iSheet->Visible())
			{
			iSheet->Key(c);
			SheetGone();
			DrawNow();
			return EKeyWasConsumed;
			}
		if (aType == EEventKey && c == EKeyEscape)
			{
			if (!Back())
				Leave();
			return EKeyWasConsumed;
			}
		const TBool up = c == EKeyUpArrow, down = c == EKeyDownArrow, enter = c == EKeyEnter || c == EKeyDevice3;
		if (aType == EEventKey && iPage == EList)
			{
			if (up || down)
				{
				Select(down ? 1 : -1);
				return EKeyWasConsumed;
				}
			if (enter)
				{
				if (iSel < 0 && iSearching)
					Select(1);
				if (iSel >= 0)
					OpenRow(iSel);
				return EKeyWasConsumed;
				}
			if (!iSearching && c > ' ' && c < 0xF000)		// typing searches
				OpenSearchL();
			}
		else if (aType == EEventKey && iPage == ECard)
			{
			if ((up || down) && iLines.Count())
				{
				iSel = Max(0, Min(iSel + (down ? 1 : -1), iLines.Count() - 1));
				const TInt top = CardTop() + iSel * RowH();
				iScroll = iSel == 0 ? 0 : Max(0, Min(MaxScroll(), Max(top + RowH() - Band().Height(), Min(iScroll, top))));
				DrawNow();
				}
			else if (enter && iSel >= 0)
				Act(iSel);
			return up || down || enter ? EKeyWasConsumed : EKeyWasNotConsumed;
			}
		else if (aType == EEventKey && iPage == EEdit && (up || down || enter))
			{
			const TInt to = iSlot + (up ? -1 : 1);
			if (to >= 0 && to < ESlotCount)
				EditSlotL(to);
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
			iDragging = EFalse;
			iGlide.Down();
			iGlide.Move(p.iY);
			iNote.Zero();
			if (iPage == EList && iListH > b.Height() && b.Contains(p) && p.iX >= iW - Sc(24))
				Jump(p.iY);
			else if (b.Contains(p) && !iCaught)
				Hold(iPage == EList ? RowAt(p.iY) : iPage == ECard ? LineAt(p) : -1);
			break;
		case TPointerEvent::EDrag:
			if (iJump)
				{
				Jump(p.iY);
				break;
				}
			if (!b.Contains(iDown))
				break;
			iGlide.Move(p.iY);
			if (!iDragging && Abs(p.iY - iDown.iY) > Sc(8))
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
			if (iJump)
				{
				iJump = 0;
				DrawNow(b);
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
					iGlideTimer->Start(16000, 16000, TCallBack(GlideTick, this));
					}
				else
					DrawNow(b);
				break;
				}
			if (!iCaught)
				TappedL(p, held);
			break;
			}
		default:
			break;
			}
		}
	static TInt Abs(TInt a) { return a < 0 ? -a : a; }
	void Hold(TInt aRow)
		{
		if (aRow == iHeld)
			return;
		iHeld = aRow;
		iRoll->Stale();
		DrawNow(Band());
		}
	TInt LineAt(const TPoint& aP) const
		{
		for (TInt i = 0; i < iLines.Count(); i++)
			if (LineRect(i).Contains(aP) && iLines[i]->iKind != CEtLine::EPlain)
				return i;
		return -1;
		}
	void TappedL(const TPoint& aP, TInt aHeld)
		{
		if (LeftKey().Contains(aP) && LeftKey().Contains(iDown))
			{
			if (!Back())
				Leave();
			return;
			}
		if (iPage == EList)
			{
			if (RightKey().Contains(aP))
				OpenEditorL(KNullContactId);
			else if (iSearching && SearchEnd().Contains(aP))
				{
				CloseSearch();
				DrawNow();
				}
			else if (SearchRect().Contains(aP))
				OpenSearchL();
			else if (aHeld >= 0 && aHeld == RowAt(aP.iY))
				OpenRow(aHeld);
			}
		else if (iPage == ECard)
			{
			if (MidKey().Contains(aP))
				OpenEditorL(iId);
			else if (RightKey().Contains(aP))
				AskDelete();
			else if (aHeld >= 0 && aHeld == LineAt(aP))
				{
				if (iLines[aHeld]->iKind == CEtLine::EPhone && MessageKey(aHeld).Contains(aP))
					WriteL(*iLines[aHeld]->iText);
				else
					Act(aHeld);
				}
			}
		else if (GoKey().Contains(aP))
			{
			if (iPage == EEdit)
				Save();
			else
				Send();
			}
		else if (iPage == EEdit)
			for (TInt i = 0; i < ESlotCount; i++)
				if (SlotRect(i).Contains(aP) && Band().Contains(aP))
					{
					EditSlotL(i);
					break;
					}
		}

	enum { KQuery = 32 };
	static const TLitC<9> KNoName;

	CEtBook* iBook = NULL;
	CEtShapes* iShapes = NULL;
	CEtRoll* iRoll = NULL;
	CEtSheet* iSheet = NULL;
	CEtCall* iCall = NULL;
	CEtAnswer* iAnswer = NULL;
	CEikEdwin* iField = NULL;
	TEtFieldGround iGround;
	CPeriodic* iGlideTimer = NULL;
	TEtGlide iGlide;
	CFont* iF[EFonts];
	CFbsBitmap iPlateBmp, iPlateMask, iBigBmp, iBigMask, iKeyBmp, iKeyMask, iGoBmp, iGoMask;
	TInt iW = 0, iH = 0, iUnit = 0, iHeadH = 0, iToolH = 0, iPlate = 0, iBigPlate = 0, iTb = 0;

	TPage iPage = EList;
	RArray<TRow> iRows;
	TInt iListH = 0, iScroll = 0, iListAt = 0, iSel = -1, iHeld = -1, iFrom = 0, iError = KErrNone;
	TBuf<KQuery> iQuery;
	TBool iSearching = EFalse, iDragging = EFalse, iCaught = EFalse, iInField = EFalse, iMoving = EFalse, iOwnChange = EFalse;
	TText iJump = 0;
	TPoint iDown;

	TContactItemId iId = KNullContactId;
	TBuf<CEtBook::KName> iName, iCompany;
	RPointerArray<CEtLine> iLines;
	TBuf<64> iNote;			// what became of a call, a message, a change
	TBuf<32> iShort;

	CDesCArrayFlat* iTexts = NULL;
	TInt iSlot = -1;
	TBool iDirty = EFalse;
	TBuf<48> iNumber;
	};

const TLitC<9> CEtContactsView::KNoName = { 9, { '(', 'N', 'o', ' ', 'n', 'a', 'm', 'e', ')', 0 } };

class CEtContactsAppUi : public CAknAppUi
	{
public:
	TRect NativeRect() const { return TRect(TPoint(0, 0), iCoeEnv->ScreenDevice()->SizeInPixels()); }
	void ConstructL()
		{
		BaseConstructL(EAknEnableSkin);
		UseNativeMode(*iCoeEnv->ScreenDevice());
		if (StatusPane())
			StatusPane()->MakeVisible(EFalse);
		iView = new (ELeave) CEtContactsView;
		iView->ConstructL(NativeRect());
		AddToStackL(iView);
		RDebug::Printf("PH: [etesiancontacts] up");
		}
	~CEtContactsAppUi()
		{
		if (iView)
			RemoveFromStack(iView);
		delete iView;
		}
	void HandleCommandL(TInt aCommand)
		{
		if (aCommand == EAknSoftkeyExit || aCommand == EEikCmdExit)
			Exit();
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
	CEtContactsView* iView = NULL;
	};

class CEtContactsDocument : public CAknDocument
	{
public:
	CEtContactsDocument(CEikApplication& aApp) : CAknDocument(aApp) {}
	CEikAppUi* CreateAppUiL() { return new (ELeave) CEtContactsAppUi; }
	};

class CEtContactsApplication : public CAknApplication
	{
public:
	TUid AppDllUid() const { return KEtesianContactsUid; }
	CApaDocument* CreateDocumentL() { return new (ELeave) CEtContactsDocument(*this); }
	};

LOCAL_C CApaApplication* NewApplication() { return new CEtContactsApplication; }
GLDEF_C TInt E32Main() { return EikStart::RunApplication(NewApplication); }
