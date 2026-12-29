// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etalarms.h -- the clock alarms of the phone, kept by the alarm server. The Clock application of the system shows the same ones.
#ifndef ETALARMS_H
#define ETALARMS_H

#include <e32base.h>
#include <e32debug.h>
#include <asclisession.h>
#include <asshdalarm.h>
#include <asshddefs.h>

const TUid KEtClockAlarms = { 0x101F793A };		// the category of the Clock application (KAlarmClockOne)

struct TEtAlarm
	{
	TAlarmId iId = KNullAlarmId;
	TInt iMinute = 8 * 60;				// of the day
	TAlarmRepeatDefinition iRepeat = EAlarmRepeatDefintionRepeatOnce;
	TBuf<40> iLabel;
	TBool iOn = ETrue;
	TBool iSnoozed = EFalse;
	TTime iNext;						// local time
	};

class MEtAlarms
	{
public:
	virtual void AlarmsChanged() = 0;
	};

class CEtAlarms : public CActive
	{
public:
	CEtAlarms(MEtAlarms& aOwner) : CActive(CActive::EPriorityStandard), iOwner(aOwner) { CActiveScheduler::Add(this); }
	~CEtAlarms()
		{
		Cancel();
		iSession.Close();
		iAll.Close();
		}
	void OpenL()
		{
		User::LeaveIfError(iSession.Connect());
		iOpen = ETrue;
		LoadL();
		Wait();
		}
	TInt Count() const { return iAll.Count(); }
	const TEtAlarm& At(TInt aAt) const { return iAll[aAt]; }

	// the next time a clock shows this minute of the day, and for working days the next working day
	static TTime Next(TInt aMinute, TAlarmRepeatDefinition aRepeat)
		{
		TTime now;
		now.HomeTime();
		TDateTime d = now.DateTime();
		d.SetHour(aMinute / 60);
		d.SetMinute(aMinute % 60);
		d.SetSecond(0);
		d.SetMicroSecond(0);
		TTime t(d);
		if (t <= now)
			t += TTimeIntervalDays(1);
		if (aRepeat == EAlarmRepeatDefintionRepeatWorkday)
			{
			const TInt work = TLocale().WorkDays();
			for (TInt i = 0; i < 7 && work && !(work & (1 << t.DayNoInWeek())); i++)
				t += TTimeIntervalDays(1);
			}
		return t;
		}

	// a new alarm, or a new version of aAlarm.iId
	void SaveL(const TEtAlarm& aAlarm)
		{
		TASShdAlarm a;
		if (aAlarm.iId != KNullAlarmId && iSession.GetAlarmDetails(aAlarm.iId, a) == KErrNone)
			{
			const TAlarmSoundName tone(a.SoundName());
			a.Reset();
			a.SoundName() = tone;		// the tone that was chosen for it stays
			}
		const TTime at = Next(aAlarm.iMinute, aAlarm.iRepeat);
		a.Category() = KEtClockAlarms;
		a.Message() = aAlarm.iLabel.Length() ? TPtrC(aAlarm.iLabel) : TPtrC(_L(" "));		// as the Clock application keeps an alarm without a text
		a.OriginalExpiryTime() = at;
		a.NextDueTime() = at;
		a.RepeatDefinition() = aAlarm.iRepeat;
		a.SetWakeup(ETrue);
		User::LeaveIfError(iSession.AlarmAdd(a));		// the new one first: nothing is lost when it is refused
		const TAlarmId id = a.Id();
		if (aAlarm.iId != KNullAlarmId)
			iSession.AlarmDelete(aAlarm.iId);
		if (!aAlarm.iOn)
			User::LeaveIfError(iSession.SetAlarmStatus(id, EAlarmStatusDisabled));
		LoadL();
		}
	void SwitchL(const TEtAlarm& aAlarm, TBool aOn)
		{
		if (aOn)		// its time may have passed: it is set again
			{
			TEtAlarm a(aAlarm);
			a.iOn = ETrue;
			SaveL(a);
			return;
			}
		User::LeaveIfError(iSession.SetAlarmStatus(aAlarm.iId, EAlarmStatusDisabled));
		LoadL();
		}
	void DeleteL(TAlarmId aId)
		{
		User::LeaveIfError(iSession.AlarmDelete(aId));
		LoadL();
		}

private:
	void LoadL()
		{
		iAll.Reset();
		RArray<TAlarmId> ids;
		CleanupClosePushL(ids);
		iSession.GetAlarmIdListForCategoryL(KEtClockAlarms, ids);
		for (TInt i = 0; i < ids.Count(); i++)
			{
			TASShdAlarm s;
			if (iSession.GetAlarmDetails(ids[i], s) != KErrNone)
				continue;
			TEtAlarm a;
			a.iId = ids[i];
			const TDateTime d = s.OriginalExpiryTime().DateTime();
			a.iMinute = d.Hour() * 60 + d.Minute();
			a.iRepeat = s.RepeatDefinition();
			a.iLabel = s.Message().Left(a.iLabel.MaxLength());
			a.iLabel.TrimAll();
			a.iSnoozed = s.State() == EAlarmStateSnoozed;
			a.iOn = s.Status() == EAlarmStatusEnabled && s.State() != EAlarmStateNotified;
			a.iNext = s.NextDueTime();
			iAll.AppendL(a);
			}
		CleanupStack::PopAndDestroy(&ids);
		iAll.Sort(TLinearOrder<TEtAlarm>(Earlier));
		RDebug::Printf("PH: [etesianclock] %d alarms", iAll.Count());
		}
	static TInt Earlier(const TEtAlarm& aA, const TEtAlarm& aB) { return aA.iMinute != aB.iMinute ? aA.iMinute - aB.iMinute : aA.iId - aB.iId; }
	void Wait()
		{
		iSession.NotifyChange(iStatus, iChanged);
		SetActive();
		}
	void RunL()
		{
		if (iStatus.Int() == KErrServerTerminated)
			return;
		Wait();			// first: a change while the list is read is not lost
		LoadL();
		iOwner.AlarmsChanged();
		}
	TInt RunError(TInt aErr)
		{
		RDebug::Printf("PH: [etesianclock] reading the alarms: %d", aErr);
		return KErrNone;
		}
	void DoCancel()
		{
		if (iOpen)
			iSession.NotifyChangeCancel();
		}

	MEtAlarms& iOwner;
	RASCliSession iSession;
	TBool iOpen = EFalse;
	TAlarmId iChanged = KNullAlarmId;
	RArray<TEtAlarm> iAll;
	};

#endif
