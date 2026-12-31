// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etfind.h -- feeds looked for by words, in the public list of rumca-js (CC BY 4.0). The list is fetched only when asked for: an archive of 8 MB with a database, from which the lines
// "title <tab> address <tab> about" are kept, about 6 MB. After that nothing that is typed leaves the device. All of it happens in small steps between other things.
#ifndef ETFIND_H
#define ETFIND_H

#include <e32base.h>
#include <e32debug.h>
#include <ezlib.h>
#include <f32file.h>
#include <sqldb.h>
#include <utf.h>
#include "etfetch.h"
#include "etfindmatch.h"

_LIT(KEtFindFolder, "C:\\private\\e7016b5d\\find\\");
_LIT(KEtFindZip, "C:\\private\\e7016b5d\\find\\feeds.zip");
_LIT(KEtFindDb, "C:\\private\\e7016b5d\\find\\feeds.db");
_LIT(KEtFindNew, "C:\\private\\e7016b5d\\find\\feeds.new");
_LIT(KEtFindList, "C:\\private\\e7016b5d\\find\\feeds.txt");
_LIT8(KEtFindUrl, "https://raw.githubusercontent.com/rumca-js/awesome-database-feeds/main/feeds.db.zip");

class MEtFind
	{
public:
	virtual void FindChanged() = 0;			// results, progress or an error
	};

