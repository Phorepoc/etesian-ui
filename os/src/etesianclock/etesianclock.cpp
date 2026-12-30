// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etesianclock.cpp -- Etesian Clock: the time on a dial and the alarms of the phone, in the look of the design language.
//   * the first page: the place, the dial with the date, the alarms below it (beside it on a display that lies), each with its switch;
//   * an alarm: two wheels for hour and minute, how often it rings, a label. A long press in the list deletes;
//   * the world clock: the time in the chosen cities, and a list with a search to add one. A long press takes one away.
// Data: etalarms.h (the alarm server), etworld.h (cities and zones). The length of a snooze stays with the Clock application.
#include <coemain.h>
#include <e32math.h>
#include <tzlocalizer.h>
#include <tzlocalizationdatatypes.h>
#include "etalarms.h"
#include "etworld.h"
#include "../etesianhome/etview.h"

const TUint32 KSecondHand = 0xF26522, KMinuteHand = 0xB4B4B4, KKnob = 0xF0F0F0, KTrack = 0x454545;

class CEtClockView : public CEtView, public MEtAlarms, public MCoeForegroundObserver
	{
public:
	enum { KUid = 0xE7016B59 };
	enum TPage { EList, EWorld, EAlarm, EFind };
	enum TSheet { ESheetRow = 1, ESheetRepeat, ESheetDelete, ESheetCity };
	enum { KQuery = 40 };
	enum TPart { EHour, EMinute, ERepeat, ELabel, EParts };

	~CEtClockView()
		{
		iCoeEnv->RemoveForegroundObserver(*this);
		delete iTick;
		delete iAlarms;
		delete iWorld;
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
		iWorld = new (ELeave) CEtWorld;
		TRAP(r, iWorld->ConstructL());
		if (r != KErrNone)
			RDebug::Printf("PH: [etesianclock] the world clock does not start: %d", r);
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
		else if (v->iPage == EWorld && !v->iSheet->Visible())
			{
			TTime now;
			now.HomeTime();
			if (now.DateTime().Minute() != v->iShown)
				v->Redraw();
			}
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
		if (iPage == EAlarm || iPage == EWorld)
			return TRect(0, iHeadH, iW, iH - iToolH);
		if (iPage == EFind)
			return TRect(0, SearchRect().iBr.iY + Sc(6), iW, iH - iToolH);
		return TRect(ListX(), Lying() ? iHeadH : DialRect().iBr.iY + Sc(8) + iHeadH, iW, iH - iToolH);
		}
	TInt Rows() const { return iPage == EList && iAlarms ? iAlarms->Count() : iPage == EWorld && iWorld ? iWorld->Count() + 1 : iPage == EFind && iWorld ? iWorld->Found() : 0; }
	TInt PageHeight() const { return iPage == EAlarm ? 0 : Rows() * RowH() + Sc(8); }
	// the two keys in the middle: the alarms, the world
	TRect ViewKey(TInt aView) const { return TRect(TPoint(iW / 2 + (aView == EList ? -iTb - Sc(5) : Sc(5)), iH - iToolH + Sc(4)), TSize(iTb, iTb)); }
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
		if (iPage == EFind)
			{
			CloseField();
			Go(EWorld);
			}
		else if (iField)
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

	// ---- the world clock ---------------------------------------------------------------------------------------------------------------------------------------
	void FindL()
		{
		iWorld->AllL();
		iQuery.Zero();
		iWorld->Find(iQuery);
		Go(EFind);
		OpenFieldL(iQuery, KQuery, EAknEditorTextCase);
		DrawNow();
		}
	void FieldChanged()
		{
		if (iPage != EFind || !iField)
			return;
		TBuf<KQuery> now;
		iField->GetText(now);
		now.TrimLeft();
		if (now == iQuery)
			return;
		iQuery = now;
		iWorld->Find(iQuery);
		iScroll = 0;
		iSel = -1;
		iRoll->Free();
		DrawNow();
		}
	void Take(TInt aRow)
		{
		const TEtCity c = iWorld->FoundAt(aRow);
		TRAPD(r, iWorld->AddL(c));
		RDebug::Printf("PH: [etesianclock] city added, zone %d: %d", c.iZone, r);
		Go(EWorld);
		iNote.Zero();
		if (r != KErrNone)
			iNote.Format(_L("Not saved (%d)"), r);
		const TInt top = iWorld->Count() * RowH();
		Show(top, top + RowH());
		Redraw();
		}
	// a day here and a day there: -1, 0 or 1
	static TInt Day(const TTime& aThere, const TTime& aHere)
		{
		const TTime zero(TInt64(0));
		return aThere.DaysFrom(zero).Int() - aHere.DaysFrom(zero).Int();
		}
	void DrawWorld(CBitmapContext& aGc, const TRect& aStrip) const
		{
		TTime here;
		here.HomeTime();
		iShown = here.DateTime().Minute();
		for (TInt i = 0; i < Rows(); i++)
			{
			const TRect r = RowRect(i);
			if (!r.Intersects(aStrip))
				continue;
			if (i == iSel || i == iHeld)
				iShapes->Ends(aGc, TRect(r.iTl.iX + Sc(4), r.iTl.iY + Sc(2), r.iBr.iX - Sc(4), r.iBr.iY - Sc(2)), Sc(22), 0, EtRgb(i == iHeld ? KEtHeld : KEtField));
			const TTime there = i ? iWorld->There(iWorld->At(i - 1).iZone) : here;
			TBuf<96> t;
			TRAP_IGNORE(there.FormatL(t, _L("%-B%J%:1%T%+B")));
			const TInt clock = iF[EFHead]->TextWidthInPixels(t), left = r.iTl.iX + Sc(14), end = r.iBr.iX - Sc(14) - clock - Sc(10);
			Text(aGc, EFHead, t, TRect(r.iBr.iX - Sc(14) - clock, r.iTl.iY, r.iBr.iX - Sc(10), r.iBr.iY), i ? KRgbWhite : EtRgb(KEtAccent));
			Text(aGc, EFRow, i ? TPtrC(iWorld->At(i - 1).iName) : iCity.Length() ? TPtrC(iCity) : TPtrC(_L("Here")), TRect(left, r.iTl.iY + Sc(9), end, r.iTl.iY + Sc(30)), KRgbWhite);
			t.Zero();
			if (i)
				{
				TTimeIntervalMinutes away(0);
				there.MinutesFrom(here, away);
				// both times were taken one after the other: a minute may lie between them
				const TInt m = (Abs2(away.Int()) + 1) / 5 * 5, day = Day(there, here);
				t = day < 0 ? TPtrC(_L("Yesterday")) : day > 0 ? TPtrC(_L("Tomorrow")) : TPtrC(_L("Today"));
				if (m)
					t.AppendFormat(m % 60 ? _L(", %c%d:%02d h") : _L(", %c%d h"), away.Int() < 0 ? 0x2212 : '+', m / 60, m % 60);
				}
			else
				t = _L("Here");
			Text(aGc, EFSum, t, TRect(left, r.iTl.iY + Sc(30), end, r.iTl.iY + Sc(48)), EtRgb(KEtDim));
			}
		}
	void DrawFound(CBitmapContext& aGc, const TRect& aStrip) const
		{
		if (!Rows())
			Text(aGc, EFBody, _L("No city found"), Band(), EtRgb(KEtDim), CGraphicsContext::ECenter);
		for (TInt i = Max(0, (aStrip.iTl.iY - Band().iTl.iY + iScroll) / RowH() - 1); i < Rows(); i++)
			{
			const TRect r = RowRect(i);
			if (r.iTl.iY >= aStrip.iBr.iY)
				break;
			if (i == iSel || i == iHeld)
				iShapes->Ends(aGc, TRect(r.iTl.iX + Sc(4), r.iTl.iY + Sc(2), r.iBr.iX - Sc(4), r.iBr.iY - Sc(2)), Sc(22), 0, EtRgb(i == iHeld ? KEtHeld : KEtField));
			const TEtCity& c = iWorld->FoundAt(i);
			Text(aGc, EFRow, c.iName, TRect(r.iTl.iX + Sc(14), r.iTl.iY + Sc(9), r.iBr.iX - Sc(14), r.iTl.iY + Sc(30)), KRgbWhite);
			Text(aGc, EFSum, c.iLand, TRect(r.iTl.iX + Sc(14), r.iTl.iY + Sc(30), r.iBr.iX - Sc(14), r.iTl.iY + Sc(48)), EtRgb(KEtDim));
			}
		}
	// a bell for the alarms, a globe for the world
	void DrawViewKey(CBitmapContext& aGc, TInt aView) const
		{
		static const TInt8 bell[] = { 26, 66, 33, 57, 33, 44, 38, 34, 50, 30, 62, 34, 67, 44, 67, 57, 74, 66, 26, 66 }, clapper[] = { 45, 74, 55, 74 },
			across[] = { 27, 50, 73, 50 }, east[] = { 50, 27, 60, 38, 62, 50, 60, 62, 50, 73 }, west[] = { 50, 27, 40, 38, 38, 50, 40, 62, 50, 73 };
		const TRect r = ViewKey(aView);
		const TBool on = aView == iPage;
		if (on)
			KeyGround(aGc, r);
		const TRgb c = EtRgb(on ? KEtAccent : KEtDim);
		const TInt pen = Sc(2);
		if (aView == EList)
			{
			Way(aGc, r, bell, 10, pen, c);
			Way(aGc, r, clapper, 2, pen, c);
			return;
			}
		const TInt w = r.Width();
		TRect g(r.iTl + TPoint(w * 26 / 100, w * 26 / 100), TSize(w * 48 / 100, w * 48 / 100));
		iShapes->Outline(aGc, g, g.Width() / 2, pen, c);
		Way(aGc, r, across, 2, pen, c);
		Way(aGc, r, east, 5, pen, c);
		Way(aGc, r, west, 5, pen, c);
		}

	// ---- the label ---------------------------------------------------------------------------------------------------------------------------------------------
	TBool FieldWanted() const { return iPage == EAlarm || iPage == EFind; }
	TRect FieldBox() const { if (iPage == EFind) return SearchRect(); TRect r(Part(ELabel)); r.iTl.iX += Sc(72); return r; }
	TInt FieldEnd() const { return iPage == EFind ? SearchRect().Height() : Sc(14); }
	TBool Rolls() const { return !iField || iPage == EFind; }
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
		else if (iPage == EFind)
			{
			Head(aGc, _L("Add a city"));
			SearchField(aGc, ETrue);
			}
		else if (iPage == EWorld)
			{
			Head(aGc, _L("World clock"));
			Key(aGc, RightKey(), EPlus);
			}
		else
			{
			DrawDial(aGc);
			const TInt y = Lying() ? 0 : DialRect().iBr.iY + Sc(8);
			Text(aGc, EFHead, _L("Alarms"), TRect(ListX() + Sc(11), y, iW - Sc(11), y + iHeadH), KRgbWhite);
			Key(aGc, RightKey(), EPlus);
			}
		if (iPage <= EWorld)
			{
			DrawViewKey(aGc, EList);
			DrawViewKey(aGc, EWorld);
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
		if (iPage != EList)
			{
			if (iPage == EWorld)
				DrawWorld(aGc, aStrip);
			else
				DrawFound(aGc, aStrip);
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
				iShapes->Ends(aGc, TRect(r.iTl.iX + Sc(4), r.iTl.iY + Sc(2), r.iBr.iX - Sc(4), r.iBr.iY - Sc(2)), Sc(22), 0, EtRgb(i == iHeld ? KEtHeld : KEtField));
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
			iShapes->Ends(aGc, r, Sc(22), 0, EtRgb(p == iHeld ? KEtHeld : KEtField));
			if (p == iSel)
				iShapes->Ends(aGc, r, Sc(22), Sc(2), EtRgb(KEtAccent));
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
		iShapes->Ends(aGc, r, Sc(22), 0, EtRgb(KEtField));
		iShapes->Ends(aGc, TRect(r.iTl.iX + Sc(4), mid, r.iBr.iX - Sc(4), mid + cell), Sc(22), 0, EtRgb(iSel == aPart || iTurning == aPart ? KEtHeld : KEtLine));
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
		return Band().Contains(aP) && row >= 0 && row < Rows() ? row : -1;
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
		if (iPage == EWorld && aRow > 0 && aRow < Rows())
			{
			iTaken = aRow - 1;
			iSheet->Begin(ESheetCity, iWorld->At(iTaken).iName);
			iSheet->Row(_L("Remove"));
			iSheet->Row(_L("Cancel"));
			ShowSheet();
			return ETrue;
			}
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
		else if (aSheet == ESheetCity)
			{
			if (aRow == 0)
				{
				TRAPD(r, iWorld->RemoveL(iTaken));
				RDebug::Printf("PH: [etesianclock] city removed: %d", r);
				iSel = -1;
				iScroll = Max(0, Min(iScroll, MaxScroll()));
				iRoll->Free();
				}
			}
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
		if (iPage == EFind)
			{
			if (SearchEnd().Contains(aP) && iField)
				iField->SetTextL(&KNullDesC());
			if (SearchRect().Contains(aP))
				{
				FieldChanged();
				DrawNow();
				}
			else if (aHeld >= 0 && aHeld == Hit(aP))
				Take(aHeld);
			return;
			}
		for (TInt i = EList; i <= EWorld; i++)
			if (ViewKey(i).Contains(aP) && ViewKey(i).Contains(iDown))
				{
				if (i != iPage)
					{
					iNote.Zero();
					Go(TPage(i));
					}
				return;
				}
		if (iPage == EWorld)
			{
			if (RightKey().Contains(aP))
				FindL();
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
		const TInt n = Rows();
		if (iPage == EFind)
			{
			if (enter && n)
				Take(Max(0, iSel));
			if (!up && !down)
				return enter;
			}
		if ((up || down) && n)
			{
			iSel = Max(0, Min(iSel + (down ? 1 : -1), n - 1));
			Show(iSel * RowH(), (iSel + 1) * RowH());
			Redraw();
			}
		else if (iPage == EWorld)
			{
			if (side)
				Go(EList);
			else if (enter)
				TRAP_IGNORE(FindL());
			}
		else if (side && iSel < 0)
			Go(EWorld);
		else if (side)
			Switch(iSel);
		else if (enter)
			Open(iSel);
		return up || down || enter || side;
		}

	static const TDesC& KAm() { _LIT(K, "AM"); return K; }
	static const TDesC& KPm() { _LIT(K, "PM"); return K; }

	CEtAlarms* iAlarms = NULL;
	CEtWorld* iWorld = NULL;
	TBuf<KQuery> iQuery;
	TInt iTaken = 0;						// the city the sheet asks about
	mutable TInt iShown = -1;				// the minute the world clock shows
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
