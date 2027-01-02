// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etesianphone.cpp -- the Etesian dialler, the pilot of the shell-tagged apps. Plain CONE/Avkon, one
// custom-drawn window in the Etesian look (black, Fira Sans, lit squircle keys, page header 48 dp, bottom toolbar with the lit Back
// squircle on the left):
//   * Keypad: the number (light 32), a 3 x 4 pad of lit squircles, Call (green lit) and Backspace;
//   * Calls: the recent calls from the Logs engine (CLogViewRecent), tap = put the number in the pad;
//   * Codes run as their last '#' is typed, as in the stock Phone app, and are never dialled: *#0000# the software version
//     (SysUtil, Z:\resource\versions), *#06# the IMEI (CTelephony::GetPhoneId), *#3386633# the developer menu;
//   * Call = etesianhome/etcall.h (the stock call path: the Phone application takes the call over); without a SIM / modem the
//     result is the telephony error, shown under the number.
// It is tagged for the Etesian shell (\resource\phe\shells\etesian.apps / .hides / .assoc): Home shows it, the stock Phone app is hidden
// from the launchers, and x-epoc-url/tel goes to it; under S^3 the files name it as not belonging to the shell.
#include <e32debug.h>
#include <e32math.h>
#include <eikstart.h>
#include <aknapp.h>
#include <akndoc.h>
#include <aknappui.h>
#include <coecntrl.h>
#include <eikenv.h>
#include <eikappui.h>
#include <avkon.hrh>
#include <etel3rdparty.h>
#include <apgcli.h>
#include <apacmdln.h>
#include <sysutil.h>
#include <aknnotewrappers.h>
#include <logcli.h>
#include <logview.h>
#include <fbs.h>
#include <bitdev.h>
#include <gdi.h>
#include <w32std.h>
#include "etesianphone.hrh"
#include "../etesianhome/etshapes.h"
#include "../etesianhome/etnative.h"
#include "../etesianhome/etcall.h"
#include "../etesianhome/etlit.h"
#include "../etesianhome/etink.h"
#include "../etesianhome/etbackkey.h"
#include "../etesianhome/ettell.h"

const TUid KEtesianPhoneUid = { 0xE7016B53 };
_LIT(KFiraRegular, "Fira Sans");
_LIT(KFiraLight, "Fira Sans Light");

class CEtPhoneContainer;

// *#06#: the IMEI from the telephony server (CTelephony::GetPhoneId, asynchronous)
class CEtPhoneId : public CActive
	{
public:
	CEtPhoneId() : CActive(EPriorityStandard), iIdPckg(iId) { CActiveScheduler::Add(this); }
	~CEtPhoneId() { Cancel(); delete iTel; }
	void GetL()
		{
		if (IsActive())
			return;
		if (!iTel)
			iTel = CTelephony::NewL();
		iTel->GetPhoneId(iStatus, iIdPckg);
		SetActive();
		}
	void RunL()
		{
		RDebug::Printf("PH: [etesianphone] *#06# phone id %d", iStatus.Int());
		TBuf<64> t;
		if (iStatus.Int() == KErrNone)
			t.Copy(iId.iSerialNumber);
		else
			t.Format(_L("Not available (%d)"), iStatus.Int());
		CEikonEnv::Static()->InfoWinL(_L("Serial No."), t);
		}
	TInt RunError(TInt) { return KErrNone; }
	void DoCancel() { if (iTel) iTel->CancelAsync(CTelephony::EGetPhoneIdCancel); }
private:
	CTelephony* iTel = NULL;
	CTelephony::TPhoneIdV1 iId;
	CTelephony::TPhoneIdV1Pckg iIdPckg;
	};

