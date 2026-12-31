// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etesianshell.cpp -- "Etesian shell": chooses the UI shell used at the next start. Two rows, "Etesian" and "Symbian^3 (stock)";
// the current choice is marked. The choice is the shell id (text) in key 10 of the developer-menu repository 0xE7015A01, which core's
// shell selector (pheshellsel) reads at boot; key 11 (the unconfirmed-start counter) is reset and key 12 (the give-up note) cleared.
// A third control, "Restart now", restarts the phone through the starter (the same reset the Settings shell chooser offers).
// If the write is refused the screen says so (the package then has to carry the choice as a CenRep SP package, as orbit-ui does).
// Plain CONE/Avkon, one custom-drawn window; touch (tap a row) and keys (up/down, Enter/OK). Black, white type, accent ring: Etesian dark.
#include <e32property.h>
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
#include <aknnotewrappers.h>
#include <centralrepository.h>
#include <starterclient.h>
#include "../phedevmenu/pheshelltheme.h"
#include <fbs.h>
#include <bitdev.h>
#include <gdi.h>
#include <w32std.h>
#include "../etesianhome/etshapes.h"
#include "../etesianhome/etnative.h"
#include "../etesianhome/ethand.h"

const TUid KEtesianShellUid = { 0xE7016B52 };
const TUid KDevMenuRepo = { 0xE7015A01 };
const TUint32 KKeyShellId = 10, KKeyShellTries = 11, KKeyShellNote = 12, KKeyOrientation = 13;
// the additions (guide 01-principles 11): edge gestures are the N9's own, on by default (key 20: absent or 1 = on, 0 = off); "Back by swiping in" is
// Disabled by default (key 21: 0 off, 1 left, 2 right). pheshellsel does not read them: Etesian Home does, whenever it goes to the background.
const TUint32 KKeyEdgeGestures = 20, KKeyBackSwipe = 21, KKeySquircles = 22, KKeyDoubleTap = 23, KKeyWidgets = 24, KKeyStandby = 25, KKeyBadges = 27, KKeyRow = 28;		// 23: two touches on empty space lock the phone, off by default
enum { ERowEtesian = 0, ERowS3, ERowEdge, ERowBack, ERowSquircle, ERowTap, ERowWidgets, ERowBadges, ERowApps, ERowStandby, ERowHand, ERowScreen, ERowRestart, ERowCount };		// ERowHand: only on displays that can do it
// the theme hook (core's pheshelltheme.h, the same code pheshellsel's guard uses): Etesian's own theme is active while the Etesian shell is chosen;
// the theme that was active before is kept (developer-menu repository keys 15 / 16) and put back when S^3 is chosen again or the guard falls back
_LIT(KEtesianThemeName, "Etesian");

// the Etesian theme (UID E7016B31) is in the skins of the device: Phorepoc OS 0.12 and newer carry it in the image. Looked up by the UID
// of the skin package (and by its name, the same skin); an older image has neither and the current theme stays.
const TUint32 KEtesianSkinUid = 0xE7016B31;
static TBool EtesianThemeInstalledL()
	{
	RAknsSrvSession srv;
	CleanupClosePushL(srv);
	User::LeaveIfError(srv.Connect());
	CArrayPtr<CAknsSrvSkinInformationPkg>* skins = srv.EnumerateSkinPackagesL(EAknsSrvAll);
	TBool found = EFalse;
	for (TInt i = 0; i < skins->Count() && !found; i++)
		found = skins->At(i)->PID().iNumber == static_cast<TInt>(KEtesianSkinUid) || skins->At(i)->Name().CompareF(KEtesianThemeName) == 0;
	skins->ResetAndDestroy();
	delete skins;
	CleanupStack::PopAndDestroy(&srv);
	return found;
	}

static void SwitchThemeL(TBool aToEtesian)
	{
	if (aToEtesian)
		{
		TBool have = EFalse;
		TRAP_IGNORE(have = EtesianThemeInstalledL());
		if (!have)
			{
			// one note, and the theme in use stays: everything else about the shell works as usual
			RDebug::Printf("PH: [etesianshell] no Etesian theme on this device: current theme kept");
			_LIT(KNeedNewer, "The Etesian theme needs Phorepoc OS 0.12 or newer");
			CAknInformationNote* note = new (ELeave) CAknInformationNote(ETrue);
			note->ExecuteLD(KNeedNewer);
			return;
			}
		PheThemeEnterShellL(KEtesianThemeName);
		}
	else
		PheThemeLeaveShellL();
	}

