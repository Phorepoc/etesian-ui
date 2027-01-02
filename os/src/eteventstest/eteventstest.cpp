// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// eteventstest -- test utility, not in the package: fills what the Events page lists. Three missed calls (two of them of one caller), two unread text
// messages, one of them long, and three calendar entries of today, one for the whole day. "eteventstest clear" sets the number of missed calls to 0. "new N" sets
// it to N; "logadd", "log" and "logclear" store one missed call, list what the event log finds with each filter, and empty the event log.
// "miss NUMBER NAME" stores one missed call of that person.
// "undo" removes what the run without an argument stored, and nothing else. An argument that is not known stores nothing.
#include <e32base.h>
#include <e32debug.h>
#include <f32file.h>
#include <logcli.h>
#include <logview.h>
#include <logwrap.h>
#include <logwraplimits.h>
#include <logwrap.rsg>
#include <msvapi.h>
#include <msvstore.h>
#include <txtrich.h>
#include <msvids.h>
#include <msvuids.h>
#include <calsession.h>
#include <calentryview.h>
#include <calinstance.h>
#include <calinstanceview.h>
#include <calentry.h>
#include <caltime.h>
#include <cntdb.h>
#include <cntitem.h>
#include <cntfield.h>
#include <cntfldst.h>
#include <centralrepository.h>
#include <apgcli.h>
#include <apgwgnam.h>
#include <w32std.h>
#include <starterclient.h>
#include "../phedevmenu/pheshelltheme.h"

const TUid KLogsRepository = { 0x101F874E };
const TUint32 KNewMissedCalls = 6;
const TUid KTextMessageType = { 0x1000102C };

// runs the scheduler until one request is done
class CWaitFor : public CActive
	{
public:
	CWaitFor() : CActive(EPriorityStandard) { CActiveScheduler::Add(this); }
	~CWaitFor() { Cancel(); }
	void WaitL()
		{
		SetActive();
		CActiveScheduler::Start();
		User::LeaveIfError(iStatus.Int());
		}
private:
	void RunL() { CActiveScheduler::Stop(); }
	void DoCancel() {}
	};

class CSilent : public CBase, public MMsvSessionObserver
	{
public:
	void HandleSessionEventL(TMsvSessionEvent, TAny*, TAny*, TAny*) {}
	};

static void CallL(CLogClient& aLogs, const TDesC& aWho, const TDesC& aNumber)
	{
	CLogEvent* const e = CLogEvent::NewL();
	CleanupStack::PushL(e);
	TBuf<KLogMaxDirectionLength> missed;
	User::LeaveIfError(aLogs.GetString(missed, R_LOG_DIR_MISSED));
	e->SetEventType(KLogCallEventTypeUid);
	e->SetDirection(missed);
	e->SetRemoteParty(aWho);
	e->SetNumber(aNumber);
	CWaitFor* const w = new (ELeave) CWaitFor;
	CleanupStack::PushL(w);
	aLogs.AddEvent(*e, w->iStatus);
	w->WaitL();
	CleanupStack::PopAndDestroy(2, e);
	}

static void CallsL(RFs& aFs, TInt aNew)
	{
	CRepository* const repo = CRepository::NewLC(KLogsRepository);
	User::LeaveIfError(repo->Set(KNewMissedCalls, aNew));
	CleanupStack::PopAndDestroy(repo);
	if (!aNew)
		return;
	CLogClient* const logs = CLogClient::NewL(aFs);
	CleanupStack::PushL(logs);
	CallL(*logs, _L("Anna Example"), _L("+495550101"));
	CallL(*logs, _L("Anna Example"), _L("+495550101"));
	CallL(*logs, _L(""), _L("+495550199"));
	CleanupStack::PopAndDestroy(logs);
	}

static void MessageL(CMsvEntry& aInbox, const TDesC& aFrom, const TDesC& aText)
	{
	TMsvEntry e;
	e.iType = KUidMsvMessageEntry;
	e.iMtm = KTextMessageType;
	e.iServiceId = KMsvLocalServiceIndexEntryId;
	e.iDate.UniversalTime();
	e.SetUnread(ETrue);
	e.SetVisible(ETrue);
	e.iDetails.Set(aFrom);
	// as the system does: the index has the beginning, the message's store the whole text
	e.iDescription.Set(aText.Left(40));
	aInbox.CreateL(e);
	CMsvEntry* const m = aInbox.Session().GetEntryL(e.Id());
	CleanupStack::PushL(m);
	CMsvStore* const store = m->EditStoreL();
	CleanupStack::PushL(store);
	CParaFormatLayer* const para = CParaFormatLayer::NewL();
	CleanupStack::PushL(para);
	CCharFormatLayer* const letters = CCharFormatLayer::NewL();
	CleanupStack::PushL(letters);
	CRichText* const body = CRichText::NewL(para, letters);
	CleanupStack::PushL(body);
	body->InsertL(0, aText);
	store->StoreBodyTextL(*body);
	store->CommitL();
	CleanupStack::PopAndDestroy(5, m);
	}

