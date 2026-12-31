// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etesianfeeds.cpp -- Etesian Feeds: the news of the sites somebody follows, in the look of the design language.
//   * the list: the stories of all feeds, newest first, a dot for what has not been read; a long press marks as read or opens the page;
//   * a story: title, feed and time, the text the feed gives; a button opens the page in the browser;
//   * the feeds: how many unread stories each has; a touch shows only its stories, a long press removes it;
//   * a new feed: an address is typed, that of a feed or of a site that names one.
// Started with "-fetch" (etnews.h) it has no window: it fetches what is new for the Events page and ends.
// Data: etstories.h, and etnews.h for the Events page.
#include <schemehandler.h>
#include <utf.h>
#include "etstories.h"
#include "../etesianhome/etview.h"

// the Events page wants news while the program is open
class CEtWanted : public CActive
	{
public:
	CEtWanted(CEtStories& aStories) : CActive(EPriorityLow), iStories(aStories)
		{
		CActiveScheduler::Add(this);
		if (iWish.Attach(TUid::Uid(KEtFeedsUid), TEtOne::KFetch) == KErrNone)
			Listen();
		}
	~CEtWanted()
		{
		Cancel();
		iWish.Close();
		}
private:
	void Listen()
		{
		iWish.Subscribe(iStatus);
		SetActive();
		}
	void RunL()
		{
		if (iStatus != KErrNone)
			return;
		Listen();
		TInt why = CEtStories::EAlone;
		iWish.Get(why);
		iStories.Refresh(why == CEtStories::EPulled ? CEtStories::EPulled : CEtStories::EAlone);
		}
	void DoCancel() { iWish.Cancel(); }

	RProperty iWish;
	CEtStories& iStories;
	};

