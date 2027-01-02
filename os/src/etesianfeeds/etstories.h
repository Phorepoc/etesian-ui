// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etstories.h -- the feeds somebody follows and their stories: fetches them one after another (etfetch.h), reads them (etfeedparse.h) and keeps them in the program's private folder.
// A story stays as long as the feed has it; of those a feed has dropped the newest are kept.
// With an account (etsync.h) the feeds of its server stand beside those that are fetched here. What is read or starred here is told to the server before the next stories come from it.
#ifndef ETSTORIES_H
#define ETSTORIES_H

#include <e32base.h>
#include <e32debug.h>
#include <f32file.h>
#include <rconnmon.h>
#include <s32file.h>
#include <utf.h>
#include "etfeedparse.h"
#include "etnews.h"
#include "etfetch.h"
#include "etsync.h"

class CEtFeed : public CBase
	{
public:
	~CEtFeed()
		{
		delete iUrl;
		delete iRemote;
		}
	TInt iId = 0;
	HBufC8* iUrl = NULL;
	TBuf<120> iTitle;
	TInt iError = KErrNone;			// of the last fetch
	TTime iUpdated = TTime(0);		// UTC, the last fetch that brought something
	TBool iQuiet = EFalse;			// its stories stay off the Events page
	TBool iNamed = EFalse;			// the name was typed: the feed's own does not replace it
	HBufC8* iRemote = NULL;			// what the server of the account calls it; NULL: it is fetched here
	TBool iJoin = EFalse;			// the server is to follow it too
	TBool iThere = EFalse;			// in the list that has just come from the server
	TBool iMoved = EFalse;			// from here to the server or back, its stories have other names there: they are known by their links once
	};

class CEtStory : public CBase
	{
public:
	~CEtStory()
		{
		delete iTitle;
		delete iSummary;
		delete iText;
		delete iLink;
		delete iKey;
		}
	TInt iFeed = 0;
	TInt iSerial = 0;				// its own as long as the program runs
	HBufC* iTitle = NULL;
	HBufC* iSummary = NULL;
	HBufC* iText = NULL;			// a line for every paragraph
	HBufC8* iLink = NULL;			// may be empty
	HBufC8* iKey = NULL;			// the feed's own name for it
	TTime iTime = TTime(0);			// UTC
	TBool iRead = EFalse;
	TBool iStar = EFalse;			// kept, whatever the feed drops
	TBool iThere = EFalse;			// in what has just been fetched
	TBool iTellRead = EFalse, iTellStar = EFalse;			// changed here, the server does not know yet
	};

class MEtStories
	{
public:
	virtual void StoriesChanged() = 0;				// stories, feeds, or whether something is being fetched
	virtual void FeedAdded(TInt aError, TInt aFeed) = 0;		// what became of Add()
	virtual void AccountSaid(TInt aError) = 0;					// what became of SignIn() and RemoveThere(): one of EtFeed::TSyncError, or negative: not reached
	};