class CEtFind : public CActive
	{
public:
	enum TState { EIdle, EFetch, EUnpack, ERead, ESearch };
	class TFound
		{
	public:
		HBufC* iTitle;
		HBufC* iAbout;
		HBufC8* iUrl;
		TInt iRank;
		};

	CEtFind(MEtFind& aOwner) : CActive(EPriorityIdle), iOwner(aOwner) { CActiveScheduler::Add(this); }
	~CEtFind()
		{
		Cancel();
		Drop();
		iFound.Close();
		delete iWatch;
		delete iFetcher;
		delete iIn;
		delete iOut;
		iFs.Close();
		}
	void ConstructL()
		{
		User::LeaveIfError(iFs.Connect());
		iWatch = CPeriodic::NewL(EPriorityStandard);
		iFetcher = new (ELeave) CEtFetcher(KMostZip);
		iIn = HBufC8::NewL(KPart);
		iOut = HBufC8::NewL(KPart);
		TEntry e;
		iHave = iFs.Entry(KEtFindList, e) == KErrNone && e.iSize > 0;
		}
	TBool Have() const { return iHave; }
	TInt Days() const			// how old the list is
		{
		TEntry e;
		TTime now;
		now.UniversalTime();
		return iFs.Entry(KEtFindList, e) == KErrNone && now > e.iModified ? now.DaysFrom(e.iModified).Int() : 0;
		}
	TState State() const { return iState; }
	TBool Loading() const { return iState == EFetch || iState == EUnpack || iState == ERead; }
	TInt Error() const { return iError; }			// of the last loading
	TInt Megabytes() const { return iFetcher->Got() >> 20; }
	TInt Lines() const { return iLines; }
	TInt Count() const { return iFound.Count(); }
	const TFound& Found(TInt aI) const { return iFound[aI]; }

	void Load()
		{
		if (Loading())
			return;
		Cancel();
		iError = KErrNone;
		iLines = 0;
		iFs.MkDirAll(KEtFindFolder);
		const TInt r = iFile.Replace(iFs, KEtFindZip, EFileWrite);
		if (r != KErrNone)
			{
			iError = r;
			return;
			}
		iFetcher->ToFile(&iFile);
		iState = EFetch;
		iWatch->Start(1000000, 1000000, TCallBack(Watch, this));
		iFetcher->Get(KEtFindUrl, iStatus);
		SetActive();
		}
	void Search(const TDesC& aWords)
		{
		if (Loading() || !iHave)
			return;
		Cancel();
		Drop();
		TBuf8<256> words;
		CnvUtfConverter::ConvertFromUnicodeToUtf8(words, aWords.Left(80));
		iWords.Set((const char*)words.Ptr(), words.Length());
		if (!iWords.n || iFile.Open(iFs, KEtFindList, EFileRead | EFileShareAny) != KErrNone)
			return;
		iKept = 0;
		Next(ESearch);
		}
	void Forget()			// the search and its results; a loading goes on
		{
		if (iState == ESearch)
			Cancel();
		Drop();
		}

private:
	enum { KPart = 0x10000, KMostZip = 32 << 20, KMostDb = 96 << 20, KMostSilent = 30, KResults = 60, KRowsAtOnce = 300 };

	void Drop()
		{
		for (TInt i = 0; i < iFound.Count(); i++)
			Free(iFound[i]);
		iFound.Reset();
		}
	static void Free(TFound& aF)
		{
		delete aF.iTitle;
		delete aF.iAbout;
		delete aF.iUrl;
		}
	void Next(TState aState)
		{
		iState = aState;
		TRequestStatus* s = &iStatus;
		iStatus = KRequestPending;
		SetActive();
		User::RequestComplete(s, KErrNone);
		}
	static TInt Watch(TAny* aSelf)
		{
		CEtFind* const s = (CEtFind*)aSelf;
		if (s->iFetcher->Silent() > KMostSilent)
			{
			s->iWatch->Cancel();
			s->iFetcher->Stop(KErrTimedOut);
			}
		else
			s->iOwner.FindChanged();
		return ETrue;
		}
	void RunL()
		{
		const TState was = iState;
		TInt r = iStatus.Int();
		TBool more = EFalse;
		if (r == KErrNone)
			TRAP(r, more = StepL());
		if (r == KErrNone && more)
			{
			Next(iState);
			if (iState != was)
				iOwner.FindChanged();
			return;
			}
		if (was != ESearch)
			{
			iError = r;
			RDebug::Printf("PH: [etesianfeeds] list of feeds: %d in step %d (%d), %d bytes, %d lines", r, was, iFetcher->Answer(), iFetcher->Got(), iLines);
			}
		Tidy();
		iOwner.FindChanged();
		}
	void DoCancel()			// (a step that is only for the next turn is complete already)
		{
		if (iState == EFetch)
			iFetcher->Stop(KErrCancel);
		Tidy();
		}
	void Tidy()
		{
		const TBool loading = Loading();
		iWatch->Cancel();
		iFetcher->Close();
		iFetcher->ToFile(NULL);
		if (iInflates)
			inflateEnd(&iZ);
		iInflates = EFalse;
		iStatement.Close();
		iDb.Close();
		iFile.Close();
		iTo.Close();
		if (loading)
			{
			iFs.Delete(KEtFindZip);
			iFs.Delete(KEtFindDb);
			iFs.Delete(KEtFindNew);
			}
		iState = EIdle;
		}
	// ETrue: there is more to do, in iState
	TBool StepL()
		{
		switch (iState)
			{
		case EFetch:
			iWatch->Cancel();
			iFile.Close();
			iFetcher->Close();
			OpenZipL();
			iState = EUnpack;
			return ETrue;
		case EUnpack:
			if (UnpackL())
				return ETrue;
			OpenDbL();
			iState = ERead;
			return ETrue;
		case ERead:
			if (ReadL())
				return ETrue;
			User::LeaveIfError(iFs.Replace(KEtFindNew, KEtFindList));
			iHave = ETrue;
			return EFalse;
		case ESearch:
			return SearchL();
		default:
			return EFalse;
			}
		}

	// ---- the archive: one file in it, packed -------------------------------------------------------------------------------------------------------------------
	void OpenZipL()
		{
		User::LeaveIfError(iFile.Open(iFs, KEtFindZip, EFileRead));
		TBuf8<30> h;
		User::LeaveIfError(iFile.Read(h));
		if (h.Length() < 30 || h.Left(4) != _L8("PK\x03\x04") || h[8] != 8 || (h[6] & 1))
			User::Leave(KErrCorrupt);
		TInt at = 30 + h[26] + (h[27] << 8) + h[28] + (h[29] << 8);
		User::LeaveIfError(iFile.Seek(ESeekStart, at));
		User::LeaveIfError(iTo.Replace(iFs, KEtFindDb, EFileWrite));
		Mem::FillZ(&iZ, sizeof(iZ));
		if (inflateInit2(&iZ, -MAX_WBITS) != Z_OK)
			User::Leave(KErrNoMemory);
		iInflates = ETrue;
		iWritten = 0;
		}
	TBool UnpackL()
		{
		TPtr8 in(iIn->Des()), out(iOut->Des());
		User::LeaveIfError(iFile.Read(in));
		if (!in.Length())
			User::Leave(KErrCorrupt);			// it ends before its end
		iZ.next_in = (Bytef*)in.Ptr();
		iZ.avail_in = in.Length();
		TInt z = Z_OK;
		do
			{
			iZ.next_out = (Bytef*)out.Ptr();
			iZ.avail_out = KPart;
			z = inflate(&iZ, Z_NO_FLUSH);
			if (z != Z_OK && z != Z_STREAM_END && z != Z_BUF_ERROR)
				User::Leave(KErrCorrupt);
			const TInt n = KPart - iZ.avail_out;
			iWritten += n;
			if (iWritten > KMostDb)
				User::Leave(KErrTooBig);
			User::LeaveIfError(iTo.Write(TPtrC8(out.Ptr(), n)));
			}
		while (z != Z_STREAM_END && !iZ.avail_out);
		if (z != Z_STREAM_END)
			return ETrue;
		inflateEnd(&iZ);
		iInflates = EFalse;
		// written with a log beside it, which this system's database engine does not know. The file is complete without one: marked as an ordinary one it can be opened
		User::LeaveIfError(iTo.Write(18, _L8("\x01\x01")));
		iTo.Close();
		iFile.Close();
		iFs.Delete(KEtFindZip);
		return EFalse;
		}

	// ---- the database ------------------------------------------------------------------------------------------------------------------------------------------
	void OpenDbL()
		{
		User::LeaveIfError(iDb.Open(KEtFindDb));
		User::LeaveIfError(iStatement.Prepare(iDb, _L8("SELECT title, link, substr(description, 1, 200) FROM linkdatamodel WHERE status_code < 400 AND date_dead_since IS NULL")));
		User::LeaveIfError(iTo.Replace(iFs, KEtFindNew, EFileWrite));
		iOut->Des().Zero();
		}
	TBool ReadL()
		{
		TPtr8 out(iOut->Des());
		for (TInt i = 0; i < KRowsAtOnce; i++)
			{
			const TInt r = iStatement.Next();
			User::LeaveIfError(r);
			if (r != KSqlAtRow)
				{
				User::LeaveIfError(iTo.Write(out));
				iTo.Close();
				iStatement.Close();
				iDb.Close();
				iFs.Delete(KEtFindDb);
				if (!iLines)
					User::Leave(KErrNotFound);
				return EFalse;
				}
			TPtrC title, link, about;
			User::LeaveIfError(iStatement.ColumnText(1, link));
			if (link.Length() > KLongestUrl || (link.Left(7) != _L("http://") && link.Left(8) != _L("https://")))
				continue;
			User::LeaveIfError(iStatement.ColumnText(0, title));
			User::LeaveIfError(iStatement.ColumnText(2, about));
			if (out.Length() + 3 * (120 + KLongestUrl + 200) + 3 > out.MaxLength())
				{
				User::LeaveIfError(iTo.Write(out));
				out.Zero();
				}
			Add(out, title.Left(120));
			out.Append('\t');
			Add(out, link);
			out.Append('\t');
			Add(out, about.Left(200));
			out.Append('\n');
			iLines++;
			}
		return ETrue;
		}
	// one line, single spaces
	static void Add(TDes8& aOut, const TDesC& aText)
		{
		TBuf<KLongestUrl> t(aText.Left(KLongestUrl));
		for (TInt i = 0; i < t.Length(); i++)
			if (t[i] < ' ')
				t[i] = ' ';
		t.TrimAll();
		TPtr8 rest((TUint8*)aOut.Ptr() + aOut.Length(), aOut.MaxLength() - aOut.Length());
		if (CnvUtfConverter::ConvertFromUnicodeToUtf8(rest, t) >= 0)
			aOut.SetLength(aOut.Length() + rest.Length());
		}

	// ---- the search --------------------------------------------------------------------------------------------------------------------------------------------
	TBool SearchL()
		{
		TPtr8 in(iIn->Des());
		TPtr8 rest((TUint8*)in.Ptr() + iKept, KPart - iKept);
		User::LeaveIfError(iFile.Read(rest));
		const TInt n = iKept + rest.Length();
		if (!rest.Length())
			return EFalse;
		in.SetLength(n);
		TInt from = 0;
		for (TInt i = iKept; i < n; i++)
			if (in[i] == '\n')
				{
				LineL(in.Mid(from, i - from));
				from = i + 1;
				}
		iKept = n - from;
		if (iKept == KPart)
			User::Leave(KErrCorrupt);
		Mem::Copy((TUint8*)in.Ptr(), in.Ptr() + from, iKept);
		return ETrue;
		}
	void LineL(const TDesC8& aLine)
		{
		const TInt hits = iWords.Match((const char*)aLine.Ptr(), aLine.Length());
		if (hits < 0)
			return;
		const TInt a = aLine.Locate('\t');
		const TInt b = a < 0 ? -1 : a + 1 + aLine.Mid(a + 1).Locate('\t');
		if (b <= a)
			return;
		// more of the words in the title first, then the shorter title
		const TInt rank = hits * 1000 - Min(a, 999);
		TInt at = iFound.Count();
		while (at > 0 && iFound[at - 1].iRank < rank)
			at--;
		if (at >= KResults)
			return;
		TFound f;
		f.iRank = rank;
		f.iTitle = CnvUtfConverter::ConvertToUnicodeFromUtf8L(a ? aLine.Left(a) : aLine.Mid(a + 1, b - a - 1));
		CleanupStack::PushL(f.iTitle);
		f.iAbout = CnvUtfConverter::ConvertToUnicodeFromUtf8L(b + 1 < aLine.Length() ? aLine.Mid(b + 1) : aLine.Mid(a + 1, b - a - 1));
		CleanupStack::PushL(f.iAbout);
		f.iUrl = aLine.Mid(a + 1, b - a - 1).AllocLC();
		User::LeaveIfError(iFound.Insert(f, at));
		CleanupStack::Pop(3, f.iTitle);
		if (iFound.Count() > KResults)
			{
			Free(iFound[KResults]);
			iFound.Remove(KResults);
			}
		}

	enum { KLongestUrl = 480 };
	MEtFind& iOwner;
	RFs iFs;
	RFile iFile, iTo;
	CEtFetcher* iFetcher = NULL;
	CPeriodic* iWatch = NULL;
	HBufC8* iIn = NULL;
	HBufC8* iOut = NULL;
	z_stream iZ;
	RSqlDatabase iDb;
	RSqlStatement iStatement;
	EtFeed::TWords iWords;
	RArray<TFound> iFound;
	TState iState = EIdle;
	TBool iHave = EFalse, iInflates = EFalse;
	TInt iError = KErrNone, iLines = 0, iWritten = 0, iKept = 0;
	};

#endif