static void MessagesL()
	{
	CSilent* const o = new (ELeave) CSilent;
	CleanupStack::PushL(o);
	CMsvSession* const s = CMsvSession::OpenSyncL(*o);
	CleanupStack::PushL(s);
	CMsvEntry* const inbox = CMsvEntry::NewL(*s, KMsvGlobalInBoxIndexEntryId, TMsvSelectionOrdering());
	CleanupStack::PushL(inbox);
	MessageL(*inbox, _L("Bert Example"), _L("See you at eight"));
	MessageL(*inbox, _L("Clara Example"), _L("The train is late again, so I will be there half an hour after we said. Please keep a seat for me near the window, "
		"and order something warm if you like; the soup of the day was good last time.\x2029If it gets later than nine I will call you. Clara"));
	MessageL(*inbox, _L("Bert Example"), _L("Second thought: half past eight is better, the office closes late today and I still have to bring the parcel to the post."));
	CleanupStack::PopAndDestroy(3, o);
	}

static void EntryL(CCalEntryView& aView, CCalEntry::TType aType, const TDesC& aWhat, const TDesC& aWhere, TTime aFrom, TTime aTo)
	{
	TBuf8<40> id;
	TTime now;
	now.UniversalTime();
	id.Num(now.Int64());
	HBufC8* const uid = id.AllocLC();
	CCalEntry* const e = CCalEntry::NewL(aType, uid, CCalEntry::EMethodNone, 0);
	CleanupStack::Pop(uid);
	CleanupStack::PushL(e);
	TCalTime from, to;
	from.SetTimeLocalL(aFrom);
	to.SetTimeLocalL(aTo);
	e->SetStartAndEndTimeL(from, to);
	e->SetSummaryL(aWhat);
	e->SetLocationL(aWhere);
	RPointerArray<CCalEntry> list;
	CleanupClosePushL(list);
	list.AppendL(e);
	TInt done = 0;
	aView.StoreL(list, done);
	RDebug::Printf("PH: [eteventstest] calendar entry stored: %d", done);
	CleanupStack::PopAndDestroy(2, e);		// list, e
	}

static void CalendarL()
	{
	CCalSession* const s = CCalSession::NewL();
	CleanupStack::PushL(s);
	TRAPD(r, s->OpenL(KNullDesC));
	if (r == KErrNotFound)
		{
		s->CreateCalFileL(s->DefaultFileNameL());
		s->OpenL(KNullDesC);
		}
	else
		User::LeaveIfError(r);
	CCalEntryView* const v = CCalEntryView::NewL(*s);
	CleanupStack::PushL(v);
	TTime now;
	now.HomeTime();
	TDateTime d = now.DateTime();
	d.SetHour(0);
	d.SetMinute(0);
	d.SetSecond(0);
	d.SetMicroSecond(0);
	const TTime day(d);
	EntryL(*v, CCalEntry::EEvent, _L("Holiday"), _L(""), day, day);
	EntryL(*v, CCalEntry::EAppt, _L("Dentist"), _L("Main street 4"), day + TTimeIntervalMinutes(22 * 60 + 30), day + TTimeIntervalMinutes(23 * 60));
	EntryL(*v, CCalEntry::EAppt, _L("Call the workshop about the bicycle and its new wheel"), _L(""), day + TTimeIntervalMinutes(23 * 60 + 15), day + TTimeIntervalMinutes(23 * 60 + 30));
	CleanupStack::PopAndDestroy(2, s);
	}