// the recent calls (all lists), read from the Logs engine
class CEtCallLog : public CActive
	{
public:
	struct TEntry { TBuf<32> iNumber; TBuf<32> iName; TInt iDir; };
	CEtCallLog(CEtPhoneContainer& aOwner) : CActive(EPriorityLow), iOwner(aOwner) { CActiveScheduler::Add(this); }
	~CEtCallLog() { Cancel(); delete iView; delete iClient; iFs.Close(); iEntries.Close(); }
	void StartL()
		{
		User::LeaveIfError(iFs.Connect());
		iClient = CLogClient::NewL(iFs);
		iView = CLogViewRecent::NewL(*iClient);
		iPhase = 0;
		if (iView->SetRecentListL((TLogRecentList)-1, iStatus))
			SetActive();
		else
			Finished();
		}
	void RunL();
	void DoCancel() { if (iView) iView->Cancel(); }
	void Finished();
	RArray<TEntry> iEntries;
private:
	CEtPhoneContainer& iOwner;
	RFs iFs;
	CLogClient* iClient = NULL;
	CLogViewRecent* iView = NULL;
	TInt iPhase;
	};

enum TEtTab { ETabKeypad = 0, ETabCalls = 1 };

class CEtPhoneContainer : public CCoeControl, public MEtCaller
	{
public:
	~CEtPhoneContainer()
		{
		delete iShapes;
		delete iDial;
		delete iPhoneId;
		delete iLog;
		for (TInt i = 0; i < 9; i++)
			if (iF[i])
				iCoeEnv->ScreenDevice()->ReleaseFont(iF[i]);
		}
	void ConstructL(const TRect& aRect)
		{
		iShapes = new (ELeave) CEtShapes;
		TakeInk();
		CreateWindowL();
		SetRect(aRect);
		Window().SetPointerGrab(ETrue);
		for (TInt i = 0; i < 9; i++)
			iF[i] = NULL;
		Layout(aRect);
		iDial = new (ELeave) CEtCall(*this);
		iPhoneId = new (ELeave) CEtPhoneId;
		iLog = new (ELeave) CEtCallLog(*this);
		TRAP_IGNORE(iLog->StartL());
		ActivateL();
		}
	// the ground the user has chosen
	void TakeInk()
		{
		const TInt g = EtGroundChosen();
		if (g == iInkOf)
			return;
		iInkOf = g;
		iInk = EtInk(g);
		if (iW)
			Relayout(Rect());
		}
	TInt Sc(TInt aDp) const { return (aDp * iUnit + 160) / 320; }
	CFont* Font(const TDesC& aName, TInt aPx, TBool aBold)
		{
		TFontSpec spec = EtFontSpec(aName, aPx);
		if (aBold)
			spec.iFontStyle.SetStrokeWeight(EStrokeWeightBold);
		CFont* f = NULL;
		iCoeEnv->ScreenDevice()->GetNearestFontInPixels(f, spec);
		return f;
		}
	void Layout(const TRect& aRect)
		{
		iW = aRect.Width();
		iH = aRect.Height();
		iUnit = iW < iH ? iW : iH;
		for (TInt i = 0; i < 9; i++)
			if (iF[i])
				{
				iCoeEnv->ScreenDevice()->ReleaseFont(iF[i]);
				iF[i] = NULL;
				}
		iF[0] = Font(KFiraLight, Sc(21), EFalse);		// page header: xlarge light
		iF[1] = Font(KFiraLight, Sc(32), EFalse);		// the number
		iF[2] = Font(KFiraRegular, Sc(13), EFalse);		// small
		iF[3] = Font(KFiraRegular, Sc(16), ETrue);		// call list names: 16 bold
		iF[4] = Font(KFiraRegular, Sc(14), EFalse);		// summaries: 14 regular
		iF[5] = Font(KFiraRegular, Sc(15), ETrue);		// buttons
		iF[7] = Font(KFiraRegular, Sc(13), ETrue);		// the two parts
		// lying: the title and the tabs share a row; the number and the buttons are on the left, the pad has the right half to itself
		iLying = iW > iH;
		iHeaderH = iLying ? Sc(42) : Sc(48);
		iTabH = Sc(44);
		iToolH = Sc(iLying ? 37 : 48);
		iNumH = Sc(60);
		iTop = iLying ? iHeaderH : iHeaderH + iTabH;
		iPadX = iLying ? iW / 2 : 0;
		iPadY = iLying ? iTop + Sc(4) : iTop + iNumH;
		iSide = iLying ? iW / 2 : iW;
		// the pad: 3 x 4 squircles in what is left
		const TInt avail = iH - iPadY - (iLying ? Sc(8) : iToolH + Sc(12)) - 3 * Sc(6);
		iKey = Min(Min(avail / 4, (iW - iPadX) / 3 - Sc(16)), Sc(72));
		iF[6] = Font(KFiraLight, Min(Sc(32), iKey * 6 / 10), EFalse);		// the keys
		TRAP_IGNORE(MakeLitL(iKeyBmp, iKeyMask, iKey, iKey, 0, ETrue, iInk.padTop, KNoMid, iInk.padEnd, iInk.padRimTop, iInk.padRimEnd));
		const TSize tabs(Tabs().Size());
		TRAP_IGNORE(MakeLitL(iTabBmp[0], iTabMask, tabs.iWidth, tabs.iHeight, 0, 2, iInk.padTop, KNoMid, iInk.padEnd, iInk.padRimTop, iInk.padRimEnd));
		TRAP_IGNORE(MakeLitL(iTabBmp[1], iTabMask, tabs.iWidth, tabs.iHeight, 0, 2, iInk.fill, KNoMid, iInk.fill, iInk.fill, iInk.fill));
		const TInt tb = Sc(iLying ? 34 : 40);
		iTbSize = tb;
		iBack.Make(iUnit, iInk);
		TRAP_IGNORE(MakeLitL(iCallBmp, iCallMask, tb * 3 / 2, tb, 0, 2, 0x84C638, KNoMid, 0x509600, 0xB8E57A, 0x3E7400));
		}
	TRect KeyRect(TInt aIdx) const		// 0..11: 1 2 3 4 5 6 7 8 9 * 0 #
		{
		const TInt c = aIdx % 3, r = aIdx / 3;
		const TInt gx = (iW - iPadX - 3 * iKey) / 4, gy = Sc(6);
		return TRect(TPoint(iPadX + gx + c * (iKey + gx), iPadY + r * (iKey + gy)), TSize(iKey, iKey));
		}
	TInt KeyLeft() const { return (88 * iUnit / 320 * 2 / 3 - iTbSize + 1) / 2; }		// the middle of the key 29.33 dp from the edge
	TInt KeyTop() const { return iH - iToolH + (iToolH - iTbSize + 1) / 2; }
	TRect BackRect() const { return TRect(TPoint(KeyLeft(), KeyTop()), TSize(iTbSize, iTbSize)); }
	TRect CallRect() const { return TRect(TPoint(iSide / 2 - iTbSize * 3 / 4, KeyTop()), TSize(iTbSize * 3 / 2, iTbSize)); }
	TRect DelRect() const { return TRect(TPoint(iSide - KeyLeft() - iTbSize, KeyTop()), TSize(iTbSize, iTbSize)); }
	// Keypad | Calls: one shape, 33 dp high
	TRect Tabs() const
		{
		const TInt h = Sc(33), x = iLying ? iW / 2 : 0, y = iLying ? (iHeaderH - h) / 2 : iHeaderH;
		return TRect(x + Sc(11), y, iW - Sc(11), y + h);
		}
	TRect TabRect(TInt aTab) const
		{
		const TRect r = Tabs();
		const TInt mid = r.iTl.iX + r.Width() / 2;
		return aTab ? TRect(mid, r.iTl.iY, r.iBr.iX, r.iBr.iY) : TRect(r.iTl.iX, r.iTl.iY, mid, r.iBr.iY);
		}
	TRect NumberRect() const
		{
		const TInt y = iLying ? iTop + (iH - iToolH - iTop - iNumH) / 2 : iTop;
		return TRect(Sc(11), y, iSide - Sc(11), y + iNumH - Sc(14));
		}
	TInt RowH() const { return Sc(53); }
	TRect RowRect(TInt aIdx) const { return TRect(TPoint(0, iTop + aIdx * RowH() - iScroll), TSize(iW, RowH())); }
	TInt Baseline(const CFont* f, const TRect& r) const { return (r.Height() + f->AscentInPixels() - f->DescentInPixels()) / 2; }

	void CallResult(TInt aErr)
		{
		RDebug::Printf("PH: [etesianphone] dial result %d", aErr);
		iStatus = aErr == KErrNone ? 1 : aErr;
		DrawNow();
		}
	void LogChanged() { DrawNow(); }
	void Press(TChar aCh)
		{
		if (iNumber.Length() < 32)
			iNumber.Append(aCh);
		iStatus = 0;
		DrawNow();
		if (aCh == '#')
			RunCode();
		}
	void Backspace()
		{
		if (iNumber.Length())
			iNumber.SetLength(iNumber.Length() - 1);
		iStatus = 0;
		DrawNow();
		}
	static TInt StartDevMenu()
		{
		const TUid KDevMenuUid = { 0xE7015A00 };	// the hidden developer settings application (phedevmenu)
		RApaLsSession ls;
		TInt r = ls.Connect();
		if (r != KErrNone)
			return r;
		TApaAppInfo info;
		r = ls.GetAppInfo(info, KDevMenuUid);
		if (r == KErrNone)
			{
			CApaCommandLine* cmd = NULL;
			TRAP(r, cmd = CApaCommandLine::NewL());
			if (r == KErrNone)
				{
				TRAP(r, cmd->SetExecutableNameL(info.iFullName));
				cmd->SetCommandL(EApaCommandRun);
				TThreadId tid;
				if (r == KErrNone)
					r = ls.StartApp(*cmd, tid);
				delete cmd;
				}
			}
		ls.Close();
		return r;
		}
	// the stock Phone app's local codes (phoneparser + the Phone engine): run here, never dialled. ETrue = a code ran.
	TBool RunCode()
		{
		TInt r = KErrNone;
		if (iNumber == _L("*#3386633#"))
			{	// the developer menu's secret code ("DEVMODE" on T9), as the stock Phone app takes it
			r = StartDevMenu();
			RDebug::Printf("PH: [etesianphone] developer menu: %d", r);
			}
		else if (iNumber == _L("*#0000#"))
			{	// the software version (Z:\resource\versions\sw.txt: version, date, model) + the image's model
			TBuf<KSysUtilVersionTextLength> v;
			r = SysUtil::GetSWVersion(v);
			RDebug::Printf("PH: [etesianphone] *#0000# version %d", r);
			for (TInt i = 0; i < v.Length(); ++i)	// one line each: version, date, model (the note's line is wide enough)
				if (v[i] == '\n') v[i] = ' ';
			if (r == KErrNone || r == KErrTooBig)
				{ TRAP(r, CEikonEnv::Static()->InfoWinL(_L("Software version"), v)); }
			}
		else if (iNumber == _L("*#06#"))
			{ TRAP(r, iPhoneId->GetL()); }
		else
			return EFalse;
		iNumber.Zero();
		iStatus = r == KErrNone ? 0 : r;
		DrawNow();
		return ETrue;
		}
	void Call()
		{
		if (!iNumber.Length())
			return;
		if (RunCode())
			return;
		RDebug::Print(_L("PH: [etesianphone] dial %S"), &iNumber);
		TRAPD(e, iDial->DialL(iNumber));
		if (e != KErrNone)
			CallResult(e);
		else
			{
			iStatus = 2;
			DrawNow();
			}
		}
	void SetTab(TInt aTab) { iTab = aTab; iScroll = 0; DrawNow(); }

	void Draw(const TRect&) const
		{
		CWindowGc& gc = SystemGc();
		gc.SetPenStyle(CGraphicsContext::ENullPen);
		gc.SetBrushStyle(CGraphicsContext::ESolidBrush);
		gc.SetBrushColor(EtRgb(iInk.page));
		gc.DrawRect(Rect());
		EtBar(gc, TRect(0, iH - iToolH, iTab == ETabKeypad ? iSide : iW, iH), iInk, Max(1, Sc(1)));
		// page header: the title, large light
		const TRect hr(Sc(11), 0, iW, iHeaderH);
		gc.UseFont(iF[0]);
		gc.SetPenStyle(CGraphicsContext::ESolidPen);
		gc.SetPenColor(EtRgb(iInk.text));
		gc.DrawText(_L("Phone"), hr, Baseline(iF[0], hr), CGraphicsContext::ELeft);
		// Keypad | Calls: the chosen part is flat and has the accent colour
		gc.UseFont(iF[7]);
		for (TInt t = 0; t < 2; t++)
			{
			const TRect tr = TabRect(t);
			TRect part(tr);
			part.Move(-Tabs().iTl);
			gc.SetBrushStyle(CGraphicsContext::ENullBrush);
			gc.BitBltMasked(tr.iTl, &iTabBmp[t == iTab ? 1 : 0], part, &iTabMask, ETrue);
			gc.SetPenColor(t == iTab ? KRgbWhite : EtRgb(iInk.text));
			gc.DrawText(t == 0 ? _L("Keypad") : _L("Calls"), tr, Baseline(iF[7], tr), CGraphicsContext::ECenter);
			}
		gc.SetBrushStyle(CGraphicsContext::ENullBrush);
		if (iTab == ETabKeypad)
			DrawKeypad(gc);
		else
			DrawCalls(gc);
		// the toolbar: Back (lit squircle) on the left, Call in the middle, Backspace right
		const TRgb sign = EtRgb(iInk.sign);
		iBack.Draw(gc, *iShapes, BackRect(), iUnit, iInk, iOnBar && BackRect().Contains(iDown));
		gc.SetPenStyle(CGraphicsContext::ESolidPen);
		gc.SetPenColor(KRgbWhite);
		if (iTab == ETabKeypad)
			{
			gc.BitBltMasked(CallRect().iTl, &iCallBmp, TRect(TPoint(0, 0), CallRect().Size()), &iCallMask, ETrue);
			gc.UseFont(iF[5]);
			gc.DrawText(_L("Call"), CallRect(), Baseline(iF[5], CallRect()), CGraphicsContext::ECenter);
			TRect lip(DelRect());
			lip.Move(0, iInk.lipY * Max(1, Sc(1)));
			DrawErase(gc, lip, EtRgb(iInk.lip));
			DrawErase(gc, DelRect(), sign);
			}
		gc.DiscardFont();
		}
	// the sign of a key that takes the last digit away: a tag with a point to the left and a cross in it
	void DrawErase(CWindowGc& gc, const TRect& aR, TRgb aColour) const
		{
		const TInt w = aR.Width() * 54 / 100, h = aR.Height() * 36 / 100, s = Max(1, Sc(3) / 2);
		const TInt x0 = aR.iTl.iX + (aR.Width() - w) / 2, y0 = aR.iTl.iY + (aR.Height() - h) / 2, x1 = x0 + w, y1 = y0 + h, n = x0 + h / 2;
		iShapes->Line(gc, TPoint(n, y0), TPoint(x1, y0), s, aColour);
		iShapes->Line(gc, TPoint(x1, y0), TPoint(x1, y1), s, aColour);
		iShapes->Line(gc, TPoint(x1, y1), TPoint(n, y1), s, aColour);
		iShapes->Line(gc, TPoint(n, y1), TPoint(x0, (y0 + y1) / 2), s, aColour);
		iShapes->Line(gc, TPoint(x0, (y0 + y1) / 2), TPoint(n, y0), s, aColour);
		const TInt cx = (n + x1) / 2, cy = (y0 + y1) / 2, c = h / 5;
		iShapes->Line(gc, TPoint(cx - c, cy - c), TPoint(cx + c, cy + c), s, aColour);
		iShapes->Line(gc, TPoint(cx - c, cy + c), TPoint(cx + c, cy - c), s, aColour);
		}
	void DrawKeypad(CWindowGc& gc) const
		{
		// the number, centred, light 32 (guide: large light type); the call state under it
		const TRect nr(NumberRect());
		gc.UseFont(iF[1]);
		gc.SetPenColor(EtRgb(iInk.text));
		// a long number: its end
		TPtrC shown(iNumber);
		while (shown.Length() > 1 && iF[1]->TextWidthInPixels(shown) > nr.Width())
			shown.Set(shown.Mid(1));
		gc.DrawText(shown, nr, Baseline(iF[1], nr), CGraphicsContext::ECenter);
		gc.UseFont(iF[2]);
		gc.SetPenColor(iStatus > 1 || iStatus < 0 ? EtRgb(iInk.bad) : EtRgb(iInk.dim));
		TBuf<64> msg;
		if (iStatus == 2)
			msg.Copy(_L("Calling ..."));
		else if (iStatus == 1)
			msg.Copy(_L("Connected"));
		else if (iStatus < 0)
			msg.Format(_L("Call failed (%d)"), iStatus);
		const TRect mr(nr.iTl.iX, nr.iBr.iY, nr.iBr.iX, nr.iBr.iY + Sc(16));
		gc.DrawText(msg, mr, Baseline(iF[2], mr), CGraphicsContext::ECenter);
		gc.UseFont(iF[6]);
		for (TInt k = 0; k < 12; k++)
			{
			const TRect r = KeyRect(k);
			gc.BitBltMasked(r.iTl, &iKeyBmp, TRect(TPoint(0, 0), r.Size()), &iKeyMask, ETrue);
			gc.SetPenColor(EtRgb(iInk.text));
			TBuf<1> d;
			d.Append(KKeys[k]);
			gc.DrawText(d, r, Baseline(iF[6], r), CGraphicsContext::ECenter);
			}
		}
	void DrawCalls(CWindowGc& gc) const
		{
		const TInt n = iLog ? iLog->iEntries.Count() : 0;
		const TRect clip(0, iTop, iW, iH - iToolH);
		if (n == 0)
			{
			gc.UseFont(iF[4]);
			gc.SetPenColor(EtRgb(iInk.dim));
			gc.DrawText(_L("No recent calls"), clip, Baseline(iF[4], clip), CGraphicsContext::ECenter);
			return;
			}
		gc.SetClippingRect(clip);
		for (TInt i = 0; i < n; i++)
			{
			const TRect r = RowRect(i);
			if (r.iBr.iY < clip.iTl.iY || r.iTl.iY > clip.iBr.iY)
				continue;
			const CEtCallLog::TEntry& e = iLog->iEntries[i];
			const TRect t1(r.iTl.iX + Sc(11), r.iTl.iY, r.iBr.iX - Sc(11), r.iTl.iY + r.Height() / 2 + Sc(2));
			const TRect t2(r.iTl.iX + Sc(11), r.iTl.iY + r.Height() / 2, r.iBr.iX - Sc(11), r.iBr.iY);
			gc.UseFont(iF[3]);
			gc.SetPenColor(EtRgb(iInk.text));
			gc.DrawText(e.iName.Length() ? e.iName : e.iNumber, t1, t1.Height() - Sc(3), CGraphicsContext::ELeft);
			gc.UseFont(iF[4]);
			gc.SetPenColor(EtRgb(iInk.dim));
			gc.DrawText(e.iDir == 0 ? _L("Received") : (e.iDir == 1 ? _L("Dialled") : _L("Missed")), t2, iF[4]->AscentInPixels() + Sc(1), CGraphicsContext::ELeft);
			}
		gc.CancelClippingRect();
		}
	void Leave()
		{
		if (!iLeaving && TEtTell::Leave(iCoeEnv->WsSession(), iCoeEnv->RootWin().Identifier()))
			iLeaving = ETrue;
		else
			CEikonEnv::Static()->EikAppUi()->HandleCommandL(EEikCmdExit);
		}
	TKeyResponse OfferKeyEventL(const TKeyEvent& aKey, TEventCode aType)
		{
		if (aType != EEventKey)
			return EKeyWasNotConsumed;
		const TUint c = aKey.iCode;
		if ((c >= '0' && c <= '9') || c == '*' || c == '#' || c == '+')
			{
			if (iTab == ETabKeypad)
				Press(c);
			return EKeyWasConsumed;
			}
		if (c == EKeyBackspace)
			{
			Backspace();
			return EKeyWasConsumed;
			}
		if (c == EKeyEnter || c == EKeyDevice3)
			{
			if (iTab == ETabKeypad)
				Call();
			return EKeyWasConsumed;
			}
		if (c == EKeyLeftArrow)
			{
			SetTab(ETabKeypad);
			return EKeyWasConsumed;
			}
		if (c == EKeyRightArrow)
			{
			SetTab(ETabCalls);
			return EKeyWasConsumed;
			}
		if (c == EKeyEscape)
			{
			Leave();
			return EKeyWasConsumed;
			}
		return EKeyWasNotConsumed;
		}
	void HandlePointerEventL(const TPointerEvent& aE)
		{
		const TPoint p = aE.iPosition;
		if (aE.iType == TPointerEvent::EButton1Down && p.iY >= iH - iToolH)
			{
			iDown = p;
			iOnBar = ETrue;
			DrawNow();
			}
		if (aE.iType != TPointerEvent::EButton1Up)
			return;
		if (iOnBar)
			{
			iOnBar = EFalse;
			DrawNow();
			}
		if (BackRect().Contains(p))
			{
			Leave();
			return;
			}
		for (TInt t = 0; t < 2; t++)
			if (TabRect(t).Contains(p))
				{
				SetTab(t);
				return;
				}
		if (iTab == ETabKeypad)
			{
			for (TInt k = 0; k < 12; k++)
				if (KeyRect(k).Contains(p))
					{
					Press(KKeys[k]);
					return;
					}
			if (CallRect().Contains(p))
				Call();
			else if (DelRect().Contains(p))
				Backspace();
			}
		else
			for (TInt i = 0; iLog && i < iLog->iEntries.Count(); i++)
				if (RowRect(i).Contains(p))
					{
					iNumber.Copy(iLog->iEntries[i].iNumber);
					SetTab(ETabKeypad);
					return;
					}
		}
	void SizeChangedL(const TRect&) {}
	void Relayout(const TRect& aRect) { SetRect(aRect); Layout(aRect); DrawNow(); }
	TBuf<32> iNumber;
private:
	TPoint iDown;
	TBool iOnBar = EFalse;		// the finger is on the bar
	TEtBackKey iBack;
	static const TText KKeys[12];
	CEtCall* iDial = NULL;
	CEtPhoneId* iPhoneId = NULL;
	CEtCallLog* iLog = NULL;
	CFont* iF[9];
	TEtInk iInk;
	TInt iInkOf = KErrNotFound;
	CEtShapes* iShapes = NULL;
	CFbsBitmap iKeyBmp, iKeyMask, iCallBmp, iCallMask;
	TBool iLeaving = EFalse;
	CFbsBitmap iTabBmp[2], iTabMask;		// the row of two parts, plain and chosen
	TInt iW = 0, iH = 0, iUnit = 0, iHeaderH = 0, iTabH = 0, iToolH = 0, iNumH = 0, iKey = 0, iTbSize = 0, iScroll = 0, iTab = 0, iStatus = 0;
	TInt iTop = 0, iPadX = 0, iPadY = 0, iSide = 0;		// the content's top, the pad's corner, the width of the side with the number
	TBool iLying = EFalse;
	};

