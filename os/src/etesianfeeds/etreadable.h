// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etreadable.h -- the readable version of a story: fetches the page it links to and takes the article out of it (etarticle.h). Nothing else of the page is loaded, none of its programs run.
#ifndef ETREADABLE_H
#define ETREADABLE_H

#include <e32base.h>
#include <e32debug.h>
#include "etarticle.h"
#include "etfetch.h"

class MEtReadable
	{
public:
	// aText: UTF-8, a line for every paragraph; NULL with an error. KErrNotFound: the page has no article
	virtual void Readable(TInt aError, const TDesC8* aText) = 0;
	};

class CEtReadable : public CActive
	{
public:
	CEtReadable(MEtReadable& aOwner) : CActive(EPriorityLow), iOwner(aOwner) { CActiveScheduler::Add(this); }
	~CEtReadable()
		{
		Cancel();
		delete iWatch;
		delete iFetcher;
		}
	void ConstructL()
		{
		iWatch = CPeriodic::NewL(EPriorityStandard);
		iFetcher = new (ELeave) CEtFetcher(KMostBytes);
		}
	// aUrl: as it goes to the server (CEtStories::ForServer)
	void Get(const TDesC8& aUrl)
		{
		Cancel();
		iSeconds = 0;
		iWatch->Start(1000000, 1000000, TCallBack(Watch, this));
		iFetcher->Get(aUrl, iStatus);
		SetActive();
		}

private:
	enum { KMostBytes = 4 << 20, KMostSeconds = 60, KMostSilent = 20 };
	static TInt Watch(TAny* aSelf)
		{
		CEtReadable* const s = (CEtReadable*)aSelf;
		if (++s->iSeconds > KMostSeconds || s->iFetcher->Silent() > KMostSilent)
			{
			s->iWatch->Cancel();
			s->iFetcher->Stop(KErrTimedOut);
			}
		return ETrue;
		}
	void RunL()
		{
		iWatch->Cancel();
		TInt r = iStatus.Int();
		HBufC8* const page = iFetcher->Take();
		iFetcher->Close();
		EtFeed::TArticle* const article = r == KErrNone && page ? new EtFeed::TArticle : NULL;
		if (r == KErrNone)
			r = !page ? KErrNotFound : !article ? KErrNoMemory : article->Read((const char*)page->Ptr(), page->Length()) ? KErrNone : KErrNotFound;
		RDebug::Printf("PH: [etesianfeeds] readable version: %d (%d), %d bytes, %d of them text, %d s", r, iFetcher->Answer(), page ? page->Length() : 0, r == KErrNone ? article->text.n : 0,
			iSeconds);
		delete page;
		if (r == KErrNone)
			{
			const TPtrC8 text((const TUint8*)article->text.s, article->text.n);
			iOwner.Readable(KErrNone, &text);
			}
		else
			iOwner.Readable(r, NULL);
		delete article;
		}
	void DoCancel()
		{
		iWatch->Cancel();
		iFetcher->Stop(KErrCancel);
		iFetcher->Close();
		}

	MEtReadable& iOwner;
	CEtFetcher* iFetcher = NULL;
	CPeriodic* iWatch = NULL;
	TInt iSeconds = 0;
	};

#endif