// windows drawn once, off the display, and then moved onto it: the drawing has to come with them
static void SlideL()
	{
	RWsSession ws;
	User::LeaveIfError(ws.Connect());
	CWsScreenDevice* const dev = new (ELeave) CWsScreenDevice(ws);
	User::LeaveIfError(dev->Construct());
	RWindowGroup group(ws);
	User::LeaveIfError(group.Construct(1, EFalse));
	group.EnableReceiptOfFocus(EFalse);
	group.SetOrdinalPosition(0, 1600);
	CWindowGc* gc = NULL;
	User::LeaveIfError(dev->CreateContext(gc));
	enum { KHeight = 60 };
	const TInt from[3] = { -KHeight, 1 - KHeight, 0 };
	const TRgb colour[3] = { TRgb(255, 0, 0), TRgb(0, 255, 0), TRgb(0, 0, 255) };
	RWindow win[3];
	const TInt w = dev->SizeInPixels().iWidth / 3;
	for (TInt i = 0; i < 3; i++)
		{
		win[i] = RWindow(ws);
		User::LeaveIfError(win[i].Construct(group, i + 2));
		win[i].SetExtent(TPoint(i * w, from[i]), TSize(w, KHeight));
		win[i].Activate();
		gc->Activate(win[i]);
		win[i].Invalidate();
		win[i].BeginRedraw();
		gc->SetPenStyle(CGraphicsContext::ENullPen);
		gc->SetBrushStyle(CGraphicsContext::ESolidBrush);
		gc->SetBrushColor(colour[i]);
		gc->DrawRect(TRect(0, 0, w, KHeight));
		gc->SetBrushColor(TRgb(255, 255, 255));
		gc->DrawRect(TRect(20, 20, w - 20, 30));
		win[i].EndRedraw();
		gc->Deactivate();
		}
	ws.Flush();
	User::After(300000);
	for (TInt y = -KHeight; y <= 0; y += 6)
		{
		for (TInt i = 0; i < 2; i++)
			win[i].SetPosition(TPoint(i * w, y));
		ws.Flush();
		User::After(20000);
		}
	RDebug::Printf("PH: [eteventstest] slide: in place");
	User::After(6000000);
	for (TInt i = 0; i < 3; i++)
		win[i].Close();
	delete gc;
	group.Close();
	delete dev;
	ws.Close();
	RDebug::Printf("PH: [eteventstest] slide: over");
	}

// the shell aName from the next start on, which follows at once (the developer settings' keys 10 to 12: name, tries, note)
static void ShellL(const TDesC& aName)
	{
	CRepository* const repo = CRepository::NewLC(TUid::Uid(0xE7015A01));
	TInt r = repo->Set(10, aName);
	if (r == KErrNotFound)
		r = repo->Create(10, aName);
	repo->Set(11, 0);
	repo->Set(12, KNullDesC);
	CleanupStack::PopAndDestroy(repo);
	if (aName == _L("etesian"))
		{
		TRAPD(te, PheThemeEnterShellL(_L("Etesian")));
		RDebug::Printf("PH: [eteventstest] theme: %d", te);
		}
	RDebug::Printf("PH: [eteventstest] shell chosen: %d", r);
	User::After(1000000);
	RStarterSession starter;
	User::LeaveIfError(starter.Connect());
	starter.Reset(RStarterSession::ELanguageSwitchReset);
	starter.Close();
	}

// people for the Contacts application: written with the contacts engine alone, some with one name only, one company, one without any name
static void AddFieldL(CContactItem& aItem, TFieldType aType, TUid aMapping, TUid aExtra, const TDesC& aText)
	{
	if (!aText.Length())
		return;
	CContactItemField* const f = CContactItemField::NewLC(KStorageTypeText, aType);
	f->SetMapping(aMapping);
	if (aExtra != KNullUid)
		f->AddFieldTypeL(aExtra);
	f->TextStorage()->SetTextL(aText);
	aItem.AddFieldL(*f);
	CleanupStack::Pop(f);
	}
static void PeopleL(TInt aCount)
	{
	static const TText* const given[] = { _S("Aino"), _S("Aleksi"), _S("Anna"), _S("Antti"), _S("Arja"), _S("Bertil"), _S("Carla"), _S("\u00C9lise"), _S("Fredrik"), _S("Hanna"), _S("Ilkka"),
		_S("Joanna"), _S("Kaisa"), _S("Lauri"), _S("Mikko"), _S("Niklas"), _S("Oona"), _S("Pekka"), _S("Riitta"), _S("Sami"), _S("Tuula"), _S("Ville") };
	static const TText* const family[] = { _S("Koski"), _S("Ranta"), _S("Lehto"), _S("Vaara"), _S("Peltola"), _S("Kivi"), _S("Niemi") };
	CContactDatabase* db = NULL;
	TRAPD(r, db = CContactDatabase::OpenL());
	if (r != KErrNone)
		db = CContactDatabase::CreateL();
	CleanupStack::PushL(db);
	const TUint32 t0 = User::NTickCount();
	for (TInt i = 0; i < aCount; i++)
		{
		CContactItem* const c = CContactCard::NewLC();
		TBuf<64> t;
		const TInt g = i % 22, n = (i / 22 + i) % 7;
		if (i % 22 != 21)
			AddFieldL(*c, KUidContactFieldGivenName, KUidContactFieldVCardMapUnusedN, KNullUid, TPtrC(given[g]));
		if (i % 5 != 4)
			AddFieldL(*c, KUidContactFieldFamilyName, KUidContactFieldVCardMapUnusedN, KNullUid, TPtrC(family[n]));
		if (i % 3 == 0)
			AddFieldL(*c, KUidContactFieldCompanyName, KUidContactFieldVCardMapORG, KNullUid, _L("Harbour Works"));
		t.Format(_L("+44 20 7946 %04d"), i);
		AddFieldL(*c, KUidContactFieldPhoneNumber, KUidContactFieldVCardMapTEL, KUidContactFieldVCardMapCELL, t);
		if (i < 2)			// the sender of the simulated modem's text messages, and the number the tests let call
			AddFieldL(*c, KUidContactFieldPhoneNumber, KUidContactFieldVCardMapTEL, KUidContactFieldVCardMapHOME, i ? TPtrC(_L("5551234")) : TPtrC(_L("+358410121112")));
		if (i % 2)
			{
			t.Format(_L("020 7946 9%03d"), i);
			AddFieldL(*c, KUidContactFieldPhoneNumber, KUidContactFieldVCardMapTEL, KUidContactFieldVCardMapWORK, t);
			}
		t.Format(_L("person%d@example.org"), i);
		AddFieldL(*c, KUidContactFieldEMail, KUidContactFieldVCardMapEMAILINTERNET, KNullUid, t);
		if (i % 4 == 0)
			{
			AddFieldL(*c, KUidContactFieldUrl, KUidContactFieldVCardMapURL, KNullUid, _L("https://example.org"));
			AddFieldL(*c, KUidContactFieldNote, KUidContactFieldVCardMapNOTE, KNullUid, _L("Met at the harbour, likes sailing and long walks on the pier"));
			}
		db->AddNewContactL(*c);
		CleanupStack::PopAndDestroy(c);
		}
	RDebug::Printf("PH: [eteventstest] %d people in %u ms, %d in the phone", aCount, User::NTickCount() - t0, db->CountL());
	CleanupStack::PopAndDestroy(db);
	}