const TText CEtPhoneContainer::KKeys[12] = { '1', '2', '3', '4', '5', '6', '7', '8', '9', '*', '0', '#' };


void CEtCallLog::Finished() { iOwner.LogChanged(); }
void CEtCallLog::RunL()
	{
	if (iStatus.Int() != KErrNone)
		{
		RDebug::Printf("PH: [etesianphone] call log: %d", iStatus.Int());
		Finished();
		return;
		}
	if (iPhase == 0)
		{
		iPhase = 1;
		if (!iView->FirstL(iStatus))
			{
			Finished();
			return;
			}
		SetActive();
		return;
		}
	// one event
	TEntry e;
	e.iNumber.Copy(iView->Event().Number().Left(32));
	e.iName.Copy(iView->Event().RemoteParty().Left(32));
	e.iDir = iView->Event().Direction() == _L("Incoming") ? 0 : (iView->Event().Direction() == _L("Missed call") ? 2 : 1);
	if (iEntries.Count() < 30)
		iEntries.Append(e);
	if (iEntries.Count() < 30 && iView->NextL(iStatus))
		SetActive();
	else
		{
		RDebug::Printf("PH: [etesianphone] call log: %d entries", iEntries.Count());
		Finished();
		}
	}

class CEtPhoneAppUi : public CAknAppUi
	{
public:
	TRect NativeRect() const { return TRect(TPoint(0, 0), iCoeEnv->ScreenDevice()->SizeInPixels()); }
	void ConstructL()
		{
		BaseConstructL(EAknEnableSkin);
		UseNativeMode(*iCoeEnv->ScreenDevice());
		if (StatusPane())
			StatusPane()->MakeVisible(EFalse);
		iView = new (ELeave) CEtPhoneContainer;
		iView->ConstructL(NativeRect());
		AddToStackL(iView);
		RDebug::Printf("PH: [etesianphone] up");
		}
	~CEtPhoneAppUi()
		{
		if (iView)
			RemoveFromStack(iView);
		delete iView;
		}
	void HandleCommandL(TInt aCommand)
		{
		if (aCommand == EAknSoftkeyExit || aCommand == EEikCmdExit)
			Exit();
		}
	void HandleForegroundEventL(TBool aFront)
		{
		CAknAppUi::HandleForegroundEventL(aFront);
		if (aFront && iView)
			iView->TakeInk();
		}
	void HandleResourceChangeL(TInt aType)
		{
		CAknAppUi::HandleResourceChangeL(aType);
		if (aType == KEikDynamicLayoutVariantSwitch && iView)
			{
			UseNativeMode(*iCoeEnv->ScreenDevice());
			iView->Relayout(NativeRect());
			}
		}
private:
	CEtPhoneContainer* iView = NULL;
	};

class CEtPhoneDocument : public CAknDocument
	{
public:
	CEtPhoneDocument(CEikApplication& aApp) : CAknDocument(aApp) {}
	CEikAppUi* CreateAppUiL() { return new (ELeave) CEtPhoneAppUi; }
	};

class CEtPhoneApplication : public CAknApplication
	{
public:
	TUid AppDllUid() const { return KEtesianPhoneUid; }
	CApaDocument* CreateDocumentL() { return new (ELeave) CEtPhoneDocument(*this); }
	};

LOCAL_C CApaApplication* NewApplication() { return new CEtPhoneApplication; }
GLDEF_C TInt E32Main() { return EikStart::RunApplication(NewApplication); }