_LIT(KFiraRegular, "Fira Sans");
_LIT(KFiraLight, "Fira Sans Light");
_LIT(KOrAuto, "Automatic");
_LIT(KOn, "On");
_LIT(KOff, "Off");
_LIT(KLeft, "Left");
_LIT(KRight, "Right");
_LIT(KOrPortrait, "Portrait");
_LIT(KOrLandscape, "Landscape");
_LIT(KIdEtesian, "etesian");
_LIT(KIdS3, "symbian3");

static TRgb Rgb(TUint32 aRgb) { return TRgb((aRgb >> 16) & 0xFF, (aRgb >> 8) & 0xFF, aRgb & 0xFF); }

// the focus ring of a button: the band between the shape's edge and the same shape inset by aWidth px, in one colour; the
// same squircle-half ends as the button (never a rounded rectangle)
static void MakeRingL(CFbsBitmap& aBmp, CFbsBitmap& aMask, TInt aW, TInt aH, TReal aWidth, TUint32 aCol)
	{
	aBmp.Reset();
	aMask.Reset();
	User::LeaveIfError(aBmp.Create(TSize(aW, aH), EColor16MU));
	User::LeaveIfError(aMask.Create(TSize(aW, aH), EGray256));
	const TReal* const outer = EtEdgeLC(aW, aH, 0, 2, 0);
	const TReal* const inner = EtEdgeLC(aW, aH, 0, 2, aWidth);
	const TInt strideT = CFbsBitmap::ScanLineLength(aW, EColor16MU);
	const TInt strideM = CFbsBitmap::ScanLineLength(aW, EGray256);
	aBmp.LockHeap();
	aMask.LockHeap();
	TUint8* t = (TUint8*)aBmp.DataAddress();
	TUint8* m = (TUint8*)aMask.DataAddress();
	for (TInt y = 0; y < aH; y++)
		for (TInt x = 0; x < aW; x++)
			{
			m[y * strideM + x] = (TUint8)(EtCover(outer, aW, aH, x, y) - EtCover(inner, aW, aH, x, y));
			*(TUint32*)(t + y * strideT + x * 4) = 0xFF000000 | aCol;
			}
	aMask.UnlockHeap();
	aBmp.UnlockHeap();
	CleanupStack::PopAndDestroy(2);
	}