class CEtFeedsView : public CEtView, public MEtStories
	{
public:
	enum { KUid = 0xE7016B5D };
	enum TPage { EList, EStory, EFeeds, EAdd };
	enum TSheet { ESheetStory = 1, ESheetFeed, ESheetRemove };

	~CEtFeedsView()
		{
		delete iWanted;
		delete iStories;
		iRows.Close();
		iLines.Close();
		}
	void ConstructL(const TRect& aRect)
		{
		StartL(aRect);
		TEtOne::Define();
		iOne.TakeFrom();
		iStories = new (ELeave) CEtStories(*this);
		iStories->ConstructL();
		iWanted = new (ELeave) CEtWanted(*iStories);
		MakePage();
		ActivateL();
		iStories->Refresh(CEtStories::EAlone);
		}
	// the Events page opens a story. An address from another program: it is shown, whoever holds the device decides
	void AskedL(const TDesC8& aText)
		{
		if (aText.Left(6) == _L8("story:"))
			{
			TUint32 key = 0;
			TLex8 lex(aText.Mid(6));
			CEtStory* const s = lex.Val(key, EHex) == KErrNone ? iStories->Named(key) : NULL;
			if (!s)
				return;
			iOnly = 0;
			iSerial = s->iSerial;
			iStories->SetRead(*s, ETrue);
			Go(EStory);
			return;
			}
		if (!EtFeed::TParser::IsWeb((const char*)aText.Ptr(), aText.Length()))
			return;
		iTyped.Copy(aText.Left(iTyped.MaxLength()));
		AddPageL();
		}
	void Front(TBool aFront)
		{
		if (!iStories)
			return;
		if (aFront)
			iStories->Refresh(CEtStories::EAlone);
		else
			iStories->Save();
		}

private:
	class TLine
		{
	public:
		TPtrC iText;
		TInt iY;
		TInt iFont;
		};

	// ---- measures ----------------------------------------------------------------------------------------------------------------------------------------------
	TInt RowH() const { return iPage == EFeeds ? Sc(58) : Sc(76); }
	TRect Band() const { return TRect(0, iPage == EAdd ? iHeadH + Sc(48) : iHeadH, iW, iH - iToolH); }
	void LaidOut() { if (iStories) MakePage(); }
	TInt Rows() const { return iPage == EList ? iRows.Count() : iPage == EFeeds && iStories ? iStories->Feeds() : 0; }
	TInt PageHeight() const { return iPage == EStory ? iStoryH : Rows() ? Rows() * RowH() + Sc(8) : 0; }
	TRect RowRect(TInt aRow) const { const TInt y = Band().iTl.iY + aRow * RowH() - iScroll; return TRect(0, y, iW, y + RowH()); }
	TBool FieldWanted() const { return iPage == EAdd; }
	TRect FieldBox() const { return SearchRect(); }

	// ---- pages -------------------------------------------------------------------------------------------------------------------------------------------------
	void Go(TPage aPage)
		{
		Still();
		if (iPage == EList && aPage != EList)
			iListAt = iScroll;
		CloseField();
		iPage = aPage;
		iSel = -1;
		iNote.Zero();
		MakePage();
		iScroll = aPage == EList ? Min(iListAt, MaxScroll()) : 0;
		DrawNow();
		}
	TBool StepBack()
		{
		if (iPage == EAdd && iAdding)
			{
			iAdding = EFalse;
			iStories->Stop();
			}
		if (iPage == EList && !iOnly)
			return EFalse;
		if (iPage == EList)			// the stories of one feed: back to the feeds
			{
			iOnly = 0;
			iListAt = 0;
			Go(EFeeds);
			}
		else
			Go(iPage == EAdd && iStories->Feeds() ? EFeeds : EList);
		return ETrue;
		}
	void MakePage()
		{
		iRoll->Stale();
		TRAPD(r, MakePageL());
		if (r != KErrNone)
			RDebug::Printf("PH: [etesianfeeds] page: %d", r);
		}
	void MakePageL()
		{
		iRows.Reset();
		for (TInt i = 0; i < iStories->Count(); i++)
			if (!iOnly || iStories->Story(i).iFeed == iOnly)
				iRows.AppendL(i);
		iLines.Reset();
		iStoryH = 0;
		if (iPage != EStory)
			return;
		const CEtStory* const s = Now();
		if (!s)						// the feed has dropped it meanwhile
			{
			iPage = EList;
			iScroll = Min(iListAt, MaxScroll());
			return;
			}
		TInt y = Sc(10);
		ParagraphsL(*s->iTitle, EFRow, y);
		iMetaY = y + Sc(2);
		y = iMetaY + iF[EFSum]->HeightInPixels() + Sc(14);
		ParagraphsL(*s->iText, EFBody, y);
		iStoryH = y + Sc(12);
		}
	void ParagraphsL(const TDesC& aText, TInt aFont, TInt& aY)
		{
		const TInt lh = iF[aFont]->HeightInPixels() + Sc(3);
		TPtrC rest(aText);
		CArrayFixFlat<TPtrC>* const lines = new (ELeave) CArrayFixFlat<TPtrC>(8);
		CleanupStack::PushL(lines);
		while (rest.Length())
			{
			const TInt end = rest.Locate('\n');
			const TPtrC one(end < 0 ? rest : rest.Left(end));
			rest.Set(end < 0 ? TPtrC() : rest.Mid(end + 1));
			if (!one.Length())
				continue;
			lines->Reset();
			AknTextUtils::WrapToArrayL(one, iW - 2 * Sc(14), *iF[aFont], *lines);
			for (TInt i = 0; i < lines->Count(); i++, aY += lh)
				{
				TLine l;
				l.iText.Set((*lines)[i]);
				l.iY = aY;
				l.iFont = aFont;
				iLines.AppendL(l);
				}
			aY += Sc(8);
			}
		CleanupStack::PopAndDestroy(lines);
		}
	// the story that is read
	CEtStory* Now() const
		{
		for (TInt i = 0; i < iStories->Count(); i++)
			if (iStories->Story(i).iSerial == iSerial)
				return &iStories->Story(i);
		return NULL;
		}
	void Open(TInt aRow)
		{
		CEtStory& s = iStories->Story(iRows[aRow]);
		iSerial = s.iSerial;
		iStories->SetRead(s, ETrue);
		Go(EStory);
		}
	void Step(TInt aBy)
		{
		for (TInt i = 0; i < iRows.Count(); i++)
			if (iStories->Story(iRows[i]).iSerial == iSerial)
				{
				if (i + aBy >= 0 && i + aBy < iRows.Count())
					Open(i + aBy);
				return;
				}
		}
	void AddPageL()
		{
		iAdding = EFalse;
		iAddError = KErrNone;
		Go(EAdd);
		OpenFieldL(iTyped, CEtStories::KLongestUrl / 3, EAknEditorLowerCase);
		DrawNow();
		}
	void AddL()
		{
		if (iAdding || !iField)
			return;
		TBuf<CEtStories::KLongestUrl / 3> t;
		iField->GetText(t);
		t.Trim();
		if (!t.Length())
			return;
		iTyped = t;
		TRAP(iAddError, iStories->AddL(t));
		iAdding = iAddError == KErrNone;
		DrawNow();
		}
	void FieldChanged()
		{
		if (iAddError != KErrNone)
			{
			iAddError = KErrNone;
			DrawBand();
			}
		}

	// ---- what the stories say ----------------------------------------------------------------------------------------------------------------------------------
	void StoriesChanged()
		{
		MakePage();
		iScroll = Max(0, Min(iScroll, MaxScroll()));
		iSel = Min(iSel, Rows() - 1);
		if (iHeld >= Rows())
			iHeld = -1;
		DrawNow();
		}
	void FeedAdded(TInt aError, TInt aFeed)
		{
		iAdding = EFalse;
		iAddError = aError;
		if (aError == KErrNone && iPage == EAdd)
			{
			iTyped.Zero();
			iOnly = aFeed;
			iPage = EFeeds;			// the place in the list of all is not kept for this one
			iListAt = 0;
			Go(EList);
			}
		else
			StoriesChanged();
		}

	// ---- drawing -----------------------------------------------------------------------------------------------------------------------------------------------
	static void WhenL(const TTime& aUtc, TDes& aOut)
		{
		TTime now;
		now.HomeTime();
		const TTime at = aUtc + User::UTCOffset();
		const TDateTime d = at.DateTime(), t = now.DateTime();
		at.FormatL(aOut, d.Day() == t.Day() && d.Month() == t.Month() && d.Year() == t.Year() ? _L("%-B%J%:1%T%+B") : _L("%F%*D %*N"));
		}
	TPtrC FeedName(TInt aFeed) const
		{
		const CEtFeed* const f = iStories->FeedOf(aFeed);
		return f ? TPtrC(f->iTitle) : TPtrC();
		}
	void DrawFrame(CWindowGc& aGc) const
		{
		static const TInt8 round[] = { 70, 50, 67, 60, 60, 67, 50, 70, 40, 67, 33, 60, 30, 50, 33, 40, 40, 33, 50, 30, 60, 33, 67, 40 }, tip[] = { 68, 27, 68, 41, 54, 41 },
			rowA[] = { 40, 36, 73, 36 }, rowB[] = { 40, 50, 73, 50 }, rowC[] = { 40, 64, 73, 64 }, dotA[] = { 28, 36, 29, 36 }, dotB[] = { 28, 50, 29, 50 }, dotC[] = { 28, 64, 29, 64 };
		const TInt thin = Max(1, Sc(3) / 2), thick = Sc(2);
		if (iPage == EStory)
			{
			Head(aGc, FeedName(Now() ? Now()->iFeed : 0));
			if (Now() && Now()->iLink->Length())
				CEtView::Go(aGc, _L("Open page"));
			}
		else if (iPage == EAdd)
			{
			Head(aGc, _L("New feed"));
			iShapes->Ends(aGc, SearchRect(), Sc(22), 0, EtRgb(KEtField));
			CEtView::Go(aGc, iAdding ? _L("Wait ...") : _L("Add"));
			}
		else
			{
			Head(aGc, iPage == EFeeds ? TPtrC(_L("Your feeds")) : iOnly ? FeedName(iOnly) : TPtrC(_L("Feeds")));
			if (iStories->Feeds())
				{
				const TRgb ink = iStories->Busy() ? EtRgb(KEtAccent) : KRgbWhite;
				KeyGround(aGc, MidKey());
				Way(aGc, MidKey(), round, 12, thin, ink);
				Way(aGc, MidKey(), tip, 3, thin, ink);
				}
			if (iPage == EFeeds || !iStories->Feeds())
				Key(aGc, RightKey(), EPlus);
			else if (!iOnly)
				{
				const TRect k = RightKey();
				KeyGround(aGc, k);
				Way(aGc, k, rowA, 2, thin, KRgbWhite);
				Way(aGc, k, rowB, 2, thin, KRgbWhite);
				Way(aGc, k, rowC, 2, thin, KRgbWhite);
				Way(aGc, k, dotA, 2, thick, KRgbWhite);
				Way(aGc, k, dotB, 2, thick, KRgbWhite);
				Way(aGc, k, dotC, 2, thick, KRgbWhite);
				}
			}
		Key(aGc, LeftKey(), EBack);
		}
	void Middle(CBitmapContext& aGc, const TDesC& aText, const TDesC& aBelow = KNullDesC) const
		{
		TRect r(Band());
		if (aBelow.Length())
			{
			TRect b(r);
			r.Move(0, -Sc(12));
			b.Move(0, Sc(12));
			Text(aGc, EFSum, aBelow, b, EtRgb(KEtFaint), CGraphicsContext::ECenter);
			}
		Text(aGc, EFBody, aText, r, EtRgb(KEtDim), CGraphicsContext::ECenter);
		}
	void DrawPage(CBitmapContext& aGc, const TRect& aStrip) const
		{
		if (iPage == EStory)
			DrawStory(aGc, aStrip);
		else if (iPage == EAdd)
			{
			if (iAdding)
				Middle(aGc, _L("Looking for the feed ..."));
			else if (iAddError == KErrNotFound)
				Middle(aGc, _L("No feed at this address"), _L("Try the address of the feed itself"));
			else if (iAddError == KErrCouldNotConnect)
				Middle(aGc, _L("The site does not answer"));
			else if (iAddError != KErrNone)
				Middle(aGc, _L("This address cannot be added"));
			else
				Middle(aGc, _L("The address of a site or of its feed"));
			}
		else if (iPage == EFeeds)
			DrawFeeds(aGc, aStrip);
		else
			DrawList(aGc, aStrip);
		}
	void DrawList(CBitmapContext& aGc, const TRect& aStrip) const
		{
		if (!iRows.Count())
			{
			if (!iStories->Feeds())
				Middle(aGc, _L("No feeds yet"), _L("Add a site to read its news here"));
			else
				Middle(aGc, iStories->Busy() ? _L("Loading ...") : _L("No stories"));
			return;
			}
		const TInt x = Sc(14);
		for (TInt i = 0; i < iRows.Count(); i++)
			{
			const TRect r = RowRect(i);
			if (!r.Intersects(aStrip))
				continue;
			const CEtStory& s = iStories->Story(iRows[i]);
			Ground(aGc, i, r);
			const TBool title = s.iTitle->Length() > 0;
			Text(aGc, EFRow, title ? *s.iTitle : *s.iSummary, TRect(x, r.iTl.iY + Sc(7), iW - x, r.iTl.iY + Sc(28)), s.iRead ? EtRgb(KEtDim) : KRgbWhite);
			if (title)
				Text(aGc, EFSum, *s.iSummary, TRect(x, r.iTl.iY + Sc(28), iW - x, r.iTl.iY + Sc(46)), EtRgb(KEtDim));
			TBuf<32> when;
			TRAP_IGNORE(WhenL(s.iTime, when));
			const TInt w = iF[EFSum]->TextWidthInPixels(when) + Sc(8), y = r.iTl.iY + Sc(48), dot = Sc(9);
			TInt from = x;
			if (!s.iRead)
				{
				iShapes->Fill(aGc, TRect(TPoint(x, y + (Sc(18) - dot) / 2), TSize(dot, dot)), dot / 2, EtRgb(KEtAccent));
				from += dot + Sc(7);
				}
			Text(aGc, EFSum, FeedName(s.iFeed), TRect(from, y, iW - x - w, y + Sc(18)), EtRgb(KEtFaint));
			Text(aGc, EFSum, when, TRect(iW - x - w, y, iW - x, y + Sc(18)), EtRgb(KEtFaint), CGraphicsContext::ERight);
			}
		}
	void DrawFeeds(CBitmapContext& aGc, const TRect& aStrip) const
		{
		if (!iStories->Feeds())
			Middle(aGc, _L("No feeds yet"), _L("Add a site to read its news here"));
		const TInt x = Sc(14);
		for (TInt i = 0; i < iStories->Feeds(); i++)
			{
			const TRect r = RowRect(i);
			if (!r.Intersects(aStrip))
				continue;
			const CEtFeed& f = iStories->Feed(i);
			Ground(aGc, i, r);
			TInt end = iW - x;
			const TInt fresh = iStories->Unread(f.iId);
			if (fresh)
				{
				TBuf<12> n;
				n.Num(fresh);
				const TInt h = Sc(22), w = Max(Sc(28), iF[EFLetter]->TextWidthInPixels(n) + Sc(14));
				const TRect b(TPoint(end - w, r.iTl.iY + (r.Height() - h) / 2), TSize(w, h));
				iShapes->Fill(aGc, b, Sc(7), EtRgb(KEtAccent));
				Text(aGc, EFLetter, n, b, KRgbWhite, CGraphicsContext::ECenter);
				end = b.iTl.iX - Sc(8);
				}
			Text(aGc, EFRow, f.iTitle, TRect(x, r.iTl.iY + Sc(9), end, r.iTl.iY + Sc(30)), KRgbWhite);
			TBuf<160> below;
			if (f.iError != KErrNone)
				below = f.iError == KErrNotSupported ? _L("This is no longer a feed") : _L("Not reached the last time");
			else
				{
				const TInt at = f.iUrl->Find(_L8("://"));
				below.Copy(f.iUrl->Mid(at < 0 ? 0 : at + 3).Left(below.MaxLength()));
				}
			Text(aGc, EFSum, below, TRect(x, r.iTl.iY + Sc(30), end, r.iTl.iY + Sc(48)), EtRgb(f.iError == KErrNone ? KEtFaint : 0xE0544A));
			}
		}
	void DrawStory(CBitmapContext& aGc, const TRect& aStrip) const
		{
		const CEtStory* const s = Now();
		if (!s)
			return;
		const TInt x = Sc(14), top = Band().iTl.iY - iScroll;
		for (TInt i = 0; i < iLines.Count(); i++)
			{
			const TLine& l = iLines[i];
			const TInt h = iF[l.iFont]->HeightInPixels() + Sc(3), y = top + l.iY;
			if (y < aStrip.iBr.iY && y + h > aStrip.iTl.iY)
				Text(aGc, l.iFont, l.iText, TRect(x, y, iW - x + 1, y + h), l.iFont == EFRow ? KRgbWhite : EtRgb(KEtDim));
			}
		TBuf<48> when;
		TRAP_IGNORE((s->iTime + User::UTCOffset()).FormatL(when, _L("%F%E %*D %N %Y, %-B%J%:1%T%+B")));
		Text(aGc, EFSum, when, TRect(x, top + iMetaY, iW - x, top + iMetaY + iF[EFSum]->HeightInPixels()), EtRgb(KEtFaint));
		}

	// ---- touches and keys --------------------------------------------------------------------------------------------------------------------------------------
	TInt Hit(const TPoint& aP) const
		{
		const TInt row = (aP.iY - Band().iTl.iY + iScroll) / RowH();
		return row >= 0 && row < Rows() ? row : -1;
		}
	TBool LongL(TInt aRow)
		{
		if (aRow < 0 || aRow >= Rows())
			return EFalse;
		if (iPage == EList)
			{
			const CEtStory& s = iStories->Story(iRows[aRow]);
			iPicked = s.iSerial;
			iSheet->Begin(ESheetStory, s.iTitle->Length() ? TPtrC(*s.iTitle) : FeedName(s.iFeed));
			iSheet->Row(s.iRead ? _L("Mark as unread") : _L("Mark as read"));
			iSheet->Row(_L("Mark all as read"));
			}
		else
			{
			iPicked = iStories->Feed(aRow).iId;
			iSheet->Begin(ESheetFeed, iStories->Feed(aRow).iTitle);
			iSheet->Row(_L("Mark all as read"));
			iSheet->Row(iStories->Feed(aRow).iQuiet ? _L("Show on the Events page") : _L("Keep off the Events page"));
			iSheet->Row(_L("Remove"));
			}
		iSheet->Row(_L("Cancel"));
		ShowSheet();
		return ETrue;
		}
	void SheetPicked(TInt aSheet, TInt aRow)
		{
		iSheet->Hide();
		if (aSheet == ESheetStory && aRow == 0)
			{
			for (TInt i = 0; i < iStories->Count(); i++)
				if (iStories->Story(i).iSerial == iPicked)
					iStories->SetRead(iStories->Story(i), !iStories->Story(i).iRead);
			}
		else if (aSheet == ESheetStory && aRow == 1)
			iStories->AllRead(iOnly);
		else if (aSheet == ESheetFeed && aRow == 0)
			iStories->AllRead(iPicked);
		else if (aSheet == ESheetFeed && aRow == 1)
			iStories->TurnQuiet(iPicked);
		else if (aSheet == ESheetFeed && aRow == 2)
			{
			iSheet->Begin(ESheetRemove, _L("Remove this feed and its stories?"));
			iSheet->Row(_L("Remove"));
			iSheet->Row(_L("Cancel"));
			ShowSheet();
			}
		else if (aSheet == ESheetRemove && aRow == 0)
			iStories->Remove(iPicked);
		StoriesChanged();
		}
	void OpenRowL(TInt aRow)
		{
		if (iPage == EList)
			Open(aRow);
		else
			{
			iOnly = iStories->Feed(aRow).iId;
			Go(EList);
			iScroll = 0;
			DrawNow();
			}
		}
	void OpenPage()
		{
		const CEtStory* const s = Now();
		if (!s || !s->iLink->Length())
			return;
		TRAPD(r, OpenPageL(*s->iLink));
		RDebug::Printf("PH: [etesianfeeds] page of a story: %d", r);
		if (r == KErrNotFound)
			iNote = _L("No browser is installed");
		else if (r != KErrNone)
			iNote.Format(_L("The page cannot be opened (%d)"), r);
		DrawNow();
		}
	static void OpenPageL(const TDesC8& aLink)
		{
		HBufC* const url = HBufC::NewLC(aLink.Length());
		url->Des().Copy(aLink);
		CSchemeHandler* const h = CSchemeHandler::NewL(*url);			// the browser chosen in the settings
		CleanupStack::PushL(h);
		h->HandleUrlStandaloneL();
		CleanupStack::PopAndDestroy(2, url);
		}
	void TappedL(const TPoint& aP, TInt aHeld)
		{
		const TBool lists = iPage == EList || iPage == EFeeds;
		if (iPage == EStory && GoKey().Contains(aP))
			OpenPage();
		else if (iPage == EAdd && GoKey().Contains(aP))
			AddL();
		else if (lists && MidKey().Contains(aP))
			RefreshNow();
		else if (lists && RightKey().Contains(aP))
			{
			if (iPage == EFeeds || !iStories->Feeds())
				AddPageL();
			else if (!iOnly)
				Go(EFeeds);
			}
		else if (lists && aHeld >= 0 && aHeld == Hit(aP))
			OpenRowL(aHeld);
		}
	void RefreshNow()
		{
		iStories->Refresh(CEtStories::EAsked);
		DrawNow();
		}
	TBool KeyL(TUint c)
		{
		const TBool up = c == EKeyUpArrow, down = c == EKeyDownArrow, left = c == EKeyLeftArrow, right = c == EKeyRightArrow, enter = c == EKeyEnter || c == EKeyDevice3;
		if (iPage == EAdd)
			{
			if (enter)
				AddL();
			return enter;
			}
		if (iPage == EStory)
			{
			if (up || down)
				ScrollTo(iScroll + (down ? 1 : -1) * Band().Height() / 3);
			else if (left || right)
				Step(right ? 1 : -1);
			else if (enter)
				OpenPage();
			return up || down || left || right || enter;
			}
		const TInt n = Rows();
		if ((up || down) && n)
			{
			iSel = Max(0, Min(iSel + (down ? 1 : -1), n - 1));
			Show(iSel * RowH(), (iSel + 1) * RowH());
			iRoll->Stale();
			DrawBand();
			}
		else if (enter && n)
			OpenRowL(Max(0, iSel));
		else if (enter && !iStories->Feeds())
			AddPageL();
		else if (right && iPage == EList && !iOnly && iStories->Feeds())
			Go(EFeeds);
		return up || down || right || enter;
		}

	TEtOne iOne;
	CEtStories* iStories = NULL;
	CEtWanted* iWanted = NULL;
	TPage iPage = EList;
	RArray<TInt> iRows;				// of the stories, those that are listed
	RArray<TLine> iLines;			// of the story that is read
	TInt iStoryH = 0, iMetaY = 0, iListAt = 0;
	TInt iOnly = 0;					// the list shows this feed alone
	TInt iSerial = 0, iPicked = 0, iAddError = KErrNone;
	TBool iAdding = EFalse;
	TBuf<CEtStories::KLongestUrl / 3> iTyped;
	};

