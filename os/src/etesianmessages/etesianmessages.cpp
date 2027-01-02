// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etesianmessages.cpp -- Etesian Messages: the text messages of the phone as conversations, in the look of the design language.
//   * the list: a person (or a number), the last message, its time, a dot for what is unread; a long press offers to call or to delete;
//   * a conversation: bubbles, the own ones blue at the right, a rule with the date above each day, the writing field below; a long press on a bubble copies or deletes it;
//   * a new message: a name or a number is typed, people with a number are offered.
// Data: ettalks.h (the message store) and etbook.h (the contacts). Multimedia messages and mail stay with the Messaging application.
#include <apgcli.h>
#include <badesca.h>
#include <baclipb.h>
#include <txtetext.h>
#include <utf.h>
#include "ettalks.h"
#include "../etesiancontacts/etbook.h"
#include "../etesiancontacts/etface.h"
#include "../etesianhome/etview.h"
#include "../etesianhome/etcall.h"
#include "../etesianhome/etanswer.h"

const TUint32 KMine = 0x1E8FC4;

class CEtMessagesView : public CEtView, public MEtTalks, public MEtBook, public MEtCaller, public MEtFaces
	{
public:
	enum { KUid = 0xE7016B58 };
	enum TPage { EList, ETalk, ENew };
	enum TSheet { ESheetTalk = 1, ESheetMsg, ESheetDeleteTalk };

	~CEtMessagesView()
		{
		delete iCall;
		delete iAnswer;
		delete iGiven;
		delete iTalks;
		delete iFaces;
		delete iBook;
		iBubbles.ResetAndDestroy();
		iOffers.Close();
		}
	void ConstructL(const TRect& aRect)
		{
		StartL(aRect);
		iBook = new (ELeave) CEtBook(*this);
		iFaces = new (ELeave) CEtFaces(*iBook, *this);
		TRAPD(r, iBook->OpenL());
		if (r != KErrNone)
			RDebug::Printf("PH: [etesianmessages] the contacts do not open: %d", r);
		iTalks = new (ELeave) CEtTalks(*this);
		TRAP(iError, iTalks->OpenL());
		if (iError != KErrNone)
			RDebug::Printf("PH: [etesianmessages] the messages do not open: %d", iError);
		ActivateL();
		}
	// the shell shows a conversation
	// a number: the conversation with it; "text:" and a text: a new message that begins with it, the person is still to be chosen
	void AskedL(const TDesC8& aNumber)
		{
		_LIT8(KText, "text:");
		if (aNumber.Left(KText().Length()) == KText)
			{
			HBufC* const text = CnvUtfConverter::ConvertToUnicodeFromUtf8L(aNumber.Mid(KText().Length()));
			if (text->Length() > KLongest)
				text->Des().SetLength(KLongest);
			CleanupStack::PushL(text);
			NewL();
			CleanupStack::Pop(text);
			delete iGiven;
			iGiven = text;
			return;
			}
		delete iGiven;
		iGiven = NULL;
		TBuf<48> number;
		CnvUtfConverter::ConvertToUnicodeFromUtf8(number, aNumber.Left(48));
		TBuf<64> name;
		NameOf(number, name);
		OpenTalkL(number, name);
		}
	void Front(TBool aFront)
		{
		iFront = aFront;
		Seen();
		}

private:
	// a message as it stands on the page
	class CBubble : public CBase
		{
	public:
		~CBubble() { delete iLines; }
		TMsvId iId;
		HBufC* iText;				// the message's own
		CArrayFixFlat<TPtrC>* iLines;
		TRect iR;					// x of the display, y of the page
		TInt iDay;					// height of the rule with the date above it, or 0
		TTime iTime;				// local time
		TBool iMine;
		CEtMsg::TState iState;
		};
	struct TOffer { TBuf<64> iName; TBuf<48> iNumber; };

	// ---- measures ----------------------------------------------------------------------------------------------------------------------------------------------
	TInt RowH() const { return Sc(58); }
	TInt WriteTop() const { return iH - iToolH - iGrow * iF[EFBody]->HeightInPixels(); }
	TRect Band() const { return TRect(0, iPage == ENew ? iHeadH + Sc(48) : iHeadH, iW, iPage == ETalk ? WriteTop() : iH - iToolH); }
	TRect WriteRect() const { return TRect(LeftKey().iBr.iX + Sc(8), WriteTop() + Sc(4), RightKey().iTl.iX - Sc(8), iH - Sc(4)); }
	TRect CallKey() const { const TInt s = iHeadH - Sc(8); return TRect(TPoint(iW - Sc(11) - s, Sc(4)), TSize(s, s)); }
	void LaidOut() { MakePage(); }
	TInt PageHeight() const { return iPage == EList ? iTalks ? iTalks->Count() * RowH() + Sc(8) : 0 : iPage == ETalk ? iTalkH : iOffers.Count() * RowH() + Sc(8); }
	TRect RowRect(TInt aRow) const { const TInt y = Band().iTl.iY + aRow * RowH() - iScroll; return TRect(0, y, iW, y + RowH()); }

	// ---- pages -------------------------------------------------------------------------------------------------------------------------------------------------
	void Go(TPage aPage)
		{
		static const TInt8 level[] = { 0, 1, 1 };		// how far in each page lies
		Slide(level[aPage] - level[iPage]);
		Still();
		if (iPage == EList && aPage != EList)
			iListAt = iScroll;
		if (iPage == ENew && aPage == EList)
			{
			delete iGiven;
			iGiven = NULL;
			}
		CloseField();
		iWriting = EFalse;
		iGrow = 0;
		iPage = aPage;
		iSel = -1;
		iNote.Zero();
		MakePage();
		iScroll = aPage == EList ? Min(iListAt, MaxScroll()) : aPage == ETalk ? MaxScroll() : 0;
		DrawNow();
		}
	TBool StepBack()
		{
		if (iPage == EList)
			return EFalse;
		Go(EList);
		return ETrue;
		}
	void MakePage()
		{
		iRoll->Stale();
		TRAPD(r, if (iPage == ETalk) MakeTalkL(); else if (iPage == ENew) MakeOffersL());
		if (r != KErrNone)
			RDebug::Printf("PH: [etesianmessages] page: %d", r);
		}
	void OpenTalkL(const TDesC& aNumber, const TDesC& aName)
		{
		const TBuf<48> number(aNumber.Left(48));		// the source can go away with the page
		const TBuf<64> name(aName.Left(64));
		iNumber = number;
		iName = name;
		Go(ETalk);
		Seen();
		RDebug::Printf("PH: [etesianmessages] conversation: %d messages", iBubbles.Count());
		}
	// what is shown counts as read, unless another program covers it
	void Seen()
		{
		if (!iFront || !iTalks)
			return;
		const TInt at = iPage == ETalk ? iTalks->Find(iNumber) : KErrNotFound;
		if (at >= 0 && iTalks->At(at).Unread())
			TRAP_IGNORE(iTalks->ReadAllL(iTalks->At(at)));
		}
	void TalksChanged()
		{
		if (!iTalks)
			return;
		const TBool end = iPage == ETalk && iScroll >= MaxScroll() - Sc(4);
		const TInt n = iBubbles.Count();
		if (iPage == ETalk && !iName.Length())			// opened before the names were there
			NameOf(iNumber, iName);
		MakePage();
		iScroll = end || (iPage == ETalk && iBubbles.Count() > n) ? MaxScroll() : Max(0, Min(iScroll, MaxScroll()));
		if (iPage == EList && iSel >= iTalks->Count())
			iSel = -1;
		Seen();
		DrawNow();
		}
	void FaceReady()
		{
		iRoll->Stale();
		if (iPage != ETalk)
			DrawBand();
		}
	void BookChanged()
		{
		if (iFaces)
			iFaces->Stale();
		if (!iTalks || !iBook->Ready())
			return;
		iTalks->NamesChanged();
		if (iPage == ETalk && !iName.Length())
			NameOf(iNumber, iName);
		if (iPage == ENew)
			MakePage();
		iRoll->Stale();
		DrawNow();
		}
	void NameOf(const TDesC& aNumber, TDes& aName)
		{
		aName.Zero();
		TRAP_IGNORE(iBook->WhoL(aNumber, aName));
		}

	void MakeTalkL()
		{
		iBubbles.ResetAndDestroy();
		iTalkH = Sc(8);
		const TInt at = iTalks ? iTalks->Find(iNumber) : KErrNotFound;
		if (at < 0)
			return;
		const CEtTalk& t = iTalks->At(at);
		const TInt most = Min(iW * 74 / 100, Sc(420)), pad = Sc(12), lh = iF[EFBody]->HeightInPixels() + Sc(3), foot = iF[EFLetter]->HeightInPixels() + Sc(2);
		TDateTime last(0, EJanuary, 0, 0, 0, 0, 0);
		for (TInt i = 0; i < t.iMsgs.Count(); i++)
			{
			const CEtMsg& m = *t.iMsgs[i];
			CBubble* const b = new (ELeave) CBubble;
			CleanupStack::PushL(b);
			b->iId = m.iId;
			b->iText = m.iText;
			b->iMine = m.iMine;
			b->iState = m.iState;
			b->iTime = m.iTime + User::UTCOffset();
			const TDateTime d = b->iTime.DateTime();
			if (d.Day() != last.Day() || d.Month() != last.Month() || d.Year() != last.Year())
				b->iDay = Sc(28);
			last = d;
			b->iLines = new (ELeave) CArrayFixFlat<TPtrC>(4);
			AknTextUtils::WrapToArrayL(*m.iText, most - 2 * pad, *iF[EFBody], *b->iLines);
			TBuf<48> when;
			WhenL(*b, when);
			TInt w = iF[EFSum]->TextWidthInPixels(when) + Sc(4);
			for (TInt l = 0; l < b->iLines->Count(); l++)
				w = Max(w, iF[EFBody]->TextWidthInPixels(Line(*b, l)));
			w += 2 * pad;
			const TInt h = b->iLines->Count() * lh + foot + Sc(14), side = Sc(18);
			iTalkH += b->iDay;
			b->iR = TRect(TPoint(m.iMine ? iW - side - w : side, iTalkH), TSize(w, h));
			iTalkH += h + Sc(8);
			iBubbles.AppendL(b);
			CleanupStack::Pop(b);
			}
		}
	static TPtrC Line(const CBubble& aB, TInt aAt)
		{
		const TPtrC l((*aB.iLines)[aAt]);
		TInt n = l.Length();
		while (n > 0 && (l[n - 1] < ' ' || l[n - 1] == 0x2028 || l[n - 1] == 0x2029))
			n--;
		return l.Left(n);
		}
	static void WhenL(const CBubble& aB, TDes& aOut)
		{
		if (aB.iState == CEtMsg::ESending)
			aOut = _L("Sending");
		else if (aB.iState == CEtMsg::EFailed)
			aOut = _L("Not sent");
		else
			aB.iTime.FormatL(aOut, _L("%-B%J%:1%T%+B"));
		}
	// people with a number whose name fits; a number that was typed stands first
	void MakeOffersL()
		{
		iOffers.Reset();
		TInt digits = 0;
		for (TInt i = 0; i < iTo.Length(); i++)
			digits += iTo[i] >= '0' && iTo[i] <= '9';
		if (digits >= 3 || (digits && digits == iTo.Length()))
			{
			TOffer o;
			o.iNumber = iTo.Left(o.iNumber.MaxLength());
			NameOf(iTo, o.iName);
			iOffers.AppendL(o);
			}
		TBuf<CEtBook::KName> name;
		RPointerArray<CEtLine> lines;
		const TInt n = iBook->CountL();
		for (TInt i = 0; i < n && iOffers.Count() < KOffers; i++)
			{
			if (!iBook->NameL(i, name) || !CEtBook::Matches(name, iTo))
				continue;
			TBuf<CEtBook::KName> full, company;
			TRAPD(r, iBook->ReadL(iBook->IdL(i), full, company, lines));
			for (TInt l = 0; r == KErrNone && l < lines.Count(); l++)
				if (lines[l]->iKind == CEtLine::EPhone && lines[l]->iLabel != _L("Fax"))
					{
					TOffer o;
					o.iName = full.Left(o.iName.MaxLength());
					o.iNumber = lines[l]->iText->Left(o.iNumber.MaxLength());
					iOffers.Append(o);
					}
			lines.ResetAndDestroy();
			}
		}
	void NewL()
		{
		iTo.Zero();
		Go(ENew);
		OpenFieldL(KNullDesC, KTo, EAknEditorTextCase);
		DrawNow();
		}
	void StartWritingL()
		{
		if (iWriting)
			return;
		iWriting = ETrue;
		OpenFieldL(iGiven ? TPtrC(*iGiven) : TPtrC(), KLongest, EAknEditorTextCase);
		if (iGiven)
			{
			delete iGiven;
			iGiven = NULL;
			FieldChanged();			// as many lines as it needs
			}
		DrawNow();
		}
	void Send()
		{
		if (!iField)
			return;
		HBufC* const all = HBufC::New(KLongest);
		if (!all)
			return;
		TPtr text(all->Des());
		iField->GetText(text);
		text.Trim();
		if (text.Length())
			{
			TBuf<48> to;
			CEtBook::Dialled(iNumber, to);
			TRAPD(r, if (!iAnswer) iAnswer = new (ELeave) CEtAnswer; iAnswer->SendL(to.Length() ? TPtrC(to) : TPtrC(iNumber), text));
			RDebug::Printf("PH: [etesianmessages] sent: %d", r);
			if (r == KErrNone)
				{
				CloseField();
				iWriting = EFalse;
				iGrow = 0;
				iScroll = MaxScroll();
				}
			else
				iNote.Format(_L("Not sent (%d)"), r);
			}
		delete all;
		DrawNow();
		}
	void Call(const TDesC& aNumber)
		{
		TBuf<48> n;
		CEtBook::Dialled(aNumber, n);
		TRAPD(r, if (!iCall) iCall = new (ELeave) CEtCall(*this); iCall->DialL(n));
		if (r == KErrNone)
			iNote = _L("Calling ...");
		else
			CallResult(r);
		DrawNow();
		}
	void CallResult(TInt aErr)
		{
		RDebug::Printf("PH: [etesianmessages] call: %d", aErr);
		if (aErr == KErrNone)
			iNote.Zero();
		else
			iNote.Format(_L("Call failed (%d)"), aErr);
		DrawNow();
		}
	void SheetPicked(TInt aSheet, TInt aRow)
		{
		TInt r = KErrNone;
		const TInt at = iTalks->Find(iPicked);
		if (aSheet == ESheetTalk && aRow == 0)
			Call(iPicked);
		else if (aSheet == ESheetTalk && aRow == 1 && at >= 0)
			{
			iSheet->Begin(ESheetDeleteTalk, _L("Delete the whole conversation?"));
			iSheet->Row(_L("Delete"), ETrue);
			iSheet->Row(_L("Cancel"));
			ShowSheet();
			}
		else if (aSheet == ESheetDeleteTalk && aRow == 0 && at >= 0)
			{
			TRAP(r, iTalks->DeleteL(iTalks->At(at)));
			}
		else if (aSheet == ESheetMsg)
			for (TInt i = 0; i < iBubbles.Count(); i++)
				if (iBubbles[i]->iId == iPickedMsg)
					{
					if (aRow == 0)
						{
						TRAP(r, CopyL(*iBubbles[i]->iText));
						if (r == KErrNone)
							iNote = _L("Copied");
						}
					else if (aRow == 1)
						TRAP(r, iTalks->DeleteL(iPickedMsg));
					break;
					}
		if (r != KErrNone)
			iNote.Format(_L("Not done (%d)"), r);
		RDebug::Printf("PH: [etesianmessages] sheet %d row %d: %d", aSheet, aRow, r);
		DrawNow();
		}
	void CopyL(const TDesC& aText)
		{
		CClipboard* const c = CClipboard::NewForWritingLC(iCoeEnv->FsSession());
		CPlainText* const t = CPlainText::NewL();
		CleanupStack::PushL(t);
		t->InsertL(0, aText);
		t->CopyToStoreL(c->Store(), c->StreamDictionary(), 0, aText.Length());
		c->CommitL();
		CleanupStack::PopAndDestroy(2, c);
		}

	// ---- the text field ----------------------------------------------------------------------------------------------------------------------------------------
	TBool FieldWanted() const { return iPage == ENew || (iPage == ETalk && iWriting); }
	TRect FieldBox() const { return iPage == ENew ? SearchRect() : WriteRect(); }
	TInt FieldEnd() const { return iPage == ENew ? SearchRect().Height() : Sc(14); }
	TBool FieldTall() const { return iPage == ETalk; }
	void FieldChanged()
		{
		if (iPage == ENew)
			{
			TBuf<KTo> now;
			iField->GetText(now);
			now.TrimLeft();
			if (now == iTo)
				return;
			iTo = now;
			iSel = -1;
			iScroll = 0;
			MakePage();
			DrawNow();
			return;
			}
		const TInt grow = Max(0, Min(iField->TextLayout()->NumFormattedLines() - 1, iW > iH ? 1 : 3));
		if (grow == iGrow)
			return;
		const TBool end = iScroll >= MaxScroll() - Sc(4);
		iGrow = grow;
		if (end)
			iScroll = MaxScroll();
		iRoll->Free();
		TRAP_IGNORE(LayFieldL());
		DrawNow();
		}

	// ---- drawing -----------------------------------------------------------------------------------------------------------------------------------------------
	void DrawFrame(CBitmapContext& aGc) const
		{
		if (iPage == ETalk)
			{
			const TRect k = CallKey();
			Text(aGc, EFHead, iName.Length() ? TPtrC(iName) : TPtrC(iNumber), TRect(Sc(11), 0, k.iTl.iX - Sc(8), iHeadH), EtRgb(iInk.text));
			Sign(aGc, k, EHandset, EtRgb(iInk.accent));
			const TRect w = WriteRect();
			iShapes->Ends(aGc, w, Sc(22), 0, EtRgb(iInk.field));
			if (!FieldThere())
				Text(aGc, EFBody, iWriting ? _L("") : _L("Write your message"), TRect(w.iTl.iX + Sc(14), w.iTl.iY, w.iBr.iX - Sc(14), w.iBr.iY), EtRgb(iInk.faint));
			static const TInt8 plane[] = { 27, 30, 76, 50, 27, 70, 35, 50, 27, 30 }, fold[] = { 35, 50, 55, 50 };
			Press(aGc, RightKey());
			Way(aGc, RightKey(), plane, 5, Max(1, Sc(3) / 2), iWriting ? EtRgb(iInk.accent) : EtRgb(iInk.faint));
			Way(aGc, RightKey(), fold, 2, Max(1, Sc(3) / 2), iWriting ? EtRgb(iInk.accent) : EtRgb(iInk.faint));
			}
		else
			{
			Head(aGc, iPage == EList ? _L("Messages") : _L("New message"));
			if (iPage == ENew)
				{
				const TRect r = SearchRect();
				iShapes->Ends(aGc, r, Sc(22), 0, EtRgb(iInk.field));
				if (!FieldThere())
					Text(aGc, EFBody, iTo, TRect(r.iTl.iX + Sc(14), r.iTl.iY, r.iBr.iX - r.Height(), r.iBr.iY), EtRgb(iInk.text));
				}
			else
				Key(aGc, RightKey(), EPlus);
			}
		Key(aGc, LeftKey(), EBack);
		}
	void Middle(CBitmapContext& aGc, const TDesC& aText) const { Text(aGc, EFBody, aText, Band(), EtRgb(iInk.dim), CGraphicsContext::ECenter); }
	void DrawPage(CBitmapContext& aGc, const TRect& aStrip) const
		{
		if (iPage == EList)
			DrawList(aGc, aStrip);
		else if (iPage == ETalk)
			DrawTalk(aGc, aStrip);
		else
			{
			if (!iOffers.Count())
				Middle(aGc, iTo.Length() ? _L("Nobody with a number") : _L("A name or a number"));
			for (TInt i = 0; i < iOffers.Count(); i++)
				{
				const TRect r = RowRect(i);
				if (!r.Intersects(aStrip))
					continue;
				Person(aGc, i, r, iOffers[i].iName, iOffers[i].iNumber);
				Text(aGc, EFSum, iOffers[i].iNumber, TRect(Sc(63), r.iTl.iY + Sc(30), iW - Sc(11), r.iTl.iY + Sc(48)), EtRgb(iInk.dim));
				}
			}
		}
	// ground, plate and name of a row
	void Person(CBitmapContext& aGc, TInt aRow, const TRect& aR, const TDesC& aName, const TDesC& aNumber, TInt aEnd = 0) const
		{
		Ground(aGc, aRow, aR);
		const TPtrC who(aName.Length() ? TPtrC(aName) : TPtrC(aNumber));
		Plate(aGc, TPoint(Sc(11), aR.iTl.iY + (aR.Height() - iPlate) / 2), who.Length() && TChar(who[0]).IsAlpha() ? who : TPtrC(_L("#")), EFalse,
			aName.Length() ? iFaces->Face(KNullContactId, aNumber, iPlate) : NULL);
		Text(aGc, EFRow, who, TRect(Sc(63), aR.iTl.iY + Sc(9), iW - Sc(11) - aEnd, aR.iTl.iY + Sc(30)), EtRgb(iInk.text));
		}
	void DrawList(CBitmapContext& aGc, const TRect& aStrip) const
		{
		if (!iTalks || !iTalks->Count())
			{
			Middle(aGc, iError != KErrNone ? _L("The messages cannot be opened") : !iTalks || !iTalks->Ready() ? _L("Loading ...") : _L("No messages"));
			return;
			}
		TTime now;
		now.HomeTime();
		const TDateTime today = now.DateTime();
		for (TInt i = 0; i < iTalks->Count(); i++)
			{
			const TRect r = RowRect(i);
			if (!r.Intersects(aStrip))
				continue;
			const CEtTalk& t = iTalks->At(i);
			const CEtMsg& m = t.Last();
			const TBool fresh = t.Unread() > 0;
			const TTime at = m.iTime + User::UTCOffset();
			const TDateTime d = at.DateTime();
			TBuf<32> when;
			TRAP_IGNORE(at.FormatL(when, d.Day() == today.Day() && d.Month() == today.Month() && d.Year() == today.Year() ? _L("%-B%J%:1%T%+B") : _L("%F%*D %*N")));
			const TInt w = iF[EFSum]->TextWidthInPixels(when) + Sc(8);
			Person(aGc, i, r, t.iName, t.iNumber, w);
			Text(aGc, EFSum, when, TRect(iW - Sc(11) - w, r.iTl.iY + Sc(9), iW - Sc(11), r.iTl.iY + Sc(30)), EtRgb(fresh ? iInk.accent : iInk.faint), CGraphicsContext::ERight);
			TBuf<160> last;
			if (m.iState == CEtMsg::EFailed)
				last = _L("Not sent: ");
			else if (m.iMine)
				last = _L("You: ");
			last.Append(m.iText->Left(last.MaxLength() - last.Length()));
			for (TInt c = 0; c < last.Length(); c++)
				if (last[c] < ' ' || last[c] == 0x2028 || last[c] == 0x2029)
					last[c] = ' ';
			Text(aGc, EFSum, last, TRect(Sc(63), r.iTl.iY + Sc(30), iW - Sc(30), r.iTl.iY + Sc(48)), m.iState == CEtMsg::EFailed ? EtRgb(iInk.bad) : fresh ? EtRgb(iInk.text) : EtRgb(iInk.dim));
			if (fresh)
				{
				const TInt s = Sc(9);
				iShapes->Squircle(aGc, TRect(TPoint(iW - Sc(12) - s, r.iTl.iY + Sc(35)), TSize(s, s)), 0, EtRgb(iInk.accent));
				}
			}
		}
	void DrawTalk(CBitmapContext& aGc, const TRect& aStrip) const
		{
		if (!iBubbles.Count())
			{
			Middle(aGc, _L("No messages yet"));
			return;
			}
		const TInt top = Band().iTl.iY - iScroll, pad = Sc(12), lh = iF[EFBody]->HeightInPixels() + Sc(3), foot = iF[EFLetter]->HeightInPixels() + Sc(2);
		for (TInt i = 0; i < iBubbles.Count(); i++)
			{
			const CBubble& b = *iBubbles[i];
			TRect r(b.iR);
			r.Move(0, top);
			if (r.iBr.iY <= aStrip.iTl.iY || r.iTl.iY - b.iDay >= aStrip.iBr.iY)
				continue;
			TBuf<48> t;
			if (b.iDay)
				{
				TRAP_IGNORE(b.iTime.FormatL(t, _L("%F%E %*D %N")));
				Rule(aGc, t, r.iTl.iY - b.iDay, b.iDay);
				}
			const TRgb ink = EtRgb(i == iHeld || i == iSel ? (b.iMine ? 0x1674A2 : iInk.held) : b.iMine ? KMine : iInk.field);
			iShapes->Fill(aGc, r, Sc(9), ink);
			Tail(aGc, r, b.iMine, ink);
			const CGraphicsContext::TTextAlign side = b.iMine ? CGraphicsContext::ERight : CGraphicsContext::ELeft;
			TInt y = r.iTl.iY + Sc(6);
			for (TInt l = 0; l < b.iLines->Count(); l++, y += lh)
				Text(aGc, EFBody, Line(b, l), TRect(r.iTl.iX + pad, y, r.iBr.iX - pad + 1, y + lh), b.iMine ? KRgbWhite : EtRgb(iInk.text), side);
			t.Zero();
			TRAP_IGNORE(WhenL(b, t));
			Text(aGc, EFSum, t, TRect(r.iTl.iX + pad, y, r.iBr.iX - pad + 1, y + foot), b.iMine ? EtRgb(b.iState == CEtMsg::EFailed ? 0xFFC9C4 : 0xD5ECF7) : EtRgb(iInk.faint), side);
			}
		}
	// the corner that points to who speaks: above at the right for the own ones, below at the left for the others
	void Tail(CBitmapContext& aGc, const TRect& aR, TBool aMine, TRgb aInk) const
		{
		const TInt s = Sc(9);
		aGc.SetPenStyle(CGraphicsContext::ENullPen);
		aGc.SetBrushStyle(CGraphicsContext::ESolidBrush);
		aGc.SetBrushColor(aInk);
		for (TInt i = 0; i < 2 * s; i++)
			{
			const TInt w = 2 * s - i;		// a triangle with a side of 2 s, half of it inside the bubble
			if (aMine)
				aGc.DrawRect(TRect(TPoint(aR.iBr.iX - s, aR.iTl.iY + i), TSize(w, 1)));
			else
				aGc.DrawRect(TRect(TPoint(aR.iTl.iX + s - w, aR.iBr.iY - 1 - i), TSize(w, 1)));
			}
		aGc.SetBrushStyle(CGraphicsContext::ENullBrush);
		// the slanting side, smooth
		const TInt pen = Max(1, Sc(1));
		if (aMine)
			iShapes->Line(aGc, TPoint(aR.iBr.iX + s - pen, aR.iTl.iY), TPoint(aR.iBr.iX - s, aR.iTl.iY + 2 * s - pen), pen, aInk);
		else
			iShapes->Line(aGc, TPoint(aR.iTl.iX - s + pen, aR.iBr.iY - 1), TPoint(aR.iTl.iX + s, aR.iBr.iY - 2 * s + pen), pen, aInk);
		}

	// ---- touches and keys --------------------------------------------------------------------------------------------------------------------------------------
	TInt Hit(const TPoint& aP) const
		{
		if (iPage == ETalk)
			{
			for (TInt i = 0; i < iBubbles.Count(); i++)
				{
				TRect r(iBubbles[i]->iR);
				r.Move(0, Band().iTl.iY - iScroll);
				if (r.Contains(aP))
					return i;
				}
			return -1;
			}
		const TInt row = (aP.iY - Band().iTl.iY + iScroll) / RowH();
		return row >= 0 && row < (iPage == EList ? iTalks->Count() : iOffers.Count()) ? row : -1;
		}
	TBool LongL(TInt aRow)
		{
		if (iPage == EList && aRow < iTalks->Count())
			{
			const CEtTalk& t = iTalks->At(aRow);
			iPicked = t.iNumber;
			iSheet->Begin(ESheetTalk, t.iName.Length() ? TPtrC(t.iName) : TPtrC(t.iNumber));
			iSheet->Row(_L("Call"));
			iSheet->Row(_L("Delete conversation"));
			}
		else if (iPage == ETalk && aRow < iBubbles.Count())
			{
			iPickedMsg = iBubbles[aRow]->iId;
			iSheet->Begin(ESheetMsg, _L("Message"));
			iSheet->Row(_L("Copy"));
			iSheet->Row(_L("Delete"));
			}
		else
			return EFalse;
		iSheet->Row(_L("Cancel"));
		ShowSheet();
		return ETrue;
		}
	void OpenRowL(TInt aRow)
		{
		if (iPage == EList)
			OpenTalkL(iTalks->At(aRow).iNumber, iTalks->At(aRow).iName);
		else
			{
			const TInt known = iTalks->Find(iOffers[aRow].iNumber);
			OpenTalkL(known >= 0 ? TPtrC(iTalks->At(known).iNumber) : TPtrC(iOffers[aRow].iNumber), iOffers[aRow].iName);
			StartWritingL();
			}
		}
	void TappedL(const TPoint& aP, TInt aHeld)
		{
		if (iPage == EList && RightKey().Contains(aP))
			NewL();
		else if (iPage == ETalk && RightKey().Contains(aP))
			Send();
		else if (iPage == ETalk && CallKey().Contains(aP))
			Call(iNumber);
		else if (iPage == ETalk && WriteRect().Contains(aP))
			StartWritingL();
		else if (iPage != ETalk && aHeld >= 0 && aHeld == Hit(aP))
			OpenRowL(aHeld);
		}
	TBool KeyL(TUint c)
		{
		const TBool up = c == EKeyUpArrow, down = c == EKeyDownArrow, enter = c == EKeyEnter || c == EKeyDevice3;
		if (iPage == ETalk)
			{
			if (enter)
				Send();
			else if ((up || down) && !iGrow)
				ScrollTo(iScroll + (down ? 1 : -1) * Band().Height() / 3);
			else
				{
				if (!iWriting && c > ' ' && c < 0xF000)		// typing writes
					StartWritingL();
				return EFalse;
				}
			return ETrue;
			}
		const TInt n = iPage == EList ? iTalks->Count() : iOffers.Count();
		if ((up || down) && n)
			{
			iSel = Max(0, Min(iSel + (down ? 1 : -1), n - 1));
			Show(iSel * RowH(), (iSel + 1) * RowH());
			iRoll->Stale();
			DrawBand();
			}
		else if (enter && n)
			OpenRowL(Max(0, iSel));
		return up || down || enter;
		}

	enum { KTo = 48, KLongest = 612, KOffers = 24 };

	CEtTalks* iTalks = NULL;
	CEtBook* iBook = NULL;
	CEtFaces* iFaces = NULL;
	CEtCall* iCall = NULL;
	CEtAnswer* iAnswer = NULL;
	HBufC* iGiven = NULL;			// the beginning of the next new message, from another program
	TPage iPage = EList;
	TInt iListAt = 0, iError = KErrNone;
	TBuf<48> iNumber, iPicked;
	TBuf<64> iName;
	TMsvId iPickedMsg = KMsvNullIndexEntryId;
	RPointerArray<CBubble> iBubbles;
	TInt iTalkH = 0, iGrow = 0;
	TBool iWriting = EFalse, iFront = EFalse;
	TBuf<KTo> iTo;
	RArray<TOffer> iOffers;
	};

GLDEF_C TInt E32Main() { return RunEtesian<CEtMessagesView>(); }
