// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etesianfeeds.cpp -- Etesian Feeds: the news of the sites somebody follows, in the look of the design language.
//   * the feeds: "All stories" first, then each with the number of unread ones and the time of its last fetch; a long press renames or removes it;
//   * the stories of one feed or of all, newest first, a dot for what has not been read, a star for what is kept; a field to search in them;
//   * a story: title, feed and time, the text the feed gives or the readable version of its page (etreadable.h); keys for this, the page in the browser and the star;
//   * a new feed: an address is typed, that of a feed or of a site that names one, or words to look for in a public list (etfind.h);
//   * lists of feeds from other readers and for them (etlists.h): those among the downloads stand on the page for a new feed, a long press on "All stories" writes one.
//   * the account of a server that keeps the feeds (etsync.h): opened from the settings of the Etesian shell, "account" as the text for the program.
// Started with "-fetch" (etnews.h) it has no window: it fetches what is new for the Events page and ends.
// Data: etstories.h, and etnews.h for the Events page.
#include <eikseced.h>
#include <schemehandler.h>
#include <utf.h>
#include "etfind.h"
#include "etlists.h"
#include "etreadable.h"
#include "etstories.h"
#include "../etesianhome/ettell.h"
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

class CEtFeedsView : public CEtView, public MEtStories, public MEtReadable, public MEtFind
	{
public:
	enum { KUid = 0xE7016B5D };
	enum TPage { EList, EStory, EFeeds, EAdd, EName, EAccount, ESignIn };
	enum { EAll = 0, EStarred = -1 };			// instead of a feed
	enum TSheet { ESheetStory = 1, ESheetFeed, ESheetRemove, ESheetAll, ESheetEvery, ESheetLeave, ESheetSignOut };

	~CEtFeedsView()
		{
		delete iWanted;
		delete iReadable;
		delete iFind;
		delete iLists;
		delete iStories;
		delete iWhole;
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
		iReadable = new (ELeave) CEtReadable(*this);
		iReadable->ConstructL();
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
			iOnly = EAll;
			iSearching = EFalse;
			iSerial = s->iSerial;
			iStories->SetRead(*s, ETrue);
			Go(EStory);
			iListAt = 0;
			return;
			}
		if (aText == KEtFeedsAccount)
			{
			if (iAdding)
				iStories->Stop();
			iAdding = EFalse;
			Go(EAccount);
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
			{
			iStories->Save();
			iStories->Tell();
			}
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
	TInt RowH() const { return iPage == EList ? Sc(76) : Sc(58); }
	TRect Band() const { return TRect(0, FieldWanted() ? iHeadH + Sc(48) : iHeadH, iW, iH - iToolH); }
	void LaidOut() { if (iStories) MakePage(); }
	TInt Rows() const { return iPage == EList ? iRows.Count() : iPage == EFeeds && iStories && iStories->Feeds() ? Extra() + iStories->Feeds() : iPage == EAdd && ShowsFound() ? iFind->Count() : ShowsLists() ? iLists->Count() : iPage == EAccount && iStories ? AccountRows() : 0; }
	TBool ShowsLists() const { return iPage == EAdd && iLists && iLists->Count() && !iTyped.Length() && !iAdding && iAddError == KErrNone && !iFind->Loading(); }
	// what is typed for a new feed: words, no address
	TBool Words() const { return iTyped.Length() && (iTyped.Locate(' ') >= 0 || (iTyped.Locate('.') < 0 && iTyped.Locate(':') < 0)); }
	TBool ShowsFound() const { return iFind && iFind->Have() && !iFind->Loading() && !iAdding && iAddError == KErrNone && Words(); }
	// nothing found in a list that is not from this week: it can be loaded again
	TBool Old() const { return Words() && iFind->Have() && iFind->State() == CEtFind::EIdle && !iFind->Count() && iFind->Days() >= 7; }
	TInt Extra() const { return iStories->Stars() ? 2 : 1; }			// the rows above the feeds: all stories, those with a star
	TInt PageHeight() const { return iPage == EStory ? iStoryH : Rows() ? Rows() * RowH() + Sc(8) : 0; }
	TRect RowRect(TInt aRow) const { const TInt y = Band().iTl.iY + aRow * RowH() - iScroll; return TRect(0, y, iW, y + RowH()); }
	TBool FieldWanted() const { return iPage == EAdd || iPage == EName || iPage == ESignIn || (iPage == EList && iSearching); }
	TInt FieldEnd() const { return iPage == EList ? SearchEnd().Width() : Sc(14); }
	TRect FieldBox() const { return SearchRect(); }

	// ---- pages -------------------------------------------------------------------------------------------------------------------------------------------------
	void Go(TPage aPage)
		{
		static const TInt8 level[] = { 1, 2, 0, 1, 1, 1, 2 };		// how far in each page lies
		Slide(level[aPage] - level[iPage]);
		Still();
		const TPage from = iPage;
		if (from == EList && aPage == EStory)
			iListAt = iScroll;
		if (from == EFeeds)
			iFeedsAt = iScroll;
		CloseField();
		iPage = aPage;
		Short();
		if (aPage == EFeeds)
			iSearching = EFalse;
		iSel = -1;
		iNote.Zero();
		MakePage();
		iScroll = Min(aPage == EList && from == EStory ? iListAt : aPage == EFeeds ? iFeedsAt : 0, MaxScroll());
		if (aPage == EList && iSearching)
			TRAP_IGNORE(OpenFieldL(TBuf<KQuery>(iQuery), KQuery, EAknEditorLowerCase, EFalse, !iQuery.Length()));
		DrawNow();
		}
	void SearchL()
		{
		iSearching = ETrue;
		iQuery.Zero();
		Go(EList);
		}
	void NoSearch()
		{
		iSearching = EFalse;
		Go(EList);
		}
	// ---- the account -------------------------------------------------------------------------------------------------------------------------------------------
	enum { EServer, EUser, EPassword };
	TInt AccountRows() const { return iStories->Account().service ? (iStories->Hidden() ? 3 : 2) : EtFeed::EServices - 1; }
	static TPtrC8 Bytes(const char* s) { return TPtrC8((const TUint8*)s); }
	static TInt LastStep(TInt aService) { return aService == EtFeed::ECloud ? EServer : EPassword; }
	void SignInL(TInt aService)
		{
		iNewAccount = EtFeed::TAccount();
		iNewAccount.service = aService;
		StepL(EServer);
		}
	void StepL(TInt aStep)
		{
		iStep = aStep;
		iSignError = KErrNone;
		Go(ESignIn);
		const char* const text = aStep == EServer ? iNewAccount.server.s : aStep == EUser ? iNewAccount.user.s : iNewAccount.password.s;
		TBuf<300> t;
		CnvUtfConverter::ConvertToUnicodeFromUtf8(t, Bytes(text));
		if (aStep == EPassword)
			SecretFieldL(t, 60);
		else
			OpenFieldL(t, aStep == EServer ? 200 : 60, EAknEditorLowerCase);
		t.FillZ();
		DrawNow();
		}
	// the system's editor for passwords: stars, the last letter visible for a moment
	void SecretFieldL(const TDesC& aText, TInt aLimit)
		{
		CEikSecretEditor* const f = new (ELeave) CEikSecretEditor;
		CleanupStack::PushL(f);
		f->SetContainerWindowL(*this);
		f->SetBorder(TGulBorder::ENone);
		f->SetMaxLength(aLimit);
		f->OverrideColorL(EColorControlText, EtRgb(iInk.text));
		f->OverrideColorL(EColorControlBackground, EtRgb(iInk.field));
		f->AknSetFont(*iF[EFBody]);
		CleanupStack::Pop(f);
		OtherFieldL(f);
		if (aText.Length())
			f->SetText(aText);
		}
	template <int N> static TBool Keep(const TDesC& aText, EtFeed::TText<N>& aTo)
		{
		TBuf8<N> t;
		if (CnvUtfConverter::ConvertFromUnicodeToUtf8(t, aText) != KErrNone)
			return EFalse;
		t.ZeroTerminate();
		aTo.Clear();
		EtFeed::TSync::Put(aTo, (const char*)t.Ptr());
		return !aTo.full;
		}
	void StepOnL()
		{
		if (iSigning || !Input())
			return;
		TBuf<300> t;
		if (iOther)
			static_cast<CEikSecretEditor*>(iOther)->GetText(t);
		else
			iField->GetText(t);
		if (iStep != EPassword)
			t.Trim();
		if (!t.Length())
			return;
		if (!(iStep == EServer ? Keep(t, iNewAccount.server) : iStep == EUser ? Keep(t, iNewAccount.user) : Keep(t, iNewAccount.password)))
			{
			iSignError = EtFeed::ETooLong;
			DrawNow();
			return;
			}
		if (iStep < LastStep(iNewAccount.service))
			{
			StepL(iStep + 1);
			return;
			}
		TRAPD(r, iStories->SignInL(iNewAccount));
		iSigning = r == KErrNone;
		iSignError = r;
		DrawNow();
		}
	void AccountSaid(TInt aError)
		{
		if (iPage == ESignIn && iSigning)
			{
			iSigning = EFalse;
			iSignError = aError;
			if (aError == KErrNone)
				{
				iNewAccount = EtFeed::TAccount();
				Go(EAccount);
				return;
				}
			}
		else if (aError != KErrNone)
			ErrorText(aError, iStories->Account().service, iNote);
		StoriesChanged();
		}
	static void ErrorText(TInt aError, TInt aService, TDes& aTo)
		{
		TBuf<24> name;
		name.Copy(Bytes(EtFeed::TSync::Name(aService)));
		switch (aError)
			{
		case EtFeed::EWrongPassword: aTo = _L("Wrong user name or password"); break;
		case EtFeed::EInterfaceOff: aTo = _L("Its settings do not allow this (API)"); break;
		case EtFeed::ENotSuchServer: aTo.Format(_L("No %S at this address"), &name); break;
		case EtFeed::EServerFault: aTo = _L("The server reports a fault"); break;
		case EtFeed::ETooLong: aTo = _L("This is too long"); break;
		case EtFeed::ERefused: aTo = _L("The server refuses it"); break;
		default: aTo = aError <= -7400 && aError > -7600 ? _L("The server's certificate is not accepted") : _L("The server does not answer"); break;
			}
		}
	void DrawAccount(CBitmapContext& aGc, const TRect& aStrip) const
		{
		static const TInt KColours[EtFeed::EServices] = { 0, 0x0062BE, 0x0082C9, 0xE36F1E, 0x3B8C5A };
		const EtFeed::TAccount& a = iStories->Account();
		const TInt x = Sc(14), tile = Sc(36), from = x + tile + Sc(12);
		for (TInt i = 0; i < Rows(); i++)
			{
			const TRect r = RowRect(i);
			if (!r.Intersects(aStrip))
				continue;
			Ground(aGc, i, r);
			const TInt service = a.service ? (i ? 0 : a.service) : i + 1;
			TBuf<320> title, below;
			TBool red = EFalse;
			if (service)
				{
				title.Copy(Bytes(EtFeed::TSync::Name(service)));
				const TRect t(TPoint(x, r.iTl.iY + (RowH() - tile) / 2), TSize(tile, tile));
				iShapes->Squircle(aGc, t, 0, EtRgb(KColours[service]));
				Text(aGc, EFRow, title.Left(1), t, KRgbWhite, CGraphicsContext::ECenter);
				below = service == EtFeed::ECloud ? _L("The feeds it shares") : _L("Feeds, stories, read and starred");
				}
			if (a.service && !i)
				{
				red = iStories->AccountError() != KErrNone;
				if (red)
					ErrorText(iStories->AccountError(), a.service, below);
				else
					{
					below.Copy(Bytes(a.server.s));
					if (a.user.n)
						{
						TBuf<100> user;
						CnvUtfConverter::ConvertToUnicodeFromUtf8(user, Bytes(a.user.s));
						below.Insert(0, _L(", "));
						below.Insert(0, user);
						}
					}
				}
			else if (a.service && i == Rows() - 1)
				title = _L("Sign out");
			else if (a.service)
				{
				title = _L("Show the removed feeds again");
				below.Format(iStories->Hidden() == 1 ? _L("1 feed of the server") : _L("%d feeds of the server"), iStories->Hidden());
				}
			const TInt left = service ? from : x;
			if (below.Length())
				{
				Text(aGc, EFRow, title, TRect(left, r.iTl.iY + Sc(9), iW - x, r.iTl.iY + Sc(30)), EtRgb(iInk.text));
				Text(aGc, EFSum, below, TRect(left, r.iTl.iY + Sc(30), iW - x, r.iTl.iY + Sc(48)), EtRgb(red ? iInk.bad : iInk.faint));
				}
			else
				Text(aGc, EFRow, title, TRect(left, r.iTl.iY, iW - x, r.iBr.iY), EtRgb(iInk.text));
			}
		}
	void OpenAccountRowL(TInt aRow)
		{
		if (!iStories->Account().service)
			SignInL(aRow + 1);
		else if (aRow == Rows() - 1)
			{
			iSheet->Begin(ESheetSignOut, _L("Sign out?"));
			iSheet->Row(_L("Keep the feeds here"));
			iSheet->Row(_L("Remove the feeds here"), ETrue);
			iSheet->Row(_L("Cancel"));
			ShowSheet();
			}
		else if (aRow)
			{
			iStories->ShowHidden();
			StoriesChanged();
			}
		}
	TBool StepBack()
		{
		if (iPage == ESignIn)
			{
			if (iSigning)
				iStories->Stop();
			iSigning = EFalse;
			if (iStep > EServer)
				{
				TRAP_IGNORE(StepL(iStep - 1));
				}
			else
				Go(EAccount);
			return ETrue;
			}
		if (iPage == EAdd && iAdding)
			{
			iAdding = EFalse;
			iStories->Stop();
			}
		if (iPage == EAdd && iFind)
			iFind->Forget();
		if (iPage == EFeeds)
			return EFalse;
		if (iPage == EList && iSearching)
			NoSearch();
		else
			Go(iPage == EStory ? EList : EFeeds);
		return ETrue;
		}
	// the feed's own text again
	void Short()
		{
		iReadable->Cancel();
		iLines.Reset();
		delete iWhole;
		iWhole = NULL;
		}
	void TurnReadable()
		{
		const CEtStory* const s = Now();
		if (!s || !s->iLink->Length())
			return;
		if (iWhole || iReadable->IsActive())
			Short();
		else
			{
			TRAPD(r, iWhole = iStories->ReadableL(*s));
			if (r != KErrNone)
				{
				HBufC8* const url = CEtStories::ForServer(*s->iLink);
				if (url)
					iReadable->Get(*url);
				delete url;
				}
			}
		MakePage();
		iScroll = 0;
		DrawNow();
		}
	void Readable(TInt aError, const TDesC8* aText)
		{
		const CEtStory* const s = Now();
		if (iPage != EStory || !s)
			return;
		TInt r = aError;
		if (aText)
			{
			TRAP(r, iWhole = CnvUtfConverter::ConvertToUnicodeFromUtf8L(*aText));
			TRAP_IGNORE(iStories->KeepReadableL(*s, *aText));
			}
		if (r == KErrNotFound)
			iNote = _L("This page has no readable version");
		else if (r != KErrNone)
			iNote = _L("The page cannot be loaded");
		MakePage();
		iScroll = r == KErrNone ? 0 : Min(iScroll, MaxScroll());
		DrawNow();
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
			{
			const CEtStory& s = iStories->Story(i);
			if (iOnly == EAll || (iOnly == EStarred ? s.iStar : s.iFeed == iOnly))
				if (!iSearching || !iQuery.Length() || s.iTitle->FindF(iQuery) >= 0 || s.iText->FindF(iQuery) >= 0)
					iRows.AppendL(i);
			}
		iLines.Reset();
		iStoryH = 0;
		if (iPage != EStory)
			return;
		const CEtStory* const s = Now();
		if (!s)						// the feed has dropped it meanwhile
			{
			iPage = EList;
			iSearching = EFalse;
			iScroll = Min(iListAt, MaxScroll());
			return;
			}
		TInt y = Sc(10);
		ParagraphsL(*s->iTitle, EFRow, y);
		iMetaY = y + Sc(2);
		y = iMetaY + iF[EFSum]->HeightInPixels() + Sc(14);
		ParagraphsL(iWhole ? *iWhole : *s->iText, EFBody, y);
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
		if (!iFind)
			{
			CEtFind* const f = new (ELeave) CEtFind(*this);
			CleanupStack::PushL(f);
			f->ConstructL();
			CleanupStack::Pop(f);
			iFind = f;
			}
		if (!iLists)
			iLists = new (ELeave) CEtLists;
		TRAP_IGNORE(iLists->FindL(iCoeEnv->FsSession()));
		Go(EAdd);
		OpenFieldL(iTyped, CEtStories::KLongestUrl, EAknEditorLowerCase);
		Look();
		DrawNow();
		}
	// the words in the list of feeds
	void Look()
		{
		if (Words())
			iFind->Search(iTyped);
		else
			iFind->Forget();
		}
	void FindChanged()
		{
		if (iPage != EAdd)
			return;
		if (iFind->State() == CEtFind::EIdle && iFind->Error() == KErrNone && iFind->Lines() && !iFind->Count() && !iLooked)
			{
			iLooked = ETrue;			// the list has just come: now what was typed
			Look();
			}
		iRoll->Stale();
		iScroll = Max(0, Min(iScroll, MaxScroll()));
		iSel = Min(iSel, Rows() - 1);
		if (iHeld >= Rows())
			iHeld = -1;
		DrawNow();
		}
	void AddL()
		{
		if (iAdding || !iField)
			return;
		TBuf<CEtStories::KLongestUrl> t;
		iField->GetText(t);
		t.Trim();
		if (!t.Length())
			return;
		iTyped = t;
		if (Words())
			{
			if ((!iFind->Have() || Old()) && !iFind->Loading())
				{
				iLooked = EFalse;
				iFind->Load();
				DrawNow();
				}
			return;
			}
		TRAP(iAddError, iStories->AddL(t));
		iAdding = iAddError == KErrNone;
		DrawNow();
		}
	void NameL()
		{
		const CEtFeed* const f = iStories->FeedOf(iPicked);
		if (!f)
			return;
		Go(EName);
		OpenFieldL(f->iTitle, f->iTitle.MaxLength(), EAknEditorTextCase);
		DrawNow();
		}
	void Named()
		{
		if (!iField)
			return;
		TBuf<120> t;
		iField->GetText(t);
		t.Trim();
		if (t.Length())
			iStories->Rename(iPicked, t);
		Go(EFeeds);
		}
	void FieldChanged()
		{
		if (iPage == EList)
			{
			iField->GetText(iQuery);
			iQuery.Trim();
			Still();
			MakePage();
			iScroll = 0;
			iSel = iHeld = -1;
			DrawBand();
			}
		if (iPage == EAdd && !iAdding)
			{
			const TBool found = Rows(), words = Words();
			iField->GetText(iTyped);
			iTyped.Trim();
			iAddError = KErrNone;
			Still();
			iRoll->Stale();
			iScroll = 0;
			iSel = iHeld = -1;
			Look();
			if (found || words || Words())
				DrawNow();
			else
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
	// the keys of a story: back, readable version, the page in the browser, star
	enum { KTools = 4 };
	TRect ToolKey(TInt aI) const { TRect r(LeftKey()); r.Move(aI * (iW - 2 * KeyLeft() - iTb) / (KTools - 1), 0); return r; }
	TRect StarIn(const TRect& aKey) const { TRect r(aKey); r.Shrink(aKey.Width() / 4, aKey.Height() / 4); return r; }
	void DrawFrame(CBitmapContext& aGc) const
		{
		const TInt thin = Max(1, Sc(3) / 2);
		if (iPage == EStory)
			{
			Head(aGc, FeedName(Now() ? Now()->iFeed : 0));
			if (Now() && Now()->iLink->Length())
				{
				static const TInt8 lines[] = { 41, 39, 59, 39, 41, 47, 59, 47, 41, 55, 59, 55, 41, 63, 52, 63 };
				const TRgb ink = iWhole || iReadable->IsActive() ? EtRgb(iInk.accent) : EtRgb(iInk.sign);
				const TRect a = ToolKey(1), b = ToolKey(2);
				const TInt w = a.Width();
				iShapes->Outline(aGc, TRect(a.iTl + TPoint(33 * w / 100, 28 * w / 100), TSize(35 * w / 100, 45 * w / 100)), Sc(3), thin, ink);
				for (TInt i = 0; i < 4; i++)
					Way(aGc, a, lines + 4 * i, 2, thin, ink);
				static const TInt8 mid[] = { 50, 28, 56, 34, 60, 42, 61, 50, 60, 58, 56, 66, 50, 72, 44, 66, 40, 58, 39, 50, 40, 42, 44, 34, 50, 28 }, one[] = { 31, 42, 69, 42 }, two[] = { 31, 58, 69, 58 };
				const TRect g(b.iTl + TPoint(27 * w / 100, 27 * w / 100), TSize(46 * w / 100, 46 * w / 100));
				iShapes->Outline(aGc, g, g.Width() / 2, thin, EtRgb(iInk.sign));
				Way(aGc, b, mid, 13, thin, EtRgb(iInk.sign));
				Way(aGc, b, one, 2, thin, EtRgb(iInk.sign));
				Way(aGc, b, two, 2, thin, EtRgb(iInk.sign));
				}
			if (Now())
				{
				Press(aGc, RightKey());
				Star(aGc, StarIn(RightKey()), Now()->iStar, Now()->iStar ? EtRgb(KStar) : EtRgb(iInk.sign));
				}
			}
		else if (iPage == EName)
			{
			Head(aGc, _L("Name of the feed"));
			iShapes->Ends(aGc, SearchRect(), Sc(22), 0, EtRgb(iInk.field));
			CEtView::Go(aGc, _L("Save"));
			}
		else if (iPage == EAccount)
			Head(aGc, _L("Account of a server"));
		else if (iPage == ESignIn)
			{
			TBuf<24> name;
			name.Copy(Bytes(EtFeed::TSync::Name(iNewAccount.service)));
			Head(aGc, name);
			iShapes->Ends(aGc, SearchRect(), Sc(22), 0, EtRgb(iInk.field));
			CEtView::Go(aGc, iSigning ? _L("Wait ...") : iStep < LastStep(iNewAccount.service) ? _L("Next") : _L("Sign in"));
			}
		else if (iPage == EAdd)
			{
			Head(aGc, _L("New feed"));
			iShapes->Ends(aGc, SearchRect(), Sc(22), 0, EtRgb(iInk.field));
			if (iAdding || iFind->Loading())
				CEtView::Go(aGc, _L("Wait ..."));
			else if (!Words())
				CEtView::Go(aGc, _L("Add"));
			else if (!iFind->Have() || Old())
				CEtView::Go(aGc, _L("Load"));
			}
		else
			{
			Head(aGc, iPage == EFeeds ? TPtrC(_L("Feeds")) : iOnly == EAll ? TPtrC(_L("All stories")) : iOnly == EStarred ? TPtrC(_L("Starred")) : FeedName(iOnly));
			if (FieldWanted())
				SearchField(aGc, ETrue);
			if (iStories->Feeds())
				{
				Press(aGc, MidKey());
				Sign(aGc, MidKey(), ERefresh, iStories->Busy() ? EtRgb(iInk.accent) : EtRgb(iInk.sign));
				}
			if (iPage == EFeeds)
				Key(aGc, RightKey(), EPlus);
			else if (!iSearching)
				Key(aGc, RightKey(), ESearch);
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
			Text(aGc, EFSum, aBelow, b, EtRgb(iInk.faint), CGraphicsContext::ECenter);
			}
		Text(aGc, EFBody, aText, r, EtRgb(iInk.dim), CGraphicsContext::ECenter);
		}
	void DrawPage(CBitmapContext& aGc, const TRect& aStrip) const
		{
		if (iPage == EStory)
			DrawStory(aGc, aStrip);
		else if (iPage == EName)
			Middle(aGc, FeedName(iPicked));
		else if (iPage == EAccount)
			DrawAccount(aGc, aStrip);
		else if (iPage == ESignIn)
			{
			TBuf<80> error;
			if (iSignError != KErrNone)
				ErrorText(iSignError, iNewAccount.service, error);
			const TPtrC ask(iStep == EServer ? _L("The address of the server") : iStep == EUser ? _L("The user name there") : iNewAccount.service == EtFeed::EFreshRss ? _L("The API password of your profile") : _L("The password"));
			if (error.Length())
				Middle(aGc, error, ask);
			else
				Middle(aGc, iSigning ? _L("Signing in ...") : ask);
			}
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
			else if (iFind->Loading())
				{
				TBuf<40> n;
				if (iFind->State() == CEtFind::EFetch)
					n.Format(_L("%d MB of about 8"), iFind->Megabytes());
				else if (iFind->Lines())
					n.Format(_L("%d feeds"), iFind->Lines());
				Middle(aGc, _L("Loading the list of feeds ..."), n);
				}
			else if (ShowsLists())
				DrawLists(aGc, aStrip);
			else if (!Words())
				Middle(aGc, _L("The address of a site or of its feed"), _L("or words to look for"));
			else if (!iFind->Have())
				Middle(aGc, iFind->Error() == KErrNone ? _L("Look for feeds in a public list?") : iFind->Error() == KErrDiskFull ? _L("There is not enough space for the list") : _L("The list cannot be loaded"),
					_L("8 MB, once. From rumca-js, CC BY 4.0"));
			else if (iFind->Count())
				DrawFound(aGc, aStrip);
			else if (Old())
				{
				TBuf<60> n;
				n.Format(_L("The list is %d days old. Load it again?"), iFind->Days());
				Middle(aGc, _L("Nothing found"), iFind->Error() == KErrNone ? TPtrC(n) : TPtrC(_L("The list cannot be loaded")));
				}
			else
				Middle(aGc, iFind->State() == CEtFind::ESearch ? _L("Looking for feeds ...") : _L("Nothing found"));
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
			Middle(aGc, iStories->Busy() ? _L("Loading ...") : iSearching && iQuery.Length() ? _L("Nothing found") : _L("No stories"));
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
			Text(aGc, EFRow, title ? *s.iTitle : *s.iSummary, TRect(x, r.iTl.iY + Sc(7), iW - x, r.iTl.iY + Sc(28)), s.iRead ? EtRgb(iInk.dim) : EtRgb(iInk.text));
			if (title)
				Text(aGc, EFSum, *s.iSummary, TRect(x, r.iTl.iY + Sc(28), iW - x, r.iTl.iY + Sc(46)), EtRgb(iInk.dim));
			TBuf<32> when;
			TRAP_IGNORE(WhenL(s.iTime, when));
			const TInt w = iF[EFSum]->TextWidthInPixels(when) + Sc(8), y = r.iTl.iY + Sc(48), dot = Sc(9);
			TInt from = x;
			if (!s.iRead)
				{
				iShapes->Squircle(aGc, TRect(TPoint(x, y + (Sc(18) - dot) / 2), TSize(dot, dot)), 0, EtRgb(iInk.accent));
				from += dot + Sc(7);
				}
			if (s.iStar)
				{
				const TInt a = Sc(14);
				Star(aGc, TRect(TPoint(from, y + (Sc(18) - a) / 2), TSize(a, a)), ETrue, EtRgb(KStar));
				from += a + Sc(6);
				}
			Text(aGc, EFSum, FeedName(s.iFeed), TRect(from, y, iW - x - w, y + Sc(18)), EtRgb(iInk.faint));
			Text(aGc, EFSum, when, TRect(iW - x - w, y, iW - x, y + Sc(18)), EtRgb(iInk.faint), CGraphicsContext::ERight);
			}
		}
	void DrawFound(CBitmapContext& aGc, const TRect& aStrip) const
		{
		const TInt x = Sc(14);
		for (TInt i = 0; i < Rows(); i++)
			{
			const TRect r = RowRect(i);
			if (!r.Intersects(aStrip))
				continue;
			const CEtFind::TFound& f = iFind->Found(i);
			Ground(aGc, i, r);
			Text(aGc, EFRow, *f.iTitle, TRect(x, r.iTl.iY + Sc(9), iW - x, r.iTl.iY + Sc(30)), EtRgb(iInk.text));
			Text(aGc, EFSum, *f.iAbout, TRect(x, r.iTl.iY + Sc(30), iW - x, r.iTl.iY + Sc(48)), EtRgb(iInk.faint));
			}
		}
	void DrawLists(CBitmapContext& aGc, const TRect& aStrip) const
		{
		const TInt x = Sc(14);
		for (TInt i = 0; i < Rows(); i++)
			{
			const TRect r = RowRect(i);
			if (!r.Intersects(aStrip))
				continue;
			Ground(aGc, i, r);
			Text(aGc, EFRow, TParsePtrC(iLists->File(i)).NameAndExt(), TRect(x, r.iTl.iY + Sc(9), iW - x, r.iTl.iY + Sc(30)), EtRgb(iInk.text));
			Text(aGc, EFSum, _L("Add the feeds of this list"), TRect(x, r.iTl.iY + Sc(30), iW - x, r.iTl.iY + Sc(48)), EtRgb(iInk.faint));
			}
		}
	void DrawFeeds(CBitmapContext& aGc, const TRect& aStrip) const
		{
		if (!iStories->Feeds())
			Middle(aGc, _L("No feeds yet"), _L("Add a site to read its news here"));
		const TInt x = Sc(14);
		const TInt extra = Extra();
		for (TInt i = 0; i < Rows(); i++)
			{
			const TRect r = RowRect(i);
			if (!r.Intersects(aStrip))
				continue;
			Ground(aGc, i, r);
			TInt end = iW - x;
			if (i < extra)
				{
				TBuf<80> n;
				const TInt many = i ? iStories->Stars() : iStories->Unread(EAll);
				const TBool failed = !i && iStories->AccountError() != KErrNone;
				if (i)
					n.Format(many == 1 ? _L("1 story") : _L("%d stories"), many);
				else
					n.Format(many == 1 ? _L("1 unread story") : _L("%d unread stories"), many);
				if (failed)
					n.Append(_L(", the account's not updated"));
				Text(aGc, EFRow, i ? _L("Starred") : _L("All stories"), TRect(x, r.iTl.iY + Sc(9), end, r.iTl.iY + Sc(30)), EtRgb(iInk.text));
				Text(aGc, EFSum, n, TRect(x, r.iTl.iY + Sc(30), end, r.iTl.iY + Sc(48)), EtRgb(failed ? iInk.bad : iInk.faint));
				continue;
				}
			const CEtFeed& f = iStories->Feed(i - extra);
			TBuf<32> when;
			if (f.iUpdated.Int64())
				TRAP_IGNORE(WhenL(f.iUpdated, when));
			const TInt w = when.Length() ? iF[EFSum]->TextWidthInPixels(when) + Sc(8) : 0;
			const TInt fresh = iStories->Unread(f.iId);
			if (fresh)
				{
				TBuf<12> n;
				n.Num(fresh);
				const TInt h = Sc(22), w = n.Length() == 1 ? h : iF[EFLetter]->TextWidthInPixels(n) + Sc(14);
				const TRect b(TPoint(end - w, r.iTl.iY + Sc(8)), TSize(w, h));
				iShapes->Ends(aGc, b, b.Height() / 2, 0, EtRgb(iInk.fill));
				Text(aGc, EFLetter, n, b, KRgbWhite, CGraphicsContext::ECenter);
				end = b.iTl.iX - Sc(8);
				}
			Text(aGc, EFRow, f.iTitle, TRect(x, r.iTl.iY + Sc(9), end, r.iTl.iY + Sc(30)), EtRgb(iInk.text));
			TBuf<160> below;
			if (f.iError != KErrNone)
				below = f.iError == KErrNotSupported ? _L("This is no longer a feed") : _L("Not reached the last time");
			else
				{
				const TInt at = f.iUrl->Find(_L8("://"));
				below.Copy(f.iUrl->Mid(at < 0 ? 0 : at + 3).Left(below.MaxLength()));
				}
			Text(aGc, EFSum, below, TRect(x, r.iTl.iY + Sc(30), iW - x - w, r.iTl.iY + Sc(48)), EtRgb(f.iError == KErrNone ? iInk.faint : iInk.bad));
			Text(aGc, EFSum, when, TRect(iW - x - w, r.iTl.iY + Sc(30), iW - x, r.iTl.iY + Sc(48)), EtRgb(iInk.faint), CGraphicsContext::ERight);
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
				Text(aGc, l.iFont, l.iText, TRect(x, y, iW - x + 1, y + h), l.iFont == EFRow ? EtRgb(iInk.text) : EtRgb(iInk.dim));
			}
		TBuf<48> when;
		TRAP_IGNORE((s->iTime + User::UTCOffset()).FormatL(when, _L("%F%E %*D %N %Y, %-B%J%:1%T%+B")));
		Text(aGc, EFSum, when, TRect(x, top + iMetaY, iW - x, top + iMetaY + iF[EFSum]->HeightInPixels()), EtRgb(iInk.faint));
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
			iSheet->Row(s.iStar ? _L("Remove the star") : _L("Keep with a star"));
			iSheet->Row(_L("Send as a message"));
			iSheet->Row(_L("Mark all as read"));
			}
		else if (iPage != EFeeds)
			return EFalse;
		else
			{
			if (aRow == 0)
				{
				iSheet->Begin(ESheetAll, _L("All stories"));
				iSheet->Row(_L("Mark all as read"));
				iSheet->Row(_L("Save the list of feeds"));
				iSheet->Row(_L("Update feeds"));
				iSheet->Row(_L("Cancel"));
				ShowSheet();
				return ETrue;
				}
			if (aRow < Extra())
				return EFalse;
			const CEtFeed& f = iStories->Feed(aRow - Extra());
			iPicked = f.iId;
			iSheet->Begin(ESheetFeed, f.iTitle);
			iSheet->Row(_L("Mark all as read"));
			iSheet->Row(_L("Rename"));
			iSheet->Row(f.iQuiet ? _L("Show on the Events page") : _L("Keep off the Events page"));
			iSheet->Row(_L("Remove"));
			}
		iSheet->Row(_L("Cancel"));
		ShowSheet();
		return ETrue;
		}
	// minutes, as many as the sheet has rows
	enum { KChoices = 8 };
	static TInt Every(TInt aRow)
		{
		static const TInt16 KMinutes[KChoices] = { 15, 30, 60, 180, 360, 720, 1440, 0 };
		return KMinutes[aRow];
		}
	void AskEvery()
		{
		TInt now = KChoices - 1;
		for (TInt i = 0; i < KChoices; i++)
			if (Every(i) == iStories->Every())
				now = i;
		iSheet->Begin(ESheetEvery, _L("Update feeds"), now);
		iSheet->Row(_L("Every 15 minutes"));
		iSheet->Row(_L("Every 30 minutes"));
		iSheet->Row(_L("Every hour"));
		iSheet->Row(_L("Every 3 hours"));
		iSheet->Row(_L("Every 6 hours"));
		iSheet->Row(_L("Every 12 hours"));
		iSheet->Row(_L("Once a day"));
		iSheet->Row(_L("Only when opened"));
		ShowSheet();
		}
	void SheetPicked(TInt aSheet, TInt aRow)
		{
		iSheet->Hide();
		if (aSheet == ESheetStory && aRow <= 1)
			{
			for (TInt i = 0; i < iStories->Count(); i++)
				{
				CEtStory& s = iStories->Story(i);
				if (s.iSerial != iPicked)
					continue;
				if (aRow == 0)
					iStories->SetRead(s, !s.iRead);
				else
					iStories->SetStar(s, !s.iStar);
				}
			}
		else if (aSheet == ESheetStory && aRow == 2)
			{
			TRAPD(r, SendL());
			if (r != KErrNone)
				iNote.Format(_L("Messages cannot be opened (%d)"), r);
			}
		else if (aSheet == ESheetStory && aRow == 3)			// those that are listed
			{
			for (TInt i = 0; i < iRows.Count(); i++)
				iStories->SetRead(iStories->Story(iRows[i]), ETrue);
			}
		else if (aSheet == ESheetFeed && aRow == 0)
			iStories->AllRead(iPicked);
		else if (aSheet == ESheetFeed && aRow == 1)
			{
			TRAP_IGNORE(NameL());
			return;
			}
		else if (aSheet == ESheetFeed && aRow == 2)
			iStories->TurnQuiet(iPicked);
		else if (aSheet == ESheetFeed && aRow == 3 && iStories->Remote(iPicked))
			{
			iSheet->Begin(ESheetLeave, _L("Remove this feed and its stories?"));
			iSheet->Row(_L("Remove here only"), ETrue);
			if (EtFeed::TSync::Changes(iStories->Account().service))
				iSheet->Row(_L("Remove on the server too"), ETrue);
			iSheet->Row(_L("Cancel"));
			ShowSheet();
			}
		else if (aSheet == ESheetFeed && aRow == 3)
			{
			iSheet->Begin(ESheetRemove, _L("Remove this feed and its stories?"));
			iSheet->Row(_L("Remove"), ETrue);
			iSheet->Row(_L("Cancel"));
			ShowSheet();
			}
		else if (aSheet == ESheetAll && aRow == 0)
			iStories->AllRead(EAll);
		else if (aSheet == ESheetAll && aRow == 1)
			{
			TFileName file;
			TRAPD(r, CEtLists::WriteL(iCoeEnv->FsSession(), *iStories, file));
			RDebug::Printf("PH: [etesianfeeds] the list of feeds is written: %d", r);
			if (r == KErrNone)
				{
				const TPtrC name(TParsePtrC(file).NameAndExt());
				iNote.Format(_L("Saved in Downloads as %S"), &name);
				}
			else
				iNote.Format(_L("The list cannot be saved (%d)"), r);
			}
		else if (aSheet == ESheetAll && aRow == 2)
			AskEvery();
		else if (aSheet == ESheetEvery && aRow >= 0 && aRow < KChoices)
			iStories->SetEvery(Every(aRow));
		else if ((aSheet == ESheetRemove || aSheet == ESheetLeave) && aRow == 0)
			iStories->Remove(iPicked);
		else if (aSheet == ESheetLeave && aRow == 1 && EtFeed::TSync::Changes(iStories->Account().service))
			{
			TRAPD(r, iStories->RemoveThereL(iPicked));
			if (r != KErrNone)
				iNote.Format(_L("The feed cannot be removed (%d)"), r);
			}
		else if (aSheet == ESheetSignOut && (aRow == 0 || aRow == 1))
			iStories->SignOut(aRow == 0);
		StoriesChanged();
		}
	void OpenRowL(TInt aRow)
		{
		if (iPage == EList)
			Open(aRow);
		else if (iPage == EAccount)
			OpenAccountRowL(aRow);
		else if (ShowsLists())
			{
			TInt n = 0;
			TRAPD(r, n = iStories->ImportL(iLists->File(aRow)));
			Go(EFeeds);
			if (r == KErrNone && n)
				iNote.Format(n == 1 ? _L("1 feed added") : _L("%d feeds added"), n);
			else if (r == KErrNone)
				iNote = _L("You follow all of them already");
			else if (r == KErrNotSupported)
				iNote = _L("This file is no list of feeds");
			else
				iNote.Format(_L("The list cannot be read (%d)"), r);
			DrawNow();
			}
		else if (iPage == EAdd)			// one of the list: its address is added like a typed one
			{
			TBuf<CEtStories::KLongestUrl> url;
			url.Copy(iFind->Found(aRow).iUrl->Left(url.MaxLength()));
			TRAP(iAddError, iStories->AddL(url));
			iAdding = iAddError == KErrNone;
			iScroll = 0;
			DrawNow();
			}
		else
			{
			iOnly = aRow >= Extra() ? iStories->Feed(aRow - Extra()).iId : aRow ? (TInt)EStarred : (TInt)EAll;
			Go(EList);
			}
		}
	// title and address of the picked story go to Etesian Messages, which asks for the person and sends when somebody says so
	void SendL()
		{
		const TUid messages = TUid::Uid(0xE7016B58);
		const CEtStory* s = NULL;
		for (TInt i = 0; i < iStories->Count() && !s; i++)
			if (iStories->Story(i).iSerial == iPicked)
				s = &iStories->Story(i);
		if (!s)
			return;
		HBufC8* const title = CnvUtfConverter::ConvertFromUnicodeToUtf8L(*s->iTitle);
		CleanupStack::PushL(title);
		HBufC8* const text = HBufC8::NewLC(8 + title->Length() + s->iLink->Length());
		TPtr8 t(text->Des());
		t.Append(_L8("text:"));
		t.Append(*title);
		if (title->Length() && s->iLink->Length())
			t.Append(' ');
		t.Append(*s->iLink);
		TEtTell::OpenL(iCoeEnv->WsSession(), messages, *text);
		CleanupStack::PopAndDestroy(2, title);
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
		const TBool lists = iPage == EList || iPage == EFeeds, found = (iPage == EAdd || iPage == EAccount) && Rows();
		if (iPage == EStory && ToolKey(1).Contains(aP))
			TurnReadable();
		else if (iPage == EStory && ToolKey(2).Contains(aP))
			OpenPage();
		else if (iPage == EAdd && GoKey().Contains(aP))
			AddL();
		else if (iPage == EStory && RightKey().Contains(aP) && Now())
			{
			iStories->SetStar(*Now(), !Now()->iStar);
			DrawNow();
			}
		else if (iPage == EName && GoKey().Contains(aP))
			Named();
		else if (iPage == ESignIn && GoKey().Contains(aP))
			StepOnL();
		else if (iPage == EList && iSearching && SearchEnd().Contains(aP))
			NoSearch();
		else if (lists && MidKey().Contains(aP))
			RefreshNow();
		else if (lists && RightKey().Contains(aP))
			{
			if (iPage == EFeeds)
				AddPageL();
			else if (!iSearching)
				SearchL();
			}
		else if ((lists || found) && aHeld >= 0 && aHeld == Hit(aP))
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
			if (enter && iSel < 0)
				AddL();
			if (enter && iSel < 0)
				return ETrue;
			if (!Rows())
				return enter;
			}
		if (iPage == EName || iPage == ESignIn)
			{
			if (enter && iPage == EName)
				Named();
			else if (enter)
				StepOnL();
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
		else if (enter && iPage == EFeeds)
			AddPageL();
		return up || down || enter;
		}

	TEtOne iOne;
	CEtStories* iStories = NULL;
	CEtWanted* iWanted = NULL;
	CEtReadable* iReadable = NULL;
	CEtFind* iFind = NULL;			// from the first new feed on
	CEtLists* iLists = NULL;		// the same
	HBufC* iWhole = NULL;			// the readable version of the story that is read, when it is shown
	enum { KQuery = 60 };
	enum { KStar = 0xF2B111 };
	TPage iPage = EFeeds;
	RArray<TInt> iRows;				// of the stories, those that are listed
	RArray<TLine> iLines;			// of the story that is read
	TInt iStoryH = 0, iMetaY = 0, iListAt = 0, iFeedsAt = 0;
	TInt iOnly = EAll;				// the list shows this feed alone
	TBool iSearching = EFalse;		// the list has a field above it
	TBuf<KQuery> iQuery;
	TInt iSerial = 0, iPicked = 0, iAddError = KErrNone;
	TBool iAdding = EFalse, iLooked = EFalse;
	EtFeed::TAccount iNewAccount;	// what is typed for it
	TInt iStep = 0, iSignError = KErrNone;
	TBool iSigning = EFalse;
	TBuf<CEtStories::KLongestUrl> iTyped;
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
	void AccountSaid(TInt) {}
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
