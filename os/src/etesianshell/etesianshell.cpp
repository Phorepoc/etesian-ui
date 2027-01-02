// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etesianshell.cpp -- the settings of Etesian in the Etesian design: a main page of topics, a page for each with a picture of what is chosen, each row its name in bold with what is chosen under it; a switch where there
// is only on and off, the selection sheet where there is more. The shell and the turning of the screen change at the next start: then the bar has a key for it.
// The shell is the shell id (text) in key 10 of the developer-menu repository 0xE7015A01, which core's shell selector (pheshellsel) reads at boot; key 11 (the
// unconfirmed-start counter) is reset and key 12 (the give-up note) cleared. The program runs under the other shell too.
#include <e32property.h>
#include <aknnotewrappers.h>
#include <starterclient.h>
#include "../phedevmenu/pheshelltheme.h"
#include "../etesianhome/etview.h"
#include "../etesianhome/ethand.h"
#include "../etesianhome/etdeck.h"
#include "../etesianhome/ettell.h"
#include "../etesianfeeds/etnews.h"

const TUid KDevMenuRepo = { 0xE7015A01 };
const TUint32 KKeyShellId = 10, KKeyShellTries = 11, KKeyShellNote = 12, KKeyOrientation = 13;
// the additions (guide 01-principles 11) are off until someone wants them; edge gestures are the N9's own, on without a key. pheshellsel does not read these: Etesian Home
// does, whenever it goes to the background
const TUint32 KKeyEdgeGestures = 20, KKeySquircles = 22, KKeyDoubleTap = 23, KKeyWidgets = 24, KKeyStandby = 25, KKeyBadges = 27, KKeyRow = 28, KKeyGround = 30, KKeyBanner = 31, KKeyFar = 32, KKeyLook = 33, KKeyColour = 34, KKeyNight = 35;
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

_LIT(KIdEtesian, "etesian");
_LIT(KIdS3, "symbian3");
_LIT(KOther, "Another shell");