class CEtShellContainer : public CCoeControl
	{
public:
	void ConstructL(const TRect& aRect)
		{
		iShapes = new (ELeave) CEtShapes;
		CreateWindowL();
		EnableDragEvents();
		SetRect(aRect);
		Window().SetPointerGrab(ETrue);
		ReadCurrent();
		ActivateL();
		}
	~CEtShellContainer() { delete iShapes; }
	void Relayout(const TRect& aRect)
		{
		SetRect(aRect);
		iTop = Max(0, Min(iTop, MostTop()));
		DrawNow();
		}
	void ReadCurrent()
		{
		iCurrent.Zero();
		CRepository* repo = NULL;
		TRAPD(e, repo = CRepository::NewL(KDevMenuRepo));
		if (e == KErrNone && repo)
			{
			TBuf<32> v;
			if (repo->Get(KKeyShellId, v) == KErrNone)
				iCurrent.Copy(v);
			delete repo;
			}
		if (iCurrent.Length() == 0)
			iCurrent.Copy(KIdS3);
		}
	void Choose(TInt aRow)
		{
		TPtrC id(aRow == 0 ? TPtrC(KIdEtesian) : TPtrC(KIdS3));
		CRepository* repo = NULL;
		TRAPD(e, repo = CRepository::NewL(KDevMenuRepo));
		TInt r = e;
		if (e == KErrNone && repo)
			{
			r = repo->Set(KKeyShellId, id);
			if (r == KErrNotFound)
				r = repo->Create(KKeyShellId, id);
			if (r == KErrNone)
				{
				repo->Set(KKeyShellTries, 0);
				TInt rn = repo->Set(KKeyShellNote, KNullDesC);
				if (rn == KErrNotFound)
					repo->Create(KKeyShellNote, KNullDesC);
				}
			delete repo;
			}
		if (r == KErrNone)
			{
			TRAPD(te, SwitchThemeL(aRow == 0));
			RDebug::Printf("PH: [etesianshell] theme switch: %d", te);
			}
		RDebug::Print(_L("PH: [etesianshell] chose %S: %d"), &id, r);
		iResult = r;
		iDone = ETrue;
		ReadCurrent();
		DrawNow();
		}
	TKeyResponse OfferKeyEventL(const TKeyEvent& aKey, TEventCode aType)
		{
		if (aType != EEventKey)
			return EKeyWasNotConsumed;
		switch (aKey.iCode)
			{
			case EKeyUpArrow: if (iSel > 0) iSel -= iSel - 1 == ERowHand && !iHand ? 2 : 1; break;
			case EKeyDownArrow: if (iSel < ERowCount - 1) iSel += iSel + 1 == ERowHand && !iHand ? 2 : 1; break;
			case EKeyEnter:
			case EKeyDevice3:
				Activate(iSel);
				return EKeyWasConsumed;
			case EKeyEscape:
				Leave();
				return EKeyWasConsumed;
			default:
				return EKeyWasNotConsumed;
			}
		ShowRow(iSel);
		DrawNow();
		return EKeyWasConsumed;
		}
	void HandlePointerEventL(const TPointerEvent& aE)
		{
		if (aE.iType == TPointerEvent::EButton1Down)
			{
			iDownY = aE.iPosition.iY;
			iDownTop = iTop;
			iMoved = EFalse;
			}
		else if (aE.iType == TPointerEvent::EDrag)
			{
			const TInt dy = aE.iPosition.iY - iDownY;
			if (!iMoved && dy < Sc(8) && dy > -Sc(8))
				return;
			iMoved = ETrue;
			const TInt to = Max(0, Min(iDownTop - dy, MostTop()));
			if (to != iTop)
				{
				iTop = to;
				DrawNow();
				}
			}
		else if (aE.iType == TPointerEvent::EButton1Up && !iMoved)
			{
			if (BackRect().Contains(aE.iPosition))
				{
				Leave();
				return;
				}
			TInt row = RowAt(aE.iPosition);
			if (row >= 0)
				{
				iSel = row;
				Activate(row);
				}
			}
		}
	void Activate(TInt aRow)
		{
		switch (aRow)
			{
			case ERowEtesian:
			case ERowS3: Choose(aRow); break;
			case ERowEdge: SetKey(KKeyEdgeGestures, EdgeGestures() ? 0 : 1); break;
			case ERowBack: SetKey(KKeyBackSwipe, (BackSwipe() + 1) % 3); break;
			case ERowSquircle: SetKey(KKeySquircles, Squircles() ? 0 : 1); break;
			case ERowTap: SetKey(KKeyDoubleTap, DoubleTap() ? 0 : 1); break;
			case ERowWidgets: SetKey(KKeyWidgets, Widgets() ? 0 : 1); break;
			case ERowBadges: SetKey(KKeyBadges, (Badges() + 1) % 3); break;
			case ERowApps: SetKey(KKeyRow, (AppsRow() + 1) % 4); break;
			case ERowStandby: SetKey(KKeyStandby, StandbyScreen() ? 0 : 1); break;
			case ERowHand:
				SetKey(TEtHand::KKey, TEtHand::NextSize(TEtHand::Size()));
				if (TEtHand::Now() > 0)
					TEtHand::Set(TEtHand::Size());		// seen at once
				break;
			case ERowScreen: CycleOrientation(); break;
			default: Restart(); break;
			}
		DrawNow();
		}
	TInt GetKey(TUint32 aKey, TInt aDefault) const
		{
		TInt v = aDefault;
		CRepository* repo = NULL;
		TRAPD(e, repo = CRepository::NewL(KDevMenuRepo));
		if (e == KErrNone && repo)
			{
			if (repo->Get(aKey, v) != KErrNone)
				v = aDefault;
			delete repo;
			}
		return v;
		}
	void SetKey(TUint32 aKey, TInt aValue)
		{
		CRepository* repo = NULL;
		TRAPD(e, repo = CRepository::NewL(KDevMenuRepo));
		TInt r = e;
		if (e == KErrNone && repo)
			{
			r = repo->Set(aKey, aValue);
			if (r == KErrNotFound)
				r = repo->Create(aKey, aValue);
			delete repo;
			}
		RDebug::Printf("PH: [etesianshell] setting %d = %d: %d", (TInt)aKey, aValue, r);
		}
	TBool Squircles() const { return GetKey(KKeySquircles, 0) != 0; }
	TBool DoubleTap() const { return GetKey(KKeyDoubleTap, 0) != 0; }
	TBool Widgets() const { return GetKey(KKeyWidgets, 0) != 0; }
	TInt Badges() const { const TInt v = GetKey(KKeyBadges, 0); return v < 0 || v > 2 ? 0 : v; }		// off, a dot, the number
	TInt AppsRow() const { const TInt v = GetKey(KKeyRow, 0); return v < 0 || v > 3 ? 0 : v; }		// off, the pinned ones, the most used, the last opened
	TBool StandbyScreen() const { return GetKey(KKeyStandby, 0) != 0; }
	TBool EdgeGestures() const { return GetKey(KKeyEdgeGestures, 1) != 0; }
	TInt BackSwipe() const { const TInt v = GetKey(KKeyBackSwipe, 0); return v < 0 || v > 2 ? 0 : v; }
	// the screen orientation the next start applies (core's pheshellsel): CenRep E7015A01 key 13, 0 Automatic | 1 Portrait | 2 Landscape
	TInt Orientation() const
		{
		TInt v = 0;
		CRepository* repo = NULL;
		TRAPD(e, repo = CRepository::NewL(KDevMenuRepo));
		if (e == KErrNone && repo)
			{
			if (repo->Get(KKeyOrientation, v) != KErrNone)
				v = 0;
			delete repo;
			}
		return v < 0 || v > 2 ? 0 : v;
		}
	void CycleOrientation()
		{
		const TInt next = (Orientation() + 1) % 3;
		CRepository* repo = NULL;
		TRAPD(e, repo = CRepository::NewL(KDevMenuRepo));
		TInt r = e;
		if (e == KErrNone && repo)
			{
			r = repo->Set(KKeyOrientation, next);
			if (r == KErrNotFound)
				r = repo->Create(KKeyOrientation, next);
			delete repo;
			}
		RDebug::Printf("PH: [etesianshell] orientation %d: %d", next, r);
		iResult = r;
		iDone = ETrue;
		DrawNow();
		}
	// the phone restarts through the starter, as the UI shell chooser in Settings does (ELanguageSwitchReset)
	void Restart()
		{
		RStarterSession starter;
		TInt r = starter.Connect();
		if (r == KErrNone)
			{
			RDebug::Printf("PH: [etesianshell] restart requested");
			starter.Reset(RStarterSession::ELanguageSwitchReset);
			starter.Close();
			}
		else
			RDebug::Printf("PH: [etesianshell] restart: starter connect %d", r);
		}
	// sizes in dp of a 320 dp wide reference (the shorter side), guide 04: margin 16 n9px = 11 dp, touch target >= 44 dp
	TInt Sc(TInt aDp) const { const TInt u = Rect().Width() < Rect().Height() ? Rect().Width() : Rect().Height(); return (aDp * u + 160) / 320; }
	TRect RowRect(TInt aRow) const
		{
		if (aRow == ERowHand && !iHand)
			return TRect();
		const TInt rows = iHand ? ERowCount : ERowCount - 1, at = iHand || aRow < ERowHand ? aRow : aRow - 1;
		const TInt top = Sc(56), gap = Sc(3), rh = RowHeight(rows);
		return TRect(Sc(11), top + at * (rh + gap) - iTop, Rect().Width() - Sc(11), top + at * (rh + gap) + rh - iTop);
		}
	TRect List() const { return TRect(0, Sc(56), Rect().Width(), BackRect().iTl.iY - Sc(2)); }
	TInt RowHeight(TInt aRows) const { return Max(Sc(32), Min(Sc(44), List().Height() / aRows - Sc(3))); }
	TInt MostTop() const
		{
		const TInt rows = iHand ? ERowCount : ERowCount - 1;
		return Max(0, rows * (RowHeight(rows) + Sc(3)) - Sc(3) - List().Height());
		}
	void ShowRow(TInt aRow)
		{
		const TRect r = RowRect(aRow), l = List();
		if (r.iTl.iY < l.iTl.iY)
			iTop -= l.iTl.iY - r.iTl.iY;
		else if (r.iBr.iY > l.iBr.iY)
			iTop += r.iBr.iY - l.iBr.iY;
		iTop = Max(0, Min(iTop, MostTop()));
		}
	TRect BackRect() const { return TRect(TPoint(Sc(11), Rect().Height() - Sc(36)), TSize(Sc(32), Sc(32))); }
	void Leave() { iEikonEnv->EikAppUi()->HandleCommandL(EEikCmdExit); }
	TInt RowAt(const TPoint& aP) const
		{
		for (TInt i = 0; i < ERowCount && List().Contains(aP); i++)
			if (RowRect(i).Contains(aP))
				return i;
		return -1;
		}
	CFont* MakeFont(const TDesC& aName, TInt aPx, TBool aBold)
		{
		TFontSpec spec = EtFontSpec(aName, aPx);
		if (aBold)
			spec.iFontStyle.SetStrokeWeight(EStrokeWeightBold);
		CFont* f = NULL;
		if (iCoeEnv->ScreenDevice()->GetNearestFontInPixels(f, spec) != KErrNone)
			f = NULL;
		return f;
		}
	// the buttons: lit text buttons with squircle-half ends (guide 05 shape, guide 20 section 6), and their focus ring
	void MakeButtons()
		{
		const TRect r = RowRect(0);
		if (iBtn.Handle() && iBtn.SizeInPixels() == r.Size())
			return;
		TRAP_IGNORE(MakeLitL(iBtn, iBtnMask, r.Width(), r.Height(), r.Height() * 21 / 100, 2, 0x1C1C1C, 0x101010, 0x080808, 0x393839, 0x393839));
		TRAP_IGNORE(MakeLitL(iBtnAct, iBtnActMask, r.Width(), r.Height(), r.Height() * 21 / 100, 2, 0x2A5BA8, 0x1F4684, 0x143262, 0x6C9CE0, 0x143262));
		TRAP_IGNORE(MakeRingL(iRing, iRingMask, r.Width(), r.Height(), 2.0, 0x4591FF));
		TRAP_IGNORE(MakeLitL(iBack, iBackMask, BackRect().Width(), BackRect().Height(), 0, ETrue, 0x2A2A2A, KNoMid, 0x080808, 0x505050, 0x393839));
		}
	// the shell that runs, whatever is chosen for the next start
	static TPtrC Running()
		{
		const TUint32 KEtesianLaunchUid3 = 0xE7016B51;		// the launcher the description file names, it stays as long as Home runs
		TInt launcher = 0;
		if (RProperty::Get(KPheShellSelCategory, KPheShellSelKeyLauncherPid, launcher) == KErrNone && launcher)
			{
			RProcess p;
			TBool etesian = EFalse;
			if (p.Open(TProcessId((TUint)launcher)) == KErrNone)
				{
				etesian = p.Type()[2].iUid == static_cast<TInt32>(KEtesianLaunchUid3);
				p.Close();
				}
			return etesian ? TPtrC(_L("Etesian")) : TPtrC(_L("another shell"));
			}
		return _L("Symbian^3");
		}
	void Draw(const TRect&) const
		{
		CWindowGc& gc = SystemGc();
		const TInt w = Rect().Width(), h = Rect().Height();
		const_cast<CEtShellContainer*>(this)->MakeButtons();
		CFont* title = const_cast<CEtShellContainer*>(this)->MakeFont(KFiraLight, Sc(21), EFalse);		// xlarge: page title, light
		CFont* body = const_cast<CEtShellContainer*>(this)->MakeFont(KFiraLight, Sc(16), EFalse);
		CFont* btn = const_cast<CEtShellContainer*>(this)->MakeFont(KFiraRegular, Sc(15), ETrue);		// button 15 bold
		CFont* small = const_cast<CEtShellContainer*>(this)->MakeFont(KFiraRegular, Sc(13), EFalse);
		if (!title) title = (CFont*)iEikonEnv->TitleFont();
		if (!body) body = (CFont*)iEikonEnv->NormalFont();
		if (!btn) btn = (CFont*)iEikonEnv->TitleFont();
		if (!small) small = (CFont*)iEikonEnv->AnnotationFont();
		gc.SetPenStyle(CGraphicsContext::ENullPen);
		gc.SetBrushStyle(CGraphicsContext::ESolidBrush);
		gc.SetBrushColor(Rgb(0x000000));
		gc.DrawRect(Rect());
		gc.SetPenStyle(CGraphicsContext::ESolidPen);
		gc.SetPenColor(Rgb(0xFFFFFF));
		const TRect tr(Sc(11), Sc(6), w, Sc(6) + title->HeightInPixels());
		gc.UseFont(title);
		gc.DrawText(_L("Shell for the next start"), tr, (tr.Height() + title->AscentInPixels() - title->DescentInPixels()) / 2, CGraphicsContext::ELeft);
		gc.SetPenColor(Rgb(0xC8C8C8));
		TBuf<64> cur;
		cur.Copy(_L("Now: "));
		cur.Append(Running());
		const TRect cr(Sc(11), tr.iBr.iY, w, tr.iBr.iY + small->HeightInPixels() + Sc(4));
		gc.UseFont(small);
		gc.DrawText(cur, cr, (cr.Height() + small->AscentInPixels() - small->DescentInPixels()) / 2, CGraphicsContext::ELeft);
		const TRect list = List();
		gc.SetClippingRect(list);
		for (TInt i = 0; i < ERowCount; i++)
			{
			const TRect r = RowRect(i);
			if (r.IsEmpty() || !r.Intersects(list))
				continue;
			gc.SetBrushStyle(CGraphicsContext::ENullBrush);
			const TBool primary = i == ERowRestart;
			gc.BitBltMasked(r.iTl, primary ? &iBtnAct : &iBtn, TRect(TPoint(0, 0), r.Size()), primary ? &iBtnActMask : &iBtnMask, ETrue);
			if (i == iSel)
				{
				gc.BitBltMasked(r.iTl, &iRing, TRect(TPoint(0, 0), r.Size()), &iRingMask, ETrue);
				}
			gc.SetPenStyle(CGraphicsContext::ESolidPen);
			gc.SetPenColor(Rgb(0xFFFFFF));
			TBuf<48> orient;
			if (i == ERowScreen)
				{
				const TInt o = Orientation();
				orient.Format(_L("Screen: %S"), o == 1 ? &KOrPortrait : (o == 2 ? &KOrLandscape : &KOrAuto));
				}
			else if (i == ERowEdge)
				orient.Format(_L("Edge gestures: %S"), EdgeGestures() ? &KOn : &KOff);
			else if (i == ERowSquircle)
				orient.Format(_L("Shape all icons as squircles: %S"), Squircles() ? &KOn : &KOff);
			else if (i == ERowTap)
				orient.Format(_L("Double tap locks the phone: %S"), DoubleTap() ? &KOn : &KOff);
			else if (i == ERowWidgets)
				orient.Format(_L("Widgets view: %S"), Widgets() ? &KOn : &KOff);
			else if (i == ERowBadges)
				{
				_LIT(KDot, "Dot");
				_LIT(KNumber, "Number");
				const TInt b = Badges();
				orient.Format(_L("Notification badges: %S"), b == 1 ? &KDot : (b == 2 ? &KNumber : &KOff));
				}
			else if (i == ERowApps)
				{
				_LIT(KPinned, "Pinned");
				_LIT(KUsed, "Most used");
				_LIT(KOpened, "Last opened");
				const TInt a = AppsRow();
				orient.Format(_L("Row under the applications: %S"), a == 1 ? &KPinned : (a == 2 ? &KUsed : (a == 3 ? &KOpened : &KOff)));
				}
			else if (i == ERowStandby)
				orient.Format(_L("Standby screen while charging: %S"), StandbyScreen() ? &KOn : &KOff);
			else if (i == ERowHand)
				orient.Format(_L("Single hand mode, size: %d %%"), TEtHand::Size());
			else if (i == ERowBack)
				{
				const TInt b = BackSwipe();
				orient.Format(_L("Back by swiping in: %S"), b == 1 ? &KLeft : (b == 2 ? &KRight : &KOff));
				}
			TPtrC nm(i == ERowEtesian ? TPtrC(_L("Etesian")) : (i == ERowS3 ? TPtrC(_L("Symbian^3 (stock)")) : (i == ERowRestart ? TPtrC(_L("Restart now")) : TPtrC(orient))));
			const TBool active = i < 2 && iCurrent.CompareF(i == 0 ? TPtrC(KIdEtesian) : TPtrC(KIdS3)) == 0;
			TBuf<48> line(nm);
			if (active)
				line.Append(_L("  (selected)"));
			gc.UseFont(btn);
			gc.DrawText(line, r, (r.Height() + btn->AscentInPixels() - btn->DescentInPixels()) / 2, CGraphicsContext::ECenter);
			}
		gc.CancelClippingRect();
		gc.SetBrushStyle(CGraphicsContext::ENullBrush);
		gc.SetPenColor(Rgb(0xC8C8C8));
		TBuf<96> msg;
		if (iResult == KErrNone && iDone)
			msg.Copy(_L("Saved. Restart the phone to switch."));
		else if (iResult != KErrNone && iDone)
			msg.Format(_L("Not saved (error %d)"), iResult);
		else
			msg.Copy(_L("Pick a row. Takes effect at the next start."));
		const TRect b = BackRect(), mr(b.iBr.iX + Sc(11), b.iTl.iY, w - Sc(11), b.iBr.iY);
		gc.UseFont(small);
		gc.DrawText(msg, mr, (mr.Height() + small->AscentInPixels() - small->DescentInPixels()) / 2, CGraphicsContext::ELeft);
		gc.DiscardFont();
		gc.BitBltMasked(b.iTl, &iBack, TRect(TPoint(0, 0), b.Size()), &iBackMask, ETrue);
		const TPoint mid(b.iTl.iX + b.Width() * 4 / 10, b.iTl.iY + b.Height() / 2);
		iShapes->Line(gc, TPoint(b.iTl.iX + b.Width() * 6 / 10, b.iTl.iY + b.Height() / 4), mid, Sc(2), TRgb(255, 255, 255));
		iShapes->Line(gc, mid, TPoint(b.iTl.iX + b.Width() * 6 / 10, b.iTl.iY + b.Height() * 3 / 4), Sc(2), TRgb(255, 255, 255));
		iCoeEnv->ScreenDevice()->ReleaseFont(title);
		iCoeEnv->ScreenDevice()->ReleaseFont(body);
		iCoeEnv->ScreenDevice()->ReleaseFont(btn);
		iCoeEnv->ScreenDevice()->ReleaseFont(small);
		}
	void SetDone() { iDone = ETrue; }
private:
	CFbsBitmap iBtn, iBtnMask, iBtnAct, iBtnActMask, iRing, iRingMask, iBack, iBackMask;
	CEtShapes* iShapes = NULL;
	TBuf<32> iCurrent;
	TInt iSel = 0, iTop = 0, iDownY = 0, iDownTop = 0;
	TBool iMoved = EFalse;
	TBool iHand = TEtHand::Now() >= 0;		// this display can show the small picture of single hand mode
	TInt iResult = 0;
	TBool iDone = EFalse;
	};

