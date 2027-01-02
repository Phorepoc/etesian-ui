// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etnews.h -- how the Events page knows the unread stories of Etesian Feeds: Feeds writes the newest of them into a file, Home reads it and hears when it changes. Now and then
// Home starts Feeds without a window ("-fetch"), which fetches what is new and ends. The file is no secret and no other program is trusted with more than its text.
#ifndef ETNEWS_H
#define ETNEWS_H

#include <e32base.h>
#include <e32property.h>
#include <f32file.h>
#include <s32file.h>

const TInt KEtFeedsUid = 0xE7016B5D;
_LIT(KEtNewsFile, "C:\\system\\etesian\\news.dat");
_LIT(KEtNewsNew, "C:\\system\\etesian\\news.new");
_LIT(KEtNewsDir, "C:\\system\\etesian\\");
_LIT8(KEtFeedsAccount, "account");			// for the open program, or after its name: the page of the account
_LIT(KEtFetch, "-fetch");
_LIT(KEtFetchNow, "-fetchnow");			// somebody asked for it

class TEtNews
	{
public:
	enum { KVersion = 1, KMost = 20 };
	TUint32 iKey;				// names the story to Feeds; never 0
	TTime iTime;				// UTC
	TBuf<64> iFeed;
	TBuf<240> iText;			// title and beginning
	void WriteL(RWriteStream& aOut) const
		{
		aOut.WriteUint32L(iKey);
		aOut << iTime.Int64() << iFeed << iText;
		}
	void ReadL(RReadStream& aIn)
		{
		iKey = aIn.ReadUint32L();
		TInt64 at;
		aIn >> at >> iFeed >> iText;
		iTime = at;
		}
	};

// one program at a time has the stories: the one with the window asks the other to end
class TEtOne
	{
public:
	enum { KEnd = 1, KFetch = 2 };			// the properties: the helper without a window has to end; the program with the window has to fetch
	~TEtOne() { iHeld.Close(); }
	static void Define()
		{
		_LIT_SECURITY_POLICY_PASS(KAll);
		RProperty::Define(TUid::Uid(KEtFeedsUid), KEnd, RProperty::EInt, KAll, KAll);			// there already: from the last time
		RProperty::Define(TUid::Uid(KEtFeedsUid), KFetch, RProperty::EInt, KAll, KAll);
		}
	TInt Take() { return iHeld.CreateGlobal(_L("etesianfeeds"), 1); }			// KErrAlreadyExists: somebody else has them
	void TakeFrom()
		{
		TInt n = 0;
		for (TInt i = 0; Take() == KErrAlreadyExists && i < 60; i++)
			{
			if (i == 0)
				{
				RProperty::Get(TUid::Uid(KEtFeedsUid), KEnd, n);
				RProperty::Set(TUid::Uid(KEtFeedsUid), KEnd, n + 1);
				}
			User::After(50000);
			}
		}
private:
	RSemaphore iHeld;
	};

#ifdef ETNEWS_HOME
class MEtStoryWatch
	{
public:
	virtual void NewsChanged() = 0;
	};

class CEtStoryWatch : public CActive
	{
public:
	CEtStoryWatch(MEtStoryWatch& aOwner) : CActive(EPriorityLow), iOwner(aOwner) { CActiveScheduler::Add(this); }
	~CEtStoryWatch()
		{
		Cancel();
		delete iClock;
		iTimer.Close();
		iFs.Close();
		}
	void ConstructL()
		{
		User::LeaveIfError(iFs.Connect());
		User::LeaveIfError(iTimer.CreateLocal());
		iFs.MkDirAll(KEtNewsDir);
		Watch();
		}
	// when the Events page comes up: Feeds looks for news itself, if somebody follows any and the last look was long ago
	void Fetch(TBool aNow)
		{
		TEntry e;
		if (iFs.Entry(KEtNewsFile, e) != KErrNone)
			return;
		TTime now;
		now.UniversalTime();
		TTimeIntervalMinutes old(0);
		if (!aNow && iAsked.Int64() != 0 && now >= iAsked && now.MinutesFrom(iAsked, old) == KErrNone && old.Int() < 10)
			return;
		iAsked = now;
		RProcess p;
		const TInt r = p.Create(_L("etesianfeeds.exe"), aNow ? KEtFetchNow() : KEtFetch());
		if (r != KErrNone)
			return;
		p.SetPriority(EPriorityBackground);
		p.Resume();
		p.Close();
		}
	// the stories, the newest first
	void ReadL(CArrayFix<TEtNews>& aAll)
		{
		RFileReadStream in;
		User::LeaveIfError(in.Open(iFs, KEtNewsFile, EFileRead | EFileShareReadersOnly));
		CleanupClosePushL(in);
		if (in.ReadInt32L() != TEtNews::KVersion)
			User::Leave(KErrNotSupported);
		TEtNews one;
		for (TInt n = Min(in.ReadInt32L(), (TInt)TEtNews::KMost); n > 0; n--)
			{
			one.ReadL(in);
			aAll.AppendL(one);
			}
		TInt every = 0;				// how often somebody wants the feeds fetched, in minutes (not in the files of 0.9.0)
		TRAPD(r, every = in.ReadInt32L());
		CleanupStack::PopAndDestroy(&in);
		SetEvery(r == KErrNone && every >= KQuarter && every <= 1440 ? every : 0);
		}
private:
	enum { KQuarter = 15 };
	// a look at the time every quarter of an hour, only while an interval is set
	void SetEvery(TInt aMinutes)
		{
		if (aMinutes == iEvery)
			return;
		iEvery = aMinutes;
		RDebug::Printf("PH: [etesianhome] feeds every %d minutes", iEvery);
		if (!iEvery)
			{
			delete iClock;
			iClock = NULL;
			}
		else if (!iClock)
			{
			TRAP_IGNORE(iClock = CPeriodic::NewL(EPriorityLow));
			if (iClock)
				iClock->Start(KQuarter * 60 * 1000000, KQuarter * 60 * 1000000, TCallBack(Quarter, this));
			}
		}
	static TInt Quarter(TAny* aSelf)
		{
		static_cast<CEtStoryWatch*>(aSelf)->Look();
		return ETrue;
		}
	void Look()
		{
		TTime now;
		now.UniversalTime();
		TTimeIntervalMinutes old(0);
		if (iAsked.Int64() == 0 || now < iAsked || now.MinutesFrom(iAsked, old) != KErrNone || old.Int() >= iEvery - 1)
			Fetch(EFalse);
		}
	void Watch()
		{
		iFs.NotifyChange(ENotifyEntry, iStatus, KEtNewsDir);
		SetActive();
		}
	void RunL()
		{
		const TInt r = iStatus.Int();
		if (r != KErrNone)
			{
			RDebug::Printf("PH: [etesianhome] news: not watched: %d", r);
			return;
			}
		// writing a file is several changes: what is read is what stands there half a second later
		iWaits = !iWaits;
		if (iWaits)
			{
			iTimer.After(iStatus, 500000);
			SetActive();
			return;
			}
		Watch();
		iOwner.NewsChanged();
		}
	void DoCancel()
		{
		if (iWaits)
			iTimer.Cancel();
		else
			iFs.NotifyChangeCancel(iStatus);
		}

	MEtStoryWatch& iOwner;
	RFs iFs;
	RTimer iTimer;
	TBool iWaits = EFalse;
	TTime iAsked = TTime(0);
	CPeriodic* iClock = NULL;
	TInt iEvery = 0;
	};
#endif

#endif