// "people gone": removes the people of PeopleL, known by their address person<number>@example.org
static void PeopleGoneL()
	{
	CContactDatabase* const db = CContactDatabase::OpenL();
	CleanupStack::PushL(db);
	db->SetDbViewContactType(KUidContactCard);
	RArray<TContactItemId> gone;
	CleanupClosePushL(gone);
	TContactIter iter(*db);
	for (TContactItemId id = iter.NextL(); id != KNullContactId; id = iter.NextL())
		{
		CContactItem* const c = db->ReadContactLC(id);
		const TInt at = c->CardFields().Find(KUidContactFieldEMail);
		if (at >= 0 && c->CardFields()[at].StorageType() == KStorageTypeText
			&& c->CardFields()[at].TextStorage()->Text().Match(_L("person*@example.org")) == 0)
			gone.AppendL(id);
		CleanupStack::PopAndDestroy(c);
		}
	for (TInt i = 0; i < gone.Count(); i++)
		db->DeleteContactL(gone[i]);
	RDebug::Printf("PH: [eteventstest] %d people removed, %d in the phone", gone.Count(), db->CountL());
	CleanupStack::PopAndDestroy(2, db);
	}

// "faces": two people of three get a picture out of C:\\face1.jpg, face2.jpg ... in turn, every fourth of them with the name of the file as well, as the stock
// Phonebook writes it
static void FacesL(RFs& aFs)
	{
	CContactDatabase* const db = CContactDatabase::OpenL();
	CleanupStack::PushL(db);
	const CContactIdArray* const all = db->SortedItemsL();		// the engine's own
	TInt files = 0, done = 0;
	TFileName name;
	TEntry e;
	do
		{
		files++;
		name.Format(_L("C:\\face%d.jpg"), files);
		}
	while (aFs.Entry(name, e) == KErrNone);
	files--;
	if (!files)
		User::Leave(KErrNotFound);
	CContactIdArray* const ids = CContactIdArray::NewLC(all);
	for (TInt i = 0; i < ids->Count(); i++)
		{
		if (i % 3 == 2)
			continue;
		name.Format(_L("C:\\face%d.jpg"), 1 + done % files);
		RFile f;
		User::LeaveIfError(f.Open(aFs, name, EFileRead));
		CleanupClosePushL(f);
		TInt size = 0;
		User::LeaveIfError(f.Size(size));
		HBufC8* const data = HBufC8::NewLC(size);
		TPtr8 to(data->Des());
		User::LeaveIfError(f.Read(to));
		CContactItem* const c = db->OpenContactL((*ids)[i]);
		CleanupStack::PushL(c);
		CContactItemField* const p = CContactItemField::NewLC(KStorageTypeStore, KUidContactFieldPicture);
		p->SetMapping(KUidContactFieldVCardMapPHOTO);
		p->StoreStorage()->SetThingL(*data);
		c->AddFieldL(*p);
		CleanupStack::Pop(p);
		if (done % 4 == 0)
			AddFieldL(*c, TUid::Uid(0x101F8841), KUidContactFieldVCardMapNotRequired, KNullUid, name);
		db->CommitContactL(*c);
		CleanupStack::PopAndDestroy(3, &f);
		done++;
		}
	RDebug::Printf("PH: [eteventstest] %d pictures from %d files, %d people", done, files, ids->Count());
	CleanupStack::PopAndDestroy(2, db);
	}

