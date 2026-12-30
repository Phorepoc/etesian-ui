// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etanswer.h -- what the sheet of an entry on the Events page does: call back, answer a text message, mark a message as read. The system's own ways:
// a call (etcall.h; the Phone application takes it over), the send-as server, the message server.
#ifndef ETANSWER_H
#define ETANSWER_H

#include <e32base.h>
#include <msvapi.h>
#include <msvids.h>
#include <msvuids.h>
#include <smuthdr.h>
#include <smut.h>
#include <txtrich.h>
#include <rsendas.h>
#include <rsendasmessage.h>
#include "etcall.h"

class CEtAnswer : public CBase, public MMsvSessionObserver, public MEtCaller
	{
public:
	enum { KNumber = CTelephony::KMaxTelNumberSize, KLetters = 160 };

	~CEtAnswer() { delete iCall; }

	void CallL(const TDesC& aNumber)
		{
		if (!iCall)
			iCall = new (ELeave) CEtCall(*this);
		iCall->DialL(aNumber);
		}

	// who sent a text message; empty for a message of another kind
	void SenderL(TMsvId aMessage, TDes& aNumber)
		{
		aNumber.Zero();
		CMsvSession* const s = CMsvSession::OpenSyncL(*this);
		CleanupStack::PushL(s);
		CMsvEntry* const e = s->GetEntryL(aMessage);
		CleanupStack::PushL(e);
		if (e->Entry().iMtm == KUidMsgTypeSMS && e->HasStoreL())
			{
			CMsvStore* const store = e->ReadStoreL();
			CleanupStack::PushL(store);
			CParaFormatLayer* const para = CParaFormatLayer::NewL();
			CleanupStack::PushL(para);
			CCharFormatLayer* const letters = CCharFormatLayer::NewL();
			CleanupStack::PushL(letters);
			CRichText* const body = CRichText::NewL(para, letters);
			CleanupStack::PushL(body);
			CSmsHeader* const h = CSmsHeader::NewL(CSmsPDU::ESmsDeliver, *body);
			CleanupStack::PushL(h);
			h->RestoreL(*store);
			aNumber = h->FromAddress().Left(aNumber.MaxLength());
			CleanupStack::PopAndDestroy(5, store);
			}
		if (e->Entry().iMtm == KUidMsgTypeSMS && !aNumber.Length())
			aNumber = e->Entry().iDetails.Left(aNumber.MaxLength());			// as Etesian Messages names such a conversation
		CleanupStack::PopAndDestroy(2, s);
		}

	void ReadL(TMsvId aMessage)
		{
		CMsvSession* const s = CMsvSession::OpenSyncL(*this);
		CleanupStack::PushL(s);
		CMsvEntry* const e = s->GetEntryL(aMessage);
		CleanupStack::PushL(e);
		TMsvEntry t = e->Entry();
		t.SetNew(EFalse);
		t.SetUnread(EFalse);
		e->ChangeL(t);
		CleanupStack::PopAndDestroy(2, s);
		}

	// goes to the outbox and from there by itself
	void SendL(const TDesC& aNumber, const TDesC& aText)
		{
		RSendAs server;
		User::LeaveIfError(server.Connect());
		CleanupClosePushL(server);
		RSendAsMessage m;
		m.CreateL(server, KUidMsgTypeSMS);
		CleanupClosePushL(m);
		m.AddRecipientL(aNumber, RSendAsMessage::ESendAsRecipientTo);
		m.SetBodyTextL(aText);
		m.SendMessageAndCloseL();
		CleanupStack::Pop(&m);
		CleanupStack::PopAndDestroy(&server);
		}

private:
	void HandleSessionEventL(TMsvSessionEvent, TAny*, TAny*, TAny*) {}
	void CallResult(TInt aErr) { RDebug::Printf("PH: [etesianhome] call back: %d", aErr); }

	CEtCall* iCall = NULL;
	};

#endif
