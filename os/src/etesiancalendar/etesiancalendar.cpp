// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etesiancalendar.cpp -- Etesian Calendar: a month with today in orange and a dot under the days that have entries, the entries of the chosen day below it (beside it on a display that lies).
// An entry has a title, a place, wheels for day, hour and minute, a length, a reminder and a repetition. Data: etcal.h (the calendar server).
#include <coemain.h>
#include "etcal.h"
#include "../etesianhome/etwheel.h"

const TUint32 KOrange = 0xF26522;

class CEtCalendarView : public CEtWheelView, public MEtCal, public MCoeForegroundObserver
	{
public:
	enum { KUid = 0xE7016B5B };
	enum TPage { EMonth, EEntry };
	enum TSheet { ESheetLength = 1, ESheetAlarm, ESheetRepeat, ESheetDelete, ESheetDeleteDay };
	enum TPart { EDay, EHour, EMinute, ETitle, EPlace, EAllDay, ELength, EAlarm, ERepeat, EParts };
	enum { KCells = 42, KNoWay = -2 };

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
	void Load()
		{
		for (TInt i = 0; i < KCells; i++)
			iHas[i] = EFalse;
		iItems.ResetAndDestroy();
		if (iError != KErrNone)
			return;
		TRAPD(r, iCal->DaysL(First(), KCells, iHas); iCal->DayL(iChosen, iItems));
		RDebug::Printf("PH: [etesiancalendar] %d entries on the day: %d", iItems.Count(), r);
		}
	void Choose(const TTime& aDay)
		{
		iChosen = aDay;
		iSel = -1;
		iScroll = 0;
		Load();
		iRoll->Stale();
		DrawNow();
		}
	void Month(TInt aBy)		// the same day of another month, its last one if it is shorter
		{
		Choose(iChosen + TTimeIntervalMonths(aBy));
		}
	void CalChanged()
		{
		Load();
		if (iPage != EMonth)
			return;
		if (iSel >= iItems.Count())
			iSel = -1;
		iScroll = Max(0, Min(iScroll, MaxScroll()));
		iRoll->Stale();
		DrawNow();
		}
	void HandleGainingForeground() { DrawNow(); }		// it may be another day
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
	TRect Band() const
		{
		if (iPage == EEntry)
			return TRect(0, iHeadH, iW, iH - iToolH);
		return TRect(Lying() ? GridW() : 0, DayHead().iBr.iY, iW, iH - iToolH);
		}
	TInt PageHeight() const { return iPage == EMonth ? iItems.Count() * RowH() + Sc(4) : 0; }
	TRect RowRect(TInt aRow) const { const TRect b = Band(); const TInt y = b.iTl.iY + aRow * RowH() - iScroll; return TRect(b.iTl.iX, y, b.iBr.iX, y + RowH()); }
	// the parts of an entry's page
	TInt LineH() const { return Sc(Lying() ? 42 : 46); }
	TInt HalfW() const { return Lying() ? iW / 2 : iW; }
	TRect Part(TInt aPart) const
		{
		const TInt top = iHeadH + Sc(4), wheels = top + 2 * LineH() + Sc(4);
		if (aPart <= EMinute)
			{
			const TInt all = HalfW() - 2 * Sc(11), day = iNow.iAllDay ? all : all * 46 / 100, w = (all - day - 2 * Sc(6)) / 2;
			const TInt x = Sc(11) + (aPart == EDay ? 0 : day + Sc(6) + (aPart - EHour) * (w + Sc(6)));
			return TRect(TPoint(x, wheels), TSize(aPart == EDay ? day : w, 3 * Cell()));
			}
		TInt x = 0, y = top + (aPart - ETitle) * LineH();
		if (aPart >= EAllDay)
			{
			x = Lying() ? HalfW() : 0;
			y = (Lying() ? top : wheels + 3 * Cell() + Sc(6)) + (aPart - EAllDay) * LineH();
			}
		return TRect(TPoint(x + Sc(11), y + Sc(3)), TSize(HalfW() - 2 * Sc(11), LineH() - Sc(6)));
		}
	TBool There(TInt aPart) const { return !iNow.iAllDay || (aPart != EHour && aPart != EMinute && aPart != ELength); }
	TInt PartAt(const TPoint& aP) const
		{
		for (TInt i = 0; i < EParts; i++)
			if (There(i) && Part(i).Contains(aP))
				return i;
		return -1;
		}

	// ---- the wheels --------------------------------------------------------------------------------------------------------------------------------------------
	TInt Wheels() const { return iPage != EEntry ? 0 : iNow.iAllDay ? 1 : 3; }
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
		iPage = aPage;
		iSel = -1;
		iScroll = 0;
		iRoll->Free();
		DrawNow();
		}
	TBool StepBack()
		{
		if (iPage == EMonth)
			return EFalse;
		if (iField)
			TakeField();
		else
			Go(EMonth);
		return ETrue;
		}
	void New()
		{
		iNow = TEtCalDraft();
		TTime t;
		t.HomeTime();
		const TInt hour = iChosen == Today() ? Min(23, t.DateTime().Hour() + 1) : 9;
		iNow.iStart = iChosen + TTimeIntervalHours(hour);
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
		RDebug::Printf("PH: [etesiancalendar] saved, all day %d, reminder %d, repeat %d: %d", iNow.iAllDay, iNow.iAlarm, iNow.iRepeat, r);
		if (r == KErrNone)
			{
			iChosen = CEtCal::Midnight(iNow.iStart);
			Load();
			Go(EMonth);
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

	// ---- title and place ---------------------------------------------------------------------------------------------------------------------------------------
	TBool FieldWanted() const { return iPage == EEntry; }
	TRect FieldBox() const { TRect r(Part(iFieldPart)); r.iTl.iX += Sc(58); return r; }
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
	enum { KLengths = 8, KAlarms = 7, KDayAlarms = 4 };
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
		if (iPage == EEntry)
			{
			Head(aGc, iNow.iId ? _L("Entry") : _L("New entry"));
			CEtView::Go(aGc, _L("Save"));
			if (iNow.iId)
				Key(aGc, RightKey(), EBin);
			}
		else
			{
			DrawMonth(aGc);
			TBuf<64> t;
			TRAP_IGNORE(iChosen.FormatL(t, _L("%F%E %*D %N")));
			Text(aGc, EFRow, t, DayHead(), KRgbWhite);
			Key(aGc, RightKey(), EPlus);
			}
		Key(aGc, LeftKey(), EBack);
		}
	void DrawMonth(CBitmapContext& aGc) const
		{
		static const TInt8 left[] = { 57, 34, 43, 50, 57, 66 }, right[] = { 43, 34, 57, 50, 43, 66 };
		Way(aGc, ArrowRect(EFalse), left, 3, Sc(2), EtRgb(KOrange));
		Way(aGc, ArrowRect(ETrue), right, 3, Sc(2), EtRgb(KOrange));
		TBuf<64> t;
		TRAP_IGNORE(iChosen.FormatL(t, _L("%F%N %Y")));
		Text(aGc, EFHead, t, TRect(ArrowRect(EFalse).iBr.iX, 0, ArrowRect(ETrue).iTl.iX, iHeadH), KRgbWhite, CGraphicsContext::ECenter);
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
		if (iPage == EEntry)
			{
			DrawEntry(aGc);
			return;
			}
		if (!iItems.Count())
			{
			Text(aGc, EFHead, iError != KErrNone ? _L("The calendar cannot be opened") : _L("No events"), Band(), EtRgb(KEtFaint), CGraphicsContext::ECenter);
			return;
			}
		for (TInt i = 0; i < iItems.Count(); i++)
			{
			const TRect r = RowRect(i);
			if (!r.Intersects(aStrip))
				continue;
			const CEtCalItem& e = *iItems[i];
			if (i == iSel || i == iHeld)
				iShapes->Fill(aGc, TRect(r.iTl.iX + Sc(4), r.iTl.iY + Sc(2), r.iBr.iX - Sc(4), r.iBr.iY - Sc(2)), Sc(12), EtRgb(i == iHeld ? KEtHeld : KEtField));
			iShapes->Fill(aGc, TRect(TPoint(r.iTl.iX + Sc(11), r.iTl.iY + Sc(10)), TSize(Sc(4), RowH() - Sc(20))), Sc(2), EtRgb(e.iAllDay ? KOrange : KEtAccent));
			TBuf<160> t;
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
			iShapes->Fill(aGc, r, Sc(12), EtRgb(p == iHeld ? KEtHeld : KEtField));
			if (p == iSel)
				iShapes->Outline(aGc, r, Sc(12), Sc(2), EtRgb(KEtAccent));
			const TBool words = p <= EPlace;
			const TInt x = r.iTl.iX + Sc(words ? 72 : 94);
			static const TInt at[] = { ETitle, EPlace, EAllDay, ELength, EAlarm, ERepeat };
			TPtrC name(p == at[0] ? _L("Title") : p == at[1] ? _L("Place") : p == at[2] ? _L("All day") : p == at[3] ? _L("Length") : p == at[4] ? _L("Reminder") : _L("Repeat"));
			Text(aGc, EFSum, name, TRect(r.iTl.iX + Sc(14), r.iTl.iY, x, r.iBr.iY), EtRgb(KEtDim));
			if (p == EAllDay)
				{
				DrawSwitch(aGc, TRect(TPoint(r.iBr.iX - Sc(56), r.iTl.iY + (r.Height() - Sc(28)) / 2), TSize(Sc(46), Sc(28))), iNow.iAllDay);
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
				LengthText(iNow.iMinutes, t);
			else if (p == EAlarm)
				AlarmText(iNow.iAlarm, t);
			else
				t = RepeatText(iNow.iRepeat);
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
		const TInt y = aP.iY - Band().iTl.iY + iScroll, row = y / RowH();
		return y >= 0 && row < iItems.Count() ? row : -1;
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
		iSheet->Begin(series ? ESheetDeleteDay : ESheetDelete, _L("Delete this entry?"));
		if (series)
			iSheet->Row(_L("Only this day"));
		iSheet->Row(series ? _L("Every repetition") : _L("Delete"));
		iSheet->Row(_L("Cancel"));
		ShowSheet();
		DrawNow();
		}
	TBool LongL(TInt aRow)
		{
		if (iPage != EMonth || aRow < 0 || aRow >= iItems.Count())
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
		TakeField();
		TBuf<64> t;
		TInt at = -1;
		if (aPart == EAllDay)
			{
			iNow.iAllDay = !iNow.iAllDay;
			iNow.iAlarm = TEtCalDraft::KNoAlarm;		// is counted differently
			if (!iNow.iAllDay && iNow.iStart == CEtCal::Midnight(iNow.iStart))
				iNow.iStart += TTimeIntervalHours(9);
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
			iNow.iMinutes = LengthAt(aRow);
		else if (aSheet == ESheetAlarm)
			iNow.iAlarm = AlarmAt(aRow);
		else if (aSheet == ESheetRepeat)
			iNow.iRepeat = aRow;
		else
			{
			const TBool day = aSheet == ESheetDeleteDay && aRow == 0, all = aSheet == ESheetDeleteDay ? aRow == 1 : aRow == 0;
			if (day || all)
				{
				TRAPD(r, day ? iCal->DeleteDayL(iDelete, iPicked) : iCal->DeleteL(iDelete));
				RDebug::Printf("PH: [etesiancalendar] deleted %s: %d", day ? "a day" : "all", r);
				Load();
				Go(EMonth);
				if (r != KErrNone)
					iNote.Format(_L("Not done (%d)"), r);
				}
			}
		iRoll->Stale();
		DrawNow();
		}
	void TappedL(const TPoint& aP, TInt aHeld)
		{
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
		const TInt cell = CellAt(iDown), dx = aP.iX - iDown.iX;
		if (RightKey().Contains(aP) && RightKey().Contains(iDown))
			New();
		else if (aHeld >= 0)
			{
			if (aHeld == Hit(aP))
				Open(aHeld);
			}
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
	// the next part of the page that is there
	TInt Next(TInt aFrom, TInt aBy) const
		{
		static const TInt8 order[] = { ETitle, EPlace, EDay, EHour, EMinute, EAllDay, ELength, EAlarm, ERepeat };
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
		if (iSel >= 0 && (up || down))		// in the list; above its first row is the month
			{
			iSel = Min(iSel + (down ? 1 : -1), iItems.Count() - 1);
			if (iSel >= 0)
				Show(iSel * RowH(), (iSel + 1) * RowH());
			Redraw();
			}
		else if (up || down || left || right)
			Choose(iChosen + TTimeIntervalDays(up ? -7 : down ? 7 : left ? -1 : 1));
		else if (enter && iSel >= 0)
			Open(iSel);
		else if (enter && iItems.Count())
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
	TPage iPage = EMonth;
	TTime iChosen;							// midnight of the chosen day
	TBool iHas[KCells];
	RPointerArray<CEtCalItem> iItems;		// of the chosen day
	TEtCalDraft iNow;						// the entry on its page
	TInt iFieldPart = ETitle;
	TCalLocalUid iDelete = 0;
	TTime iPicked;							// when the touched repetition begins
	};

GLDEF_C TInt E32Main() { return RunEtesian<CEtCalendarView>(); }