// "log": what the log engine finds with each filter ("logadd" stores one missed call before that)
static void AskLogL(CLogClient& aLogs, TBool aType, TBool aDirection)
	{
	CLogViewEvent* const v = CLogViewEvent::NewL(aLogs);
	CleanupStack::PushL(v);
	CLogFilter* const f = CLogFilter::NewL();
	CleanupStack::PushL(f);
	TBuf<KLogMaxDirectionLength> missed;
	const TInt got = aLogs.GetString(missed, R_LOG_DIR_MISSED);
	if (aType)
		f->SetEventType(KLogCallEventTypeUid);
	if (aDirection)
		f->SetDirection(missed);
	CWaitFor* const w = new (ELeave) CWaitFor;
	CleanupStack::PushL(w);
	TBool some = v->SetFilterL(*f, w->iStatus);
	RDebug::Print(_L("PH: [eteventstest] log: type %d, direction %d (%S, %d): any %d, count %d"), aType, aDirection, &missed, got, some, some ? v->CountL() : 0);
	for (TInt i = 0; some && i < 4; i++)
		{
		w->WaitL();
		const CLogEvent& e = v->Event();
		TPtrC dir(e.Direction());
		TPtrC number(e.Number());
		RDebug::Print(_L("PH: [eteventstest] log:   id %d, type %x, %S, %S"), e.Id(), e.EventType().iUid, &dir, &number);
		some = i < 3 && v->NextL(w->iStatus);
		}
	CleanupStack::PopAndDestroy(3, v);
	}

static void LogL(RFs& aFs, TBool aAdd)
	{
	CLogClient* const logs = CLogClient::NewL(aFs);
	CleanupStack::PushL(logs);
	if (aAdd)
		CallL(*logs, _L("Anna Example"), _L("+495550101"));
	// the standard types: the server finds them by their UID in a sorted table
	static const TInt32 KTypes[] = { 0x1000550D, 0x1000550E, 0x1000550F, 0x10005510, 0x10005511, 0x10005512, 0x10005513, 0x1000595E, 0x10007ACA };
	for (TUint i = 0; i < sizeof(KTypes) / sizeof(KTypes[0]); i++)
		{
		CLogEventType* const t = CLogEventType::NewL();
		CleanupStack::PushL(t);
		t->SetUid(TUid::Uid(KTypes[i]));
		CWaitFor* const w = new (ELeave) CWaitFor;
		CleanupStack::PushL(w);
		logs->GetEventType(*t, w->iStatus);
		TRAPD(r, w->WaitL());
		TPtrC d(t->Description());
		RDebug::Print(_L("PH: [eteventstest] log: event type %x: %d, %S"), KTypes[i], r, &d);
		CleanupStack::PopAndDestroy(2, t);
		}
	for (TInt i = 0; i < 4; i++)
		{
		TRAPD(r, AskLogL(*logs, i & 1, i & 2));
		if (r != KErrNone)
			RDebug::Printf("PH: [eteventstest] log: filter %d: %d", i, r);
		}
	CleanupStack::PopAndDestroy(logs);
	}

static void LogClearL(RFs& aFs)
	{
	CLogClient* const logs = CLogClient::NewL(aFs);
	CleanupStack::PushL(logs);
	CWaitFor* const w = new (ELeave) CWaitFor;
	CleanupStack::PushL(w);
	TTime now;
	now.UniversalTime();
	logs->ClearLog(now + TTimeIntervalDays(1), w->iStatus);
	w->WaitL();
	CleanupStack::PopAndDestroy(2, logs);
	}

// the calls of CallsL: found by their numbers
static TInt UndoCallsL(RFs& aFs)
	{
	static const TText* const KNumbers[] = { _S("+495550101"), _S("+495550199") };
	TInt n = 0;
	CLogClient* const logs = CLogClient::NewL(aFs);
	CleanupStack::PushL(logs);
	CWaitFor* const w = new (ELeave) CWaitFor;
	CleanupStack::PushL(w);
	for (TInt i = 0; i < 2; i++)
		{
		RArray<TInt> ids;
		CleanupClosePushL(ids);
		CLogViewEvent* const v = CLogViewEvent::NewL(*logs);
		CleanupStack::PushL(v);
		CLogFilter* const f = CLogFilter::NewL();
		CleanupStack::PushL(f);
		const TPtrC number(KNumbers[i]);
		f->SetEventType(KLogCallEventTypeUid);
		f->SetNumber(number);
		TBool more = v->SetFilterL(*f, w->iStatus);
		while (more)
			{
			w->WaitL();
			if (v->Event().Number() == number)
				ids.AppendL(v->Event().Id());
			more = v->NextL(w->iStatus);
			}
		CleanupStack::PopAndDestroy(2, v);		// f, v
		for (TInt k = 0; k < ids.Count(); k++, n++)
			{
			logs->DeleteEvent(ids[k], w->iStatus);
			w->WaitL();
			}
		CleanupStack::PopAndDestroy(&ids);
		}
	CleanupStack::PopAndDestroy(2, logs);
	return n;
	}