// "-fetch": no window. Ends when all is fetched, or when the program with the window wants the stories
class CEtFetch : public CActive, public MEtStories
	{
public:
	CEtFetch() : CActive(EPriorityStandard) { CActiveScheduler::Add(this); }
	~CEtFetch()
		{
		Cancel();
		delete iStories;
		iAsked.Close();
		}
	void RunL() { CActiveScheduler::Stop(); }
	void DoCancel() { iAsked.Cancel(); }
	void StoriesChanged()
		{
		if (iRuns && !iStories->Busy())
			CActiveScheduler::Stop();
		}
	void FeedAdded(TInt, TInt) {}
	void GoL(CEtStories::TWhy aWhy)
		{
		TEtOne::Define();
		User::LeaveIfError(iAsked.Attach(TUid::Uid(KEtFeedsUid), TEtOne::KEnd));
		iAsked.Subscribe(iStatus);
		SetActive();
		iStories = new (ELeave) CEtStories(*this);
		iStories->ConstructL();
		iStories->Refresh(aWhy);
		iRuns = iStories->Busy();
		if (iRuns)
			CActiveScheduler::Start();
		}
private:
	RProperty iAsked;
	CEtStories* iStories = NULL;
	TBool iRuns = EFalse;
	};

static void FetchL(CEtStories::TWhy aWhy)
	{
	CActiveScheduler* const s = new (ELeave) CActiveScheduler;
	CleanupStack::PushL(s);
	CActiveScheduler::Install(s);
	CEtFetch* const f = new (ELeave) CEtFetch;
	CleanupStack::PushL(f);
	f->GoL(aWhy);
	CleanupStack::PopAndDestroy(2, s);
	}

GLDEF_C TInt E32Main()
	{
	TBuf<16> line;
	if (User::CommandLineLength() <= line.MaxLength())
		User::CommandLine(line);
	if (line != KEtFetch && line != KEtFetchNow)
		return RunEtesian<CEtFeedsView>();
	const CEtStories::TWhy why = line == KEtFetch ? CEtStories::EAlone : CEtStories::EPulled;
	TEtOne one;
	if (one.Take() != KErrNone)			// the program is open: it does it
		return RProperty::Set(TUid::Uid(KEtFeedsUid), TEtOne::KFetch, why);
	CTrapCleanup* const cleanup = CTrapCleanup::New();
	TRAPD(r, FetchL(why));
	delete cleanup;
	return r;
	}
