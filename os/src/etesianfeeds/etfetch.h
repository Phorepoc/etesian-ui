// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etfetch.h -- one address after another into memory or into a file, with the system's HTTP stack, its TLS and its certificate authorities. What is longer than asked for is given up at once: a radio
// station has no end. A certificate that cannot be verified ends the fetch; there is nobody to ask. The connection is kept until Close().
#ifndef ETFETCH_H
#define ETFETCH_H

#include <e32base.h>
#include <es_sock.h>
#include <f32file.h>
#include <http.h>
#include <uri8.h>

class CEtFetcher : public CActive, private MHTTPTransactionCallback
	{
public:
	CEtFetcher(TInt aMost) : CActive(EPriorityStandard), iMost(aMost) { CActiveScheduler::Add(this); }
	~CEtFetcher() { Close(); }

	// aStatus completes with KErrNone when the text is there: Take()
	void Get(const TDesC8& aUrl, TRequestStatus& aStatus)
		{
		aStatus = KRequestPending;
		iClient = &aStatus;
		iAnswer = 0;
		iGot = 0;
		iError = KErrNone;
		iLast = User::NTickCount();
		TRAPD(r, GetL(aUrl));
		if (r != KErrNone)
			Done(r);
		}
	// what comes goes there instead, until NULL is given
	void ToFile(RFile* aFile) { iFile = aFile; }
	TInt Got() const { return iGot; }						// bytes, of a file
	HBufC8* Take()
		{
		HBufC8* const t = iText;
		iText = NULL;
		return t;
		}
	TInt Answer() const { return iAnswer; }					// the server's number, 0 = none came
	TInt Silent() const { return (User::NTickCount() - iLast) / 1000; }	// seconds without anything new
	void Stop(TInt aError) { Done(aError); }
	void Close()
		{
		Done(KErrCancel);
		delete iUrl;
		iUrl = NULL;
		delete iText;
		iText = NULL;
		if (iOpen)
			iSession.Close();
		iOpen = EFalse;
		iConnection.Close();
		iServ.Close();
		}

private:
	void GetL(const TDesC8& aUrl)
		{
		delete iText;
		iText = NULL;
		delete iUrl;
		iUrl = NULL;
		iUrl = aUrl.AllocL();
		if (iOpen)
			{
			SubmitL();
			return;
			}
		User::LeaveIfError(iServ.Connect());
		User::LeaveIfError(iConnection.Open(iServ));
		iConnection.Start(iStatus);
		SetActive();
		}
	void RunL()
		{
		TInt r = iStatus.Int();
		if (r == KErrNone)
			{
			TRAP(r, OpenL(); SubmitL());
			}
		if (r != KErrNone)
			{
			Done(r);
			if (!iOpen)
				{
				iConnection.Close();
				iServ.Close();
				}
			}
		}
	void DoCancel()
		{
		iConnection.Close();
		iServ.Close();
		}
	void OpenL()
		{
		iSession.OpenL();
		iOpen = ETrue;
		RStringPool pool = iSession.StringPool();
		const TStringTable& table = RHTTPSession::GetTable();
		RHTTPConnectionInfo info = iSession.ConnectionInfo();
		info.SetPropertyL(pool.StringF(HTTP::EHttpSocketServ, table), THTTPHdrVal(iServ.Handle()));
		// (the stack takes the address as a number of 32 bits, on 64 bit too: programs' memory lies in one window of 4 GB)
		info.SetPropertyL(pool.StringF(HTTP::EHttpSocketConnection, table), THTTPHdrVal((TInt)(TUint32)(unsigned long)&iConnection));
		info.SetPropertyL(pool.StringF(HTTP::ESecureDialog, table), THTTPHdrVal(pool.StringF(HTTP::EDialogNoPrompt, table)));
		}
	void SubmitL()
		{
		TUriParser8 uri;
		User::LeaveIfError(uri.Parse(*iUrl));
		if (!uri.IsPresent(EUriHost) || !uri.Extract(EUriHost).Length())
			User::Leave(KErrArgument);
		RStringPool pool = iSession.StringPool();
		const TStringTable& table = RHTTPSession::GetTable();
		iTransaction = iSession.OpenTransactionL(uri, *this, pool.StringF(HTTP::EGET, table));
		iRuns = ETrue;
		RHTTPHeaders headers = iTransaction.Request().GetHeaderCollection();
		HeaderL(headers, HTTP::EUserAgent, _L8("Mozilla/5.0 (compatible; Etesian Feeds)"));
		HeaderL(headers, HTTP::EAccept, _L8("*/*"));
		iTransaction.SubmitL();
		}
	void HeaderL(RHTTPHeaders& aHeaders, TInt aWhich, const TDesC8& aValue)
		{
		RStringPool pool = iSession.StringPool();
		RStringF value = pool.OpenFStringL(aValue);
		CleanupClosePushL(value);
		aHeaders.SetFieldL(pool.StringF(aWhich, RHTTPSession::GetTable()), THTTPHdrVal(value));
		CleanupStack::PopAndDestroy(&value);
		}
	// the end of a fetch, however it came: the one who asked hears of it once
	void Done(TInt aError)
		{
		Cancel();
		if (iRuns)
			iTransaction.Close();
		iRuns = EFalse;
		if (iClient)
			User::RequestComplete(iClient, aError);			// sets iClient to NULL
		}
	void TakeL(const TDesC8& aPart)
		{
		if (iFile)
			{
			if (iGot + aPart.Length() > iMost)
				User::Leave(KErrTooBig);
			User::LeaveIfError(iFile->Write(aPart));
			iGot += aPart.Length();
			return;
			}
		const TInt have = iText ? iText->Length() : 0, need = have + aPart.Length();
		if (need > iMost)
			User::Leave(KErrTooBig);
		if (!iText)
			iText = HBufC8::NewL(Max(need, 0x4000));
		else if (need > iText->Des().MaxLength())
			iText = iText->ReAllocL(Min(iMost, Max(need, 2 * have)));
		iText->Des().Append(aPart);
		}

	// MHTTPTransactionCallback
	void MHFRunL(RHTTPTransaction aTransaction, const THTTPEvent& aEvent)
		{
		iLast = User::NTickCount();
		switch (aEvent.iStatus)
			{
		case THTTPEvent::EGotResponseHeaders:
			iAnswer = aTransaction.Response().StatusCode();
			break;
		case THTTPEvent::EGotResponseBodyData:
			{
			MHTTPDataSupplier* const body = aTransaction.Response().Body();
			TPtrC8 part;
			body->GetNextDataPart(part);
			TInt r = KErrNone;
			if (iAnswer == 200)
				TRAP(r, TakeL(part));
			body->ReleaseData();
			if (r != KErrNone)
				Done(r);
			break;
			}
		case THTTPEvent::ESucceeded:
			Done(iAnswer == 200 && (iFile ? iGot > 0 : iText != NULL) ? KErrNone : KErrNotFound);
			break;
		case THTTPEvent::EFailed:
			Done(iError != KErrNone ? iError : iAnswer >= 300 ? KErrNotFound : KErrDisconnected);
			break;
		default:
			if (aEvent.iStatus < 0 && iError == KErrNone)
				iError = aEvent.iStatus;			// EFailed follows
			break;
			}
		}
	TInt MHFRunError(TInt aError, RHTTPTransaction, const THTTPEvent&)
		{
		Done(aError);
		return KErrNone;
		}

	const TInt iMost;
	RSocketServ iServ;
	RConnection iConnection;
	RHTTPSession iSession;
	RHTTPTransaction iTransaction;
	TBool iOpen = EFalse, iRuns = EFalse;
	HBufC8* iUrl = NULL;
	HBufC8* iText = NULL;
	TRequestStatus* iClient = NULL;
	TInt iAnswer = 0, iError = KErrNone;
	TUint32 iLast = 0;
	RFile* iFile = NULL;
	TInt iGot = 0;
	};

#endif