// the messages of MessagesL: found by their senders, in the inbox only
static TInt UndoMessagesL()
	{
	TInt n = 0;
	CSilent* const o = new (ELeave) CSilent;
	CleanupStack::PushL(o);
	CMsvSession* const s = CMsvSession::OpenSyncL(*o);
	CleanupStack::PushL(s);
	CMsvEntry* const inbox = CMsvEntry::NewL(*s, KMsvGlobalInBoxIndexEntryId, TMsvSelectionOrdering());
	CleanupStack::PushL(inbox);
	CMsvEntrySelection* const all = inbox->ChildrenL();
	CleanupStack::PushL(all);
	for (TInt i = 0; i < all->Count(); i++)
		{
		const TMsvEntry e(inbox->ChildDataL((*all)[i]));
		if (e.iMtm == KTextMessageType && (e.iDetails == _L("Bert Example") || e.iDetails == _L("Clara Example")))
			{
			inbox->DeleteL((*all)[i]);
			n++;
			}
		}
	CleanupStack::PopAndDestroy(4, o);
	return n;
	}

// the entries of CalendarL: found by their texts and by an identifier that is only a number (EntryL), of the last 90 days
static TInt UndoCalendarL()
	{
	CCalSession* const s = CCalSession::NewL();
	CleanupStack::PushL(s);
	s->OpenL(KNullDesC);
	CCalInstanceView* const v = CCalInstanceView::NewL(*s);
	CleanupStack::PushL(v);
	RArray<TCalLocalUid> ids;
	CleanupClosePushL(ids);
	TTime now;
	now.HomeTime();
	TCalTime from, to;
	from.SetTimeLocalL(now - TTimeIntervalDays(90));
	to.SetTimeLocalL(now + TTimeIntervalDays(2));
	RPointerArray<CCalInstance> found;
	v->FindInstanceL(found, CalCommon::EIncludeAll, CalCommon::TCalTimeRange(from, to));
	for (TInt i = 0; i < found.Count(); i++)
		{
		CCalEntry& e = found[i]->Entry();
		const TPtrC what(e.SummaryL());
		TInt64 number;
		TLex8 l(e.UidL());
		if ((what == _L("Holiday") || what == _L("Dentist") || what == _L("Call the workshop about the bicycle and its new wheel"))
			&& l.Val(number) == KErrNone && l.Eos() && ids.Find(e.LocalUidL()) < 0)
			ids.AppendL(e.LocalUidL());
		}
	found.ResetAndDestroy();
	TInt n = 0;
	if (ids.Count())
		{
		CCalEntryView* const w = CCalEntryView::NewL(*s);
		CleanupStack::PushL(w);
		w->DeleteL(ids, n);
		CleanupStack::PopAndDestroy(w);
		}
	CleanupStack::PopAndDestroy(3, s);
	return n;
	}

static void NewL(TInt aNew)
	{
	CRepository* const repo = CRepository::NewLC(KLogsRepository);
	User::LeaveIfError(repo->Set(KNewMissedCalls, aNew));
	CleanupStack::PopAndDestroy(repo);
	}

static void MissL(RFs& aFs, const TDesC& aWho, const TDesC& aNumber)
	{
	CLogClient* const logs = CLogClient::NewL(aFs);
	CleanupStack::PushL(logs);
	CallL(*logs, aWho, aNumber);
	CleanupStack::PopAndDestroy(logs);
	CRepository* const repo = CRepository::NewLC(KLogsRepository);
	TInt n = 0;
	repo->Get(KNewMissedCalls, n);
	User::LeaveIfError(repo->Set(KNewMissedCalls, n + 1));
	CleanupStack::PopAndDestroy(repo);
	}

// "set KEY VALUE": a setting of the shell (the Etesian shell application creates each one when it is first changed there)
static void SetL(const TDesC& aArg)
	{
	TInt key = 0, value = 0;
	TLex l(aArg);
	l.SkipSpace();
	User::LeaveIfError(l.Val(key));
	l.SkipSpace();
	User::LeaveIfError(l.Val(value));
	CRepository* const repo = CRepository::NewLC(TUid::Uid(0xE7015A01));
	TInt r = repo->Set(key, value);
	if (r == KErrNotFound)
		r = repo->Create(key, value);
	User::LeaveIfError(r);
	CleanupStack::PopAndDestroy(repo);
	RDebug::Printf("PH: [eteventstest] setting %d is %d", key, value);
	}

