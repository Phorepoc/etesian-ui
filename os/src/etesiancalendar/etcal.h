// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etcal.h -- the calendar of the phone, kept by the calendar server: which days have entries, the entries of one or more days, one entry to change. The Calendar application of the system shows the same ones.
#ifndef ETCAL_H
#define ETCAL_H

#include <e32base.h>
#include <e32debug.h>
#include <calsession.h>
#include <calentryview.h>
#include <calinstanceview.h>
#include <calinstance.h>
#include <calentry.h>
#include <calalarm.h>
#include <calrrule.h>
#include <caltime.h>
#include <calcommon.h>
#include <calchangecallback.h>

class CEtCalItem : public CBase
	{
public:
	TCalLocalUid iId;
	TTime iStart, iEnd;				// local
	TBool iAllDay, iRepeats;
	TBuf<100> iTitle, iPlace;
	TInt iDay;						// counted from the first day asked for; an entry over several days is there once for each
	TInt iLane, iLanes;				// for the one who draws: its place beside the others of the same time
	};

// an entry on its page
struct TEtCalDraft
	{
	enum TRepeat { ENever, EDaily, EWorkdays, EWeekly, EFortnightly, EMonthly, EYearly, EOther, ERepeats = EOther };
	enum { KNoAlarm = KMinTInt };		// a reminder after the beginning is below 0

	TCalLocalUid iId = 0;			// 0 = a new one
	TTime iStart;					// local; a series: its first
	TInt iMinutes = 60;
	TBool iAllDay = EFalse;
	TInt iAlarm = KNoAlarm;			// minutes before
	TInt iRepeat = ENever;
	TBuf<100> iTitle, iPlace;
	};

class MEtCal
	{
public:
	virtual void CalChanged() = 0;
	};

