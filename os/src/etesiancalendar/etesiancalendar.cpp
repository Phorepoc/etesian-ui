// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etesiancalendar.cpp -- Etesian Calendar: a month with today in orange and a dot under the days that have entries, the entries of the chosen day below it (beside it on a display that lies);
// a week with its hours; a list of the coming days. The keys in the middle of the bar change between them.
// An entry has a title, a place, wheels for day, hour and minute, a length, a reminder and a repetition. Data: etcal.h (the calendar server).
#include <coemain.h>
#include "etcal.h"
#include "../etesianhome/etwheel.h"

const TUint32 KOrange = 0xF26522;

class CEtCalendarView : public CEtWheelView, public MEtCal, public MCoeForegroundObserver
	{
public:
	enum { KUid = 0xE7016B5B };
	enum TPage { EMonth, EWeek, EList, ETodo, EEntry, ENotes };
	enum TSheet { ESheetLength = 1, ESheetAlarm, ESheetRepeat, ESheetDelete, ESheetDeleteDay, ESheetPriority };
	enum TPart { EDay, EHour, EMinute, ETitle, EPlace, EAllDay, ELength, EAlarm, ERepeat, ENote, EParts };
	enum { KCells = 42, KComing = 90, KAllRows = 4, KDayMinutes = 1440 };

	~CEtCalendarView()
		{
		iCoeEnv->RemoveForegroundObserver(*this);
		delete iCal;
		iItems.ResetAndDestroy();
		}
	void ConstructL(const TRect& aRect)
		{
		iChosen = Today();
		StartL(aRect);
		iCal = new (ELeave) CEtCal(*this);
		TRAP(iError, iCal->OpenL());
		if (iError != KErrNone)
			RDebug::Printf("PH: [etesiancalendar] the calendar does not open: %d", iError);
		Load();
		iCoeEnv->AddForegroundObserverL(*this);
		ActivateL();
		}

private:
	// ---- days --------------------------------------------------------------------------------------------------------------------------------------------------
	static TTime Today()
		{
		TTime t;
		t.HomeTime();
		return CEtCal::Midnight(t);
		}
	static TTime MonthOf(const TTime& aDay) { TDateTime d = aDay.DateTime(); d.SetDay(0); return TTime(d); }
	// the first day in the grid
	TTime First() const
		{
		const TTime m = MonthOf(iChosen);
		return m - TTimeIntervalDays(Round(m.DayNoInWeek() - TLocale().StartOfWeek(), 7));
		}
	TTime Week() const { return iChosen - TTimeIntervalDays(Round(iChosen.DayNoInWeek() - TLocale().StartOfWeek(), 7)); }
	// the day that iItems counts from
	TTime Base() const { return iMode == EMonth ? iChosen : iMode == EWeek ? Week() : iListFrom; }
	void Load()
		{
		for (TInt i = 0; i < KCells; i++)
			iHas[i] = EFalse;
		iItems.ResetAndDestroy();
		iGroups = iAllRows = 0;
		iListFrom = Today();
		if (iError != KErrNone)
			return;
		TRAPD(r, if (iMode == EMonth) iCal->DaysL(First(), KCells, iHas); if (iMode == ETodo) iCal->TodosL(iItems); else iCal->SpanL(Base(), iMode == EMonth ? 1 : iMode == EWeek ? 7 : TInt(KComing), iItems));
		RDebug::Printf("PH: [etesiancalendar] view %d, %d entries: %d", iMode, iItems.Count(), r);
		if (iMode == EWeek)
			Lanes();
		else if (iMode != ETodo)
			for (TInt i = 0; i < iItems.Count(); i++)		// the list: how many days begin up to this row
				{
				if (!i || iItems[i]->iDay != iItems[i - 1]->iDay)
					iGroups++;
				iItems[i]->iLane = iGroups;
				}
		}
	// entries of the same time stand side by side, those of the whole day one below the other above the hours
	void Lanes()
		{
		TInt first = 0, lanes = 0, until = 0, day = -1, all = 0;		// of a bunch of entries that hang together
		for (TInt i = 0; i < iItems.Count(); i++)
			{
			CEtCalItem& e = *iItems[i];
			if (e.iDay != day)
				{
				day = e.iDay;
				all = until = 0;
				}
			if (e.iAllDay)
				{
				e.iLane = all++;
				iAllRows = Max(iAllRows, Min(all, TInt(KAllRows)));
				first = i + 1;
				continue;
				}
			if (i == first || e.iDay != iItems[i - 1]->iDay || From(e) >= until)
				{
				first = i;
				lanes = until = 0;
				}
			TInt lane = 0;
			for (TInt j = first; j < i; j++)
				if (iItems[j]->iLane == lane && Until(*iItems[j]) > From(e))
					{
					lane++;
					j = first - 1;
					}
			e.iLane = lane;
			lanes = Max(lanes, lane + 1);
			until = Max(until, Until(e));
			for (TInt j = first; j <= i; j++)
				iItems[j]->iLanes = lanes;
			}
		}
	// the minutes of its day; one that is very short takes the place of half an hour
	TInt MinuteOf(const CEtCalItem& aE, const TTime& aAt) const
		{
		const TInt64 us = aAt.Int64() - (Week() + TTimeIntervalDays(aE.iDay)).Int64();
		return us <= 0 ? 0 : us >= TInt64(86400000000LL) ? TInt(KDayMinutes) : (TInt)(us / 60000000);
		}
	TInt From(const CEtCalItem& aE) const { return Min(MinuteOf(aE, aE.iStart), KDayMinutes - 30); }
	TInt Until(const CEtCalItem& aE) const { return Max(MinuteOf(aE, aE.iEnd), From(aE) + 30); }
	void Choose(const TTime& aDay)
		{
		iChosen = aDay;
		iSel = -1;
		Load();
		if (iPage == EWeek)
			iRoll->Free();		// the hours can begin lower
		else
			iScroll = 0;
		iRoll->Stale();
		DrawNow();
		}
	void View(TPage aView)
		{
		iMode = aView;
		Load();
		Go(aView);
		}
	void Month(TInt aBy)		// the same day of another month, its last one if it is shorter
		{
		Choose(iChosen + TTimeIntervalMonths(aBy));
		}
	void CalChanged()
		{
		Load();
		if (iPage >= EEntry)
			return;
		if (iPage == EWeek)
			iRoll->Free();
		if (iSel >= iItems.Count())
			iSel = -1;
		iScroll = Max(0, Min(iScroll, MaxScroll()));
		iRoll->Stale();
		DrawNow();
		}
	void HandleGainingForeground()		// it may be another day
		{
		CalChanged();
		DrawNow();
		}
	void HandleLosingForeground() {}

	// ---- measures ----------------------------------------------------------------------------------------------------------------------------------------------
	TBool Lying() const { return iW > iH; }
	TInt GridW() const { return Lying() ? iW * 52 / 100 : iW; }
	TInt GridY() const { return iHeadH + Sc(20); }
	TInt CellH() const { return Lying() ? (iH - iToolH - GridY()) / 6 : Sc(38); }
	TRect DayRect(TInt aCell) const
		{
		const TInt w = (GridW() - 2 * Sc(8)) / 7;
		return TRect(TPoint(Sc(8) + aCell % 7 * w, GridY() + aCell / 7 * CellH()), TSize(w, CellH()));
		}
	TRect ArrowRect(TBool aRight) const { return aRight ? TRect(GridW() - Sc(11) - iHeadH, 0, GridW() - Sc(11), iHeadH) : TRect(Sc(11), 0, Sc(11) + iHeadH, iHeadH); }
	TRect DayHead() const
		{
		const TInt x = Lying() ? GridW() : 0, y = Lying() ? 0 : GridY() + 6 * CellH() + Sc(4);
		return TRect(x + Sc(11), y, iW - Sc(11), y + (Lying() ? iHeadH : Sc(28)));
		}
	TInt RowH() const { return Sc(52); }
	TInt GroupH() const { return Sc(34); }
	TRect ViewKey(TInt aView) const
		{
		const TInt gap = Sc(10);
		return TRect(TPoint((iW - 4 * iTb - 3 * gap) / 2 + aView * (iTb + gap), iH - iToolH + Sc(4)), TSize(iTb, iTb));
		}
	// the week: the hours at the left, seven days, above them their names and the entries of the whole day
	TInt HourH() const { return Sc(44); }
	TInt HoursW() const { return Sc(40); }
	TRect Column(TInt aDay) const
		{
		const TInt x = HoursW(), all = iW - x - Sc(4);
		return TRect(x + aDay * all / 7, iHeadH, x + (aDay + 1) * all / 7, iH - iToolH);
		}
	TInt NamesH() const { return Sc(44); }
	TInt AllH() const { return Sc(20); }
	TInt Minutes(TInt aMinute) const { return aMinute * HourH() / 60; }
	TRect Block(TInt aRow) const
		{
		const CEtCalItem& e = *iItems[aRow];
		const TRect c = Column(e.iDay);
		if (e.iAllDay)
			{
			const TInt y = iHeadH + NamesH() + e.iLane * AllH();
			return e.iLane < KAllRows ? TRect(c.iTl.iX + 1, y, c.iBr.iX - 1, y + AllH() - Max(1, Sc(2))) : TRect();
			}
		const TInt w = c.Width() - 2, y = Band().iTl.iY - iScroll;
		return TRect(c.iTl.iX + 1 + e.iLane * w / e.iLanes, y + Minutes(From(e)) + 1, c.iTl.iX + (e.iLane + 1) * w / e.iLanes, y + Minutes(Until(e)) - 1);
		}
	TRect Band() const
		{
		if (iPage >= EEntry)
			return TRect(0, iHeadH, iW, iH - iToolH);
		if (iPage == EWeek)
			return TRect(0, iHeadH + NamesH() + iAllRows * AllH() + Sc(2), iW, iH - iToolH);
		if (iPage == EList || iPage == ETodo)
			return TRect(0, iHeadH, iW, iH - iToolH);
		return TRect(Lying() ? GridW() : 0, DayHead().iBr.iY, iW, iH - iToolH);
		}
	TInt PageHeight() const { return iPage >= EEntry ? 0 : iPage == EWeek ? 24 * HourH() : iItems.Count() * RowH() + (iPage == EList ? iGroups * GroupH() : 0) + Sc(4); }
	TRect RowRect(TInt aRow) const { const TRect b = Band(); const TInt y = b.iTl.iY + RowTop(aRow) - iScroll; return TRect(b.iTl.iX, y, b.iBr.iX, y + RowH()); }
	TInt RowTop(TInt aRow) const { return aRow * RowH() + (iPage == EList ? iItems[aRow]->iLane * GroupH() : 0); }
	// the parts of an entry's page
	TInt LineH() const { return Sc(Lying() ? 42 : 46); }
	TInt HalfW() const { return Lying() ? iW / 2 : iW; }
	TRect Part(TInt aPart) const
		{
		const TInt top = iHeadH + Sc(4), wheels = top + Lines(ETitle, EAllDay) * LineH() + Sc(4);
		if (aPart <= EMinute)
			{
			const TInt all = HalfW() - 2 * Sc(11), day = iNow.iAllDay ? all : all * 46 / 100, w = (all - day - 2 * Sc(6)) / 2;
			const TInt x = Sc(11) + (aPart == EDay ? 0 : day + Sc(6) + (aPart - EHour) * (w + Sc(6)));
			return TRect(TPoint(x, wheels), TSize(aPart == EDay ? day : w, 3 * Cell()));
			}
		TInt x = 0, y = top + Lines(ETitle, aPart) * LineH();
		if (aPart >= EAllDay)
			{
			x = Lying() ? HalfW() : 0;
			y = (Lying() ? top : Wheels() ? wheels + 3 * Cell() + Sc(6) : wheels) + Lines(EAllDay, aPart) * LineH();
			}
		return TRect(TPoint(x + Sc(11), y + Sc(3)), TSize(HalfW() - 2 * Sc(11), LineH() - Sc(6)));
		}
	TInt Lines(TInt aFrom, TInt aTo) const { TInt n = 0; for (TInt i = aFrom; i < aTo; i++) n += There(i) ? 1 : 0; return n; }
	// a to-do has the switch for its day in the place of "All day" and its priority in that of "Repeat"
	TBool There(TInt aPart) const
		{
		if (iNow.iTodo && (aPart == EPlace || (!iNow.iDated && (aPart == EDay || aPart == EAlarm))))
			return EFalse;
		return !iNow.iAllDay || (aPart != EHour && aPart != EMinute && (aPart != ELength || !iNow.iTodo));
		}
	TInt PartAt(const TPoint& aP) const
		{
		for (TInt i = 0; i < EParts; i++)
			if (There(i) && Part(i).Contains(aP))
				return i;
		return -1;
		}

	// ---- the wheels --------------------------------------------------------------------------------------------------------------------------------------------
	TInt Wheels() const { return iPage != EEntry || !iNow.iDated ? 0 : iNow.iAllDay ? 1 : 3; }
	TRect WheelRect(TInt aWheel) const { return Part(aWheel); }
	void WheelText(TInt aWheel, TInt aStep, TDes& aOut) const
		{
		const TDateTime d = iNow.iStart.DateTime();
		aOut.Zero();
		if (aWheel == EDay)
			{ TRAP_IGNORE((iNow.iStart + TTimeIntervalDays(aStep)).FormatL(aOut, _L("%F%*E %*D %*N"))); }
		else if (aWheel == EHour)
			HourText(Round(d.Hour() + aStep, 24), aOut);
		else
			aOut.Format(_L("%02d"), MinuteAt(d.Minute(), aStep));
		}
	static TInt MinuteAt(TInt aMinute, TInt aStep) { return aStep ? Round(aMinute / 5 + aStep, 12) * 5 : aMinute; }
	void TurnWheel(TInt aWheel, TInt aBy)
		{
		if (!aBy)
			return;
		if (aWheel == EDay)
			{
			iNow.iStart += TTimeIntervalDays(aBy);
			return;
			}
		TDateTime d = iNow.iStart.DateTime();
		if (aWheel == EHour)
			d.SetHour(Round(d.Hour() + aBy, 24));
		else
			d.SetMinute(MinuteAt(d.Minute(), aBy));
		iNow.iStart = TTime(d);
		}
	void WheelTaken() { TakeField(); }

	// ---- pages -------------------------------------------------------------------------------------------------------------------------------------------------
	void Go(TPage aPage)
		{
		Still();
		CloseField();
		if (iPage == EWeek)
			iWeekAt = iScroll;
		iPage = aPage;
		iSel = -1;
		iScroll = 0;
		if (iPage == EWeek)
			{
			if (iWeekAt < 0)		// the first time: from the hour before this one on
				{
				TTime t;
				t.HomeTime();
				iWeekAt = Max(0, Min(t.DateTime().Hour() - 1, 8)) * HourH();
				}
			iScroll = Min(iWeekAt, MaxScroll());
			}
		iRoll->Free();
		DrawNow();
		}
	TBool StepBack()
		{
		if (iPage == ENotes)
			{
			Noted(EFalse);
			return ETrue;
			}
		if (iPage != EEntry)
			return EFalse;
		if (iField)
			TakeField();
		else
			Go(iMode);
		return ETrue;
		}
	void New(TInt aHour = -1)
		{
		iNow = TEtCalDraft();
		TTime t;
		t.HomeTime();
		const TTime day = iPage == EList ? Today() : iChosen;
		const TInt hour = aHour >= 0 ? aHour : day == Today() ? Min(23, t.DateTime().Hour() + 1) : 9;
		iNow.iStart = day + TTimeIntervalHours(hour);
		if (iPage == ETodo)
			{
			iNow.iTodo = iNow.iAllDay = ETrue;
			iNow.iStart = Today();
			}
		Go(EEntry);
		}
	void Open(TInt aRow)
		{
		iPicked = iItems[aRow]->iStart;
		TRAPD(r, iCal->ReadL(iItems[aRow]->iId, iNow));
		if (r == KErrNone)
			Go(EEntry);
		else
			iNote.Format(_L("Not opened (%d)"), r);
		if (r == KErrNone && iNow.iRepeat != TEtCalDraft::ENever)
			iNote = _L("Changes apply to every repetition");
		DrawNow();
		}
	void Save()
		{
		TakeField();
		TRAPD(r, iError == KErrNone ? iCal->SaveL(iNow) : User::Leave(iError));
		RDebug::Printf("PH: [etesiancalendar] saved, to-do %d, all day %d, reminder %d, repeat %d: %d", iNow.iTodo, iNow.iAllDay, iNow.iAlarm, iNow.iRepeat, r);
		if (r == KErrNone)
			{
			if (!iNow.iTodo)
				iChosen = CEtCal::Midnight(iNow.iStart);
			Load();
			Go(iMode);
			}
		else
			{
			iNote.Format(_L("Not saved (%d)"), r);
			DrawNow();
			}
		}
	void Redraw()
		{
		iRoll->Stale();
		DrawBand();
		}

	// ---- the notes ---------------------------------------------------------------------------------------------------------------------------------------------
	void NotesL()
		{
		TakeField();
		Go(ENotes);
		OpenFieldL(iNow.iNotes, TEtCalDraft::KNotes, EAknEditorTextCase);
		DrawNow();
		}
	void Noted(TBool aTake)
		{
		if (aTake && iField)
			{
			iField->GetText(iNow.iNotes);
			while (iNow.iNotes.Length() && iNow.iNotes[iNow.iNotes.Length() - 1] <= ' ')
				iNow.iNotes.SetLength(iNow.iNotes.Length() - 1);
			}
		Go(EEntry);
		}
	TRect NotesRect() const { return TRect(Sc(11), iHeadH + Sc(8), iW - Sc(11), iH - iToolH - Sc(8)); }
	TBool FieldTall() const { return iPage == ENotes; }

	// ---- title and place ---------------------------------------------------------------------------------------------------------------------------------------
	TBool FieldWanted() const { return iPage >= EEntry; }
	TRect FieldBox() const { if (iPage == ENotes) return NotesRect(); TRect r(Part(iFieldPart)); r.iTl.iX += Sc(58); return r; }
	TBool Rolls() const { return !iField; }
	TDes& Words(TInt aPart) { return aPart == ETitle ? iNow.iTitle : iNow.iPlace; }
	void WriteL(TInt aPart)
		{
		if (iField && iFieldPart == aPart)
			return;
		TakeField();
		iFieldPart = aPart;
		OpenFieldL(Words(aPart), Words(aPart).MaxLength(), EAknEditorTextCase);
		DrawNow();
		}
	void TakeField()
		{
		if (!iField)
			return;
		TBuf<100> t;
		iField->GetText(t);
		t.TrimAll();
		Words(iFieldPart) = t;
		CloseField();
		iRoll->Stale();
		DrawNow();
		}

	// ---- words -------------------------------------------------------------------------------------------------------------------------------------------------
	static void LengthText(TInt aMinutes, TDes& aOut)
		{
		const TInt h = aMinutes / 60, m = aMinutes % 60;
		if (!aMinutes)
			aOut = _L("None");
		else if (h && m)
			aOut.Format(_L("%d h %d min"), h, m);
		else if (h)
			aOut.Format(_L("%d h"), h);
		else
			aOut.Format(_L("%d min"), m);
		}
	void AlarmText(TInt aMinutes, TDes& aOut) const
		{
		if (aMinutes == TEtCalDraft::KNoAlarm)
			aOut = _L("None");
		else if (iNow.iAllDay)		// counted from midnight
			{
			const TTime at = CEtCal::Midnight(iNow.iStart) - TTimeIntervalMinutes(aMinutes);
			TRAP_IGNORE(at.FormatL(aOut, _L("%F%*E %*D %*N, %-B%J%:1%T%+B")));
			}
		else if (!aMinutes)
			aOut = _L("When it begins");
		else if (aMinutes < 0)
			{
			LengthText(-aMinutes, aOut);
			aOut.Append(_L(" after"));
			}
		else
			{
			if (aMinutes % 1440 == 0)
				aOut.Format(aMinutes == 1440 ? _L("%d day") : _L("%d days"), aMinutes / 1440);
			else
				LengthText(aMinutes, aOut);
			aOut.Append(_L(" before"));
			}
		}
	static TPtrC RepeatText(TInt a)
		{
		switch (a)
			{
		case TEtCalDraft::ENever: return _L("Never");
		case TEtCalDraft::EDaily: return _L("Every day");
		case TEtCalDraft::EWorkdays: return _L("Workdays");
		case TEtCalDraft::EWeekly: return _L("Every week");
		case TEtCalDraft::EFortnightly: return _L("Every two weeks");
		case TEtCalDraft::EMonthly: return _L("Every month");
		case TEtCalDraft::EYearly: return _L("Every year");
		default: return _L("Other");
			}
		}
	static TPtrC PriorityText(TInt a) { return a == TEtCalDraft::EHigh ? _L("High") : a == TEtCalDraft::ELow ? _L("Low") : _L("Normal"); }
	void DueText(const CEtCalItem& aE, TDes& aOut) const
		{
		if (!aE.iDated)
			aOut = _L("No date");
		else if (aE.iStart == Today())
			aOut = _L("Today");
		else if (aE.iStart == Today() + TTimeIntervalDays(1))
			aOut = _L("Tomorrow");
		else
			TRAP_IGNORE(aE.iStart.FormatL(aOut, _L("%F%*E %*D %*N %Y")));
		if (aE.iPriority == TEtCalDraft::EHigh || aE.iPriority == TEtCalDraft::ELow)
			aOut.Append(aE.iPriority == TEtCalDraft::EHigh ? _L(", high priority") : _L(", low priority"));
		}
	enum { KLengths = 8, KAlarms = 7, KDayAlarms = 4 };
	enum { KDayLengths = 8 };
	static TInt DaysAt(TInt i) { static const TInt k[] = { 1, 2, 3, 4, 5, 6, 7, 14 }; return k[i]; }
	static void DaysText(TInt aDays, TDes& aOut) { aOut.Format(aDays == 1 ? _L("%d day") : _L("%d days"), aDays); }
	static TInt LengthAt(TInt i) { static const TInt k[] = { 0, 15, 30, 60, 90, 120, 240, 480 }; return k[i]; }
	TInt Alarms() const { return iNow.iAllDay ? TInt(KDayAlarms) : TInt(KAlarms); }
	TInt AlarmAt(TInt i) const
		{
		static const TInt k[] = { TEtCalDraft::KNoAlarm, 0, 5, 15, 30, 60, 1440 }, day[] = { TEtCalDraft::KNoAlarm, 360, 720, 1440 + 360 };
		return iNow.iAllDay ? day[i] : k[i];
		}

	// ---- drawing -----------------------------------------------------------------------------------------------------------------------------------------------
	void DrawFrame(CWindowGc& aGc) const
		{
		if (iPage == ENotes)
			{
			Head(aGc, iNow.iTitle.Length() ? TPtrC(iNow.iTitle) : TPtrC(_L("Notes")));
			CEtView::Go(aGc, _L("Done"));
			}
		else if (iPage == EEntry)
			{
			Head(aGc, iNow.iTodo ? (iNow.iId ? _L("To-do") : _L("New to-do")) : iNow.iId ? _L("Entry") : _L("New entry"));
			CEtView::Go(aGc, _L("Save"));
			if (iNow.iId)
				Key(aGc, RightKey(), EBin);
			}
		else
			{
			TBuf<64> t;
			if (iPage == EWeek)
				DrawNames(aGc);
			else if (iPage == EList)
				Head(aGc, _L("Coming days"));
			else if (iPage == ETodo)
				Head(aGc, _L("To-do"));
			else
				{
				DrawMonth(aGc);
				TRAP_IGNORE(iChosen.FormatL(t, _L("%F%E %*D %N")));
				Text(aGc, EFRow, t, DayHead(), KRgbWhite);
				}
			for (TInt i = EMonth; i <= ETodo; i++)
				DrawViewKey(aGc, i);
			Key(aGc, RightKey(), EPlus);
			}
		Key(aGc, LeftKey(), EBack);
		}
	// a month, a week, a list, the to-dos: nine tiles, three columns, three lines, a tick
	void DrawViewKey(CBitmapContext& aGc, TInt aView) const
		{
		const TRect r = ViewKey(aView);
		const TBool on = aView == iPage;
		if (on)
			KeyGround(aGc, r);
		const TRgb c = EtRgb(on ? KOrange : KEtDim);
		const TInt u = Max(2, Sc(5)), gap = Max(1, Sc(2)), all = 3 * u + 2 * gap;
		const TPoint o(r.iTl.iX + (r.Width() - all) / 2, r.iTl.iY + (r.Height() - all) / 2);
		if (aView == ETodo)
			{
			Box(aGc, TRect(o, TSize(all, all)), c, c, ETrue);
			return;
			}
		for (TInt i = 0; i < 3; i++)
			{
			const TInt at = i * (u + gap);
			if (aView == EWeek)
				iShapes->Fill(aGc, TRect(o + TPoint(at, 0), TSize(u, all)), Sc(1), c);
			else if (aView == EList)
				{
				iShapes->Fill(aGc, TRect(o + TPoint(0, at), TSize(u, u)), Sc(1), c);
				iShapes->Fill(aGc, TRect(o + TPoint(u + gap, at), TSize(all - u - gap, u)), Sc(1), c);
				}
			else
				for (TInt j = 0; j < 3; j++)
					iShapes->Fill(aGc, TRect(o + TPoint(at, j * (u + gap)), TSize(u, u)), Sc(1), c);
			}
		}
	// the box of a to-do, with a tick if it is done
	TRect BoxRect(const TRect& aRow) const { const TInt s = Sc(22); return TRect(TPoint(aRow.iTl.iX + Sc(14), aRow.iTl.iY + (aRow.Height() - s) / 2), TSize(s, s)); }
	void Box(CBitmapContext& aGc, const TRect& aR, TRgb aFrame, TRgb aTick, TBool aDone) const
		{
		static const TInt8 tick[] = { 26, 52, 43, 69, 75, 32 };
		iShapes->Outline(aGc, aR, aR.Width() * 28 / 100, Max(1, Sc(3) / 2), aFrame);
		if (aDone)
			Way(aGc, aR, tick, 3, Sc(2), aTick);
		}
	TRect Arrow(TBool aRight) const { return aRight && iPage == EWeek ? TRect(iW - Sc(11) - iHeadH, 0, iW - Sc(11), iHeadH) : ArrowRect(aRight); }
	void DrawTitle(CBitmapContext& aGc, const TDesC& aText) const
		{
		static const TInt8 left[] = { 57, 34, 43, 50, 57, 66 }, right[] = { 43, 34, 57, 50, 43, 66 };
		Way(aGc, Arrow(EFalse), left, 3, Sc(2), EtRgb(KOrange));
		Way(aGc, Arrow(ETrue), right, 3, Sc(2), EtRgb(KOrange));
		Text(aGc, EFHead, aText, TRect(Arrow(EFalse).iBr.iX, 0, Arrow(ETrue).iTl.iX, iHeadH), KRgbWhite, CGraphicsContext::ECenter);
		}
	// the days of the week with their entries of the whole day
	void DrawNames(CBitmapContext& aGc) const
		{
		const TTime first = Week(), today = Today(), last = first + TTimeIntervalDays(6);
		const TBool one = first.DateTime().Month() == last.DateTime().Month();
		TBuf<64> t, to;
		TRAP_IGNORE(first.FormatL(t, one ? _L("%F%*D") : _L("%F%*D %*N")); last.FormatL(to, _L("%F%*D %*N %Y")));
		t.Append(' ');
		t.Append(0x2013);
		t.Append(' ');
		t.Append(to);
		DrawTitle(aGc, t);
		const TLocale l;
		for (TInt i = 0; i < 7; i++)
			{
			const TTime day = first + TTimeIntervalDays(i);
			const TInt d = Round(l.StartOfWeek() + i, 7), s = Sc(24);
			const TRect c = Column(i);
			Text(aGc, EFLetter, TDayNameAbb(TDay(d)), TRect(c.iTl.iX, iHeadH, c.iBr.iX, iHeadH + Sc(16)), EtRgb((l.WorkDays() >> d) & 1 ? KEtFaint : KOrange), CGraphicsContext::ECenter);
			const TRect plate(TPoint(c.Center().iX - s / 2, iHeadH + Sc(17)), TSize(s, s));
			if (day == today)
				iShapes->Fill(aGc, plate, s * 30 / 100, EtRgb(KOrange));
			if (day == iChosen)
				iShapes->Outline(aGc, plate, s * 30 / 100, Max(1, Sc(3) / 2), day == today ? KRgbWhite : EtRgb(KEtAccent));
			t.Num(day.DateTime().Day() + 1);
			Text(aGc, day == today ? EFRow : EFBody, t, plate, KRgbWhite, CGraphicsContext::ECenter);
			}
		for (TInt i = 0; i < iItems.Count(); i++)
			if (iItems[i]->iAllDay && iItems[i]->iLane < KAllRows)
				DrawBlock(aGc, i, KOrange, 0x5A2A14);
		}
	void DrawBlock(CBitmapContext& aGc, TInt aRow, TUint32 aColour, TUint32 aGround) const
		{
		const TRect r = Block(aRow);
		const CEtCalItem& e = *iItems[aRow];
		iShapes->Fill(aGc, r, Sc(4), EtRgb(aRow == iSel || aRow == iHeld ? KEtAccent : aGround));
		iShapes->Fill(aGc, TRect(r.iTl.iX, r.iTl.iY, r.iTl.iX + Max(1, Sc(3)), r.iBr.iY), Max(1, Sc(1)), EtRgb(aColour));
		// as many lines as there is room for
		const TInt line = iF[EFSum]->AscentInPixels() + iF[EFSum]->DescentInPixels();
		TRect at(r.iTl.iX + Sc(5), r.iTl.iY + Max(0, Min(Sc(2), (r.Height() - line) / 2)), r.iBr.iX - Sc(1), 0);
		TPtrC rest(e.iTitle.Length() ? TPtrC(e.iTitle) : TPtrC(_L("Calendar entry")));
		while (rest.Length())
			{
			at.iBr.iY = at.iTl.iY + line;
			const TBool end = at.iBr.iY + line > r.iBr.iY;
			TInt n = Max(1, iF[EFSum]->TextCount(rest, at.Width()));
			if (n < rest.Length())
				{
				const TInt space = rest.Left(n + 1).LocateReverse(' ');
				if (space > 0)
					n = space;
				}
			Text(aGc, EFSum, end ? rest : rest.Left(n), at, KRgbWhite);
			if (end)
				break;
			rest.Set(rest.Mid(n));
			while (rest.Length() && rest[0] == ' ')
				rest.Set(rest.Mid(1));
			at.iTl.iY += line;
			}
		}
	void DrawHours(CBitmapContext& aGc, const TRect& aStrip) const
		{
		const TInt top = Band().iTl.iY - iScroll, thin = Max(1, Sc(1));
		TBuf<16> t;
		for (TInt h = 0; h < 24; h++)
			{
			const TInt y = top + h * HourH();
			if (y >= aStrip.iBr.iY || y + HourH() <= aStrip.iTl.iY)
				continue;
			Bar(aGc, TRect(HoursW(), y, iW, y + thin), EtRgb(KEtField));
			HourText(h, t);
			Text(aGc, EFSum, t, TRect(0, y, HoursW() - Sc(5), y + Sc(18)), EtRgb(KEtFaint), CGraphicsContext::ERight);
			}
		for (TInt i = 0; i < 7; i++)
			Bar(aGc, TRect(TPoint(Column(i).iTl.iX, aStrip.iTl.iY), TSize(thin, aStrip.Height())), EtRgb(KEtField));
		for (TInt i = 0; i < iItems.Count(); i++)
			if (!iItems[i]->iAllDay && Block(i).Intersects(aStrip))
				DrawBlock(aGc, i, KEtAccent, KEtHeld);
		const TTime first = Week(), today = Today();
		for (TInt i = 0; i < 7; i++)
			if (first + TTimeIntervalDays(i) == today)
				{
				TTime now;
				now.HomeTime();
				const TDateTime d = now.DateTime();
				const TInt y = top + Minutes(d.Hour() * 60 + d.Minute());
				Bar(aGc, TRect(Column(i).iTl.iX, y, Column(i).iBr.iX, y + Max(1, Sc(2))), EtRgb(KOrange));
				}
		}
	void DrawMonth(CBitmapContext& aGc) const
		{
		TBuf<64> t;
		TRAP_IGNORE(iChosen.FormatL(t, _L("%F%N %Y")));
		DrawTitle(aGc, t);
		const TLocale l;
		const TTime first = First(), today = Today();
		const TInt month = iChosen.DateTime().Month();
		for (TInt i = 0; i < 7; i++)
			{
			const TInt d = Round(l.StartOfWeek() + i, 7);
			const TRect c = DayRect(i);
			Text(aGc, EFLetter, TDayNameAbb(TDay(d)), TRect(c.iTl.iX, iHeadH, c.iBr.iX, GridY()), EtRgb((l.WorkDays() >> d) & 1 ? KEtFaint : KOrange), CGraphicsContext::ECenter);
			}
		for (TInt i = 0; i < KCells; i++)
			{
			const TTime day = first + TTimeIntervalDays(i);
			const TRect c = DayRect(i);
			const TInt s = Min(c.Width(), c.Height()) - Sc(2);
			const TRect plate(c.Center() - TPoint(s / 2, s / 2), TSize(s, s));
			const TBool now = day == today, in = day.DateTime().Month() == month;
			if (now)
				iShapes->Fill(aGc, plate, s * 30 / 100, EtRgb(KOrange));
			if (day == iChosen)
				iShapes->Outline(aGc, plate, s * 30 / 100, Sc(2), now ? KRgbWhite : EtRgb(KEtAccent));
			t.Num(day.DateTime().Day() + 1);
			Text(aGc, now ? EFRow : EFBody, t, plate, now || in ? KRgbWhite : EtRgb(0x6A6A6A), CGraphicsContext::ECenter);
			if (iHas[i])
				{
				const TInt d = Max(2, Sc(4));
				iShapes->Fill(aGc, TRect(TPoint(c.Center().iX - d / 2, plate.iBr.iY - Sc(4) - d / 2), TSize(d, d)), d / 2, now ? KRgbWhite : EtRgb(KEtAccent));
				}
			}
		}
	void DrawPage(CBitmapContext& aGc, const TRect& aStrip) const
		{
		if (iPage == ENotes)
			{
			iShapes->Ends(aGc, NotesRect(), Sc(22), 0, EtRgb(KEtField));
			return;
			}
		if (iPage == EEntry)
			{
			DrawEntry(aGc);
			return;
			}
		if (iPage == EWeek)
			{
			DrawHours(aGc, aStrip);
			return;
			}
		if (!iItems.Count())
			{
			Text(aGc, EFHead, iError != KErrNone ? _L("The calendar cannot be opened") : iPage == ETodo ? _L("Nothing to do") : _L("No events"), Band(), EtRgb(KEtFaint), CGraphicsContext::ECenter);
			return;
			}
		for (TInt i = 0; i < iItems.Count(); i++)
			{
			const TRect r = RowRect(i);
			const CEtCalItem& e = *iItems[i];
			const TRect head(r.iTl.iX + Sc(11), r.iTl.iY - GroupH(), r.iBr.iX - Sc(11), r.iTl.iY);
			if (iPage == EList && (!i || iItems[i - 1]->iDay != e.iDay) && head.Intersects(aStrip))
				{
				TBuf<64> d;
				if (e.iDay > 1)
					{ TRAP_IGNORE((iListFrom + TTimeIntervalDays(e.iDay)).FormatL(d, _L("%F%E %*D %N"))); }
				else
					d = e.iDay ? _L("Tomorrow") : _L("Today");
				Text(aGc, EFLetter, d, TRect(head.iTl.iX, head.iTl.iY + Sc(8), head.iBr.iX, head.iBr.iY), EtRgb(e.iDay ? KEtDim : KOrange));
				}
			if (!r.Intersects(aStrip))
				continue;
			if (i == iSel || i == iHeld)
				iShapes->Ends(aGc, TRect(r.iTl.iX + Sc(4), r.iTl.iY + Sc(2), r.iBr.iX - Sc(4), r.iBr.iY - Sc(2)), Sc(22), 0, EtRgb(i == iHeld ? KEtHeld : KEtField));
			TBuf<160> t;
			if (iPage == ETodo)
				{
				const TRect b = BoxRect(r);
				Box(aGc, b, EtRgb(e.iDone ? KEtFaint : KEtAccent), EtRgb(KEtAccent), e.iDone);
				const TInt from = b.iBr.iX + Sc(14), to = r.iBr.iX - Sc(14);
				Text(aGc, EFRow, e.iTitle.Length() ? TPtrC(e.iTitle) : TPtrC(_L("To-do")), TRect(from, r.iTl.iY + Sc(6), to, r.iTl.iY + Sc(27)), e.iDone ? EtRgb(KEtDim) : KRgbWhite);
				DueText(e, t);
				Text(aGc, EFSum, t, TRect(from, r.iTl.iY + Sc(27), to, r.iTl.iY + Sc(45)), EtRgb(!e.iDone && e.iDated && e.iStart < Today() ? KOrange : KEtDim));
				continue;
				}
			iShapes->Fill(aGc, TRect(TPoint(r.iTl.iX + Sc(11), r.iTl.iY + Sc(10)), TSize(Sc(4), RowH() - Sc(20))), Sc(2), EtRgb(e.iAllDay ? KOrange : KEtAccent));
			const TInt x = r.iTl.iX + Sc(24), end = r.iBr.iX - Sc(14);
			Text(aGc, EFRow, e.iTitle.Length() ? TPtrC(e.iTitle) : TPtrC(_L("Calendar entry")), TRect(x, r.iTl.iY + Sc(6), end, r.iTl.iY + Sc(27)), KRgbWhite);
			When(e, t);
			if (e.iPlace.Length())
				{
				t.Append(_L(", "));
				t.Append(e.iPlace);
				}
			Text(aGc, EFSum, t, TRect(x, r.iTl.iY + Sc(27), end, r.iTl.iY + Sc(45)), EtRgb(KEtDim));
			}
		}
	static void When(const CEtCalItem& aE, TDes& aOut)
		{
		if (aE.iAllDay)
			{
			aOut = _L("All day");
			return;
			}
		TBuf<24> to;
		TRAP_IGNORE(aE.iStart.FormatL(aOut, _L("%-B%J%:1%T%+B")));
		if (aE.iEnd <= aE.iStart)
			return;
		TRAP_IGNORE(aE.iEnd.FormatL(to, _L("%-B%J%:1%T%+B")));
		aOut.Append(' ');
		aOut.Append(0x2013);
		aOut.Append(' ');
		aOut.Append(to);
		}
	void DrawEntry(CBitmapContext& aGc) const
		{
		for (TInt i = 0; i < Wheels(); i++)
			DrawWheel(aGc, i, iSel == i);
		for (TInt p = ETitle; p < EParts; p++)
			{
			if (!There(p))
				continue;
			const TRect r = Part(p);
			iShapes->Ends(aGc, r, Sc(22), 0, EtRgb(p == iHeld ? KEtHeld : KEtField));
			if (p == iSel)
				iShapes->Ends(aGc, r, Sc(22), Sc(2), EtRgb(KEtAccent));
			const TBool words = p <= EPlace;
			const TInt x = r.iTl.iX + Sc(words ? 72 : 94);
			static const TInt at[] = { ETitle, EPlace, EAllDay, ELength, EAlarm, ERepeat };
			TPtrC name(p == at[0] ? _L("Title") : p == at[1] ? _L("Place") : p == at[2] ? (iNow.iTodo ? _L("On a day") : _L("All day")) : p == at[3] ? _L("Length") : p == at[4] ? _L("Reminder") : p == ENote ? _L("Notes") : iNow.iTodo ? _L("Priority") : _L("Repeat"));
			Text(aGc, EFSum, name, TRect(r.iTl.iX + Sc(14), r.iTl.iY, x, r.iBr.iY), EtRgb(KEtDim));
			if (p == EAllDay)
				{
				DrawSwitch(aGc, TRect(TPoint(r.iBr.iX - Sc(56), r.iTl.iY + (r.Height() - Sc(28)) / 2), TSize(Sc(46), Sc(28))), iNow.iTodo ? iNow.iDated : iNow.iAllDay);
				continue;
				}
			if (words && iField && iFieldPart == p)
				continue;
			TBuf<100> t;
			if (p == ETitle)
				t = iNow.iTitle;
			else if (p == EPlace)
				t = iNow.iPlace;
			else if (p == ELength)
				{
				if (iNow.iAllDay)
					DaysText(iNow.iDays, t);
				else
					LengthText(iNow.iMinutes, t);
				}
			else if (p == ENote)
				{
				t = iNow.iNotes.Left(t.MaxLength());		// its lines one after the other
				for (TInt i = 0; i < t.Length(); i++)
					if (t[i] < ' ' || t[i] == 0x2028 || t[i] == 0x2029)
						t[i] = ' ';
				}
			else if (p == EAlarm)
				AlarmText(iNow.iAlarm, t);
			else
				t = iNow.iTodo ? PriorityText(iNow.iPriority) : RepeatText(iNow.iRepeat);
			Text(aGc, EFBody, t, TRect(x, r.iTl.iY, r.iBr.iX - Sc(14), r.iBr.iY), KRgbWhite);
			}
		}
	void DrawSwitch(CBitmapContext& aGc, const TRect& aR, TBool aOn) const
		{
		iShapes->Fill(aGc, aR, Sc(9), EtRgb(aOn ? KEtAccent : 0x454545));
		const TInt gap = Sc(3), s = aR.Height() - 2 * gap;
		iShapes->Fill(aGc, TRect(TPoint(aOn ? aR.iBr.iX - gap - s : aR.iTl.iX + gap, aR.iTl.iY + gap), TSize(s, s)), Sc(7), EtRgb(0xF0F0F0));
		}

	// ---- touches and keys --------------------------------------------------------------------------------------------------------------------------------------
	TInt Hit(const TPoint& aP) const
		{
		if (iPage == EEntry)
			return PartAt(aP);
		for (TInt i = 0; i < iItems.Count(); i++)
			if ((iPage == EWeek ? Block(i) : RowRect(i)).Contains(aP))
				return i;
		return -1;
		}
	TInt CellAt(const TPoint& aP) const
		{
		for (TInt i = 0; i < KCells; i++)
			if (DayRect(i).Contains(aP))
				return i;
		return -1;
		}
	void AskDelete(TInt aRow)		// -1 = the one on its page
		{
		const TBool series = aRow < 0 ? iNow.iRepeat != TEtCalDraft::ENever : iItems[aRow]->iRepeats;
		iDelete = aRow < 0 ? iNow.iId : iItems[aRow]->iId;
		if (aRow >= 0)
			iPicked = iItems[aRow]->iStart;
		iSheet->Begin(series ? ESheetDeleteDay : ESheetDelete, iMode == ETodo ? _L("Delete this to-do?") : _L("Delete this entry?"));
		if (series)
			iSheet->Row(_L("Only this day"));
		iSheet->Row(series ? _L("Every repetition") : _L("Delete"));
		iSheet->Row(_L("Cancel"));
		ShowSheet();
		DrawNow();
		}
	TBool LongL(TInt aRow)
		{
		if (iPage >= EEntry || aRow < 0 || aRow >= iItems.Count())
			return EFalse;
		AskDelete(aRow);
		return ETrue;
		}
	void Use(TInt aPart)
		{
		if (aPart == ETitle || aPart == EPlace)
			{
			TRAP_IGNORE(WriteL(aPart));
			return;
			}
		if (aPart == ENote)
			{
			TRAP_IGNORE(NotesL());
			if (iNow.iLong)
				iNote = _L("Too long to be changed here");
			return;
			}
		TakeField();
		TBuf<64> t;
		TInt at = -1;
		if (aPart == EAllDay && iNow.iTodo)
			iNow.iDated = !iNow.iDated;
		else if (aPart == EAllDay)
			{
			iNow.iAllDay = !iNow.iAllDay;
			iNow.iAlarm = TEtCalDraft::KNoAlarm;		// is counted differently
			if (!iNow.iAllDay && iNow.iStart == CEtCal::Midnight(iNow.iStart))
				iNow.iStart += TTimeIntervalHours(9);
			}
		else if (aPart == ELength && iNow.iAllDay)
			{
			for (TInt i = 0; i < KDayLengths; i++)
				if (DaysAt(i) == iNow.iDays)
					at = i;
			iSheet->Begin(ESheetLength, _L("Length"), at);
			for (TInt i = 0; i < KDayLengths; i++)
				{
				DaysText(DaysAt(i), t);
				iSheet->Row(t);
				}
			ShowSheet();
			}
		else if (aPart == ELength)
			{
			for (TInt i = 0; i < KLengths; i++)
				if (LengthAt(i) == iNow.iMinutes)
					at = i;
			iSheet->Begin(ESheetLength, _L("Length"), at);
			for (TInt i = 0; i < KLengths; i++)
				{
				LengthText(LengthAt(i), t);
				iSheet->Row(t);
				}
			ShowSheet();
			}
		else if (aPart == EAlarm)
			{
			for (TInt i = 0; i < Alarms(); i++)
				if (AlarmAt(i) == iNow.iAlarm)
					at = i;
			iSheet->Begin(ESheetAlarm, _L("Reminder"), at);
			for (TInt i = 0; i < Alarms(); i++)
				{
				AlarmText(AlarmAt(i), t);
				iSheet->Row(t);
				}
			ShowSheet();
			}
		else if (aPart == ERepeat && iNow.iTodo)
			{
			iSheet->Begin(ESheetPriority, _L("Priority"), Max(TInt(TEtCalDraft::EHigh), Min(iNow.iPriority, TInt(TEtCalDraft::ELow))) - 1);
			for (TInt i = TEtCalDraft::EHigh; i <= TEtCalDraft::ELow; i++)
				iSheet->Row(PriorityText(i));
			ShowSheet();
			}
		else if (aPart == ERepeat)
			{
			iSheet->Begin(ESheetRepeat, _L("Repeat"), iNow.iRepeat < TEtCalDraft::ERepeats ? iNow.iRepeat : -1);
			for (TInt i = 0; i < TEtCalDraft::ERepeats; i++)
				iSheet->Row(RepeatText(i));
			ShowSheet();
			}
		iRoll->Stale();
		DrawNow();
		}
	void SheetPicked(TInt aSheet, TInt aRow)
		{
		if (aSheet == ESheetLength)
			{
			if (iNow.iAllDay)
				iNow.iDays = DaysAt(aRow);
			else
				iNow.iMinutes = LengthAt(aRow);
			}
		else if (aSheet == ESheetAlarm)
			iNow.iAlarm = AlarmAt(aRow);
		else if (aSheet == ESheetRepeat)
			iNow.iRepeat = aRow;
		else if (aSheet == ESheetPriority)
			iNow.iPriority = aRow + 1;
		else
			{
			const TBool day = aSheet == ESheetDeleteDay && aRow == 0, all = aSheet == ESheetDeleteDay ? aRow == 1 : aRow == 0;
			if (day || all)
				{
				TRAPD(r, day ? iCal->DeleteDayL(iDelete, iPicked) : iCal->DeleteL(iDelete));
				RDebug::Printf("PH: [etesiancalendar] deleted %s: %d", day ? "a day" : "all", r);
				Load();
				Go(iMode);
				if (r != KErrNone)
					iNote.Format(_L("Not done (%d)"), r);
				}
			}
		iRoll->Stale();
		DrawNow();
		}
	void TappedL(const TPoint& aP, TInt aHeld)
		{
		if (iPage == ENotes)
			{
			if (GoKey().Contains(aP))
				Noted(ETrue);
			return;
			}
		if (iPage == EEntry)
			{
			if (GoKey().Contains(aP))
				Save();
			else if (iNow.iId && RightKey().Contains(aP))
				AskDelete(-1);
			else if (aHeld >= ETitle && aHeld == PartAt(aP))
				Use(aHeld);
			return;
			}
		for (TInt i = EMonth; i <= ETodo; i++)
			if (ViewKey(i).Contains(aP) && ViewKey(i).Contains(iDown))
				{
				if (i != iPage)
					View(TPage(i));
				return;
				}
		if (iPage == EWeek)
			{
			TapWeek(aP, aHeld);
			return;
			}
		const TInt cell = iPage == EMonth ? CellAt(iDown) : -1, dx = aP.iX - iDown.iX;
		if (RightKey().Contains(aP) && RightKey().Contains(iDown))
			New();
		else if (aHeld >= 0)
			{
			if (aHeld == Hit(aP) && iPage == ETodo && aP.iX < Sc(48))
				Tick(aHeld);
			else if (aHeld == Hit(aP))
				Open(aHeld);
			}
		else if (iPage == EList || iPage == ETodo)
			return;
		else if (cell >= 0 && (dx > Sc(50) || dx < -Sc(50)))		// a stroke over the month
			Month(dx < 0 ? 1 : -1);
		else if (cell >= 0 && cell == CellAt(aP))
			Choose(First() + TTimeIntervalDays(cell));
		else if (ArrowRect(EFalse).Contains(aP))
			Month(-1);
		else if (ArrowRect(ETrue).Contains(aP))
			Month(1);
		else if (aP.iY < iHeadH && aP.iX < GridW())
			Choose(Today());
		}
	void Tick(TInt aRow)		// done, or not done after all
		{
		const TBool done = !iItems[aRow]->iDone;
		TRAPD(r, iCal->DoneL(iItems[aRow]->iId, done));
		RDebug::Printf("PH: [etesiancalendar] to-do %s: %d", done ? "done" : "open", r);
		Load();
		if (r != KErrNone)
			iNote.Format(_L("Not done (%d)"), r);
		iRoll->Stale();
		DrawNow();
		}
	void TapWeek(const TPoint& aP, TInt aHeld)
		{
		const TInt dx = aP.iX - iDown.iX;
		TInt day = -1;
		for (TInt i = 0; i < 7; i++)
			if (Column(i).Contains(aP) && Column(i).Contains(iDown))
				day = i;
		if (RightKey().Contains(aP) && RightKey().Contains(iDown))
			New();
		else if (iDown.iY < iH - iToolH && iDown.iY >= iHeadH && (dx > Sc(50) || dx < -Sc(50)))
			Choose(iChosen + TTimeIntervalDays(dx < 0 ? 7 : -7));
		else if (Arrow(EFalse).Contains(aP))
			Choose(iChosen - TTimeIntervalDays(7));
		else if (Arrow(ETrue).Contains(aP))
			Choose(iChosen + TTimeIntervalDays(7));
		else if (aP.iY < iHeadH)
			Choose(Today());
		else if (Hit(aP) >= 0 && (aHeld >= 0 ? aHeld : Hit(iDown)) == Hit(aP))
			Open(Hit(aP));
		else if (day >= 0 && Band().Contains(iDown) && Band().Contains(aP) && aHeld < 0)		// a free hour: something new there
			{
			iChosen = Week() + TTimeIntervalDays(day);
			New((aP.iY - Band().iTl.iY + iScroll) / HourH());
			}
		else if (day >= 0 && aP.iY < iHeadH + NamesH())
			Choose(Week() + TTimeIntervalDays(day));
		}
	// the next part of the page that is there
	TInt Next(TInt aFrom, TInt aBy) const
		{
		static const TInt8 order[] = { ETitle, EPlace, EDay, EHour, EMinute, EAllDay, ELength, EAlarm, ERepeat, ENote };
		TInt at = aBy > 0 ? -1 : TInt(EParts);
		for (TInt i = 0; aFrom >= 0 && i < EParts; i++)
			if (order[i] == aFrom)
				at = i;
		do
			at = Max(0, Min(at + aBy, EParts - 1));
		while (!There(order[at]));		// the first and the last one always are
		return order[at];
		}
	TBool KeyL(TUint c)
		{
		const TBool up = c == EKeyUpArrow, down = c == EKeyDownArrow, left = c == EKeyLeftArrow, right = c == EKeyRightArrow, enter = c == EKeyEnter || c == EKeyDevice3;
		if (iPage == ENotes)
			return EFalse;
		if (iPage == EEntry)
			{
			if (iField)
				{
				if (enter || up || down)
					TakeField();
				return enter || up || down;
				}
			if (left || right)
				iSel = Next(iSel, right ? 1 : -1);
			else if ((up || down) && iSel >= 0 && iSel <= EMinute)
				TurnWheel(iSel, down ? 1 : -1);
			else if (up || down)
				iSel = Next(iSel, down ? 1 : -1);
			else if (enter && iSel >= ETitle)
				Use(iSel);
			else if (enter)
				Save();
			else
				return EFalse;
			if (iPage == EEntry && !iSheet->Visible())
				Redraw();
			return ETrue;
			}
		if (c >= '1' && c <= '4')
			{
			if (TInt(c - '1') != iPage)
				View(TPage(c - '1'));
			}
		else if (iPage == ETodo && (left || right))
			{
			if (iSel >= 0)
				Tick(iSel);
			}
		else if (iPage == EList && (left || right))
			return ETrue;
		else if (iPage == EWeek && (up || down))		// through the entries of the week, or its hours if it has none
			{
			if (iItems.Count())
				{
				iSel = iSel < 0 && down ? 0 : Max(0, Min(iSel + (down ? 1 : -1), iItems.Count() - 1));
				const CEtCalItem& e = *iItems[iSel];
				iChosen = Week() + TTimeIntervalDays(e.iDay);
				if (!e.iAllDay)
					Show(Minutes(From(e)), Minutes(Until(e)));
				iRoll->Stale();
				DrawNow();
				}
			else
				ScrollTo(iScroll + (down ? HourH() : -HourH()));
			}
		else if ((iSel >= 0 || iPage == EList || iPage == ETodo) && (up || down))		// in the list; above its first row is the month
			{
			iSel = Min(iSel + (down ? 1 : -1), iItems.Count() - 1);
			if ((iPage == EList || iPage == ETodo) && iItems.Count())
				iSel = Max(0, iSel);
			if (iSel >= 0)
				Show(iSel ? RowTop(iSel) : 0, RowTop(iSel) + RowH());
			Redraw();
			}
		else if (up || down || left || right)
			Choose(iChosen + TTimeIntervalDays(up ? -7 : down ? 7 : left ? -1 : 1));
		else if (enter && iSel >= 0)
			Open(iSel);
		else if (enter && iPage == EMonth && iItems.Count())
			{
			iSel = 0;
			Redraw();
			}
		else if (enter)
			New();
		else
			return EFalse;
		return ETrue;
		}

	CEtCal* iCal = NULL;
	TInt iError = KErrNotReady;
	TPage iPage = EMonth, iMode = EMonth;	// what is shown; the view behind an entry's page
	TInt iGroups = 0;						// days in the list
	TInt iAllRows = 0;						// rows of entries of the whole day in the week
	TInt iWeekAt = -1;						// where the hours stood
	TTime iListFrom;						// the first day of the list
	TTime iChosen;							// midnight of the chosen day
	TBool iHas[KCells];
	RPointerArray<CEtCalItem> iItems;		// of the chosen day, the week or the coming days
	TEtCalDraft iNow;						// the entry on its page
	TInt iFieldPart = ETitle;
	TCalLocalUid iDelete = 0;
	TTime iPicked;							// when the touched repetition begins
	};

GLDEF_C TInt E32Main() { return RunEtesian<CEtCalendarView>(); }