// "front WAIT SECONDS [window]": after WAIT seconds an empty window group takes the focus, as a program does that is built in the background.
// With a third number the group has a window of the size of the screen that is set up and never drawn: such a program a moment later.
static void FrontL(const TDesC& aArg)
	{
	TInt wait = 0, stay = 0;
	TLex l(aArg);
	l.SkipSpace();
	User::LeaveIfError(l.Val(wait));
	l.SkipSpace();
	User::LeaveIfError(l.Val(stay));
	User::After(wait * 1000000);
	RWsSession ws;
	User::LeaveIfError(ws.Connect());
	CleanupClosePushL(ws);
	RWindowGroup group(ws);
	User::LeaveIfError(group.Construct(1, ETrue));
	CApaWindowGroupName* const name = CApaWindowGroupName::NewLC(ws);
	name->SetAppUid(TUid::Uid(0x100059B5));
	User::LeaveIfError(name->SetWindowGroupName(group));
	CleanupStack::PopAndDestroy(name);
	RWindow window(ws);
	l.SkipSpace();
	const TBool withWindow = !l.Eos();
	if (withWindow)
		{
		User::LeaveIfError(window.Construct(group, 2));
		window.SetExtent(TPoint(), TSize(4096, 4096));
		window.Activate();
		}
	group.SetOrdinalPosition(0);
	ws.Flush();
	RDebug::Printf("PH: [eteventstest] window group %d is in front, window %d", group.Identifier(), withWindow);
	User::After(stay * 1000000);
	if (withWindow)
		window.Close();
	group.Close();
	CleanupStack::PopAndDestroy(&ws);
	RDebug::Printf("PH: [eteventstest] the window group is gone");
	}

static TInt HogThread(TAny* aBusy)
	{
	const TUint32 from = User::NTickCount();
	while ((TInt)(User::NTickCount() - from) < *static_cast<TInt*>(aBusy))
		;
	return KErrNone;
	}

// "hog WAIT ROUNDS BUSY FREE": nothing below the window server gets a processor for BUSY milliseconds, then FREE ones of rest: what a program does with touches that arrive in one go
static void HogL(const TDesC& aArg)
	{
	TInt v[4] = { 0, 0, 0, 0 };
	TLex l(aArg);
	for (TInt i = 0; i < 4; i++)
		{
		l.SkipSpace();
		User::LeaveIfError(l.Val(v[i]));
		}
	User::After(v[0] * 1000000);
	RProcess().SetPriority(EPriorityHigh);
	RDebug::Printf("PH: [eteventstest] hog: %d times %d ms busy, %d ms free", v[1], v[2], v[3]);
	for (TInt n = 0; n < v[1]; n++)
		{
		enum { KThreads = 8 };
		RThread t[KThreads];
		for (TInt i = 0; i < KThreads; i++)
			{
			User::LeaveIfError(t[i].Create(KNullDesC, HogThread, 0x2000, NULL, &v[2]));
			t[i].SetPriority(EPriorityMore);
			}
		for (TInt i = 0; i < KThreads; i++)
			t[i].Resume();
		for (TInt i = 0; i < KThreads; i++)
			{
			TRequestStatus s;
			t[i].Logon(s);
			User::WaitForRequest(s);
			t[i].Close();
			}
		User::After(v[3] * 1000);
		}
	RDebug::Printf("PH: [eteventstest] hog: done");
	}