class CEtShellAppUi : public CAknAppUi
	{
public:
	void ConstructL()
		{
		BaseConstructL(EAknEnableSkin);
		Native();
		if (StatusPane())
			StatusPane()->MakeVisible(EFalse);
		iView = new (ELeave) CEtShellContainer;
		iView->ConstructL(NativeRect());
		AddToStackL(iView);
		}
	void HandleResourceChangeL(TInt aType)
		{
		CAknAppUi::HandleResourceChangeL(aType);
		if (aType == KEikDynamicLayoutVariantSwitch && iView)
			{
			Native();
			iView->Relayout(NativeRect());
			}
		}
	~CEtShellAppUi()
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
private:
	// this program also runs under the other shell: nothing is changed where the display has one size only
	void Native()
		{
		CWsScreenDevice& dev = *iCoeEnv->ScreenDevice();
		if (NativeMode(dev) != dev.CurrentScreenMode())
			UseNativeMode(dev);
		}
	TRect NativeRect() const { return TRect(TPoint(0, 0), iCoeEnv->ScreenDevice()->SizeInPixels()); }
	CEtShellContainer* iView = NULL;
	};

class CEtShellDocument : public CAknDocument
	{
public:
	CEtShellDocument(CEikApplication& aApp) : CAknDocument(aApp) {}
	CEikAppUi* CreateAppUiL() { return new (ELeave) CEtShellAppUi; }
	};

class CEtShellApplication : public CAknApplication
	{
public:
	TUid AppDllUid() const { return KEtesianShellUid; }
	CApaDocument* CreateDocumentL() { return new (ELeave) CEtShellDocument(*this); }
	};

LOCAL_C CApaApplication* NewApplication()
	{
	return new CEtShellApplication;
	}

GLDEF_C TInt E32Main()
	{
	return EikStart::RunApplication(NewApplication);
	}