class CEtStories : public CActive, public EtFeed::MItems, public EtFeed::MFeeds, public EtFeed::MSync
	{
public:
	enum { KKeep = 100, KLongestUrl = 480 };

	CEtStories(MEtStories& aOwner) : CActive(EPriorityLow), iOwner(aOwner) { CActiveScheduler::Add(this); }
	~CEtStories()
		{
		Cancel();
		Save();
		delete iWatch;
		delete iFetcher;
		delete iServer;
		delete iSync;
		delete iAsk;
		delete iParser;
		delete iAdding;
		iFeeds.ResetAndDestroy();
		iStories.ResetAndDestroy();
		iHidden.ResetAndDestroy();
		iFs.Close();
		}
	void ConstructL()
		{
		User::LeaveIfError(iFs.Connect());
		iWatch = CPeriodic::NewL(EPriorityStandard);
		iFetcher = new (ELeave) CEtFetcher(KMostBytes);
		TRAPD(r, ReadL());
		if (r != KErrNone && r != KErrNotFound && r != KErrPathNotFound)
			RDebug::Printf("PH: [etesianfeeds] the stories are not read: %d", r);
		RDebug::Printf("PH: [etesianfeeds] %d feeds, %d stories", iFeeds.Count(), iStories.Count());
		}

	TInt Feeds() const { return iFeeds.Count(); }
	const CEtFeed& Feed(TInt aI) const { return *iFeeds[aI]; }
	const CEtFeed* FeedOf(TInt aId) const
		{
		for (TInt i = 0; i < iFeeds.Count(); i++)
			if (iFeeds[i]->iId == aId)
				return iFeeds[i];
		return NULL;
		}
	TInt Count() const { return iStories.Count(); }			// newest first
	CEtStory& Story(TInt aI) const { return *iStories[aI]; }
	CEtStory* Named(TUint32 aKey) const			// as the Events page names it
		{
		for (TInt i = 0; i < iStories.Count(); i++)
			if (KeyOf(*iStories[i]) == aKey)
				return iStories[i];
		return NULL;
		}
	TInt Unread(TInt aFeed) const
		{
		TInt n = 0;
		for (TInt i = 0; i < iStories.Count(); i++)
			if (!iStories[i]->iRead && (!aFeed || iStories[i]->iFeed == aFeed))
				n++;
		return n;
		}
	TInt Stars() const
		{
		TInt n = 0;
		for (TInt i = 0; i < iStories.Count(); i++)
			n += iStories[i]->iStar ? 1 : 0;
		return n;
		}
	TBool Busy() const { return IsActive(); }

	void SetRead(CEtStory& aStory, TBool aRead)
		{
		if (aStory.iRead != aRead)
			{
			iNew = ETrue;
			aStory.iTellRead = Remote(aStory.iFeed);
			}
		aStory.iRead = aRead;
		}
	void AllRead(TInt aFeed)
		{
		for (TInt i = 0; i < iStories.Count(); i++)
			if (!aFeed || iStories[i]->iFeed == aFeed)
				SetRead(*iStories[i], ETrue);
		}
	void SetStar(CEtStory& aStory, TBool aStar)
		{
		if (aStory.iStar != aStar)
			aStory.iTellStar = Remote(aStory.iFeed);
		aStory.iStar = aStar;
		iNew = ETrue;
		}
	void Rename(TInt aFeed, const TDesC& aName)
		{
		for (TInt i = 0; i < iFeeds.Count(); i++)
			if (iFeeds[i]->iId == aFeed)
				{
				iFeeds[i]->iTitle = aName.Left(iFeeds[i]->iTitle.MaxLength());
				iFeeds[i]->iNamed = ETrue;
				}
		iNew = ETrue;
		Save();
		}
	void TurnQuiet(TInt aFeed)
		{
		for (TInt i = 0; i < iFeeds.Count(); i++)
			if (iFeeds[i]->iId == aFeed)
				iFeeds[i]->iQuiet = !iFeeds[i]->iQuiet;
		iNew = ETrue;
		Save();
		}
	// ---- the account -------------------------------------------------------------------------------------------------------------------------------------------
	const EtFeed::TAccount& Account() const { return iAccount; }
	TInt AccountError() const { return iSyncError; }			// of the last time, as in AccountSaid()
	TBool Remote(TInt aFeed) const
		{
		const CEtFeed* const f = FeedOf(aFeed);
		return f && f->iRemote;
		}
	TInt Hidden() const { return iHidden.Count(); }				// feeds of the server that were removed here alone
	// tries the account; it is kept when the server knows it
	void SignInL(const EtFeed::TAccount& aAccount)
		{
		if (IsActive())
			Stop();
		NeedSyncL();
		iTrying = aAccount;
		iSync->Begin(iTrying, EtFeed::TSync::ECheck);
		iJob = ESyncCheck;
		AskNext();
		}
	// aKeep: its feeds stay and are fetched here from now on
	void SignOut(TBool aKeep)
		{
		if (IsActive())
			Stop();
		for (TInt i = iFeeds.Count() - 1; i >= 0; i--)
			{
			CEtFeed& f = *iFeeds[i];
			f.iJoin = EFalse;
			if (!f.iRemote)
				continue;
			if (!aKeep)
				{
				DropFeed(f.iId);
				continue;
				}
			delete f.iRemote;
			f.iRemote = NULL;
			f.iMoved = ETrue;
			}
		for (TInt i = 0; i < iStories.Count(); i++)
			iStories[i]->iTellRead = iStories[i]->iTellStar = EFalse;
		iHidden.ResetAndDestroy();
		iAccount = EtFeed::TAccount();
		iSyncError = KErrNone;
		iNew = ETrue;
		Save();
		iOwner.StoriesChanged();
		}
	// what was read and starred here goes to the server now and not only with the next stories
	void Tell()
		{
		if (IsActive() || iSyncError != KErrNone || !iAccount.service || !EtFeed::TSync::Changes(iAccount.service))
			return;
		TInt i = 0;
		while (i < iStories.Count() && !iStories[i]->iTellRead && !iStories[i]->iTellStar)
			i++;
		if (i == iStories.Count())
			return;
		TRAPD(r, NeedSyncL());
		if (r != KErrNone)
			return;
		iSync->Begin(iAccount, EtFeed::TSync::ETell);
		iJob = ESyncTell;
		AskNext();
		}
	void ShowHidden()
		{
		iHidden.ResetAndDestroy();
		iNew = ETrue;
		Save();
		Refresh(EAsked);
		}
	// the server is not to follow it any longer either; it goes here when the server has said yes
	void RemoveThereL(TInt aFeed)
		{
		const CEtFeed* const f = FeedOf(aFeed);
		if (!f || !f->iRemote)
			User::Leave(KErrNotFound);
		if (IsActive())
			Stop();
		NeedSyncL();
		iSync->Begin(iAccount, EtFeed::TSync::ERemove, (const char*)f->iRemote->Des().PtrZ());
		iLeaving = aFeed;
		iJob = ESyncRemove;
		AskNext();
		}
	void Remove(TInt aFeed)
		{
		if (IsActive())
			Stop();
		const CEtFeed* const f = FeedOf(aFeed);
		if (f && f->iRemote)			// it would come back with the next answer
			{
			HBufC8* const id = f->iRemote->Alloc();
			if (id && iHidden.Append(id) != KErrNone)
				delete id;
			}
		DropFeed(aFeed);
		iNew = ETrue;
		Save();
		}
private:
	void DropFeed(TInt aFeed)
		{
		for (TInt i = iStories.Count() - 1; i >= 0; i--)
			if (iStories[i]->iFeed == aFeed)
				Drop(i);
		for (TInt i = iFeeds.Count() - 1; i >= 0; i--)
			if (iFeeds[i]->iId == aFeed)
				{
				delete iFeeds[i];
				iFeeds.Remove(i);
				}
		}
public:

	// how often Home has the feeds fetched, in minutes; 0 = only when the Events page or this program is opened
	TInt Every() const { return iEvery; }
	void SetEvery(TInt aMinutes)
		{
		iEvery = aMinutes;
		iNew = ETrue;
		Save();
		}
	enum TWhy { EAlone, EPulled, EAsked };				// EPulled: somebody wants to see what is new, but not for the price of a connection
	// fetches all feeds. When nobody asked: only while the device is connected anyway, and every half hour at most, or as often as it is set
	void Refresh(TWhy aWhy)
		{
		if (IsActive() || (!iFeeds.Count() && !iAccount.service))
			return;
		TTime now;
		now.UniversalTime();
		TTimeIntervalMinutes old(0);
		if (aWhy == EAlone && now >= iFetched && now.MinutesFrom(iFetched, old) == KErrNone && old.Int() < (iEvery && iEvery < 30 ? iEvery : 30) - 1)
			return;
		if (aWhy != EAsked && !Online())
			return;
		iFetched = now;
		Everything();
		}
	// aText: what somebody typed. A web page is looked through for its feed
	void AddL(const TDesC& aText)
		{
		if (IsActive())
			Stop();
		HBufC8* const typed = CnvUtfConverter::ConvertFromUnicodeToUtf8L(aText);
		CleanupStack::PushL(typed);
		TPtr8 t(typed->Des());
		t.Trim();
		if (!t.Length())
			User::Leave(KErrArgument);
		HBufC8* const url = HBufC8::NewLC(t.Length() + 8);
		if (t.FindF(_L8("feed://")) == 0)
			t.Delete(0, 7);
		if (t.Find(_L8("://")) < 0)
			url->Des().Append(_L8("https://"));
		url->Des().Append(t);
		if (!EtFeed::TParser::IsWeb((const char*)url->Ptr(), url->Length()))
			User::Leave(KErrNotSupported);
		delete iAdding;
		iAdding = url;
		CleanupStack::Pop(url);
		CleanupStack::PopAndDestroy(typed);
		iLooked = EFalse;
		iNext = -1;
		const TInt r = Fetch(*iAdding);
		if (r != KErrNone)
			User::Leave(r);
		}
	// the feeds of a list (OPML) that are not followed yet, how many: leaves with KErrNotSupported when the file is no such list
	TInt ImportL(const TDesC& aFile)
		{
		RFile file;
		User::LeaveIfError(file.Open(iFs, aFile, EFileRead | EFileShareReadersOnly));
		CleanupClosePushL(file);
		TInt size = 0;
		User::LeaveIfError(file.Size(size));
		if (size > KMostBytes)
			User::Leave(KErrTooBig);
		HBufC8* const text = HBufC8::NewLC(size);
		TPtr8 to(text->Des());
		User::LeaveIfError(file.Read(to));
		if (!iParser)
			iParser = new (ELeave) EtFeed::TParser;
		const TInt before = iFeeds.Count();
		iTakeError = KErrNone;
		const TInt n = iParser->List((const char*)text->Ptr(), text->Length(), *this);
		CleanupStack::PopAndDestroy(2, &file);
		const TInt added = iFeeds.Count() - before;
		RDebug::Printf("PH: [etesianfeeds] a list of %d feeds, %d new: %d", n, added, iTakeError);
		if (added)
			{
			iNew = ETrue;
			Save();
			Refresh(EAsked);
			iOwner.StoriesChanged();
			}
		User::LeaveIfError(iTakeError);
		if (n < 0)
			User::Leave(KErrNotSupported);
		return added;
		}
	void Stop()
		{
		Cancel();
		iNext = -1;
		iJob = ENoSync;
		delete iAdding;
		iAdding = NULL;
		iOwner.StoriesChanged();
		}
	// an address as it goes to the server: what does not belong into one is written in hexadecimal
	static HBufC8* ForServer(const TDesC8& aUrl)
		{
		HBufC8* const url = HBufC8::New(3 * aUrl.Length());
		if (!url)
			return NULL;
		TPtr8 to(url->Des());
		for (TInt i = 0; i < aUrl.Length(); i++)
			{
			const TUint c = aUrl[i];
			if (c <= ' ' || c >= 0x7F || c == '"' || c == '\'' || c == '\\' || c == '`' || c == '<' || c == '>')
				to.AppendFormat(_L8("%%%02X"), c);
			else
				to.Append(c);
			}
		return url;
		}
	// the readable version of a story, a file for each: it opens again without a connection, and goes with the story
	void KeepReadableL(const CEtStory& aStory, const TDesC8& aText)
		{
		TFileName name;
		ReadableNameL(name, KeyOf(aStory));
		const TInt r = iFs.MkDirAll(name);
		if (r != KErrNone && r != KErrAlreadyExists)
			User::Leave(r);
		RFile f;
		User::LeaveIfError(f.Replace(iFs, name, EFileWrite));
		const TInt w = f.Write(aText);
		f.Close();
		if (w != KErrNone)
			{
			iFs.Delete(name);
			User::Leave(w);
			}
		}
	HBufC* ReadableL(const CEtStory& aStory)			// leaves when there is none yet
		{
		TFileName name;
		ReadableNameL(name, KeyOf(aStory));
		RFile f;
		User::LeaveIfError(f.Open(iFs, name, EFileRead | EFileShareReadersOnly));
		CleanupClosePushL(f);
		TInt size = 0;
		User::LeaveIfError(f.Size(size));
		HBufC8* const raw = HBufC8::NewLC(Min(size, 0x20000));
		TPtr8 p(raw->Des());
		User::LeaveIfError(f.Read(p));
		HBufC* const text = CnvUtfConverter::ConvertToUnicodeFromUtf8L(p);
		CleanupStack::PopAndDestroy(2, &f);
		return text;
		}
	void Save()
		{
		if (!iNew)
			return;
		TRAPD(r, WriteL());
		if (r != KErrNone)
			RDebug::Printf("PH: [etesianfeeds] the stories are not saved: %d", r);
		else
			iNew = EFalse;
		TRAP(r, TellL());
		if (r != KErrNone)
			RDebug::Printf("PH: [etesianfeeds] the Events page is not told: %d", r);
		}

private:
	static TUint32 KeyOf(const CEtStory& aStory)
		{
		TUint32 h = 2166136261u ^ (TUint32)aStory.iFeed;
		for (TInt i = 0; i < aStory.iKey->Length(); i++)
			h = (h ^ (*aStory.iKey)[i]) * 16777619u;
		return h ? h : 1;
		}
	// the newest unread stories, for the Events page
	void TellL()
		{
		const TInt r = iFs.MkDirAll(KEtNewsDir);
		if (r != KErrNone && r != KErrAlreadyExists)
			User::Leave(r);
		RArray<TInt> which;
		CleanupClosePushL(which);
		for (TInt i = 0; i < iStories.Count() && which.Count() < TEtNews::KMost; i++)
			{
			const CEtFeed* const f = FeedOf(iStories[i]->iFeed);
			if (!iStories[i]->iRead && f && !f->iQuiet)
				which.AppendL(i);
			}
		RFileWriteStream out;
		User::LeaveIfError(out.Replace(iFs, KEtNewsNew, EFileWrite));
		CleanupClosePushL(out);
		out.WriteInt32L(TEtNews::KVersion);
		out.WriteInt32L(which.Count());
		for (TInt i = 0; i < which.Count(); i++)
			{
			const CEtStory& s = *iStories[which[i]];
			TEtNews n;
			n.iKey = KeyOf(s);
			n.iTime = s.iTime;
			n.iFeed.Copy(FeedOf(s.iFeed)->iTitle.Left(n.iFeed.MaxLength()));
			n.iText.Copy(s.iTitle->Left(n.iText.MaxLength()));
			if (s.iSummary->Length() && n.iText.Length() + 8 < n.iText.MaxLength())
				{
				if (n.iText.Length())
					n.iText.Append(_L(": "));
				const TInt room = n.iText.MaxLength() - n.iText.Length();
				n.iText.Append(s.iSummary->Left(room));
				if (s.iSummary->Length() > room)
					n.iText[n.iText.Length() - 1] = 0x2026;
				}
			n.WriteL(out);
			}
		out.WriteInt32L(iEvery);
		out.CommitL();
		CleanupStack::PopAndDestroy(2, &which);
		User::LeaveIfError(iFs.Replace(KEtNewsNew, KEtNewsFile));
		}
	enum { KMostBytes = 8 << 20, KMostSeconds = 90, KMostSilent = 20, KMostStories = 1000 };

	static TBool Online()
		{
		RConnectionMonitor mon;
		TRAPD(r, r = mon.ConnectL());
		if (r != KErrNone)
			return EFalse;
		TUint n = 0;
		TRequestStatus st;
		mon.GetConnectionCount(n, st);
		User::WaitForRequest(st);
		mon.Close();
		return st.Int() == KErrNone && n > 0;
		}

	void Next()
		{
		while (iNext >= 0 && iNext < iFeeds.Count())
			{
			if (iFeeds[iNext]->iRemote)
				{
				iNext++;
				continue;
				}
			const TInt r = Fetch(*iFeeds[iNext]->iUrl);
			if (r == KErrNone)
				{
				iOwner.StoriesChanged();
				return;
				}
			iFeeds[iNext++]->iError = r;
			}
		iNext = -1;
		iFetcher->Close();
		iNew = ETrue;
		Save();
		Tell();
		iOwner.StoriesChanged();
		}
	TInt Fetch(const TDesC8& aUrl)
		{
		if (!EtFeed::TParser::IsWeb((const char*)aUrl.Ptr(), aUrl.Length()) || aUrl.Length() > KLongestUrl)
			return KErrArgument;
		HBufC8* const url = ForServer(aUrl);
		if (!url)
			return KErrNoMemory;
		iSeconds = 0;
		iWatch->Cancel();
		iWatch->Start(1000000, 1000000, TCallBack(Watch, this));
		iUsed = iFetcher;
		iFetcher->Get(*url, iStatus);
		SetActive();
		delete url;
		return KErrNone;
		}
	static TInt Watch(TAny* aSelf)
		{
		CEtStories* const s = (CEtStories*)aSelf;
		if (++s->iSeconds > KMostSeconds || s->iUsed->Silent() > KMostSilent)
			{
			s->iWatch->Cancel();
			s->iUsed->Stop(KErrTimedOut);
			}
		return ETrue;
		}
	void RunL()
		{
		iWatch->Cancel();
		TInt r = iStatus.Int();
		if (iJob != ENoSync)
			{
			Answered(r);
			return;
			}
		HBufC8* const text = iFetcher->Take();
		if (r == KErrNone && !text)
			r = KErrNotFound;
		RDebug::Printf("PH: [etesianfeeds] fetched: %d (%d), %d bytes, %d s", r, iFetcher->Answer(), text ? text->Length() : 0, iSeconds);
		if (iNext >= 0)
			{
			CEtFeed& f = *iFeeds[iNext++];
			if (r == KErrNone)
				TRAP(r, TakeL(*text, f));
			f.iError = r;
			delete text;
			Next();
			return;
			}
		TInt id = 0;
		TBool more = EFalse;
		if (r == KErrNone)
			TRAP(r, more = AddedL(*text, id));
		delete text;
		if (more)
			return;
		delete iAdding;
		iAdding = NULL;
		iFetcher->Close();
		iNew = iNew || r == KErrNone;
		if (r == KErrNone && EtFeed::TSync::Changes(iAccount.service) && iAccount.service)
			for (TInt i = 0; i < iFeeds.Count(); i++)
				if (iFeeds[i]->iId == id && !iFeeds[i]->iRemote)
					iFeeds[i]->iJoin = ETrue;
		Save();
		iOwner.FeedAdded(r, id);
		if (r == KErrNone && !IsActive() && Joining())
			Everything();
		}
	void DoCancel()
		{
		iWatch->Cancel();
		iUsed->Stop(KErrCancel);
		}

	// ---- the server of the account -----------------------------------------------------------------------------------------------------------------------------
	enum TJobs { ENoSync, ESyncCheck, ESyncAdd, ESyncRemove, ESyncPull, ESyncTell };
	void NeedSyncL()
		{
		if (!iServer)
			iServer = new (ELeave) CEtFetcher(KMostBytes);
		if (!iSync)
			iSync = new (ELeave) EtFeed::TSync;
		if (!iAsk)
			iAsk = new (ELeave) EtFeed::TAsk;
		}
	CEtFeed* Joining() const
		{
		for (TInt i = 0; i < iFeeds.Count(); i++)
			if (iFeeds[i]->iJoin && !iFeeds[i]->iRemote)
				return iFeeds[i];
		return NULL;
		}
	// the server first, then the feeds that are fetched here
	void Everything()
		{
		if (iAccount.service)
			{
			TRAPD(r, WithServerL());
			if (r == KErrNone)
				{
				iOwner.StoriesChanged();
				return;
				}
			iSyncError = r;
			}
		iNext = 0;
		Next();
		}
	void WithServerL()
		{
		NeedSyncL();
		CEtFeed* const f = Joining();
		if (f)
			{
			HBufC8* const url = HBufC8::NewL(f->iUrl->Length() + 1);
			url->Des().Copy(*f->iUrl);
			iSync->Begin(iAccount, EtFeed::TSync::EAdd, (const char*)url->Des().PtrZ());
			delete url;
			iJoined = f->iId;
			}
		else
			iSync->Begin(iAccount, EtFeed::TSync::EPull);
		iJob = f ? ESyncAdd : ESyncPull;
		iNewThere = 0;
		AskNext();
		}
	void AskNext()
		{
		if (!iSync->Next(*iAsk, *this))
			{
			SyncEnds(EtFeed::ESyncOk);
			return;
			}
		if (iAsk->url.full || iAsk->auth.full || iAsk->body.full)
			{
			SyncEnds(EtFeed::ETooLong);
			return;
			}
		iSeconds = 0;
		iWatch->Cancel();
		iWatch->Start(1000000, 1000000, TCallBack(Watch, this));
		iUsed = iServer;
		iServer->Ask(*iAsk, iStatus);
		SetActive();
		}
	void Answered(TInt aError)
		{
		HBufC8* const text = iServer->Take();
		TInt r = aError;
		RDebug::Printf("PH: [etesianfeeds] server: %d (%d), %d bytes, %d s", r, iServer->Answer(), text ? text->Length() : 0, iSeconds);
		if (r == KErrTooBig && iSync->Shorter())
			{
			delete text;
			AskNext();
			return;
			}
		if (r == KErrNone)
			{
			const TPtrC8 t(text ? TPtrC8(*text) : TPtrC8());
			const TBool optional = iSync->Optional();
			iNow.UniversalTime();
			iTakeError = KErrNone;
			r = iSync->Answer(iServer->Answer(), (const char*)t.Ptr(), t.Length(), *this);
			if (r != EtFeed::ESyncOk && optional)
				{
				delete text;
				SyncEnds(EtFeed::ESyncOk);
				return;
				}
			if (r == EtFeed::ESyncOk && iTakeError != KErrNone)
				r = iTakeError;
			}
		delete text;
		if (r != KErrNone)
			SyncEnds(r);
		else
			AskNext();
		}
	void SyncEnds(TInt aError)
		{
		const TJobs job = iJob;
		iJob = ENoSync;
		iServer->Close();
		RDebug::Printf("PH: [etesianfeeds] account, job %d: %d", job, aError);
		if (job == ESyncCheck)
			{
			if (aError == KErrNone)
				{
				iAccount = iTrying;
				iSyncError = KErrNone;
				iNew = ETrue;
				Save();
				}
			iTrying = EtFeed::TAccount();
			iOwner.AccountSaid(aError);
			if (aError == KErrNone)
				Refresh(EAsked);
			return;
			}
		if (job == ESyncTell)			// not told: with the next stories then
			{
			Save();
			iOwner.StoriesChanged();
			return;
			}
		if (job == ESyncRemove)
			{
			if (aError == KErrNone)
				DropFeed(iLeaving);
			iNew = ETrue;
			Save();
			iOwner.AccountSaid(aError);
			return;
			}
		if (job == ESyncAdd && (aError == EtFeed::ESyncOk || aError == EtFeed::ERefused))
			{
			for (TInt i = 0; i < iFeeds.Count(); i++)			// refused: it goes on being fetched here
				if (iFeeds[i]->iId == iJoined)
					iFeeds[i]->iJoin = EFalse;
			if (aError != EtFeed::ESyncOk)
				iJoined = 0;
			iNew = ETrue;
			TRAPD(r, WithServerL());
			if (r == KErrNone)
				return;
			aError = r;
			}
		iSyncError = aError;
		if (aError == KErrNone)
			Settle();
		iJoined = 0;
		iNext = 0;
		Next();
		}
	// after all stories of the server: in order, and of each feed the newest
	void Settle()
		{
		iStories.Sort(TLinearOrder<CEtStory>(Newer));
		for (TInt k = 0; k < iFeeds.Count(); k++)
			{
			if (!iFeeds[k]->iRemote)
				continue;
			iFeeds[k]->iUpdated = iNow;
			iFeeds[k]->iError = KErrNone;
			iFeeds[k]->iMoved = EFalse;
			TInt n = 0;
			for (TInt i = 0; i < iStories.Count(); i++)
				{
				const CEtStory& s = *iStories[i];
				if (s.iFeed == iFeeds[k]->iId && ++n > KKeep && !s.iStar && !s.iTellRead && !s.iTellStar)
					Drop(i--);
				}
			}
		RDebug::Printf("PH: [etesianfeeds] with the account: %d feeds, %d stories", iFeeds.Count(), iStories.Count());
		}
	TBool IsHidden(const TDesC8& aId) const
		{
		for (TInt i = 0; i < iHidden.Count(); i++)
			if (*iHidden[i] == aId)
				return ETrue;
		return EFalse;
		}
	CEtFeed* RemoteFeed(const TDesC8& aId) const
		{
		for (TInt i = 0; i < iFeeds.Count(); i++)
			if (iFeeds[i]->iRemote && *iFeeds[i]->iRemote == aId)
				return iFeeds[i];
		return NULL;
		}

	// EtFeed::MSync
	int Marks(EtFeed::TMark aMark, EtFeed::TText<100>* aIds, int aMost)
		{
		TInt n = 0;
		for (TInt i = 0; i < iStories.Count() && n < aMost; i++)
			{
			CEtStory& s = *iStories[i];
			const TBool read = aMark == EtFeed::ERead || aMark == EtFeed::EUnread;
			if (!(read ? s.iTellRead : s.iTellStar) || (read ? s.iRead : s.iStar) != (aMark == EtFeed::ERead || aMark == EtFeed::EStar))
				continue;
			if (!Remote(s.iFeed) || s.iKey->Length() >= 100)
				{
				s.iTellRead = s.iTellStar = EFalse;
				continue;
				}
			aIds[n].Clear();
			for (TInt k = 0; k < s.iKey->Length(); k++)
				aIds[n].Put((*s.iKey)[k]);
			n++;
			}
		return n;
		}
	// what has changed again meanwhile is told the next time
	void Marked(EtFeed::TMark aMark, const EtFeed::TText<100>* aIds, int aCount)
		{
		const TBool read = aMark == EtFeed::ERead || aMark == EtFeed::EUnread, is = aMark == EtFeed::ERead || aMark == EtFeed::EStar;
		for (TInt i = 0; i < iStories.Count(); i++)
			{
			CEtStory& s = *iStories[i];
			if (!(read ? s.iTellRead : s.iTellStar) || (read ? s.iRead : s.iStar) != is || !Remote(s.iFeed))
				continue;
			for (TInt k = 0; k < aCount; k++)
				if (*s.iKey == Of(aIds[k].s, aIds[k].n))
					{
					(read ? s.iTellRead : s.iTellStar) = EFalse;
					break;
					}
			}
		iNew = ETrue;
		}
	void Feed(const EtFeed::TText<100>& aId, const EtFeed::TText<500>& aUrl, const EtFeed::TText<200>& aTitle)
		{
		if (iTakeError == KErrNone)
			TRAP(iTakeError, FeedL(Of(aId.s, aId.n), Of(aUrl.s, aUrl.n), Of(aTitle.s, aTitle.n)));
		}
	void FeedL(const TDesC8& aId, const TDesC8& aUrl, const TDesC8& aTitle)
		{
		if (IsHidden(aId) || aUrl.Length() > KLongestUrl)
			return;
		CEtFeed* f = RemoteFeed(aId);
		for (TInt i = 0; !f && i < iFeeds.Count(); i++)			// fetched here until now
			if (!iFeeds[i]->iRemote && *iFeeds[i]->iUrl == aUrl)
				{
				f = iFeeds[i];
				f->iRemote = CopyL(aId);
				f->iJoin = EFalse;
				f->iMoved = ETrue;
				}
		if (!f)
			{
			f = new (ELeave) CEtFeed;
			CleanupStack::PushL(f);
			f->iUrl = aUrl.AllocL();
			f->iRemote = CopyL(aId);
			f->iId = iNextId;
			iFeeds.AppendL(f);
			CleanupStack::Pop(f);
			iNextId++;
			iNewThere = iNewThere ? -1 : f->iId;
			}
		else if (*f->iUrl != aUrl)
			{
			HBufC8* const url = aUrl.AllocL();
			delete f->iUrl;
			f->iUrl = url;
			}
		if (!f->iNamed)
			CnvUtfConverter::ConvertToUnicodeFromUtf8(f->iTitle, aTitle);
		if (!f->iTitle.Length())
			f->iTitle.Copy(aUrl.Left(f->iTitle.MaxLength()));
		f->iThere = ETrue;
		}
	static HBufC8* CopyL(const TDesC8& aText)			// with room for a zero
		{
		HBufC8* const t = HBufC8::NewL(aText.Length() + 1);
		t->Des().Copy(aText);
		return t;
		}
	void FeedsEnd()
		{
		if (iTakeError != KErrNone)
			return;
		// the server may write the address of the feed it was just given in another way: then the only new one is it
		const CEtFeed* const own = iJoined ? FeedOf(iJoined) : NULL;
		if (own && !own->iRemote && iNewThere > 0)
			DropFeed(iJoined);
		iJoined = 0;
		for (TInt i = iFeeds.Count() - 1; i >= 0; i--)
			{
			const TBool gone = iFeeds[i]->iRemote && !iFeeds[i]->iThere;
			iFeeds[i]->iThere = EFalse;
			if (gone)
				DropFeed(iFeeds[i]->iId);
			}
		for (TInt i = 0; i < iStories.Count(); i++)
			iStories[i]->iThere = EFalse;
		iNew = ETrue;
		}
	void Story(const EtFeed::TText<100>& aFeed, const EtFeed::TItem& aItem, int aRead, int aStar)
		{
		if (iTakeError == KErrNone)
			TRAP(iTakeError, StoryL(Of(aFeed.s, aFeed.n), aItem, aRead, aStar));
		}
	void StoryL(const TDesC8& aFeed, const EtFeed::TItem& aItem, TInt aRead, TInt aStar)
		{
		iTaking = RemoteFeed(aFeed);
		if (!iTaking)
			return;
		TBool here = EFalse;
		CEtStory& s = *OneL(aItem, &here);
		if (here)						// known from its feed until now: what was read or starred here counts
			{
			s.iTellRead = s.iTellRead || (s.iRead && aRead == 0);
			s.iTellStar = s.iTellStar || (s.iStar && aStar == 0);
			}
		if (aRead >= 0 && !s.iTellRead)
			s.iRead = aRead;
		if (aStar >= 0 && !s.iTellStar)
			s.iStar = aStar;
		}

	// what came for the address that is being added. ETrue: this was a page, its feed is being fetched
	TBool AddedL(const TDesC8& aText, TInt& aId)
		{
		CEtFeed* const f = new (ELeave) CEtFeed;
		CleanupStack::PushL(f);
		f->iUrl = iAdding->AllocL();
		f->iId = iNextId;
		TRAPD(r, TakeL(aText, *f));
		if (r != KErrNone)
			{
			if (r != KErrNotSupported || iLooked)
				User::Leave(r == KErrNotSupported ? KErrNotFound : r);
			iLooked = ETrue;
			EtFeed::TText<500>* const to = new (ELeave) EtFeed::TText<500>;
			CleanupDeletePushL(to);
			const TPtrC8 base(*iAdding);
			HBufC8* const page = HBufC8::NewLC(base.Length() + 1);
			page->Des().Copy(base);
			if (!iParser->Discover((const char*)aText.Ptr(), aText.Length(), (const char*)page->Des().PtrZ(), *to))
				User::Leave(KErrNotFound);
			HBufC8* const url = TPtrC8((const TUint8*)to->s, to->n).AllocL();
			delete iAdding;
			iAdding = url;
			CleanupStack::PopAndDestroy(3, f);
			User::LeaveIfError(Fetch(*iAdding));
			return ETrue;
			}
		// followed already?
		for (TInt i = 0; i < iFeeds.Count(); i++)
			if (*iFeeds[i]->iUrl == *f->iUrl)
				{
				for (TInt k = iStories.Count() - 1; k >= 0; k--)
					if (iStories[k]->iFeed == f->iId)
						Drop(k);
				aId = iFeeds[i]->iId;
				CleanupStack::PopAndDestroy(f);
				return EFalse;
				}
		const TInt added = iFeeds.Append(f);
		if (added != KErrNone)
			{
			for (TInt k = iStories.Count() - 1; k >= 0; k--)
				if (iStories[k]->iFeed == f->iId)
					Drop(k);
			User::Leave(added);
			}
		CleanupStack::Pop(f);
		aId = iNextId++;
		if (iFeeds.Count() == 1)
			iFetched = iNow;			// all there is has just been fetched
		return EFalse;
		}

	// the stories of a feed out of its text; leaves with KErrNotSupported when it is none
	void TakeL(const TDesC8& aText, CEtFeed& aFeed)
		{
		if (!iParser)
			iParser = new (ELeave) EtFeed::TParser;
		for (TInt i = 0; i < iStories.Count(); i++)
			iStories[i]->iThere = EFalse;
		iTaking = &aFeed;
		iTaken = 0;
		iTakeError = KErrNone;
		iNow.UniversalTime();
		if (!iParser->Parse((const char*)aText.Ptr(), aText.Length(), *this))
			User::Leave(KErrNotSupported);
		aFeed.iUpdated = iNow;
		if (iParser->title.n && !aFeed.iNamed)
			CnvUtfConverter::ConvertToUnicodeFromUtf8(aFeed.iTitle, TPtrC8((const TUint8*)iParser->title.s, iParser->title.n));
		if (!aFeed.iTitle.Length())
			CnvUtfConverter::ConvertToUnicodeFromUtf8(aFeed.iTitle, aFeed.iUrl->Left(aFeed.iTitle.MaxLength()));
		iStories.Sort(TLinearOrder<CEtStory>(Newer));
		// of what the feed has dropped the newest stay, up to the usual number
		TInt n = iTaken;
		if (iTaken)
			for (TInt i = 0; i < iStories.Count(); i++)
				if (iStories[i]->iFeed == aFeed.iId && !iStories[i]->iThere && !iStories[i]->iStar && ++n > KKeep)
					Drop(i--);
		RDebug::Printf("PH: [etesianfeeds] %d stories in the feed, %d in all", iTaken, iStories.Count());
		User::LeaveIfError(iTakeError);
		aFeed.iMoved = EFalse;
		}
	bool Feed(const EtFeed::TText<500>& aUrl, const EtFeed::TText<200>& aTitle)
		{
		TRAP(iTakeError, FeedL(Of(aUrl.s, aUrl.n), Of(aTitle.s, aTitle.n)));
		return iTakeError == KErrNone;
		}
	void FeedL(const TDesC8& aUrl, const TDesC8& aTitle)
		{
		if (aUrl.Length() > KLongestUrl)
			return;
		for (TInt i = 0; i < iFeeds.Count(); i++)
			if (*iFeeds[i]->iUrl == aUrl)
				return;
		CEtFeed* const f = new (ELeave) CEtFeed;
		CleanupStack::PushL(f);
		f->iUrl = aUrl.AllocL();
		f->iId = iNextId;
		CnvUtfConverter::ConvertToUnicodeFromUtf8(f->iTitle, aTitle);
		f->iNamed = f->iTitle.Length() > 0;			// it is called what the list calls it
		if (!f->iNamed)
			f->iTitle.Copy(aUrl.Left(f->iTitle.MaxLength()));
		iFeeds.AppendL(f);
		CleanupStack::Pop(f);
		iNextId++;
		}
	bool Item(const EtFeed::TItem& aItem)
		{
		TRAP(iTakeError, OneL(aItem, NULL));
		return iTakeError == KErrNone && ++iTaken < KMostStories;
		}
	static TPtrC8 Of(const char* aS, TInt aN) { return TPtrC8((const TUint8*)aS, aN); }
	// aHere: the story was there under another name
	CEtStory* OneL(const EtFeed::TItem& aItem, TBool* aHere)
		{
		const TPtrC8 key(aItem.id.n ? Of(aItem.id.s, aItem.id.n) : Of(aItem.title.s, aItem.title.n));
		CEtStory* s = NULL;
		for (TInt i = 0; !s && i < iStories.Count(); i++)
			if (iStories[i]->iFeed == iTaking->iId && *iStories[i]->iKey == key)
				s = iStories[i];
		const TPtrC8 to(Of(aItem.link.s, aItem.link.n));
		for (TInt i = 0; !s && iTaking->iMoved && to.Length() && i < iStories.Count(); i++)
			if (iStories[i]->iFeed == iTaking->iId && !iStories[i]->iThere && *iStories[i]->iLink == to)
				{
				HBufC8* const name = key.AllocL();
				s = iStories[i];
				delete s->iKey;
				s->iKey = name;
				if (aHere)
					*aHere = ETrue;
				}
		HBufC* const title = CnvUtfConverter::ConvertToUnicodeFromUtf8L(Of(aItem.title.s, aItem.title.n));
		CleanupStack::PushL(title);
		HBufC* const summary = CnvUtfConverter::ConvertToUnicodeFromUtf8L(Of(aItem.summary.s, aItem.summary.n));
		CleanupStack::PushL(summary);
		HBufC* const text = CnvUtfConverter::ConvertToUnicodeFromUtf8L(Of(aItem.text.s, aItem.text.n));
		CleanupStack::PushL(text);
		HBufC8* const link = Of(aItem.link.s, aItem.link.n).AllocLC();
		if (!s)
			{
			s = new (ELeave) CEtStory;
			CleanupStack::PushL(s);
			s->iFeed = iTaking->iId;
			s->iKey = key.AllocL();
			s->iTime = iNow;
			s->iSerial = ++iSerials;
			iStories.AppendL(s);
			CleanupStack::Pop(s);
			}
		CleanupStack::Pop(4, title);
		delete s->iTitle;
		delete s->iSummary;
		delete s->iText;
		delete s->iLink;
		s->iTitle = title;
		s->iSummary = summary;
		s->iText = text;
		s->iLink = link;
		s->iThere = ETrue;
		if (aItem.time)
			{
			const TTime at(TTime(TDateTime(1970, EJanuary, 0, 0, 0, 0, 0)).Int64() + (TInt64)aItem.time * 1000000);
			s->iTime = at > iNow ? iNow : at;			// a date to come would stand first for ever
			}
		return s;
		}
	// those of the same moment (a feed without dates) in the order of their feed
	static TInt Newer(const CEtStory& a, const CEtStory& b) { return a.iTime > b.iTime ? -1 : a.iTime < b.iTime ? 1 : a.iSerial - b.iSerial; }
	void Drop(TInt aI)
		{
		delete iStories[aI];
		iStories.Remove(aI);
		}

	// ---- the file: feeds.dat in the private folder ------------------------------------------------------------------------------------------------------------
	enum { KVersion = 2 };
	void NameL(TDes& aOut, const TDesC& aName) const
		{
		User::LeaveIfError(iFs.PrivatePath(aOut));
		aOut.Insert(0, _L("C:"));
		aOut.Append(aName);
		}
	void ReadableNameL(TDes& aOut, TUint32 aKey) const
		{
		NameL(aOut, _L("read\\"));
		aOut.AppendNumFixedWidth(aKey, EHex, 8);
		}
	// readable versions whose story is gone
	void TidyL()
		{
		TFileName name;
		NameL(name, _L("read\\"));
		CDir* list = NULL;
		if (iFs.GetDir(name, KEntryAttNormal, ESortNone, list) != KErrNone)
			return;
		CleanupStack::PushL(list);
		const TInt dir = name.Length();
		for (TInt i = 0; i < list->Count(); i++)
			{
			TUint32 key = 0;
			TLex lex((*list)[i].iName);
			if (lex.Val(key, EHex) == KErrNone && Named(key))
				continue;
			name.SetLength(dir);
			name.Append((*list)[i].iName);
			iFs.Delete(name);
			}
		CleanupStack::PopAndDestroy(list);
		}
	void ReadL()
		{
		TFileName name;
		NameL(name, _L("feeds.dat"));
		RFileReadStream in;
		User::LeaveIfError(in.Open(iFs, name, EFileRead));
		CleanupClosePushL(in);
		if (in.ReadInt32L() != KVersion)
			User::Leave(KErrNotSupported);
		iNextId = in.ReadInt32L();
		TInt64 at;
		in >> at;
		iFetched = at;
		for (TInt n = in.ReadInt32L(); n > 0; n--)
			{
			CEtFeed* const f = new (ELeave) CEtFeed;
			CleanupStack::PushL(f);
			f->iId = in.ReadInt32L();
			f->iUrl = HBufC8::NewL(in, 4 * KLongestUrl);
			in >> f->iTitle;
			f->iError = in.ReadInt32L();
			const TInt marks = in.ReadInt32L();
			f->iQuiet = marks & 1;
			f->iNamed = marks & 2;
			f->iJoin = marks & 4;
			f->iMoved = marks & 8;
			in >> at;
			f->iUpdated = at;
			iFeeds.AppendL(f);
			CleanupStack::Pop(f);
			}
		for (TInt n = in.ReadInt32L(); n > 0; n--)
			{
			CEtStory* const s = new (ELeave) CEtStory;
			CleanupStack::PushL(s);
			s->iFeed = in.ReadInt32L();
			s->iSerial = ++iSerials;
			const TInt marks = in.ReadInt32L();
			s->iRead = marks & 1;
			s->iStar = marks & 2;
			s->iTellRead = marks & 4;
			s->iTellStar = marks & 8;
			in >> at;
			s->iTime = at;
			s->iTitle = HBufC::NewL(in, KLongestText);
			s->iSummary = HBufC::NewL(in, KLongestText);
			s->iText = HBufC::NewL(in, KLongestText);
			s->iLink = HBufC8::NewL(in, KLongestText);
			s->iKey = HBufC8::NewL(in, KLongestText);
			iStories.AppendL(s);
			CleanupStack::Pop(s);
			}
		TInt every = 0;				// (not in the files of 0.9.0 and before)
		TRAPD(r, every = in.ReadInt32L());
		if (r == KErrNone && every >= 15 && every <= 1440)
			iEvery = every;
		if (r == KErrNone)
			{
			TRAP(r, AccountL(in));				// (nor this)
			if (r != KErrNone && r != KErrEof)
				RDebug::Printf("PH: [etesianfeeds] the account is not read: %d", r);
			}
		CleanupStack::PopAndDestroy(&in);
		}
	template <int N> static void ReadL(RReadStream& aIn, EtFeed::TText<N>& aTo)
		{
		TBuf8<N> t;
		aIn >> t;
		aTo.Clear();
		for (TInt i = 0; i < t.Length() && i < N - 1; i++)
			aTo.s[aTo.n++] = t[i];
		aTo.s[aTo.n] = 0;
		}
	void AccountL(RReadStream& aIn)
		{
		EtFeed::TAccount a;
		a.service = aIn.ReadInt32L();
		if (a.service <= EtFeed::ENoService || a.service >= EtFeed::EServices)
			return;
		ReadL(aIn, a.server);
		ReadL(aIn, a.user);
		ReadL(aIn, a.password);
		const TInt error = aIn.ReadInt32L();
		for (TInt n = aIn.ReadInt32L(); n > 0; n--)
			{
			HBufC8* const id = HBufC8::NewLC(aIn, 100);
			iHidden.AppendL(id);
			CleanupStack::Pop(id);
			}
		for (TInt i = 0; i < iFeeds.Count(); i++)
			{
			HBufC8* const id = HBufC8::NewLC(aIn, 100);
			if (id->Length())
				iFeeds[i]->iRemote = CopyL(*id);
			CleanupStack::PopAndDestroy(id);
			}
		iAccount = a;
		iSyncError = error;
		}
	// a new file first: the old one stays whole if this one does not become so
	void WriteL()
		{
		TFileName name, fresh;
		NameL(name, _L("feeds.dat"));
		NameL(fresh, _L("feeds.new"));
		const TInt r = iFs.MkDirAll(name);
		if (r != KErrNone && r != KErrAlreadyExists)
			User::Leave(r);
		RFileWriteStream out;
		User::LeaveIfError(out.Replace(iFs, fresh, EFileWrite));
		CleanupClosePushL(out);
		out.WriteInt32L(KVersion);
		out.WriteInt32L(iNextId);
		out << iFetched.Int64();
		out.WriteInt32L(iFeeds.Count());
		for (TInt i = 0; i < iFeeds.Count(); i++)
			{
			const CEtFeed& f = *iFeeds[i];
			out.WriteInt32L(f.iId);
			out << *f.iUrl << f.iTitle;
			out.WriteInt32L(f.iError);
			out.WriteInt32L((f.iQuiet ? 1 : 0) | (f.iNamed ? 2 : 0) | (f.iJoin ? 4 : 0) | (f.iMoved ? 8 : 0));
			out << f.iUpdated.Int64();
			}
		out.WriteInt32L(iStories.Count());
		for (TInt i = 0; i < iStories.Count(); i++)
			{
			const CEtStory& s = *iStories[i];
			out.WriteInt32L(s.iFeed);
			out.WriteInt32L((s.iRead ? 1 : 0) | (s.iStar ? 2 : 0) | (s.iTellRead ? 4 : 0) | (s.iTellStar ? 8 : 0));
			out << s.iTime.Int64() << *s.iTitle << *s.iSummary << *s.iText << *s.iLink << *s.iKey;
			}
		out.WriteInt32L(iEvery);
		out.WriteInt32L(iAccount.service);
		if (iAccount.service)
			{
			out << Of(iAccount.server.s, iAccount.server.n) << Of(iAccount.user.s, iAccount.user.n) << Of(iAccount.password.s, iAccount.password.n);
			out.WriteInt32L(iSyncError);
			out.WriteInt32L(iHidden.Count());
			for (TInt i = 0; i < iHidden.Count(); i++)
				out << *iHidden[i];
			for (TInt i = 0; i < iFeeds.Count(); i++)
				out << (iFeeds[i]->iRemote ? TPtrC8(*iFeeds[i]->iRemote) : TPtrC8());
			}
		out.CommitL();
		CleanupStack::PopAndDestroy(&out);
		User::LeaveIfError(iFs.Replace(fresh, name));
		TidyL();
		}
	enum { KLongestText = 0x4000 };

	MEtStories& iOwner;
	RFs iFs;
	CEtFetcher* iFetcher = NULL;
	CEtFetcher* iServer = NULL;			// from the first question to the account's server on
	CEtFetcher* iUsed = NULL;			// the one of the two that runs
	EtFeed::TSync* iSync = NULL;
	EtFeed::TAsk* iAsk = NULL;
	EtFeed::TAccount iAccount, iTrying;
	RPointerArray<HBufC8> iHidden;		// names of the server
	TJobs iJob = ENoSync;
	TInt iSyncError = KErrNone, iLeaving = 0, iJoined = 0;
	TInt iNewThere = 0;					// the only feed of the server that was not known; -1: several
	CPeriodic* iWatch = NULL;
	EtFeed::TParser* iParser = NULL;
	RPointerArray<CEtFeed> iFeeds;
	RPointerArray<CEtStory> iStories;
	HBufC8* iAdding = NULL;
	CEtFeed* iTaking = NULL;
	TTime iNow = TTime(0), iFetched = TTime(0);
	TInt iEvery = 0;
	TInt iNext = -1, iNextId = 1, iTaken = 0, iTakeError = KErrNone, iSeconds = 0, iSerials = 0;
	TBool iLooked = EFalse, iNew = EFalse;
	};

#endif
