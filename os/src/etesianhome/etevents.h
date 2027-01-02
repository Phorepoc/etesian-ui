// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etevents.h -- what the Events page lists under the date, as in the Etesian launcher: Notifications (the missed calls with who called and when, the
// unread messages with sender and their whole text, the unread mail), then Calendar (what is left of today), then Feed (the unread stories of Etesian
// Feeds). Messages are never folded: what somebody
// wrote is read here, and those of one person stand together. Several calls or mails are one row with a number; a touch opens the row, another one an
// entry of it. A long press shows a cross on every row to put it away, and a touch beside the cross then asks what to do
// with the entry; Clear puts all of them away. What was put away stays unread in its own application, it is only not listed here again.
//
// The sources are the system's own: the log engine's list of missed calls, the message server, the calendar server; for the stories see etnews.h.
#ifndef ETEVENTS_H
#define ETEVENTS_H

#include <e32base.h>
#include <f32file.h>
#include <gdi.h>
#include <logcli.h>
#include <logview.h>
#include <logwrap.h>
#include <logwraplimits.h>
#include <logwrap.rsg>
#include <msvapi.h>
#include <msvids.h>
#include <msvuids.h>
#include <msvstore.h>
#include <smut.h>
#include <smuthdr.h>
#include <txtrich.h>
#include <aknutils.h>
#include <calsession.h>
#include <calinstanceview.h>
#include <calinstance.h>
#include <calentry.h>
#include <caltime.h>
#include <calcommon.h>
#include <centralrepository.h>
#include <asclisession.h>
#include <asshdalarm.h>
#include "etshapes.h"
#include "etdarkkey.h"
#define ETNEWS_HOME
#include "../etesianfeeds/etnews.h"

class CEtEvent : public CBase
	{
public:
	enum TKind { EMissed, EMessage, EMail, ECalendar, EFeed, EKinds };			// up to EMail: notifications
	CEtEvent(TKind aKind, TInt aId, const TDesC& aTitle, const TDesC& aText, TTime aTime) : iKind(aKind), iId(aId), iTime(aTime)
		{
		iTitle.Copy(aTitle.Left(iTitle.MaxLength()));
		Short(aText);
		}
	// the text in one line, for the banner and the cards
	void Short(const TDesC& aText)
		{
		iText.Copy(aText.Left(iText.MaxLength()));
		// a message's line ends are spaces here
		for (TInt i = 0; i < iText.Length(); i++)
			if (iText[i] < 0x20 || iText[i] == 0x2028 || iText[i] == 0x2029)
				iText[i] = ' ';
		}
	~CEtEvent()
		{
		delete iLines;
		delete iBody;
		}
	// the whole text in lines of this width; the lines point into it
	void Wrap(const CFont& aFont, TInt aWidth)
		{
		if (!iBody || (iLines && iLinesWidth == aWidth && iLinesFont == &aFont))
			return;
		delete iLines;
		iLines = NULL;
		iLinesWidth = aWidth;
		iLinesFont = &aFont;
		TRAPD(e, WrapL(aFont, aWidth));
		if (e != KErrNone)
			{
			delete iLines;
			iLines = NULL;
			}
		}
	TInt LineCount() const { return iLines ? Min(iLines->Count(), iKind == EFeed ? (TInt)KFeedLines : KMaxTInt) : 0; }
	TPtrC Line(TInt aAt) const
		{
		if (iKind == EFeed && aAt == KFeedLines - 1 && iLines->Count() > KFeedLines)
			return iBody->Mid((*iLines)[aAt].Ptr() - iBody->Ptr());			// all the rest: it is cut where the row ends
		const TPtrC l((*iLines)[aAt]);
		TInt n = l.Length();
		while (n > 0 && (l[n - 1] < ' ' || l[n - 1] == 0x2028 || l[n - 1] == 0x2029))
			n--;
		return l.Left(n);
		}
	enum { KFeedLines = 4 };		// of a story; a message is shown whole
	const TKind iKind;
	const TInt iId;
	TTime iTime;			// local
	TTime iUtc;				// the same moment, whatever the time zone of the day is
	TBool iAllDay = EFalse;
	TBuf<64> iTitle;
	TBuf<160> iText;
	TBuf<100> iNumber;		// a missed call's and a text message's
	HBufC* iBody = NULL;	// a message's whole text
	TBool iSms = EFalse;	// a text message: the shell's own Messages knows no other kind
	TBool iFirst = EFalse;	// from one of the favourites
	TBool iTop = EFalse;	// stands in a favourite's group
private:
	void WrapL(const CFont& aFont, TInt aWidth)
		{
		iLines = new (ELeave) CArrayFixFlat<TPtrC>(4);
		AknTextUtils::WrapToArrayL(*iBody, aWidth, aFont, *iLines);
		}
	CArrayFixFlat<TPtrC>* iLines = NULL;
	TInt iLinesWidth = 0;
	const CFont* iLinesFont = NULL;
	};

class MEtEventsOwner
	{
public:
	virtual void EventsChanged() = 0;
	virtual void EventsOpen(CEtEvent::TKind aKind, TInt aId) = 0;			// 0: several of them
	virtual TBool EventsFirst(const CEtEvent& aEvent) const = 0;		// from one of the favourites
	virtual void EventsAsk(const CEtEvent& aEvent) = 0;		// a touch on an entry in edit mode
	virtual void EventsSign(CBitmapContext& aGc, const CEtEvent& aEvent, const TRect& aR) const = 0;		// the application's icon, small
	virtual void EventsIcon(CBitmapContext& aGc, CEtEvent::TKind aKind, const TRect& aR, const CEtEvent* aOne) const = 0;		// aOne: the row is this one alone
	};

