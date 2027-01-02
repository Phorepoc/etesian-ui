// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etesiancontacts.cpp -- Etesian Contacts: the people of the phone in the look of the design language, one custom-drawn window.
//   * the list: a search field, a rule with the letter above each group, the picture or the initials on a lit plate, the name; the right edge jumps by letter;
//   * a person: the name, a star for the favourites of the phonebook, the numbers (a touch calls, the sign beside it writes a message), e-mail, web page, address, dates, note;
//   * the editor: first and last name, company, numbers, e-mail, web page, note;
//   * a message to a number, sent from here;
//   * a picture for a person, out of the Images folders (etpics.h).
// Data: etbook.h (the contacts engine; the same people as in the stock Phonebook).
#include <apgcli.h>
#include <badesca.h>
#include "etbook.h"
#include "etface.h"
#include "etpics.h"
#include "../etesianhome/etview.h"
#include "../etesianhome/etcall.h"
#include "../etesianhome/etanswer.h"

class CEtContactsView : public CEtView, public MEtBook, public MEtCaller, public MEtFaces, public MEtPictures
	{
public:
	enum { KUid = 0xE7016B57 };
	enum TPage { EList, ECard, EEdit, EWrite, EPick };
	enum TSheet { ESheetDelete = 1, ESheetDiscard, ESheetPicture };

	~CEtContactsView()
		{
		delete iCall;
		delete iAnswer;
		delete iSmall;
		delete iPics;
		delete iFaces;
		delete iBook;
		delete iTexts;
		iLines.ResetAndDestroy();
		iRows.Close();
		}
	void ConstructL(const TRect& aRect)
		{
		StartL(aRect);
		iBook = new (ELeave) CEtBook(*this);
		iFaces = new (ELeave) CEtFaces(*iBook, *this);
		TRAP(iError, iBook->OpenL());
		if (iError != KErrNone)
			RDebug::Printf("PH: [etesiancontacts] the contacts do not open: %d", iError);
		ActivateL();
		}

private:
	TInt RowH() const { return Sc(53); }
	TRect Band() const { return TRect(0, iPage == EList ? iHeadH + Sc(48) : iHeadH, iW, iH - iToolH); }
	TBool Rolls() const { return iPage == EList || iPage == ECard || iPage == EPick; }
	void LaidOut() { MakeRows(); }
	TBool StepBack()
		{
		if (iPage == EList && iSearching)
			CloseSearch();
		else if (iPage == ECard)
			Go(EList);
		else if (iPage == EWrite || iPage == EPick)
			Go(ECard);
		else if (iPage == EEdit)
			{
			KeepField();
			if (iDirty)
				{
				iSheet->Begin(ESheetDiscard, _L("Save the changes?"));
				iSheet->Row(_L("Save"));
				iSheet->Row(_L("Discard"), ETrue);
				ShowSheet();
				}
			else
				Go(iId == KNullContactId ? EList : ECard);
			}
		else
			return EFalse;
		return ETrue;
		}

	// ---- the list -------------------------------------------------------------------------------------------------------------------------------------------
	struct TRow { TInt iY; TInt iAt; TText iLetter; };		// iAt: the place in the book; -1 = the rule with a letter
	void FaceReady()
		{
		iRoll->Stale();
		if (Rolls())
			DrawBand();
		}
	void BookChanged()
		{
		if (iFaces)
			iFaces->Stale();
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
			if (!CEtBook::Matches(name, iQuery) || (iQuery.Length() && !named))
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
		if (iPage == EPick)
			return Sc(16) + (PicCount() + PicCols() - 1) / PicCols() * (PicSide() + Sc(4));
		return iPage == EEdit ? ESlotCount * SlotH() + Sc(8) : Band().Height();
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
		DrawBand();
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
		Show(top, end);
		DrawBand();
		}

	// ---- pages --------------------------------------------------------------------------------------------------------------------------------------------
	void Go(TPage aPage)
		{
		static const TInt8 level[] = { 0, 1, 2, 3, 3 };		// how far in each page lies
		Slide(level[aPage] - level[iPage]);
		Still();
		if (iPage == EList && aPage != EList)
			iListAt = iScroll;
		if (iPage == EPick && aPage != EPick)
			{
			iFaces->DropPictures();
			delete iPics;
			iPics = NULL;
			}
		CloseField();
		iSearching = aPage == EList && iQuery.Length() > 0;
		iPage = aPage;
		iSel = -1;
		iSlot = -1;
		iNote.Zero();
		iScroll = aPage == EList ? Min(iListAt, MaxScroll()) : 0;
		iRoll->Stale();
		if (iSearching)
			TRAP_IGNORE(OpenFieldL(TBuf<KQuery>(iQuery), KQuery, EAknEditorLowerCase, EFalse, EFalse));
		DrawNow();
		}
	void ReadCardL()
		{
		iBook->ReadL(iId, iName, iCompany, iLines);
		TFileName file;
		HBufC8* const small = iBook->PictureL(iId, file, iTop);
		iHasPicture = small || file.Length();
		delete small;
		}
	void SetTop()
		{
		iOwnChange = ETrue;
		TRAPD(r, iBook->SetTopL(iId, !iTop));
		iOwnChange = EFalse;
		RDebug::Printf("PH: [etesiancontacts] favourite %d: %d", !iTop, r);
		if (r == KErrNone)
			iTop = !iTop;
		else
			iNote.Format(_L("Not saved (%d)"), r);
		iRoll->Stale();
		DrawNow();
		}

	// ---- a picture for this person -------------------------------------------------------------------------------------------------------------------------
	TInt PicCount() const { return iPics ? iPics->Count() : 0; }
	TInt PicCols() const { return Max(3, (iW - Sc(22) + Sc(4)) / Sc(92)); }
	TInt PicSide() const { return (iW - Sc(22) - (PicCols() - 1) * Sc(4)) / PicCols(); }
	TRect PicRect(TInt aAt) const
		{
		const TInt n = PicCols(), s = PicSide() + Sc(4);
		return TRect(TPoint(Sc(11) + aAt % n * s, Band().iTl.iY + Sc(8) + aAt / n * s - iScroll), TSize(PicSide(), PicSide()));
		}
	TInt PicAt(const TPoint& aP) const
		{
		for (TInt i = 0; i < PicCount(); i++)
			if (PicRect(i).Contains(aP))
				return i;
		return -1;
		}
	TRect PlateRect() const { return TRect(TPoint(Sc(11), Band().iTl.iY + Sc(8) - iScroll), TSize(iBigPlate, iBigPlate)); }
	void PicturesCome()
		{
		iRoll->Stale();
		DrawNow();
		}
	void ChooseL()
		{
		if (!iHasPicture)
			{
			PickL();
			return;
			}
		TBuf<48> t;
		iShort = iName.Left(iShort.MaxLength());
		t.Format(_L("Picture of %S"), &iShort);
		iSheet->Begin(ESheetPicture, t);
		iSheet->Row(_L("Choose another"));
		iSheet->Row(_L("Remove"));
		iSheet->Row(_L("Cancel"));
		ShowSheet();
		DrawNow();
		}
	void PickL()
		{
		delete iPics;
		iPics = NULL;
		iPics = new (ELeave) CEtPictures(*this);
		iPics->StartL();
		Go(EPick);
		}
	void Take(TInt aAt)
		{
		iTakeFor = iId;
		TRAPD(r, if (!iSmall) iSmall = new (ELeave) CEtSmall(*this); iSmall->StartL(iPics->File(aAt)));
		if (r != KErrNone)
			SmallDone(r, KNullDesC8, KNullDesC);
		}
	void SmallDone(TInt aErr, const TDesC8& aData, const TDesC& aFile)
		{
		if (aData.Length() && (iPage != EPick || iTakeFor != iId))		// left meanwhile, perhaps for another person
			return;
		if (aErr == KErrNone)
			{
			iOwnChange = ETrue;
			TRAP(aErr, iBook->SetPictureL(iId, aData, aFile));
			iOwnChange = EFalse;
			RDebug::Printf("PH: [etesiancontacts] picture kept: %d", aErr);
			}
		if (aErr == KErrNone)
			{
			iFaces->Stale();
			OpenCard(iId);
			return;
			}
		iNote.Format(aErr == KErrDiskFull ? _L("Not saved: the disk is full") : _L("This picture cannot be used (%d)"), aErr);
		DrawNow();
		}
	void DrawPictures(CBitmapContext& aGc, const TRect& aStrip) const
		{
		if (!PicCount())
			{
			Text(aGc, EFBody, iPics && iPics->Ready() ? _L("No pictures on this device") : _L("Loading ..."), Band(), EtRgb(iInk.dim), CGraphicsContext::ECenter);
			return;
			}
		for (TInt i = 0; i < PicCount(); i++)
			{
			const TRect r = PicRect(i);
			if (r.iTl.iY >= aStrip.iBr.iY)
				break;
			if (r.iBr.iY <= aStrip.iTl.iY)
				continue;
			const CFbsBitmap* const b = iFaces->Picture(iPics->File(i), PicSide());
			if (b)
				aGc.BitBlt(r.iTl, b);
			else
				Bar(aGc, r, EtRgb(iInk.field));
			if (i == iSel)
				{
				const TInt w = Sc(3);
				Bar(aGc, TRect(r.iTl, TSize(r.Width(), w)), EtRgb(iInk.accent));
				Bar(aGc, TRect(r.iTl.iX, r.iBr.iY - w, r.iBr.iX, r.iBr.iY), EtRgb(iInk.accent));
				Bar(aGc, TRect(r.iTl, TSize(w, r.Height())), EtRgb(iInk.accent));
				Bar(aGc, TRect(r.iBr.iX - w, r.iTl.iY, r.iBr.iX, r.iBr.iY), EtRgb(iInk.accent));
				}
			}
		}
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
		const TPtrC text((*iTexts)[aSlot]);
		OpenFieldL(text, CEtBook::KText, aSlot <= ESlotCompany ? EAknEditorTextCase : EAknEditorLowerCase, aSlot >= ESlotMobile && aSlot <= ESlotPhone);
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
		Go(EWrite);
		iNumber = aNumber.Left(iNumber.MaxLength());
		OpenFieldL(KNullDesC, CEtAnswer::KLetters, EAknEditorTextCase);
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
			CEtBook::Dialled(*l.iText, n);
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
		else if (aSheet == ESheetPicture && aRow == 0)
			{
			TRAP_IGNORE(PickL());
			}
		else if (aSheet == ESheetPicture && aRow == 1)
			SmallDone(KErrNone, KNullDesC8, KNullDesC);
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
	TBool FieldWanted() const { return (iPage == EList && iSearching) || (iPage == EEdit && iSlot >= 0) || iPage == EWrite; }
	TRect WriteRect() const { const TRect b = Band(); return TRect(Sc(11), b.iTl.iY + Sc(8), iW - Sc(11), Min(b.iBr.iY - Sc(28), b.iTl.iY + Sc(132))); }
	TRect FieldBox() const { return iPage == EList ? SearchRect() : iPage == EWrite ? WriteRect() : SlotRect(Max(0, iSlot)); }
	TInt FieldEnd() const { return iPage == EList ? SearchRect().Height() : Sc(14); }
	TBool FieldTall() const { return iPage == EWrite; }
	void FieldChanged()
		{
		if (iPage != EList || !iSearching)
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
		iSearching = ETrue;
		OpenFieldL(TBuf<KQuery>(iQuery), KQuery, EAknEditorLowerCase);
		DrawNow();
		}
	void CloseSearch()
		{
		iSearching = EFalse;
		CloseField();
		iQuery.Zero();
		iScroll = 0;
		iSel = -1;
		MakeRows();
		}

	// ---- drawing ------------------------------------------------------------------------------------------------------------------------------------------
	void DrawList(CBitmapContext& aGc, const TRect& aStrip) const
		{
		const TRect b = Band();
		if (!iRows.Count())
			{
			Text(aGc, EFBody, iError != KErrNone ? _L("The contacts cannot be opened") : !iBook || !iBook->Ready() ? _L("Loading ...") : iQuery.Length() ? _L("Nobody of this name") : _L("No contacts"),
				b, EtRgb(iInk.dim), CGraphicsContext::ECenter);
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
				Rule(aGc, l, y, h);
				continue;
				}
			TBool named = EFalse;
			TContactItemId id = KNullContactId;
			TRAP_IGNORE(named = iBook->NameL(w.iAt, name); id = iBook->IdL(w.iAt));
			Ground(aGc, i, TRect(0, y, iW, y + h));
			TBool top = EFalse;
			const CFbsBitmap* const face = iFaces->Face(id, KNullDesC, iPlate, &top);
			Plate(aGc, TPoint(Sc(11), y + (h - iPlate) / 2), name, EFalse, face);
			if (top)
				Star(aGc, TRect(TPoint(iW - Sc(46), y + (h - Sc(16)) / 2), TSize(Sc(16), Sc(16))), ETrue, EtRgb(KEtStar));
			Text(aGc, EFRow, named ? (const TDesC&)name : (const TDesC&)KNoName, TRect(Sc(11) + iPlate + Sc(12), y, iW - (top ? Sc(52) : Sc(28)), y + h), named ? EtRgb(iInk.text) : EtRgb(iInk.faint));
			}
		}
	TInt CardTop() const { return iBigPlate + Sc(24); }
	TRect StarKey() const { return TRect(TPoint(iW - Sc(11) - Sc(40), Band().iTl.iY + Sc(8) + (iBigPlate - Sc(40)) / 2 - iScroll), TSize(Sc(40), Sc(40))); }
	TRect LineRect(TInt aLine) const { const TInt y = Band().iTl.iY + CardTop() + aLine * RowH() - iScroll; return TRect(0, y, iW, y + RowH()); }
	TRect MessageKey(TInt aLine) const { const TRect r = LineRect(aLine); return TRect(TPoint(iW - Sc(11) - Sc(40), r.iTl.iY + (r.Height() - Sc(40)) / 2), TSize(Sc(40), Sc(40))); }
	void DrawCard(CBitmapContext& aGc) const
		{
		const TInt y = Band().iTl.iY + Sc(8) - iScroll, x = Sc(11) + iBigPlate + Sc(14);
		Plate(aGc, TPoint(Sc(11), y), iName, ETrue, iFaces->Face(iId, KNullDesC, iBigPlate));
		const TInt lines = iCompany.Length() ? Sc(20) : 0, nh = Sc(34), top = y + (iBigPlate - nh - lines) / 2;
		Text(aGc, EFName, iName.Length() ? (const TDesC&)iName : (const TDesC&)KNoName, TRect(x, top, StarKey().iTl.iX - Sc(8), top + nh), EtRgb(iInk.text));
		KeyGround(aGc, StarKey());
		TRect star(StarKey());
		star.Shrink(Sc(40) * 22 / 100, Sc(40) * 22 / 100);
		Star(aGc, star, iTop, iTop ? EtRgb(KEtStar) : EtRgb(iInk.text));
		if (lines)
			Text(aGc, EFBody, iCompany, TRect(x, top + nh, StarKey().iTl.iX - Sc(8), top + nh + lines), EtRgb(iInk.dim));
		for (TInt i = 0; i < iLines.Count(); i++)
			{
			const CEtLine& l = *iLines[i];
			const TRect r = LineRect(i);
			Ground(aGc, i, r);
			Bar(aGc, TRect(Sc(11), r.iTl.iY, iW - Sc(11), r.iTl.iY + Max(1, Sc(1))), EtRgb(iInk.line));
			const TInt right = l.iKind == CEtLine::EPhone ? MessageKey(i).iTl.iX - Sc(8) : iW - Sc(11);
			Text(aGc, EFSum, l.iLabel, TRect(Sc(11), r.iTl.iY + Sc(6), right, r.iTl.iY + Sc(23)), EtRgb(iInk.faint));
			Text(aGc, EFBody, *l.iText, TRect(Sc(11), r.iTl.iY + Sc(23), right, r.iBr.iY - Sc(5)), l.iKind == CEtLine::EPlain ? EtRgb(iInk.text) : EtRgb(iInk.accent));
			if (l.iKind == CEtLine::EPhone)
				{
				KeyGround(aGc, MessageKey(i));
				Bubble(aGc, MessageKey(i));
				}
			}
		}
	void DrawEditor(CBitmapContext& aGc) const
		{
		for (TInt i = 0; iTexts && i < ESlotCount; i++)
			{
			const TRect r = SlotRect(i);
			Text(aGc, EFSum, CEtBook::Label(i), TRect(r.iTl.iX + Sc(4), r.iTl.iY - Sc(18), r.iBr.iX, r.iTl.iY - Sc(1)), EtRgb(iInk.faint));
			iShapes->Ends(aGc, r, Sc(22), 0, EtRgb(iInk.field));
			if (i == iSlot)
				iShapes->Ends(aGc, r, Sc(22), Max(1, Sc(1)), EtRgb(iInk.accent));
			if (i != iSlot || !FieldThere())
				Text(aGc, EFBody, (*iTexts)[i], TRect(r.iTl.iX + Sc(14), r.iTl.iY, r.iBr.iX - Sc(14), r.iBr.iY), EtRgb(iInk.text));
			}
		}
	void DrawWriter(CBitmapContext& aGc) const
		{
		const TRect r = WriteRect();
		iShapes->Ends(aGc, r, Sc(22), 0, EtRgb(iInk.field));
		Text(aGc, EFSum, iNumber, TRect(r.iTl.iX + Sc(4), r.iBr.iY + Sc(4), r.iBr.iX, r.iBr.iY + Sc(24)), EtRgb(iInk.faint));
		}
	// the signs, lines with round ends
	void Bubble(CBitmapContext& aGc, const TRect& aR) const
		{
		const TInt w = aR.Width() * 50 / 100, h = aR.Height() * 34 / 100, s = Max(1, Sc(3) / 2);
		const TInt x0 = aR.iTl.iX + (aR.Width() - w) / 2, y0 = aR.iTl.iY + aR.Height() * 28 / 100, x1 = x0 + w, y1 = y0 + h, t = h * 45 / 100;
		iShapes->Line(aGc, TPoint(x0, y0), TPoint(x1, y0), s, EtRgb(iInk.text));
		iShapes->Line(aGc, TPoint(x1, y0), TPoint(x1, y1), s, EtRgb(iInk.text));
		iShapes->Line(aGc, TPoint(x1, y1), TPoint(x0 + 2 * t, y1), s, EtRgb(iInk.text));
		iShapes->Line(aGc, TPoint(x0 + 2 * t, y1), TPoint(x0 + t, y1 + t), s, EtRgb(iInk.text));
		iShapes->Line(aGc, TPoint(x0 + t, y1 + t), TPoint(x0 + t, y1), s, EtRgb(iInk.text));
		iShapes->Line(aGc, TPoint(x0 + t, y1), TPoint(x0, y1), s, EtRgb(iInk.text));
		iShapes->Line(aGc, TPoint(x0, y1), TPoint(x0, y0), s, EtRgb(iInk.text));
		}
	// a pointer in every branch: "?:" between a buffer and a literal would cut the text off
	TPtrC Head() const
		{
		switch (iPage)
			{
		case EList: return _L("Contacts");
		case ECard: return _L("Contact");
		case EPick: return _L("Choose a picture");
		case EWrite: return TPtrC(iName);
		default: return iId == KNullContactId ? _L("New contact") : _L("Edit contact");
			}
		}
	void DrawPage(CBitmapContext& aGc, const TRect& aStrip) const
		{
		switch (iPage)
			{
		case EList: DrawList(aGc, aStrip); break;
		case ECard: DrawCard(aGc); break;
		case EEdit: DrawEditor(aGc); break;
		case EPick: DrawPictures(aGc, aStrip); break;
		default: DrawWriter(aGc); break;
			}
		}
	// the letter under the finger at the edge
	void DrawOver(CBitmapContext& aGc, const TRect& aB) const
		{
		if (!iJump)
			return;
		const TInt s = Sc(84);
		const TRect r(TPoint((iW - s) / 2, aB.iTl.iY + (aB.Height() - s) / 2), TSize(s, s));
		iShapes->Squircle(aGc, r, 0, EtRgb(iInk.fill));
		TBuf<1> l;
		l.Append(iJump);
		Text(aGc, EFBig, l, r, KRgbWhite, CGraphicsContext::ECenter);
		}
	void DrawFrame(CBitmapContext& aGc) const
		{
		CEtView::Head(aGc, Head());
		if (iPage == EList)
			SearchField(aGc, iSearching);
		Key(aGc, LeftKey(), EBack);
		if (iPage == EList)
			Key(aGc, RightKey(), EPlus);
		else if (iPage == ECard)
			{
			Key(aGc, MidKey(), EPen);
			Key(aGc, RightKey(), EBin);
			}
		else if (iPage != EPick)
			CEtView::Go(aGc, iPage == EEdit ? _L("Save") : _L("Send"));
		}

	// ---- touches and keys --------------------------------------------------------------------------------------------------------------------------------------
	void AskDelete()
		{
		TBuf<48> t;
		iShort = iName.Left(iShort.MaxLength());
		t.Format(_L("Delete %S?"), &iShort);
		iSheet->Begin(ESheetDelete, t);
		iSheet->Row(_L("Delete"), ETrue);
		iSheet->Row(_L("Cancel"));
		ShowSheet();
		DrawNow();
		}
	TInt Hit(const TPoint& aP) const { return iPage == EList ? RowAt(aP.iY) : iPage == ECard ? LineAt(aP) : iPage == EPick ? PicAt(aP) : -1; }
	TBool Grab(const TPoint& aP) { return iPage == EList && iListH > Band().Height() && aP.iX >= iW - Sc(24); }
	void Grabbed(const TPoint& aP) { Jump(aP.iY); }
	void Released() { iJump = 0; }
	TBool KeyL(TUint c)
		{
		const TBool up = c == EKeyUpArrow, down = c == EKeyDownArrow, enter = c == EKeyEnter || c == EKeyDevice3;
		if (iPage == EList)
			{
			if (up || down)
				Select(down ? 1 : -1);
			else if (enter)
				{
				if (iSel < 0 && iSearching)
					Select(1);
				if (iSel >= 0)
					OpenRow(iSel);
				}
			else
				{
				if (!iSearching && c > ' ' && c < 0xF000)		// typing searches
					OpenSearchL();
				return EFalse;
				}
			return ETrue;
			}
		if (iPage == ECard)
			{
			if ((up || down) && iLines.Count())
				{
				iSel = Max(0, Min(iSel + (down ? 1 : -1), iLines.Count() - 1));
				const TInt top = CardTop() + iSel * RowH();
				Show(iSel ? top : 0, top + RowH());
				iRoll->Stale();
				DrawBand();
				}
			else if (enter && iSel >= 0)
				Act(iSel);
			else if (c == '*')
				SetTop();
			return up || down || enter || c == '*';
			}
		if (iPage == EPick)
			{
			const TInt by = up ? -PicCols() : down ? PicCols() : c == EKeyLeftArrow ? -1 : c == EKeyRightArrow ? 1 : 0;
			if (by && PicCount())
				{
				const TInt to = iSel < 0 ? 0 : iSel + by;
				if (to >= 0 && to < PicCount())
					iSel = to;
				const TInt top = Sc(8) + iSel / PicCols() * (PicSide() + Sc(4));
				Show(top, top + PicSide());
				iRoll->Stale();
				DrawBand();
				}
			else if (enter && iSel >= 0)
				Take(iSel);
			return by || enter;
			}
		if (iPage == EEdit && (up || down || enter))
			{
			const TInt to = iSlot + (up ? -1 : 1);
			if (to >= 0 && to < ESlotCount)
				EditSlotL(to);
			return ETrue;
			}
		return EFalse;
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
			else if (PlateRect().Contains(aP) && Band().Contains(aP))
				ChooseL();
			else if (StarKey().Contains(aP) && Band().Contains(aP))
				SetTop();
			else if (aHeld >= 0 && aHeld == LineAt(aP))
				{
				if (iLines[aHeld]->iKind == CEtLine::EPhone && MessageKey(aHeld).Contains(aP))
					WriteL(*iLines[aHeld]->iText);
				else
					Act(aHeld);
				}
			}
		else if (iPage == EPick)
			{
			if (aHeld >= 0 && aHeld == PicAt(aP))
				Take(aHeld);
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
	static const TUint32 KEtStar = 0xF2B111;
	static const TLitC<9> KNoName;

	CEtBook* iBook = NULL;
	CEtFaces* iFaces = NULL;
	CEtPictures* iPics = NULL;
	CEtSmall* iSmall = NULL;
	TContactItemId iTakeFor = KNullContactId;		// whose picture is being made
	CEtCall* iCall = NULL;
	CEtAnswer* iAnswer = NULL;

	TPage iPage = EList;
	RArray<TRow> iRows;
	TInt iListH = 0, iListAt = 0, iError = KErrNone;
	TBuf<KQuery> iQuery;
	TBool iSearching = EFalse, iOwnChange = EFalse, iTop = EFalse, iHasPicture = EFalse;
	TText iJump = 0;

	TContactItemId iId = KNullContactId;
	TBuf<CEtBook::KName> iName, iCompany;
	RPointerArray<CEtLine> iLines;
	TBuf<32> iShort;

	CDesCArrayFlat* iTexts = NULL;
	TInt iSlot = -1;
	TBool iDirty = EFalse;
	TBuf<48> iNumber;
	};

const TLitC<9> CEtContactsView::KNoName = { 9, { '(', 'N', 'o', ' ', 'n', 'a', 'm', 'e', ')', 0 } };

GLDEF_C TInt E32Main() { return RunEtesian<CEtContactsView>(); }