static void MainL()
	{
	CActiveScheduler* const as = new (ELeave) CActiveScheduler;
	CleanupStack::PushL(as);
	CActiveScheduler::Install(as);
	RFs fs;
	User::LeaveIfError(fs.Connect());
	CleanupClosePushL(fs);
	TBuf<80> arg;
	User::CommandLine(arg);
	const TInt shell = arg.FindF(_L("shell"));
	if (shell >= 0)
		{
		TPtrC name(arg.Mid(shell + 5));
		while (name.Length() && name[0] == ' ')
			name.Set(name.Mid(1));
		if (!name.Length())
			name.Set(_L("etesian"));
		ShellL(name);
		CleanupStack::PopAndDestroy(2, as);
		return;
		}
	if (arg.FindF(_L("set ")) == 0)
		{
		TRAPD(r, SetL(arg.Mid(4)));
		if (r != KErrNone)
			RDebug::Printf("PH: [eteventstest] setting: %d", r);
		CleanupStack::PopAndDestroy(2, as);
		return;
		}
	if (arg.FindF(_L("front ")) == 0)
		{
		TRAPD(r, FrontL(arg.Mid(6)));
		if (r != KErrNone)
			RDebug::Printf("PH: [eteventstest] front: %d", r);
		CleanupStack::PopAndDestroy(2, as);
		return;
		}
	if (arg.FindF(_L("hog ")) == 0)
		{
		TRAPD(r, HogL(arg.Mid(4)));
		if (r != KErrNone)
			RDebug::Printf("PH: [eteventstest] hog: %d", r);
		CleanupStack::PopAndDestroy(2, as);
		return;
		}
	if (arg.FindF(_L("slide")) >= 0)
		{
		SlideL();
		CleanupStack::PopAndDestroy(2, as);
		return;
		}
	if (arg.FindF(_L("people gone")) >= 0)
		{
		PeopleGoneL();
		CleanupStack::PopAndDestroy(2, as);
		return;
		}
	if (arg.FindF(_L("people")) >= 0)
		{
		TInt n = 0;
		TLex l(arg.Mid(arg.FindF(_L("people")) + 6));
		l.SkipSpace();
		if (l.Val(n) != KErrNone)
			n = 44;
		PeopleL(n);
		CleanupStack::PopAndDestroy(2, as);
		return;
		}
	if (arg.FindF(_L("faces")) >= 0)
		{
		TRAPD(r, FacesL(fs));
		RDebug::Printf("PH: [eteventstest] faces: %d", r);
		CleanupStack::PopAndDestroy(2, as);
		return;
		}
	if (arg.FindF(_L("play")) >= 0)
		{
		RApaLsSession ls;
		TInt r = ls.Connect();
		TThreadId id;
		if (r == KErrNone)
			r = ls.StartDocument(_L("C:\\Data\\Sounds\\track1.mp3"), id);
		ls.Close();
		RDebug::Printf("PH: [eteventstest] track opened: %d", r);
		CleanupStack::PopAndDestroy(2, as);
		return;
		}
	if (arg.FindF(_L("logclear")) >= 0)
		{
		TRAPD(r, LogClearL(fs));
		RDebug::Printf("PH: [eteventstest] log cleared: %d", r);
		CleanupStack::PopAndDestroy(2, as);
		return;
		}
	if (arg.FindF(_L("new")) == 0)
		{
		TInt n = 0;
		TLex l(arg.Mid(3));
		l.SkipSpace();
		l.Val(n);
		TRAPD(r, NewL(n));
		RDebug::Printf("PH: [eteventstest] missed calls set to %d: %d", n, r);
		CleanupStack::PopAndDestroy(2, as);
		return;
		}
	if (arg.FindF(_L("log")) >= 0)
		{
		LogL(fs, arg.FindF(_L("logadd")) >= 0);
		CleanupStack::PopAndDestroy(2, as);
		return;
		}
	if (arg.FindF(_L("miss ")) == 0)
		{
		// "miss NUMBER NAME": one more missed call, of this person
		const TPtrC rest(arg.Mid(5));
		const TInt gap = rest.Locate(' ');
		TRAPD(r, MissL(fs, gap < 0 ? TPtrC(KNullDesC) : rest.Mid(gap + 1), gap < 0 ? rest : rest.Left(gap)));
		RDebug::Printf("PH: [eteventstest] missed call stored: %d", r);
		CleanupStack::PopAndDestroy(2, as);
		return;
		}
	if (arg.FindF(_L("undo")) == 0)
		{
		TInt calls = 0, messages = 0, entries = 0;
		TRAPD(c, calls = UndoCallsL(fs));
		TRAPD(m, messages = UndoMessagesL());
		TRAPD(k, entries = UndoCalendarL());
		TRAPD(z, NewL(0));
		RDebug::Printf("PH: [eteventstest] removed: %d calls (%d), %d messages (%d), %d calendar entries (%d), counter %d", calls, c, messages, m, entries, k, z);
		CleanupStack::PopAndDestroy(2, as);
		return;
		}
	const TBool clear = arg.FindF(_L("clear")) >= 0;
	if (arg.Length() && !clear)
		{
		RDebug::Print(_L("PH: [eteventstest] not known, nothing done: %S"), &arg);
		CleanupStack::PopAndDestroy(2, as);
		return;
		}
	TRAPD(c, CallsL(fs, clear ? 0 : 3));
	RDebug::Printf("PH: [eteventstest] calls: %d", c);
	if (!clear)
		{
		TRAPD(m, MessagesL());
		RDebug::Printf("PH: [eteventstest] messages: %d", m);
		TRAPD(k, CalendarL());
		RDebug::Printf("PH: [eteventstest] calendar: %d", k);
		}
	CleanupStack::PopAndDestroy(2, as);
	}

TInt E32Main()
	{
	RProcess::Rendezvous(KErrNone);
	CTrapCleanup* const t = CTrapCleanup::New();
	TRAPD(r, MainL());
	RDebug::Printf("PH: [eteventstest] done: %d", r);
	delete t;
	return r;
	}