class CEtEvents : public CActive, public MMsvSessionObserver
	{
public:
	enum TFace { ETitle, EText, EMeta, EHeader, EButton, EFaces };

	static CEtEvents* NewL(MEtEventsOwner& aOwner, CEtShapes& aShapes, CEtStoryWatch& aNews)
		{
		CEtEvents* const e = new (ELeave) CEtEvents(aOwner, aShapes, aNews);
		e->Load();
		return e;
		}
	~CEtEvents()
		{
		Cancel();
		delete iLogView;
		delete iLogs;
		iItems.ResetAndDestroy();
		iFound.ResetAndDestroy();
		iRows.Close();
		iGone.Close();
		}

	// all sources again; the calls come a moment later (EventsChanged)
	void Refresh()
		{
		for (TInt i = iItems.Count() - 1; i >= 0; i--)
			if (iItems[i]->iKind != CEtEvent::EMissed)
				{
				delete iItems[i];
				iItems.Remove(i);
				}
		TRAPD(m, ReadMessagesL());
		TRAPD(c, ReadCalendarL());
		TRAPD(f, ReadNewsL());
		if (f != KErrNone && f != KErrNotFound && f != KErrPathNotFound)
			RDebug::Printf("PH: [etesianhome] news: %d", f);
		if (!IsActive())
			{
			TRAPD(l, AskCallsL());
			if (l != KErrNone)
				{
				RDebug::Printf("PH: [etesianhome] missed calls: %d", l);
				DropCalls();
				}
			}
		Build();
		RDebug::Printf("PH: [etesianhome] events: %d calls, %d messages, %d mails (%d), %d of the calendar (%d), %d stories", Of(CEtEvent::EMissed), Of(CEtEvent::EMessage), Of(CEtEvent::EMail), m,
			Of(CEtEvent::ECalendar), c, Of(CEtEvent::EFeed));
		}

	// the page's width and where the list starts in it; aUnit = 1 dp in 1/256 pixel
	void Lay(TInt aLeft, TInt aWidth, TInt aTop, TInt aUnit, const CFont* const* aFaces)
		{
		iLeft = aLeft;
		iWidth = aWidth;
		iTop = aTop;
		iUnit = aUnit;
		for (TInt i = 0; i < EFaces; i++)
			iFace[i] = aFaces[i];
		Build();
		}
	TInt Bottom() const { return iRows.Count() ? iRows[iRows.Count() - 1].iRect.iBr.iY : iTop; }
	TBool IsEmpty() const { return iItems.Count() == 0; }
	const CEtEvent* OfDay(TInt aI) const		// the calendar's, in the day's order
		{
		for (TInt i = 0; i < iItems.Count(); i++)
			if (iItems[i]->iKind == CEtEvent::ECalendar && aI-- == 0)
				return iItems[i];
		return NULL;
		}
	const CEtEvent* Feed(TInt aI) const			// the stories, the newest first
		{
		for (TInt i = 0; i < iItems.Count(); i++)
			if (iItems[i]->iKind == CEtEvent::EFeed && aI-- == 0)
				return iItems[i];
		return NULL;
		}
	TInt Count(TInt aKind) const { return Of(aKind); }
	enum { KFull = 30 };		// so many of a kind are read at most
	TInt Texts() const
		{
		TInt n = 0;
		for (TInt i = 0; i < iItems.Count(); i++)
			n += iItems[i]->iSms ? 1 : 0;
		return n;
		}
	TInt Of(TInt aKind) const
		{
		TInt n = 0;
		for (TInt i = 0; i < iItems.Count(); i++)
			n += iItems[i]->iKind == aKind;
		return n;
		}

	// the lock screen's cards: one for every kind
	TInt CardCount() const
		{
		TInt n = 0;
		for (TInt k = 0; k <= CEtEvent::EMail; k++)
			n += Of(k) > 0;
		return n;
		}
	void Card(TInt aI, TDes& aTitle, TDes& aText) const
		{
		for (TInt k = 0; k <= CEtEvent::EMail; k++)
			if (Of(k) > 0 && aI-- == 0)
				{
				TBuf<64> title;
				TBuf<160> text;
				Heading(k, title, text);
				aTitle.Copy(title.Left(aTitle.MaxLength()));
				aText.Copy(text.Left(aText.MaxLength()));
				return;
				}
		}

	TBool Asking() const { return IsActive(); }			// the calls are on their way: EventsChanged follows
	// who is a favourite is known now, or has changed
	void Again() { Build(); }
	const CEtEvent* Entry(CEtEvent::TKind aKind, TInt aId) const
		{
		for (TInt i = 0; aId && i < iItems.Count(); i++)
			if (iItems[i]->iKind == aKind && iItems[i]->iId == aId)
				return iItems[i];
		return NULL;
		}
	// what came since the last call of this. The first call only notes what is there
	TBool TakeNew(CEtEvent::TKind& aKind, TInt& aId, TDes& aTitle, TDes& aText)
		{
		TBool any = EFalse;
		TTime newest(0);
		for (TInt k = 0; k <= CEtEvent::EMail; k++)
			{
			TInt n = 0, first = -1;
			for (TInt i = 0; i < iItems.Count(); i++)
				if (iItems[i]->iKind == k && iItems[i]->iTime > iSeen[k])
					{
					if (first < 0)
						first = i;			// the newest of its kind stands first
					n++;
					}
			if (!n)
				continue;
			const CEtEvent& e = *iItems[first];
			iSeen[k] = e.iTime;
			if (!iPrimed || (any && e.iTime < newest))
				continue;
			any = ETrue;
			newest = e.iTime;
			aKind = (CEtEvent::TKind)k;
			aId = n == 1 ? e.iId : 0;
			if (n == 1)
				{
				aTitle.Copy(e.iTitle.Left(aTitle.MaxLength()));
				aText.Copy(e.iText.Left(aText.MaxLength()));
				}
			else
				{
				aTitle.Format(k == CEtEvent::EMissed ? _L("%d missed calls") : (k == CEtEvent::EMessage ? _L("%d new messages") : _L("%d new emails")), n);
				aText.Copy(e.iTitle.Left(aText.MaxLength()));
				}
			}
		iPrimed = ETrue;
		return any;
		}

	// the kind of the lock screen's card aI
	CEtEvent::TKind CardKind(TInt aI) const
		{
		for (TInt k = 0; k <= CEtEvent::EMail; k++)
			if (Of(k) > 0 && aI-- == 0)
				return (CEtEvent::TKind)k;
		return CEtEvent::EMessage;
		}
	// what comes next, for the line under the date: the alarm clock or an appointment of today, whichever is first. Empty: nothing within a day
	void Next(TDes& aText) const
		{
		aText.Zero();
		TTime now, at;
		now.HomeTime();
		TBuf<64> what;
		for (TInt i = 0; i < iItems.Count(); i++)
			if (iItems[i]->iKind == CEtEvent::ECalendar && !iItems[i]->iAllDay && iItems[i]->iTime >= now)
				{
				at = iItems[i]->iTime;			// the calendar is in the day's order
				what.Copy(iItems[i]->iTitle);
				break;
				}
		RASCliSession alarms;
		if (alarms.Connect() == KErrNone)
			{
			TAlarmId id = KNullAlarmId;
			TASShdAlarm a;
			if (alarms.GetNextDueAlarmId(id) == KErrNone && id != KNullAlarmId && alarms.GetAlarmDetails(id, a) == KErrNone && a.NextDueTime() >= now &&
				a.NextDueTime() < now + TTimeIntervalDays(1) && (!what.Length() || a.NextDueTime() < at))
				{
				at = a.NextDueTime();
				what.Copy(a.Message().Length() ? a.Message().Left(what.MaxLength()) : TPtrC(_L("Alarm")));
				}
			alarms.Close();
			}
		if (!what.Length())
			return;
		TBuf<24> when;
		TRAP_IGNORE(at.FormatL(when, _L("%J%:1%T%+B")));
		aText.Copy(when);
		aText.Append(_L("  "));
		aText.Append(what.Left(aText.MaxLength() - aText.Length()));
		}

	// the crosses take room from the text: before Draw and Tap
	void Edit(TBool aEdit)
		{
		if (!aEdit == !iEditing)
			return;
		iEditing = aEdit;
		Build();
		}
	void Draw(CBitmapContext& aGc, TInt aScroll, const TRect& aView, TBool aEdit) const
		{
		for (TInt i = 0; i < iRows.Count(); i++)
			{
			TRow r = iRows[i];
			r.iRect.Move(0, -aScroll);
			if (r.iRect.Intersects(aView))
				DrawRow(aGc, r, aEdit, aView);
			}
		}
	// the finger goes down on a button (aDown) or leaves it; ETrue: draw again
	TBool Press(const TPoint& aP, TBool aDown)
		{
		const TInt was = iDown;
		iDown = -1;
		for (TInt i = 0; aDown && i < iRows.Count(); i++)
			if (iRows[i].iType == EHead && iRows[i].iKind != CEtEvent::ECalendar && ClearRect(iRows[i].iRect).Contains(aP))
				iDown = iRows[i].iKind;
		return iDown != was;
		}
	// a touch at a point of the list; ETrue: draw again
	TBool Tap(const TPoint& aP, TBool aEdit)
		{
		for (TInt i = 0; i < iRows.Count(); i++)
			{
			const TRow& r = iRows[i];
			if (!r.iRect.Contains(aP))
				continue;
			switch (r.iType)
				{
			case EHead:
				if (r.iKind != CEtEvent::ECalendar && ClearRect(r.iRect).Contains(aP))
					{
					if (r.iKind == CEtEvent::EFeed)
						PutAway(CEtEvent::EFeed, NULL);
					else
						for (TInt k = 0; k <= CEtEvent::EMail; k++)
							PutAway(k, NULL);
					Build();
					return ETrue;
					}
				return EFalse;
			case EGroup:
				if (aEdit && aP.iX >= r.iRect.iBr.iX - Dp(38))
					PutAway(r.iKind, NULL, ETrue);
				else
					iOpen[r.iKind] = !iOpen[r.iKind];
				Build();
				return ETrue;
			default:
				if (!aEdit)
					{
					iOwner.EventsOpen((CEtEvent::TKind)r.iKind, iItems[r.iItem]->iId);
					return EFalse;
					}
				if (r.iKind == CEtEvent::ECalendar)
					return EFalse;
				if (aP.iX < r.iRect.iBr.iX - Dp(38))
					{
					iOwner.EventsAsk(*iItems[r.iItem]);
					return ETrue;
					}
				PutAway(r.iKind, iItems[r.iItem]);
				Build();
				return ETrue;
				}
			}
		return EFalse;
		}
	void Dismiss(CEtEvent::TKind aKind, TInt aId)
		{
		for (TInt i = 0; i < iItems.Count(); i++)
			if (iItems[i]->iKind == aKind && iItems[i]->iId == aId)
				{
				PutAway(aKind, iItems[i]);
				Build();
				return;
				}
		}

private:
	enum TRowType { EHead, EGroup, EItem };
	class TRow
		{
	public:
		TRowType iType;
		TInt iKind;
		TInt iItem;				// EItem: index in iItems
		TBool iNested;
		TRect iRect;
		};
	class TGone
		{
	public:
		TInt iKind;
		TInt iId;
		TInt64 iUtc;			// the message server gives the number of a deleted message again after a restart: only the time tells them apart. 0: not known (older file)
		};

	CEtEvents(MEtEventsOwner& aOwner, CEtShapes& aShapes, CEtStoryWatch& aNews) : CActive(EPriorityLow), iOwner(aOwner), iShapes(aShapes), iNews(aNews) { CActiveScheduler::Add(this); }
	void HandleSessionEventL(TMsvSessionEvent, TAny*, TAny*, TAny*) {}

	// ---- the sources
	// the text, or the other one when it is empty (no ?: with a const TDesC& and a literal: that makes a TDesC by value, without its characters)
	static const TDesC& Or(const TDesC& aText, const TDesC& aOther) { return aText.Length() ? aText : aOther; }
	CEtEvent* AddL(CEtEvent::TKind aKind, TInt aId, const TDesC& aTitle, const TDesC& aText, TTime aLocal, TBool aAllDay = EFalse)
		{
		const TTime utc(aLocal - User::UTCOffset());
		for (TInt i = 0; i < iGone.Count(); i++)
			if (iGone[i].iKind == aKind && iGone[i].iId == aId && (iGone[i].iUtc == 0 || iGone[i].iUtc == utc.Int64()))
				return NULL;
		CEtEvent* const e = new (ELeave) CEtEvent(aKind, aId, aTitle, aText, aLocal);
		e->iUtc = utc;
		e->iAllDay = aAllDay;
		// the newest first; the calendar in the day's order
		TInt at = 0;
		while (at < iItems.Count() && (iItems[at]->iKind < aKind || (iItems[at]->iKind == aKind && (aKind == CEtEvent::ECalendar ? iItems[at]->iTime <= aLocal : iItems[at]->iTime >= aLocal))))
			at++;
		const TInt r = iItems.Insert(e, at);
		if (r != KErrNone)
			{
			delete e;
			User::Leave(r);
			}
		return e;
		}
	static TTime Local(TTime aUtc) { return aUtc + User::UTCOffset(); }

	void ReadMessagesL()
		{
		CMsvSession* const s = CMsvSession::OpenSyncL(*this);
		CleanupStack::PushL(s);
		CMsvEntry* const e = CMsvEntry::NewL(*s, KMsvGlobalInBoxIndexEntryId, TMsvSelectionOrdering(KMsvNoGrouping, EMsvSortByDateReverse));
		CleanupStack::PushL(e);
		ReadFolderL(*e, CEtEvent::EMessage);
		// the mailboxes: the message types' services with their own list of mails
		e->SetEntryL(KMsvRootIndexEntryId);
		CMsvEntrySelection* const services = e->ChildrenWithTypeL(KUidMsvServiceEntry);
		CleanupStack::PushL(services);
		for (TInt i = 0; i < services->Count(); i++)
			{
			const TInt32 type = e->ChildDataL(services->At(i)).iMtm.iUid;
			if (type == 0x10001028 || type == 0x10001029)			// KUidMsgTypePOP3, KUidMsgTypeIMAP4: they hold the mails (or the folders)
				{
				CMsvEntry* const box = CMsvEntry::NewL(*s, services->At(i), TMsvSelectionOrdering(KMsvNoGrouping, EMsvSortByDateReverse));
				CleanupStack::PushL(box);
				ReadFolderL(*box, CEtEvent::EMail);
				CMsvEntrySelection* const folders = box->ChildrenWithTypeL(KUidMsvFolderEntry);
				CleanupStack::PushL(folders);
				for (TInt f = 0; f < folders->Count(); f++)
					if (box->ChildDataL(folders->At(f)).iDetails.CompareF(_L("INBOX")) == 0)
						{
						CMsvEntry* const inbox = CMsvEntry::NewL(*s, folders->At(f), TMsvSelectionOrdering(KMsvNoGrouping, EMsvSortByDateReverse));
						CleanupStack::PushL(inbox);
						ReadFolderL(*inbox, CEtEvent::EMail);
						CleanupStack::PopAndDestroy(inbox);
						}
				CleanupStack::PopAndDestroy(2, box);		// folders, box
				}
			}
		CleanupStack::PopAndDestroy(3, s);		// services, e, s
		}
	void ReadFolderL(CMsvEntry& aFolder, CEtEvent::TKind aKind)
		{
		CMsvEntrySelection* const sel = aFolder.ChildrenWithTypeL(KUidMsvMessageEntry);
		CleanupStack::PushL(sel);
		for (TInt i = 0; i < sel->Count() && Of(aKind) < KMost; i++)
			{
			const TMsvEntry t = aFolder.ChildDataL(sel->At(i));
			if (!t.Unread())
				continue;
			CEtEvent* const e = AddL(aKind, t.Id(), Or(t.iDetails, _L("Message")), t.iDescription, Local(t.iDate));
			if (!e || aKind != CEtEvent::EMessage)
				continue;
			e->iSms = t.iMtm == KUidMsgTypeSMS;
			// the index has only the beginning. A message without a text of its own (pictures) shows what the index says
			TRAPD(r, e->iBody = BodyL(aFolder.Session(), t.Id(), e->iSms, e->iNumber));
			if (r != KErrNone || !e->iBody || !e->iBody->Length())
				{
				delete e->iBody;
				e->iBody = NULL;
				e->iBody = t.iDescription.AllocL();
				}
			else
				e->Short(*e->iBody);
			}
		CleanupStack::PopAndDestroy(sel);
		}
	static HBufC* BodyL(CMsvSession& aSession, TMsvId aId, TBool aSms, TDes& aFrom)
		{
		CMsvEntry* const e = aSession.GetEntryL(aId);
		CleanupStack::PushL(e);
		CMsvStore* const store = e->ReadStoreL();
		CleanupStack::PushL(store);
		HBufC* text = NULL;
		if (store->HasBodyTextL())
			{
			CParaFormatLayer* const para = CParaFormatLayer::NewL();
			CleanupStack::PushL(para);
			CCharFormatLayer* const letters = CCharFormatLayer::NewL();
			CleanupStack::PushL(letters);
			CRichText* const body = CRichText::NewL(para, letters);
			CleanupStack::PushL(body);
			store->RestoreBodyTextL(*body);
			if (aSms)
				TRAP_IGNORE(FromL(*store, aFrom));
			const TInt n = body->DocumentLength();
			text = HBufC::NewL(n);
			TPtr p(text->Des());
			body->Extract(p, 0, n);
			// line ends after the last word are no lines
			TInt l = p.Length();
			while (l > 0 && (p[l - 1] <= ' ' || p[l - 1] == 0x2028 || p[l - 1] == 0x2029))
				l--;
			p.SetLength(l);
			CleanupStack::PopAndDestroy(3, para);
			}
		CleanupStack::PopAndDestroy(2, e);
		return text;
		}

	static void FromL(CMsvStore& aStore, TDes& aFrom)
		{
		CParaFormatLayer* const para = CParaFormatLayer::NewL();
		CleanupStack::PushL(para);
		CCharFormatLayer* const letters = CCharFormatLayer::NewL();
		CleanupStack::PushL(letters);
		CRichText* const body = CRichText::NewL(para, letters);		// the header reads its text into this
		CleanupStack::PushL(body);
		CSmsHeader* const h = CSmsHeader::NewL(CSmsPDU::ESmsDeliver, *body);
		CleanupStack::PushL(h);
		h->RestoreL(aStore);
		aFrom = h->FromAddress().Left(aFrom.MaxLength());
		CleanupStack::PopAndDestroy(4, para);
		}

	void ReadNewsL()
		{
		CArrayFixFlat<TEtNews>* const all = new (ELeave) CArrayFixFlat<TEtNews>(8);
		CleanupStack::PushL(all);
		iNews.ReadL(*all);
		for (TInt i = 0; i < all->Count(); i++)
			{
			const TEtNews& n = (*all)[i];
			CEtEvent* const e = AddL(CEtEvent::EFeed, (TInt)n.iKey, n.iFeed, n.iText, Local(n.iTime));
			if (e)
				e->iBody = n.iText.AllocL();
			}
		CleanupStack::PopAndDestroy(all);
		}
	void ReadCalendarL()
		{
		CCalSession* const s = CCalSession::NewL();
		CleanupStack::PushL(s);
		s->OpenL(KNullDesC);
		CCalInstanceView* const v = CCalInstanceView::NewL(*s);
		CleanupStack::PushL(v);
		TTime now;
		now.HomeTime();
		TDateTime d = now.DateTime();
		d.SetHour(23);
		d.SetMinute(59);
		d.SetSecond(59);
		TDateTime d0 = d;
		d0.SetHour(0);
		d0.SetMinute(0);
		d0.SetSecond(0);
		d0.SetMicroSecond(0);
		TCalTime from, to;
		from.SetTimeLocalL(TTime(d0));		// the whole day: an entry for all of it begins at midnight; what is over is left out below
		to.SetTimeLocalL(TTime(d));
		RPointerArray<CCalInstance> list;
		CleanupStack::PushL(TCleanupItem(CloseList, &list));
		v->FindInstanceL(list, CalCommon::EIncludeAppts | CalCommon::EIncludeReminder | CalCommon::EIncludeEvents | CalCommon::EIncludeAnnivs, CalCommon::TCalTimeRange(from, to));
		for (TInt i = 0; i < list.Count() && i < KMost; i++)
			{
			const CCalEntry& e = list[i]->Entry();
			const CCalEntry::TType type = e.EntryTypeL();
			const TBool allDay = type == CCalEntry::EEvent || type == CCalEntry::EAnniv;
			if (allDay || Max(list[i]->StartTimeL().TimeLocalL(), list[i]->EndTimeL().TimeLocalL()) >= now)
				AddL(CEtEvent::ECalendar, e.LocalUidL(), Or(e.SummaryL(), _L("Calendar entry")), e.LocationL(), list[i]->StartTimeL().TimeLocalL(), allDay);
			}
		CleanupStack::PopAndDestroy(3, s);		// list, v, s
		}
	static void CloseList(TAny* aList) { static_cast<RPointerArray<CCalInstance>*>(aList)->ResetAndDestroy(); }

	// the missed calls the user has not looked at: their number is the log application's own setting, who called and when is in the log
	void AskCallsL()
		{
		iNew = 0;
		CRepository* const repo = CRepository::NewL(TUid::Uid(0x101F874E));		// KCRUidLogs
		const TInt asked = repo->Get(6, iNew);			// KLogsNewMissedCalls
		delete repo;
		RDebug::Printf("PH: [etesianhome] missed calls: %d new (%d)", iNew, asked);
		iFound.ResetAndDestroy();
		if (iNew <= 0)
			{
			DropCalls();
			return;
			}
		if (!iLogs)
			{
			iLogs = CLogClient::NewL(iFs());
			}
		delete iLogView;
		iLogView = NULL;
		iLogView = CLogViewEvent::NewL(*iLogs);
		// every missed call by itself, the newest first (the engine's list of recent ones folds those of one number)
		CLogFilter* const f = CLogFilter::NewL();
		CleanupStack::PushL(f);
		TBuf<KLogMaxDirectionLength> missed;
		User::LeaveIfError(iLogs->GetString(missed, R_LOG_DIR_MISSED));
		f->SetEventType(KLogCallEventTypeUid);
		f->SetDirection(missed);
		const TBool some = iLogView->SetFilterL(*f, iStatus);
		CleanupStack::PopAndDestroy(f);
		if (some)
			SetActive();
		else
			DropCalls();
		}
	static RFs& iFs() { return CCoeEnv::Static()->FsSession(); }
	void DropCalls()
		{
		for (TInt i = iItems.Count() - 1; i >= 0; i--)
			if (iItems[i]->iKind == CEtEvent::EMissed)
				{
				delete iItems[i];
				iItems.Remove(i);
				}
		}
	void RunL()
		{
		if (iStatus.Int() != KErrNone)
			RDebug::Printf("PH: [etesianhome] missed calls: the log answers %d", iStatus.Int());
		if (iStatus.Int() == KErrNone && iFound.Count() < Min(iNew, (TInt)KMost))
			{
			const CLogEvent& e = iLogView->Event();
			TTime t = Local(e.Time());
			CEtEvent* const c = AddL(CEtEvent::EMissed, e.Id(), Or(e.RemoteParty(), Or(e.Number(), _L("Private number"))), _L("Missed call"), t);
			if (c)
				{
				c->iNumber = e.Number().Left(c->iNumber.MaxLength());
				// the calls shown so far stay until all of them have been read again
				iItems.Remove(iItems.Find(c));
				if (iFound.Append(c) != KErrNone)
					delete c;
				}
			if (iLogView->NextL(iStatus))
				{
				SetActive();
				return;
				}
			}
		DropCalls();
		for (TInt i = 0; i < iFound.Count(); i++)
			if (Gone(*iFound[i]) || iItems.Insert(iFound[i], i) != KErrNone)		// the calls come first
				{
				delete iFound[i];
				iFound.Remove(i--);
				}
		iFound.Reset();
		Build();
		iOwner.EventsChanged();
		}
	TBool Gone(const CEtEvent& aE) const
		{
		for (TInt i = 0; i < iGone.Count(); i++)
			if (iGone[i].iKind == aE.iKind && iGone[i].iId == aE.iId && (iGone[i].iUtc == 0 || iGone[i].iUtc == aE.iUtc.Int64()))
				return ETrue;
		return EFalse;
		}
	TInt RunError(TInt aError)
		{
		RDebug::Printf("PH: [etesianhome] missed calls: %d", aError);
		iFound.ResetAndDestroy();
		DropCalls();
		Build();
		iOwner.EventsChanged();
		return KErrNone;
		}
	void DoCancel()
		{
		if (iLogView)
			iLogView->Cancel();
		}

	// ---- put away
	void PutAway(TInt aKind, const CEtEvent* aOne, TBool aRest = EFalse)
		{
		for (TInt i = iItems.Count() - 1; i >= 0; i--)
			if (iItems[i]->iKind == aKind && (!aOne || iItems[i] == aOne) && !(aRest && iItems[i]->iTop))
				{
				TGone g;
				g.iKind = aKind;
				g.iId = iItems[i]->iId;
				g.iUtc = iItems[i]->iUtc.Int64();
				if (iGone.Count() >= KRemembered)
					iGone.Remove(0);
				iGone.Append(g);
				delete iItems[i];
				iItems.Remove(i);
				}
		Save();
		}
	void Name(TFileName& aName, const TDesC& aFile) const
		{
		iFs().PrivatePath(aName);
		aName.Insert(0, _L("C:"));
		aName.Append(aFile);
		}
	void Load()
		{
		TFileName n;
		Name(n, _L("eventsgone.dat"));
		RFile f;
		TInt size = sizeof(TGone);
		if (f.Open(iFs(), n, EFileRead) != KErrNone)
			{
			// up to 0.7.0: the kind and the number alone
			Name(n, _L("events.dat"));
			if (f.Open(iFs(), n, EFileRead) != KErrNone)
				return;
			size = 2 * sizeof(TInt);
			}
		TGone g;
		TPtr8 p((TUint8*)&g, sizeof(TGone));
		for (;;)
			{
			g.iUtc = 0;
			if (iGone.Count() >= KRemembered || f.Read(p, size) != KErrNone || p.Length() != size)
				break;
			iGone.Append(g);
			}
		f.Close();
		}
	void Save()
		{
		TFileName n;
		Name(n, _L("events.dat"));
		iFs().Delete(n);
		Name(n, _L("eventsgone.dat"));
		iFs().MkDirAll(n);
		RFile f;
		if (f.Replace(iFs(), n, EFileWrite) != KErrNone)
			return;
		for (TInt i = 0; i < iGone.Count(); i++)
			f.Write(TPckgC<TGone>(iGone[i]));
		f.Close();
		}

	// ---- the rows
	TInt Dp(TInt aDp) const { return (aDp * iUnit + 128) >> 8; }
	void Push(TRowType aType, TInt aKind, TInt aItem, TBool aNested, TInt aHeight)
		{
		TRow r;
		r.iType = aType;
		r.iKind = aKind;
		r.iItem = aItem;
		r.iNested = aNested;
		r.iRect = TRect(TPoint(iLeft, Bottom()), TSize(iWidth, aHeight));
		iRows.Append(r);
		}
	void Build()
		{
		iRows.Reset();
		if (!iWidth)
			return;
		const TInt head = Dp(36);
		TBool any = BuildPeople(head);
		for (TInt k = 0; k < CEtEvent::EKinds; k++)
			{
			const TInt n = Rest(k);
			if (!n)
				continue;
			if (k > CEtEvent::EMail || !any)
				Push(EHead, k, -1, EFalse, head);
			any = ETrue;
			if (k == CEtEvent::EMessage)
				{
				BuildMessages();
				continue;
				}
			const TBool group = n > 1 && k <= CEtEvent::EMail;
			if (group)
				Push(EGroup, k, -1, EFalse, Dp(62));
			if (group && !iOpen[k])
				continue;
			for (TInt i = 0; i < iItems.Count(); i++)
				if (iItems[i]->iKind == k && !iItems[i]->iTop)
					PushItem(i, group);
			}
		}
	TInt Rest(TInt aKind) const		// of a kind, without those that stand with a favourite
		{
		TInt n = 0;
		for (TInt i = 0; i < iItems.Count(); i++)
			n += iItems[i]->iKind == aKind && !iItems[i]->iTop;
		return n;
		}
	void PushItem(TInt aItem, TBool aNested)
		{
		CEtEvent& e = *iItems[aItem];
		TInt h = Dp(aNested ? 52 : 62);
		if (e.iKind == CEtEvent::ECalendar)
			h = Dp(34);
		else if (e.iKind == CEtEvent::EMessage || e.iKind == CEtEvent::EFeed)
			{
			e.Wrap(*iFace[EText], iWidth - TextLeft(EFalse) - (iEditing ? Dp(38) : 0));
			h += Max(0, e.LineCount() - 1) * iFace[EText]->HeightInPixels();
			}
		else if (Lines(e, aNested) > 1)
			h += iFace[EText]->HeightInPixels();
		Push(EItem, e.iKind, aItem, aNested, h);
		}
	// the favourites of the phonebook first, each of them once: everything that came from this person, whatever the application, the newest on top.
	// A mail has no number: it belongs to the person whose name it carries. ETrue: there was one, and the list has its heading
	TBool BuildPeople(TInt aHead)
		{
		for (TInt i = 0; i < iItems.Count(); i++)
			{
			CEtEvent& e = *iItems[i];
			e.iTop = EFalse;
			e.iFirst = e.iKind <= CEtEvent::EMail && iOwner.EventsFirst(e);
			}
		for (TBool any = EFalse;; any = ETrue)
			{
			const TInt one = Newest(NULL);
			if (one < 0)
				return any;
			if (!any)
				Push(EHead, iItems[one]->iKind, -1, EFalse, aHead);
			for (TInt i = one; i >= 0; i = Newest(iItems[one]))
				{
				iItems[i]->iTop = ETrue;
				PushItem(i, i != one);
				}
			}
		}
	// the newest entry that stands nowhere yet: of a favourite, or of the person of aOf
	TInt Newest(const CEtEvent* aOf) const
		{
		TInt at = -1;
		for (TInt i = 0; i < iItems.Count(); i++)
			{
			const CEtEvent& e = *iItems[i];
			if (e.iKind > CEtEvent::EMail || e.iTop || (at >= 0 && e.iTime <= iItems[at]->iTime))
				continue;
			if (aOf ? e.iTitle.CompareF(aOf->iTitle) == 0 || (e.iNumber.Length() && e.iNumber == aOf->iNumber) : e.iFirst)
				at = i;
			}
		return at;
		}
	// every message with all its lines; whoever wrote last stands first, the others of that person right below
	void BuildMessages()
		{
		for (TInt i = 0; i < iItems.Count(); i++)
			{
			if (iItems[i]->iKind != CEtEvent::EMessage || iItems[i]->iTop)
				continue;
			TInt before = i - 1;
			while (before >= 0 && !(iItems[before]->iKind == CEtEvent::EMessage && !iItems[before]->iTop && iItems[before]->iTitle == iItems[i]->iTitle))
				before--;
			if (before >= 0)
				continue;				// stands with the first one of this person
			for (TInt j = i; j < iItems.Count(); j++)
				if (iItems[j]->iKind == CEtEvent::EMessage && !iItems[j]->iTop && (j == i || iItems[j]->iTitle == iItems[i]->iTitle))
					PushItem(j, j != i);
			}
		}
	TInt TextLeft(TBool) const { return Dp(44) + Dp(12); }
	TInt Lines(const CEtEvent& aE, TBool aNested) const
		{
		return iFace[EText]->TextWidthInPixels(aE.iText) > iWidth - TextLeft(aNested) ? 2 : 1;
		}
	// "2 missed calls" and who they are from
	void Heading(TInt aKind, TDes& aTitle, TDes& aText, TBool aRest = EFalse) const
		{
		const TInt n = aRest ? Rest(aKind) : Of(aKind);
		aTitle.Zero();
		aText.Zero();
		TInt first = -1;
		for (TInt i = 0; i < iItems.Count(); i++)
			if (iItems[i]->iKind == aKind && !(aRest && iItems[i]->iTop))
				{
				if (first < 0)
					first = i;
				if (aText.Find(iItems[i]->iTitle) >= 0 || aText.Length() + iItems[i]->iTitle.Length() + 2 > aText.MaxLength())
					continue;
				if (aText.Length())
					aText.Append(_L(", "));
				aText.Append(iItems[i]->iTitle);
				}
		if (n == 1)
			{
			aTitle.Copy(iItems[first]->iTitle);
			aText.Copy(iItems[first]->iText);
			return;
			}
		aTitle.Format(aKind == CEtEvent::EMissed ? _L("%d missed calls") : (aKind == CEtEvent::EMessage ? _L("%d new messages") : _L("%d new emails")), n);
		}

	// ---- drawing
	static TInt Base(const CFont& aFont, TInt aHeight) { return (aHeight + aFont.AscentInPixels() - aFont.DescentInPixels()) / 2; }
	static void Text(CBitmapContext& aGc, const CFont& aFont, const TDesC& aText, const TRect& aR, TRgb aColour, CGraphicsContext::TTextAlign aAlign = CGraphicsContext::ELeft)
		{
		TBuf<170> t(aText.Left(168));
		if (aFont.TextWidthInPixels(t) > aR.Width())
			{
			while (t.Length() > 1 && aFont.TextWidthInPixels(t) + aFont.CharWidthInPixels(0x2026) > aR.Width())
				t.SetLength(t.Length() - 1);
			t.TrimRight();
			t.Append(TChar(0x2026));
			}
		aGc.UseFont(&aFont);
		aGc.SetBrushStyle(CGraphicsContext::ENullBrush);
		aGc.SetPenStyle(CGraphicsContext::ESolidPen);
		aGc.SetPenColor(aColour);
		EtDrawText(aGc, aFont, t, aR, Base(aFont, aR.Height()), aAlign);
		aGc.DiscardFont();
		aGc.SetPenStyle(CGraphicsContext::ENullPen);
		}
	TRect ClearRect(const TRect& aHead) const
		{
		const TInt w = iFace[EButton]->TextWidthInPixels(_L("Clear")) + 2 * Dp(12), h = Dp(30);
		return TRect(TPoint(aHead.iBr.iX - w, aHead.iTl.iY + (aHead.Height() - h) / 2), TSize(w, h));
		}
	void When(const CEtEvent& aE, TDes& aText) const
		{
		TTime now;
		now.HomeTime();
		const TDateTime a = now.DateTime(), b = aE.iTime.DateTime();
		const TBool today = a.Day() == b.Day() && a.Month() == b.Month() && a.Year() == b.Year();
		TRAP_IGNORE(aE.iTime.FormatL(aText, today ? _L("%J%:1%T%+B") : _L("%D%M%/0%1%/1%2")));
		}
	void Cross(CBitmapContext& aGc, const TRect& aRow) const
		{
		const TInt s = Dp(28), m = Dp(9);
		const TRect x(TPoint(aRow.iBr.iX - s, aRow.iTl.iY + (aRow.Height() - s) / 2), TSize(s, s));
		iShapes.Squircle(aGc, x, 0, TRgb(0xDA, 0x20, 0x1E));
		iShapes.Line(aGc, TPoint(x.iTl.iX + m, x.iTl.iY + m), TPoint(x.iBr.iX - m, x.iBr.iY - m), Dp(2), TRgb(0xFF, 0xFF, 0xFF));
		iShapes.Line(aGc, TPoint(x.iBr.iX - m, x.iTl.iY + m), TPoint(x.iTl.iX + m, x.iBr.iY - m), Dp(2), TRgb(0xFF, 0xFF, 0xFF));
		}
	void DrawRow(CBitmapContext& aGc, const TRow& aRow, TBool aEdit, const TRect& aView) const
		{
		const TRgb white(0xFF, 0xFF, 0xFF), grey(0xC8, 0xC8, 0xC8), accent(0x45, 0x91, 0xFF);
		TRect r = aRow.iRect;
		if (aRow.iType == EHead)
			{
			// label, a thin line to the right edge or to the button
			const TPtrC name(aRow.iKind == CEtEvent::ECalendar ? _L("Calendar") : aRow.iKind == CEtEvent::EFeed ? _L("Feed") : _L("Notifications"));
			Text(aGc, *iFace[EHeader], name, r, grey);
			TInt right = r.iBr.iX;
			if (aRow.iKind != CEtEvent::ECalendar)
				{
				const TRect c = ClearRect(r);
				const TBool down = iDown == aRow.iKind;
				iKey.Draw(aGc, c, down);
				Text(aGc, *iFace[EButton], _L("Clear"), c, TEtDarkKey::Label(down), CGraphicsContext::ECenter);
				right = c.iTl.iX - Dp(10);
				}
			const TInt left = r.iTl.iX + iFace[EHeader]->TextWidthInPixels(name) + Dp(10), y = r.iTl.iY + r.Height() / 2;
			aGc.SetBrushStyle(CGraphicsContext::ESolidBrush);
			aGc.SetBrushColor(TRgb(0x39, 0x38, 0x39));
			aGc.DrawRect(TRect(left, y, right, y + Max(1, Dp(1))));
			return;
			}
		if (aRow.iKind == CEtEvent::ECalendar)
			{
			const CEtEvent& e = *iItems[aRow.iItem];
			TBuf<24> when;
			if (e.iAllDay)
				when.Copy(_L("All day"));
			else
				When(e, when);
			Text(aGc, *iFace[EHeader], when, TRect(r.iTl, TSize(Dp(64), r.Height())), accent);
			Text(aGc, *iFace[EText], e.iTitle, TRect(r.iTl.iX + Dp(68), r.iTl.iY, r.iBr.iX, r.iBr.iY), white);
			return;
			}
		if (aEdit)
			{
			Cross(aGc, r);
			r.iBr.iX -= Dp(38);
			}
		const TInt icon = Dp(44), left = r.iTl.iX + TextLeft(aRow.iNested);
		if (!aRow.iNested)
			iOwner.EventsIcon(aGc, (CEtEvent::TKind)aRow.iKind, TRect(TPoint(r.iTl.iX, r.iTl.iY + Dp(9)), TSize(icon, icon)), aRow.iType == EItem ? iItems[aRow.iItem] : NULL);
		TBuf<64> title;
		TBuf<160> text;
		TBuf<24> meta;
		if (aRow.iType == EGroup)
			{
			Heading(aRow.iKind, title, text, ETrue);
			meta.Num(Rest(aRow.iKind));
			}
		else
			{
			title.Copy(iItems[aRow.iItem]->iTitle);
			text.Copy(iItems[aRow.iItem]->iText);
			When(*iItems[aRow.iItem], meta);
			}
		const TInt ht = iFace[ETitle]->HeightInPixels(), hx = iFace[EText]->HeightInPixels();
		const TInt mw = iFace[EMeta]->TextWidthInPixels(meta);
		TInt y = r.iTl.iY + Dp(aRow.iNested ? 6 : 10);
		const TBool top = aRow.iType == EItem && iItems[aRow.iItem]->iTop;
		if (top && aRow.iNested)			// which application this one of the person came from
			iOwner.EventsSign(aGc, *iItems[aRow.iItem], TRect(TPoint(r.iTl.iX + icon - Dp(20), y + (ht - Dp(20)) / 2), TSize(Dp(20), Dp(20))));
		if (aRow.iType == EGroup)
			{
			const TInt h = Dp(20), w = Max(Dp(24), mw + 2 * Dp(7));
			const TRect b(TPoint(r.iBr.iX - w, y + (ht - h) / 2), TSize(w, h));
			iShapes.Ends(aGc, b, h / 2, 0, accent);
			Text(aGc, *iFace[EHeader], meta, b, white, CGraphicsContext::ECenter);
			Text(aGc, *iFace[ETitle], title, TRect(left, y, b.iTl.iX - Dp(6), y + ht), white);
			}
		else
			{
			Text(aGc, *iFace[EMeta], meta, TRect(r.iBr.iX - mw - 2, y, r.iBr.iX, y + ht), grey, CGraphicsContext::ERight);
			const TInt star = top && !aRow.iNested ? Dp(16) : 0;
			const TInt right = r.iBr.iX - mw - Dp(8) - (star ? star + Dp(6) : 0);
			Text(aGc, *iFace[ETitle], title, TRect(left, y, right, y + ht), white);
			if (star)
				iShapes.Star(aGc, TRect(TPoint(Min(left + iFace[ETitle]->TextWidthInPixels(title), right) + Dp(6), y + (ht - star) / 2), TSize(star, star)), 0, TRgb(0xF2, 0xB1, 0x11));
			}
		y += ht + Dp(2);
		if (aRow.iType == EItem && iItems[aRow.iItem]->LineCount())
			{
			const CEtEvent& e = *iItems[aRow.iItem];
			for (TInt i = 0; i < e.LineCount(); i++, y += hx)
				if (y + hx > aView.iTl.iY && y < aView.iBr.iY)
					Text(aGc, *iFace[EText], e.Line(i), TRect(left, y, r.iBr.iX, y + hx), grey);
			return;
			}
		if (aRow.iType == EItem && Lines(*iItems[aRow.iItem], aRow.iNested) > 1)
			{
			// two lines, broken at a space
			TInt n = iFace[EText]->TextCount(text, r.iBr.iX - left);
			TInt at = n;
			while (at > 0 && at < text.Length() && text[at] != ' ')
				at--;
			if (at > 0)
				n = at;
			Text(aGc, *iFace[EText], text.Left(n), TRect(left, y, r.iBr.iX, y + hx), grey);
			y += hx;
			text.Delete(0, n);
			text.TrimLeft();
			}
		Text(aGc, *iFace[EText], text, TRect(left, y, r.iBr.iX, y + hx), grey);
		}

	enum { KMost = KFull, KRemembered = 1000 };
	TTime iSeen[CEtEvent::EMail + 1];		// the newest of each kind that was told
	TBool iPrimed = EFalse;
	MEtEventsOwner& iOwner;
	CEtShapes& iShapes;
	CEtStoryWatch& iNews;
	RPointerArray<CEtEvent> iFound;		// the missed calls that are being read again
	RPointerArray<CEtEvent> iItems;
	RArray<TRow> iRows;
	RArray<TGone> iGone;
	TBool iOpen[CEtEvent::EKinds] = {};
	TBool iEditing = EFalse;
	TInt iLeft = 0, iWidth = 0, iTop = 0, iUnit = 256, iNew = 0;
	const CFont* iFace[EFaces] = {};
	TEtDarkKey iKey;								// the button of a head line
	TInt iDown = -1;								// the kind of the head line with the finger on its button
	CLogClient* iLogs = NULL;
	CLogViewEvent* iLogView = NULL;
	};

#endif