class CEtSettings : public CEtView
	{
public:
	enum { KUid = 0xE7016B52 };
	// the rows from the top, and the groups they stand in
	enum TRow { ERShell, ERScreen, ERWidgets, ERGround, ERShape, ERBadges, ERApps, ERBanner, ERFeeds, EREdge, ERFar, ERLeft, ERRight, ERLow, ERUp, ERTap, ERHand, ERStandby, ERLook, ERColour, ERNight, ERows };
	enum TGroup { EGShell, EGHome, EGApps, EGNews, EGHand, EGLock, EGroups };

	void ConstructL(const TRect& aRect)
		{
		ReadAll();
		iScreenWas = iV[ERScreen];
		StartL(aRect);
		CCoeControl::ActivateL();
		}
	void Front(TBool aFront)
		{
		if (!aFront)
			return;
		ReadAll();
		iRoll->Stale();
		DrawNow();
		}

private:
	// ---- what is chosen ------------------------------------------------------------------------------------------------------------------------------------------
	static TInt Of(CRepository& aRepo, TUint32 aKey, TInt aLeast, TInt aMost, TInt aUsual)
		{
		TInt v = aUsual;
		if (aRepo.Get(aKey, v) != KErrNone || v < aLeast || v > aMost)
			v = aUsual;
		return v;
		}
	void ReadAll()
		{
		Mem::FillZ(iV, sizeof(iV));
		iV[EREdge] = 1;
		iV[ERFar] = 50;
		iV[ERHand] = TEtHand::Size();
		CRepository* repo = NULL;
		TRAPD(e, repo = CRepository::NewL(KDevMenuRepo));
		if (e != KErrNone)
			return;
		TBuf<32> id;
		iV[ERShell] = repo->Get(KKeyShellId, id) != KErrNone || !id.Length() || id.CompareF(KIdS3) == 0 ? 1 : id.CompareF(KIdEtesian) == 0 ? 0 : 2;
		iV[ERScreen] = Of(*repo, KKeyOrientation, 0, 2, 0);
		iV[ERWidgets] = Of(*repo, KKeyWidgets, 0, 1, 0);
		iV[ERGround] = Of(*repo, KKeyGround, 0, EEtGrounds - 1, EEtBlack);
		iV[ERShape] = Of(*repo, KKeySquircles, 0, 1, 0);
		iV[ERBadges] = Of(*repo, KKeyBadges, 0, 2, 0);
		iV[ERApps] = Of(*repo, KKeyRow, 0, 3, 0);
		iV[ERBanner] = Of(*repo, KKeyBanner, 0, 1, 0);
		iV[EREdge] = Of(*repo, KKeyEdgeGestures, 0, 1, 1);
		iV[ERFar] = Of(*repo, KKeyFar, 20, 50, 50) / 10 * 10;
		for (TInt i = 0; i < TEtDeck::ESides; i++)
			iV[ERLeft + i] = TEtDeck::Does(*repo, i);
		iV[ERTap] = Of(*repo, KKeyDoubleTap, 0, 1, 0);
		iV[ERStandby] = Of(*repo, KKeyStandby, 0, 1, 0);
		iV[ERLook] = Of(*repo, KKeyLook, 0, 3, 0);
		iV[ERColour] = Of(*repo, KKeyColour, 0, 4, 0);
		iV[ERNight] = Of(*repo, KKeyNight, 0, 2, 0);
		delete repo;
		}
	static TUint32 KeyOf(TInt aRow)
		{
		switch (aRow)
			{
		case ERScreen: return KKeyOrientation;
		case ERWidgets: return KKeyWidgets;
		case ERGround: return KKeyGround;
		case ERShape: return KKeySquircles;
		case ERBadges: return KKeyBadges;
		case ERApps: return KKeyRow;
		case ERBanner: return KKeyBanner;
		case EREdge: return KKeyEdgeGestures;
		case ERFar: return KKeyFar;
		case ERLeft:
		case ERRight:
		case ERLow:
		case ERUp: return TEtDeck::KKey + aRow - ERLeft;
		case ERTap: return KKeyDoubleTap;
		case ERHand: return TEtHand::KKey;
		case ERLook: return KKeyLook;
		case ERColour: return KKeyColour;
		case ERNight: return KKeyNight;
		default: return KKeyStandby;
			}
		}
	void Set(TInt aRow, TInt aValue)
		{
		CRepository* repo = NULL;
		TRAPD(r, repo = CRepository::NewL(KDevMenuRepo));
		if (r == KErrNone)
			{
			r = repo->Set(KeyOf(aRow), aValue);
			if (r == KErrNotFound)
				r = repo->Create(KeyOf(aRow), aValue);
			delete repo;
			}
		RDebug::Printf("PH: [etesianshell] setting %d = %d: %d", (TInt)KeyOf(aRow), aValue, r);
		Done(r);
		if (r == KErrNone && aRow == ERHand && TEtHand::Now() > 0)
			TEtHand::Set(aValue);			// seen at once
		if (aRow == ERGround)
			TakeInk();
		}
	void ChooseShell(TInt aWhich)
		{
		const TPtrC id(aWhich == 0 ? TPtrC(KIdEtesian) : TPtrC(KIdS3));
		CRepository* repo = NULL;
		TRAPD(r, repo = CRepository::NewL(KDevMenuRepo));
		if (r == KErrNone)
			{
			r = repo->Set(KKeyShellId, id);
			if (r == KErrNotFound)
				r = repo->Create(KKeyShellId, id);
			if (r == KErrNone)
				{
				repo->Set(KKeyShellTries, 0);
				if (repo->Set(KKeyShellNote, KNullDesC) == KErrNotFound)
					repo->Create(KKeyShellNote, KNullDesC);
				}
			delete repo;
			}
		if (r == KErrNone)
			{
			TRAPD(te, SwitchThemeL(aWhich == 0));
			RDebug::Printf("PH: [etesianshell] theme switch: %d", te);
			}
		RDebug::Print(_L("PH: [etesianshell] chose %S: %d"), &id, r);
		Done(r);
		}
	void Done(TInt aError)
		{
		ReadAll();
		iRoll->Stale();
		if (aError != KErrNone)
			iNote.Format(_L("Not saved (error %d)"), aError);
		else
			iNote.Zero();
		DrawNow();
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
			return etesian ? TPtrC(_L("Etesian")) : TPtrC(KOther);
			}
		return _L("Symbian^3");
		}
	TPtrC ShellName() const { return iV[ERShell] == 2 ? TPtrC(KOther) : Name(ERShell, iV[ERShell]); }
	TBool ToRestart() const { return iV[ERScreen] != iScreenWas || Running().Compare(ShellName()) != 0; }
	// the phone restarts through the starter, as the UI shell chooser in Settings does (ELanguageSwitchReset)
	void Restart()
		{
		RStarterSession starter;
		const TInt r = starter.Connect();
		RDebug::Printf("PH: [etesianshell] restart requested: %d", r);
		if (r == KErrNone)
			{
			starter.Reset(RStarterSession::ELanguageSwitchReset);
			starter.Close();
			}
		}

	// ---- words ---------------------------------------------------------------------------------------------------------------------------------------------------
	static TPtrC GroupName(TInt aGroup)
		{
		switch (aGroup)
			{
		case EGShell: return _L("Shell");
		case EGHome: return _L("Home screen");
		case EGApps: return _L("Applications");
		case EGNews: return _L("Notifications");
		case EGHand: return _L("Gestures");
		default: return _L("Lock screen");
			}
		}
	// what is inside, on the main page
	static TPtrC Inside(TInt aGroup)
		{
		switch (aGroup)
			{
		case EGShell: return _L("Shell and screen at the next start");
		case EGHome: return _L("Widgets");
		case EGApps: return _L("Background, icons, badges");
		case EGNews: return _L("News over applications, feeds");
		case EGHand: return _L("Edges, swipe distance, single hand");
		default: return _L("Standby screen");
			}
		}
	static TInt First(TInt aGroup)
		{
		static const TInt8 k[EGroups + 1] = { ERShell, ERWidgets, ERGround, ERBanner, EREdge, ERStandby, ERows };
		return k[aGroup];
		}
	static TPtrC Title(TInt aRow)
		{
		switch (aRow)
			{
		case ERShell: return _L("Shell at the next start");
		case ERScreen: return _L("Screen at the next start");
		case ERWidgets: return _L("Widgets view");
		case ERGround: return _L("Background");
		case ERShape: return _L("Same shape for all icons");
		case ERBadges: return _L("Badges");
		case ERApps: return _L("Row under the grid");
		case ERBanner: return _L("Notifications over applications");
		case ERFeeds: return _L("Account of Feeds");
		case EREdge: return _L("Edge gestures");
		case ERFar: return _L("Swipe distance to leave an application");
		case ERLeft: return _L("From the left edge");
		case ERRight: return _L("From the right edge");
		case ERLow: return _L("From the bottom");
		case ERUp: return _L("From the top");
		case ERTap: return _L("Double tap to lock");
		case ERHand: return _L("Size in single hand mode");
		case ERLook: return _L("Standby screen shows");
		case ERColour: return _L("Colour of the standby screen");
		case ERNight: return _L("From 23:00 to 7:00");
		default: return _L("Standby screen");
			}
		}
	// what a switch does, in the place where the other rows have their value
	static TPtrC Hint(TInt aRow)
		{
		switch (aRow)
			{
		case ERWidgets: return _L("A page beside the applications");
		case ERShape: return _L("All icons become squircles");
		case ERFeeds: return _L("Keep feeds the same on several devices");
		case EREdge: return _L("Swipe in from an edge to leave");
		case ERTap: return _L("Two touches on an empty place");
		default: return _L("The clock stays visible while charging");
			}
		}
	static TBool IsSwitch(TInt aRow) { return aRow == ERWidgets || aRow == ERShape || aRow == EREdge || aRow == ERTap || aRow == ERStandby; }
	// the choices of a row; empty: there are no more
	static TPtrC Name(TInt aRow, TInt aChoice)
		{
		if (aRow >= ERLeft && aRow <= ERUp)
			{
			static const TText* const KDoes[TEtDeck::EDoes] = { _S("Open applications (N9)"), _S("Events"), _S("Applications"), _S("Previous application"), _S("Lock screen"), _S("Torch"),
				_S("Silent on and off"), _S("Back") };
			if (aRow == ERUp && aChoice == TEtDeck::EAsN9)
				return _L("Close the application (N9)");
			return aChoice < (aRow <= ERRight ? (TInt)TEtDeck::EDoes : (TInt)TEtDeck::EBack) ? TPtrC(KDoes[aChoice]) : TPtrC();
			}
		switch (aRow * 10 + aChoice)
			{
		case ERShell * 10: return _L("Etesian");
		case ERShell * 10 + 1: return _L("Symbian^3");
		case ERScreen * 10: return _L("Automatic");
		case ERScreen * 10 + 1: return _L("Portrait");
		case ERScreen * 10 + 2: return _L("Landscape");
		case ERGround * 10 + EEtBlack: return _L("Black");
		case ERGround * 10 + EEtLight: return _L("Light");
		case ERGround * 10 + EEtGrey: return _L("Dark grey");
		case ERBadges * 10: return _L("Off");
		case ERBadges * 10 + 1: return _L("Dot");
		case ERBadges * 10 + 2: return _L("Number");
		case ERApps * 10: return _L("Off");
		case ERApps * 10 + 1: return _L("Pinned applications");
		case ERApps * 10 + 2: return _L("Most used");
		case ERApps * 10 + 3: return _L("Last opened");
		case ERBanner * 10: return _L("One line in the status bar");
		case ERBanner * 10 + 1: return _L("Strip with picture");
		case ERFar * 10: return _L("50 % of the screen");
		case ERFar * 10 + 1: return _L("40 %");
		case ERFar * 10 + 2: return _L("30 %");
		case ERFar * 10 + 3: return _L("20 %");
		case ERLook * 10: return _L("Date");
		case ERLook * 10 + 1: return _L("Date and weather");
		case ERLook * 10 + 2: return _L("Date, battery, music");
		case ERLook * 10 + 3: return _L("Everything");
		case ERColour * 10: return _L("White");
		case ERColour * 10 + 1: return _L("Blue");
		case ERColour * 10 + 2: return _L("Green");
		case ERColour * 10 + 3: return _L("Amber");
		case ERColour * 10 + 4: return _L("Red");
		case ERNight * 10: return _L("As during the day");
		case ERNight * 10 + 1: return _L("Only a red clock");
		case ERNight * 10 + 2: return _L("Dark");
		default: return TPtrC();
			}
		}
	TInt Chosen(TInt aRow) const { return aRow == ERFar ? (50 - iV[ERFar]) / 10 : aRow == ERHand ? (iV[ERHand] - TEtHand::KLeast) / TEtHand::KStep : iV[aRow]; }
	void Value(TInt aRow, TDes& aOut) const
		{
		if (aRow == ERHand)
			aOut.Format(_L("%d %% of the screen"), iV[ERHand]);
		else
			aOut = aRow == ERShell ? ShellName() : Name(aRow, Chosen(aRow));
		}

	// ---- places --------------------------------------------------------------------------------------------------------------------------------------------------
	// iPage < 0: the main page, its rows are the topics; else the page of a topic: a picture of what is chosen, and its rows under it
	TBool There(TInt aRow) const { return aRow != ERHand || iHand; }
	TInt Least() const { return iPage < 0 ? 0 : First(iPage); }
	TInt Beyond() const { return iPage < 0 ? static_cast<TInt>(EGroups) : First(iPage + 1); }
	TInt RowH() const { return Sc(iPage < 0 ? 60 : 52); }
	TInt PictureH() const { return iPage <= EGShell ? 0 : Min(Sc(158), Max(Sc(118), Band().Height() * 45 / 100)); }		// lower on a display that lies down: the rows need the room
	TInt Top(TInt aRow) const
		{
		TInt y = PictureH() + Sc(4);
		for (TInt r = Least(); r < aRow; r++)
			y += iPage < 0 || There(r) ? RowH() : 0;
		return y;
		}
	TRect Band() const { return TRect(0, iHeadH, iW, iH - iToolH); }
	TInt PageHeight() const { return Top(Beyond()) + Sc(8); }
	TRect RowRect(TInt aRow) const { const TInt y = Band().iTl.iY + Top(aRow) - iScroll; return TRect(0, y, iW, y + RowH()); }
	TInt Hit(const TPoint& aP) const
		{
		for (TInt r = Least(); r < Beyond(); r++)
			if ((iPage < 0 || There(r)) && RowRect(r).Contains(aP))
				return r;
		return -1;
		}

	// ---- drawing -------------------------------------------------------------------------------------------------------------------------------------------------
	void DrawFrame(CBitmapContext& aGc) const
		{
		Head(aGc, iPage < 0 ? _L("Etesian settings") : GroupName(iPage));
		Key(aGc, LeftKey(), EBack);
		if (ToRestart())
			Go(aGc, _L("Restart"));
		}
	void DrawPage(CBitmapContext& aGc, const TRect& aStrip) const
		{
		if (PictureH())
			{
			const TInt y = Band().iTl.iY - iScroll + Sc(6);
			const TRect p(Sc(11), y, iW - Sc(11), y + PictureH() - Sc(10));
			if (p.Intersects(aStrip))
				DrawPicture(aGc, p);
			}
		for (TInt r = Least(); r < Beyond(); r++)
			{
			const TRect at = RowRect(r);
			if (!at.Intersects(aStrip))
				continue;
			if (iPage < 0)
				DrawTopic(aGc, r, at);
			else if (There(r))
				DrawRow(aGc, r, at);
			}
		}
	void DrawTopic(CBitmapContext& aGc, TInt aGroup, const TRect& aR) const
		{
		static const TInt8 next[] = { 42, 28, 62, 50, 42, 72 };
		Ground(aGc, aGroup, aR);
		const TInt side = Sc(40), x = Sc(14) + side + Sc(12), end = aR.iBr.iX - Sc(36), mid = aR.iTl.iY + aR.Height() / 2 + Sc(2);
		const TRect tile(TPoint(Sc(14), aR.iTl.iY + (aR.Height() - side) / 2), TSize(side, side));
		iShapes->Squircle(aGc, tile, 0, EtRgb(aGroup == iHeld || aGroup == iSel ? iInk.page : iInk.field));
		TopicSign(aGc, aGroup, tile, EtRgb(iInk.text));
		Text(aGc, EFRow, GroupName(aGroup), TRect(x, aR.iTl.iY + Sc(8), end, mid), EtRgb(iInk.text));
		Text(aGc, EFSum, Inside(aGroup), TRect(x, mid, end, aR.iBr.iY - Sc(8)), EtRgb(iInk.dim));
		Way(aGc, TRect(TPoint(aR.iBr.iX - Sc(34), aR.iTl.iY + (aR.Height() - Sc(24)) / 2), TSize(Sc(24), Sc(24))), next, 3, Sc(2), EtRgb(iInk.faint));
		}
	static TRect Part(const TRect& aR, TInt aL, TInt aT, TInt aRight, TInt aB)		// in hundredths of a square
		{
		const TInt w = aR.Width();
		return TRect(aR.iTl.iX + aL * w / 100, aR.iTl.iY + aT * w / 100, aR.iTl.iX + aRight * w / 100, aR.iTl.iY + aB * w / 100);
		}
	void TopicSign(CBitmapContext& aGc, TInt aGroup, const TRect& aR, TRgb aC) const
		{
		static const TInt8 roof[] = { 24, 50, 50, 27, 76, 50 }, walls[] = { 33, 47, 33, 72, 67, 72, 67, 47 }, one[] = { 28, 34, 72, 34 }, two[] = { 28, 50, 72, 50 }, three[] = { 28, 66, 56, 66 },
			way[] = { 27, 50, 73, 50 }, tip[] = { 57, 34, 73, 50, 57, 66 }, bow[] = { 38, 47, 38, 36, 44, 28, 56, 28, 62, 36, 62, 47 }, foot[] = { 45, 69, 55, 69 };
		const TInt pen = Sc(2);
		switch (aGroup)
			{
		case EGShell: iShapes->Outline(aGc, Part(aR, 34, 22, 66, 78), Sc(3), pen, aC); Way(aGc, aR, foot, 2, pen, aC); break;
		case EGHome: Way(aGc, aR, roof, 3, pen, aC); Way(aGc, aR, walls, 4, pen, aC); break;
		case EGApps:
			iShapes->Squircle(aGc, Part(aR, 27, 27, 47, 47), 0, aC);
			iShapes->Squircle(aGc, Part(aR, 53, 27, 73, 47), 0, aC);
			iShapes->Squircle(aGc, Part(aR, 27, 53, 47, 73), 0, aC);
			iShapes->Squircle(aGc, Part(aR, 53, 53, 73, 73), 0, aC);
			break;
		case EGNews: Way(aGc, aR, one, 2, pen, aC); Way(aGc, aR, two, 2, pen, aC); Way(aGc, aR, three, 2, pen, aC); break;
		case EGHand: Way(aGc, aR, way, 2, pen, aC); Way(aGc, aR, tip, 3, pen, aC); break;
		default: iShapes->Fill(aGc, Part(aR, 30, 46, 70, 74), Sc(3), aC); Way(aGc, aR, bow, 6, pen, aC); break;
			}
		}

	// ---- the picture at the top of a page: small, always on black, and always as the values under it say ---------------------------------------------------------
	static TRgb Tile(TInt aI)
		{
		static const TUint32 k[] = { 0x2A86D8, 0x35B34A, 0xE6007E, 0xF07D00, 0x8E44AD, 0x09A7CC, 0xE8483F, 0x5C5C5C };
		return EtRgb(k[aI & 7]);
		}
	// one icon; without "Same shape for all icons" each has its own
	void Icon(CBitmapContext& aGc, const TRect& aR, TInt aI, TBool aSame) const
		{
		const TInt shape = aSame ? 0 : aI % 3;
		if (shape == 0)
			iShapes->Squircle(aGc, aR, 0, Tile(aI));
		else
			iShapes->Fill(aGc, aR, shape == 1 ? aR.Width() / 2 : Sc(2), Tile(aI));
		}
	void Icons(CBitmapContext& aGc, const TRect& aR, TInt aCols, TInt aRows, TInt aSide, TInt aFrom, TBool aSame) const
		{
		for (TInt i = 0; i < aCols * aRows; i++)
			{
			const TInt cw = aR.Width() / aCols, ch = aR.Height() / aRows;
			Icon(aGc, TRect(TPoint(aR.iTl.iX + i % aCols * cw + (cw - aSide) / 2, aR.iTl.iY + i / aCols * ch + (ch - aSide) / 2), TSize(aSide, aSide)), aFrom + i, aSame);
			}
		}
	// a phone with an empty screen of this colour; gives the screen
	TRect Phone(CBitmapContext& aGc, TInt aMid, const TRect& aIn, TRgb aScreen) const
		{
		const TInt h = aIn.Height() - Sc(14), w = h * 9 / 16;
		const TRect r(TPoint(aMid - w / 2, aIn.iTl.iY + Sc(7)), TSize(w, h));
		iShapes->Fill(aGc, r, Sc(6), EtRgb(0x6E6E6E));
		TRect in(r);
		in.Shrink(Max(1, Sc(1)), Max(1, Sc(1)));
		iShapes->Fill(aGc, in, Sc(5), aScreen);
		in.Shrink(Sc(3), Sc(4));
		return in;
		}
	// lines instead of words
	void Lines(CBitmapContext& aGc, const TRect& aR, TInt aCount, TRgb aColour) const
		{
		const TInt h = aR.Height() / aCount, thick = Max(2, Sc(3));
		for (TInt i = 0; i < aCount; i++)
			iShapes->Fill(aGc, TRect(TPoint(aR.iTl.iX, aR.iTl.iY + i * h + (h - thick) / 2), TSize(aR.Width() * (i & 1 ? 60 : 92) / 100, thick)), thick / 2, aColour);
		}
	void DrawPicture(CBitmapContext& aGc, const TRect& aR) const
		{
		iShapes->Fill(aGc, aR, Sc(10), EtRgb(0x393839));
		TRect in(aR);
		in.Shrink(Max(1, Sc(1)), Max(1, Sc(1)));
		iShapes->Fill(aGc, in, Sc(9), EtRgb(0x0A0A0A));
		const TInt mid = (in.iTl.iX + in.iBr.iX) / 2, quarter = Min(in.Width() / 4, Sc(80));
		switch (iPage)
			{
		case EGHome:
			{
			const TBool on = iV[ERWidgets] != 0;
			TRect s = Phone(aGc, on ? mid + quarter : mid, in, KRgbBlack);
			Icons(aGc, s, 4, 6, s.Width() / 6, 0, ETrue);
			if (!on)
				break;
			s = Phone(aGc, mid - quarter, in, KRgbBlack);
			const TInt part = s.Height() / 4, gap = Sc(3);
			Text(aGc, EFLetter, _L("12:45"), TRect(s.iTl, TSize(s.Width(), part)), KRgbWhite, CGraphicsContext::ECenter);
			for (TInt i = 1; i < 4; i++)
				{
				const TRect w(s.iTl.iX, s.iTl.iY + i * part + gap, s.iBr.iX, s.iTl.iY + (i + 1) * part);
				iShapes->Fill(aGc, w, Sc(4), EtRgb(0x2A2A2C));
				TRect t(w);
				t.Shrink(Sc(4), Sc(3));
				if (i < 3)
					Lines(aGc, t, 2, EtRgb(0x8C8C8C));
				else
					Icons(aGc, t, 4, 1, Min(t.Height(), t.Width() / 6), 2, ETrue);
				}
			break;
			}
		case EGApps:
			{
			// the grid with its badges and the row under it, and an application on the chosen background
			const TBool same = iV[ERShape] != 0, row = iV[ERApps] != 0;
			const TRect g(in.iTl.iX + Sc(6), in.iTl.iY + Sc(6), mid + Sc(14), in.iBr.iY - Sc(6));
			const TInt low = row ? g.Height() / 3 : 0;
			const TRect top(g.iTl.iX, g.iTl.iY, g.iBr.iX, g.iBr.iY - low);
			const TInt rows = row ? 2 : 3, cw = top.Width() / 4, ch = top.Height() / rows, side = Min(Sc(28), ch - Sc(4));
			Icons(aGc, top, 4, rows, side, 0, same);
			for (TInt i = 1; iV[ERBadges] && i < 7; i += 5)			// on the second and the seventh icon
				{
				const TPoint at(top.iTl.iX + i % 4 * cw + (cw + side) / 2, top.iTl.iY + i / 4 * ch + (ch - side) / 2);
				const TInt d = iV[ERBadges] == 1 ? Sc(9) : Sc(16);
				const TRect b(at - TPoint(d * 2 / 3, d / 3), TSize(d, d));
				TRect rim(b);
				rim.Grow(Max(1, Sc(1)), Max(1, Sc(1)));
				iShapes->Fill(aGc, rim, rim.Height() / 2, EtRgb(0x0A0A0A));
				iShapes->Fill(aGc, b, d / 2, EtRgb(0x4591FF));
				if (iV[ERBadges] == 2)
					Text(aGc, EFLetter, i == 1 ? _L("3") : _L("1"), b, KRgbWhite, CGraphicsContext::ECenter);
				}
			if (row)
				{
				Bar(aGc, TRect(g.iTl.iX + Sc(6), top.iBr.iY, g.iBr.iX - Sc(6), top.iBr.iY + Max(1, Sc(1))), EtRgb(0x393839));
				Icons(aGc, TRect(g.iTl.iX, top.iBr.iY + Sc(2), g.iBr.iX, g.iBr.iY), 4, 1, side, 3, same);
				}
			const TEtInk& ink = EtInk(iV[ERGround]);
			const TRect s = Phone(aGc, (g.iBr.iX + in.iBr.iX) / 2, in, EtRgb(ink.page));
			iShapes->Fill(aGc, TRect(s.iTl.iX, s.iTl.iY, s.iTl.iX + s.Width() * 2 / 3, s.iTl.iY + Sc(6)), Sc(3), EtRgb(ink.text));
			Lines(aGc, TRect(s.iTl.iX, s.iTl.iY + Sc(14), s.iBr.iX, s.iBr.iY - Sc(18)), 6, EtRgb(ink.faint));
			iShapes->Fill(aGc, TRect(s.iTl.iX, s.iBr.iY - Sc(13), s.iBr.iX, s.iBr.iY), Sc(3), EtRgb(ink.barTop));
			break;
			}
		case EGNews:
			{
			const TEtInk& ink = EtInk(EEtLight);
			TRect s(in);
			s.Shrink(Sc(24), 0);
			s.iTl.iY += Sc(12);
			const TBool strip = iV[ERBanner] == 1;
			const TInt h = strip ? Sc(48) : Sc(22);
			Bar(aGc, s, EtRgb(ink.page));
			Bar(aGc, TRect(s.iTl, TSize(s.Width(), h)), EtRgb(strip ? 0x262626 : 0x000000));
			if (strip)
				{
				iShapes->Squircle(aGc, TRect(TPoint(s.iTl.iX + Sc(8), s.iTl.iY + Sc(8)), TSize(Sc(32), Sc(32))), 0, Tile(1));
				Text(aGc, EFLetter, _L("Anna"), TRect(s.iTl.iX + Sc(48), s.iTl.iY + Sc(6), s.iBr.iX - Sc(6), s.iTl.iY + Sc(24)), KRgbWhite);
				Text(aGc, EFLetter, _L("See you at eight"), TRect(s.iTl.iX + Sc(48), s.iTl.iY + Sc(24), s.iBr.iX - Sc(6), s.iTl.iY + Sc(42)), EtRgb(0xC8C8C8));
				}
			else
				Text(aGc, EFLetter, _L("Anna  See you at eight"), TRect(s.iTl.iX + Sc(8), s.iTl.iY, s.iBr.iX - Sc(8), s.iTl.iY + h), KRgbWhite);
			Lines(aGc, TRect(s.iTl.iX + Sc(12), s.iTl.iY + h + Sc(6), s.iBr.iX - Sc(12), s.iBr.iY - Sc(4)), 4, EtRgb(ink.line));
			break;
			}
		case EGHand:
			{
			// an application pulled as far as it has to go, and the small picture of single hand mode
			TRect s = Phone(aGc, iHand ? mid - quarter : mid, in, KRgbBlack);
			Icons(aGc, s, 4, 6, s.Width() / 6, 0, ETrue);
			const TEtInk& ink = EtInk(iV[ERGround]);
			TRect app(s);
			app.Grow(Sc(3), Sc(4));
			if (iV[EREdge])
				app.iTl.iX += app.Width() * iV[ERFar] / 100;
			Bar(aGc, app, EtRgb(ink.page == 0 ? 0x1C1C1C : ink.page));
			if (iV[EREdge])
				Bar(aGc, TRect(app.iTl, TSize(Max(2, Sc(2)), app.Height())), EtRgb(0x4591FF));
			if (!iHand)
				break;
			s = Phone(aGc, mid + quarter, in, EtRgb(0x1E1E1E));
			s.Grow(Sc(3), Sc(4));
			const TRect small(s.iBr.iX - s.Width() * iV[ERHand] / 100, s.iBr.iY - s.Height() * iV[ERHand] / 100, s.iBr.iX, s.iBr.iY);
			Bar(aGc, small, KRgbBlack);
			Icons(aGc, small, 4, 6, Max(2, small.Width() / 7), 0, ETrue);
			break;
			}
		default:
			if (iV[ERStandby])
				{
				const TInt h = in.Height() / 2;
				static const TUint32 colours[] = { 0xFFFFFF, 0x3D9BF0, 0x33C46B, 0xF2A33A, 0xE5484D };
				Text(aGc, EFHead, _L("12:45"), TRect(in.iTl.iX, in.iTl.iY + Sc(22), in.iBr.iX, in.iTl.iY + h + Sc(4)), EtRgb(colours[iV[ERColour]]), CGraphicsContext::ECenter);
				Text(aGc, EFLetter, _L("Friday 20 November"), TRect(in.iTl.iX, in.iTl.iY + h + Sc(4), in.iBr.iX, in.iTl.iY + h + Sc(24)), EtRgb(colours[iV[ERColour]]), CGraphicsContext::ECenter);
				}
			else
				Text(aGc, EFLetter, _L("Off: the screen goes dark"), in, EtRgb(0x8C8C8C), CGraphicsContext::ECenter);
			break;
			}
		}
	TRect SwitchRect(const TRect& aRow) const { return TRect(TPoint(aRow.iBr.iX - Sc(11) - Sc(46), aRow.iTl.iY + (aRow.Height() - Sc(28)) / 2), TSize(Sc(46), Sc(28))); }
	void DrawRow(CBitmapContext& aGc, TInt aRow, const TRect& aR) const
		{
		Ground(aGc, aRow, aR);
		const TBool sw = IsSwitch(aRow), words = sw || aRow == ERFeeds;
		const TInt x = Sc(14), end = aR.iBr.iX - (sw ? Sc(68) : Sc(14)), mid = aR.iTl.iY + Sc(28);
		Text(aGc, EFRow, Title(aRow), TRect(x, aR.iTl.iY + Sc(6), end, mid), EtRgb(iInk.text));
		TBuf<64> v;
		if (words)
			v = Hint(aRow);
		else
			Value(aRow, v);
		Text(aGc, EFSum, v, TRect(x, mid, end, aR.iBr.iY - Sc(6)), EtRgb(words ? iInk.dim : iInk.accent));
		if (sw)
			Switch(aGc, SwitchRect(aR), iV[aRow] != 0);
		}

	// ---- touch and keys ------------------------------------------------------------------------------------------------------------------------------------------
	void Turn(TInt aPage)
		{
		const TInt was = iPage;
		Slide((aPage >= 0) - (was >= 0));
		Still();
		if (was < 0)
			iMainScroll = iScroll;
		iPage = aPage;
		iSel = aPage < 0 && iKeys ? was : aPage >= 0 && iKeys ? First(aPage) : -1;
		iScroll = aPage < 0 ? iMainScroll : 0;
		iScroll = Max(0, Min(iScroll, MaxScroll()));
		iRoll->Stale();
		}
	TBool StepBack()
		{
		if (iPage < 0)
			return EFalse;
		Turn(-1);
		return ETrue;
		}
	void TappedL(const TPoint& aAt, TInt aHeld)
		{
		if (ToRestart() && GoKey().Contains(aAt) && GoKey().Contains(iDown))
			Restart();
		else if (aHeld >= 0 && aHeld == Hit(aAt))
			{
			iSel = -1;
			iKeys = EFalse;
			ActivateL(aHeld);
			}
		}
	void ActivateL(TInt aRow)
		{
		if (iPage < 0)
			{
			Turn(aRow);
			DrawNow();
			return;
			}
		if (IsSwitch(aRow))
			{
			Set(aRow, iV[aRow] ? 0 : 1);
			return;
			}
		if (aRow == ERFeeds)
			{
			TRAPD(r, TEtTell::OpenL(iCoeEnv->WsSession(), TUid::Uid(KEtFeedsUid), KEtFeedsAccount));
			RDebug::Printf("PH: [etesianshell] account of Feeds: %d", r);
			return;
			}
		iSheet->Begin(aRow, Title(aRow), Chosen(aRow));
		if (aRow == ERHand)
			{
			TBuf<32> t;
			for (TInt v = TEtHand::KLeast; v <= TEtHand::KMost; v += TEtHand::KStep)
				{
				t.Format(_L("%d %%"), v);
				iSheet->Row(t);
				}
			}
		else
			for (TInt i = 0; Name(aRow, i).Length(); i++)
				iSheet->Row(Name(aRow, i));
		ShowSheet();
		DrawNow();
		}
	void SheetPicked(TInt aSheet, TInt aRow)
		{
		if (aSheet == ERShell)
			ChooseShell(aRow);
		else
			Set(aSheet, aSheet == ERFar ? 50 - 10 * aRow : aSheet == ERHand ? TEtHand::KLeast + aRow * TEtHand::KStep : aRow);
		}
	TBool KeyL(TUint aCode)
		{
		const TBool up = aCode == EKeyUpArrow;
		if (up || aCode == EKeyDownArrow)
			{
			iKeys = ETrue;
			TInt to = iSel < 0 ? (up ? Beyond() - 1 : Least()) : iSel + (up ? -1 : 1);
			if (iPage >= 0 && to >= Least() && to < Beyond() && !There(to))
				to += up ? -1 : 1;
			if (to >= Least() && to < Beyond())
				iSel = to;
			iRoll->Stale();
			Show(iSel == Least() ? 0 : Top(iSel), Top(iSel) + RowH() + Sc(8));		// the first row with the picture above it
			DrawNow();
			return ETrue;
			}
		if (aCode != EKeyEnter && aCode != EKeyDevice3)
			return EFalse;
		if (iSel >= 0)
			ActivateL(iSel);
		return ETrue;
		}

	TInt iPage = -1;						// the topic whose page is open, -1 = the main page
	TInt iMainScroll = 0;
	TBool iKeys = EFalse;					// the last choice was made with the keys
	TInt iV[ERows];							// what is chosen in each row
	TInt iScreenWas = 0;
	TBool iHand = TEtHand::Now() >= 0;		// this display can show the small picture of single hand mode
	};

GLDEF_C TInt E32Main() { return RunEtesian<CEtSettings>(); }
