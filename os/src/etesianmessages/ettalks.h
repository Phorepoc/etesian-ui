// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// ettalks.h -- the text messages of the phone as conversations: what came in and what went out with one number, in the order of time. Read from the message store (inbox,
// outbox, sent), a part at a time, and followed when it changes. A message's number and text come from its own record, not from the index, which holds a name or a number.
#ifndef ETTALKS_H
#define ETTALKS_H

#include <e32debug.h>
#include <msvapi.h>
#include <msvids.h>
#include <msvuids.h>
#include <smuthdr.h>
#include <smut.h>
#include <txtrich.h>

class CEtMsg : public CBase
	{
public:
	enum TState { EDone, ESending, EFailed };
	~CEtMsg() { delete iText; }
	TMsvId iId;
	TTime iTime;				// universal time
	TBool iMine;
	TBool iUnread;
	TBool iSeen;				// found again in this reading
	TState iState;
	TBuf<48> iNumber;
	HBufC* iText;
	TInt iAgain = 0;			// so many times more its text is looked for: it was not whole yet
	};

class CEtTalk : public CBase
	{
public:
	~CEtTalk() { iMsgs.Close(); }
	const CEtMsg& Last() const { return *iMsgs[iMsgs.Count() - 1]; }
	TInt Unread() const
		{
		TInt n = 0;
		for (TInt i = 0; i < iMsgs.Count(); i++)
			n += iMsgs[i]->iUnread ? 1 : 0;
		return n;
		}
	TBuf<48> iNumber;
	TBuf<64> iName;				// empty: nobody in the contacts has this number
	RPointerArray<CEtMsg> iMsgs;		// not owned, the oldest first
	};

class MEtTalks
	{
public:
	virtual void TalksChanged() = 0;
	virtual void NameOf(const TDesC& aNumber, TDes& aName) = 0;
	};