class CEtCal : public CBase, public MCalChangeCallBack
	{
public:
	CEtCal(MEtCal& aOwner) : iOwner(aOwner) {}
	~CEtCal()
		{
		if (iListening)
			iSession->StopChangeNotification();
		delete iInstances;
		delete iEntries;
		delete iSession;
		}
	void OpenL()
		{
		iSession = CCalSession::NewL();
		TRAPD(r, iSession->OpenL(KNullDesC));
		if (r == KErrNotFound)
			{
			iSession->CreateCalFileL(iSession->DefaultFileNameL());
			iSession->OpenL(KNullDesC);
			}
		else
			User::LeaveIfError(r);
		iEntries = CCalEntryView::NewL(*iSession);
		iInstances = CCalInstanceView::NewL(*iSession);
		iSession->StartChangeNotification(this, MCalChangeCallBack::EChangeEntryAll, EFalse, TCalTime::MinTime(), TCalTime::MaxTime());
		iListening = ETrue;
		}
	TBool Ready() const { return iListening; }

	// which of aCount days from aFirst (midnight) on have an entry
	void DaysL(const TTime& aFirst, TInt aCount, TBool* aHas) const
		{
		for (TInt i = 0; i < aCount; i++)
			aHas[i] = EFalse;
		RPointerArray<CCalInstance> list;
		CleanupStack::PushL(TCleanupItem(CloseInstances, &list));
		FindL(list, aFirst, aCount);
		for (TInt i = 0; i < list.Count(); i++)
			{
			const TTime from = list[i]->StartTimeL().TimeLocalL(), to = EndL(*list[i]);
			for (TInt d = Max(0, Day(aFirst, from)); d < aCount && d <= Day(aFirst, to); d++)
				aHas[d] = ETrue;
			}
		CleanupStack::PopAndDestroy(&list);
		}
	// the entries of aCount days from aFirst (midnight) on, day by day: those of the whole day first, then by time
	void SpanL(const TTime& aFirst, TInt aCount, RPointerArray<CEtCalItem>& aOut) const
		{
		aOut.ResetAndDestroy();
		RPointerArray<CCalInstance> list;
		CleanupStack::PushL(TCleanupItem(CloseInstances, &list));
		FindL(list, aFirst, aCount);
		for (TInt i = 0; i < list.Count(); i++)
			{
			const CCalEntry& e = list[i]->Entry();
			const TTime from = list[i]->StartTimeL().TimeLocalL();
			const TInt last = Min(aCount - 1, Day(aFirst, EndL(*list[i])));
			TCalRRule rule;
			const TBool repeats = e.GetRRuleL(rule) && rule.Type() != TCalRRule::EInvalid;
			for (TInt d = Max(0, Day(aFirst, from)); d <= last; d++)
				{
				CEtCalItem* const c = new (ELeave) CEtCalItem;
				CleanupStack::PushL(c);
				c->iId = e.LocalUidL();
				c->iStart = from;
				c->iEnd = list[i]->EndTimeL().TimeLocalL();
				c->iAllDay = AllDayL(e);
				c->iRepeats = repeats;
				c->iTitle = e.SummaryL().Left(c->iTitle.MaxLength());
				c->iPlace = e.LocationL().Left(c->iPlace.MaxLength());
				c->iDay = d;
				TInt at = aOut.Count();
				while (at > 0 && Before(*c, *aOut[at - 1]))
					at--;
				aOut.InsertL(c, at);
				CleanupStack::Pop(c);
				}
			}
		CleanupStack::PopAndDestroy(&list);
		}
	void ReadL(TCalLocalUid aId, TEtCalDraft& aDraft) const
		{
		CCalEntry* const e = FetchLC(aId);
		aDraft = TEtCalDraft();
		aDraft.iId = aId;
		aDraft.iAllDay = AllDayL(*e);
		aDraft.iStart = e->StartTimeL().TimeLocalL();
		TTimeIntervalMinutes m(0);
		e->EndTimeL().TimeLocalL().MinutesFrom(aDraft.iStart, m);
		aDraft.iMinutes = aDraft.iAllDay ? 60 : Max(0, m.Int());
		aDraft.iTitle = e->SummaryL().Left(aDraft.iTitle.MaxLength());
		aDraft.iPlace = e->LocationL().Left(aDraft.iPlace.MaxLength());
		CCalAlarm* const a = e->AlarmL();
		if (a)
			aDraft.iAlarm = a->TimeOffset().Int();
		delete a;
		aDraft.iRepeat = RepeatL(*e);
		CleanupStack::PopAndDestroy(e);
		}
	// writes what changed; what the page does not show (notes, exceptions of a series, the end of a series) stays
	void SaveL(const TEtCalDraft& aDraft)
		{
		CCalEntry* old = aDraft.iId ? FetchLC(aDraft.iId) : NULL;
		if (!old)
			CleanupStack::PushL(old);
		const TBool fresh = !old || AllDayL(*old) != aDraft.iAllDay;		// the kind of an entry cannot be changed: a new one takes its place
		CCalEntry* e = old;
		if (fresh)
			{
			TBuf8<40> id;
			TTime now;
			now.UniversalTime();
			id.Num(now.Int64());
			HBufC8* const uid = id.AllocLC();
			e = CCalEntry::NewL(aDraft.iAllDay ? CCalEntry::EEvent : CCalEntry::EAppt, uid, CCalEntry::EMethodNone, 0);
			CleanupStack::Pop(uid);
			CleanupStack::PushL(e);
			if (old)
				e->SetDescriptionL(old->DescriptionL());
			}
		const TTime was = fresh ? Time::NullTTime() : e->StartTimeL().TimeLocalL();
		const TInt repeated = fresh ? TInt(TEtCalDraft::ENever) : RepeatL(*e);
		TTime start(aDraft.iStart);
		if (aDraft.iAllDay)
			start = Midnight(start);
		if (repeated != TEtCalDraft::ENever && (aDraft.iRepeat != repeated || Midnight(was) != Midnight(start)) && aDraft.iRepeat != TEtCalDraft::EOther)
			e->ClearRepeatingPropertiesL();
		TCalTime from, to;
		from.SetTimeLocalL(start);
		to.SetTimeLocalL(aDraft.iAllDay ? start : start + TTimeIntervalMinutes(aDraft.iMinutes));
		e->SetStartAndEndTimeL(from, to);
		if (aDraft.iRepeat != TEtCalDraft::ENever && aDraft.iRepeat != TEtCalDraft::EOther && (aDraft.iRepeat != repeated || Midnight(was) != Midnight(start)))
			RuleL(*e, aDraft.iRepeat, start);
		e->SetSummaryL(aDraft.iTitle);
		e->SetLocationL(aDraft.iPlace);
		CCalAlarm* const alarm = aDraft.iAlarm == TEtCalDraft::KNoAlarm ? NULL : CCalAlarm::NewL();
		CleanupStack::PushL(alarm);
		if (alarm)
			alarm->SetTimeOffset(TTimeIntervalMinutes(aDraft.iAlarm));
		e->SetAlarmL(alarm);
		CleanupStack::PopAndDestroy(alarm);
		e->SetLastModifiedDateL();
		RPointerArray<CCalEntry> list;
		CleanupClosePushL(list);
		list.AppendL(e);
		TInt done = 0;
		if (fresh)
			iEntries->StoreL(list, done);
		else
			iEntries->UpdateL(list, done);
		CleanupStack::PopAndDestroy(&list);
		if (done != 1)
			User::Leave(KErrGeneral);
		if (fresh && old)
			iEntries->DeleteL(*old);
		if (fresh)
			CleanupStack::PopAndDestroy(e);
		CleanupStack::PopAndDestroy(old);
		}
	void DeleteL(TCalLocalUid aId)
		{
		CCalEntry* const e = FetchLC(aId);
		iEntries->DeleteL(*e);
		CleanupStack::PopAndDestroy(e);
		}
	// one day of a series
	void DeleteDayL(TCalLocalUid aId, const TTime& aStart)
		{
		TCalTime at;
		at.SetTimeLocalL(aStart);
		CCalInstance* const i = iInstances->FindInstanceL(aId, at);
		if (!i)
			User::Leave(KErrNotFound);
		iInstances->DeleteL(i, CalCommon::EThisOnly);		// takes it
		}

	static TTime Midnight(const TTime& aTime)
		{
		TDateTime d = aTime.DateTime();
		d.SetHour(0);
		d.SetMinute(0);
		d.SetSecond(0);
		d.SetMicroSecond(0);
		return TTime(d);
		}

private:
	static TBool Before(const CEtCalItem& a, const CEtCalItem& b)
		{
		if (a.iDay != b.iDay)
			return a.iDay < b.iDay;
		return a.iAllDay != b.iAllDay ? a.iAllDay : a.iStart < b.iStart;
		}
	void CalChangeNotification(TChangeEntryType) { iOwner.CalChanged(); }
	static void CloseInstances(TAny* aList) { static_cast<RPointerArray<CCalInstance>*>(aList)->ResetAndDestroy(); }
	static TBool AllDayL(const CCalEntry& aE)
		{
		const CCalEntry::TType t = aE.EntryTypeL();
		return t == CCalEntry::EEvent || t == CCalEntry::EAnniv;
		}
	static TInt Day(const TTime& aFirst, const TTime& aAt)
		{
		const TInt64 us = Midnight(aAt).Int64() - aFirst.Int64();
		return (TInt)(us / TInt64(86400000000LL));
		}
	// an entry that ends at midnight does not belong to the day that begins there
	static TTime EndL(CCalInstance& aI)
		{
		const TTime from = aI.StartTimeL().TimeLocalL(), to = aI.EndTimeL().TimeLocalL();
		return to > from ? to - TTimeIntervalMicroSeconds32(1000000) : from;
		}
	void FindL(RPointerArray<CCalInstance>& aList, const TTime& aFirst, TInt aDays) const
		{
		TCalTime from, to;
		from.SetTimeLocalL(aFirst);
		to.SetTimeLocalL(aFirst + TTimeIntervalDays(aDays) - TTimeIntervalMicroSeconds32(1000000));
		iInstances->FindInstanceL(aList, CalCommon::EIncludeAppts | CalCommon::EIncludeReminder | CalCommon::EIncludeEvents | CalCommon::EIncludeAnnivs, CalCommon::TCalTimeRange(from, to));
		}
	CCalEntry* FetchLC(TCalLocalUid aId) const
		{
		CCalEntry* const e = iEntries->FetchL(aId);
		if (!e)
			User::Leave(KErrNotFound);
		CleanupStack::PushL(e);
		return e;
		}
	static TInt RepeatL(const CCalEntry& aE)
		{
		TCalRRule r;
		if (!aE.GetRRuleL(r) || r.Type() == TCalRRule::EInvalid)
			return TEtCalDraft::ENever;
		switch (r.Type())
			{
		case TCalRRule::EDaily:
			return r.Interval() == 1 ? TEtCalDraft::EDaily : r.Interval() == 7 ? TEtCalDraft::EWeekly : r.Interval() == 14 ? TEtCalDraft::EFortnightly : TEtCalDraft::EOther;
		case TCalRRule::EWeekly:
			{
			RArray<TDay> days;
			CleanupClosePushL(days);
			r.GetByDayL(days);
			const TInt n = days.Count();
			CleanupStack::PopAndDestroy(&days);
			if (n > 1)
				return r.Interval() == 1 && n == Bits(TLocale().WorkDays()) ? TEtCalDraft::EWorkdays : TEtCalDraft::EOther;
			return r.Interval() == 1 ? TEtCalDraft::EWeekly : r.Interval() == 2 ? TEtCalDraft::EFortnightly : TEtCalDraft::EOther;
			}
		case TCalRRule::EMonthly:
			return r.Interval() == 1 ? TEtCalDraft::EMonthly : TEtCalDraft::EOther;
		default:
			return r.Interval() == 1 ? TEtCalDraft::EYearly : TEtCalDraft::EOther;
			}
		}
	static TInt Bits(TUint a)
		{
		TInt n = 0;
		for (; a; a >>= 1)
			n += a & 1;
		return n;
		}
	static void RuleL(CCalEntry& aE, TInt aRepeat, const TTime& aStart)
		{
		TCalRRule r(aRepeat == TEtCalDraft::EDaily ? TCalRRule::EDaily : aRepeat == TEtCalDraft::EMonthly ? TCalRRule::EMonthly : aRepeat == TEtCalDraft::EYearly ? TCalRRule::EYearly : TCalRRule::EWeekly);
		TCalTime from;
		from.SetTimeLocalL(aStart);
		r.SetDtStart(from);
		r.SetInterval(aRepeat == TEtCalDraft::EFortnightly ? 2 : 1);
		if (aRepeat == TEtCalDraft::EMonthly)
			{
			RArray<TInt> d;
			CleanupClosePushL(d);
			d.AppendL(aStart.DayNoInMonth());
			r.SetByMonthDay(d);
			CleanupStack::PopAndDestroy(&d);
			}
		else if (aRepeat == TEtCalDraft::EWeekly || aRepeat == TEtCalDraft::EFortnightly || aRepeat == TEtCalDraft::EWorkdays)
			{
			RArray<TDay> d;
			CleanupClosePushL(d);
			const TUint work = TLocale().WorkDays();
			for (TInt i = 0; i < 7; i++)
				if (aRepeat == TEtCalDraft::EWorkdays ? (work >> i) & 1 : i == aStart.DayNoInWeek())
					d.AppendL(TDay(i));
			r.SetByDay(d);
			CleanupStack::PopAndDestroy(&d);
			}
		aE.SetRRuleL(r);
		}

	MEtCal& iOwner;
	CCalSession* iSession = NULL;
	CCalEntryView* iEntries = NULL;
	CCalInstanceView* iInstances = NULL;
	TBool iListening = EFalse;
	};

#endif
