// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etesianclock.cpp -- Etesian Clock: the time on a dial and the alarms of the phone, in the look of the design language.
//   * the first page: the place, the dial with the date, the alarms below it (beside it on a display that lies), each with its switch;
//   * an alarm: two wheels for hour and minute, how often it rings, a label. A long press in the list deletes.
// Data: etalarms.h (the alarm server). Zones and the length of a snooze stay with the Clock application.
#include <coemain.h>
#include <e32math.h>
#include <tzlocalizer.h>
#include <tzlocalizationdatatypes.h>
#include "etalarms.h"
#include "../etesianhome/etview.h"

const TUint32 KSecondHand = 0xF26522, KMinuteHand = 0xB4B4B4, KKnob = 0xF0F0F0, KTrack = 0x454545;

class CEtClockView : public CEtView, public MEtAlarms, public MCoeForegroundObserver
	{
public:
	enum { KUid = 0xE7016B59 };
	enum TPage { EList, EAlarm };
	enum TSheet { ESheetRow = 1, ESheetRepeat, ESheetDelete };
	enum TPart { EHour, EMinute, ERepeat, ELabel, EParts };

	~CEtClockView()
		{
		iCoeEnv->RemoveForegroundObserver(*this);
		delete iTick;
		delete iAlarms;
		}
	void ConstructL(const TRect& aRect)
		{
		TRAPD(r, PlaceL());
		if (r != KErrNone)
			RDebug::Printf("PH: [etesianclock] place: %d", r);
		StartL(aRect);
		iAlarms = new (ELeave) CEtAlarms(*this);
		TRAP(iError, iAlarms->OpenL());
		if (iError != KErrNone)
			RDebug::Printf("PH: [etesianclock] the alarms do not open: %d", iError);
		iTick = CPeriodic::NewL(CActive::EPriorityStandard);
		iCoeEnv->AddForegroundObserverL(*this);
		ActivateL();
		Run();
		}

private:
	// ---- time --------------------------------------------------------------------------------------------------------------------------------------------------
	void PlaceL()
		{
		CTzLocalizer* const l = CTzLocalizer::NewLC();
		CTzLocalizedCity* const c = l->GetFrequentlyUsedZoneCityL(CTzLocalizedTimeZone::ECurrentZone);
		if (c)
			iCity = c->Name().Left(iCity.MaxLength());
		delete c;
		CleanupStack::PopAndDestroy(l);
		}
	// in step with the seconds of the clock, only while the dial can be seen
	void Run()
		{
		iTick->Cancel();
		TTime now;
		now.HomeTime();
		iTick->Start(Max(1, 1000000 - now.DateTime().MicroSecond()), 1000000, TCallBack(Tick, this));
		}
	static TInt Tick(TAny* aSelf)
		{
		CEtClockView* const v = (CEtClockView*)aSelf;
		if (v->iPage == EList && !v->iSheet->Visible())
			v->DrawNow(v->DialRect());
		return ETrue;
		}
	void HandleGainingForeground()
		{
		Run();
		DrawNow();
		}
	void HandleLosingForeground() { iTick->Cancel(); }

	// ---- measures ----------------------------------------------------------------------------------------------------------------------------------------------
	TBool Lying() const { return iW > iH; }
	TInt ListX() const { return Lying() ? iW * 47 / 100 : 0; }			// where the alarms begin
	TInt DialSize() const { return Lying() ? Min(iH - iToolH - Sc(44), ListX() - Sc(32)) : Min(iW - Sc(68), iH * 42 / 100); }
	TRect DialRect() const { const TInt s = DialSize(), w = Lying() ? ListX() : iW; return TRect(TPoint((w - s) / 2, Sc(32)), TSize(s, s)); }
	TInt RowH() const { return Sc(58); }
	TRect Band() const
		{
		if (iPage == EAlarm)
			return TRect(0, iHeadH, iW, iH - iToolH);
		return TRect(ListX(), Lying() ? iHeadH : DialRect().iBr.iY + Sc(8) + iHeadH, iW, iH - iToolH);
		}
	TInt PageHeight() const { return iPage == EList && iAlarms ? iAlarms->Count() * RowH() + Sc(8) : 0; }
	TRect RowRect(TInt aRow) const { const TRect b = Band(); const TInt y = b.iTl.iY + aRow * RowH() - iScroll; return TRect(b.iTl.iX, y, b.iBr.iX, y + RowH()); }
	TRect SwitchRect(const TRect& aRow) const { return TRect(TPoint(aRow.iTl.iX + Sc(11), aRow.iTl.iY + (aRow.Height() - Sc(28)) / 2), TSize(Sc(46), Sc(28))); }
	// the parts of an alarm's page
	TInt Cell() const { return Sc(44); }
	TRect Part(TInt aPart) const
		{
		const TInt top = iHeadH + Sc(4), wheel = 3 * Cell(), half = Lying() ? iW / 2 : iW;
		if (aPart <= EMinute)
			{
			const TInt w = (half - Sc(11) * 2 - Sc(8)) / 2;
			return TRect(TPoint(Sc(11) + aPart * (w + Sc(8)), top), TSize(w, wheel));
			}
		const TInt x = Lying() ? half : 0, y = (Lying() ? top : top + wheel + Sc(10)) + (aPart - ERepeat) * RowH();
		return TRect(TPoint(x + Sc(11), y + Sc(4)), TSize(half - Sc(22), RowH() - Sc(8)));
		}
	TInt PartAt(const TPoint& aP) const
		{
		for (TInt i = 0; i < EParts; i++)
			if (Part(i).Contains(aP))
				return i;
		return -1;
		}
	void LaidOut()
		{
		const TInt s = DialSize();
		TRAP_IGNORE(MakeLitL(iFaceBmp, iFaceMask, s, s, s / 2, EFalse, 0x3C3C3C, KNoMid, 0x1A1A1A, 0x6A6A6A, 0x393839));
		}

	// ---- pages -------------------------------------------------------------------------------------------------------------------------------------------------
	void Go(TPage aPage)
		{
		Still();
		CloseField();
		iPage = aPage;
		iSel = -1;
		iScroll = 0;
		iMoved = 0;
		iRoll->Free();		// the other page has another size
		DrawNow();
		}
	TBool StepBack()
		{
		if (iPage == EList)
			return EFalse;
		if (iField)
			TakeLabel();
		else
			Go(EList);
		return ETrue;
		}
	void AlarmsChanged()
		{
		if (iPage != EList)
			return;
		iScroll = Max(0, Min(iScroll, MaxScroll()));
		if (iSel >= iAlarms->Count())
			iSel = -1;
		iRoll->Stale();
		DrawNow();
		}
	void Open(TInt aRow)		// -1 = a new one
		{
		if (aRow >= 0)
			iNow = iAlarms->At(aRow);
		else
			{
			iNow = TEtAlarm();
			TTime t;
			t.HomeTime();
			iNow.iMinute = (t.DateTime().Hour() + 1) % 24 * 60;
			}
		Go(EAlarm);
		}
	void Save()
		{
		if (iField)
			TakeLabel();
		iNow.iOn = ETrue;
		TRAPD(r, iAlarms->SaveL(iNow));
		RDebug::Printf("PH: [etesianclock] saved %02d:%02d repeat %d: %d", iNow.iMinute / 60, iNow.iMinute % 60, iNow.iRepeat, r);
		if (r == KErrNone)
			{
			Go(EList);
			Until(iNow);
			}
		else
			iNote.Format(_L("Not saved (%d)"), r);
		DrawNow();
		}
	// how long it is until the alarm rings
	void Until(const TEtAlarm& aAlarm)
		{
		TTime now;
		now.HomeTime();
		TTimeIntervalMinutes left(0);
		if (CEtAlarms::Next(aAlarm.iMinute, aAlarm.iRepeat).MinutesFrom(now, left) != KErrNone)
			return;
		const TInt m = left.Int() + 1, days = m / 1440, h = m % 1440 / 60;
		if (days)
			iNote.Format(_L("Rings in %d d %d h"), days, h);
		else if (h)
			iNote.Format(_L("Rings in %d h %d min"), h, m % 60);
		else
			iNote.Format(_L("Rings in %d min"), m);
		}
	void Switch(TInt aRow)
		{
		const TEtAlarm a = iAlarms->At(aRow);
		TRAPD(r, iAlarms->SwitchL(a, !a.iOn));
		RDebug::Printf("PH: [etesianclock] switch %02d:%02d %s: %d", a.iMinute / 60, a.iMinute % 60, a.iOn ? "off" : "on", r);
		iNote.Zero();
		if (r != KErrNone)
			iNote.Format(_L("Not done (%d)"), r);
		else if (!a.iOn)
			Until(a);
		AlarmsChanged();
		}
	void Turn(TInt aPart, TInt aBy)
		{
		const TInt h = iNow.iMinute / 60, m = iNow.iMinute % 60;
		iNow.iMinute = aPart == EHour ? ((h + aBy) % 24 + 24) % 24 * 60 + m : h * 60 + ((m + aBy) % 60 + 60) % 60;
		}
	void Redraw()
		{
		iRoll->Stale();
		DrawBand();
		}

	// ---- the label ---------------------------------------------------------------------------------------------------------------------------------------------
	TBool FieldWanted() const { return iPage == EAlarm; }
	TRect FieldBox() const { TRect r(Part(ELabel)); r.iTl.iX += Sc(72); return r; }
	TBool Rolls() const { return !iField; }
	void LabelL()
		{
		if (iField)
			return;
		OpenFieldL(iNow.iLabel, iNow.iLabel.MaxLength(), EAknEditorTextCase);
		DrawNow();
		}
	void TakeLabel()
		{
		iField->GetText(iNow.iLabel);
		iNow.iLabel.TrimAll();
		CloseField();
		iRoll->Stale();
		DrawNow();
		}

	// ---- drawing -----------------------------------------------------------------------------------------------------------------------------------------------
	static TPtrC Repeat(TAlarmRepeatDefinition a)
		{
		switch (a)
			{
		case EAlarmRepeatDefintionRepeatDaily: return _L("Every day");
		case EAlarmRepeatDefintionRepeatWorkday: return _L("Workdays");
		case EAlarmRepeatDefintionRepeatWeekly: return _L("Every week");
		default: return _L("Once");
			}
		}
	static void Clock(TInt aMinute, TDes& aOut)
		{
		const TTime t(TDateTime(2026, EJanuary, 0, aMinute / 60, aMinute % 60, 0, 0));
		TRAP_IGNORE(t.FormatL(aOut, _L("%-B%J%:1%T%+B")));
		}
	void DrawFrame(CWindowGc& aGc) const
		{
		if (iPage == EAlarm)
			{
			Head(aGc, iNow.iId == KNullAlarmId ? _L("New alarm") : _L("Alarm"));
			Go2(aGc);
			if (iNow.iId != KNullAlarmId)
				Key(aGc, RightKey(), EBin);
			}
		else
			{
			DrawDial(aGc);
			const TInt y = Lying() ? 0 : DialRect().iBr.iY + Sc(8);
			Text(aGc, EFHead, _L("Alarms"), TRect(ListX() + Sc(11), y, iW - Sc(11), y + iHeadH), KRgbWhite);
			Key(aGc, RightKey(), EPlus);
			}
		Key(aGc, LeftKey(), EBack);
		}
	void Go2(CBitmapContext& aGc) const { CEtView::Go(aGc, _L("Save")); }
	// a point on the dial: aPart of aOf of a turn, aLong hundredths of the radius from the middle
	static TPoint Hand(const TRect& aDial, TReal aPart, TReal aOf, TInt aLong)
		{
		TReal s = 0, c = 0;
		const TReal a = aPart / aOf * 2 * KPi, l = aDial.Width() / 2.0 * aLong / 100;
		Math::Sin(s, a);
		Math::Cos(c, a);
		return aDial.Center() + TPoint((TInt)(s * l + (s < 0 ? -0.5 : 0.5)), (TInt)(-c * l + (c > 0 ? -0.5 : 0.5)));
		}
	void DrawDial(CBitmapContext& aGc) const
		{
		const TRect r = DialRect();
		TTime now;
		now.HomeTime();
		const TDateTime d = now.DateTime();
		const TInt off = User::UTCOffset().Int() / 60, o = Abs2(off);
		TBuf<64> t;
		t.Format(_L("%S GMT%c%d:%02d"), &iCity, off < 0 ? '-' : '+', o / 60, o % 60);
		t.TrimLeft();
		Text(aGc, EFSum, t, TRect(Sc(11), Sc(6), Lying() ? ListX() : iW - Sc(11), Sc(28)), EtRgb(KEtDim), CGraphicsContext::ECenter);
		aGc.BitBltMasked(r.iTl, &iFaceBmp, TRect(TPoint(0, 0), r.Size()), &iFaceMask, ETrue);
		for (TInt i = 0; i < 12; i++)
			iShapes->Line(aGc, Hand(r, i, 12, 90), Hand(r, i, 12, i % 3 ? 93 : 95), Max(1, Sc(i % 3 ? 1 : 2)), EtRgb(KEtFaint));
		t.Zero();
		TRAP_IGNORE(now.FormatL(t, _L("%*E")));
		t.UpperCase();
		const TInt x = r.iTl.iX + r.Width() * 15 / 100, y = r.Center().iY;
		Text(aGc, EFSum, t, TRect(x, y - Sc(26), r.Center().iX, y - Sc(8)), EtRgb(KEtDim));
		t.Num(d.Day() + 1);
		Text(aGc, EFName, t, TRect(x, y - Sc(8), r.Center().iX, y + Sc(24)), KRgbWhite);
		iShapes->Line(aGc, r.Center(), Hand(r, d.Minute() * 60 + d.Second(), 3600, 82), Sc(5), EtRgb(KMinuteHand));
		iShapes->Line(aGc, r.Center(), Hand(r, d.Hour() % 12 * 60 + d.Minute(), 720, 58), Sc(10), KRgbWhite);
		iShapes->Line(aGc, r.Center(), Hand(r, d.Second(), 60, 88), Max(1, Sc(1)), EtRgb(KSecondHand));
		}
	static TInt Abs2(TInt a) { return a < 0 ? -a : a; }
	void DrawSwitch(CBitmapContext& aGc, const TRect& aR, TBool aOn) const
		{
		iShapes->Fill(aGc, aR, Sc(9), EtRgb(aOn ? KEtAccent : KTrack));
		const TInt gap = Sc(3), s = aR.Height() - 2 * gap;
		iShapes->Fill(aGc, TRect(TPoint(aOn ? aR.iBr.iX - gap - s : aR.iTl.iX + gap, aR.iTl.iY + gap), TSize(s, s)), Sc(7), EtRgb(KKnob));
		}
	void DrawPage(CBitmapContext& aGc, const TRect& aStrip) const
		{
		if (iPage == EAlarm)
			{
			DrawAlarm(aGc);
			return;
			}
		if (!iAlarms || !iAlarms->Count())
			{
			Text(aGc, EFBody, iError != KErrNone ? _L("The alarms cannot be opened") : _L("No alarms"), Band(), EtRgb(KEtDim), CGraphicsContext::ECenter);
			return;
			}
		static const TInt8 on[] = { 40, 25, 60, 50, 40, 75 };
		for (TInt i = 0; i < iAlarms->Count(); i++)
			{
			const TRect r = RowRect(i);
			if (!r.Intersects(aStrip))
				continue;
			const TEtAlarm& a = iAlarms->At(i);
			if (i == iSel || i == iHeld)
				iShapes->Fill(aGc, TRect(r.iTl.iX + Sc(4), r.iTl.iY + Sc(2), r.iBr.iX - Sc(4), r.iBr.iY - Sc(2)), Sc(12), EtRgb(i == iHeld ? KEtHeld : KEtField));
			DrawSwitch(aGc, SwitchRect(r), a.iOn);
			TBuf<96> t;
			Clock(a.iMinute, t);
			const TInt x = r.iTl.iX + Sc(69), end = r.iBr.iX - Sc(40);
			Text(aGc, EFRow, t, TRect(x, r.iTl.iY + Sc(9), end, r.iTl.iY + Sc(30)), a.iOn ? KRgbWhite : EtRgb(KEtDim));
			t.Zero();
			if (a.iSnoozed && a.iOn)
				TRAP_IGNORE(a.iNext.FormatL(t, _L("Snoozed until %-B%J%:1%T%+B")));
			if (!t.Length())
				{
				t = a.iLabel.Length() ? TPtrC(a.iLabel) : TPtrC(_L("Alarm"));
				t.Append(_L(", "));
				t.Append(Repeat(a.iRepeat));
				}
			Text(aGc, EFSum, t, TRect(x, r.iTl.iY + Sc(30), end, r.iTl.iY + Sc(48)), EtRgb(KEtDim));
			Way(aGc, TRect(TPoint(r.iBr.iX - Sc(38), r.iTl.iY + (r.Height() - Sc(28)) / 2), TSize(Sc(28), Sc(28))), on, 3, Sc(2), EtRgb(KEtFaint));
			}
		}
	void DrawAlarm(CBitmapContext& aGc) const
		{
		for (TInt w = EHour; w <= EMinute; w++)
			DrawWheel(aGc, w);
		for (TInt p = ERepeat; p <= ELabel; p++)
			{
			const TRect r = Part(p);
			iShapes->Fill(aGc, r, Sc(12), EtRgb(p == iHeld ? KEtHeld : KEtField));
			if (p == iSel)
				iShapes->Outline(aGc, r, Sc(12), Sc(2), EtRgb(KEtAccent));
			Text(aGc, EFSum, p == ERepeat ? _L("Repeat") : _L("Label"), TRect(r.iTl.iX + Sc(14), r.iTl.iY, r.iTl.iX + Sc(84), r.iBr.iY), EtRgb(KEtDim));
			const TPtrC v = p == ERepeat ? Repeat(iNow.iRepeat) : iNow.iLabel.Length() ? TPtrC(iNow.iLabel) : TPtrC(_L("Alarm"));
			if (p == ERepeat || !iField)
				Text(aGc, EFBody, v, TRect(r.iTl.iX + Sc(86), r.iTl.iY, r.iBr.iX - Sc(14), r.iBr.iY), p == ELabel && !iNow.iLabel.Length() ? EtRgb(KEtFaint) : KRgbWhite);
			}
		}
	void DrawWheel(CBitmapContext& aGc, TInt aPart) const
		{
		const TRect r = Part(aPart);
		const TInt cell = Cell(), mid = r.iTl.iY + cell, h = iNow.iMinute / 60, m = iNow.iMinute % 60, off = iTurning == aPart ? iMoved : 0;
		iShapes->Fill(aGc, r, Sc(12), EtRgb(KEtField));
		iShapes->Fill(aGc, TRect(r.iTl.iX + Sc(4), mid, r.iBr.iX - Sc(4), mid + cell), Sc(10), EtRgb(iSel == aPart || iTurning == aPart ? KEtHeld : KEtLine));
		const TBool half = TLocale().TimeFormat() == ETime12;
		for (TInt i = -2; i <= 2; i++)
			{
			const TRect c(TPoint(r.iTl.iX, mid + i * cell + off), TSize(r.Width(), cell));
			const TInt away = Abs2(c.Center().iY - (mid + cell / 2));
			if (c.iTl.iY < r.iTl.iY - cell / 4 || c.iBr.iY > r.iBr.iY + cell / 4)		// a number is shown only whole
				continue;
			const TInt v = aPart == EHour ? (h + i + 24) % 24 : (m + i + 60) % 60;
			TBuf<8> t;
			if (aPart == EMinute)
				t.Format(_L("%02d"), v);
			else if (half)
				t.Format(_L("%d %S"), v % 12 ? v % 12 : 12, v < 12 ? &KAm() : &KPm());
			else
				t.Format(_L("%02d"), v);
			Text(aGc, away < cell / 2 ? EFBig : EFHead, t, c, away < cell / 2 ? KRgbWhite : EtRgb(KEtFaint), CGraphicsContext::ECenter);
			}
		}

	// ---- touches and keys --------------------------------------------------------------------------------------------------------------------------------------
	TInt Hit(const TPoint& aP) const
		{
		if (iPage == EAlarm)
			return PartAt(aP);
		const TInt row = (aP.iY - Band().iTl.iY + iScroll) / RowH();
		return row >= 0 && row < iAlarms->Count() ? row : -1;
		}
	// the finger on a wheel turns it
	TBool Grab(const TPoint& aP)
		{
		const TInt part = iPage == EAlarm ? PartAt(aP) : -1;
		if (part < 0 || part > EMinute)
			return EFalse;
		if (iField)
			TakeLabel();
		iTurning = part;
		iStart = iNow.iMinute;
		iFar = 0;
		return ETrue;
		}
	void Grabbed(const TPoint& aP)
		{
		const TInt off = aP.iY - iDown.iY, cell = Cell();
		iFar = Max(iFar, Abs2(off));
		const TInt steps = (off + (off < 0 ? -cell / 2 : cell / 2)) / cell;
		iNow.iMinute = iStart;
		Turn(iTurning, -steps);
		iMoved = off - steps * cell;
		Redraw();
		}
	void Released()
		{
		if (iFar < Sc(8))		// touched, not turned: the number above or below
			{
			iNow.iMinute = iStart;
			const TRect r = Part(iTurning);
			if (iDown.iY < r.iTl.iY + Cell())
				Turn(iTurning, -1);
			else if (iDown.iY >= r.iTl.iY + 2 * Cell())
				Turn(iTurning, 1);
			}
		iMoved = 0;
		iTurning = -1;
		iRoll->Stale();
		}
	TBool LongL(TInt aRow)
		{
		if (iPage != EList || aRow < 0 || aRow >= iAlarms->Count())
			return EFalse;
		iPicked = iAlarms->At(aRow).iId;
		TBuf<32> t;
		Clock(iAlarms->At(aRow).iMinute, t);
		iSheet->Begin(ESheetRow, t);
		iSheet->Row(_L("Delete"));
		iSheet->Row(_L("Cancel"));
		ShowSheet();
		return ETrue;
		}
	void AskRepeat()
		{
		TInt at = 0;
		while (at < 3 && Kinds(at) != iNow.iRepeat)
			at++;
		iSheet->Begin(ESheetRepeat, _L("Repeat"), Kinds(at) == iNow.iRepeat ? at : 0);
		for (TInt i = 0; i < 4; i++)
			iSheet->Row(Repeat(Kinds(i)));
		ShowSheet();
		DrawNow();
		}
	static TAlarmRepeatDefinition Kinds(TInt aAt)
		{
		static const TAlarmRepeatDefinition k[] = { EAlarmRepeatDefintionRepeatOnce, EAlarmRepeatDefintionRepeatDaily, EAlarmRepeatDefintionRepeatWorkday, EAlarmRepeatDefintionRepeatWeekly };
		return k[aAt];
		}
	void SheetPicked(TInt aSheet, TInt aRow)
		{
		if (aSheet == ESheetRepeat)
			iNow.iRepeat = Kinds(aRow);
		else if (aRow == 0)
			{
			TRAPD(r, iAlarms->DeleteL(iPicked));
			RDebug::Printf("PH: [etesianclock] deleted: %d", r);
			if (iPage == EAlarm)
				Go(EList);
			if (r != KErrNone)
				iNote.Format(_L("Not done (%d)"), r);
			AlarmsChanged();
			}
		iRoll->Stale();
		DrawNow();
		}
	void Use(TInt aPart)
		{
		if (aPart == ERepeat)
			{
			if (iField)
				TakeLabel();
			AskRepeat();
			}
		else if (aPart == ELabel)
			TRAP_IGNORE(LabelL());
		}
	void TappedL(const TPoint& aP, TInt aHeld)
		{
		if (iPage == EAlarm)
			{
			if (GoKey().Contains(aP))
				Save();
			else if (iNow.iId != KNullAlarmId && RightKey().Contains(aP))
				{
				iPicked = iNow.iId;
				iSheet->Begin(ESheetDelete, _L("Delete this alarm?"));
				iSheet->Row(_L("Delete"));
				iSheet->Row(_L("Cancel"));
				ShowSheet();
				DrawNow();
				}
			else if (aHeld >= 0 && aHeld == PartAt(aP))
				Use(aHeld);
			return;
			}
		if (RightKey().Contains(aP))
			Open(-1);
		else if (aHeld >= 0 && aHeld == Hit(aP))
			{
			if (aP.iX < Band().iTl.iX + Sc(63))
				Switch(aHeld);
			else
				Open(aHeld);
			}
		}
	TBool KeyL(TUint c)
		{
		const TBool up = c == EKeyUpArrow, down = c == EKeyDownArrow, enter = c == EKeyEnter || c == EKeyDevice3, side = c == EKeyLeftArrow || c == EKeyRightArrow;
		if (iPage == EAlarm)
			{
			if (iField)
				{
				if (enter)
					TakeLabel();
				return enter;
				}
			if (side)
				iSel = iSel < 0 ? 0 : (iSel + (c == EKeyRightArrow ? 1 : EParts - 1)) % EParts;
			else if ((up || down) && iSel >= 0 && iSel <= EMinute)
				Turn(iSel, down ? 1 : -1);
			else if (up || down)
				iSel = Max(0, Min(iSel + (down ? 1 : -1), EParts - 1));
			else if (enter && iSel >= ERepeat)
				Use(iSel);
			else if (enter)
				Save();
			else
				return EFalse;
			if (iPage == EAlarm && !iSheet->Visible())
				Redraw();
			return ETrue;
			}
		const TInt n = iAlarms->Count();
		if ((up || down) && n)
			{
			iSel = Max(0, Min(iSel + (down ? 1 : -1), n - 1));
			Show(iSel * RowH(), (iSel + 1) * RowH());
			Redraw();
			}
		else if (side && iSel >= 0)
			Switch(iSel);
		else if (enter)
			Open(iSel);
		return up || down || enter || side;
		}

	static const TDesC& KAm() { _LIT(K, "AM"); return K; }
	static const TDesC& KPm() { _LIT(K, "PM"); return K; }

	CEtAlarms* iAlarms = NULL;
	CPeriodic* iTick = NULL;
	TPage iPage = EList;
	TInt iError = KErrNone;
	TBuf<40> iCity;
	CFbsBitmap iFaceBmp, iFaceMask;
	TEtAlarm iNow;							// the alarm on its page
	TAlarmId iPicked = KNullAlarmId;
	TInt iTurning = -1, iMoved = 0, iStart = 0, iFar = 0;		// the wheel under the finger
	};

GLDEF_C TInt E32Main() { return RunEtesian<CEtClockView>(); }