class CEtTalks : public CBase, public MMsvSessionObserver
	{
public:
	enum { KAtOnce = 24, KDigits = 8 };

	CEtTalks(MEtTalks& aOwner) : iOwner(aOwner) {}
	~CEtTalks()
		{
		delete iTimer;
		iTalks.ResetAndDestroy();
		iMsgs.ResetAndDestroy();
		delete iSession;
		}
	void OpenL()
		{
		iTimer = CPeriodic::NewL(CActive::EPriorityLow);
		iSession = CMsvSession::OpenSyncL(*this);
		Later(1000);
		}
	TBool Ready() const { return iReady; }
	TInt Count() const { return iTalks.Count(); }
	const CEtTalk& At(TInt aAt) const { return *iTalks[aAt]; }
	TInt Find(const TDesC& aNumber) const
		{
		for (TInt i = 0; i < iTalks.Count(); i++)
			if (Same(iTalks[i]->iNumber, aNumber))
				return i;
		return KErrNotFound;
		}
	// numbers are the same when their last digits are; a sender's name (letters) has to be the same altogether
	static TBool Same(const TDesC& aA, const TDesC& aB)
		{
		TBuf<48> a, b;
		Digits(aA, a);
		Digits(aB, b);
		if (!a.Length() || !b.Length())
			return aA.CompareF(aB) == 0;
		return a.Right(KDigits) == b.Right(KDigits);
		}
	void ReadAllL(const CEtTalk& aTalk)
		{
		for (TInt i = 0; i < aTalk.iMsgs.Count(); i++)
			if (aTalk.iMsgs[i]->iUnread)
				{
				CMsvEntry* const e = iSession->GetEntryL(aTalk.iMsgs[i]->iId);
				CleanupStack::PushL(e);
				TMsvEntry t = e->Entry();
				t.SetNew(EFalse);
				t.SetUnread(EFalse);
				e->ChangeL(t);
				CleanupStack::PopAndDestroy(e);
				aTalk.iMsgs[i]->iUnread = EFalse;
				}
		}
	void DeleteL(TMsvId aId)
		{
		CMsvEntry* const e = iSession->GetEntryL(aId);
		CleanupStack::PushL(e);
		e->SetEntryL(e->Entry().Parent());
		e->DeleteL(aId);
		CleanupStack::PopAndDestroy(e);
		}
	void DeleteL(const CEtTalk& aTalk)
		{
		for (TInt i = aTalk.iMsgs.Count() - 1; i >= 0; i--)
			DeleteL(aTalk.iMsgs[i]->iId);
		}
	void NamesChanged()
		{
		for (TInt i = 0; i < iTalks.Count(); i++)
			iOwner.NameOf(iTalks[i]->iNumber, iTalks[i]->iName);
		}

private:
	static void Digits(const TDesC& aFrom, TDes& aTo)
		{
		for (TInt i = 0; i < aFrom.Length() && aTo.Length() < aTo.MaxLength(); i++)
			{
			const TText c = aFrom[i];
			if (c >= '0' && c <= '9')
				aTo.Append(c);
			else if (TChar(c).IsAlpha())
				{
				aTo.Zero();
				return;
				}
			}
		}

	void HandleSessionEventL(TMsvSessionEvent aEvent, TAny*, TAny*, TAny*)
		{
		switch (aEvent)
			{
		case EMsvEntriesCreated: case EMsvEntriesChanged: case EMsvEntriesDeleted: case EMsvEntriesMoved:
			Later(300000);
			break;
		case EMsvCloseSession: case EMsvServerTerminated: case EMsvGeneralError:
			RDebug::Printf("PH: [etesianmessages] the message store: event %d", aEvent);
			break;
		default:
			break;
			}
		}
	void Later(TInt aMicroSeconds)
		{
		iTimer->Cancel();
		iTimer->Start(aMicroSeconds, aMicroSeconds, TCallBack(Tick, this));
		}
	static TInt Tick(TAny* aSelf)
		{
		CEtTalks* const self = (CEtTalks*)aSelf;
		self->iTimer->Cancel();
		TBool more = EFalse;
		TRAPD(r, more = self->ReadL());
		if (r != KErrNone)
			RDebug::Printf("PH: [etesianmessages] reading: %d", r);
		TRAP(r, self->SortL());
		if (more)
			self->Later(1000);
		else if (!self->iReady)
			{
			self->iReady = ETrue;
			RDebug::Printf("PH: [etesianmessages] %d messages, %d conversations", self->iMsgs.Count(), self->iTalks.Count());
			}
		self->iOwner.TalksChanged();
		return EFalse;
		}
	CEtMsg* Known(TMsvId aId) const
		{
		for (TInt i = 0; i < iMsgs.Count(); i++)
			if (iMsgs[i]->iId == aId)
				return iMsgs[i];
		return NULL;
		}
	// ETrue: there is more to read
	TBool ReadL()
		{
		static const TMsvId folder[] = { KMsvGlobalInBoxIndexEntryId, KMsvGlobalOutBoxIndexEntryId, KMsvSentEntryId };
		for (TInt i = 0; i < iMsgs.Count(); i++)
			iMsgs[i]->iSeen = EFalse;
		TInt fresh = 0;
		TBool more = EFalse;
		for (TInt f = 0; f < 3; f++)
			{
			CMsvEntry* const e = CMsvEntry::NewL(*iSession, folder[f], TMsvSelectionOrdering(KMsvNoGrouping, EMsvSortByDateReverse));
			CleanupStack::PushL(e);
			CMsvEntrySelection* const sel = e->ChildrenWithMtmL(KUidMsgTypeSMS);
			CleanupStack::PushL(sel);
			for (TInt i = 0; i < sel->Count(); i++)
				{
				const TMsvEntry t = e->ChildDataL(sel->At(i));
				CEtMsg* m = Known(t.Id());
				if (m && m->iAgain)
					{
					m->iAgain--;
					TRAPD(r, FillL(*m, f != 0));
					if (r == KErrNone)
						m->iAgain = 0;
					}
				if (!m)
					{
					if (fresh >= KAtOnce)
						{
						more = ETrue;
						break;
						}
					fresh++;
					m = new (ELeave) CEtMsg;
					CleanupStack::PushL(m);
					m->iId = t.Id();
					TRAPD(r, FillL(*m, f != 0));
					if (r != KErrNone)
						{
						// not whole yet (being written) or without a record: what the index says
						delete m->iText;
						m->iText = NULL;
						m->iText = t.iDescription.AllocL();
						m->iAgain = 5;
						m->iNumber = t.iDetails.Left(m->iNumber.MaxLength());
						}
					iMsgs.AppendL(m);
					CleanupStack::Pop(m);
					}
				m->iSeen = ETrue;
				m->iMine = f != 0;
				m->iTime = t.iDate;
				m->iUnread = f == 0 && t.Unread();
				m->iState = f != 1 ? CEtMsg::EDone : t.SendingState() == KMsvSendStateFailed ? CEtMsg::EFailed : CEtMsg::ESending;
				}
			CleanupStack::PopAndDestroy(2, e);
			}
		if (!more)
			for (TInt i = iMsgs.Count() - 1; i >= 0; i--)
				if (!iMsgs[i]->iSeen)
					{
					// the conversations point to it: they are made again right after this
					CEtMsg* const m = iMsgs[i];
					iTalks.ResetAndDestroy();
					iMsgs.Remove(i);
					delete m;
					}
		return more;
		}
	void FillL(CEtMsg& aMsg, TBool aMine)
		{
		CMsvEntry* const e = iSession->GetEntryL(aMsg.iId);
		CleanupStack::PushL(e);
		CMsvStore* const store = e->ReadStoreL();
		CleanupStack::PushL(store);
		CParaFormatLayer* const para = CParaFormatLayer::NewL();
		CleanupStack::PushL(para);
		CCharFormatLayer* const letters = CCharFormatLayer::NewL();
		CleanupStack::PushL(letters);
		CRichText* const body = CRichText::NewL(para, letters);
		CleanupStack::PushL(body);
		CSmsHeader* const h = CSmsHeader::NewL(aMine ? CSmsPDU::ESmsSubmit : CSmsPDU::ESmsDeliver, *body);
		CleanupStack::PushL(h);
		h->RestoreL(*store);
		if (store->HasBodyTextL())
			store->RestoreBodyTextL(*body);
		if (!aMine)
			aMsg.iNumber = h->FromAddress().Left(aMsg.iNumber.MaxLength());
		else if (h->Recipients().Count())
			aMsg.iNumber = h->Recipients()[0]->Address().Left(aMsg.iNumber.MaxLength());
		const TInt n = body->DocumentLength();
		HBufC* const text = HBufC::NewL(n);
		delete aMsg.iText;
		aMsg.iText = text;
		TPtr p(text->Des());
		body->Extract(p, 0, n);
		CleanupStack::PopAndDestroy(6, e);
		}
	// the conversations: the one with the newest message first
	void SortL()
		{
		iTalks.ResetAndDestroy();
		iMsgs.Sort(TLinearOrder<CEtMsg>(ByTime));
		for (TInt i = 0; i < iMsgs.Count(); i++)
			{
			CEtMsg* const m = iMsgs[i];
			TInt at = Find(m->iNumber);
			if (at < 0)
				{
				CEtTalk* const t = new (ELeave) CEtTalk;
				CleanupStack::PushL(t);
				t->iNumber = m->iNumber;
				iOwner.NameOf(t->iNumber, t->iName);
				iTalks.AppendL(t);
				CleanupStack::Pop(t);
				at = iTalks.Count() - 1;
				}
			iTalks[at]->iMsgs.AppendL(m);
			}
		iTalks.Sort(TLinearOrder<CEtTalk>(ByLast));
		}
	static TInt ByTime(const CEtMsg& aA, const CEtMsg& aB) { return aA.iTime < aB.iTime ? -1 : aA.iTime > aB.iTime ? 1 : aA.iId < aB.iId ? -1 : aA.iId > aB.iId; }
	static TInt ByLast(const CEtTalk& aA, const CEtTalk& aB) { return -ByTime(aA.Last(), aB.Last()); }

	MEtTalks& iOwner;
	CMsvSession* iSession = NULL;
	CPeriodic* iTimer = NULL;
	RPointerArray<CEtMsg> iMsgs;
	RPointerArray<CEtTalk> iTalks;
	TBool iReady = EFalse;
	};

#endif
