// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etesianhome.cpp -- the Etesian Home application: the three horizontal views of the Etesian
// phone Home (guide chapter 20), drawn with CWindowGc in one CONE window (plain CONE/Avkon C++, no Qt, no Phorepoc-only API):
//   Events        | Applications | Open apps
//   * a black 24 dp status bar (name left, clock right) and three page dots (tap, or swipe, or Left/Right at the edges);
//   * Applications: the apps of the application list in a 4-column grid (more when wider), each a top-lit dark squircle (n = 2.8) with the app's icon;
//   * Open apps: the running applications as cards with their live picture (ALFRED; with the Classic renderer the app's last frame), tap = bring to the front; edit mode (long press
//     on a card, or Backspace) dims the previews, shows the red close squircle at each card's top-right and the lit Done / Close all buttons;
//     the list is the stock task switcher's (tsfswdatalist.cpp): no embedded groups, no hidden window groups, not the hidden-apps
//     property (KPSUidUikon/KUikAppHiddenList), not screensaver / idle, only apps apparc knows on the main screen;
//   * Events: day and date, then the notifier sources an application may read: missed calls (Logs' CenRep counter) and unread messages
//     (the message server's Inbox), tap opens Logs / Messages;
//   * type: Fira Sans (SIL OFL, shipped in the package) at the Etesian scale: 16 Light body, 16 Bold titles, 14 Regular summaries,
//     13 Regular labels, 12 meta, 15 Bold buttons; falls back to the Eikon faces when it is not installed;
//   * the Menu key (captured at a higher priority than the cap server): short = Home, Applications; long (0.6 s) = Open apps.
//     At its key down Home copies the screen (CWsScreenDevice::CopyScreenToBitmap): that is the foreground application's last frame,
//     its preview card.
// It is the shell's idle application (etesianlaunch.exe starts it; the selector publishes its UID as the active idle application) and,
// like the stock idle, publishes KPSIdlePhase1Ok when it is up. Sizes are in dp of a 320 dp wide reference (the shorter screen side).
#include <e32debug.h>
#include <e32math.h>
#include <hal.h>
#include <e32property.h>
#include <eikstart.h>
#include <aknapp.h>
#include <akndoc.h>
#include <aknappui.h>
#include <coecntrl.h>
#include <eikenv.h>
#include <eikappui.h>
#include <eikbtgpc.h>
#include <avkon.hrh>
#include <apgcli.h>
#include <apgtask.h>
#include <apgwgnam.h>
#include <apgicnfl.h>
#include <aknsutils.h>
#include <akniconutils.h>
#include <akntasklist.h>
#include <apacmdln.h>
#include <centralrepository.h>
#include <msvapi.h>
#include <msvids.h>
#include <fbs.h>
#include <bitdev.h>
#include <bitstd.h>
#include <gdi.h>
#include <w32std.h>
#include <etel3rdparty.h>
#include <aknsoftnotifier.h>
#include <aknkeylock.h>
#include <eikedwin.h>
#include <aknedsts.h>
#include <aknedstsobs.h>
#include <imageconversion.h>
#include "etlive.h"
#include "../phedevmenu/pheshellapps.h"
#include <utf.h>
#include <apgnotif.h>
#include "etesianhome.hrh"
#include "etshapes.h"
#include "etframe.h"
#include "etmove.h"
#include "ettell.h"
#include "etroll.h"
#include "etscale.h"
#include "etmusic.h"
#include "etstatus.h"
#include "etweather.h"
#include "etanswer.h"
#include "etcallbar.h"
#include "etsigns.h"
#include "etnative.h"
#include "etvolume.h"
#include "etpower.h"
#include "etevents.h"
#include "etwidgets.h"
#include "etsheet.h"
#include "etbanner.h"
#include "etkeep.h"
#include "etsounds.h"
#include "etdeck.h"
#include "etstandby.h"
#include "ethand.h"
#include "../etesiancontacts/etface.h"

const TUint32 KEtesianPhoneUid = 0xE7016B53;		// the dialler of this package
const TUid KEtesianHomeUid = { 0xE7016B50 };
const TUid KLogsAppUid = { 0x101F4CD5 };
const TUid KMessagesAppUid = { 0x100058C5 };
const TUid KMailIconUid = { 0xE7016B5C };		// no application: the picture of an envelope in the Etesian theme
const TUid KCalendarAppUid = { 0x10005901 };
const TUid KEtesianClockUid = { 0xE7016B59 }, KEtesianCalendarUid = { 0xE7016B5B }, KEtesianMessagesUid = { 0xE7016B58 }, KMusicPlayerUid = { 0x102072C3 }, KEtesianFeedsUid = { KEtFeedsUid };
const TUid KCRUidLogs = { 0x101F874E };
const TUint32 KLogsNewMissedCalls = 6;
// the stock task switcher's exclusions (tsfswengine): the hidden-apps property, and apps that are never shown
const TUid KPSUidUikonCat = { 0x101F8773 };
const TUint32 KUikAppHiddenList = 0x10;
const TUint32 KAlwaysHiddenUids[] = { 0x100056CF /* screensaver */, 0x102750F0 /* idle app */, 0x10283322 /* lock program */ };

// Etesian dark-mode tokens (design/tokens, AGPL-3.0-only)
const TUint32 KColBg = 0x000000;
const TUint32 KColFg = 0xFFFFFF;
const TUint32 KColFg2 = 0xC8C8C8;
const TUint32 KColAccent = 0x4591FF;
const TUint32 KColRim = 0x393839;
const TUint32 KColCard = 0x1C1C1C;
const TUint32 KColCall = 0x62AE2E;

_LIT(KFiraRegular, "Fira Sans");
_LIT(KFiraLight, "Fira Sans Light");

static TRgb Rgb(TUint32 aRgb) { return TRgb((aRgb >> 16) & 0xFF, (aRgb >> 8) & 0xFF, aRgb & 0xFF); }
class CEtApp : public CBase
	{
public:
	~CEtApp() { delete iCaption; FreeIcon(); FreeSmall(); }
	void FreeIcon()
		{
		delete iIcon;
		delete iBmp;
		delete iMask;
		iIcon = NULL;
		iBmp = iMask = NULL;
		}
	void FreeSmall()
		{
		for (TInt i = 0; i < ESmall; i++)
			{
			delete iSmall[i];
			iSmall[i] = NULL;
			delete iSmallMask[i];
			iSmallMask[i] = NULL;
			}
		}
	enum { ESmall = 4 };
	TBool iOwn;		// one of this shell's own applications (its .apps file)
	TUid iUid;
	HBufC* iCaption = NULL;
	CApaMaskedBitmap* iIcon = NULL;
	CFbsBitmap* iBmp = NULL;		// the skin-aware (MIF / SVG) app icon and its mask, sized for the tile
	CFbsBitmap* iMask = NULL;
	TBool iWaiting = EFalse;	// its icon is to be drawn (again)
	TBool iIsSq = EFalse;		// the icon's own mask is already a squircle (see IsSquircleMask)
	TInt iUsed = 0, iOpened = 0, iInstalled = 0;		// for the order: how often started from here; minutes since 2000 of the last start and of the installation
	TInt iFolder = 0;			// the folder it is in, 0 = none
	TBool iIsFolder = EFalse;	// the entry is a folder: iUid is its number (1...), iCaption its name
	CFbsBitmap* iSmall[ESmall] = {};		// a folder's first applications, small
	CFbsBitmap* iSmallMask[ESmall] = {};
	TInt iScalePct = 100;		// the icon is drawn this much larger so that the opaque box of its mask fills the tile (the pictures carry a transparent inset)
	};

const TInt KPreviewStep = 2500000;		// us

// the last frame of an application, copied from the screen when the Menu key went down while it was in front
class CEtThumb : public CBase
	{
public:
	~CEtThumb() { delete iBmp; delete iDim; }
	TInt iWgId = 0;
	CFbsBitmap* iBmp = NULL;
	CFbsBitmap* iDim = NULL;		// the same at 50 % (edit mode)
	TBool iLive = EFalse;			// iBmp follows ALFRED's pictures
	TUint32 iSum = 0;				// of the screen iBmp was made from
	};

// one running application: its window group, its list entry (icon, caption) and last frame
class CEtCard : public CBase
	{
public:
	~CEtCard() { delete iName; delete iOwnApp; }
	TInt iWgId = 0;
	TUid iUid;
	const CEtApp* iApp = NULL;		// the application list's entry, or the own one for an app the list does not show
	CEtApp* iOwnApp = NULL;
	HBufC* iName = NULL;
	};

// the message server wants an observer; the Events view only counts the Inbox, so it ignores every event
class CEtMsvObserver : public MMsvSessionObserver
	{
public:
	void HandleSessionEventL(TMsvSessionEvent, TAny*, TAny*, TAny*) {}
	};

_LIT(KMenuCharging, "  (charging)");
_LIT(KMenuNone, "");
enum TEtPage { EPageEvents = 0, EPageApps = 1, EPageOpen = 2, EPageWidgets = 3, EPageCount };		// Widgets is there when the settings say so
const TInt KNoPage = -100;		// "no page": the settle springs back (a page of -1 is a real target: Events wraps to Open apps)
static const TBool KShowPageDots = EFalse;		// a setting in the guide; off by default
// the fonts of the Etesian type scale (guide 03)
enum TEtFont { EFLabel, EFBody, EFTitle, EFSum, EFXs, EFXsB, EFBtn, EFDay, EFDate, EFBig, EFCount };

// the signal strength and the network's name for the status bar: CTelephony, polled every 15 s; -1 / empty = no data (the
// PC image has no modem: no bars are drawn and the bar keeps the product name). The S^3 home screen shows the operator
// name the same way (idlefw devicestatus: the registered network's name).
class MEtSignalObserver
	{
public:
	virtual void SignalChanged(TInt aBars) = 0;
	virtual void NetworkNameChanged(const TDesC& aName) = 0;
	virtual void NetworkKindChanged(TInt aAct) = 0;
	};
class CEtSignal : public CActive
	{
public:
	static CEtSignal* NewL(MEtSignalObserver& aObs)
		{
		CEtSignal* s = new (ELeave) CEtSignal(aObs);
		CleanupStack::PushL(s);
		s->iTel = CTelephony::NewL();
		User::LeaveIfError(s->iTimer.CreateLocal());
		CActiveScheduler::Add(s);
		s->Ask();
		CleanupStack::Pop(s);
		return s;
		}
	~CEtSignal()
		{
		Cancel();
		iTimer.Close();
		delete iTel;
		}
private:
	CEtSignal(MEtSignalObserver& aObs) : CActive(EPriorityLow), iObs(aObs), iPkg(iSig), iNamePkg(iName) {}
	enum TStep { ESignal, EName, EWait };
	void Ask()
		{
		iStep = ESignal;
		iTel->GetSignalStrength(iStatus, iPkg);
		SetActive();
		}
	void RunL()
		{
		switch (iStep)
			{
		case ESignal:
			iObs.SignalChanged(iStatus.Int() == KErrNone ? (TInt)iSig.iBar : -1);
			iStep = EName;
			iTel->GetCurrentNetworkName(iStatus, iNamePkg);
			SetActive();
			return;
		case EName:
			iObs.NetworkNameChanged(iStatus.Int() == KErrNone ? TPtrC(iName.iNetworkName) : TPtrC());
			{
			// the radio access technology the modem reports (3GPP TS 27.007, <AcT>); no property on older systems
			TInt act = -1;
			if (RProperty::Get(TUid::Uid(0x10202999), 0x50484154, act) != KErrNone)
				act = -1;
			iObs.NetworkKindChanged(act);
			}
			iStep = EWait;
			iTimer.After(iStatus, 15000000);
			SetActive();
			return;
		default:
			Ask();
			return;
			}
		}
	void DoCancel()
		{
		if (iStep == EWait)
			iTimer.Cancel();
		else if (iStep == EName)
			iTel->CancelAsync(CTelephony::EGetCurrentNetworkNameCancel);
		else
			iTel->CancelAsync(CTelephony::EGetSignalStrengthCancel);
		}
	MEtSignalObserver& iObs;
	CTelephony* iTel = NULL;
	CTelephony::TSignalStrengthV1 iSig;
	CTelephony::TSignalStrengthV1Pckg iPkg;
	CTelephony::TNetworkNameV1 iName;
	CTelephony::TNetworkNameV1Pckg iNamePkg;
	RTimer iTimer;
	TStep iStep = ESignal;
	};

// the ground of the text field: the editor paints itself in the skin's colour otherwise, white under the white text
class TEtFieldGround : public MCoeControlBackground
	{
public:
	void Draw(CWindowGc& aGc, const CCoeControl&, const TRect& aRect) const
		{
		aGc.SetPenStyle(CGraphicsContext::ENullPen);
		aGc.SetBrushStyle(CGraphicsContext::ESolidBrush);
		aGc.SetBrushColor(TRgb(0x26, 0x26, 0x26));
		aGc.DrawRect(aRect);
		}
	};

class MEtStatusActions
	{
public:
	virtual void StatusLock() = 0;
	virtual TBool Locked() const = 0;				// the lock screen, or the question for the code, is in front of everything
	virtual void NewEvent(CEtEvent::TKind aKind, TInt aId, const TDesC& aTitle, const TDesC& aText, TInt aIcon) = 0;
	virtual void FaceCome() = 0;					// a person's picture is there now
	virtual void MusicChanged() = 0;
	virtual TBool ComeBeside(TInt aGroup) = 0;		// it stands beside the display, in front of the home screen, and waits for StartIn
	virtual TBool StartIn(TInt aGroup) = 0;			// it slides in; EFalse: it is gone
	virtual TBool BringIn(TInt aGroup) = 0;			// an open application slides in over the home screen; EFalse: it cannot, and nothing has happened
	virtual void Await(TUid aUid) = 0;				// this program has been started: it slides in when it is ready
	virtual TBool Moving() const = 0;
	virtual TBool Awaiting() const = 0;				// a program is starting, or a finger is on an edge: nothing that takes long now
	};

class CEtHomeContainer : public CCoeControl, public MEtSignalObserver, private MPheLiveViewObserver, private MEtStatusMenu, private MEtEventsOwner, private MEtBook, private MEtFaces, private MEtWidgetsOwner, private MEtSheet, private MEikEdwinObserver, private MEtNews, private MEtStoryWatch, private MEtWeather, private MEtCallBar, private MEtRolled, private MApaAppListServObserver
	{
public:
	CEtHomeContainer() { for (TInt i = 0; i < EFCount; i++) iF[i] = NULL; }
	~CEtHomeContainer()
		{
		delete iSinkTimer;
		FreeFar();
		delete iAppNews;
		delete iAppTimer;
		delete iSignal;
		delete iCallBar;
		delete iSigns;
		delete iClock;
		delete iWatch;
		delete iPreviewTimer;
		iLive.Close();
		delete iAnimTimer;
		delete iNews;
		delete iKeep;
		delete iMenu;
		delete iWidgets;
		FreeMost();
		delete iMusic;
		delete iWeather;
		delete iAnswer;
		delete iSheet;
		delete iField;
		delete iEv;
		delete iStories;
		delete iFaces;
		delete iBook;
		delete iShapes;
		delete iIdle;
		FreeStrip();
		delete iIconTimer;
		delete iMenuTimer;
		delete iCloseTimer;
		delete iSounds;
		delete iHoldTimer;
		delete iGlideTimer;
		delete iRoll;
		iCards.ResetAndDestroy();
		iThumbs.ResetAndDestroy();
		iGrid.Close();
		iMembers.Close();
		iRowApps.Close();
		iPinned.Close();
		iOrdered.Close();
		iApps.ResetAndDestroy();
		iOld.ResetAndDestroy();
		iLs.Close();
		ReleaseFonts();
		}
	void ConstructL(const TRect& aRect)
		{
		CreateWindowL();
		// WSERV clears a redraw to the window's background first: the default is white, which flashed for a frame on a
		// fast swipe (the phone gate, boot 3195); Home's own drawing is dark
		Window().SetBackgroundColor(KRgbBlack);
		SetRect(aRect);
		Window().SetPointerGrab(ETrue);
		EnableDragEvents();
		Layout(aRect);
		User::LeaveIfError(iLs.Connect());
		iAppTimer = CPeriodic::NewL(CActive::EPriorityLow);
		iAppNews = CApaAppListNotifier::NewL(this, CActive::EPriorityLow);		// first: nothing that comes while the list is read is missed
		iIconTimer = CPeriodic::NewL(CActive::EPriorityIdle);
		TRAPD(k, iKeep = CEtKeep::NewL());							// before a setting is read: they may come from a backup
		if (k != KErrNone)
			RDebug::Printf("PH: [etesianhome] settings not kept for a backup: %d", k);
		LoadAppsL();
		NextIcons(700);			// what is in the rasterizer's cache is there at once
		iWatch = CPeriodic::NewL(CActive::EPriorityLow);
		iPreviewTimer = CPeriodic::NewL(CActive::EPriorityLow);
		iLive.StartL(*this);
		iShapes = new (ELeave) CEtShapes;
		iMusic = new (ELeave) CEtMusic(*iShapes, TCallBack(MusicChanged, this));
		iMenu = new (ELeave) CEtStatusMenu(*this, *iShapes, *iMusic);
		iSheet = new (ELeave) CEtSheet(*this, *iShapes);
		iWeather = CEtWeather::NewL(*this);
		iAnswer = new (ELeave) CEtAnswer;
		iBook = new (ELeave) CEtBook(*this);			// opened when the first message or call comes
		iFaces = new (ELeave) CEtFaces(*iBook, *this);
		iStories = new (ELeave) CEtStoryWatch(*this);
		TRAPD(watch, iStories->ConstructL());
		if (watch != KErrNone)
			RDebug::Printf("PH: [etesianhome] news: %d", watch);
		iEv = CEtEvents::NewL(*this, *iShapes, *iStories);
		iWidgets = new (ELeave) CEtWidgets(*this, *iShapes, *iEv, *iWeather, *iMusic);
		LayEvents();
		ReadPages();
		ReadBadges();
		LoadPinned();
		ReadRow();
		MakeRow();
		iAnimTimer = CEtFrames::NewL(CActive::EPriorityHigh);
		iIdle = CIdle::NewL(CActive::EPriorityIdle);
		TRAP_IGNORE(Window().EnableAdvancedPointers());
		iClock = CPeriodic::NewL(CActive::EPriorityLow);
		iClock->Start(15000000, 15000000, TCallBack(ClockTick, this));
		TRAP_IGNORE(iSignal = CEtSignal::NewL(*this));
		TRAP_IGNORE(iCallBar = CEtCallBar::NewL(*this));
		iSigns = new CEtSigns(TCallBack(SignsChanged, this));
		ReadBattery();
		iMenuTimer = CPeriodic::NewL(CActive::EPriorityHigh);
		iCloseTimer = CPeriodic::NewL(CActive::EPriorityLow);
		iSounds = new (ELeave) CEtSounds;
		iHoldTimer = CPeriodic::NewL(CActive::EPriorityStandard);
		iGlideTimer = CEtFrames::NewL(CActive::EPriorityStandard);
		iSinkTimer = CEtFrames::NewL(CActive::EPriorityStandard);
		iRoll = new (ELeave) CEtRoll;
		TRAPD(n, iNews = CEtNews::NewL(*this));
		if (n != KErrNone)
			RDebug::Printf("PH: [etesianhome] no notice of new messages: %d", n);
		ActivateL();
		}
	// geometry from the rectangle; the 320 dp reference is the SHORTER side, so a rotation keeps the sizes and changes the columns
	void Layout(const TRect& aRect)
		{
		iW = aRect.Width();
		iH = aRect.Height();
		iUnit = iW < iH ? iW : iH;
		iStatusH = Sc(24);
		iTile = Sc(54);			// app icon 80 n9px = 54 dp
		iMargin = Sc(11);		// the default margin, 16 n9px
		iCols = iW / Sc(76);
		if (iCols < 4)
			iCols = 4;
		iCellW = iW / iCols;
		ReleaseFonts();
		MakeFonts();
		iLabelH = iF[EFLabel]->HeightInPixels() + 2;
		iCellH = Sc(4) + iTile + Sc(4) + iLabelH + Sc(8);
		iBottomH = KShowPageDots ? Sc(36) : 0;		// no band under the grid unless the page dots are shown: the grid runs to the bottom edge
		iEditBandH = Sc(iW > iH ? 37 : 48);				// the bar of the Done / Close all buttons in edit mode
		TRAP_IGNORE(MakeLitL(iTileBmp, iMaskBmp, iTile, iTile, 0, ETrue, 0x2A2A2A, KNoMid, 0x080808, 0x505050, 0x393839));
		const TInt evt = Sc(44);		// notification thumbnails are 43-44 dp squircles
		TRAP_IGNORE(MakeLitL(iEvTile, iEvMask, evt, evt, 0, ETrue, 0x2A2A2A, KNoMid, 0x080808, 0x505050, 0x393839));
		iEvSize = evt;
		iXSize = 0;
		// Open apps: cards, 2 per row in portrait (the default), 4 in landscape; the preview keeps the screen's aspect
		iCardCols = iCardLevel > 0 ? iCardLevel : (iW > iH ? 4 : 2);
		iGap = iMargin;
		iCardW = (iW - (iCardCols + 1) * iGap) / iCardCols;
		iPrevW = iCardW - Sc(12);
		iPrevH = iPrevW * iH / iW;
		iCardH = Sc(6) + iPrevH + Sc(6) + iLabelH + Sc(8);
		iCardLeft = iGap;
		if (iCardCols == 1)
			{
			// the carousel: one card that fits the screen's height, centred
			const TInt availH = iH - iStatusH - iGap - iXSize / 3 - iBottomH - iGap - Sc(8);
			iPrevH = availH - Sc(6) - Sc(6) - iLabelH - Sc(8);
			iPrevW = iPrevH * iW / iH;
			iCardW = iPrevW + Sc(12);
			iCardLeft = (iW - iCardW) / 2;
			iCardH = Sc(6) + iPrevH + Sc(6) + iLabelH + Sc(8);
			}
		iScroll = 0;
		MakeRow();			// as many as there are columns now
		// the lit Done / Close all buttons and the red close squircle
		iBtnW = Sc(120);
		iBtnH = (55 * iUnit + 320) / 640;			// 27.5 dp: the 41 n9px of the edit bar
		for (TInt i = 0; i < EKeyWidths; i++)
			{
			const TInt w = i ? EditRect(0).Width() : iBtnW;
			TRAP_IGNORE(MakeLitL(iBtnBmp[i][0], iBtnMask[i], w, iBtnH, 0, 2, 0x1C1C1C, 0x101010, 0x080808, 0x393839, 0x393839));
			TRAP_IGNORE(MakeLitL(iBtnBmp[i][1], iBtnMask[i], w, iBtnH, 0, 2, 0x080808, KNoMid, 0x0C0C0C, 0x393839, 0x393839));
			}
		iXSize = iCardW * 28 / 100;
		TRAP_IGNORE(MakeLitL(iXBmp, iXMask, iXSize, iXSize, 0, ETrue, 0xF78673, KNoMid, 0xEF2C10, 0xFFB5A8, 0xB01E0C));
		TRAP_IGNORE(MakeLitL(iWxBmp, iWxMask, Sc(28), Sc(28), 0, ETrue, 0xF78673, KNoMid, 0xEF2C10, 0xFFB5A8, 0xB01E0C));
		}
	// Fira Sans (shipped in the package: \resource\fonts); when the face is not installed the font store hands back its default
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
	void MakeFonts()
		{
		iF[EFLabel] = MakeFont(KFiraRegular, Sc(13), EFalse);		// small: labels
		iF[EFBody] = MakeFont(KFiraLight, Sc(16), EFalse);		// default: body
		iF[EFTitle] = MakeFont(KFiraRegular, Sc(16), ETrue);		// events: titles 16 bold
		iF[EFSum] = MakeFont(KFiraRegular, Sc(14), EFalse);		// events: summary 14 regular
		iF[EFXs] = MakeFont(KFiraRegular, Sc(12), EFalse);		// meta, time
		iF[EFXsB] = MakeFont(KFiraRegular, Sc(12), ETrue);		// section header
		iF[EFBtn] = MakeFont(KFiraRegular, Sc(15), ETrue);		// button 15 bold
		iF[EFDay] = MakeFont(KFiraLight, Sc(32), EFalse);		// events header: the day, large light
		iF[EFDate] = MakeFont(KFiraLight, Sc(27), EFalse);		// the date, about 0.85 x the day
		iF[EFBig] = MakeFont(KFiraLight, Sc(56), EFalse);		// widgets: the time
		iOwnFonts = ETrue;
		for (TInt i = 0; i < EFCount; i++)
			if (!iF[i])
				iOwnFonts = EFalse;
		if (!iOwnFonts)
			{
			// all-or-nothing: without the Fira faces everything falls back to Eikon's
			iOwnFonts = ETrue;
			ReleaseFonts();
			for (TInt i = 0; i < EFCount; i++)
				iF[i] = (CFont*)(i == EFBody || i == EFSum || i == EFDay || i == EFDate || i == EFBig ? iEikonEnv->NormalFont() : (i == EFTitle || i == EFBtn ? iEikonEnv->TitleFont() : iEikonEnv->AnnotationFont()));
			}
		TFontSpec s1 = iF[EFLabel]->FontSpecInTwips();
		TFontSpec s2 = iF[EFBody]->FontSpecInTwips();
		RDebug::Print(_L("PH: [etesianhome] fonts: label '%S' body '%S' (own %d)"), &s1.iTypeface.iName, &s2.iTypeface.iName, iOwnFonts);
		}
	void ReleaseFonts()
		{
		if (iOwnFonts)
			for (TInt i = 0; i < EFCount; i++)
				if (iF[i])
					iCoeEnv->ScreenDevice()->ReleaseFont(iF[i]);
		iOwnFonts = EFalse;
		for (TInt i = 0; i < EFCount; i++)
			iF[i] = NULL;
		}

	// a copy of a bitmap drawn through a bitmap device (an extended skin bitmap is rendered by the draw), NULL when anything fails
	CFbsBitmap* SnapshotL(const CFbsBitmap* aSrc, TDisplayMode aMode)
		{
		CFbsBitmap* d = new CFbsBitmap;
		if (!d)
			return NULL;
		CFbsBitmapDevice* dev = NULL;
		CFbsBitGc* gc = NULL;
		TBool ok = EFalse;
		if (d->Create(aSrc->SizeInPixels(), aMode) == KErrNone)
			{
			TRAPD(e, dev = CFbsBitmapDevice::NewL(d); User::LeaveIfError(dev->CreateContext(gc)));
			if (e == KErrNone && gc)
				{
				gc->SetBrushStyle(CGraphicsContext::ESolidBrush);
				gc->SetBrushColor(KRgbBlack);
				gc->Clear();
				gc->BitBlt(TPoint(0, 0), aSrc);
				ok = ETrue;
				}
			}
		delete gc;
		delete dev;
		if (!ok)
			{
			delete d;
			d = NULL;
			}
		return d;
		}
	// whose picture an application shows: its own, or that of the stock application it stands for where the theme has none for it (a theme older than the application)
	static TUid IconUid(TUid aApp)
		{
		if (aApp == KMessagesAppUid)			// next to the shell's own Messages it is the one for mail and picture messages
			{
			TAknsItemID item;
			item.Set(EAknsMajorAppIcon, KMailIconUid.iUid);
			MAknsSkinInstance* const skin = AknsUtils::SkinInstance();
			return skin && skin->GetCachedItemData(item) ? KMailIconUid : aApp;
			}
		static const TUint32 k[][2] = { { 0xE7016B57, 0x101F4CCE }, { 0xE7016B58, 0x100058C5 }, { 0xE7016B59, 0x10005903 }, { 0xE7016B5A, 0x10005902 }, { 0xE7016B5B, 0x10005901 } };
		for (TInt i = 0; i < TInt(sizeof(k) / sizeof(k[0])); i++)
			if ((TUint32)aApp.iUid == k[i][0])
				{
				TAknsItemID item;
				item.Set(EAknsMajorAppIcon, aApp.iUid);
				MAknsSkinInstance* const skin = AknsUtils::SkinInstance();
				if (skin && !skin->GetCachedItemData(item))
					return TUid::Uid(k[i][1]);
				}
		return aApp;
		}
	// the icon the way the application menu gets it: through the skin (MIF / SVG icons are scaled, themed icons found)
	void LoadIconL(CEtApp& aApp)
		{
		aApp.FreeIcon();
		aApp.iIsSq = EFalse;
		aApp.iScalePct = 100;
		CFbsBitmap* bmp = NULL;
		CFbsBitmap* mask = NULL;
		TRAPD(ie, AknsUtils::CreateAppIconLC(AknsUtils::SkinInstance(), IconUid(aApp.iUid), EAknsAppIconTypeList, bmp, mask); CleanupStack::Pop(2));
		if (ie == KErrNone && bmp)
			{
			// first at the full tile size (the icon bare), to look at its mask; with the squircle setting on and a mask that is not one, the icon shrinks into the lit tile
			const TSize full(iTile, iTile);
			AknIconUtils::SetSize(bmp, full, EAspectRatioPreserved);
			if (mask)
				AknIconUtils::SetSize(mask, full, EAspectRatioPreserved);
			aApp.iIsSq = IsSquircleMask(mask, aApp.iUid.iUid);
			// the opaque box of the mask fills the tile: the stock S^3 icons carry a wide transparent inset (46-47 of 61 px, 75-77 %;
			// audit v0.4.4: drawn 16 % under the 54 dp tile), so the floor is 70 %; the icon is rendered again at the larger size, drawn 1:1
			aApp.iScalePct = iLastBoxPct >= 70 && iLastBoxPct < 100 ? 10000 / iLastBoxPct : 100;
			if (aApp.iScalePct > 100 && !(ShapeAll() && !aApp.iIsSq))
				{
				const TInt big = iTile * aApp.iScalePct / 100;
				AknIconUtils::SetSize(bmp, TSize(big, big), EAspectRatioPreserved);
				if (mask)
					AknIconUtils::SetSize(mask, TSize(big, big), EAspectRatioPreserved);
				}
			if (ShapeAll() && !aApp.iIsSq)
				{
				const TSize g(iTile * 62 / 100, iTile * 62 / 100);
				AknIconUtils::SetSize(bmp, g, EAspectRatioPreserved);
				if (mask)
					AknIconUtils::SetSize(mask, g, EAspectRatioPreserved);
				}
			// the skin's bitmaps live in the icon server's cache and can be compressed or released when the memory is needed: after some minutes the
			// grid went blank on the phone. The picture is copied once, here, into bitmaps of our own.
			CFbsBitmap* ownBmp = SnapshotL(bmp, EColor16MU);
			CFbsBitmap* ownMask = mask ? SnapshotL(mask, EGray256) : NULL;
			if (ownBmp && (ownMask || !mask))
				{
				delete bmp;
				delete mask;
				bmp = ownBmp;
				mask = ownMask;
				}
			else
				{
				delete ownBmp;
				delete ownMask;
				}
			aApp.iBmp = bmp;
			aApp.iMask = mask;
			}
		else
			{
			// the application's own icon, from AppArc. GetAppIcon gives the largest icon that FITS the size asked for, so an application
			// whose only icon is larger than the tile has none: a web-runtime widget keeps one 88 px icon in AppArc's own folder, which
			// CreateAppIconLC above cannot open (KErrPermissionDenied), and its cell stayed empty. Then the nearest size AppArc lists is
			// taken, as the menu service does (mcsiconutility.cpp); DrawIcon scales it into the tile.
			aApp.iIcon = CApaMaskedBitmap::NewLC();
			CleanupStack::Pop(aApp.iIcon);
			TInt ir = iLs.GetAppIcon(aApp.iUid, TSize(iTile, iTile), *aApp.iIcon);
			if (ir != KErrNone)
				{
				CArrayFixFlat<TSize>* sizes = new CArrayFixFlat<TSize>(4);
				if (sizes && iLs.GetAppIconSizes(aApp.iUid, *sizes) == KErrNone && sizes->Count() > 0)
					{
					TInt best = 0;		// the smallest one that covers the tile, else the largest
					for (TInt i = 1; i < sizes->Count(); i++)
						{
						const TInt w = sizes->At(i).iWidth, bw = sizes->At(best).iWidth;
						if ((bw < iTile && w > bw) || (bw >= iTile && w >= iTile && w < bw))
							best = i;
						}
					ir = iLs.GetAppIcon(aApp.iUid, sizes->At(best), *aApp.iIcon);
					}
				delete sizes;
				}
			if (ir != KErrNone)
				{
				delete aApp.iIcon;
				aApp.iIcon = NULL;
				}
			else
				{
				aApp.iIsSq = IsSquircleMask(aApp.iIcon->Mask(), aApp.iUid.iUid);
				aApp.iScalePct = iLastBoxPct >= 70 && iLastBoxPct < 100 ? 10000 / iLastBoxPct : 100;
				TRAP_IGNORE(ScaleIconL(aApp));
				}
			}
		}
	// The icons are drawn one after the other once the list is there: an icon takes up to half a second at the display's own size, and with a hundred of them the
	// shell came up only after most of a minute. Those that can be seen come first; a finger on the display goes before all of them
	void IconsLater()
		{
		iIconTimer->Cancel();
		iIconTimer->Start(20000, 20000, TCallBack(IconTick, this));
		}
	static TInt IconTick(TAny* aThis) { ((CEtHomeContainer*)aThis)->IconsStep(); return 1; }
	void IconsStep()
		{
		if (iFinger || iGlide.On() || iStripOn || iSinkWg || (iStatusAct && (iStatusAct->Moving() || iStatusAct->Awaiting())))
			return;									// again at the next tick
		const TInt r = NextIcons(40);
		if (r & EIconMore)
			{
			if ((r & EIconSeen) && iShown && iPage == EPageApps)
				DrawNow();
			return;
			}
		iIconTimer->Cancel();
		FreeMost();
		FolderPictures();
		if (iShown)
			DrawNow();
		RDebug::Printf("PH: [etesianhome] all icons drawn: %d in %d ms", iIconsDrawn, iIconMs);
		iIconsDrawn = iIconMs = 0;
		}
	enum { EIconMore = 1, EIconSeen = 2 };
	TInt NextIcons(TInt aMs)
		{
		const TUint32 from = User::NTickCount();
		TInt r = 0;
		while (TInt(User::NTickCount() - from) < aMs)
			{
			TBool seen = EFalse;
			CEtApp* const a = NextIcon(seen);
			if (!a)
				{
				iIconMs += User::NTickCount() - from;
				return r;
				}
			a->iWaiting = EFalse;
			TRAP_IGNORE(LoadIconL(*a));
			iIconsDrawn++;
			r |= EIconMore | (seen ? EIconSeen : 0);
			}
		iIconMs += User::NTickCount() - from;
		return r | EIconMore;
		}
	CEtApp* NextIcon(TBool& aSeen) const
		{
		CEtApp* any = NULL;
		if (iPage == EPageApps)
			for (TInt i = 0; i < iGrid.Count() + iMembers.Count(); i++)
				{
				CEtApp* const a = AppAt(i);
				if (!a->iWaiting)
					continue;
				const TRect c = CellRect(i);
				if (c.iBr.iY > 0 && c.iTl.iY < iH)
					{
					aSeen = ETrue;
					return a;
					}
				if (!any)
					any = a;
				}
		for (TInt i = 0; !any && i < iApps.Count(); i++)
			if (iApps[i]->iWaiting)
				any = iApps[i];
		return any;
		}
	// AppArc's picture and mask in the size they are drawn at (left as they are if there is no memory for it: DrawIcon scales them then)
	void ScaleIconL(CEtApp& aApp)
		{
		if (!aApp.iIcon->Mask())
			return;
		const TInt g = iTile * (ShapeAll() && !aApp.iIsSq ? 62 : 100) / 100 * aApp.iScalePct / 100;
		const TRect all(TPoint(0, 0), aApp.iIcon->SizeInPixels());
		CFbsBitmap* const bmp = EtScale::NewL(*aApp.iIcon, all, TSize(g, g));
		CleanupStack::PushL(bmp);
		CFbsBitmap* const wide = EtScale::NewL(*aApp.iIcon->Mask(), all, TSize(g, g));
		CleanupStack::PushL(wide);
		aApp.iMask = EtScale::CopyL(*wide, TRect(TPoint(0, 0), TSize(g, g)), EGray256);
		CleanupStack::PopAndDestroy(wide);
		CleanupStack::Pop(bmp);
		aApp.iBmp = bmp;
		}
	// the setting "Shape all icons as squircles" of the Etesian shell app (CenRep E7015A01 key 22; off by default): off = every icon is drawn as
	// the theme or the application provides it; on = an icon whose own mask is not a squircle is put into the lit tile
	TBool ShapeAll() const
		{
		if (!iShapeRead)
			{
			iShapeRead = ETrue;
			CRepository* r = NULL;
			TRAPD(e, r = CRepository::NewL(TUid::Uid(0xE7015A01)));
			if (e == KErrNone && r)
				{
				TInt v = 0;
				if (r->Get(22, v) == KErrNone)
					iShapeAll = v != 0;
				delete r;
				}
			RDebug::Printf("PH: [etesianhome] shape all icons as squircles: %d", iShapeAll);
			}
		return iShapeAll;
		}
	TBool Wrap(const CEtApp& aApp) const { return ShapeAll() && !aApp.iIsSq; }
	// is the icon's alpha mask a squircle (|x|^n + |y|^n = 1 with n about 2.8 to 5)? The mask is drawn into a grey bitmap, its opaque bounding box is
	// found, and the four diagonal corners give the exponent: the boundary on the diagonal lies at r = 2^(-1/n) of the half width (a circle 0.707,
	// n 2.8 = 0.78, n 5 = 0.87, a square 1.0); the covered share of the box must fit too (0.80 .. 0.93)
	TBool IsSquircleMask(const CFbsBitmap* aMask, TUint32 aUid)
		{
		iLastBoxPct = 100;
		if (!aMask)
			return EFalse;
		const TSize sz = aMask->SizeInPixels();
		if (sz.iWidth < 16 || sz.iHeight < 16 || sz.iWidth > 400 || sz.iHeight > 400)
			return EFalse;
		CFbsBitmap* g = new CFbsBitmap;
		if (!g)
			return EFalse;
		TBool result = EFalse;
		CFbsBitmapDevice* dev = NULL;
		CFbsBitGc* gc = NULL;
		TUint8* px = NULL;
		if (g->Create(sz, EGray256) == KErrNone)
			{
			TRAPD(e, dev = CFbsBitmapDevice::NewL(g); User::LeaveIfError(dev->CreateContext(gc)));
			if (e == KErrNone && gc)
				{
				gc->SetBrushStyle(CGraphicsContext::ESolidBrush);
				gc->SetBrushColor(KRgbBlack);
				gc->Clear();
				gc->BitBlt(TPoint(0, 0), aMask);
				const TInt w = sz.iWidth, h = sz.iHeight;
				px = new TUint8[w * h];
				if (px)
					{
					for (TInt y = 0; y < h; y++)
						{
						TPtr8 row(px + y * w, 0, w);
						g->GetScanLine(row, TPoint(0, y), w, EGray256);
						}
					TInt x0 = w, x1 = -1, y0 = h, y1 = -1, cnt = 0;
					for (TInt y = 0; y < h; y++)
						for (TInt x = 0; x < w; x++)
							if (px[y * w + x] >= 128)
								{
								cnt++;
								if (x < x0) x0 = x;
								if (x > x1) x1 = x;
								if (y < y0) y0 = y;
								if (y > y1) y1 = y;
								}
					const TInt bw = x1 - x0 + 1, bh = y1 - y0 + 1;
					// how much of the picture the VISIBLE art fills (the tile's size target): alpha >= 16, so the soft edge of a framed
					// stock icon counts (at >= 128 its box was 46 of 61 px and the icon came out 10 % over the tile, re-soak v0.4.4)
					TInt vx0 = w, vx1 = -1;
					for (TInt y = 0; y < h; y++)
						for (TInt x = 0; x < w; x++)
							if (px[y * w + x] >= 16)
								{
								if (x < vx0) vx0 = x;
								if (x > vx1) vx1 = x;
								}
					iLastBoxPct = vx1 >= vx0 ? (vx1 - vx0 + 1) * 100 / w : 100;
					if (cnt > 0 && bw >= w / 2 && bh >= h / 2 && bw * 100 / bh > 85 && bw * 100 / bh < 118)
						{
						TInt rsum = 0;
						for (TInt c = 0; c < 4; c++)
							{
							const TInt sx = (c & 1) ? -1 : 1, sy = (c & 2) ? -1 : 1;
							const TInt cxp = (c & 1) ? x1 : x0, cyp = (c & 2) ? y1 : y0;
							TInt i = 0;
							while (i < bw / 2 && px[(cyp + sy * i) * w + (cxp + sx * i)] < 128)
								i++;
							// r in per mille: the distance of the first opaque pixel's centre from the box centre, over the half width
							rsum += (bw - 2 * i - 1) * 1000 / bw;
							}
						const TInt r = rsum / 4;		// per mille
						const TInt fill = cnt * 100 / (bw * bh);
						// r = 2^(-1/n): n 2.5 -> 758, n 5.5 -> 881 (per mille)
						result = r >= 755 && r <= 890 && fill >= 80 && fill <= 93;
						RDebug::Printf("PH: [etesianhome] icon 0x%x mask %dx%d box %dx%d diag r %d fill %d -> squircle %d", aUid, w, h, bw, bh, r, fill, result);
						}
					else
						RDebug::Printf("PH: [etesianhome] icon 0x%x mask box %dx%d of %dx%d -> not a squircle", aUid, bw, bh, w, h);
					delete[] px;
					}
				}
			}
		delete gc;
		delete dev;
		delete g;
		return result;
		}
	// something was installed, changed or removed. The server looks again 3 seconds after a change, and in between an application can be missing: so the list is read when
	// that is over. The finger and the arranging of the grid come first
	void HandleAppListEvent(TInt) { AppsLater(3500000); }
	void AppsLater(TInt aMicroSeconds)
		{
		iAppTimer->Cancel();
		iAppTimer->Start(aMicroSeconds, aMicroSeconds, TCallBack(AppsTick, this));
		}
	static TInt AppsTick(TAny* aThis) { ((CEtHomeContainer*)aThis)->AppsChanged(); return 1; }
	void AppsChanged()
		{
		if (iFinger || iEditApps || iStripOn || iGlide.On() || iSearching || iNaming || iSheet->Visible())
			return;									// again at the next tick
		iAppTimer->Cancel();
		const TInt before = iApps.Count();
		TRAPD(r, LoadAppsL(ETrue));
		RDebug::Printf("PH: [etesianhome] the list of applications changed: %d -> %d (%d)", before, iApps.Count(), r);
		if (iPage != EPageApps)
			return;
		iSel = -1;
		iScroll = Min(iScroll, MaxScroll());
		if (iShown)
			DrawNow();
		}
	// when the file with the icon of an installed application was made, in minutes; 0 = it belongs to the system
	TInt IconTime(RFs& aFs, TUid aUid)
		{
		HBufC* icon = NULL;
		TEntry e;
		TInt at = 0;
		if (iLs.GetAppIcon(aUid, icon) == KErrNone && icon && icon->Length() && aFs.Entry(*icon, e) == KErrNone && (*icon)[0] != 'z' && (*icon)[0] != 'Z')
			at = Minutes(e.iModified);
		delete icon;
		return at;
		}
	// aKeep: applications that are there already keep their drawn icons, unless a new version came
	void LoadAppsL(TBool aKeep = EFalse)
		{
		FreeMost();		// an icon may be another one afterwards
		// the application list is scanned asynchronously after boot (and a package install registers late)
		TInt r = KErrNotReady;
		for (TInt i = 0; i < 40 && r != KErrNone; i++)
			{
			r = iLs.GetAllApps();
			if (r != KErrNone)
				User::After(250000);
			}
		iGrid.Reset();
		iMembers.Reset();
		iOrdered.Reset();
		iRowApps.Reset();
		iOld.ResetAndDestroy();
		if (aKeep && iOld.Reserve(iApps.Count()) == KErrNone)
			{
			for (TInt i = 0; i < iApps.Count(); i++)
				iOld.Append(iApps[i]);
			iApps.Reset();
			}
		iApps.ResetAndDestroy();
		// shell-tagged apps (pheshellapps.h): what belongs to another shell, and what this shell replaces, is not in the grid
		RArray<TUint32> managed, hide;
		CleanupClosePushL(managed);
		CleanupClosePushL(hide);
		{
		RFs fs;
		if (fs.Connect() == KErrNone)
			{
			TPheHiddenCollector apps(_L("etesian"), managed, hide);
			TRAP_IGNORE(PheForEachTagFileL(fs, _L(".apps"), apps));
			TPheHiddenCollector hides(_L("etesian"), managed, hide);
			hides.iHideMode = ETrue;
			TRAP_IGNORE(PheForEachTagFileL(fs, _L(".hides"), hides));
			fs.Close();
			}
		}
		RFs files;
		User::LeaveIfError(files.Connect());
		CleanupClosePushL(files);
		TApaAppInfo info;
		while (r == KErrNone && iLs.GetNextApp(info) == KErrNone)
			{
			if (info.iUid == KEtesianHomeUid || hide.Find(info.iUid.iUid) != KErrNotFound)
				continue;
			TApaAppCapabilityBuf cap;
			// hidden registrations are skipped, except the apps this shell's own .apps file names (managed, and not hidden by another shell)
			const TBool own = managed.Find(info.iUid.iUid) != KErrNotFound && hide.Find(info.iUid.iUid) == KErrNotFound;
			if (!own && iLs.GetAppCapability(cap, info.iUid) == KErrNone && cap().iAppIsHidden)
				continue;
			const TInt at = IconTime(files, info.iUid);
			CEtApp* a = NULL;
			for (TInt i = 0; !a && i < iOld.Count(); i++)
				if (!iOld[i]->iIsFolder && iOld[i]->iUid == info.iUid && iOld[i]->iInstalled == at)
					{
					a = iOld[i];
					iOld.Remove(i);
					}
			const TBool fresh = !a;
			if (fresh)
				a = new (ELeave) CEtApp;
			CleanupStack::PushL(a);
			a->iUid = info.iUid;
			a->iOwn = own;
			a->iFolder = 0;
			a->iInstalled = at;
			const TDesC& name = info.iShortCaption.Length() ? info.iShortCaption : (info.iCaption.Length() ? info.iCaption : info.iFullName);
			delete a->iCaption;
			a->iCaption = NULL;
			a->iCaption = info.iUid == KMessagesAppUid ? _L("Mail & MMS").AllocL() : name.AllocL();	// the shell's own is "Messages"
			if (fresh)
				{
				a->iWaiting = ETrue;
				RDebug::Print(_L("PH: [etesianhome] app %08x %S"), a->iUid.iUid, a->iCaption);
				}
			iApps.AppendL(a);
			CleanupStack::Pop(a);
			}
		CleanupStack::PopAndDestroy(&files);
		iOld.ResetAndDestroy();
		TRAP_IGNORE(LoadFoldersL());
		iApps.Sort(TLinearOrder<CEtApp>(CompareApps));
		ApplyOrder();
		LoadUse();
		FolderPictures();
		MakeGrid();
		IconsLater();
		RDebug::Printf("PH: [etesianhome] %d apps (list r=%d, %d tagged, %d hidden by the tags)", iApps.Count(), r, managed.Count(), hide.Count());
		CleanupStack::PopAndDestroy(2, &managed);
		}
	TInt Sc(TInt aDp) const { return (aDp * iUnit + 160) / 320; }

	// by name; of two with the same name the shell's own comes first
	static TInt CompareApps(const CEtApp& aA, const CEtApp& aB)
		{
		const TInt r = aA.iCaption->CompareC(*aB.iCaption);
		return r ? r : (aB.iOwn ? 1 : 0) - (aA.iOwn ? 1 : 0);
		}
	const CEtApp* FindApp(TUid aUid) const
		{
		for (TInt i = 0; i < iApps.Count(); i++)
			if (iApps[i]->iUid == aUid)
				return iApps[i];
		return NULL;
		}

	// ---- pages
	TInt Items() const { return iPage == EPageOpen ? iCards.Count() : RowStart() + (RowOn() ? iRowApps.Count() : 0); }		// an open folder's applications come after the grid's, then the row's
	TInt RowStart() const { return iGrid.Count() + iMembers.Count(); }
	CEtApp* AppAt(TInt aIndex) const
		{
		if (aIndex >= RowStart() && RowOn() && aIndex - RowStart() < iRowApps.Count())
			return iRowApps[aIndex - RowStart()];
		if (aIndex < 0 || aIndex >= RowStart())
			return NULL;
		return aIndex < iGrid.Count() ? iGrid[aIndex] : iMembers[aIndex - iGrid.Count()];
		}
	TInt Column(TInt aIndex) const { return (iPage == EPageApps && aIndex >= RowStart() ? aIndex - RowStart() : (iPage == EPageApps && aIndex >= iGrid.Count() ? aIndex - iGrid.Count() : aIndex)) % Cols(); }
	TInt Rows() const { return iPage == EPageOpen ? (iCards.Count() + iCardCols - 1) / iCardCols : (iGrid.Count() + iCols - 1) / iCols; }
	TInt Cols() const { return iPage == EPageOpen ? iCardCols : iCols; }
	TInt RowH() const { return iPage == EPageOpen ? iCardH + iGap : iCellH; }
	TInt GridTop() const { return iStatusH + (iPage == EPageOpen ? iGap + iXSize / 3 : Sc(8) + (iPage == EPageApps ? iPull + (Bar() ? Sc(44) : 0) : 0)); }
	TInt GridHeight() const { return iH - (iEditApps ? Max(iEditBandH, iBottomH) : Low()) - GridTop(); }
	TInt MaxScroll() const
		{
		if (iPage == EPageWidgets)
			return Max(0, iWidgets->Bottom() + Sc(8) - (iH - (iEditWi ? iEditBandH : iBottomH)));
		const TInt m = iPage == EPageEvents ? iEv->Bottom() + Sc(8) - (iH - (iEditEv ? iEditBandH : iBottomH)) : Rows() * RowH() + (iPage == EPageApps ? FolderHeight() : 0) - GridHeight();
		return m > 0 ? m : 0;
		}
	TRect CellRect(TInt aIndex) const
		{
		const TInt c = aIndex % Cols(), r = aIndex / Cols();
		if (iPage == EPageOpen)
			return TRect(TPoint(iCardLeft + c * (iCardW + iGap), GridTop() + r * RowH() - iScroll), TSize(iCardW, iCardH));
		if (iPage == EPageApps && RowOn() && aIndex >= RowStart())
			return TRect(TPoint((aIndex - RowStart()) * iCellW, iH - Low() + Sc(6)), TSize(iCellW, iCellH));
		const TInt open = FolderRow();
		if (iPage == EPageApps && aIndex >= iGrid.Count())
			{
			const TInt m = aIndex - iGrid.Count();
			return TRect(TPoint(m % iCols * iCellW, GridTop() + (open + 1) * iCellH + Sc(12) + m / iCols * iCellH - iScroll), TSize(iCellW, iCellH));
			}
		return TRect(TPoint(c * iCellW, GridTop() + r * iCellH + (open >= 0 && r > open ? FolderHeight() : 0) - iScroll), TSize(iCellW, iCellH));
		}
	// ---- folders. A folder is an entry of iApps as well (iIsFolder), so it has its place in the order; its applications name it in iFolder. An open one
	// lies in a panel under its row of the grid, and the rows below make way
	TInt FolderIndex() const		// of the open one in the grid
		{
		for (TInt i = 0; iOpen && i < iGrid.Count(); i++)
			if (iGrid[i]->iIsFolder && iGrid[i]->iUid.iUid == iOpen)
				return i;
		return -1;
		}
	TInt FolderRow() const
		{
		const TInt i = iPage == EPageApps ? FolderIndex() : -1;
		return i < 0 ? -1 : i / iCols;
		}
	TInt FolderHeight() const { return FolderRow() < 0 ? 0 : Max(1, (iMembers.Count() + iCols - 1) / iCols) * iCellH + Sc(20); }
	CEtApp* Folder(TInt aId) const
		{
		for (TInt i = 0; aId && i < iApps.Count(); i++)
			if (iApps[i]->iIsFolder && iApps[i]->iUid.iUid == aId)
				return iApps[i];
		return NULL;
		}
	CEtApp* NewFolderL(TInt aId, const TDesC& aName)
		{
		CEtApp* const f = new (ELeave) CEtApp;
		CleanupStack::PushL(f);
		f->iIsFolder = ETrue;
		f->iUid.iUid = aId;
		f->iCaption = aName.Left(KSearchLength).AllocL();
		iApps.AppendL(f);
		CleanupStack::Pop(f);
		return f;
		}
	// folders.txt in the private directory (UTF-8): "f NUMBER NAME" for a folder, "a UID NUMBER" for an application in one
	void LoadFoldersL()
		{
		RFs fs;
		User::LeaveIfError(fs.Connect());
		CleanupClosePushL(fs);
		fs.SetSessionToPrivate(EDriveC);
		RFile f;
		if (f.Open(fs, _L("folders.txt"), EFileRead) == KErrNone)
			{
			CleanupClosePushL(f);
			TInt sz = 0;
			f.Size(sz);
			HBufC8* const b = HBufC8::NewLC(sz + 1);
			TPtr8 bp(b->Des());
			f.Read(bp);
			while (bp.Length())
				{
				TInt end = bp.Locate('\n');
				if (end < 0)
					end = bp.Length();
				TLex8 lex(bp.Left(end));
				const TChar kind = lex.Get();
				lex.SkipSpace();
				TUint32 a = 0, n = 0;
				if (lex.Val(a, EHex) == KErrNone)
					{
					lex.SkipSpace();
					if (kind == 'f' && a && !Folder(a))
						{
						TBuf<KSearchLength> name;
						CnvUtfConverter::ConvertToUnicodeFromUtf8(name, lex.Remainder());
						NewFolderL(a, name);
						}
					else if (kind == 'a' && lex.Val(n, EHex) == KErrNone)
						for (TInt i = 0; i < iApps.Count(); i++)
							if (!iApps[i]->iIsFolder && (TUint32)iApps[i]->iUid.iUid == a)
								iApps[i]->iFolder = n;
					}
				bp.Delete(0, end + 1);
				}
			CleanupStack::PopAndDestroy(2, &f);
			}
		CleanupStack::PopAndDestroy(&fs);
		for (TInt i = 0; i < iApps.Count(); i++)
			if (!Folder(iApps[i]->iFolder))
				iApps[i]->iFolder = 0;
		}
	void SaveFolders()
		{
		RFs fs;
		if (fs.Connect() != KErrNone)
			return;
		fs.CreatePrivatePath(EDriveC);
		fs.SetSessionToPrivate(EDriveC);
		RFile f;
		if (f.Replace(fs, _L("folders.txt"), EFileWrite) == KErrNone)
			{
			TInt n = 0;
			for (TInt pass = 0; pass < 2; pass++)
				for (TInt i = 0; i < iApps.Count(); i++)
					{
					const CEtApp& a = *iApps[i];
					TBuf8<4 * KSearchLength> l;
					if (pass == 0 && a.iIsFolder)
						{
						TBuf8<3 * KSearchLength> name;
						CnvUtfConverter::ConvertFromUnicodeToUtf8(name, *a.iCaption);
						l.Format(_L8("f %x "), a.iUid.iUid);
						l.Append(name);
						n++;
						}
					else if (pass == 1 && a.iFolder)
						l.Format(_L8("a %08x %x"), a.iUid.iUid, a.iFolder);
					else
						continue;
					l.Append('\n');
					f.Write(l);
					}
			f.Close();
			RDebug::Printf("PH: [etesianhome] folders saved (%d)", n);
			}
		fs.Close();
		}
	// the picture on a folder: its first four applications, two by two
	void FolderPictures()
		{
		for (TInt i = 0; i < iApps.Count(); i++)
			if (iApps[i]->iIsFolder)
				{
				CEtApp& f = *iApps[i];
				f.FreeSmall();
				TInt n = 0;
				const TInt side = iTile * 34 / 100;
				for (TInt k = 0; k < iApps.Count() && n < CEtApp::ESmall; k++)
					if (iApps[k]->iFolder == f.iUid.iUid && iApps[k]->iBmp && iApps[k]->iMask)
						{
						TRAPD(r, SmallL(f, n, *iApps[k], side));
						if (r == KErrNone)
							n++;
						}
				}
		}
	void SmallL(CEtApp& aFolder, TInt aAt, const CEtApp& aApp, TInt aSide)
		{
		const TRect all(TPoint(0, 0), aApp.iBmp->SizeInPixels());
		CFbsBitmap* const bmp = EtScale::NewL(*aApp.iBmp, all, TSize(aSide, aSide));
		CleanupStack::PushL(bmp);
		CFbsBitmap* const wide = EtScale::NewL(*aApp.iMask, TRect(TPoint(0, 0), aApp.iMask->SizeInPixels()), TSize(aSide, aSide));
		CleanupStack::PushL(wide);
		aFolder.iSmallMask[aAt] = EtScale::CopyL(*wide, TRect(TPoint(0, 0), TSize(aSide, aSide)), EGray256);
		CleanupStack::PopAndDestroy(wide);
		CleanupStack::Pop(bmp);
		aFolder.iSmall[aAt] = bmp;
		}
	void OpenFolder(TInt aId)
		{
		iOpen = aId;
		MakeGrid();
		const TInt row = FolderRow();
		if (row >= 0)
			{
			// the whole panel in view, but never its folder out of it
			const TInt bottom = (row + 1) * iCellH + FolderHeight();
			iScroll = Min(row * iCellH, Max(iScroll, bottom - GridHeight()));
			}
		iScroll = Max(0, Min(iScroll, MaxScroll()));
		RDebug::Printf("PH: [etesianhome] folder %d open, %d applications", iOpen, iMembers.Count());
		}
	void MakeFolder()
		{
		TInt id = 1;
		while (Folder(id))
			id++;
		TRAPD(r, NewFolderL(id, _L("Folder")));
		if (r != KErrNone)
			return;
		SaveFolders();
		SaveOrder();
		MakeGrid();
		iScroll = MaxScroll();
		DrawNow();
		}
	void RemoveFolder(TInt aId)
		{
		for (TInt i = iApps.Count() - 1; i >= 0; i--)
			if (iApps[i]->iFolder == aId)
				iApps[i]->iFolder = 0;
		CEtApp* const f = Folder(aId);
		if (f)
			{
			iApps.Remove(iApps.Find(f));
			iSel = -1;
			iOpen = iOpen == aId ? 0 : iOpen;
			MakeGrid();		// before it goes: the lists still name it
			delete f;
			}
		SaveFolders();
		iScroll = Max(0, Min(iScroll, MaxScroll()));
		}
	// what the finger dropped on aAt goes into the folder there, or next to the application there
	void Drop(TInt aFrom, TInt aAt)
		{
		CEtApp* const a = AppAt(aFrom);
		CEtApp* const b = AppAt(aAt);
		const TBool member = aAt >= iGrid.Count();
		if (!a || !b || a == b || (a->iIsFolder && member))
			return;
		if (b->iIsFolder && !a->iIsFolder)
			{
			a->iFolder = b->iUid.iUid;		// behind those already in it
			iApps.Remove(iApps.Find(a));
			iApps.Append(a);
			SaveOrder();
			}
		else
			{
			// what the page shows now, with this one moved, becomes the user's own order
			if (iOrder != EOwn)
				{
				for (TInt i = 0; i < iApps.Count() && i < iOrdered.Count(); i++)
					iApps[i] = iOrdered[i];
				iOrder = EOwn;
				SaveUse();
				}
			a->iFolder = member ? iOpen : 0;
			const TInt from = iApps.Find(a);
			const TBool later = from < iApps.Find(b);
			iApps.Remove(from);
			iApps.Insert(a, iApps.Find(b) + (later ? 1 : 0));
			SaveOrder();
			}
		SaveFolders();
		FolderPictures();
		MakeGrid();
		iScroll = Max(0, Min(iScroll, MaxScroll()));
		}
	// its sheet offers the row: it is in it, or there is room
	TBool PinRow(const CEtApp& aApp) const { return iRowShows == ERowPinned && (iPinned.Find(aApp.iUid) >= 0 || iRowApps.Count() < iCols); }
	void ShowEditSheet(CEtApp& aApp)
		{
		if (!aApp.iIsFolder && !aApp.iFolder && !PinRow(aApp))
			return;
		iEdited = aApp.iUid;
		iSheet->Begin(aApp.iIsFolder ? ESheetFolder : ESheetMember, *aApp.iCaption);
		if (aApp.iIsFolder)
			{
			iSheet->Row(aApp.iUid.iUid == iOpen ? _L("Close") : _L("Open"));
			iSheet->Row(_L("Rename"));
			iSheet->Row(_L("Remove the folder"));
			}
		else
			{
			if (aApp.iFolder)
				iSheet->Row(_L("Take out of the folder"));
			const TBool in = iPinned.Find(aApp.iUid) >= 0;
			if (PinRow(aApp))
				iSheet->Row(in ? _L("Take out of the row") : _L("Pin to the row"));
			}
		iSheet->Show(TRect(0, iStatusH, iW, iH), iUnit * 256 / 320, *iF[EFSum], *iF[EFTitle]);
		}
	// a folder opens or closes in front of the user: the rows under it slide down or back up. The page before and the page after are pictures, put together anew
	// for each step: what is above the folder's lower edge, as much of the panel as is open by now, and the rows under it
	void Unfold(TInt aFolder, TInt aSel)
		{
		FinishAnimNow();
		const TInt was = iOpen, scroll = iScroll;
		const TBool slides = !was != !aFolder && iPage == EPageApps && !iSearching && RollFits();
		TInt row = FolderRow(), h = FolderHeight();
		CFbsBitmap* const before = slides ? TakePage() : NULL;
		OpenFolder(aFolder);
		iSel = aSel;
		if (aFolder)
			{
			row = FolderRow();
			h = FolderHeight();
			}
		CFbsBitmap* const after = before ? TakePage() : NULL;
		iFoldBy = aFolder ? iScroll - scroll : scroll - iScroll;
		iFoldCut = GridTop() + (row + 1) * iCellH - (aFolder ? scroll : iScroll) - Sc(2);		// the tip of the notch is above the edge
		if (!after || row < 0 || iFoldBy < 0 || iFoldBy > h || iFoldCut > iH - Low())
			{
			delete before;
			delete after;
			DrawNow();
			return;
			}
		iFold[0] = aFolder ? before : after;
		iFold[1] = aFolder ? after : before;
		iFoldH = h;
		iFoldOpens = aFolder != 0;
		iFoldAt = 0;
		iStripOn = ETrue;
		iFrames = 0;
		iFrameTicks = 0;
		iFoldStart = User::NTickCount();
		iAnimTimer->Cancel();
		iAnimTimer->Start(TCallBack(FoldTick, this));
		}
	// the page of applications as a picture of its own
	CFbsBitmap* TakePage()
		{
		BuildPage(EPageApps);
		CFbsBitmap* const b = iPg[EPageApps];
		iPg[EPageApps] = NULL;
		iPgOk[EPageApps] = EFalse;
		if (b && b->SizeInPixels() == TSize(iW, iH))
			return b;
		delete b;
		return NULL;
		}
	static TInt FoldTick(TAny* aThis)
		{
		static_cast<CEtHomeContainer*>(aThis)->FoldStep();
		return 0;
		}
	void FoldStep()
		{
		const TReal f = (TReal)(User::NTickCount() - iFoldStart) / 250.0;
		if (!iFold[0] || f >= 1.0)
			{
			EndFold();
			return;
			}
		TReal q = 1.0, e = 3.2;		// as the pages settle
		Math::Pow(q, 1.0 - f, e);
		iFoldAt = (TInt)((1.0 - q) * 1000);
		DrawFrame();
		}
	void EndFold()
		{
		iAnimTimer->Cancel();
		LogFrames("folder");
		DropFold();
		EndStrip();
		DrawNow();
		}
	void DropFold()
		{
		for (TInt i = 0; i < 2; i++)
			{
			delete iFold[i];
			iFold[i] = NULL;
			}
		}
	void DrawFold(CBitmapContext& gc) const
		{
		const TInt p = iFoldOpens ? iFoldAt : 1000 - iFoldAt, by = iFoldBy * p / 1000, h = iFoldH * p / 1000, y = iFoldCut - by, end = iH - Low();
		const TRect band(Band());
		gc.SetClippingRect(TRect(0, band.iTl.iY, iW, end));
		gc.BitBlt(TPoint(0, band.iTl.iY), iFold[0], TRect(0, band.iTl.iY + by, iW, Min(iFoldCut, end)));
		if (h)
			gc.BitBlt(TPoint(0, y), iFold[1], TRect(0, iFoldCut - iFoldBy, iW, Min(end, iFoldCut - iFoldBy + h)));
		if (y + h < end)
			gc.BitBlt(TPoint(0, y + h), iFold[0], TRect(0, iFoldCut, iW, end - h + by));
		gc.SetClippingRect(band);
		if (end < band.iBr.iY)			// the row at the bottom stays
			gc.BitBlt(TPoint(0, end), iFold[1], TRect(0, end, iW, band.iBr.iY));
		gc.CancelClippingRect();
		}
	// the panel of the open folder, with a notch that points at it
	void DrawFolderPanel(CBitmapContext& gc) const
		{
		const TInt i = iPage == EPageApps ? FolderIndex() : -1;
		if (i < 0)
			return;
		const TRect f = CellRect(i);
		const TInt top = f.iBr.iY + Sc(6), bottom = f.iBr.iY + FolderHeight() - Sc(4), x = (f.iTl.iX + f.iBr.iX) / 2, n = Sc(8);
		if (bottom <= iStatusH || top - n >= iH)
			return;
		const TRgb fill(0x1C, 0x1C, 0x1F);
		gc.SetPenStyle(CGraphicsContext::ENullPen);
		gc.SetBrushStyle(CGraphicsContext::ESolidBrush);
		gc.SetBrushColor(fill);
		gc.DrawRect(TRect(0, top, iW, bottom));
		for (TInt k = 1; k < n; k++)
			gc.DrawRect(TRect(x - k + 1, top - n + k, x + k - 1, top - n + k + 1));
		iShapes->Line(gc, TPoint(x, top - n + 1), TPoint(x - n + 1, top), Max(1, Sc(1)), fill);
		iShapes->Line(gc, TPoint(x, top - n + 1), TPoint(x + n - 1, top), Max(1, Sc(1)), fill);
		if (!iMembers.Count())
			{
			gc.UseFont(iF[EFBody]);
			gc.SetPenStyle(CGraphicsContext::ESolidPen);
			gc.SetPenColor(Rgb(KColFg2));
			const TRect r(0, top, iW, bottom);
			gc.DrawText(iEditApps ? _L("Drag applications onto the folder") : _L("The folder is empty"), r, Baseline(iF[EFBody], r), CGraphicsContext::ECenter);
			gc.DiscardFont();
			gc.SetPenStyle(CGraphicsContext::ENullPen);
			}
		}
	// an entry of the grid on its tile: an application's icon, or a folder with what is in it
	void DrawEntry(CBitmapContext& gc, const CEtApp& aApp, const TRect& aBox) const
		{
		const TBool wrap = aApp.iIsFolder || Wrap(aApp);
		if (wrap)
			gc.BitBltMasked(aBox.iTl, &iTileBmp, TRect(TPoint(0, 0), TSize(iTile, iTile)), &iMaskBmp, ETrue);
		if (!aApp.iIsFolder)
			{
			DrawIcon(gc, aApp, aBox, wrap ? 62 : 100);
			return;
			}
		const TInt side = iTile * 34 / 100, gap = iTile * 6 / 100, start = (iTile - 2 * side - gap) / 2;
		if (!aApp.iSmall[0])
			{
			const TPoint o = aBox.iTl;
			const TRgb c(0xE8, 0xE4, 0xD8);
			iShapes->Fill(gc, TRect(o.iX + iTile * 26 / 100, o.iY + iTile * 30 / 100, o.iX + iTile * 48 / 100, o.iY + iTile * 42 / 100), Max(1, iTile * 4 / 100), c);
			iShapes->Fill(gc, TRect(o.iX + iTile * 26 / 100, o.iY + iTile * 35 / 100, o.iX + iTile * 74 / 100, o.iY + iTile * 70 / 100), Max(1, iTile * 4 / 100), c);
			return;
			}
		for (TInt k = 0; k < CEtApp::ESmall && aApp.iSmall[k]; k++)
			gc.BitBltMasked(aBox.iTl + TPoint(start + k % 2 * (side + gap), start + k / 2 * (side + gap)), aApp.iSmall[k], TRect(TPoint(0, 0), TSize(side, side)), aApp.iSmallMask[k], ETrue);
		}
	// the entries that start something, for the row that comes up from the lower edge
	const CEtApp* RowApp(TInt aI) const
		{
		for (TInt i = 0; i < iOrdered.Count(); i++)
			if (!iOrdered[i]->iIsFolder && !iOrdered[i]->iFolder && aI-- == 0)
				return iOrdered[i];
		return NULL;
		}
	// the red close squircle: at the card's top-right, slightly outside its corner (guide 20, Open apps edit mode)
	TRect CloseRect(TInt aIndex) const
		{
		const TRect c = CellRect(aIndex);
		return TRect(TPoint(c.iBr.iX - iXSize * 3 / 4, c.iTl.iY - iXSize / 4), TSize(iXSize, iXSize));
		}
	// ---- the Applications grid's own order (long press = edit mode, drag to move): one hex UID per line in the private directory
	void ApplyOrder()
		{
		RFs fs;
		if (fs.Connect() != KErrNone)
			return;
		fs.SetSessionToPrivate(EDriveC);
		RFile f;
		if (f.Open(fs, _L("order.txt"), EFileRead) == KErrNone)
			{
			TInt sz = 0;
			f.Size(sz);
			HBufC8* b = HBufC8::New(sz + 1);
			if (b)
				{
				TPtr8 bp(b->Des());
				f.Read(bp);
				TInt target = 0;
				TLex8 lex(bp);
				while (!lex.Eos())
					{
					lex.SkipSpace();
					TUint32 u = 0;
					if (lex.Val(u, EHex) != KErrNone)
						break;
					for (TInt i = target; i < iApps.Count(); i++)
						if ((TUint32)iApps[i]->iUid.iUid == u)
							{
							CEtApp* a = iApps[i];
							iApps.Remove(i);
							iApps.Insert(a, target++);
							break;
							}
					}
				delete b;
				}
			f.Close();
			}
		fs.Close();
		}
	void SaveOrder()
		{
		RFs fs;
		if (fs.Connect() != KErrNone)
			return;
		fs.CreatePrivatePath(EDriveC);
		fs.SetSessionToPrivate(EDriveC);
		RFile f;
		if (f.Replace(fs, _L("order.txt"), EFileWrite) == KErrNone)
			{
			for (TInt i = 0; i < iApps.Count(); i++)
				{
				TBuf8<16> l;
				l.Format(_L8("%08x\n"), iApps[i]->iUid.iUid);
				f.Write(l);
				}
			f.Close();
			}
		fs.Close();
		RDebug::Printf("PH: [etesianhome] apps order saved (%d)", iApps.Count());
		}
	// ---- the order of the grid and the search in it. iApps stays in the user's own order; iOrdered is what the chosen order makes of it, iGrid
	// what the page shows: all of them, or those the search finds
	enum TOrder { EOwn, EName, EOpened, EUsed, EInstalled, EOrders };
	static TInt Minutes(const TTime& aT)
		{
		TTimeIntervalMinutes m(0);
		return aT.MinutesFrom(TTime(TDateTime(2000, EJanuary, 0, 0, 0, 0, 0)), m) == KErrNone && m.Int() > 0 ? m.Int() : 0;
		}
	// ETrue: aA stands before aB; equal ones keep the user's own order
	TBool Before(const CEtApp& aA, const CEtApp& aB) const
		{
		switch (iOrder)
			{
			case EName: return aA.iCaption->CompareC(*aB.iCaption) < 0;
			case EOpened: return aA.iOpened > aB.iOpened;
			case EUsed: return aA.iUsed > aB.iUsed;
			case EInstalled: return aA.iInstalled > aB.iInstalled;
			default: return EFalse;
			}
		}
	void MakeGrid()
		{
		MakeRow();
		iOrdered.Reset();
		iGrid.Reset();
		iMembers.Reset();
		// a folder stands where its application last opened, most used or last installed would
		for (TInt i = 0; i < iApps.Count(); i++)
			if (iApps[i]->iIsFolder)
				{
				CEtApp& f = *iApps[i];
				f.iUsed = f.iOpened = f.iInstalled = 0;
				for (TInt k = 0; k < iApps.Count(); k++)
					if (iApps[k]->iFolder == f.iUid.iUid)
						{
						f.iUsed = Max(f.iUsed, iApps[k]->iUsed);
						f.iOpened = Max(f.iOpened, iApps[k]->iOpened);
						f.iInstalled = Max(f.iInstalled, iApps[k]->iInstalled);
						}
				}
		for (TInt i = 0; i < iApps.Count(); i++)
			{
			TInt at = iOrdered.Count();
			while (at > 0 && Before(*iApps[i], *iOrdered[at - 1]))
				at--;
			iOrdered.Insert(iApps[i], at);
			}
		TBuf<KSearchLength> find;
		if (iSearching)
			find = iQuery;
		find.TrimAll();
		if (!find.Length())
			{
			for (TInt i = 0; i < iOrdered.Count(); i++)
				if (!iOrdered[i]->iFolder)
					iGrid.Append(iOrdered[i]);
				else if (iOrdered[i]->iFolder == iOpen)
					iMembers.Append(iOrdered[i]);
			return;
			}
		// names that begin with the text first, then those that contain it
		for (TInt pass = 0; pass < 2; pass++)
			for (TInt i = 0; i < iOrdered.Count(); i++)
				{
				const TInt at = iOrdered[i]->iCaption->FindF(find);
				if (!iOrdered[i]->iIsFolder && (pass == 0 ? at == 0 : at > 0))
					iGrid.Append(iOrdered[i]);
				}
		}
	// use.txt in the private directory: the order, then one line for each application that was started: UID (hex), starts, minute of the last one
	void LoadUse()
		{
		RFs fs;
		if (fs.Connect() != KErrNone)
			return;
		fs.SetSessionToPrivate(EDriveC);
		RFile f;
		if (f.Open(fs, _L("use.txt"), EFileRead) == KErrNone)
			{
			TInt sz = 0;
			f.Size(sz);
			HBufC8* const b = HBufC8::New(sz + 1);
			if (b)
				{
				TPtr8 bp(b->Des());
				f.Read(bp);
				TLex8 lex(bp);
				lex.Val(iOrder);
				if (iOrder < EOwn || iOrder >= EOrders)
					iOrder = EOwn;
				for (;;)
					{
					TUint32 uid = 0;
					TInt used = 0, opened = 0;
					lex.SkipSpace();
					if (lex.Val(uid, EHex) != KErrNone)
						break;
					lex.SkipSpace();
					if (lex.Val(used) != KErrNone)
						break;
					lex.SkipSpace();
					if (lex.Val(opened) != KErrNone)
						break;
					for (TInt i = 0; i < iApps.Count(); i++)
						if ((TUint32)iApps[i]->iUid.iUid == uid)
							{
							iApps[i]->iUsed = used;
							iApps[i]->iOpened = opened;
							}
					}
				delete b;
				}
			f.Close();
			}
		fs.Close();
		}
	void SaveUse()
		{
		RFs fs;
		if (fs.Connect() != KErrNone)
			return;
		fs.CreatePrivatePath(EDriveC);
		fs.SetSessionToPrivate(EDriveC);
		RFile f;
		if (f.Replace(fs, _L("use.txt"), EFileWrite) == KErrNone)
			{
			TBuf8<48> l;
			l.Format(_L8("%d\n"), iOrder);
			f.Write(l);
			for (TInt i = 0; i < iApps.Count(); i++)
				if (iApps[i]->iUsed && !iApps[i]->iIsFolder)
					{
					l.Format(_L8("%08x %d %d\n"), iApps[i]->iUid.iUid, iApps[i]->iUsed, iApps[i]->iOpened);
					f.Write(l);
					}
			f.Close();
			}
		fs.Close();
		}
	void Used(TUid aUid)
		{
		for (TInt i = 0; i < iApps.Count(); i++)
			if (iApps[i]->iUid == aUid)
				{
				TTime now;
				now.HomeTime();
				iApps[i]->iUsed++;
				iApps[i]->iOpened = Minutes(now);
				SaveUse();
				return;
				}
		}
	void ShowOrders()
		{
		iSheet->Begin(ESheetOrder, _L("Order of the applications"), iOrder);
		iSheet->Row(_L("My own"));
		iSheet->Row(_L("By name"));
		iSheet->Row(_L("Last opened first"));
		iSheet->Row(_L("Most used first"));
		iSheet->Row(_L("Last installed first"));
		iSheet->Show(TRect(0, iStatusH, iW, iH), iUnit * 256 / 320, *iF[EFSum], *iF[EFTitle]);
		}
	TBool SheetFrame()
		{
		DrawNow();
		return ETrue;
		}
	void SheetPicked(TInt aSheet, TInt aRow)
		{
		if (aSheet == ESheetOrder && aRow != iOrder)
			{
			iOrder = aRow;
			iScroll = 0;
			iSel = -1;
			SaveUse();
			MakeGrid();
			RDebug::Printf("PH: [etesianhome] order of the applications: %d", iOrder);
			}
		if (aSheet == ESheetPlace)
			iWeather->Choose(aRow);
		if (aSheet == ESheetWidget && aRow >= 0 && aRow < CEtWidgets::EKinds)
			{
			iWidgets->Add(iKindAsked[aRow]);
			RefreshWidgets();
			iScroll = MaxScroll();
			}
		if (aSheet == ESheetSize && iWidgetAsked < iWidgets->Count())
			{
			iWidgets->SetSize(iWidgetAsked, aRow);
			iScroll = Min(iScroll, MaxScroll());
			}
		if (aSheet == ESheetEvent && aRow >= 0 && aRow < EAsks)
			AnswerEvent(iAsk[aRow]);
		if (aSheet == ESheetMember)
			for (TInt i = 0; i < iApps.Count(); i++)
				if (!iApps[i]->iIsFolder && iApps[i]->iUid == iEdited && aRow >= 0)
					{
					if (iApps[i]->iFolder && aRow == 0)
						{
						iApps[i]->iFolder = 0;
						SaveFolders();
						FolderPictures();
						}
					else
						Pin(iEdited);
					MakeGrid();
					break;
					}
		if (aSheet == ESheetFolder && aRow == 0)
			OpenFolder(iOpen == iEdited.iUid ? 0 : iEdited.iUid);
		if (aSheet == ESheetFolder && aRow == 1)
			{
			TRAP_IGNORE(OpenNameL(iEdited.iUid));
			AskKeyboard();
			}
		if (aSheet == ESheetFolder && aRow == 2)
			RemoveFolder(iEdited.iUid);
		}

	// ---- the search: pulled down from the top of the grid, or a letter typed on a keyboard
	TRect FieldRect() const { return TRect(iMargin, iStatusH + Sc(6), iW - iMargin, iStatusH + Sc(6) + Sc(36)); }
	TRect FieldEndRect() const { TRect r(FieldRect()); r.iTl.iX = r.iBr.iX - Sc(40); return r; }
	TBool Bar() const { return iSearching || iNaming || iPlacing; }
	TBool FieldThere() const { return Bar() && iField && iPage == (iPlacing ? EPageEvents : EPageApps) && !iStripOn && !iMenu->Visible() && !iSheet->Visible(); }
	TInt CountComponentControls() const { return FieldThere() ? 1 : 0; }
	CCoeControl* ComponentControl(TInt) const { return iField; }
	// its text cursor is the window server's and would blink through whatever covers the field
	void FieldFocus()
		{
		if (iField)
			iField->SetFocus(FieldThere());
		}
	void OpenSearchL()
		{
		if (Bar())
			return;
		MakeFieldL();
		iOpen = 0;
		iSearching = ETrue;
		iQuery.Zero();
		ShowFieldL(KNullDesC, EAknEditorLowerCase);
		iScroll = 0;
		iSel = -1;
		MakeGrid();
		RDebug::Printf("PH: [etesianhome] search opened");
		}
	void OpenNameL(TInt aFolder)
		{
		const CEtApp* const f = Folder(aFolder);
		if (Bar() || !f)
			return;
		MakeFieldL();
		iNaming = aFolder;
		ShowFieldL(*f->iCaption, EAknEditorTextCase);
		iField->SetSelectionL(iField->TextLength(), 0);
		}
	void CloseName(TBool aKeep)
		{
		CEtApp* const f = Folder(iNaming);
		const TBool place = iPlacing;
		iNaming = 0;
		iPlacing = EFalse;
		iField->SetFocus(EFalse);
		TBuf<CEtAnswer::KLetters> name;
		iField->GetText(name);
		name.TrimAll();
		if (place && aKeep && name.Length() && iReplyTo.Length())
			SendReply(name);
		else if (place && aKeep && name.Length())
			iWeather->Search(name);
		iReplyTo.Zero();
		HBufC* const text = aKeep && f && name.Length() ? name.Alloc() : NULL;
		if (text)
			{
			delete f->iCaption;
			f->iCaption = text;
			SaveFolders();
			MakeGrid();
			}
		}
	void ShowFieldL(const TDesC& aText, TInt aCase)
		{
		iField->SetTextLimit(iReplyTo.Length() ? TInt(CEtAnswer::KLetters) : TInt(KSearchLength));
		iField->SetAknEditorCase(aCase);
		iField->SetTextL(&aText);
		LayFieldL();
		iField->SetFocus(ETrue);
		}
	void MakeFieldL()
		{
		if (!iField)
			{
			CEikEdwin* const field = new (ELeave) CEikEdwin;
			CleanupStack::PushL(field);
			field->SetContainerWindowL(*this);
			field->ConstructL(CEikEdwin::EResizable | CEikEdwin::ENoWrap, 0, KSearchLength, 1);
			field->OverrideColorL(EColorControlText, KRgbWhite);
			field->OverrideColorL(EColorControlBackground, TRgb(0x26, 0x26, 0x26));
			field->OverrideColorL(EColorWindowText, KRgbWhite);
			field->OverrideColorL(EColorWindowBackground, TRgb(0x26, 0x26, 0x26));
			field->SetBorder(TGulBorder::ENone);
			field->SetBackground(&iFieldGround);
			field->SetAknEditorFlags(EAknEditorFlagNoT9 | EAknEditorFlagNoEditIndicators);
			field->SetEdwinObserver(this);
			CleanupStack::Pop(field);
			iField = field;
			LayFieldL();
			iField->ActivateL();
			}
		}
	void LayFieldL()
		{
		if (!iField)
			return;
		TCharFormat format;
		TCharFormatMask mask;
		format.iFontSpec = iF[EFBody]->FontSpecInTwips();
		format.iFontPresentation.iTextColor = KRgbWhite;
		mask.SetAttrib(EAttFontTypeface);
		mask.SetAttrib(EAttFontHeight);
		mask.SetAttrib(EAttColor);
		iField->SetCharFormatLayer(CCharFormatLayer::NewL(format, mask));		// takes it
		TRect r(FieldRect());
		r.iTl.iX += Sc(16);
		r.iBr.iX = FieldEndRect().iTl.iX;
		const TInt h = Min(r.Height(), iF[EFBody]->HeightInPixels() + Sc(6));
		r.iTl.iY += (r.Height() - h) / 2;
		r.iBr.iY = r.iTl.iY + h;
		iField->SetRect(r);
		}
	void CloseSearch()
		{
		if (!iSearching)
			return;
		iSearching = EFalse;
		iField->SetFocus(EFalse);
		iScroll = 0;
		iSel = -1;
		MakeGrid();
		}
	// the on-screen keyboard, on a device that has one
	void AskKeyboard()
		{
		CCoeEnv::Static()->SyncNotifyFocusObserversOfChangeInFocus();			// or the input method hears of the field after the request, and drops it
		MCoeFepAwareTextEditor* const text = iField->InputCapabilities().FepAwareTextEditor();
		MCoeFepAwareTextEditor_Extension1* const ext = text ? text->Extension1() : NULL;
		CAknEdwinState* const state = ext ? static_cast<CAknEdwinState*>(ext->State(KNullUid)) : NULL;
		if (state)
			TRAP_IGNORE(state->ReportAknEdStateEventL(MAknEdStateObserver::EAknActivatePenInputRequest));
		}
	void HandleEdwinEventL(CEikEdwin*, TEdwinEvent aEvent)
		{
		if (aEvent != EEventTextUpdate || !iSearching)
			return;
		TBuf<KSearchLength> now;
		iField->GetText(now);
		if (now == iQuery)
			return;
		iQuery = now;
		iScroll = 0;
		iSel = -1;
		MakeGrid();
		DrawNow();
		}
	void DrawField(CBitmapContext& gc) const
		{
		if (iPull > 0)
			{
			// the finger pulls the grid down: what happens when it is let go
			const TRect r(0, iStatusH, iW, iStatusH + iPull + Sc(8));
			gc.SetBrushStyle(CGraphicsContext::ENullBrush);
			gc.UseFont(iF[EFSum]);
			gc.SetPenStyle(CGraphicsContext::ESolidPen);
			gc.SetPenColor(Rgb(KColFg2));
			if (r.Height() > iF[EFSum]->HeightInPixels())
				gc.DrawText(iPage == EPageEvents ? (iPull >= Sc(KPullDp) ? _L("Release to refresh") : _L("Pull down to refresh")) : (iPull >= Sc(KPullDp) ? _L("Release to search") : _L("Pull down to search")), r, Baseline(iF[EFSum], r), CGraphicsContext::ECenter);
			gc.DiscardFont();
			gc.SetPenStyle(CGraphicsContext::ENullPen);
			}
		if (!Bar())
			return;
		const TRect r = FieldRect(), e = FieldEndRect();
		gc.SetPenStyle(CGraphicsContext::ENullPen);
		gc.SetBrushStyle(CGraphicsContext::ESolidBrush);
		gc.SetBrushColor(TRgb(0, 0, 0));
		// the grid scrolls away under the bar; on the Events page the bar stands in the place of the head
		gc.DrawRect(TRect(0, iStatusH, iW, iPlacing ? Max(r.iBr.iY + Sc(4), EventsTop() - iScroll) : r.iBr.iY + Sc(4)));
		iShapes->Ends(gc, r, r.Height() / 2, 0, TRgb(0x26, 0x26, 0x26));
		iShapes->Ends(gc, r, r.Height() / 2, Max(1, Sc(1)), TRgb(0x39, 0x38, 0x39));
		const TPoint c = e.Center();
		const TInt d = Sc(5);
		if (iReplyTo.Length())
			{
			TBuf<80> to(_L("To "));
			to.Append(iAskName);
			const TRect t(r.iTl.iX + Sc(12), r.iBr.iY + Sc(2), r.iBr.iX - Sc(12), r.iBr.iY + Sc(4) + iF[EFSum]->HeightInPixels());
			Fit(to, iF[EFSum], t.Width());
			gc.UseFont(iF[EFSum]);
			gc.SetPenStyle(CGraphicsContext::ESolidPen);
			gc.SetPenColor(Rgb(KColFg2));
			gc.SetBrushStyle(CGraphicsContext::ENullBrush);
			gc.DrawText(to, t, Baseline(iF[EFSum], t), CGraphicsContext::ELeft);
			gc.DiscardFont();
			gc.SetPenStyle(CGraphicsContext::ENullPen);
			}
		if (iNaming || iPlacing)		// a tick: the name is kept
			{
			iShapes->Line(gc, c + TPoint(-Sc(6), 0), c + TPoint(-Sc(2), Sc(4)), Max(2, Sc(2)), Rgb(KColFg));
			iShapes->Line(gc, c + TPoint(-Sc(2), Sc(4)), c + TPoint(Sc(6), -Sc(5)), Max(2, Sc(2)), Rgb(KColFg));
			return;
			}
		iShapes->Line(gc, c - TPoint(d, d), c + TPoint(d, d), Max(2, Sc(2)), Rgb(KColFg2));
		iShapes->Line(gc, c + TPoint(d, -d), c - TPoint(d, -d), Max(2, Sc(2)), Rgb(KColFg2));
		if (!iGrid.Count())
			{
			const TRect t(0, r.iBr.iY, iW, r.iBr.iY + Sc(80));
			gc.UseFont(iF[EFBody]);
			gc.SetPenStyle(CGraphicsContext::ESolidPen);
			gc.SetPenColor(Rgb(KColFg2));
			gc.DrawText(_L("No application found"), t, Baseline(iF[EFBody], t), CGraphicsContext::ECenter);
			gc.DiscardFont();
			gc.SetPenStyle(CGraphicsContext::ENullPen);
			}
		}
	TInt EditGap() const { return (16 * iUnit + 480) / 960; }			// 8 n9px
	TRect DoneRect() const { return TRect(TPoint(iW / 2 - iBtnW - EditGap() / 2, iH - iEditBandH + (iEditBandH - iBtnH) / 2), TSize(iBtnW, iBtnH)); }
	TRect CloseAllRect() const { return TRect(TPoint(iW / 2 + EditGap() - EditGap() / 2, iH - iEditBandH + (iEditBandH - iBtnH) / 2), TSize(iBtnW, iBtnH)); }
	// edit mode of Applications: Done, New folder, Order
	TRect EditRect(TInt aI) const
		{
		const TInt gap = EditGap(), w = Min(iBtnW, (iW - 2 * iMargin - 2 * gap) / 3);
		return TRect(TPoint(iW / 2 - w * 3 / 2 - gap + aI * (w + gap), iH - iEditBandH + (iEditBandH - iBtnH) / 2), TSize(w, iBtnH));
		}
	TInt HitTest(const TPoint& aP) const
		{
		if (aP.iY < iStatusH || aP.iY >= iH - iBottomH)
			return -1;
		const TBool row = RowOn() && aP.iY >= iH - Low();		// it lies over the end of the grid
		for (TInt i = row ? RowStart() : 0; i < (row || iPage != EPageApps ? Items() : RowStart()); i++)
			if (CellRect(i).Contains(aP))
				return i;
		return -1;
		}
	// the item above or below aFrom by the arrow keys. An open folder's applications lie between its row of the grid and the next one
	TInt Beside(TInt aFrom, TBool aDown) const
		{
		const TInt cols = Cols(), members = iPage == EPageApps && FolderRow() >= 0 ? iMembers.Count() : 0;
		const TInt grid = iPage == EPageApps ? iGrid.Count() : Items(), below = (FolderRow() + 1) * cols;		// the first of the row under the folder's
		const TInt c = Column(aFrom);
		const TInt row = iPage == EPageApps && RowOn() ? iRowApps.Count() : 0;
		if (row && aFrom >= RowStart())
			return aDown || !grid ? aFrom : Min((grid - 1) / cols * cols + c, grid - 1);
		if (row && aDown && aFrom < grid && aFrom / cols == (grid - 1) / cols && !(members && aFrom / cols == FolderRow()))
			return RowStart() + Min(c, row - 1);
		if (row && aDown && aFrom >= grid && below >= grid && (aFrom - grid) / cols == (members - 1) / cols)
			return RowStart() + Min(c, row - 1);
		if (aFrom >= grid)
			{
			const TInt m = aFrom - grid;
			if (!aDown)
				return m < cols ? FolderIndex() : aFrom - cols;
			if (m / cols < (members - 1) / cols)
				return grid + Min(m + cols, members - 1);
			return below < grid ? Min(below + c, grid - 1) : aFrom;
			}
		if (aDown)
			{
			if (members && aFrom / cols == FolderRow())
				return grid + Min(c, members - 1);
			return Min(aFrom + cols, grid - 1);
			}
		if (members && aFrom / cols == FolderRow() + 1)
			return grid + Min((members - 1) / cols * cols + c, members - 1);
		return aFrom >= cols ? aFrom - cols : aFrom;
		}
	void EnsureVisible()
		{
		if (iSel < 0 || (iPage == EPageApps && iSel >= RowStart()))		// the row is always in view
			return;
		const TInt top = CellRect(iSel).iTl.iY + iScroll - GridTop(), bottom = top + RowH();
		if (top < iScroll)
			iScroll = top;
		else if (bottom > iScroll + GridHeight())
			iScroll = bottom - GridHeight();
		if (iScroll > MaxScroll())
			iScroll = MaxScroll();
		if (iScroll < 0)
			iScroll = 0;
		}
	void SetPage(TInt aPage)
		{
		if (aPage < 0) aPage = iPages - 1;		// paging wraps (guide 20-phone, Home views)
		if (aPage >= iPages) aPage = 0;
		iPage = aPage;
		iEdit = EFalse;
		iEditApps = EFalse;
		iEditEv = EFalse;
		iEditWi = EFalse;
		iDragApp = -1;
		iDragWi = -1;
		iPull = 0;
		CloseSearch();
		if (iNaming || iPlacing)
			CloseName(iNaming != 0);
		if (iOpen)
			{
			iOpen = 0;
			MakeGrid();
			}
		iScroll = 0;
		iSel = -1;
		if (iPage == EPageOpen)
			RefreshOpen();
		else if (iPage == EPageEvents)
			RefreshEvents();
		else if (iPage == EPageWidgets)
			RefreshWidgets();
		DrawNow();
		SyncLive();
		}
	// ---- the strip
	void FreeStrip()
		{
		DropFold();
		for (TInt i = 0; i < EPageCount; i++)
			{
			delete iPg[i];
			iPg[i] = NULL;
			iPgOk[i] = EFalse;
			}
		iStripOn = EFalse;
		iStripX = 0;
		}
	// the strip's pictures are kept between drags: a normal redraw (the content may have changed) makes them stale, and an idle step redraws them one page at a
	// time, so a drag finds them ready (building all three at the start of a drag took about a second)
	void EndStrip()
		{
		iStripOn = EFalse;
		iStripX = 0;
		}
	void NotePageDrawn() const
		{
		CEtHomeContainer* self = const_cast<CEtHomeContainer*>(this);
		self->iRoll->Stale();
		if (iLiveDraw)		// a card moved: the strip's picture of this page is built when a drag starts, not after each frame
			{
			self->iPgOk[EPageOpen] = EFalse;
			return;
			}
		for (TInt i = 0; i < EPageCount; i++)
			self->iPgOk[i] = EFalse;
		if (self->iIdle && !self->iIdle->IsActive())
			self->iIdle->Start(TCallBack(IdleBuild, self));
		}
	TInt PageAt(TInt aStep) const { return (iPage + aStep + iPages) % iPages; }		// the page to the right (1) or left (-1), wrapping
	static TInt IdleBuild(TAny* aThis)
		{
		CEtHomeContainer* self = static_cast<CEtHomeContainer*>(aThis);
		if (self->iStripOn || self->iAnimTimer->IsActive())
			return EFalse;
		if (self->iSinkWg || (self->iStatusAct && (self->iStatusAct->Moving() || self->iStatusAct->Awaiting())))
			{
			self->iPgLate = ETrue;			// a page takes longer than several frames: Rested() goes on
			return EFalse;
			}
		const TInt order[3] = { self->iPage, self->PageAt(1), self->PageAt(-1) };
		for (TInt k = 0; k < 3; k++)
			if (!self->iPgOk[order[k]])
				{
				self->BuildPage(order[k]);
				return ETrue;
				}
		return EFalse;
		}
	// an application has come or gone: what was put off
	void Rested()
		{
		if (iSearching && !iShown)					// it opened something: as in the launcher the search is over then
			{
			CloseSearch();
			DrawNow();
			}
		if (!iPgLate)
			return;
		iPgLate = EFalse;
		if (iIdle && !iIdle->IsActive())
			iIdle->Start(TCallBack(IdleBuild, this));
		}
	// one page as a picture of the whole window: the background, then the page as Draw() would draw it (the status bar and the bottom band are
	// drawn over the strip by Draw(), they do not move)
	void BuildPage(TInt aPage)
		{
		for (TInt i = 0; i < EPageCount; i++)		// a page that is not beside this one needs no picture
			if (i != iPage && i != PageAt(1) && i != PageAt(-1))
				{
				delete iPg[i];
				iPg[i] = NULL;
				iPgOk[i] = EFalse;
				}
		CFbsBitmap* bm = new CFbsBitmap;
		if (!bm)
			return;
		CFbsBitmapDevice* dev = NULL;
		CFbsBitGc* gc = NULL;
		if (bm->Create(TSize(iW, iH), EColor16MU) == KErrNone)
			{
			TRAPD(e, dev = CFbsBitmapDevice::NewL(bm); User::LeaveIfError(dev->CreateContext(gc)));
			if (e == KErrNone && gc)
				{
				gc->SetPenStyle(CGraphicsContext::ENullPen);
				gc->SetBrushStyle(CGraphicsContext::ESolidBrush);
				gc->SetBrushColor(Rgb(KColBg));
				gc->DrawRect(TRect(0, 0, iW, iH));
				gc->SetClippingRect(TRect(0, iStatusH, iW, iH - iBottomH));
				const TInt keepPage = iPage, keepScroll = iScroll, keepSel = iSel;
				if (aPage != keepPage)
					{
					iPage = aPage;
					iScroll = 0;
					iSel = -1;
					if (aPage == EPageOpen)
						RefreshOpen();
					else if (aPage == EPageEvents)
						RefreshEvents();
					else if (aPage == EPageWidgets)
						RefreshWidgets();
					}
				if (aPage == EPageApps)
					DrawApps(*gc);
				else if (aPage == EPageOpen)
					DrawOpen(*gc);
				else if (aPage == EPageWidgets)
					DrawWidgets(*gc);
				else
					DrawEvents(*gc);
				iPage = keepPage;
				iScroll = keepScroll;
				iSel = keepSel;
				}
			}
		delete gc;
		delete dev;
		delete iPg[aPage];
		iPg[aPage] = bm;
		iPgOk[aPage] = ETrue;
		}
	void BeginStrip()
		{
		if (iStripOn)
			return;
		const TInt t0 = User::NTickCount();
		for (TInt i = -1; i <= 1; i++)
			if (!iPgOk[PageAt(i)])
				BuildPage(PageAt(i));
		iStripOn = ETrue;
		iStripX = 0;
		iFrames = 0;
		iFrameTicks = 0;
		RDebug::Printf("PH: [etesianhome] strip: pages ready in %d ms", (TInt)(User::NTickCount() - t0));
		}
	void DrawStripPages(CBitmapContext& gc) const
		{
		if (iFold[0])
			{
			DrawFold(gc);
			return;
			}
		const TRect band(0, iStatusH, iW, iH - iBottomH);
		const TInt pages[3] = { PageAt(-1), iPage, PageAt(1) };
		gc.SetClippingRect(band);
		if (!iPg[pages[0]] || !iPg[pages[1]] || !iPg[pages[2]])		// else the pages cover it
			{
			gc.SetPenStyle(CGraphicsContext::ENullPen);
			gc.SetBrushStyle(CGraphicsContext::ESolidBrush);
			gc.SetBrushColor(Rgb(KColBg));
			gc.DrawRect(band);
			}
		for (TInt k = 0; k < 3; k++)
			{
			const TInt x = iStripX + (k - 1) * iW;
			const TInt d0 = x > 0 ? x : 0, d1 = x + iW < iW ? x + iW : iW;
			if (d1 <= d0 || !iPg[pages[k]])
				continue;
			gc.BitBlt(TPoint(d0, iStatusH), iPg[pages[k]], TRect(d0 - x, iStatusH, d1 - x, iH - iBottomH));
			}
		gc.CancelClippingRect();
		}
	void DrawFrame()
		{
		const TUint c0 = User::FastCounter();
		// through the window's redraw (as DrawNow does): a compositing window server shows only what is drawn between BeginRedraw and EndRedraw
		const TRect r(iStripOn ? Band() : Rect());
		ActivateGc();
		Window().Invalidate(r);
		Window().BeginRedraw(r);
		Draw(r);
		Window().EndRedraw();
		DeactivateGc();
		iEikonEnv->WsSession().Flush();
		iFrameTicks += (TInt)(User::FastCounter() - c0);
		iFrames++;
		}
	void LogFrames(const char* aWhat)
		{
		TInt hz = 1000000;
		HAL::Get(HAL::EFastCounterFrequency, hz);
		if (iFrames > 0 && hz > 0)
			{
			const TInt usPerFrame = (TInt)((TInt64)iFrameTicks * 1000000 / hz / iFrames);
			RDebug::Printf("PH: [etesianhome] strip %s: %d frames, %d us per frame drawn (%d fps possible) at %dx%d", aWhat, iFrames, usPerFrame, usPerFrame > 0 ? 1000000 / usPerFrame : 0, iW, iH);
			}
		}
	// ---- a page longer than the display follows the finger, and glides on after a flick
	TRect Band() const { return TRect(0, iStatusH, iW, iH - iBottomH); }
	// what a finger moves up and down: below the search field when it is there
	TRect RollBand() const { return TRect(0, iSearching && iPage == EPageApps ? FieldRect().iBr.iY : iStatusH, iW, iH - Low()); }
	TInt PaintTop() const { return iRollStrip ? iRollStrip->iTl.iY : iStatusH; }
	TInt PaintBottom() const { return iRollStrip ? iRollStrip->iBr.iY : iH - Low(); }
	TBool RollFits() const { return (!Bar() || (iSearching && iPage == EPageApps)) && !iPull && !iEdit && !iEditApps && !iEditEv && !iEditWi && !iStripOn && !iMenu->Visible() && !iSheet->Visible(); }
	void DrawRolled(CFbsBitGc& aGc, const TRect& aStrip)
		{
		aGc.SetPenStyle(CGraphicsContext::ENullPen);
		aGc.SetBrushStyle(CGraphicsContext::ESolidBrush);
		aGc.SetBrushColor(Rgb(KColBg));
		aGc.DrawRect(aStrip);
		iRollStrip = &aStrip;
		if (iPage == EPageApps)
			DrawApps(aGc);
		else if (iPage == EPageOpen)
			DrawOpen(aGc);
		else if (iPage == EPageWidgets)
			DrawWidgets(aGc);
		else
			DrawEvents(aGc);
		iRollStrip = NULL;
		}
	void ScrollTo(TInt aTo)
		{
		const TInt to = Max(0, Min(aTo, MaxScroll()));
		if (to == iScroll)
			return;
		iScroll = to;
		if (RollFits() && iRoll->To(*this, RollBand(), iScroll))
			{
			iRolling = ETrue;
			DrawNow(RollBand());
			iRolling = EFalse;
			}
		else
			DrawNow();
		}
	void EndRoll()
		{
		iGlide.Stop();
		iGlideTimer->Cancel();
		if (iRoll->There())
			{
			iRoll->Free();
			NotePageDrawn();		// the strip's picture of this page shows the old place
			}
		}
	static TInt GlideTick(TAny* aThis)
		{
		static_cast<CEtHomeContainer*>(aThis)->Glide();
		return 1;
		}
	void Glide()
		{
		if (!iGlide.On() || !RollFits() || iScroll != iGlideAt)		// someone else moved the page
			{
			EndRoll();
			return;
			}
		const TInt to = iGlide.At();
		ScrollTo(to);
		iGlideAt = iScroll;
		if (to != iScroll)		// the end of the page
			iGlide.Stop();
		}
	// the finger drags the whole strip 1:1
	void StripDrag(TInt aDx)
		{
		BeginStrip();
		iStripX = aDx > iW ? iW : (aDx < -iW ? -iW : aDx);
		const TInt now = EtTouchTime();
		iVelX[0] = iVelX[1];
		iVelT[0] = iVelT[1];
		iVelX[1] = iStripX;
		iVelT[1] = now;
		DrawFrame();
		}
	// the finger lifts: past half the width, or a flick faster than 300 dp/s, goes on to the next page; else it springs back. 220 + 180 x (distance left)
	// ms, Decelerate(1.6) (guide 23-phone-behaviour: commit and spring back)
	void StripRelease()
		{
		if (!iStripOn)
			return;
		LogFrames("drag");
		const TInt dt = iVelT[1] - iVelT[0];
		const TInt v = dt > 0 ? (iVelX[1] - iVelX[0]) * 1000 / dt : 0;		// px/s
		const TInt dx = iStripX, ad = dx < 0 ? -dx : dx;
		const TBool fast = (v > Sc(300) || v < -Sc(300)) && ((v < 0) == (dx < 0));
		const TBool commit = ad * 2 > iW || fast;
		if (commit)
			StartSettle(dx < 0 ? -iW : iW, dx < 0 ? iPage + 1 : iPage - 1);
		else
			StartSettle(0, KNoPage);
		}
	void StartSettle(TInt aTo, TInt aPage)
		{
		iAnimFrom = iStripX;
		iAnimTo = aTo;
		iAnimPage = aPage;
		const TInt left = (aTo > iStripX ? aTo - iStripX : iStripX - aTo) * 1000 / iW;		// per mille of the width still to go
		iAnimDur = 220 + 180 * left / 1000;
		iAnimStart = 0;
		TTime t;
		t.UniversalTime();
		iAnimStart = t.Int64();
		iFrames = 0;
		iFrameTicks = 0;
		iAnimTimer->Cancel();
		iAnimTimer->Start(TCallBack(AnimTick, this));
		}
	static TInt AnimTick(TAny* aThis)
		{
		static_cast<CEtHomeContainer*>(aThis)->Step();
		return 0;
		}
	void Step()
		{
		TTime t;
		t.UniversalTime();
		const TInt ms = (TInt)((t.Int64() - iAnimStart) / 1000);
		TReal f = (TReal)ms / (TReal)iAnimDur;
		if (f >= 1.0)
			{
			EndSettle();
			return;
			}
		TReal q = 1.0, e = 3.2;		// Decelerate(1.6): 1 - (1 - t)^(2 x 1.6)
		Math::Pow(q, 1.0 - f, e);
		const TReal prog = 1.0 - q;
		iStripX = iAnimFrom + (TInt)((iAnimTo - iAnimFrom) * prog);
		DrawFrame();
		}
	void EndSettle()
		{
		iAnimTimer->Cancel();
		LogFrames("settle");
		const TInt page = iAnimPage;
		iAnimPage = KNoPage;
		EndStrip();
		if (page != KNoPage)
			SetPage(page);			// wraps; draws the page for real
		else
			DrawNow();
		}
	void FinishAnimNow()
		{
		if (iFold[0])
			{
			EndFold();
			return;
			}
		if (iAnimTimer && iAnimTimer->IsActive())
			{
			iAnimTimer->Cancel();
			const TInt page = iAnimPage;
			iAnimPage = KNoPage;
			EndStrip();
			if (page != KNoPage)
				SetPage(page);
			}
		}
	// the Left and Right keys move the strip the same way: one whole page, a full slide
	void AnimatePage(TInt aDir)
		{
		FinishAnimNow();
		BeginStrip();
		iStripX = 0;
		StartSettle(aDir > 0 ? -iW : iW, iPage + aDir);
		}
	// the Menu key: back to the first page of the grid (short press) or to Open apps (long press)
	void ShowApplications() { SetPage(EPageApps); }
	void ShowOpenApps() { SetPage(EPageOpen); }
	void MenuDown()
		{
		CaptureForeground();		// before anything changes on screen: the foreground application's last frame
		iMenuLong = EFalse;
		iMenuTimer->Cancel();
		iMenuTimer->Start(600000, 600000, TCallBack(MenuLongTick, this));
		}
	// a key up: true if it was a short press (the caller brings Home to the front)
	TBool MenuUp()
		{
		const TBool wasLong = iMenuLong;
		iMenuTimer->Cancel();
		if (!wasLong)
			{
			iMenu->Hide();
			ShowApplications();
			FieldFocus();
			}
		return !wasLong;
		}
	static TInt MenuLongTick(TAny* aThis)
		{
		CEtHomeContainer* self = static_cast<CEtHomeContainer*>(aThis);
		self->iMenuTimer->Cancel();
		self->iMenuLong = ETrue;
		self->iMenu->Hide();
		self->ShowOpenApps();
		self->FieldFocus();
		TApaTask me(CEikonEnv::Static()->WsSession());
		me.SetWgId(self->iCoeEnv->RootWin().Identifier());
		me.BringToForeground();
		RDebug::Printf("PH: [etesianhome] Menu key long: Open apps");
		return 0;
		}

	// ---- previews: the screen as the foreground application left it
	CFbsBitmap* ScaledL(const CFbsBitmap& aSrc, TInt aW, TInt aH, TBool aDim)
		{
		CFbsBitmap* const dst = EtScale::NewL(aSrc, TRect(TPoint(0, 0), aSrc.SizeInPixels()), TSize(aW, aH));
		if (aDim)
			{
			// 50 % black over the preview: halve every channel
			dst->LockHeap();
			TUint8* p = (TUint8*)dst->DataAddress();
			const TInt stride = CFbsBitmap::ScanLineLength(aW, EColor16MU);
			for (TInt y = 0; y < aH; y++)
				{
				TUint32* row = (TUint32*)(p + y * stride);
				for (TInt x = 0; x < aW; x++)
					row[x] = 0xFF000000 | ((row[x] >> 1) & 0x7F7F7F);
				}
			dst->UnlockHeap();
			}
		return dst;
		}
	// ---- the app row of the bottom swipe and hold (guide 23): one icon per grid column (4), the tile size + 36 dp high, along the bottom
	TRect RowStrip(const TSize& aScreen) const
		{
		const TInt h = iTile + Sc(36);
		return TRect(0, aScreen.iHeight - h, aScreen.iWidth, aScreen.iHeight);
		}
	TRect RowCell(const TRect& aStrip, TInt aI) const
		{
		const TInt cw = aStrip.Width() / 4;
		return TRect(aStrip.iTl.iX + aI * cw + (cw - iTile) / 2, aStrip.iTl.iY + Sc(18), aStrip.iTl.iX + aI * cw + (cw - iTile) / 2 + iTile, aStrip.iTl.iY + Sc(18) + iTile);
		}
	void DrawRow(CWindowGc& aGc, const TRect& aStrip) const
		{
		aGc.SetBrushStyle(CGraphicsContext::ENullBrush);
		aGc.SetPenStyle(CGraphicsContext::ENullPen);
		for (TInt i = 0; i < 4 && RowApp(i); i++)
			DrawEntry(aGc, *RowApp(i), RowCell(aStrip, i));
		}
	TInt RowHit(const TRect& aStrip, const TPoint& aP) const
		{
		for (TInt i = 0; i < 4 && RowApp(i); i++)
			if (RowCell(aStrip, i).Contains(aP))
				return i;
		return -1;
		}
	void LaunchRow(TInt aIndex) { if (aIndex >= 0 && RowApp(aIndex)) LaunchUid(RowApp(aIndex)->iUid); }
	void CaptureForeground()
		{
		TInt place;
		const TInt fg = SeenGroup(place);
		if (fg <= 0 || fg == iCoeEnv->RootWin().Identifier())
			return;
		if (iStatusAct && iStatusAct->Locked())
			return;							// a picture of the lock screen, again and again as long as the phone lies there
		TRAPD(e, DoCaptureL(fg));
		if (e != KErrNone)
			{
			TInt big;
			const TInt left = User::Available(big);
			RDebug::Printf("PH: [etesianhome] preview of %d: leave %d (heap %d, free %d)", fg, e, User::Heap().Size(), left);
			}
		}
	// a picture of the screen in the size of a card: whole, with black beside it when it lies and the card stands
	CFbsBitmap* CardL(const CFbsBitmap& aSrc, TBool aDim)
		{
		const TSize s = aSrc.SizeInPixels();
		if ((s.iWidth > s.iHeight) == (iPrevW > iPrevH))
			return ScaledL(aSrc, iPrevW, iPrevH, aDim);
		const TInt w = Min(iPrevW, iPrevH * s.iWidth / s.iHeight), h = Min(iPrevH, iPrevW * s.iHeight / s.iWidth);
		CFbsBitmap* const part = ScaledL(aSrc, w, h, aDim);
		CleanupStack::PushL(part);
		CFbsBitmap* const card = new (ELeave) CFbsBitmap;
		CleanupStack::PushL(card);
		User::LeaveIfError(card->Create(TSize(iPrevW, iPrevH), EColor16MU));
		CFbsBitmapDevice* const dev = CFbsBitmapDevice::NewL(card);
		CleanupStack::PushL(dev);
		CFbsBitGc* gc = NULL;
		User::LeaveIfError(dev->CreateContext(gc));
		gc->SetBrushStyle(CGraphicsContext::ESolidBrush);
		gc->SetBrushColor(KRgbBlack);
		gc->Clear();
		gc->BitBlt(TPoint((iPrevW - w) / 2, (iPrevH - h) / 2), part);
		delete gc;
		CleanupStack::PopAndDestroy(dev);
		CleanupStack::Pop(card);
		CleanupStack::PopAndDestroy(part);
		return card;
		}
	// looked at in 40 x 40 places
	static TBool OneColour(const CFbsBitmap& aBmp)
		{
		const TSize s = aBmp.SizeInPixels();
		TRgb first, c;
		aBmp.GetPixel(first, TPoint(0, 0));
		for (TInt y = 0; y < 40; y++)
			for (TInt x = 0; x < 40; x++)
				{
				aBmp.GetPixel(c, TPoint(x * s.iWidth / 40, y * s.iHeight / 40));
				if (c.Red() != first.Red() || c.Green() != first.Green() || c.Blue() != first.Blue())
					return EFalse;
				}
		return ETrue;
		}
	void DoCaptureL(TInt aWgId)
		{
		CWsScreenDevice* sd = iCoeEnv->ScreenDevice();
		CFbsBitmap* full = new (ELeave) CFbsBitmap;
		CleanupStack::PushL(full);
		// the size of the mode in effect: an application that lies turns the screen, this shell's own mode stays upright
		TPixelsAndRotation now;
		sd->GetScreenModeSizeAndRotation(sd->CurrentScreenMode(), now);
		const TSize size = now.iPixelSize.iWidth > 0 && now.iPixelSize.iHeight > 0 ? now.iPixelSize : sd->SizeInPixels();
		User::LeaveIfError(full->Create(size, EColor16MAP));
		TInt r = sd->CopyScreenToBitmap(full);
		// where a film or a 3D picture lies behind the window the copy is transparent, with any colour: black
		full->LockHeap();
		TUint32* const px = full->DataAddress();
		TUint32 sum = 2166136261u;
		for (TInt i = full->DataSize() / 4 - 1; i >= 0; i--)
			{
			if (px[i] >> 24 == 0)
				px[i] = 0xFF000000;
			sum = (sum ^ px[i]) * 16777619u;
			}
		full->UnlockHeap();
		User::LeaveIfError(r);
		for (TInt i = 0; i < iThumbs.Count(); i++)
			if (iThumbs[i]->iWgId == aWgId && !iThumbs[i]->iLive && iThumbs[i]->iSum == sum)
				{
				iPreviewSame = ETrue;
				CleanupStack::PopAndDestroy(full);
				return;
				}
		RDebug::Printf("PH: [etesianhome] preview of wg %d: %dx%d", aWgId, full->SizeInPixels().iWidth, full->SizeInPixels().iHeight);
		if (OneColour(*full))
			{
			// nothing but the film: the card shows the program's icon
			for (TInt i = iThumbs.Count() - 1; i >= 0; i--)
				if (iThumbs[i]->iWgId == aWgId)
					{
					delete iThumbs[i];
					iThumbs.Remove(i);
					}
			CleanupStack::PopAndDestroy(full);
			return;
			}
		CEtThumb* t = new (ELeave) CEtThumb;
		CleanupStack::PushL(t);
		t->iWgId = aWgId;
		t->iSum = sum;
		t->iBmp = CardL(*full, EFalse);
		t->iDim = CardL(*full, ETrue);
		for (TInt i = 0; i < iThumbs.Count(); i++)
			if (iThumbs[i]->iWgId == aWgId)
				{
				delete iThumbs[i];
				iThumbs.Remove(i);
				break;
				}
		iThumbs.AppendL(t);
		CleanupStack::Pop(t);
		CleanupStack::PopAndDestroy(full);
		}
	// ---- live pictures: only while Open apps is on the display
	void SetShown(TBool aOn)
		{
		iShown = aOn;
		if (aOn)
			{
			ReadPages();
			const TInt before = iBadges, row = iRowShows;
			ReadBadges();
			ReadRow();
			if (iRowShows != row || iRowShows > ERowPinned)		// what was opened since the page was last seen
				MakeRow();
			if (iPage == EPageApps && (iBadges != before || iRowShows != row || iRowShows > ERowPinned))
				{
				iSel = iSel >= Items() ? -1 : iSel;
				iScroll = Min(iScroll, MaxScroll());
				DrawNow();
				}
			}
		if (aOn && !iEditApps && !iSearching && (iOrder == EOpened || iOrder == EUsed))
			{
			MakeGrid();		// what was started since the page was last seen
			iPgOk[EPageApps] = EFalse;
			DrawNow();
			}
		else if (aOn && iCallBar)
			Window().Invalidate(TRect(0, 0, iW, iStatusH));		// a call may have begun or ended meanwhile
		if (aOn && iStatusAct && !iStatusAct->Moving())
			Rested();
		SyncLive();
		}
	void SyncLive()
		{
		if (!iShown || iPage != EPageOpen)
			{
			iLive.Stop();
			return;
			}
		RArray<TInt> ids;
		for (TInt i = 0; i < iCards.Count(); i++)
			ids.Append(iCards[i]->iWgId);
		iLive.Show(ids);
		ids.Close();
		}
	void LiveViewChanged(TInt aWgId, const TRect& aChanged)
		{
		TRAP_IGNORE(LiveCardL(aWgId, aChanged));
		}
	void LiveCardL(TInt aWgId, const TRect& aChanged)
		{
		const CFbsBitmap* pic = iLive.Picture(aWgId);
		if (!pic)
			return;
		const TSize full = pic->SizeInPixels();
		CEtThumb* t = const_cast<CEtThumb*>(ThumbFor(aWgId));
		if (!t)
			{
			t = new (ELeave) CEtThumb;
			CleanupStack::PushL(t);
			t->iWgId = aWgId;
			iThumbs.AppendL(t);
			CleanupStack::Pop(t);
			}
		TRect part(aChanged);
		if (!t->iLive || !t->iBmp || t->iBmp->SizeInPixels() != TSize(iPrevW, iPrevH))		// the last frame until now, or the zoom level changed
			{
			CFbsBitmap* b = new (ELeave) CFbsBitmap;
			CleanupStack::PushL(b);
			User::LeaveIfError(b->Create(TSize(iPrevW, iPrevH), EColor16MU));
			CleanupStack::Pop(b);
			delete t->iBmp;
			t->iBmp = b;
			t->iLive = ETrue;
			part = TRect(full);
			}
		iLive.Scale(*t->iBmp, *pic, part);
		if (iEdit)
			DimL(*t);
		if (iStripOn || iAnimTimer->IsActive())
			return;		// the pages move: their own pictures are on the display
		for (TInt i = 0; i < iCards.Count(); i++)
			if (iCards[i]->iWgId == aWgId)
				{
				TRect r(CellRect(i));
				r.Intersection(TRect(0, iStatusH, iW, iH - iBottomH));
				if (!r.IsEmpty())
					{
					iLiveDraw = ETrue;
					DrawNow(r);
					iLiveDraw = EFalse;
					}
				}
		}
	void DimL(CEtThumb& aT)
		{
		if (!aT.iBmp)
			return;
		CFbsBitmap* dim = ScaledL(*aT.iBmp, aT.iBmp->SizeInPixels().iWidth, aT.iBmp->SizeInPixels().iHeight, ETrue);
		delete aT.iDim;
		aT.iDim = dim;
		}
	void StartEdit()
		{
		iEdit = ETrue;
		for (TInt i = 0; i < iThumbs.Count(); i++)
			TRAP_IGNORE(DimL(*iThumbs[i]));
		}
	const CEtThumb* ThumbFor(TInt aWgId) const
		{
		for (TInt i = 0; i < iThumbs.Count(); i++)
			if (iThumbs[i]->iWgId == aWgId)
				return iThumbs[i];
		return NULL;
		}

	// ---- Open apps: the stock task switcher's list (tsfswdatalist.cpp, tsfshiddenapplist.cpp)
	TBool OnHiddenList(TUid aUid) const
		{
		for (TInt i = 0; i < (TInt)(sizeof(KAlwaysHiddenUids) / sizeof(TUint32)); i++)
			if (KAlwaysHiddenUids[i] == aUid.iUid)
				return ETrue;
		TBuf<50> hidden;		// KUikAppHiddenList: pairs of 16-bit halves of a UID, 0 ends the list
		if (RProperty::Get(KPSUidUikonCat, KUikAppHiddenList, hidden) == KErrNone)
			for (TInt i = 0; i + 1 < hidden.Length(); i += 2)
				{
				const TUint32 u = ((TUint32)hidden[i] << 16) | hidden[i + 1];
				if (u == 0)
					break;
				if (u == aUid.iUid)
					return ETrue;
				}
		return EFalse;
		}
	// 1: something of a window group can be seen, 0: nothing (no window, or covered), -1: the window server is too old to tell
	class TShows : public PheWgPlace
		{
		struct TAnswer { TSize iScreen; TBool iAnySize; TInt iShows; };		// (an older header does not know the last one)
	public:
		static TInt Ask(RWsSession& aWs, TInt aGroup)
			{
			TAnswer answer;
			answer.iShows = -1;
			TPckg<TAnswer> to(answer);
			aWs.Flush();
			const TInt r = static_cast<TShows&>(aWs).SendReceive(EPheWgPlaceInfo, TIpcArgs(aGroup, &to));
			return r == KErrNone ? answer.iShows : -1;
			}
		};
	// the window group of the application that is seen: a program that starts in the background is in front for a moment while it is built, and has
	// nothing to show. aPlace: how many groups lie before it
	TInt SeenGroup(TInt& aPlace) const
		{
		aPlace = 0;
		RWsSession& ws = CEikonEnv::Static()->WsSession();
		const TInt focus = ws.GetFocusWindowGroup();
		if (focus == iCoeEnv->RootWin().Identifier() || TShows::Ask(ws, focus))
			return focus;
		TInt seen = focus;
		RArray<RWsSession::TWindowGroupChainInfo> groups;
		ws.WindowGroupList(0, &groups);
		TBool behind = EFalse;
		for (TInt i = 0; i < groups.Count() && seen == focus; i++)
			if (behind && TShows::Ask(ws, groups[i].iId) == 1)
				{
				seen = groups[i].iId;
				aPlace = i;
				}
			else if (groups[i].iId == focus)
				behind = ETrue;
		groups.Close();
		RDebug::Printf("PH: [etesianhome] window group %d has the focus and shows nothing: %d is meant", focus, seen);
		return seen;
		}
	void RefreshOpen()
		{
		if (iSinkWg)
			return;							// (BehindEnd does it)
		RWsSession& ws = iEikonEnv->WsSession();
		const TInt ownWg = iCoeEnv->RootWin().Identifier();
		TRAPD(e, DoRefreshOpenL(ws, ownWg));
		if (e != KErrNone)
			RDebug::Printf("PH: [etesianhome] open apps: leave %d", e);
		// previews of groups that are gone
		for (TInt i = iThumbs.Count() - 1; i >= 0; i--)
			{
			TBool live = EFalse;
			for (TInt j = 0; j < iCards.Count(); j++)
				if (iCards[j]->iWgId == iThumbs[i]->iWgId)
					live = ETrue;
			if (!live)
				{
				delete iThumbs[i];
				iThumbs.Remove(i);
				}
			}
		if (iScroll > MaxScroll())
			iScroll = MaxScroll();
		}
	void DoRefreshOpenL(RWsSession& aWs, TInt aOwnWg)
		{
		CAknTaskList* tl = CAknTaskList::NewLC(aWs);
		const RArray<RWsSession::TWindowGroupChainInfo>& chain = tl->WgArray();
		iCards.ResetAndDestroy();
		TInt skipped = 0;
		for (TInt i = 0; i < chain.Count(); i++)
			{
			const RWsSession::TWindowGroupChainInfo& info = chain[i];
			if (info.iParentId > 0 || info.iId == aOwnWg)
				continue;		// embedded groups belong to their root; Home itself is not a card
			if (iClosingWg == -1 || info.iId == iClosingWg || info.iId == iLeavingWg)
				continue;		// it is being closed: its card goes now, not when the program has ended
			CApaWindowGroupName* gn = NULL;
			TRAPD(ge, gn = CApaWindowGroupName::NewL(aWs, info.iId));
			if (ge != KErrNone || !gn)
				continue;
			CleanupStack::PushL(gn);
			const TUid uid = gn->AppUid();
			// the stock rules: a uid; the window group not hidden; not on the hidden / always-hidden lists; an application apparc knows
			// on the main screen (screen number 0, or -1 for a console app)
			TInt screenNo = 0;
			const TBool known = uid.iUid != 0 && uid != KEtesianHomeUid && iLs.GetDefaultScreenNumber(screenNo, uid) == KErrNone && (screenNo == 0 || screenNo == -1);
			if (known && !gn->Hidden() && !OnHiddenList(uid))
				{
				CEtCard* c = new (ELeave) CEtCard;
				CleanupStack::PushL(c);
				c->iWgId = info.iId;
				c->iUid = uid;
				c->iApp = FindApp(uid);
				if (!c->iApp)
					{
					// an app the application list leaves out (hidden registration): its own caption and icon
					c->iOwnApp = new (ELeave) CEtApp;
					c->iOwnApp->iUid = uid;
					c->iOwnApp->iCaption = gn->Caption().AllocL();
					TRAP_IGNORE(LoadIconL(*c->iOwnApp));
					c->iApp = c->iOwnApp;
					}
				c->iName = c->iApp->iCaption->AllocL();
				iCards.AppendL(c);
				CleanupStack::Pop(c);
				}
			else
				skipped++;
			CleanupStack::PopAndDestroy(gn);
			}
		CleanupStack::PopAndDestroy(tl);
		RDebug::Printf("PH: [etesianhome] open apps: %d (%d skipped by the stock rules)", iCards.Count(), skipped);
		}
	// ---- Open apps: pinch levels (guide 20-phone: carousel, 2, 3 and 4 per row). A pinch out zooms in (fewer, larger cards), a pinch in zooms out.
	void SetCardLevel(TInt aLevel)
		{
		if (aLevel < 1) aLevel = 1;
		if (aLevel > 4) aLevel = 4;
		if (aLevel == iCardCols && iCardLevel == aLevel)
			return;
		iCardLevel = aLevel;
		Layout(Rect());
		LayEvents();
		MoveMenu();
		iScroll = 0;
		DrawNow();
		RDebug::Printf("PH: [etesianhome] Open apps level: %d per row", iCardCols);
		}
	void PinchStep(TInt aDirection)		// +1 = zoom in (fewer columns)
		{
		SetCardLevel(iCardCols - aDirection);
		}
	// the preview of the application in front is taken every 2.5 s while Home is in the background, so every card has one; up to 10 s apart as long as
	// the screen stays the same (the Menu key and the edge gestures take a last one themselves)
	void WatchPreviews(TBool aOn)
		{
		iPreviewTimer->Cancel();
		iPreviewStep = KPreviewStep;
		if (aOn)
			iPreviewTimer->Start(iPreviewStep, iPreviewStep, TCallBack(PreviewTick, this));
		}
	static TInt PreviewTick(TAny* aThis)
		{
		CEtHomeContainer* const self = static_cast<CEtHomeContainer*>(aThis);
		if (self->iStatusAct && self->iStatusAct->Moving())
			return 0;				// half the home screen would be in the picture
		self->iPreviewSame = EFalse;
		self->CaptureForeground();
		const TInt step = self->iPreviewSame ? Min(self->iPreviewStep * 2, 4 * KPreviewStep) : KPreviewStep;
		if (step != self->iPreviewStep)
			{
			self->iPreviewStep = step;
			self->iPreviewTimer->Cancel();
			self->iPreviewTimer->Start(step, step, TCallBack(PreviewTick, self));
			}
		return 0;
		}
	// after a swipe closed the front application: its window group goes a moment later, so the Open apps list is read again until it has
	void WatchOpenApps()
		{
		iWatchLeft = 12;
		iWatch->Cancel();
		iWatch->Start(250000, 250000, TCallBack(WatchTick, this));
		}
	static TInt WatchTick(TAny* aThis)
		{
		CEtHomeContainer* self = static_cast<CEtHomeContainer*>(aThis);
		if (self->iPage == EPageOpen && !self->iDragging && !self->iEdit)
			{
			self->RefreshOpen();
			self->DrawNow();
			self->SyncLive();
			}
		if (--self->iWatchLeft <= 0)
			{
			self->iWatch->Cancel();
			if (self->iLeavingWg)
				{
				self->iLeavingWg = 0;
				self->CardsAgain();
				}
			}
		return 0;
		}
	void Sound(CEtSounds::TSound aSound) { iSounds->Play(aSound); }
	void CloseCard(TInt aIndex)
		{
		if (aIndex < 0 || aIndex >= iCards.Count())
			return;
		TApaTask t(iEikonEnv->WsSession());
		t.SetWgId(iCards[aIndex]->iWgId);
		RDebug::Printf("PH: [etesianhome] close %08x", iCards[aIndex]->iUid.iUid);
		iClosingWg = iCards[aIndex]->iWgId;
		t.EndTask();
		Sound(CEtSounds::EClose);
		// a polite close first; what is still there 1.5 s later is killed
		iCloseTimer->Cancel();
		iCloseTimer->Start(1500000, 1500000, TCallBack(CloseTick, this));
		CardsAgain();
		}
	void CardsAgain()
		{
		RefreshOpen();
		DrawNow();
		SyncLive();
		}
	// an application that was swiped away downwards: its card comes again when it is still there after the last look (it may ask something)
	void Leaving(TInt aWg) { iLeavingWg = aWg; }
	void CloseAll()
		{
		for (TInt i = 0; i < iCards.Count(); i++)
			{
			TApaTask t(iEikonEnv->WsSession());
			t.SetWgId(iCards[i]->iWgId);
			t.EndTask();
			}
		RDebug::Printf("PH: [etesianhome] close all (%d)", iCards.Count());
		Sound(CEtSounds::ECloseAll);
		iClosingWg = -1;
		iCloseTimer->Cancel();
		iCloseTimer->Start(1500000, 1500000, TCallBack(CloseTick, this));
		CardsAgain();
		}
	static TInt CloseTick(TAny* aThis)
		{
		CEtHomeContainer* self = static_cast<CEtHomeContainer*>(aThis);
		self->iCloseTimer->Cancel();
		self->KillClosing();
		return 0;
		}
	void KillClosing()
		{
		const TInt wg = iClosingWg;
		iClosingWg = 0;
		const TInt before = iCards.Count();
		RefreshOpen();
		for (TInt i = 0; i < iCards.Count(); i++)
			if (wg == -1 || iCards[i]->iWgId == wg)
				{
				TApaTask t(iEikonEnv->WsSession());
				t.SetWgId(iCards[i]->iWgId);
				t.KillTask();
				RDebug::Printf("PH: [etesianhome] killed %08x", iCards[i]->iUid.iUid);
				}
		RefreshOpen();
		(void)before;
		DrawNow();
		SyncLive();
		}
	// the application that was in front before this one
	// the application that was in front before this one; 0: there is none
	TInt PreviousGroup(TInt aFront)
		{
		RefreshOpen();
		for (TInt i = 0; i < iCards.Count(); i++)
			if (iCards[i]->iWgId != aFront)
				return iCards[i]->iWgId;
		return 0;
		}
	void PreviousApp()
		{
		CaptureForeground();
		TInt place;
		const TInt front = SeenGroup(place);
		RefreshOpen();
		for (TInt i = 0; i < iCards.Count(); i++)
			if (iCards[i]->iWgId != front)
				{
				ActivateCard(i);
				return;
				}
		}
	void EdgeSwitch(TInt aWhat)
		{
		iMenu->Ready(iUnit * 256 / 320);
		if (aWhat == TEtDeck::ETorch)
			iMenu->Torch();
		else if (aWhat == TEtDeck::ESilent)
			iMenu->Silent();
		}
	void ActivateCard(TInt aIndex)
		{
		if (aIndex < 0 || aIndex >= iCards.Count())
			return;
		RDebug::Printf("PH: [etesianhome] card foreground %08x", iCards[aIndex]->iUid.iUid);
		if (iShown && iPage == EPageOpen && iSinkTimer && iStatusAct && !iStripOn)
			{
			iSinkWg = iCards[aIndex]->iWgId;
			iSink = 1024;
			iBeside = iStatusAct->ComeBeside(iSinkWg);
			iSinkSince = User::NTickCount();
			iSinkTimer->Start(TCallBack(SinkTick, this));
			}
		else
			ToFront(iCards[aIndex]->iWgId);
		}

	// ---- Events: what the notifier sources publish that an application may read
	TInt LockCardCount() const { return iEv->CardCount(); }
	TInt LockCount(TInt aKind) const { return iEv->Count(aKind); }
	void LockCard(TInt aI, TDes& aTitle, TDes& aSub) const { iEv->Card(aI, aTitle, aSub); }
	void LockCardIcon(CBitmapContext& gc, TInt aI, const TRect& aR) const { EventsIcon(gc, iEv->CardKind(aI), aR, NULL); }
	void LockNext(TDes& aText) const { iEv->Next(aText); }
	void BookChanged() {}
	void BannerIcon(CBitmapContext& gc, CEtEvent::TKind aKind, TInt aId, const TRect& aR, TRgb aGround) const { EventsIcon(gc, aKind, aR, iEv->Entry(aKind, aId), aGround); }
	void FaceReady()
		{
		iEv->Again();
		if (iStatusAct)
			iStatusAct->FaceCome();
		if (iPage == EPageEvents && iShown)
			DrawNow();
		}
	void RefreshEvents()
		{
		iFaces->Stale();
		iEv->Refresh();
		if ((iPage == EPageEvents || (iPage == EPageWidgets && iWidgets->Has(CEtWidgets::EWeather))) && iShown)
			iWeather->Refresh();
		if (iPage == EPageEvents && iShown)
			iStories->Fetch(EFalse);
		}
	// Feeds has written its unread stories again
	void NewsChanged()
		{
		iEv->Refresh();
		if (!iEv->Asking())
			EventsChanged();
		}
	// ---- the weather, in the right half of the head: the place over a line, under it the temperature and the sky
	TInt WeatherHeight() const { return iF[EFXsB]->HeightInPixels() + Sc(6) + Sc(40); }
	TRect WeatherRect() const
		{
		const TInt w = Min(Sc(150), iW - 2 * iMargin - Sc(10) - iF[EFDay]->TextWidthInPixels(_L("Wednesday")));		// beside the longest day
		return TRect(TPoint(iW - iMargin - w, iStatusH + Sc(8)), TSize(w, WeatherHeight()));
		}
	void DrawWeather(CBitmapContext& gc) const
		{
		TRect r(WeatherRect());
		r.Move(0, iPull - iScroll);
		const CFont* const small = iF[EFXsB];
		TBuf<CEtWeather::KName> place(iWeather->HasPlace() ? iWeather->PlaceName() : TPtrC(_S("Set the place")));
		Fit(place, small, r.Width());
		const TRect pr(r.iTl, TSize(r.Width(), small->HeightInPixels()));
		gc.UseFont(small);
		gc.SetPenStyle(CGraphicsContext::ESolidPen);
		gc.SetPenColor(Rgb(iWeather->HasPlace() ? KColFg : KColFg2));
		gc.DrawText(place, pr, Baseline(small, pr), CGraphicsContext::ECenter);
		gc.DiscardFont();
		gc.SetPenStyle(CGraphicsContext::ENullPen);
		gc.SetBrushStyle(CGraphicsContext::ESolidBrush);
		gc.SetBrushColor(TRgb(0x39, 0x38, 0x39));
		gc.DrawRect(TRect(r.iTl.iX, pr.iBr.iY + Sc(3), r.iBr.iX, pr.iBr.iY + Sc(3) + Max(1, Sc(1))));
		if (!iWeather->Known())
			return;
		TBuf<16> deg;
		deg.Format(_L("%d\x00B0"), iWeather->Degrees());
		const TInt icon = Sc(40), tw = iF[EFDay]->TextWidthInPixels(deg), all = tw + Sc(8) + icon;
		const TRect tr(TPoint(r.iTl.iX + (r.Width() - all) / 2, pr.iBr.iY + Sc(6)), TSize(all, icon));
		gc.UseFont(iF[EFDay]);
		gc.SetBrushStyle(CGraphicsContext::ENullBrush);
		gc.SetPenStyle(CGraphicsContext::ESolidPen);
		gc.SetPenColor(Rgb(KColFg));
		gc.DrawText(deg, tr, Baseline(iF[EFDay], tr), CGraphicsContext::ELeft);
		gc.DiscardFont();
		gc.SetPenStyle(CGraphicsContext::ENullPen);
		iWeather->DrawSky(gc, TPoint(tr.iBr.iX - icon, tr.iTl.iY), icon);
		}
	void WeatherChanged()
		{
		if (iPage == EPageEvents || iPage == EPageWidgets)
			DrawNow();
		}
	void PlacesFound()
		{
		iSheet->Begin(ESheetPlace, iWeather->Places() ? _L("Weather by Open-Meteo.com") : _L("Nothing found. Is there a connection?"));
		for (TInt i = 0; i < iWeather->Places(); i++)
			{
			TBuf<2 * CEtWeather::KName + 2> row(iWeather->Place(i).iName);
			if (iWeather->Place(i).iWhere.Length())
				{
				row.Append(_L(", "));
				row.Append(iWeather->Place(i).iWhere);
				}
			iSheet->Row(row);
			}
		if (!iWeather->Places())
			iSheet->Row(_L("Close"));
		iSheet->Show(TRect(0, iStatusH, iW, iH), iUnit * 256 / 320, *iF[EFSum], *iF[EFTitle]);
		DrawNow();
		}
	void AskPlaceL()
		{
		if (Bar())
			return;
		MakeFieldL();
		iPlacing = ETrue;
		ShowFieldL(iWeather->PlaceName(), EAknEditorTextCase);
		iField->SetSelectionL(iField->TextLength(), 0);
		AskKeyboard();
		}
	// ---- an entry of the Events page: what to do with it
	enum TAsk { EAskCall, EAskReply, EAskRead, EAskDismiss, EAsks };
	void AskRow(TInt& aCount, TAsk aAsk, const TDesC& aText)
		{
		iAsk[aCount++] = aAsk;
		iSheet->Row(aText);
		}
	void EventsAsk(const CEtEvent& aEvent)
		{
		iAskKind = aEvent.iKind;
		iAskId = aEvent.iId;
		iAskName = aEvent.iTitle;
		iAskNumber = aEvent.iNumber.Left(iAskNumber.MaxLength());
		if (iAskKind == CEtEvent::EMessage)
			{
			TRAPD(e, iAnswer->SenderL(iAskId, iAskNumber));
			if (e != KErrNone)
				RDebug::Printf("PH: [etesianhome] event: the sender: %d", e);
			}
		TInt n = 0;
		iSheet->Begin(ESheetEvent, iAskName);
		if (iAskKind == CEtEvent::EMissed && iAskNumber.Length())
			AskRow(n, EAskCall, _L("Call back"));
		if (iAskKind != CEtEvent::EMail && iAskNumber.Length())
			AskRow(n, EAskReply, iAskKind == CEtEvent::EMissed ? _L("Send a message") : _L("Reply"));
		if (iAskKind == CEtEvent::EMessage && iAskNumber.Length())
			AskRow(n, EAskCall, _L("Call"));
		if (iAskKind == CEtEvent::EMessage || iAskKind == CEtEvent::EMail)
			AskRow(n, EAskRead, _L("Mark as read"));
		AskRow(n, EAskDismiss, _L("Dismiss"));
		iSheet->Show(TRect(0, iStatusH, iW, iH), iUnit * 256 / 320, *iF[EFSum], *iF[EFTitle]);
		}
	void AnswerEvent(TAsk aAsk)
		{
		TInt e = KErrNone;
		switch (aAsk)
			{
		case EAskCall:
			TRAP(e, iAnswer->CallL(iAskNumber));
			break;
		case EAskReply:
			TRAP(e, OpenReplyL());
			break;
		case EAskRead:
			TRAP(e, iAnswer->ReadL(iAskId));
			if (e == KErrNone)
				iEv->Dismiss(iAskKind, iAskId);
			break;
		case EAskDismiss:
			iEv->Dismiss(iAskKind, iAskId);
			break;
		default:
			break;
			}
		if (iEv->IsEmpty())
			iEditEv = EFalse;
		RDebug::Printf("PH: [etesianhome] event: action %d: %d", aAsk, e);
		}
	void OpenReplyL()
		{
		if (Bar())
			return;
		iEditEv = EFalse;
		iScroll = 0;
		MakeFieldL();
		iReplyTo = iAskNumber;
		iPlacing = ETrue;
		ShowFieldL(KNullDesC, EAknEditorTextCase);
		AskKeyboard();
		}
	void SendReply(const TDesC& aText)
		{
		TRAPD(e, iAnswer->SendL(iReplyTo, aText));
		if (e == KErrNone && iAskKind == CEtEvent::EMessage)
			TRAP(e, iAnswer->ReadL(iAskId));
		if (e == KErrNone)
			iEv->Dismiss(iAskKind, iAskId);
		RDebug::Printf("PH: [etesianhome] event: answered, %d letters: %d", aText.Length(), e);
		}
	void EventsChanged()
		{
		if (iBadges)
			iPgOk[EPageApps] = EFalse;
		if (iPage == EPageEvents || iPage == EPageWidgets || (iPage == EPageApps && iBadges))
			DrawNow();
		TellNew();
		}
	void NewsCome()
		{
		iEv->Refresh();
		if (!iEv->Asking())
			EventsChanged();
		}
	void TellNew()
		{
		CEtEvent::TKind kind = CEtEvent::EMessage;
		TInt id = 0;
		TBuf<80> title;
		TBuf<160> text;
		if (iEv->TakeNew(kind, id, title, text) && iStatusAct && !(iShown && iPage == EPageEvents))
			iStatusAct->NewEvent(kind, id, title, text, iEvSize);
		}
	// a text message opens its conversation, where the shell's own program is there; it knows neither multimedia messages nor mail
	void EventsOpen(CEtEvent::TKind aKind, TInt aId)
		{
		if (aKind == CEtEvent::EFeed)
			{
			TBuf8<20> which;
			which.Format(_L8("story:%x"), aId);
			LaunchUid(KEtesianFeedsUid, which);
			return;
			}
		TBuf<CEtAnswer::KNumber> from;
		if (aKind == CEtEvent::EMessage && aId)
			{
			TRAP_IGNORE(iAnswer->SenderL(aId, from));
			}
		TBuf8<3 * CEtAnswer::KNumber> tell;
		CnvUtfConverter::ConvertFromUnicodeToUtf8(tell, from);
		if (aKind == CEtEvent::EMessage && (!aId || from.Length()) && FindApp(KEtesianMessagesUid))
			LaunchUid(KEtesianMessagesUid, tell);
		else if (aKind == CEtEvent::ECalendar && FindApp(KEtesianCalendarUid))
			LaunchUid(KEtesianCalendarUid);
		else if (aKind == CEtEvent::EMissed)
			LaunchUid(KLogsAppUid, _L8("missed"));			// (LogsUiCmdStarterConsts::KMissedView: the page of the missed calls)
		else
			LaunchUid(aKind == CEtEvent::ECalendar ? KCalendarAppUid : KMessagesAppUid);
		}
	TBool EventsFirst(const CEtEvent& aEvent) const
		{
		TBool top = EFalse;
		if (aEvent.iNumber.Length())
			iFaces->Face(KNullContactId, aEvent.iNumber, iEvSize * 94 / 100, &top);
		return top;
		}
	// the application an entry belongs to: text messages to the shell's own one, where it is there
	const CEtApp* EventsApp(CEtEvent::TKind aKind, const CEtEvent* aOne) const
		{
		if (aKind == CEtEvent::EMissed)
			return FindApp(KLogsAppUid);
		if (aKind == CEtEvent::EFeed)
			return FindApp(KEtesianFeedsUid);
		const CEtApp* const own = aKind == CEtEvent::EMessage && (!aOne || aOne->iSms) ? FindApp(KEtesianMessagesUid) : NULL;
		return own ? own : FindApp(KMessagesAppUid);
		}
	void EventsSign(CBitmapContext& gc, const CEtEvent& aEvent, const TRect& aR) const
		{
		const CEtApp* const app = EventsApp(aEvent.iKind, &aEvent);
		if (app)
			DrawIcon(gc, *app, aR, 100);
		}
	void EventsIcon(CBitmapContext& gc, CEtEvent::TKind aKind, const TRect& aR, const CEtEvent* aOne) const { EventsIcon(gc, aKind, aR, aOne, Rgb(KColBg)); }
	void EventsIcon(CBitmapContext& gc, CEtEvent::TKind aKind, const TRect& aR, const CEtEvent* aOne, TRgb aGround) const
		{
		// a person with a picture: the picture, the application small on its corner with a rim of the ground between them
		const TInt side = iEvSize * 94 / 100;
		const CFbsBitmap* const face = aOne && aOne->iNumber.Length() ? iFaces->Face(KNullContactId, aOne->iNumber, side) : NULL;
		const CFbsBitmap* const cut = face ? iShapes->SquircleMask(side) : NULL;
		if (cut)
			{
			gc.SetBrushStyle(CGraphicsContext::ENullBrush);
			gc.BitBltMasked(aR.iTl, face, TRect(TPoint(0, 0), TSize(side, side)), cut, ETrue);
			const TInt small = iEvSize * 42 / 100, rim = Max(1, iEvSize * 35 / 1000);
			const TRect at(TPoint(aR.iTl.iX + iEvSize - small, aR.iTl.iY + iEvSize - small), TSize(small, small));
			TRect round(at);
			round.Grow(rim, rim);
			iShapes->Squircle(gc, round, 0, aGround);
			const CEtApp* const from = EventsApp(aKind, aOne);
			if (from)
				DrawIcon(gc, *from, at, 100);
			return;
			}
		// a lit 44 dp squircle with the application's icon
		gc.SetBrushStyle(CGraphicsContext::ENullBrush);
		const CEtApp* const app = EventsApp(aKind, aOne);
		const TBool wrap = !app || Wrap(*app);
		if (wrap)
			gc.BitBltMasked(aR.iTl, &iEvTile, TRect(TPoint(0, 0), TSize(iEvSize, iEvSize)), &iEvMask, ETrue);
		if (app)
			DrawIcon(gc, *app, aR, wrap ? 62 : 100);
		}
	TInt EventsTop() const { return iStatusH + Sc(8) + Max(iF[EFDay]->HeightInPixels() + iF[EFDate]->HeightInPixels(), WeatherHeight()) + Sc(6); }
	void LayEvents()
		{
		const CFont* faces[CEtEvents::EFaces];
		faces[CEtEvents::ETitle] = iF[EFTitle];
		faces[CEtEvents::EText] = iF[EFSum];
		faces[CEtEvents::EMeta] = iF[EFXs];
		faces[CEtEvents::EHeader] = iF[EFXsB];
		faces[CEtEvents::EButton] = iF[EFXsB];
		iEv->Lay(iMargin, iW - 2 * iMargin, EventsTop(), iUnit * 256 / 320, faces);
		const CFont* own[CEtWidgets::EFaces];
		own[CEtWidgets::EBig] = iF[EFBig];
		own[CEtWidgets::EDay] = iF[EFDay];
		own[CEtWidgets::ETitle] = iF[EFTitle];
		own[CEtWidgets::EText] = iF[EFSum];
		own[CEtWidgets::EMeta] = iF[EFXs];
		iWidgets->Lay(TSize(iW, iH), iStatusH + Sc(8), iUnit * 256 / 320, Sc(28), own);
		}

	// ---- a row of applications that stays in view under the grid while it scrolls (CenRep E7015A01 key 28: 0 off, 1 the pinned ones, 2 the most used, 3 the last
	// opened). An application is pinned, and taken out again, from its sheet in edit mode; pinned.txt in the private directory has their UIDs in their order
	enum TRowShows { ERowOff, ERowPinned, ERowUsed, ERowOpened, ERowKinds };
	TBool RowOn() const { return iRowShows != ERowOff && iPage == EPageApps && !iSearching && !iEditApps; }
	TInt Low() const { return iBottomH + (RowOn() ? iCellH + Sc(8) : 0); }		// what the page keeps free at the bottom
	void ReadRow()
		{
		TInt v = 0;
		CRepository* r = NULL;
		TRAPD(e, r = CRepository::NewL(TUid::Uid(0xE7015A01)));
		if (e == KErrNone && r && r->Get(28, v) != KErrNone)
			v = 0;
		delete r;
		if (v < ERowOff || v >= ERowKinds)
			v = ERowOff;
		if (v == iRowShows)
			return;
		iRowShows = v;
		iPgOk[EPageApps] = EFalse;
		RDebug::Printf("PH: [etesianhome] row of applications: %d", iRowShows);
		}
	void MakeRow()
		{
		iRowApps.Reset();
		if (iRowShows == ERowPinned)
			{
			for (TInt k = 0; k < iPinned.Count() && iRowApps.Count() < iCols; k++)
				for (TInt i = 0; i < iApps.Count(); i++)
					if (!iApps[i]->iIsFolder && iApps[i]->iUid == iPinned[k])
						iRowApps.Append(iApps[i]);
			}
		else if (iRowShows != ERowOff)
			for (TInt i = 0; i < iApps.Count(); i++)
				{
				CEtApp* const a = iApps[i];
				const TInt mine = iRowShows == ERowUsed ? a->iUsed : a->iOpened;
				if (a->iIsFolder || !mine)
					continue;
				TInt at = iRowApps.Count();
				while (at > 0 && (iRowShows == ERowUsed ? iRowApps[at - 1]->iUsed : iRowApps[at - 1]->iOpened) < mine)
					at--;
				iRowApps.Insert(a, at);
				if (iRowApps.Count() > iCols)
					iRowApps.Remove(iRowApps.Count() - 1);
				}
		}
	void LoadPinned()
		{
		iPinned.Reset();
		RFs fs;
		if (fs.Connect() != KErrNone)
			return;
		fs.SetSessionToPrivate(EDriveC);
		RFile f;
		if (f.Open(fs, _L("pinned.txt"), EFileRead) == KErrNone)
			{
			TBuf8<EMostPinned * 10> b;
			f.Read(b);
			TLex8 lex(b);
			TUint32 uid = 0;
			for (lex.SkipSpace(); iPinned.Count() < EMostPinned && lex.Val(uid, EHex) == KErrNone; lex.SkipSpace())
				if (iPinned.Find(TUid::Uid(uid)) < 0)
					iPinned.Append(TUid::Uid(uid));
			f.Close();
			}
		fs.Close();
		}
	void Pin(TUid aUid)
		{
		const TInt at = iPinned.Find(aUid);
		if (at >= 0)
			iPinned.Remove(at);
		else
			{
			if (iPinned.Count() >= EMostPinned)
				return;
			iPinned.Append(aUid);
			}
		TBuf8<EMostPinned * 10> b;
		for (TInt i = 0; i < iPinned.Count(); i++)
			b.AppendFormat(_L8("%08x\n"), iPinned[i].iUid);
		RFs fs;
		if (fs.Connect() != KErrNone)
			return;
		fs.CreatePrivatePath(EDriveC);
		fs.SetSessionToPrivate(EDriveC);
		RFile f;
		TInt r = f.Replace(fs, _L("pinned.txt"), EFileWrite);
		if (r == KErrNone)
			{
			r = f.Write(b);
			f.Close();
			}
		fs.Close();
		RDebug::Printf("PH: [etesianhome] %d applications pinned (%d)", iPinned.Count(), r);
		}
	TRect HintRect() const { return TRect(0, iH - Low(), iW, iH - iBottomH); }
	void DrawAppsRow(CBitmapContext& gc) const
		{
		if (!RowOn())
			return;
		const TRect all(HintRect());
		gc.SetPenStyle(CGraphicsContext::ENullPen);
		gc.SetBrushStyle(CGraphicsContext::ESolidBrush);
		gc.SetBrushColor(Rgb(KColBg));
		gc.DrawRect(all);
		gc.SetBrushColor(Rgb(KColRim));
		gc.DrawRect(TRect(iMargin, all.iTl.iY, iW - iMargin, all.iTl.iY + Max(1, Sc(1))));
		gc.SetBrushStyle(CGraphicsContext::ENullBrush);
		if (!iRowApps.Count())
			{
			gc.UseFont(iF[EFBody]);
			gc.SetPenStyle(CGraphicsContext::ESolidPen);
			gc.SetPenColor(Rgb(KColFg2));
			gc.DrawText(iRowShows == ERowPinned ? _L("Tap to pin applications here") : _L("Applications you open come here"), all, Baseline(iF[EFBody], all), CGraphicsContext::ECenter);
			gc.DiscardFont();
			gc.SetPenStyle(CGraphicsContext::ENullPen);
			return;
			}
		for (TInt i = 0; i < iRowApps.Count(); i++)
			DrawCell(gc, RowStart() + i);
		gc.DiscardFont();
		}

	// ---- badges: what is new, on the icon of the application that shows it (CenRep E7015A01 key 27: 0 off, 1 a dot, 2 the number). Counted by the rules of
	// the Events page: what was read or put away there is gone here too, and the calendar has none. A folder shows its applications' together
	enum TBadges { EBadgesOff, EBadgesDot, EBadgesNumber };
	void ReadBadges()
		{
		TInt v = 0;
		CRepository* r = NULL;
		TRAPD(e, r = CRepository::NewL(TUid::Uid(0xE7015A01)));
		if (e == KErrNone && r && r->Get(27, v) != KErrNone)
			v = 0;
		delete r;
		if (v < EBadgesOff || v > EBadgesNumber)
			v = EBadgesOff;
		if (v == iBadges)
			return;
		iBadges = v;
		iPgOk[EPageApps] = EFalse;
		RDebug::Printf("PH: [etesianhome] badges: %d", iBadges);
		}
	TInt NewsOf(const CEtApp& aApp) const
		{
		if (aApp.iIsFolder)
			{
			TInt n = 0;
			for (TInt i = 0; i < iApps.Count(); i++)
				if (!iApps[i]->iIsFolder && iApps[i]->iFolder == aApp.iUid.iUid)
					n += NewsOf(*iApps[i]);
			return n;
			}
		if (aApp.iUid == KLogsAppUid)
			return iEv->Count(CEtEvent::EMissed);
		if (aApp.iUid == KEtesianMessagesUid)
			return iEv->Texts();
		if (aApp.iUid == KMessagesAppUid)			// everything, or what the shell's own Messages does not know
			return iEv->Count(CEtEvent::EMessage) + iEv->Count(CEtEvent::EMail) - (FindApp(KEtesianMessagesUid) ? iEv->Texts() : 0);
		return 0;
		}
	// white on the accent colour at the icon's top right corner, with a black rim that keeps it apart from a light icon
	void DrawBadge(CBitmapContext& gc, const CEtApp& aApp, const TRect& aIcon) const
		{
		const TInt n = iBadges ? NewsOf(aApp) : 0;
		if (n <= 0)
			return;
		TBuf<8> text;
		if (iBadges == EBadgesNumber)
			{
			text.Num(Min(n, (TInt)CEtEvents::KFull));
			if (n >= CEtEvents::KFull)
				text.Append('+');
			}
		const CFont* const f = iF[EFXsB];
		const TInt u = iUnit * 256 / 320, rim = Max(1, Dp(u, 3) / 2), h = Dp(u, text.Length() ? 22 : 14);
		const TInt w = text.Length() ? Max(h, f->TextWidthInPixels(text) + 2 * Dp(u, 6)) : h, out = text.Length() ? Sc(4) : -Dp(u, 2);
		const TRect box(TPoint(aIcon.iBr.iX + out - w, aIcon.iTl.iY - out), TSize(w, h));
		TRect in(box);
		in.Shrink(rim, rim);
		iShapes->Ends(gc, box, h / 2, 0, Rgb(KColBg));
		iShapes->Ends(gc, in, in.Height() / 2, 0, Rgb(KColAccent));
		if (!text.Length())
			return;
		gc.UseFont(f);
		gc.SetBrushStyle(CGraphicsContext::ENullBrush);
		gc.SetPenStyle(CGraphicsContext::ESolidPen);
		gc.SetPenColor(Rgb(KColFg));
		gc.DrawText(text, box, Baseline(f, box), CGraphicsContext::ECenter);
		gc.SetPenStyle(CGraphicsContext::ENullPen);
		}
	static TInt Dp(TInt aUnit, TInt aDp) { return (aDp * aUnit + 128) / 256; }

	// ---- Widgets: a page more, where the settings of the shell have it on (CenRep E7015A01 key 24)
	void ReadPages()
		{
		TInt on = 0;
		CRepository* r = NULL;
		TRAPD(e, r = CRepository::NewL(TUid::Uid(0xE7015A01)));
		if (e == KErrNone && r && r->Get(24, on) != KErrNone)
			on = 0;
		delete r;
		const TInt pages = on ? EPageCount : EPageWidgets;
		if (pages == iPages)
			return;
		if (iAnimTimer)
			FinishAnimNow();
		iPages = pages;
		FreeStrip();
		RDebug::Printf("PH: [etesianhome] %d pages", iPages);
		if (iPage >= iPages)
			SetPage(EPageApps);
		}
	void RefreshWidgets()
		{
		RefreshEvents();
		if (iWidgets->Has(CEtWidgets::EMusic))
			iMusic->Check(iCoeEnv->WsSession());
		if (iWidgets->Has(CEtWidgets::EMostUsed))
			FindMost();
		if (iWidgets->Has(CEtWidgets::ESwitches))
			iMenu->Ready(iUnit * 256 / 320);
		}
	void DrawWidgets(CBitmapContext& gc) const
		{
		iWidgets->Draw(gc, iScroll, PaintTop(), PaintBottom(), iEditWi, iDragWi, iDragPos - iDownPos);
		if (iWidgets->Count() || iEditWi)
			return;
		const TRect r(0, iStatusH, iW, AddRect().iTl.iY - Sc(12));
		gc.UseFont(iF[EFBody]);
		gc.SetBrushStyle(CGraphicsContext::ENullBrush);
		gc.SetPenStyle(CGraphicsContext::ESolidPen);
		gc.SetPenColor(Rgb(KColFg2));
		gc.DrawText(_L("No widgets"), r, r.Height() - iF[EFBody]->DescentInPixels(), CGraphicsContext::ECenter);
		gc.DiscardFont();
		gc.SetPenStyle(CGraphicsContext::ENullPen);
		DrawLitButton(gc, AddRect(), _L("Add widget"));
		}
	TRect AddRect() const { return TRect(TPoint((iW - iBtnW) / 2, iStatusH + (iH - iStatusH) / 2), TSize(iBtnW, iBtnH)); }
	void WidgetsTap(const TPoint& aP)
		{
		const TPoint p(aP.iX, aP.iY + iScroll);
		if (iEditWi)
			{
			TInt hit = iWidgets->CrossAt(p);
			if (DoneRect().Contains(aP))
				{
				iEditWi = EFalse;
				iWidgets->Pick(CEtWidgets::KNone);
				iScroll = Min(iScroll, MaxScroll());
				}
			else if (CloseAllRect().Contains(aP) && iWidgets->Count() < CEtWidgets::EKinds)
				ShowAddSheet();
			else if (hit >= 0)
				{
				iWidgets->Remove(hit);
				iScroll = Min(iScroll, MaxScroll());
				}
			else if ((hit = iWidgets->At(p)) >= 0 && hit != iWidgets->Picked())
				iWidgets->Pick(hit);			// the handles; a second touch shows the sizes as a list
			else if (hit >= 0)
				{
				iWidgetAsked = hit;
				iSheet->Begin(ESheetSize, CEtWidgets::Name(iWidgets->Kind(hit)), iWidgets->SizeOf(hit));
				for (TInt i = 0; CEtWidgets::Size(iWidgets->Kind(hit), i).iWidth; i++)
					{
					const TSize n(CEtWidgets::Size(iWidgets->Kind(hit), i));
					TBuf<16> row;
					row.Format(_L("%d \x00D7 %d"), n.iWidth, n.iHeight);
					iSheet->Row(row);
					}
				iSheet->Show(TRect(0, iStatusH, iW, iH), iUnit * 256 / 320, *iF[EFSum], *iF[EFTitle]);
				}
			DrawNow();
			return;
			}
		if (!iWidgets->Count() && AddRect().Contains(aP))
			{
			ShowAddSheet();
			DrawNow();
			}
		else if (iWidgets->At(p) >= 0)
			{
			iWidgets->Tap(p);
			DrawNow();
			}
		else
			EmptyTap(aP);
		}
	void ShowAddSheet()
		{
		iSheet->Begin(ESheetWidget, _L("Add widget"));
		TInt n = 0;
		for (TInt k = 0; k < CEtWidgets::EKinds; k++)
			if (!iWidgets->Has(k))
				{
				iKindAsked[n++] = k;
				iSheet->Row(CEtWidgets::Name(k));
				}
		iSheet->Show(TRect(0, iStatusH, iW, iH), iUnit * 256 / 320, *iF[EFSum], *iF[EFTitle]);
		}
	// the applications that were started most often; the grid's first ones where there are not enough of them
	void FindMost()
		{
		for (TInt i = 0; i < EMost; i++)
			iMost[i] = KNullUid;
		iMostCount = 0;
		for (TInt pass = 0; pass < 2; pass++)
			while (iMostCount < EMost)
				{
				const CEtApp* best = NULL;
				for (TInt i = 0; i < iApps.Count(); i++)
					{
					const CEtApp* const a = iApps[i];
					TBool in = a->iIsFolder || (!pass && !a->iUsed);
					for (TInt k = 0; k < iMostCount && !in; k++)
						in = iMost[k] == a->iUid;
					if (!in && (!best || (!pass && a->iUsed > best->iUsed)))
						best = a;
					}
				if (!best)
					break;
				iMost[iMostCount++] = best->iUid;
				}
		}
	void FreeMost()
		{
		for (TInt i = 0; i < EMost; i++)
			{
			delete iMostBmp[i];
			delete iMostMask[i];
			iMostBmp[i] = iMostMask[i] = NULL;
			iMostOf[i] = KNullUid;
			}
		}
	void MostPictureL(TInt aI, const CEtApp& aApp, const TSize& aSize)
		{
		delete iMostBmp[aI];
		delete iMostMask[aI];
		iMostBmp[aI] = iMostMask[aI] = NULL;
		iMostOf[aI] = aApp.iUid;
		const TSize full(aApp.iBmp->SizeInPixels());
		// as large as the grid shows it: the empty rim of the picture is cut off
		const TInt rim = (full.iWidth - full.iWidth * 100 / Max(100, aApp.iScalePct)) / 2;
		TRect part(TPoint(0, 0), full);
		part.Shrink(rim, rim);
		iMostBmp[aI] = EtScale::NewL(*aApp.iBmp, part, aSize);
		CFbsBitmap* const wide = EtScale::NewL(*aApp.iMask, part, aSize);
		CleanupStack::PushL(wide);
		iMostMask[aI] = EtScale::CopyL(*wide, TRect(TPoint(0, 0), aSize), EGray256);
		CleanupStack::PopAndDestroy(wide);
		}
	TInt WidgetApps(TInt aWanted) const { return Min(aWanted, iMostCount); }
	TPtrC WidgetAppName(TInt aI) const
		{
		const CEtApp* const a = FindApp(iMost[aI]);
		return a ? TPtrC(*a->iCaption) : TPtrC();
		}
	void WidgetAppIcon(CBitmapContext& aGc, TInt aI, const TRect& aR) const
		{
		const CEtApp* const a = FindApp(iMost[aI]);
		if (!a)
			return;
		if (a->iBmp && a->iMask)
			{
			if (iMostOf[aI] != a->iUid || !iMostMask[aI] || iMostMask[aI]->SizeInPixels() != aR.Size())
				{
				TRAP_IGNORE(const_cast<CEtHomeContainer*>(this)->MostPictureL(aI, *a, aR.Size()));
				}
			if (iMostBmp[aI] && iMostMask[aI])
				{
				aGc.SetBrushStyle(CGraphicsContext::ENullBrush);
				aGc.BitBltMasked(aR.iTl, iMostBmp[aI], TRect(TPoint(0, 0), aR.Size()), iMostMask[aI], ETrue);
				return;
				}
			}
		DrawIcon(aGc, *a, aR, 100);
		}
	void WidgetCross(CBitmapContext& aGc, const TRect& aR) const { DrawCross(aGc, aR, iWxBmp, iWxMask, Sc(2)); }
	TInt WidgetSwitches() const { return iMenu->Switches(); }
	void WidgetSwitch(CBitmapContext& aGc, TInt aI, const TRect& aR, const CFont& aFont) const { iMenu->DrawSwitch(aGc, aI, aR, aFont); }
	CFont* WidgetFont(TInt aPx, TBool aBold) { return MakeFont(KFiraRegular, aPx, aBold); }
	void WidgetFontEnd(CFont* aFont) { iCoeEnv->ScreenDevice()->ReleaseFont(aFont); }
	void WidgetOpen(TInt aKind, TInt aPart)
		{
		switch (aKind)
			{
			case CEtWidgets::ESwitches: iMenu->TapSwitch(aPart); break;
			case CEtWidgets::EFeeds:
				if (aPart >= 0 && iEv->Feed(aPart))
					EventsOpen(CEtEvent::EFeed, iEv->Feed(aPart)->iId);
				else
					LaunchUid(KEtesianFeedsUid);
				break;
			case CEtWidgets::EFlip:
			case CEtWidgets::ELcd:
			case CEtWidgets::EWords:
			case CEtWidgets::EClock:
			case CEtWidgets::EHands: LaunchUid(KEtesianClockUid); break;
			case CEtWidgets::ECalendar: LaunchUid(KEtesianCalendarUid); break;
			case CEtWidgets::EMusic: LaunchUid(KMusicPlayerUid); break;
			case CEtWidgets::EMostUsed: LaunchUid(iMost[aPart]); break;
			case CEtWidgets::EWeather:		// the place is asked on the Events page
				SetPage(EPageEvents);
				TRAP_IGNORE(AskPlaceL());
				break;
			default: break;
			}
		}

	void Launch(TInt aIndex)
		{
		const CEtApp* const a = AppAt(aIndex);
		if (!a)
			return;
		if (!a->iIsFolder)
			{
			// where the ring runs: the tile in this cell
			const TRect c(CellRect(aIndex));
			iRingAt = TPoint((c.iTl.iX + c.iBr.iX - iTile) / 2, c.iTl.iY + Sc(4));
			iRing = TRect(iRingAt, TSize(iTile, iTile));
			iRing.Grow(Sc(1), Sc(1));
			iRing.Intersection(Band());
			iRingSince = User::NTickCount();
			LaunchUid(a->iUid);
			return;
			}
		Unfold(iOpen == a->iUid.iUid ? 0 : a->iUid.iUid, iSel);
		}
	// aTell: what the program is to show (CEtView::AskedL)
	void LaunchUid(TUid uid, const TDesC8& aTell = TPtrC8())
		{
		Used(uid);
		// already running: bring its task to the front; else start it
		TApaTaskList tl(iEikonEnv->WsSession());
		TApaTask task = tl.FindApp(uid);
		if (task.Exists())
			{
			if (aTell.Length())
				task.SendMessage(uid, aTell);
			if (!iStatusAct || !iStatusAct->BringIn(task.WgId()))
				task.BringToForeground();
			RDebug::Printf("PH: [etesianhome] foreground %08x", uid.iUid);
			return;
			}
		TApaAppInfo info;
		TInt r = iLs.GetAppInfo(info, uid);
		if (r == KErrNone)
			{
			CApaCommandLine* cmd = CApaCommandLine::NewLC();
			cmd->SetExecutableNameL(info.iFullName);
			cmd->SetCommandL(EApaCommandRun);
			if (aTell.Length())
				cmd->SetTailEndL(aTell);
			r = iLs.StartApp(*cmd);
			CleanupStack::PopAndDestroy(cmd);
			}
		RDebug::Printf("PH: [etesianhome] launch %08x r=%d", uid.iUid, r);
		if (r == KErrNone && iStatusAct && iShown)
			iStatusAct->Await(uid);
		}

	// ---- drawing
	TInt Baseline(const CFont* aFont, const TRect& aR) const { return (aR.Height() + aFont->AscentInPixels() - aFont->DescentInPixels()) / 2; }
	// a caption wider than its box is cut
	void Fit(TDes& aText, const CFont* aFont, TInt aWidth) const
		{
		if (aFont->TextWidthInPixels(aText) <= aWidth)
			return;
		// cut and end with an ellipsis (U+2026), never a bare cut
		while (aText.Length() > 1 && aFont->TextWidthInPixels(aText) + aFont->CharWidthInPixels(0x2026) > aWidth)
			{
			aText.SetLength(aText.Length() - 1);
			aText.Trim();
			}
		if (aText.Length() < aText.MaxLength())
			aText.Append(TChar(0x2026));
		}
	// a squircle outline (n = 2.8): the selection highlight; guide 20: never a rounded rectangle for these
	void DrawSquircleRing(CBitmapContext& gc, const TRect& aR) const
		{
		iShapes->Squircle(gc, aR, Sc(2), Rgb(KColAccent));
		}
	// the battery (a rounded body, 7 levels), the signal bars with the kind of network, and the small signs, right to left from aRight to aLeft
	void DrawIndicators(CBitmapContext& gc, TInt aLeft, TInt aRight) const
		{
		const TInt bh = Sc(9), bw = Sc(18), cy = iStatusH / 2;
		gc.SetPenStyle(CGraphicsContext::ENullPen);
		gc.SetBrushStyle(CGraphicsContext::ESolidBrush);
		if (iBatt >= 0)
			{
			const TRect body(aRight - bw, cy - bh / 2, aRight, cy + bh / 2);
			iShapes->Fill(gc, body, Sc(2), Rgb(0x505050));
			gc.SetBrushStyle(CGraphicsContext::ESolidBrush);
			gc.SetBrushColor(Rgb(iBatt <= 1 && !iCharging ? 0xDA201E : (iCharging ? 0x62B700 : KColFg)));
			const TInt fill = (bw - Sc(4)) * (iBatt + 1) / 8;
			gc.DrawRect(TRect(body.iTl.iX + Sc(2), body.iTl.iY + Sc(2), body.iTl.iX + Sc(2) + fill, body.iBr.iY - Sc(2)));
			gc.SetBrushColor(Rgb(0x505050));
			gc.DrawRect(TRect(body.iBr.iX, cy - Sc(2), body.iBr.iX + Sc(2), cy + Sc(2)));
			aRight -= bw + Sc(10);
			}
		if (iBars >= 0)
			{
			const TInt lit = iBars > 7 ? 5 : (iBars * 5 + 6) / 7;
			const TInt step = Sc(4), w = Sc(3);
			for (TInt i = 0; i < 5; i++)
				{
				const TInt h = Sc(3) + i * Sc(2);
				const TInt x = aRight - (5 - i) * step;
				gc.SetBrushColor(i < lit ? Rgb(KColFg) : Rgb(0x505050));
				gc.DrawRect(TRect(x, cy + Sc(5) - h, x + w, cy + Sc(5)));
				}
			const TPtrC kind(NetworkKind(iAct));
			if (kind.Length())
				{
				const CFont* const f = iF[EFLabel];
				gc.UseFont(f);
				gc.SetBrushStyle(CGraphicsContext::ENullBrush);
				gc.SetPenStyle(CGraphicsContext::ESolidPen);
				gc.SetPenColor(Rgb(KColFg2));
				const TInt x = aRight - 5 * step - Sc(4);
				gc.DrawText(kind, TRect(x - f->TextWidthInPixels(kind) - 1, 0, x, iStatusH), (iStatusH + f->AscentInPixels() - f->DescentInPixels()) / 2, CGraphicsContext::ERight);
				gc.DiscardFont();
				gc.SetPenStyle(CGraphicsContext::ENullPen);
				aRight = x - f->TextWidthInPixels(kind);
				}
			else
				aRight -= 5 * step;
			aRight -= Sc(6);
			}
		if (iSigns)
			iSigns->Draw(gc, aLeft, aRight, cy, Sc(13), Sc(5));
		}
	// the status menu (a tap on the status bar, guide 20-phone): etstatus.h
	void SetStatusActions(MEtStatusActions* aAct) { iStatusAct = aAct; }
	void MenuLock()
		{
		if (iStatusAct)
			iStatusAct->StatusLock();
		}
	void MenuSettings() { LaunchUid(0x100058ecu); }
	void MenuFaces(const CFont** aFaces) const
		{
		aFaces[CEtStatusMenu::EName] = iF[EFTitle];
		aFaces[CEtStatusMenu::EState] = iF[EFSum];
		aFaces[CEtStatusMenu::ELabel] = iF[EFXsB];
		aFaces[CEtStatusMenu::EButton] = iF[EFBtn];
		}
	void MoveSheet()
		{
		if (iSheet)
			iSheet->Move(TRect(0, iStatusH, iW, iH), iUnit * 256 / 320, *iF[EFSum], *iF[EFTitle]);
		TRAP_IGNORE(LayFieldL());
		}
	CEtMusic* Music() const { return iMusic; }
	CEtWeather* Weather() const { return iWeather; }
	static TInt MusicChanged(TAny* aSelf)
		{
		CEtHomeContainer* const self = static_cast<CEtHomeContainer*>(aSelf);
		if (self->iMenu && self->iMenu->Visible())
			{
			self->MoveMenu();
			self->DrawNow();
			}
		else if (self->iPage == EPageWidgets && self->iWidgets && self->iWidgets->Has(CEtWidgets::EMusic))
			self->DrawNow();
		if (self->iStatusAct)
			self->iStatusAct->MusicChanged();
		return 0;
		}
	void MoveMenu()
		{
		const CFont* faces[CEtStatusMenu::EFaces];
		MenuFaces(faces);
		iMenu->Move(TRect(0, iStatusH, iW, iH), iUnit * 256 / 320, faces);
		}
	void ShowMenu()
		{
		const CFont* faces[CEtStatusMenu::EFaces];
		MenuFaces(faces);
		ReadBattery();
		iEdit = iEditApps = iEditEv = iEditWi = EFalse;		// the menu covers the page: its Done button would stay on top
		iDragApp = -1;
		iMusic->Check(iCoeEnv->WsSession());
		iMenu->Show(TRect(0, iStatusH, iW, iH), iUnit * 256 / 320, faces, iBatt, iCharging);
		FieldFocus();
		}
	void LaunchUid(TUint32 aUid)
		{
		for (TInt i = 0; i < iApps.Count(); i++)
			if (iApps[i]->iUid.iUid == (TInt)aUid)
				{
				LaunchUid(iApps[i]->iUid);
				return;
				}
		}
	// an application with its name, the ring when it is chosen, its badge. Leaves the name's font in the context
	void DrawCell(CBitmapContext& gc, TInt aAt) const
		{
		const CEtApp* const a = AppAt(aAt);
		if (!a)
			return;
		const TRect cell = CellRect(aAt);
		const TPoint tp(cell.iTl.iX + (iCellW - iTile) / 2, cell.iTl.iY + Sc(4));
		gc.SetBrushStyle(CGraphicsContext::ENullBrush);
		DrawEntry(gc, *a, TRect(tp, TSize(iTile, iTile)));
		if (aAt == iSel)
			DrawSquircleRing(gc, TRect(tp.iX - 3, tp.iY - 3, tp.iX + iTile + 3, tp.iY + iTile + 3));
		gc.UseFont(iF[EFLabel]);
		gc.SetPenStyle(CGraphicsContext::ESolidPen);
		gc.SetPenColor(Rgb(KColFg));
		TBuf<32> cap(a->iCaption->Left(32));
		Fit(cap, iF[EFLabel], iCellW - 6);
		const TRect lr(cell.iTl.iX + 2, tp.iY + iTile + Sc(4), cell.iBr.iX - 2, tp.iY + iTile + Sc(4) + iLabelH);
		gc.DrawText(cap, lr, Baseline(iF[EFLabel], lr), CGraphicsContext::ECenter);
		gc.SetPenStyle(CGraphicsContext::ENullPen);
		if (iBadges && !iEditApps)
			{
			DrawBadge(gc, *a, TRect(tp, TSize(iTile, iTile)));
			gc.UseFont(iF[EFLabel]);
			}
		}
	void DrawApps(CBitmapContext& gc) const
		{
		DrawFolderPanel(gc);
		const TInt over = iEditApps && iDragApp >= 0 && AppAt(iDragApp) && !AppAt(iDragApp)->iIsFolder ? HitTest(iDragPos) : -1;
		gc.UseFont(iF[EFLabel]);
		for (TInt i = 0; i < iGrid.Count() + iMembers.Count(); i++)
			{
			const TRect cell = CellRect(i);
			if (cell.iBr.iY <= PaintTop() || cell.iTl.iY >= PaintBottom())
				continue;
			const TPoint tp(cell.iTl.iX + (iCellW - iTile) / 2, cell.iTl.iY + Sc(4));
			gc.SetBrushStyle(CGraphicsContext::ENullBrush);
			const CEtApp* a = AppAt(i);
			if (iEditApps && i == iDragApp)
				{
				gc.BitBltMasked(tp, &iTileBmp, TRect(TPoint(0, 0), TSize(iTile, iTile)), &iMaskBmp, ETrue);
				continue;		// drawn under the finger below
				}
			DrawEntry(gc, *a, TRect(tp, TSize(iTile, iTile)));
			if (i == over && a->iIsFolder)		// let go, it goes in here
				iShapes->Squircle(gc, TRect(tp.iX - Sc(4), tp.iY - Sc(4), tp.iX + iTile + Sc(4), tp.iY + iTile + Sc(4)), Sc(3), TRgb(0xFF, 0xFF, 0xFF));
			else if (iEditApps)
				DrawSquircleRing(gc, TRect(tp.iX - 2, tp.iY - 2, tp.iX + iTile + 2, tp.iY + iTile + 2));
			if (i == iSel)
				DrawSquircleRing(gc, TRect(tp.iX - 3, tp.iY - 3, tp.iX + iTile + 3, tp.iY + iTile + 3));
			gc.SetPenStyle(CGraphicsContext::ESolidPen);
			gc.SetPenColor(Rgb(KColFg));
			TBuf<32> cap(a->iCaption->Left(32));
			Fit(cap, iF[EFLabel], iCellW - 6);
			const TRect lr(cell.iTl.iX + 2, tp.iY + iTile + Sc(4), cell.iBr.iX - 2, tp.iY + iTile + Sc(4) + iLabelH);
			gc.DrawText(cap, lr, Baseline(iF[EFLabel], lr), CGraphicsContext::ECenter);
			gc.SetPenStyle(CGraphicsContext::ENullPen);
			if (iBadges && !iEditApps)
				{
				DrawBadge(gc, *a, TRect(tp, TSize(iTile, iTile)));
				gc.UseFont(iF[EFLabel]);
				}
			}
		gc.DiscardFont();
		if (iEditApps && AppAt(iDragApp))
			{
			const TRect box(iDragPos.iX - iTile / 2, iDragPos.iY - iTile / 2, iDragPos.iX + iTile / 2, iDragPos.iY + iTile / 2);
			gc.SetBrushStyle(CGraphicsContext::ENullBrush);
			DrawEntry(gc, *AppAt(iDragApp), box);
			DrawSquircleRing(gc, box);
			}
		if (!iRollStrip)
			DrawAppsRow(gc);
		}
	// the app's icon centred in aBox, taking aPercent of its width
	void DrawIcon(CBitmapContext& gc, const CEtApp& aApp, const TRect& aBox, TInt aPercent) const
		{
		const TInt g = aBox.Width() * aPercent / 100 * aApp.iScalePct / 100;
		const TRect dst(TPoint(aBox.iTl.iX + (aBox.Width() - g) / 2, aBox.iTl.iY + (aBox.Height() - g) / 2), TSize(g, g));
		if (aApp.iBmp)
			{
			const TSize sz = aApp.iBmp->SizeInPixels();
			if (aApp.iMask)
				gc.DrawBitmapMasked(dst, aApp.iBmp, TRect(TPoint(0, 0), sz), aApp.iMask, ETrue);
			else
				gc.DrawBitmap(dst, aApp.iBmp);
			}
		else if (aApp.iIcon && aApp.iIcon->Mask())
			gc.DrawBitmapMasked(dst, aApp.iIcon, TRect(TPoint(0, 0), aApp.iIcon->SizeInPixels()), aApp.iIcon->Mask(), ETrue);
		}
	// the bar under the edit keys: #141414 to black, a lighter line on top
	void EditBar(CBitmapContext& gc, const TRect& aR) const
		{
		gc.SetPenStyle(CGraphicsContext::ENullPen);
		gc.SetBrushStyle(CGraphicsContext::ESolidBrush);
		const TInt h = aR.Height(), line = Max(1, Sc(1));
		for (TInt y = 0; y < h; y++)
			{
			const TInt g = 0x14 * (h - y) / h;
			gc.SetBrushColor(y < line ? Rgb(0x2A2A2A) : TRgb(g, g, g));
			gc.DrawRect(TRect(aR.iTl.iX, aR.iTl.iY + y, aR.iBr.iX, aR.iTl.iY + y + 1));
			}
		}
	void DrawLitButton(CBitmapContext& gc, const TRect& aR, const TDesC& aText) const
		{
		gc.SetBrushStyle(CGraphicsContext::ENullBrush);
		// a picture for each of the widths: a wider one would lose its right end
		const TInt n = aR.Width() == iBtnW ? 0 : 1;
		const TBool down = iFinger && aR.Contains(iFingerAt);
		gc.BitBltMasked(aR.iTl, &iBtnBmp[n][down ? 1 : 0], TRect(TPoint(0, 0), aR.Size()), &iBtnMask[n], ETrue);
		gc.UseFont(iF[EFBtn]);
		gc.SetPenStyle(CGraphicsContext::ESolidPen);
		gc.SetPenColor(Rgb(down ? 0x8C8C8C : KColFg));
		gc.DrawText(aText, aR, Baseline(iF[EFBtn], aR), CGraphicsContext::ECenter);
		gc.DiscardFont();
		gc.SetPenStyle(CGraphicsContext::ENullPen);
		}
	// the card of the application that is about to come in: smaller and smaller, then nothing
	void DrawSinking(CBitmapContext& gc, const CEtCard& aCard, const TRect& aCell) const
		{
		const TInt w = aCell.Width() * iSink / 1024, h = aCell.Height() * iSink / 1024;
		if (w < 4 || h < 4)
			return;
		const TRect c(TPoint((aCell.iTl.iX + aCell.iBr.iX - w) / 2, (aCell.iTl.iY + aCell.iBr.iY - h) / 2), TSize(w, h));
		gc.SetPenStyle(CGraphicsContext::ENullPen);
		gc.SetBrushStyle(CGraphicsContext::ESolidBrush);
		gc.SetBrushColor(Rgb(KColCard));
		gc.DrawRect(c);
		gc.SetBrushStyle(CGraphicsContext::ENullBrush);
		const TInt edge = Sc(6) * iSink / 1024;
		const TRect pv(c.iTl + TPoint(edge, edge), TSize(Max(1, iPrevW * iSink / 1024), Max(1, iPrevH * iSink / 1024)));
		const CEtThumb* const th = ThumbFor(aCard.iWgId);
		if (th)
			gc.DrawBitmap(pv, th->iBmp);
		else if (aCard.iApp)
			DrawIcon(gc, *aCard.iApp, pv, 45);
		}
	// the ring of a program that starts: an arc of 30 % of the icon's squircle, 3 dp wide, once around in 1.1 s
	void DrawRing(CBitmapContext& gc) const
		{
		if (!iRingOn)
			return;
		const TInt pen = Max(2, Sc(3)), side = iTile - pen;
		const TPoint mid(iRingAt + TPoint(iTile / 2, iTile / 2));
		const TReal start = (TReal)((User::NTickCount() - iRingSince) % 1100) / 1100;
		const TInt dots = Max(8, side * 11 / 10 * 2 / Max(2, pen));
		for (TInt i = 0; i <= dots; i++)
			{
			TReal x, y;
			RingPoint(start + 0.3 * i / dots, x, y);
			const TPoint p(mid.iX + (TInt)(x * side / 2 + (x < 0 ? -0.5 : 0.5)), mid.iY + (TInt)(y * side / 2 + (y < 0 ? -0.5 : 0.5)));
			iShapes->Fill(gc, TRect(p - TPoint(pen / 2, pen / 2), TSize(pen, pen)), pen / 2, KRgbWhite);
			}
		}
	// a place on the squircle |x|^2.8 + |y|^2.8 = 1, aAround 0 .. 1 clockwise from the top in even steps
	void RingPoint(TReal aAround, TReal& aX, TReal& aY) const
		{
		aAround -= (TInt)aAround;
		if (!iRingMade)
			{
			TReal all = 0, px = 0, py = -1;
			for (TInt i = 0; i <= KRingSteps; i++)
				{
				TReal s, c;
				Math::Sin(s, 2 * KPi * i / KRingSteps);
				Math::Cos(c, 2 * KPi * i / KRingSteps);
				TReal a = 0, b = 0;
				if (Abs(s) > 1e-6)
					Math::Pow(a, Abs(s), 2 / 2.8);
				if (Abs(c) > 1e-6)
					Math::Pow(b, Abs(c), 2 / 2.8);
				const TReal x = s < 0 ? -a : a, y = c < 0 ? b : -b;
				TReal d;
				Math::Sqrt(d, (x - px) * (x - px) + (y - py) * (y - py));
				all += d;
				iRingX[i] = (TReal32)x;
				iRingY[i] = (TReal32)y;
				iRingFar[i] = (TReal32)all;
				px = x;
				py = y;
				}
			iRingMade = ETrue;
			}
		const TReal far = aAround * iRingFar[KRingSteps];
		TInt i = 1;
		while (i < KRingSteps && iRingFar[i] < far)
			i++;
		const TReal step = iRingFar[i] - iRingFar[i - 1], f = step > 0 ? (far - iRingFar[i - 1]) / step : 0;
		aX = iRingX[i - 1] + (iRingX[i] - iRingX[i - 1]) * f;
		aY = iRingY[i - 1] + (iRingY[i] - iRingY[i - 1]) * f;
		}
	// ---- behind an application that comes or goes (etmove.h): the page from a distance, 0.9 to 1 of its size and 25 to 100 % of its light
	void Behind(TInt aShare, const TRect& aSeen)
		{
		if (!iBehind)
			{
			iBehind = ETrue;
			iRingOn = EFalse;
			TRAPD(e, MakeFarL());
			if (e != KErrNone)
				{
				RDebug::Printf("PH: [etesianhome] no memory for the page behind the application: %d", e);
				FreeFar();
				}
			}
		TRect r(aSeen);
		r.Intersection(Rect());
		if (r.IsEmpty())
			return;
		if (iFar)
			{
			iNearAt = !iNearAt;
			FarAway(*iNear[iNearAt], r, aShare);
			}
		ActivateGc();
		Window().Invalidate(r);
		Window().BeginRedraw(r);
		Draw(r);
		Window().EndRedraw();
		DeactivateGc();
		}
	void BehindEnd()
		{
		iBehind = EFalse;
		FreeFar();
		if (iSinkWg)
			{
			iSinkWg = 0;
			RefreshOpen();
			}
		DrawNow();
		}
	void FreeFar()
		{
		delete iFar;
		iFar = NULL;
		for (TInt i = 0; i < 2; i++)
			{
			delete iNear[i];
			iNear[i] = NULL;
			}
		}
	void MakeFarL()
		{
		FreeFar();
		iFar = new (ELeave) CFbsBitmap;
		User::LeaveIfError(iFar->Create(TSize(iW, iH), EColor16MU));
		for (TInt i = 0; i < 2; i++)
			{
			iNear[i] = new (ELeave) CFbsBitmap;
			User::LeaveIfError(iNear[i]->Create(TSize(iW, iH), EColor16MU));
			}
		CFbsBitmapDevice* const dev = CFbsBitmapDevice::NewL(iFar);
		CleanupStack::PushL(dev);
		CFbsBitGc* gc = NULL;
		User::LeaveIfError(dev->CreateContext(gc));
		Paint(*gc);
		delete gc;
		CleanupStack::PopAndDestroy(dev);
		}
	void FarAway(CFbsBitmap& aTo, const TRect& aR, TInt aShare) const
		{
		const TInt size = 922 + 102 * aShare / 1024, light = 64 + 192 * aShare / 1024;		// of 1024, of 256
		const TInt step = (1024 << 16) / size;
		aTo.LockHeap();
		const TUint8* const s = (const TUint8*)iFar->DataAddress();
		TUint8* const d = (TUint8*)aTo.DataAddress();
		const TInt line = CFbsBitmap::ScanLineLength(iW, EColor16MU);
		for (TInt y = aR.iTl.iY; y < aR.iBr.iY; y++)
			{
			TUint32* const to = (TUint32*)(d + y * line);
			const TInt sy = (iH << 15) + (2 * y + 1 - iH) * (step >> 1);
			if (sy < 0 || sy >> 16 >= iH)
				{
				for (TInt x = aR.iTl.iX; x < aR.iBr.iX; x++)
					to[x] = 0xFF000000;
				continue;
				}
			const TUint32* const from = (const TUint32*)(s + (sy >> 16) * line);
			TInt sx = (iW << 15) + (2 * aR.iTl.iX + 1 - iW) * (step >> 1);
			for (TInt x = aR.iTl.iX; x < aR.iBr.iX; x++, sx += step)
				{
				if (sx < 0 || sx >> 16 >= iW)
					{
					to[x] = 0xFF000000;
					continue;
					}
				const TUint32 p = from[sx >> 16];
				to[x] = 0xFF000000 | ((((p & 0xFF00FF) * light) >> 8) & 0xFF00FF) | ((((p & 0xFF00) * light) >> 8) & 0xFF00);
				}
			}
		aTo.UnlockHeap();
		}
	// the ring: on while the program starts
	void Ring(TBool aOn)
		{
		if (aOn == iRingOn)
			return;
		iRingOn = aOn && iPage == EPageApps && !iRing.IsEmpty();
		if (!aOn)
			{
			const TRect r(iRing);
			iRing = TRect();
			if (!iBehind)
				DrawNow(r);
			}
		}
	void RingStep()
		{
		if (iRingOn && !iBehind && !iStripOn && !iRolling && iPage == EPageApps)
			DrawPart(iRing);
		}
	void DrawPart(const TRect& aR)
		{
		ActivateGc();
		Window().Invalidate(aR);
		Window().BeginRedraw(aR);
		Draw(aR);
		Window().EndRedraw();
		DeactivateGc();
		iEikonEnv->WsSession().Flush();
		}
	// the cell of the card that vanishes; the whole page when it is not there any more
	TRect SinkCell() const
		{
		for (TInt i = 0; i < iCards.Count(); i++)
			if (iCards[i]->iWgId == iSinkWg)
				{
				TRect r(CellRect(i));
				r.Grow(1, 1);
				r.Intersection(Rect());
				if (!r.IsEmpty())
					return r;
				}
		return Rect();
		}
	static TInt SinkTick(TAny* aThis)
		{
		CEtHomeContainer* const self = static_cast<CEtHomeContainer*>(aThis);
		const TInt ms = (TInt)(User::NTickCount() - self->iSinkSince);
		if (ms < 110)
			{
			const TInt f = ms * 1024 / 110;				// Accelerate(1.5): the cube of the time
			self->iSink = 1024 - (TInt)((TInt64)f * f * f >> 20);
			self->DrawPart(self->SinkCell());
			return 0;
			}
		self->iSinkTimer->Cancel();
		self->iSink = 0;
		self->DrawPart(self->SinkCell());
		const TInt wg = self->iSinkWg;
		if (!self->iBeside || !self->iStatusAct->StartIn(wg))
			{
			self->iSinkWg = 0;
			self->ToFront(wg);
			self->RefreshOpen();
			self->DrawNow();
			}
		return 0;
		}
	void ToFront(TInt aWg)
		{
		TApaTask t(iEikonEnv->WsSession());
		t.SetWgId(aWg);
		t.BringToForeground();
		}
	void DrawOpen(CBitmapContext& gc) const
		{
		if (iCards.Count() == 0)
			{
			gc.UseFont(iF[EFBody]);
			gc.SetPenStyle(CGraphicsContext::ESolidPen);
			gc.SetPenColor(Rgb(KColFg2));
			const TRect r(0, iStatusH, iW, iH - iBottomH);
			gc.DrawText(_L("No open applications"), r, Baseline(iF[EFBody], r), CGraphicsContext::ECenter);
			gc.DiscardFont();
			return;
			}
		for (TInt i = 0; i < iCards.Count(); i++)
			{
			const TRect c = CellRect(i);
			if (c.iBr.iY + iXSize <= PaintTop() || c.iTl.iY - iXSize >= PaintBottom())
				continue;
			const CEtCard* card = iCards[i];
			if (card->iWgId == iSinkWg)
				{
				DrawSinking(gc, *card, c);
				continue;
				}
			iShapes->Fill(gc, c, Sc(4), Rgb(KColCard));			// cards: radius 8 (chapter 05)
			iShapes->Outline(gc, c, Sc(4), 1, Rgb(KColRim));
			gc.SetBrushStyle(CGraphicsContext::ENullBrush);
			gc.SetPenStyle(CGraphicsContext::ENullPen);
			// the preview: the app's last frame (dimmed to 50 % in edit mode), else its icon
			const TRect pv(TPoint(c.iTl.iX + Sc(6), c.iTl.iY + Sc(6)), TSize(iPrevW, iPrevH));
			const CEtThumb* th = ThumbFor(card->iWgId);
			if (th)
				gc.DrawBitmap(pv, iEdit && th->iDim ? th->iDim : th->iBmp);		// scaled: the zoom level can change after the preview was taken
			else if (card->iApp)
				DrawIcon(gc, *card->iApp, pv, 45);
			if (i == iSel)
				{
				iShapes->Outline(gc, c, Sc(4), Sc(2), Rgb(KColAccent));
				gc.SetBrushStyle(CGraphicsContext::ENullBrush);
				}
			// the label: regular, white (guide 20)
			gc.UseFont(iF[EFLabel]);
			gc.SetPenStyle(CGraphicsContext::ESolidPen);
			gc.SetPenColor(Rgb(KColFg));
			TBuf<32> nm(card->iName->Left(32));
			Fit(nm, iF[EFLabel], c.Width() - Sc(12));
			const TRect nr(c.iTl.iX + Sc(6), pv.iBr.iY + Sc(6), c.iBr.iX - Sc(6), pv.iBr.iY + Sc(6) + iLabelH);
			gc.DrawText(nm, nr, Baseline(iF[EFLabel], nr), CGraphicsContext::ECenter);
			gc.DiscardFont();
			gc.SetPenStyle(CGraphicsContext::ENullPen);
			}
		if (iEdit)
			for (TInt i = 0; i < iCards.Count(); i++)
				{
				// the red lit close squircle with a thick white cross, top-right, slightly outside the corner
				const TRect x = CloseRect(i);
				if (x.iBr.iY <= iStatusH || x.iTl.iY >= iH - iBottomH)
					continue;
				DrawCross(gc, x, iXBmp, iXMask, Sc(3));
				}
		}
	void DrawCross(CBitmapContext& gc, const TRect& x, const CFbsBitmap& aBmp, const CFbsBitmap& aMask, TInt aLine) const
		{
		gc.SetBrushStyle(CGraphicsContext::ENullBrush);
		gc.BitBltMasked(x.iTl, &aBmp, TRect(TPoint(0, 0), x.Size()), &aMask, ETrue);
		const TInt m = x.Width() * 3 / 10;
		iShapes->Line(gc, TPoint(x.iTl.iX + m, x.iTl.iY + m), TPoint(x.iBr.iX - m, x.iBr.iY - m), aLine, Rgb(KColFg));
		iShapes->Line(gc, TPoint(x.iBr.iX - m, x.iTl.iY + m), TPoint(x.iTl.iX + m, x.iBr.iY - m), aLine, Rgb(KColFg));
		}
	// Events: header = the day (large, light) and the date (light, about 0.85 x), then a section header and the rows
	void DrawEvents(CBitmapContext& gc) const
		{
		TTime now;
		now.HomeTime();
		TBuf<32> day, date;
		TRAP_IGNORE(now.FormatL(day, _L("%E")));
		TRAP_IGNORE(now.FormatL(date, _L("%D%M%Y%/0%1%/1%2%/2%3")));
		const TInt y0 = iStatusH + Sc(8) + iPull - iScroll;
		const TRect dr(iMargin, y0, iW - iMargin, y0 + iF[EFDay]->HeightInPixels());
		gc.UseFont(iF[EFDay]);
		gc.SetPenStyle(CGraphicsContext::ESolidPen);
		gc.SetPenColor(Rgb(KColFg));
		gc.DrawText(day, dr, Baseline(iF[EFDay], dr), CGraphicsContext::ELeft);
		const TRect dt(iMargin, dr.iBr.iY, iW - iMargin, dr.iBr.iY + iF[EFDate]->HeightInPixels());
		gc.UseFont(iF[EFDate]);
		gc.SetPenColor(Rgb(KColFg2));
		gc.DrawText(date, dt, Baseline(iF[EFDate], dt), CGraphicsContext::ELeft);
		gc.DiscardFont();
		DrawWeather(gc);
		// no empty section and no filler text (guide 16-os-rules 13): without events the day and the date only
		iEv->Edit(iEditEv);
		iEv->Draw(gc, iScroll - iPull, TRect(0, iStatusH, iW, iH), iEditEv);
		}
	void Draw(const TRect& aRect) const
		{
		CWindowGc& gc = SystemGc();
		if (iRolling)
			{
			iRoll->Show(gc, RollBand().iTl);
			return;
			}
		if (iBehind)
			{
			if (iNear[iNearAt])
				gc.BitBlt(aRect.iTl, iNear[iNearAt], aRect);
			else
				{
				gc.SetBrushStyle(CGraphicsContext::ESolidBrush);
				gc.SetBrushColor(KRgbBlack);
				gc.DrawRect(aRect);
				}
			return;
			}
		if (iStripOn && aRect == Band())
			{
			DrawStripPages(gc);
			return;
			}
		if (iRingOn && aRect == iRing)
			{
			gc.SetPenStyle(CGraphicsContext::ENullPen);
			gc.SetBrushStyle(CGraphicsContext::ESolidBrush);
			gc.SetBrushColor(Rgb(KColBg));
			gc.DrawRect(aRect);
			gc.SetClippingRect(aRect);
			DrawApps(gc);
			DrawRing(gc);
			gc.CancelClippingRect();
			return;
			}
		Paint(gc);
		}
	void Paint(CBitmapContext& gc) const
		{
		gc.SetPenStyle(CGraphicsContext::ENullPen);
		gc.SetBrushStyle(CGraphicsContext::ESolidBrush);
		gc.SetBrushColor(Rgb(KColBg));
		gc.DrawRect(Rect());
		if (iStripOn)
			DrawStripPages(gc);
		else
			{
			NotePageDrawn();
			gc.SetClippingRect(TRect(0, iStatusH, iW, iH - iBottomH));
			if (iPage == EPageApps)
				{
				if (iSearching)
					gc.SetClippingRect(TRect(0, FieldRect().iBr.iY, iW, iH - iBottomH));
				DrawApps(gc);
				DrawRing(gc);
				gc.SetClippingRect(TRect(0, iStatusH, iW, iH - iBottomH));
				DrawField(gc);
				}
			else if (iPage == EPageOpen)
				DrawOpen(gc);
			else if (iPage == EPageWidgets)
				DrawWidgets(gc);
			else
				{
				DrawEvents(gc);
				if (iPlacing || iPull)
					DrawField(gc);
				}
			gc.CancelClippingRect();
			}
		// status bar (always visible; black, green during a call)
		const TBool call = iCallBar && iCallBar->There();
		gc.SetBrushStyle(CGraphicsContext::ESolidBrush);
		gc.SetBrushColor(Rgb(call ? KColCall : KColBg));
		gc.SetPenStyle(CGraphicsContext::ENullPen);
		gc.DrawRect(TRect(0, 0, iW, iStatusH));
		gc.SetBrushColor(Rgb(KColBg));
		if (iEdit || iEditApps || iEditEv || iEditWi)
			EditBar(gc, TRect(0, iH - iEditBandH, iW, iH));
		else
			gc.DrawRect(TRect(0, iH - iBottomH, iW, iH));
		const CFont* f = iF[EFLabel];
		gc.UseFont(f);
		gc.SetPenStyle(CGraphicsContext::ESolidPen);
		gc.SetPenColor(Rgb(KColFg2));
		gc.SetBrushStyle(CGraphicsContext::ENullBrush);		// the bar's colour stays under the text
		const TInt sb = (iStatusH + f->AscentInPixels() - f->DescentInPixels()) / 2;
		TBuf<40> left(_L("Etesian"));
		if (call)
			{
			gc.SetPenColor(Rgb(KColFg));
			iCallBar->Text(left);
			}
		else if (iNetName.Length())
			left = iNetName.Left(left.MaxLength());
		gc.DrawText(left, TRect(iMargin, 0, iW / 2, iStatusH), sb, CGraphicsContext::ELeft);
		TTime now;
		now.HomeTime();
		TBuf<16> ts;
		TRAP_IGNORE(now.FormatL(ts, _L("%J%:1%T%+B")));
		gc.SetPenColor(Rgb(KColFg));
		gc.DrawText(ts, TRect(iW / 2, 0, iW - iMargin, iStatusH), sb, CGraphicsContext::ERight);
		const TInt tw = f->TextWidthInPixels(ts), name = Min(iW / 2, iMargin + f->TextWidthInPixels(left));
		gc.DiscardFont();
		DrawIndicators(gc, name + Sc(8), iW - iMargin - tw - Sc(10));
		if (iMenu && iMenu->Visible())
			iMenu->Draw(gc);
		if (iSheet->Visible() && !iEditApps && !iEditEv && !iEditWi)
			{
			iSheet->Draw(gc);
			return;
			}
		if (iEditApps || iEditEv || iEditWi)
			{
			DrawLitButton(gc, iEditApps ? EditRect(0) : DoneRect(), _L("Done"));
			if (iEditApps)
				{
				DrawLitButton(gc, EditRect(1), _L("New folder"));
				DrawLitButton(gc, EditRect(2), _L("Order"));
				}
			if (iEditWi && iWidgets->Count() < CEtWidgets::EKinds)
				DrawLitButton(gc, CloseAllRect(), _L("Add widget"));
			if (iSheet->Visible())
				iSheet->Draw(gc);
			return;
			}
		if (iEdit && iPage == EPageOpen)
			{
			// edit mode: the lit Done and Close all buttons take the place of the dots
			DrawLitButton(gc, DoneRect(), _L("Done"));
			DrawLitButton(gc, CloseAllRect(), _L("Close all"));
			return;
			}
		// page dots: one for every page, the current one lit. Hidden by default (guide 23: "Page dots hidden by default");
		// the swipe, Left/Right and the edge gestures page the views, and paging wraps
		if (!KShowPageDots)
			return;
		gc.SetPenStyle(CGraphicsContext::ENullPen);
		const TInt dr = Sc(3), gap = Sc(14), cy = iH - iBottomH / 2;
		for (TInt d = 0; d < iPages; d++)
			{
			const TInt cx = iW / 2 + (2 * d - iPages + 1) * gap / 2;
			iShapes->Fill(gc, TRect(cx - dr, cy - dr, cx + dr, cy + dr), dr, d == iPage ? Rgb(KColFg) : Rgb(0x505050));
			}
		}

	// ---- input
	TKeyResponse OfferKeyEventL(const TKeyEvent& aKey, TEventCode aType)
		{
		if (aType == EEventKey && iFold[0])
			FinishAnimNow();		// what the key does, it does to the page as it will be
		if (aType == EEventKey && iStripOn && iAnimTimer->IsActive())
			return EKeyWasConsumed;		// the slide runs to its end first
		if (iMenu->Visible())		// it covers the page, which must not act on keys behind it
			{
			if (aType == EEventKey && aKey.iCode == EKeyEscape)
				{
				iMenu->Hide();
				FieldFocus();
				DrawNow();
				}
			return EKeyWasConsumed;
			}
		if (iSheet->Visible())
			{
			if (aType == EEventKey)
				{
				iSheet->Key(aKey.iCode);
				DrawNow();
				}
			return EKeyWasConsumed;
			}
		if (FieldThere() && (iNaming || iPlacing))
			{
			if (aType != EEventKey || (aKey.iCode != EKeyEscape && aKey.iCode != EKeyEnter && aKey.iCode != EKeyDevice3))
				return iField->OfferKeyEventL(aKey, aType);
			CloseName(aKey.iCode != EKeyEscape);
			DrawNow();
			return EKeyWasConsumed;
			}
		if (FieldThere())
			{
			if (aType == EEventKey && aKey.iCode == EKeyEscape)
				{
				CloseSearch();
				DrawNow();
				return EKeyWasConsumed;
				}
			if (aType == EEventKey && (aKey.iCode == EKeyEnter || aKey.iCode == EKeyDevice3))
				{
				Launch(iSel < 0 ? 0 : iSel);
				return EKeyWasConsumed;
				}
			const TBool grid = aKey.iCode == EKeyUpArrow || aKey.iCode == EKeyDownArrow || (iSel >= 0 && (aKey.iCode == EKeyLeftArrow || aKey.iCode == EKeyRightArrow));
			if (!grid)
				return iField->OfferKeyEventL(aKey, aType);
			}
		if (aType != EEventKey)
			return EKeyWasNotConsumed;
		if (iPage == EPageApps && !iEditApps && !iSearching && !iMenu->Visible() && aKey.iCode > ' ' && aKey.iCode < ENonCharacterKeyBase && aKey.iCode != EKeyDelete
			&& !(aKey.iModifiers & (EModifierCtrl | EModifierFunc)))
			{
			OpenSearchL();
			iField->OfferKeyEventL(aKey, aType);
			DrawNow();
			return EKeyWasConsumed;
			}
		if (iPage == EPageWidgets)
			{
			switch (aKey.iCode)
				{
				case EKeyLeftArrow: AnimatePage(-1); break;
				case EKeyRightArrow: AnimatePage(1); break;
				case EKeyUpArrow: iScroll = Max(0, iScroll - Sc(62)); break;
				case EKeyDownArrow: iScroll = Min(MaxScroll(), iScroll + Sc(62)); break;
				case EKeyBackspace:
					iEditWi = !iEditWi;
					iScroll = Min(iScroll, MaxScroll());
					break;
				default: return EKeyWasNotConsumed;
				}
			DrawNow();
			return EKeyWasConsumed;
			}
		if (iPage == EPageEvents)
			{
			if (aKey.iCode == EKeyRightArrow)
				AnimatePage(1);
			else if (aKey.iCode == EKeyLeftArrow)
				AnimatePage(-1);
			else if (aKey.iCode == EKeyDownArrow || aKey.iCode == EKeyUpArrow)
				{
				iScroll = Max(0, Min(MaxScroll(), iScroll + (aKey.iCode == EKeyDownArrow ? Sc(62) : -Sc(62))));
				DrawNow();
				}
			else if (aKey.iCode == EKeyBackspace && !iEv->IsEmpty())
				{
				iEditEv = !iEditEv;
				DrawNow();
				}
			else
				return EKeyWasNotConsumed;
			return EKeyWasConsumed;
			}
		if (iPage == EPageOpen && aKey.iCode >= '1' && aKey.iCode <= '4')
			{
			SetCardLevel(aKey.iCode - '0');
			return EKeyWasConsumed;
			}
		const TInt cols = Cols();
		if (iPage == EPageApps && iOpen && aKey.iCode == EKeyEscape)
			{
			const TInt at = FolderIndex();
			Unfold(0, at);
			return EKeyWasConsumed;
			}
		if (Items() == 0)
			{
			if (aKey.iCode == EKeyLeftArrow) AnimatePage(-1);
			else if (aKey.iCode == EKeyRightArrow) AnimatePage(1);
			else return EKeyWasNotConsumed;
			return EKeyWasConsumed;
			}
		if (iSel < 0)
			iSel = 0;
		else
			switch (aKey.iCode)
				{
				case EKeyLeftArrow:
					if (iPage == EPageApps && iOpen && iSel == iGrid.Count()) { iSel = FolderIndex(); break; }		// out of the open folder ...
					if (Column(iSel) == 0) { AnimatePage(-1); return EKeyWasConsumed; }
					iSel--;
					break;
				case EKeyRightArrow:
					if (iPage == EPageApps && iOpen && iSel == FolderIndex() && iMembers.Count()) { iSel = iGrid.Count(); break; }		// ... and into it
					if (Column(iSel) == cols - 1 || iSel == Items() - 1 || (iPage == EPageApps && (iSel == iGrid.Count() - 1 || iSel == RowStart() - 1))) { AnimatePage(1); return EKeyWasConsumed; }
					iSel++;
					break;
				case EKeyUpArrow:
				case EKeyDownArrow:
					iSel = Beside(iSel, aKey.iCode == EKeyDownArrow);
					break;
				case EKeyBackspace:
				case EKeyDelete:
					// Open apps: the first press enters edit mode, a press in edit mode closes the selected card
					if (iPage != EPageOpen) return EKeyWasNotConsumed;
					if (!iEdit) StartEdit(); else CloseCard(iSel);
					break;
				case EKeyEscape:
					if (iEdit) { iEdit = EFalse; break; }
					return EKeyWasNotConsumed;
				case EKeyEnter:
				case EKeyDevice3:
					if (iPage == EPageOpen) ActivateCard(iSel); else Launch(iSel);
					return EKeyWasConsumed;
				default:
					return EKeyWasNotConsumed;
				}
		EnsureVisible();
		DrawNow();
		return EKeyWasConsumed;
		}
	static TInt HoldTick(TAny* aThis)
		{
		CEtHomeContainer* self = static_cast<CEtHomeContainer*>(aThis);
		self->iHoldTimer->Cancel();
		if (self->iPage == EPageOpen && !self->iDragging && !self->iSwiping && self->iDownHit >= 0)
			{
			self->StartEdit();
			EtFeelLong();
			self->Sound(CEtSounds::EEdit);
			self->iHeld = ETrue;		// the finger lifting is not a tap
			self->DrawNow();
			}
		else if (self->iPage == EPageApps && self->iDragApp < 0 && !self->iDragging && !self->iSwiping && self->iDownHit >= 0)
			{
			self->iEditApps = ETrue;		// the guide: a long press on the grid starts edit mode; the icon under the finger can be dragged
			EtFeelLong();
			self->iDragApp = self->iDownHit < self->RowStart() ? self->iDownHit : -1;
			self->iDragPos = self->iDownPos;
			self->iHeld = ETrue;
			RDebug::Printf("PH: [etesianhome] apps edit mode");
			self->Sound(CEtSounds::EEdit);
			self->DrawNow();
			}
		else if (self->iPage == EPageEvents && !self->iEditEv && !self->iDragging && !self->iSwiping)
			{
			self->iEditEv = ETrue;			// a cross on every row
			EtFeelLong();
			self->iHeld = ETrue;
			self->DrawNow();
			}
		else if (self->iPage == EPageWidgets && self->iDragWi < 0 && !self->iDragging && !self->iSwiping)
			{
			self->iEditWi = ETrue;			// the widget under the finger can be dragged at once
			EtFeelLong();
			self->Sound(CEtSounds::EEdit);
			self->iDragWi = self->iDownHit;
			self->iWidgets->Pick(self->iDownHit);
			self->iDragPos = self->iDownPos;
			self->iHeld = ETrue;
			self->DrawNow();
			}
		return 0;
		}
	void PressEvents(TBool aDown)
		{
		if (iPage != EPageEvents || iSheet->Visible() || iMenu->Visible() || !iEv->Press(TPoint(iFingerAt.iX, iFingerAt.iY + iScroll), aDown))
			return;
		iRoll->Stale();
		DrawNow();
		}
	TBool OnEditBar() const { return (iEdit || iEditApps || iEditEv || iEditWi) && iFingerAt.iY >= iH - iEditBandH; }
	void HandlePointerEventL(const TPointerEvent& aE)
		{
		if (aE.iType == TPointerEvent::EButton1Down)
			{
			iFinger = ETrue;
			iFingerAt = aE.iPosition;
			if (OnEditBar())
				DrawNow();
			PressEvents(ETrue);
			}
		else if (aE.iType == TPointerEvent::EButton1Up)
			{
			iFinger = EFalse;
			if (OnEditBar())
				DrawNow();
			PressEvents(EFalse);
			}
		if (iBehind || iSinkWg)
			return;							// an application is on its way
		if (iMenu->Visible())
			{
			if (iMenu->Pointer(aE))
				DrawNow();
			if (!iMenu->Visible())
				FieldFocus();
			return;
			}
		if (iSheet->Visible())
			{
			if (iSheet->Pointer(aE))
				DrawNow();
			return;
			}
		if (aE.iType == TPointerEvent::EButton1Down)
			iFieldDown = FieldThere() && FieldRect().Contains(aE.iPosition);
		if (iFieldDown)
			{
			if (aE.iType == TPointerEvent::EButton1Up)
				iFieldDown = EFalse;
			if (FieldThere() && FieldEndRect().Contains(aE.iPosition))
				{
				if (aE.iType == TPointerEvent::EButton1Up)
					{
					if (iNaming || iPlacing)
						CloseName(ETrue);
					else
						CloseSearch();
					DrawNow();
					}
				}
			else if (FieldThere())
				iField->HandlePointerEventL(aE);
			return;
			}
		const TAdvancedPointerEvent* adv = aE.AdvancedPointerEvent();
		if (adv && adv->PointerNumber() > 0 && adv->PointerNumber() < 2 + 0 && iPage == EPageOpen)
			{
			const TInt n = adv->PointerNumber();
			iPinch[n] = aE.iPosition;
			iPinchDown[n] = aE.iType != TPointerEvent::EButton1Up;
			return;
			}
		if (adv && iPage == EPageOpen && adv->PointerNumber() == 0)
			{
			iPinch[0] = aE.iPosition;
			iPinchDown[0] = aE.iType != TPointerEvent::EButton1Up;
			if (iPinchDown[0] && iPinchDown[1])
				{
				const TInt dx = iPinch[0].iX - iPinch[1].iX, dy = iPinch[0].iY - iPinch[1].iY;
				const TInt dist = dx * dx + dy * dy;
				if (iPinchStart == 0)
					iPinchStart = dist;
				else if (!iPinchDone && dist * 10 > iPinchStart * 18)
					{ iPinchDone = ETrue; PinchStep(+1); }
				else if (!iPinchDone && dist * 10 < iPinchStart * 5)
					{ iPinchDone = ETrue; PinchStep(-1); }
				return;
				}
			if (!iPinchDown[1])
				{
				iPinchStart = 0;
				iPinchDone = EFalse;
				}
			}
		// The rest of a gesture that began elsewhere (the lock screen went away under the finger): it has no end here either
		if (aE.iType == TPointerEvent::EDrag && !iTouched)
			return;
		switch (aE.iType)
			{
			case TPointerEvent::EButton1Down:
				FinishAnimNow();
				if (iStripOn)		// a gesture whose end never came
					{
					EndStrip();
					DrawNow();
					}
				iTouched = ETrue;
				iCaught = iGlide.On();
				EndRoll();
				iGlide.Down();
				iGlide.Move(aE.iPosition.iY);
				iDownPos = aE.iPosition;
				iDownScroll = iScroll;
				iDragging = EFalse;
				iSwiping = EFalse;
				iHeld = EFalse;
				iSizeWi = iPage == EPageWidgets && iEditWi ? iWidgets->HandleAt(aE.iPosition + TPoint(0, iScroll)) : -1;
				if (iSizeWi >= 0)
					{
					iSizeFrom = iWidgets->Cells(iWidgets->Picked());
					iDownHit = -1;
					break;
					}
				iDownHit = iPage == EPageEvents ? -1 : (iPage == EPageWidgets ? iWidgets->At(aE.iPosition + TPoint(0, iScroll)) : HitTest(aE.iPosition));
				if ((iPage == EPageOpen && !iEdit) || (iPage == EPageApps && !iEditApps && !iSearching) || (iPage == EPageEvents && !iEditEv && !iEv->IsEmpty()) || (iPage == EPageWidgets && !iEditWi))
					{
					iHoldTimer->Cancel();
					iHoldTimer->Start(700000, 700000, TCallBack(HoldTick, this));		// a long press = edit mode
					}
				else if (iDownHit >= 0 && ((iPage == EPageApps && iEditApps && !iNaming) || (iPage == EPageWidgets && iEditWi)))
					{
					iHoldTimer->Cancel();
					iHoldTimer->Start(300000, 300000, TCallBack(HoldTick, this));		// in it, a short one takes the icon up again
					}
				break;
			case TPointerEvent::EDrag:
				{
				if (iSizeWi >= 0)
					{
					const TInt s = iWidgets->SizeBy(iSizeWi, iSizeFrom, aE.iPosition - iDownPos);
					if (s >= 0 && s != iWidgets->SizeOf(iWidgets->Picked()))
						{
						iWidgets->SetSize(iWidgets->Picked(), s);
						iScroll = Min(iScroll, MaxScroll());
						DrawNow();
						}
					break;
					}
				if ((iEditApps && iDragApp >= 0) || (iEditWi && iDragWi >= 0))
					{
					iDragPos = aE.iPosition;
					DrawNow();
					break;
					}
				iGlide.Move(aE.iPosition.iY);
				const TInt dy = aE.iPosition.iY - iDownPos.iY;
				const TInt dx = aE.iPosition.iX - iDownPos.iX;
				if (!iDragging && !iSwiping && (dx > Sc(12) || dx < -Sc(12)) && (dx > 0 ? dx : -dx) > (dy > 0 ? dy : -dy))
					{
					iSwiping = ETrue;		// a horizontal gesture moves the strip with the finger
					iHoldTimer->Cancel();
					}
				if (iSwiping)
					{
					StripDrag(dx);
					break;
					}
				if (!iSwiping && (iDragging || dy > Sc(8) || dy < -Sc(8)))
					{
					iDragging = ETrue;
					iHoldTimer->Cancel();
					if (((iPage == EPageApps && !iEditApps && !iSearching) || (iPage == EPageEvents && !iEditEv && !Bar())) && iDownScroll == 0)
						{
						const TInt pull = Min(Sc(KPullDp + 24), Max(0, dy - Sc(8)) * 45 / 100);		// heavy, so that no ordinary scroll opens the search
						if (pull != iPull)
							{
							iPull = pull;
							DrawNow();
							}
						if (pull)
							break;
						}
					ScrollTo(iDownScroll - dy);
					}
				break;
				}
			case TPointerEvent::EButton1Up:
				{
				iHoldTimer->Cancel();
				if (!iTouched)
					break;
				iTouched = EFalse;
				if (iSizeWi >= 0)
					{
					RDebug::Printf("PH: [etesianhome] widget %d has the size %d", iWidgets->Kind(iWidgets->Picked()), iWidgets->SizeOf(iWidgets->Picked()));
					iSizeWi = -1;
					break;
					}
				if (iEditApps && iDragApp >= 0)
					{
					const TInt tgt = HitTest(aE.iPosition);
					if (tgt >= 0 && tgt != iDragApp)
						Drop(iDragApp, tgt);
					iDragApp = -1;
					iDragging = iSwiping = iHeld = EFalse;
					DrawNow();
					break;
					}
				if (iEditWi && iDragWi >= 0)
					{
					const TInt to = iWidgets->At(aE.iPosition + TPoint(0, iScroll));
					if (to >= 0 && to != iDragWi)
						iWidgets->Move(iDragWi, to);
					iDragWi = -1;
					iDragging = iSwiping = iHeld = EFalse;
					DrawNow();
					break;
					}
				if (iPull)
					{
					const TBool open = iPull >= Sc(KPullDp);
					iPull = 0;
					if (open && iPage == EPageEvents)
						{
						iEv->Refresh();
						iWeather->Refresh(ETrue);
						iStories->Fetch(ETrue);
						RDebug::Printf("PH: [etesianhome] events: refreshed by hand");
						}
					else if (open)
						{
						OpenSearchL();
						AskKeyboard();
						}
					iDragging = iSwiping = iHeld = EFalse;
					DrawNow();
					break;
					}
				const TInt dx = aE.iPosition.iX - iDownPos.iX;
				if (iSwiping && iStripOn)
					StripRelease();
				else if (iSwiping && (dx > Sc(48) || dx < -Sc(48)))
					SetPage(dx < 0 ? iPage + 1 : iPage - 1);
				else if (!iDragging && !iSwiping && !iHeld && !iCaught)
					HandleTap(aE.iPosition);
				if (iDragging && !iSwiping && RollFits() && iGlide.Up(iScroll, Sc(60)))
					{
					iGlideAt = iScroll;
					iGlideTimer->Cancel();
					iGlideTimer->Start(TCallBack(GlideTick, this));
					}
				else if (iDragging)
					EndRoll();
				iDragging = iSwiping = iHeld = EFalse;
				break;
				}
			default:
				break;
			}
		}
	// two touches on empty space one after the other lock the phone, where the settings say so (CenRep E7015A01 key 23)
	void EmptyTap(const TPoint& aP)
		{
		const TUint now = EtTouchTime();
		const TPoint d = aP - iEmptyAt;
		const TBool second = iEmptyTime && now - iEmptyTime < 450 && Max(d.iX < 0 ? -d.iX : d.iX, d.iY < 0 ? -d.iY : d.iY) < Sc(32);
		iEmptyAt = aP;
		iEmptyTime = second ? 0 : now;
		if (!second)
			return;
		TInt on = 0;
		CRepository* r = NULL;
		TRAPD(e, r = CRepository::NewL(TUid::Uid(0xE7015A01)));
		if (e == KErrNone && r && r->Get(23, on) != KErrNone)
			on = 0;
		delete r;
		RDebug::Printf("PH: [etesianhome] double tap on empty space: %d", on);
		if (on)
			MenuLock();
		}
	void HandleTap(const TPoint& aP)
		{
		if (aP.iY < iStatusH)
			{
			// during a call the left half goes back to it
			if (iCallBar && iCallBar->There() && aP.iX < iW / 2)
				{
				LaunchUid(TUid::Uid(CEtCallBar::KPhone));
				return;
				}
			ShowMenu();
			DrawNow();
			return;
			}
		if (iEditApps)
			{
			if (EditRect(0).Contains(aP))
				iEditApps = EFalse;
			else if (EditRect(1).Contains(aP))
				MakeFolder();
			else if (EditRect(2).Contains(aP))
				ShowOrders();
			else if (AppAt(HitTest(aP)) && HitTest(aP) == iDownHit)
				ShowEditSheet(*AppAt(iDownHit));
			DrawNow();
			return;		// in edit mode an icon does not launch
			}
		if (iEdit && iPage == EPageOpen)
			{
			if (DoneRect().Contains(aP)) { iEdit = EFalse; DrawNow(); return; }
			if (CloseAllRect().Contains(aP)) { CloseAll(); return; }
			for (TInt i = 0; i < iCards.Count(); i++)
				if (CloseRect(i).Contains(aP)) { CloseCard(i); return; }
			return;		// in edit mode a card does not launch
			}
		if (KShowPageDots && aP.iY >= iH - iBottomH)
			{
			// a dot: x decides the page
			const TInt gap = Sc(14);
			SetPage(Max(0, Min(iPages - 1, (aP.iX - iW / 2 + iPages * gap / 2) / gap)));
			return;
			}
		if (iPage == EPageEvents)
			{
			if (iEditEv && DoneRect().Contains(aP))
				{
				iEditEv = EFalse;
				DrawNow();
				}
			else if (!iEditEv && WeatherRect().Contains(TPoint(aP.iX, aP.iY + iScroll)))
				{
				TRAP_IGNORE(AskPlaceL());
				DrawNow();
				}
			else if (iEv->Tap(TPoint(aP.iX, aP.iY + iScroll), iEditEv))
				{
				if (iEv->IsEmpty())
					iEditEv = EFalse;
				if (iScroll > MaxScroll())
					iScroll = MaxScroll();
				DrawNow();
				}
			else if (!iEditEv)
				EmptyTap(aP);
			return;
			}
		if (iPage == EPageWidgets)
			{
			WidgetsTap(aP);
			return;
			}
		const TInt hit = HitTest(aP);
		if (hit < 0 && RowOn() && HintRect().Contains(aP))
			{
			if (iRowShows == ERowPinned && !iRowApps.Count() && HintRect().Contains(iDownPos))
				{
				iEditApps = ETrue;		// where it is filled
				iScroll = Min(iScroll, MaxScroll());
				DrawNow();
				}
			return;
			}
		if (hit < 0 && iPage == EPageApps && iOpen)
			{
			Unfold(0, iSel);		// beside everything: it closes
			}
		else if (hit < 0 && iDownHit < 0)
			EmptyTap(aP);
		if (hit < 0 || hit != iDownHit)
			return;
		iSel = hit;
		if (iPage == EPageOpen)
			ActivateCard(hit);
		else
			Launch(hit);
		}
	static TInt ClockTick(TAny* aThis)
		{
		CEtHomeContainer* self = static_cast<CEtHomeContainer*>(aThis);
		self->ReadBattery();
		// the system state is logged when it changes (the shell selector confirms a good start by the Normal state)
		TInt st = -1;
		if (RProperty::Get(TUid::Uid(0x101F8766), 0x41, st) != KErrNone)
			st = -1;
		if (st != self->iLastState)
			{
			self->iLastState = st;
			RDebug::Printf("PH: [etesianhome] system state %d", st);
			}
		if (self->iPage == EPageOpen && !self->iDragging && !self->iEdit)
			self->RefreshOpen();
		else if (self->iPage == EPageEvents)
			self->RefreshEvents();
		else if (self->iPage == EPageWidgets && self->iDragWi < 0)
			self->RefreshWidgets();
		self->DrawNow();
		return 0;
		}
	void NetworkKindChanged(TInt aAct) { if (aAct != iAct) { iAct = aAct; DrawNow(); } }
	static TPtrC NetworkKind(TInt aAct)
		{
		switch (aAct)
			{
			case 0: case 1: case 8:
				return TPtrC(_L("G"));
			case 3:
				return TPtrC(_L("E"));
			case 2: case 4: case 5: case 6:
				return TPtrC(_L("3G"));
			case 7: case 9: case 10: case 13:
				return TPtrC(_L("4G"));
			default:
				return TPtrC();
			}
		}
	static TInt SignsChanged(TAny* aSelf) { static_cast<CEtHomeContainer*>(aSelf)->CallBarChanged(); return 0; }
	void CallBarChanged()
		{
		if (iShown)
			Window().Invalidate(TRect(0, 0, iW, iStatusH));
		}
	void SignalChanged(TInt aBars) { if (aBars != iBars) { iBars = aBars; DrawNow(); } }
	void NetworkNameChanged(const TDesC& aName)
		{
		if (aName.Left(iNetName.MaxLength()) != iNetName) { iNetName = aName.Left(iNetName.MaxLength()); DrawNow(); }
		}
	void ReadBattery()
		{
		const TUid KPowerState = { 0x10205041 };		// KPSUidHWRMPowerState: key 1 battery level 0..7, key 3 charging status
		TInt v = -1, c = 0, status = -1;
		if (RProperty::Get(KPowerState, 1, v) != KErrNone)
			v = -1;
		// level 0 and yet "in order" (key 2: 0 in order, 1 low, 2 empty): the values as they were created, nobody measures a battery. A PC without one
		if (v == 0 && RProperty::Get(KPowerState, 2, status) == KErrNone && status == 0)
			v = -1;
		RProperty::Get(KPowerState, 3, c);
		iBatt = v;
		iCharging = (c == 1);
		}
	void SizeChangedL(const TRect& aRect) { (void)aRect; }
	// the active theme changed (the Themes application, or the Etesian shell app): the icons are fetched again from the skin
	void SkinChanged()
		{
		TRAP_IGNORE(LoadAppsL(ETrue));
		for (TInt i = 0; i < iApps.Count(); i++)		// each keeps its old picture until the new one is there
			iApps[i]->iWaiting = !iApps[i]->iIsFolder;
		IconsLater();
		iCards.ResetAndDestroy();
		if (iPage == EPageOpen)
			RefreshOpen();
		DrawNow();
		RDebug::Printf("PH: [etesianhome] skin changed: icons are drawn again");
		}
	// the screen turned: new rectangle, same tile size, other column counts (the old previews have the old aspect: dropped)
	void Relayout(const TRect& aRect)
		{
		SetRect(aRect);
		iThumbs.ResetAndDestroy();
		Layout(aRect);
		LayEvents();
		MoveMenu();
		MoveSheet();
		DrawNow();
		RDebug::Printf("PH: [etesianhome] layout %dx%d: %d columns, cards %d per row", iW, iH, iCols, iCardCols);
		}

private:
	RApaLsSession iLs;
	RPointerArray<CEtApp> iApps, iOld;						// iOld: only while the list is read again
	CApaAppListNotifier* iAppNews = NULL;
	CPeriodic* iIconTimer = NULL;
	TInt iIconsDrawn = 0, iIconMs = 0;
	CPeriodic* iAppTimer = NULL;
	TBool iFinger = EFalse;
	TBool iTouched = EFalse;	// the touch under way began on a page
	enum { EMostPinned = 12 };
	TInt iRowShows = 0;
	RPointerArray<CEtApp> iRowApps;		// not owned: what the row shows
	RArray<TUid> iPinned;
	RPointerArray<CEtApp> iOrdered, iGrid, iMembers;		// not owned: iApps in the chosen order; what the page shows of it; what is in the open folder
	TEtFieldGround iFieldGround;
	TInt iOpen = 0, iNaming = 0;		// the open folder; the one whose name is in the field
	TUid iEdited = KNullUid;			// what the sheet is about
	enum { KSearchLength = 32, KPullDp = 30, ESheetOrder = 1, ESheetFolder, ESheetMember, ESheetPlace, ESheetEvent, ESheetWidget, ESheetSize };
	TInt iOrder = 0, iPull = 0;
	TBool iSearching = EFalse, iFieldDown = EFalse;
	TBuf<KSearchLength> iQuery;
	CEikEdwin* iField = NULL;
	CEtSheet* iSheet = NULL;
	CEtNews* iNews = NULL;
	CEtKeep* iKeep = NULL;
	RPointerArray<CEtCard> iCards;
	RPointerArray<CEtThumb> iThumbs;
	TEtLive iLive;
	TBool iShown = EFalse, iLiveDraw = EFalse;
	CFbsBitmap iTileBmp, iMaskBmp;		// the lit app squircle
	CEtStatusMenu* iMenu = NULL;
	CEtMusic* iMusic = NULL;
	CEtWeather* iWeather = NULL;
	CEtStoryWatch* iStories = NULL;
	CEtAnswer* iAnswer = NULL;
	TAsk iAsk[EAsks];			// the rows of the sheet of an event
	CEtEvent::TKind iAskKind = CEtEvent::EMissed;
	TInt iAskId = 0;
	TBuf<CEtAnswer::KNumber> iAskNumber, iReplyTo;		// iReplyTo: the field holds an answer to it
	TBuf<64> iAskName;
	TBool iPlacing = EFalse;			// the field asks for the weather's place
	CEtEvents* iEv = NULL;
	CEtBook* iBook = NULL;
	CEtFaces* iFaces = NULL;
	CEtWidgets* iWidgets = NULL;
	enum { EMost = 8 };
	TUid iMost[EMost] = {}, iMostOf[EMost] = {};		// the most used applications; whose pictures are in iMostBmp
	CFbsBitmap* iMostBmp[EMost] = {};
	CFbsBitmap* iMostMask[EMost] = {};
	TInt iMostCount = 0, iDragWi = -1, iWidgetAsked = 0, iKindAsked[CEtWidgets::EKinds];
	TBool iEditWi = EFalse;
	TInt iSizeWi = -1;			// the handle of a widget that the finger holds
	TSize iSizeFrom;
	CEtShapes* iShapes = NULL;		// smooth rounded boxes, rings and lines
	CFbsBitmap iEvTile, iEvMask;		// the 44 dp one of the Events rows
	enum { EKeyWidths = 2 };				// two keys side by side, or three
	CFbsBitmap iBtnBmp[EKeyWidths][2], iBtnMask[EKeyWidths];		// the lit keys of the edit bar, as they are and pressed
	TPoint iFingerAt;
	TBool iBehind = EFalse;				// an application moves over the home screen
	CFbsBitmap* iFar = NULL;			// the page as it is, and two pictures of it from a distance, one after the other
	CFbsBitmap* iNear[2] = { NULL, NULL };
	TInt iNearAt = 0;
	CEtFrames* iSinkTimer = NULL;
	TBool iBeside = EFalse;				// its application stands beside the display
	TInt iSinkWg = 0, iSink = 0;		// the card that is sucked away, 1024 .. 0
	TUint iSinkSince = 0, iRingSince = 0;
	TBool iRingOn = EFalse;
	TRect iRing;
	TPoint iRingAt;
	enum { KRingSteps = 96 };
	mutable TBool iRingMade = EFalse;
	mutable TReal32 iRingX[KRingSteps + 1], iRingY[KRingSteps + 1], iRingFar[KRingSteps + 1];
	CFbsBitmap iXBmp, iXMask;			// the red close squircle
	CFbsBitmap iWxBmp, iWxMask;			// a widget's
	CPeriodic* iClock = NULL;
	CPeriodic* iWatch = NULL;
	CPeriodic* iPreviewTimer = NULL;
	TInt iPreviewStep = KPreviewStep;		// us between two looks at the application in front
	TBool iPreviewSame = EFalse;		// the last look found what the look before found
	// the strip: Events | Applications | Open apps | Widgets are one horizontal surface. While a finger drags (or a settle runs) the page and the two beside it are
	// pictures (iPg, one per page, window sized) and Draw() lays them side by side at the offset iStripX, wrapping at the ends
	CFbsBitmap* iPg[EPageCount] = {};
	// a folder on its way: the page with it closed and open, where the page is cut, how high the panel is, how far the page rolls for it, how far it is (per mille)
	CFbsBitmap* iFold[2] = {};
	TInt iFoldCut = 0, iFoldH = 0, iFoldBy = 0, iFoldAt = 0;
	TUint32 iFoldStart = 0;
	TBool iFoldOpens = EFalse;
	TBool iStripOn = EFalse, iPgOk[EPageCount];
	TInt iBadges = 0;
	TInt iPages = EPageWidgets;		// how many there are
	CIdle* iIdle = NULL;
	TBool iPgLate = EFalse;
	TInt iStripX = 0, iAnimFrom = 0, iAnimTo = 0, iAnimDur = 1, iAnimPage = -100;
	TInt64 iAnimStart = 0;
	CEtFrames* iAnimTimer = NULL;
	TInt iVelX[2], iVelT[2];
	TInt iFrames = 0, iFrameTicks = 0, iDragStartMs = 0;
	TPoint iPinch[2];
	TBool iPinchDown[2] = { EFalse, EFalse }, iPinchDone = EFalse;
	TInt iPinchStart = 0;
	TInt iWatchLeft = 0;
	CPeriodic* iMenuTimer = NULL;
	CPeriodic* iCloseTimer = NULL;
	CEtSounds* iSounds = NULL;
	CPeriodic* iHoldTimer = NULL;
	CEtFrames* iGlideTimer = NULL;
	CEtRoll* iRoll = NULL;
	TEtGlide iGlide;
	TInt iGlideAt = 0;
	TBool iRolling = EFalse;			// this redraw only shows the moved picture
	const TRect* iRollStrip = NULL;		// the part of the page that is drawn into it
	TBool iCaught = EFalse;				// the touch stopped a gliding page: it is no tap
	CFont* iF[EFCount];
	TBool iOwnFonts = EFalse;
	TInt iLastState = -2, iCols = 4, iLabelH = 0, iUnit = 0, iW = 0, iH = 0, iStatusH = 0, iTile = 0, iCellW = 0, iCellH = 0, iBottomH = 0, iEditBandH = 0, iMargin = 0;
	TInt iCardCols = 2, iCardW = 0, iCardH = 0, iGap = 0, iClosingWg = 0, iLeavingWg = 0, iPrevW = 0, iPrevH = 0, iXSize = 0, iBtnW = 0, iBtnH = 0, iEvSize = 0;
	TInt iPage = EPageApps;
	TInt iScroll = 0, iSel = -1, iDownScroll = 0, iDownHit = -1;
	TPoint iDownPos;
	TPoint iEmptyAt;			// the last touch on empty space, and when (0 = none)
	TUint iEmptyTime = 0;
	TBool iDragging = EFalse, iSwiping = EFalse, iMenuLong = EFalse, iEdit = EFalse, iHeld = EFalse;
	TInt iCardLeft = 0;
	TInt iCardLevel = 0;		// the Open apps zoom level set by a pinch or the keys 1..4 (0 = the default for the orientation)
	TBuf<CTelephony::KNetworkLongNameSize> iNetName;	// the registered network's name (CTelephony), empty = none
	TInt iAct = -1;				// the network's kind, <AcT>; negative = none
	TInt iBatt = -1, iBars = -1;		// battery level 0..7 (HWRM power state), signal bars (CTelephony); -1 = unknown
	MEtStatusActions* iStatusAct = NULL;
	mutable TBool iShapeRead, iShapeAll;
	TInt iLastBoxPct = 100;
	TBool iCharging = EFalse, iEditEv = EFalse, iEditApps = EFalse;
	TInt iDragApp = -1;
	TPoint iDragPos;
	CEtSignal* iSignal = NULL;
	CEtCallBar* iCallBar = NULL;
	CEtSigns* iSigns = NULL;
	};

// ---- edge gestures (guide 20-phone.md section 1 and 23-phone-behaviour.md "Edge swipes over an app") ----
// On by default: they are the N9's own behaviour, and "pure N9 first" only puts what the N9 did NOT have behind a setting.
// No WSERV plug-in (not installable) and nothing stock replaced: Home runs its own session with an always-in-front, hidden window group that holds four
// thin, fully transparent windows (left, right, bottom, top). They are in front only while Home is in the background. A drag that starts in one of them
// and moves INWARD is a gesture: left / right / bottom minimise (Home, Open apps), top closes the application in front, and bottom + 500 ms still shows the
// Open apps (the peek). Anything else that starts there (a tap, a drag along the edge) is handed back to the application: the strips step aside and the
// pointer sequence is replayed to what is under them, so taps and scrolling near the edges keep working.
// Sizes are millimetres (the guide's dp: 1 dp = 1/160 inch = 0.159 mm): edge zone 18 dp = 2.9 mm, slop 8 dp = 1.3 mm, status bar 24 dp + band 24 dp = 3.8 + 3.8 mm.
class MEtEdgeActions
	{
public:
	virtual void EdgeMinimise() = 0;		// left, right, bottom: Home to the front, Open apps
	virtual TRect EdgeRowStrip(const TSize& aScreen) = 0;			// bottom and hold: the first row of the grid comes up
	virtual void EdgeDrawRow(CWindowGc& aGc, const TRect& aStrip) = 0;
	virtual TInt EdgeRowHit(const TRect& aStrip, const TPoint& aP) = 0;
	virtual void EdgeRowLaunch(TInt aIndex) = 0;
	virtual void EdgeDoes(TInt aWhat) = 0;	// the user has chosen something else for this edge (TEtDeck)
	virtual void EdgeClosed() = 0;			// the front application was asked to close: Home to the front, Open apps
	virtual TBool EdgeTake(TInt aEdge, TInt aDoes) = 0;		// the application in front follows the finger from now on; EFalse: it cannot
	virtual void EdgeTo(TInt aFar) = 0;
	virtual void EdgeLetGo(TBool aLeave) = 0;				// it leaves and what the edge is for happens, or it goes back
	virtual void EdgeStill() = 0;							// a new touch: a motion that still runs is at its end
	};

class CEtEdges : public CActive
	{
public:
	enum { ELeft, ERight, EBottom, ETop, ETopBand, ECount };		// ETopBand: the 24 dp under the status bar, between the side zones, also "top"
	static CEtEdges* NewL(MEtEdgeActions& aAct, TInt aHomeWg)
		{
		CEtEdges* e = new (ELeave) CEtEdges(aAct, aHomeWg);
		CleanupStack::PushL(e);
		e->ConstructL();
		CleanupStack::Pop(e);
		return e;
		}
	~CEtEdges()
		{
		Cancel();
		delete iCfg;
		delete iTimer;
		iPoints.Close();
		for (TInt i = 0; i < ECount; i++)
			iWin[i].Close();
		iShade.Close();
		iGroup.Close();
		delete iDev;
		iWs.Close();
		}
	// the strips are in front of the applications only while Home is behind them
	void SetEnabled(TBool aOn)
		{
		iEnabled = aOn;
		if (!aOn)
			HideShade();
		else
			Geometry();
		Apply();
		}
	void Relayout()
		{
		Geometry();
		Apply();
		}
private:
	CEtEdges(MEtEdgeActions& aAct, TInt aHomeWg) : CActive(EPriorityStandard), iAct(aAct), iHomeWg(aHomeWg) {}
	void ConstructL()
		{
		CActiveScheduler::Add(this);
		User::LeaveIfError(iWs.Connect());
		iDev = new (ELeave) CWsScreenDevice(iWs);
		User::LeaveIfError(iDev->Construct());
		iGroup = RWindowGroup(iWs);
		User::LeaveIfError(iGroup.Construct(0x45444745, EFalse));		// not focusable: key events stay with the application
		iGroup.EnableReceiptOfFocus(EFalse);
		iGroup.EnableScreenChangeEvents();
		iGroup.SetOrdinalPosition(0, 1500);							// above the applications (always-at-front is 1000)
		CApaWindowGroupName* gn = CApaWindowGroupName::NewLC(iWs, iGroup.Identifier());
		gn->SetHidden(ETrue);
		gn->SetSystem(ETrue);
		gn->SetWindowGroupName(iGroup);
		CleanupStack::PopAndDestroy(gn);
		// the shade: black over what is behind (a closing app darkens, the app row's backdrop); hidden unless needed, below the strips
		iShade = RWindow(iWs);
		User::LeaveIfError(iShade.Construct(iGroup, ECount + 1));
		iShade.SetRequiredDisplayMode(EColor16MA);
		iShade.SetTransparencyAlphaChannel();
		iShade.SetBackgroundColor(TRgb(0, 0, 0, 0));
		iShade.SetPointerGrab(ETrue);
		iShade.PointerFilter(EPointerFilterDrag | EPointerFilterMove | EPointerFilterEnterExit, 0);
		iShade.Activate();
		iShade.SetVisible(EFalse);
		for (TInt i = 0; i < ECount; i++)
			{
			iWin[i] = RWindow(iWs);
			User::LeaveIfError(iWin[i].Construct(iGroup, i + 1));
			iWin[i].SetRequiredDisplayMode(EColor16MA);
			iWin[i].SetTransparencyAlphaChannel();						// an error where the image has no alpha windows: the strips are then blank
			iWin[i].SetBackgroundColor(TRgb(0, 0, 0, 0));
			iWin[i].SetPointerGrab(ETrue);
			iWin[i].PointerFilter(EPointerFilterDrag | EPointerFilterMove | EPointerFilterEnterExit, 0);
			}
		iTimer = CPeriodic::NewL(CActive::EPriorityStandard);
		Geometry();
		for (TInt i = 0; i < ECount; i++)
			iWin[i].Activate();
		iStripsLive = ETrue;
		ClearStrips();
		Apply();
		Listen();
		}
	void Listen()
		{
		iWs.EventReady(&iStatus);
		SetActive();
		}
	void DoCancel()
		{
		iWs.EventReadyCancel();
		}
	// tenths of a millimetre to pixels, through the screen's own twips (1 mm = 56.69 twips); a sane fallback when the device reports nonsense
	TInt Mm(TInt aTenthMm) const
		{
		const TInt twips = aTenthMm * 5669 / 1000;
		TInt px = iDev->HorizontalTwipsToPixels(twips);
		const TSize s = iDev->SizeInPixels();
		const TInt shortSide = s.iWidth < s.iHeight ? s.iWidth : s.iHeight;
		if (px < 3 || px > shortSide / 4)
			px = shortSide * aTenthMm / 1000;						// the 360 px design: about 1/100 of the short side per mm
		return px < 6 ? 6 : px;
		}
	// the screen mode in front: an application that forces landscape runs the screen in another mode than Home, and a window group lays its windows
	// out in its own mode, so the strips follow the mode that is in effect (else a top swipe on a landscape app hits strips made for portrait)
	void SyncMode()
		{
		const TInt mode = NativeMode(*iDev);
		if (mode != iMode)
			{
			iMode = mode;
			UseNativeMode(*iDev);
			RDebug::Printf("PH: [etesianedges] screen mode %d", mode);
			}
		}
	void Geometry()
		{
		SyncMode();
		const TSize s = iDev->SizeInPixels();
		iScreen = s;
		iZone = Mm(29);
		iSlop = Mm(13);
		const TInt top = Mm(38), band = Mm(38);		// the status bar 24 dp = 3.8 mm; the band under it 24 dp
		iWin[ELeft].SetExtent(TPoint(0, top), TSize(iZone, s.iHeight - top));
		iWin[ERight].SetExtent(TPoint(s.iWidth - iZone, top), TSize(iZone, s.iHeight - top));
		iWin[EBottom].SetExtent(TPoint(iZone, s.iHeight - iZone), TSize(s.iWidth - 2 * iZone, iZone));
		iWin[ETop].SetExtent(TPoint(0, 0), TSize(s.iWidth, top));
		iWin[ETopBand].SetExtent(TPoint(iZone, top), TSize(s.iWidth - 2 * iZone, band));
		RDebug::Printf("PH: [etesianedges] screen %dx%d zone %d slop %d top %d px", s.iWidth, s.iHeight, iZone, iSlop, top);
		if (iStripsLive)
			ClearStrips();
		}
	// the strips are alpha windows nobody draws into: a compositing window server shows whatever its buffer holds, which showed as stray one-pixel lines
	// and ticks along the edges. Each is drawn once with fully transparent pixels (after every new size).
	void ClearStrips()
		{
		// only on a compositing (NGA) server: there each strip has a buffer of its own. The classic server draws a window straight
		// into the screen, so the transparent WriteAlpha pixels came out BLACK over the application under the strips (24 px margins
		// on every app, soak v0.4.4). MDisplayControl (KUidDisplayControl 0x10286499) is offered by the NGA client only.
		if (!iDev->GetInterface(0x10286499))
			return;
		CWindowGc* gc = NULL;
		if (iDev->CreateContext(gc) != KErrNone || !gc)
			return;
		for (TInt i = 0; i < ECount; i++)
			{
			gc->Activate(iWin[i]);
			iWin[i].Invalidate();
			iWin[i].BeginRedraw();
			gc->SetDrawMode(CGraphicsContext::EDrawModeWriteAlpha);
			gc->SetPenStyle(CGraphicsContext::ENullPen);
			gc->SetBrushStyle(CGraphicsContext::ESolidBrush);
			gc->SetBrushColor(TRgb(0, 0, 0, 0));
			gc->DrawRect(TRect(TPoint(0, 0), iWin[i].Size()));
			iWin[i].EndRedraw();
			gc->Deactivate();
			}
		delete gc;
		iWs.Flush();
		}
	// the settings of the Etesian shell app (CenRep E7015A01): key 20 edge gestures (absent = on), keys 36 to 39 what each edge does (etdeck.h),
	// key 32 the share of the screen in percent a swipe must cross (50, 40, 30, 20)
	void ReadConfig()
		{
		iCfgOn = ETrue;
		iCfgFar = 50;
		for (TInt i = 0; i < TEtDeck::ESides; i++)
			iCfgDoes[i] = TEtDeck::EAsN9;
		if (!iCfg)
			{
			TRAPD(e, iCfg = CRepository::NewL(TUid::Uid(0xE7015A01)));
			if (e != KErrNone)
				iCfg = NULL;
			}
		CRepository* const r = iCfg;			// stays open: opening it takes longer than a frame
		if (r)
			{
			TInt v = 1;
			if (r->Get(20, v) == KErrNone)
				iCfgOn = v != 0;
			for (TInt i = 0; i < TEtDeck::ESides; i++)
				iCfgDoes[i] = TEtDeck::Does(*r, i);			// the sides are numbered as the strips are
			if (r->Get(32, v) == KErrNone && v >= 20 && v <= 50)
				iCfgFar = v;
			}
		}
	void Apply()
		{
		ReadConfig();
		for (TInt i = 0; i < ECount; i++)
			iWin[i].SetVisible(iEnabled && iCfgOn && !iPassing && !iRowShown);
		iWs.Flush();
		}
	void RunL()
		{
		TWsEvent e;
		iWs.GetEvent(e);
		if (e.Type() == EEventScreenDeviceChanged)
			{
			Geometry();
			Apply();
			}
		else if (e.Type() == EEventPointer)
			{
			iNow = EtTouchTime(e);
			Pointer(e.Handle() - 1, *e.Pointer());
			}
		Listen();
		}
	TInt Inward(const TPoint& aP) const
		{
		switch (iEdge)
			{
			case ELeft: return aP.iX - iStart.iX;
			case ERight: return iStart.iX - aP.iX;
			case EBottom: return iStart.iY - aP.iY;
			default: return aP.iY - iStart.iY;
			}
		}
	TInt Across(const TPoint& aP) const
		{
		const TInt d = (iEdge == ELeft || iEdge == ERight) ? aP.iY - iStart.iY : aP.iX - iStart.iX;
		return d < 0 ? -d : d;
		}
	// far enough from the edge, and more inward than along it: the swipe begins
	TBool Begin(const TPoint& aP)
		{
		const TInt in = Inward(aP);
		if (in <= iSlop || in <= Across(aP))
			return EFalse;
		iGesture = ETrue;
		iTimer->Cancel();
		const TInt does = iCfgDoes[iEdge];
		TTime clock;
		clock.UniversalTime();
		const TInt ms = (TInt)((TUint32)(clock.Int64() / 1000) - iDownAt);
		if (ms > 400)
			RDebug::Printf("PH: [etesianhome] a swipe is seen %d ms after the touch", ms);
		iTaken = (does == TEtDeck::EAsN9 || does == TEtDeck::EEvents || does == TEtDeck::EApps || does == TEtDeck::EPrevious) && iAct.EdgeTake(iEdge, does);
		return ETrue;
		}
	void Pointer(TInt aEdge, const TPointerEvent& aPe)
		{
		const TPoint p = aPe.iParentPosition;
		if (aEdge == ECount)
			{
			ShadePointer(aPe);
			return;
			}
		switch (aPe.iType)
			{
			case TPointerEvent::EButton1Down:
				if (aEdge < 0 || aEdge >= ECount)
					return;
				iAct.EdgeStill();
				iGiven = EFalse;
				iOwnUp = EFalse;
				iTaken = EFalse;
				iEdge = (aEdge == ETopBand) ? (TInt)ETop : aEdge;
				iStart = p;
				iAnchor = p;
				iGesture = EFalse;
				iDone = EFalse;
				iDownAt = iNow;
				iPoints.Reset();
				iPoints.Append(p);
				iLastIn = 0;
				iLastMs = 0;
				iV = 0;
				iTracking = ETrue;
				iRestAt = p;
				iTimer->Cancel();
				iTimer->Start(120000, 120000, TCallBack(RestTick, this));
				break;
			case TPointerEvent::EDrag:
				if (iGiven)
					GiveOn(EFalse, p);
				if (!iTracking)
					return;
				if (iPoints.Count() < 200)
					iPoints.Append(p);
				{
				const TInt inNow = Inward(p), ms = ElapsedMs();
				if (ms - iLastMs >= 30)
					{
					iV = (inNow - iLastIn) * 1000 / (ms - iLastMs);		// px/s, inward
					iLastIn = inNow;
					iLastMs = ms;
					}
				if (iTaken && !iDone)
					iAct.EdgeTo(inNow - iSlop);
				else if (iGesture && iEdge == ETop && !iDone && iCfgDoes[ETop] == TEtDeck::EAsN9)
					Darken(inNow);
				}
				if (!iGesture && !iDone && !Begin(p) && Across(p) > 2 * iSlop)
					Pass(ETrue);						// along the edge: a scroll or a drag for the application
				if (iGesture && iEdge == EBottom && !iDone)
					{
					// hold still for 500 ms (within the slop) anywhere on the swipe up: the peek; moving starts the wait again
					const TInt dx = p.iX - iAnchor.iX, dy = p.iY - iAnchor.iY;
					if (dx * dx + dy * dy > iSlop * iSlop)
						{
						iAnchor = p;
						StartHold();
						}
					else if (!iTimer->IsActive())
						StartHold();
					}
				break;
			case TPointerEvent::EButton1Up:
				if (iOwnUp)						// the one Pass() sent, the finger is still down
					{
					iOwnUp = EFalse;
					return;
					}
				if (iGiven)
					GiveOn(ETrue, p);
				if (!iTracking)
					return;
				iTimer->Cancel();
				if (!iGesture && !iDone && !iRowShown)
					Begin(p);						// so quick that no movement was reported before
				if (iRowShown)
					{
					// let go on an icon: it opens; anywhere else the app rests on the row until a tap
					const TInt h = iAct.EdgeRowHit(iAct.EdgeRowStrip(iScreen), p);
					if (h >= 0)
						{
						HideShade();
						iAct.EdgeRowLaunch(h);
						}
					iTracking = EFalse;
					iGesture = EFalse;
					return;
					}
				if (iGesture && !iDone)
					Finish(p);
				else if (!iDone)
					Pass(EFalse);
				iTracking = EFalse;
				iGesture = EFalse;
				break;
			default:
				break;
			}
		}
	// a finger that stays where it is does not swipe: the key under it (the lowest part of every bar lies in the zone) shows that it is pressed, and a long press works
	static TInt RestTick(TAny* aThis)
		{
		CEtEdges* s = static_cast<CEtEdges*>(aThis);
		if (!s->iTracking || s->iGesture || s->iDone)
			{
			s->iTimer->Cancel();
			return 0;
			}
		const TPoint p = s->iPoints.Count() ? s->iPoints[s->iPoints.Count() - 1] : s->iStart;
		const TPoint d = p - s->iRestAt;
		s->iRestAt = p;
		if (d.iX * d.iX + d.iY * d.iY <= s->iSlop * s->iSlop / 4)
			s->Pass(ETrue);					// starts the timer again for the strips to come back
		return 0;
		}
	void StartHold()
		{
		iTimer->Cancel();
		iTimer->Start(500000, 500000, TCallBack(HoldTick, this));
		}
	static TInt HoldTick(TAny* aThis)
		{
		CEtEdges* s = static_cast<CEtEdges*>(aThis);
		s->iTimer->Cancel();
		if (s->iTracking && s->iGesture && !s->iDone)
			{
			s->iDone = ETrue;
			RDebug::Printf("PH: [etesianedges] bottom swipe + hold: the app row");
			if (s->iTaken)
				{
				s->iTaken = EFalse;
				s->iAct.EdgeLetGo(EFalse);			// the application rests on the row
				}
			s->ShowRow();
			}
		return 0;
		}
	// letting go: commit past half the screen (N9, or the share the user has chosen), or on a quick flick (900 dp/s = 143 mm/s) inward once past 8%; moving back towards the edge
	// faster than 300 dp/s (47.7 mm/s) always cancels. A side set as Back (setting) fires Back past 40 dp (6.4 mm) instead of minimising.
	void Finish(const TPoint& aP)
		{
		iDone = ETrue;
		const TInt in = Inward(aP);
		const TInt span = (iEdge == EBottom || iEdge == ETop) ? iScreen.iHeight : iScreen.iWidth;
		const TInt ms = ElapsedMs() < 1 ? 1 : ElapsedMs();
		const TInt perSec = in * 1000 / ms;
		if (ElapsedMs() - iLastMs > 100)
			iV = 0;							// the finger stood still before it was lifted
		const TInt pxPerMm = Mm(10);
		const TBool taken = iTaken;
		iTaken = EFalse;
		if (!taken)
			HideShade();
		if (iV < -pxPerMm * 48)
			{
			RDebug::Printf("PH: [etesianedges] edge %d: moving back, cancelled", iEdge);
			if (taken)
				iAct.EdgeLetGo(EFalse);
			return;
			}
		if (iCfgDoes[iEdge] == TEtDeck::EBack)
			{
			if (in >= pxPerMm * 64 / 10)
				{
				RDebug::Printf("PH: [etesianedges] edge %d: Back", iEdge);
				SendBack();
				}
			return;
			}
		// (a screen can report a wrong size in millimetres: never more than 900 units of the design, whose short side has 320)
		const TInt least = Min(pxPerMm * 143, Min(iScreen.iWidth, iScreen.iHeight) * 900 / 320);
		const TBool fast = perSec > least || iV > least;
		const TBool commit = fast ? in * 100 > span * 8 : in * 100 > span * iCfgFar;
		RDebug::Printf("PH: [etesianedges] edge %d inward %d of %d in %d ms, last %d px/s: %s", iEdge, in, span, ms, iV, commit ? "commit" : "spring back");
		if (taken)
			{
			iAct.EdgeLetGo(commit);
			return;
			}
		if (!commit)
			return;
		if (iCfgDoes[iEdge] != TEtDeck::EAsN9)
			iAct.EdgeDoes(iCfgDoes[iEdge]);
		else if (iEdge == ETop)
			CloseFront();
		else
			iAct.EdgeMinimise();
		}
	void CloseFront()
		{
		const TInt fg = iWs.GetFocusWindowGroup();
		if (fg <= 0 || fg == iHomeWg || fg == iGroup.Identifier())
			return;
		CApaWindowGroupName* n = NULL;
		TRAPD(e, n = CApaWindowGroupName::NewL(iWs, fg));
		if (e != KErrNone)
			return;
		const TBool sys = n->IsSystem();
		delete n;
		if (sys)
			return;
		TApaTask t(iWs);
		t.SetWgId(fg);
		t.EndTask();
		RDebug::Printf("PH: [etesianedges] top swipe: closing window group %d", fg);
		iAct.EdgeClosed();
		}
	TInt ElapsedMs() const { return (TInt)(iNow - iDownAt); }		// from the touch to the event that is handled
	void SendBack()
		{
		TRawEvent ev;
		ev.Set(TRawEvent::EKeyDown, EStdKeyDevice1);			// the right soft key = Back
		iWs.SimulateRawEvent(ev);
		ev.Set(TRawEvent::EKeyUp, EStdKeyDevice1);
		iWs.SimulateRawEvent(ev);
		iWs.Flush();
		}
	// the shade: black at aAlpha (0..255) over everything; aRow also draws the first row of the grid on top (the hold)
	void DrawShade(TInt aAlpha, TBool aRow, const TPoint& aAt = TPoint())
		{
		CWindowGc* gc = NULL;
		if (iDev->CreateContext(gc) != KErrNone || !gc)
			return;
		gc->Activate(iShade);
		iShade.SetExtent(aAt, iScreen);
		iShade.Invalidate();
		iShade.BeginRedraw();
		gc->SetDrawMode(CGraphicsContext::EDrawModeWriteAlpha);
		gc->SetPenStyle(CGraphicsContext::ENullPen);
		gc->SetBrushStyle(CGraphicsContext::ESolidBrush);
		gc->SetBrushColor(TRgb(0, 0, 0, aAlpha));
		gc->DrawRect(TRect(TPoint(0, 0), iScreen));
		gc->SetDrawMode(CGraphicsContext::EDrawModePEN);
		if (aRow)
			iAct.EdgeDrawRow(*gc, iAct.EdgeRowStrip(iScreen));
		iShade.EndRedraw();
		gc->Deactivate();
		delete gc;
		iWs.Flush();
		}
public:
	// the shade lies on a closing application and goes down with it
	void Follow(TInt aFar, TInt aShare)
		{
		const TInt a = 179 * aShare / 1024;
		iShade.SetPosition(TPoint(0, aFar));
		if (iShadeOn && a / 4 == iShadeAlpha / 4)
			{
			iWs.Flush();
			return;
			}
		iShadeAlpha = a;
		if (!iShadeOn)
			iShade.SetVisible(ETrue);
		iShadeOn = ETrue;
		DrawShade(a, EFalse, TPoint(0, aFar));
		}
	// the application that is uncovered comes out of the dark, as the home screen does (a window that only moves shows nothing of it until something
	// is drawn: each step draws the shade)
	void Over(const TRect& aSeen, TInt aShare)
		{
		Dark(TPoint(aSeen.iTl.iX > 0 ? aSeen.iTl.iX : aSeen.iBr.iX - iScreen.iWidth, aSeen.iTl.iY > 0 ? aSeen.iTl.iY : aSeen.iBr.iY - iScreen.iHeight), aShare);
		}
	void Dark(const TPoint& aAt, TInt aShare)
		{
		iShadeAlpha = 191 * (1024 - aShare) / 1024;
		if (!iShadeOn)
			iShade.SetVisible(ETrue);
		iShadeOn = ETrue;
		DrawShade(iShadeAlpha, EFalse, aAt);
		}
	void Unfollow() { if (!iRowShown) HideShade(); }
	TBool Tracking() const { return iTracking; }
private:
	// a closing app darkens the further it is pulled down: 0.7 black at the bottom of the screen
	void Darken(TInt aInward)
		{
		const TInt a = aInward < 0 ? 0 : (aInward > iScreen.iHeight ? iScreen.iHeight : aInward) * 179 / iScreen.iHeight;
		if (a / 8 == iShadeAlpha / 8 && iShadeOn)
			return;
		iShadeAlpha = a;
		iShadeOn = ETrue;
		iShade.SetVisible(ETrue);
		DrawShade(a, EFalse);
		}
	void ShowRow()
		{
		iRowShown = ETrue;
		iShadeOn = ETrue;
		iShadeAlpha = 140;
		iShade.SetVisible(ETrue);
		DrawShade(140, ETrue);			// the app falls into shadow: 55 % black
		Apply();
		}
	void HideShade()
		{
		if (iShadeOn || iRowShown)
			{
			iShade.SetVisible(EFalse);
			iWs.Flush();
			}
		iShadeOn = EFalse;
		iRowShown = EFalse;
		iShadeAlpha = -100;
		}
	// the shade is itself pointer-reactive only while the row rests (the finger that held it is on the bottom strip)
	void ShadePointer(const TPointerEvent& aPe)
		{
		if (!iRowShown || aPe.iType != TPointerEvent::EButton1Up)
			return;
		const TInt h = iAct.EdgeRowHit(iAct.EdgeRowStrip(iScreen), aPe.iParentPosition);
		HideShade();
		Apply();
		if (h >= 0)
			iAct.EdgeRowLaunch(h);
		}
	// raw events are in the digitiser's (portrait) coordinates: a landscape screen mode is the portrait one turned (as the compositor's FilterPointer reads them)
	TPoint Digitiser(const TPoint& aP) const
		{
		if (iScreen.iWidth > iScreen.iHeight)
			return TPoint(iScreen.iHeight - 1 - aP.iY, aP.iX);
		return aP;
		}
	// not a gesture: the strips step aside and the pointer sequence goes to what is under them
	// the strips are back while the finger given to an application is still down, and its window does not hold the pointer (few but ours do): they
	// go away again, and the application gets the end it missed
	void GiveOn(TBool aUp, const TPoint& aP)
		{
		iPassing = ETrue;
		Apply();
		if (aUp)
			{
			iGiven = EFalse;
			TRawEvent ev;
			ev.Set(TRawEvent::EButton1Down, Digitiser(aP).iX, Digitiser(aP).iY);
			iWs.SimulateRawEvent(ev);
			ev.Set(TRawEvent::EButton1Up, Digitiser(aP).iX, Digitiser(aP).iY);
			iWs.SimulateRawEvent(ev);
			iWs.Flush();
			}
		iTimer->Cancel();
		iTimer->Start(400000, 400000, TCallBack(BackTick, this));
		}
	void Pass(TBool aMoved)
		{
		if (iDone)
			return;
		iDone = ETrue;
		iPassing = ETrue;
		Apply();
		TRawEvent ev;
		const TPoint s0 = iPoints.Count() ? iPoints[0] : iStart;
		if (aMoved)
			{
			// the finger is down and the strip holds the pointer, hidden or not: an up of its own, which the strip does not look at any more, sets it free
			iTracking = EFalse;
			iGiven = ETrue;
			iOwnUp = ETrue;
			ev.Set(TRawEvent::EButton1Up, Digitiser(s0).iX, Digitiser(s0).iY);
			iWs.SimulateRawEvent(ev);
			}
		ev.Set(TRawEvent::EPointerMove, Digitiser(s0).iX, Digitiser(s0).iY);
		iWs.SimulateRawEvent(ev);
		ev.Set(TRawEvent::EButton1Down, Digitiser(s0).iX, Digitiser(s0).iY);
		iWs.SimulateRawEvent(ev);
		if (aMoved)
			{
			// the finger is still down: its path so far is replayed, the rest of it (and the up) goes straight to the application
			for (TInt i = 1; i < iPoints.Count(); i++)
				{
				ev.Set(TRawEvent::EPointerMove, Digitiser(iPoints[i]).iX, Digitiser(iPoints[i]).iY);
				iWs.SimulateRawEvent(ev);
				}
			}
		else
			{
			// a tap: the up follows after a real finger's 100 ms
			iUpAt = s0;
			iUpPending = ETrue;
			}
		iWs.Flush();
		iTimer->Cancel();
		iTimer->Start(iUpPending ? 100000 : 400000, 400000, TCallBack(BackTick, this));
		}
	static TInt BackTick(TAny* aThis)
		{
		CEtEdges* s = static_cast<CEtEdges*>(aThis);
		s->iTimer->Cancel();
		if (s->iUpPending)
			{
			s->iUpPending = EFalse;
			TRawEvent ev;
			ev.Set(TRawEvent::EButton1Up, s->Digitiser(s->iUpAt).iX, s->Digitiser(s->iUpAt).iY);
			s->iWs.SimulateRawEvent(ev);
			s->iWs.Flush();
			s->iTimer->Start(300000, 300000, TCallBack(BackTick, s));
			return 0;
			}
		s->iPassing = EFalse;
		s->Apply();
		return 0;
		}
private:
	MEtEdgeActions& iAct;
	TBool iTaken = EFalse;					// the application in front is on the finger
	TInt iHomeWg;
	RWsSession iWs;
	CWsScreenDevice* iDev = NULL;
	RWindowGroup iGroup;
	RWindow iWin[ECount];
	CPeriodic* iTimer = NULL;
	RArray<TPoint> iPoints;
	TBool iOwnUp = EFalse;
	TBool iGiven = EFalse;				// the finger that went down on a strip belongs to the application now
	TPoint iRestAt;						// where the finger was at the last look
	TSize iScreen;
	TBool iStripsLive = EFalse;
	TInt iMode = -1, iZone = 20, iSlop = 8, iEdge = 0;
	TPoint iStart, iAnchor, iUpAt;
	TBool iUpPending = EFalse;
	RWindow iShade;
	TBool iShadeOn = EFalse, iRowShown = EFalse, iCfgOn = ETrue;
	CRepository* iCfg = NULL;
	TInt iShadeAlpha = -100, iCfgDoes[TEtDeck::ESides] = {}, iCfgFar = 50, iLastIn = 0, iLastMs = 0, iV = 0;
	TUint32 iNow = 0, iDownAt = 0;
	TBool iEnabled = EFalse, iPassing = EFalse, iTracking = EFalse, iGesture = EFalse, iDone = EFalse;
	};

// ---- the lock screen layer (guide 20-phone, 23-phone-behaviour; audit item 5). The stock key guard (SysAp) stays the lock: the keys, the timing, the
// device-lock code. While it is enabled this layer, a hidden always-in-front window group ABOVE the key guard (priority 20000), shows the Etesian lock
// screen: the clock block, the newest notification cards (missed calls, unread messages: what Events reads) and "Swipe sideways to unlock". A swipe in
// any direction past 35 % of the screen asks the key guard to open (RAknKeylock2). If this process dies the stock lock is simply what is left.
class MEtLockSource
	{
public:
	virtual void LockRefresh() = 0;
	virtual TInt LockCardCount() = 0;
	virtual TInt LockCount(TInt aKind) = 0;			// how many of a kind (CEtEvent::TKind)
	virtual void LockCard(TInt aI, TDes& aTitle, TDes& aSub) = 0;
	virtual void LockCardIcon(CBitmapContext& aGc, TInt aI, const TRect& aR) = 0;
	virtual void LockNext(TDes& aText) = 0;			// the next alarm or appointment, or nothing
	virtual CEtMusic* LockMusic() = 0;
	virtual void LockBehind(TInt aShare, const TRect& aSeen) = 0;		// what the layer leaves free; aShare 0 (dark) .. 1024 (the layer is gone)
	virtual void LockBehindEnd() = 0;
	virtual CEtWeather* LockWeather() = 0;
	};

// the lock screen's wallpaper: the user's own picture (C:\data\etesian\wallpaper.jpg or .png) if there is one, else the package's default
// (resource\etesian\wallpapers\etesian-blue.png on the drive it was installed to; tools/gen_wallpapers.py makes them). Decoded once with the image
// converter into a bitmap the lock screen draws under its text; while it decodes (or when there is none) the screen stays black.
class CEtWallpaper : public CActive
	{
public:
	CEtWallpaper(TCallBack aReady) : CActive(EPriorityLow), iReady(aReady) { CActiveScheduler::Add(this); }
	~CEtWallpaper()
		{
		Cancel();
		delete iDec;
		delete iBmp;
		iFs.Close();
		}
	void Start()
		{
		if (iFs.Connect() != KErrNone)
			return;
		TFileName path;
		if (!Find(path))
			{
			RDebug::Printf("PH: [etesianlock] no wallpaper: black");
			return;
			}
		TRAPD(err, StartL(path));
		if (err != KErrNone)
			{
			RDebug::Print(_L("PH: [etesianlock] wallpaper %S: %d"), &path, err);
			Release();
			}
		}
	const CFbsBitmap* Bitmap() const { return iDone ? iBmp : NULL; }
private:
	TBool Find(TFileName& aPath)
		{
		_LIT(KUserJpg, "C:\\data\\etesian\\wallpaper.jpg");
		_LIT(KUserPng, "C:\\data\\etesian\\wallpaper.png");
		TEntry e;
		if (iFs.Entry(KUserJpg, e) == KErrNone) { aPath = KUserJpg; return ETrue; }
		if (iFs.Entry(KUserPng, e) == KErrNone) { aPath = KUserPng; return ETrue; }
		for (TInt d = EDriveA; d <= EDriveZ; d++)
			{
			aPath.Format(_L("%c:\\resource\\etesian\\wallpapers\\etesian-blue.png"), 'A' + d);
			if (iFs.Entry(aPath, e) == KErrNone)
				return ETrue;
			}
		return EFalse;
		}
	void StartL(const TDesC& aPath)
		{
		iDec = CImageDecoder::FileNewL(iFs, aPath, CImageDecoder::EOptionAlwaysThread);
		iBmp = new (ELeave) CFbsBitmap;
		User::LeaveIfError(iBmp->Create(iDec->FrameInfo(0).iOverallSizeInPixels, EColor16MU));
		iDec->Convert(&iStatus, *iBmp, 0);
		SetActive();
		RDebug::Print(_L("PH: [etesianlock] wallpaper %S"), &aPath);
		}
	void Release()
		{
		delete iDec; iDec = NULL;
		delete iBmp; iBmp = NULL;
		}
	void RunL()
		{
		delete iDec; iDec = NULL;
		if (iStatus.Int() != KErrNone)
			{
			RDebug::Printf("PH: [etesianlock] wallpaper decode failed %d: black", iStatus.Int());
			Release();
			return;
			}
		iDone = ETrue;
		iReady.CallBack();
		}
	void DoCancel() { if (iDec) iDec->Cancel(); }
	TCallBack iReady;
	RFs iFs;
	CImageDecoder* iDec = NULL;
	CFbsBitmap* iBmp = NULL;
	TBool iDone = EFalse;
	};

class CEtLock : public CActive
	{
public:
	static CEtLock* NewL(MEtLockSource& aSrc)
		{
		CEtLock* l = new (ELeave) CEtLock(aSrc);
		CleanupStack::PushL(l);
		l->ConstructL();
		CleanupStack::Pop(l);
		return l;
		}
	~CEtLock()
		{
		Cancel();
		if (iStandby)
			iLight.Off();
		delete iWallFit;
		delete iWall;
		delete iPoll;
		delete iFrames;
		iKl.Close();
		iWin.Close();
		iGroup.Close();
		if (iDev)
			{
			for (TInt i = 0; i < KFaces; i++)
				if (iF[i])
					iDev->ReleaseFont(iF[i]);
			}
		delete iDev;
		iWs.Close();
		}
	void Lock()
		{
		iKl.EnableKeyLock();
		RDebug::Printf("PH: [etesianlock] locked by the user");
		}
	TBool Shown() const { return iShown; }
	void Renew()
		{
		iDrawn = EFalse;
		Redraw();
		}
private:
	CEtLock(MEtLockSource& aSrc) : CActive(EPriorityStandard), iSrc(aSrc) {}
	void ConstructL()
		{
		CActiveScheduler::Add(this);
		User::LeaveIfError(iWs.Connect());
		iDev = new (ELeave) CWsScreenDevice(iWs);
		User::LeaveIfError(iDev->Construct());
		iGroup = RWindowGroup(iWs);
		User::LeaveIfError(iGroup.Construct(0x4C4F434B, EFalse));
		iGroup.EnableReceiptOfFocus(EFalse);
		iGroup.SetOrdinalPosition(0, 20000);						// above the key guard (always-at-front + 1) and the cap server backdrop (10000)
		CApaWindowGroupName* gn = CApaWindowGroupName::NewLC(iWs, iGroup.Identifier());
		gn->SetHidden(ETrue);
		gn->SetSystem(ETrue);
		gn->SetWindowGroupName(iGroup);
		CleanupStack::PopAndDestroy(gn);
		iWin = RWindow(iWs);
		User::LeaveIfError(iWin.Construct(iGroup, 1));
		iWin.SetBackgroundColor(TRgb(0, 0, 0));
		iWin.SetPointerGrab(ETrue);
		iWin.PointerFilter(EPointerFilterDrag | EPointerFilterMove | EPointerFilterEnterExit, 0);
		Geometry();
		iWin.Activate();
		iWin.SetVisible(EFalse);
		User::LeaveIfError(iKl.Connect());
		iFrames = CEtFrames::NewL(CActive::EPriorityHigh);
		iPoll = CPeriodic::NewL(CActive::EPriorityLow);
		iPoll->Start(700000, 700000, TCallBack(PollTick, this));
		iWall = new (ELeave) CEtWallpaper(TCallBack(WallpaperReady, this));
		iWall->Start();
		Listen();
		}
	static TInt WallpaperReady(TAny* aSelf)
		{
		CEtLock* self = static_cast<CEtLock*>(aSelf);
		self->iDrawn = EFalse;
		if (self->iShown)
			self->Redraw();
		return 0;
		}
	void Listen()
		{
		iWs.EventReady(&iStatus);
		SetActive();
		}
	void DoCancel()
		{
		iWs.EventReadyCancel();
		}
	TInt Sc(TInt aDp) const { const TInt u = iScreen.iWidth < iScreen.iHeight ? iScreen.iWidth : iScreen.iHeight; return (aDp * u + 160) / 320; }
	// the layer's window group lays out in its own screen mode: it follows the mode in effect, as the home's strips do (a landscape application in
	// front keeps the screen in landscape under the key guard; laid out in the portrait mode it was made in, the layer showed turned and cut)
	void SyncMode()
		{
		const TInt mode = NativeMode(*iDev);
		if (mode != iMode)
			{
			iMode = mode;
			UseNativeMode(*iDev);
			RDebug::Printf("PH: [etesianlock] screen mode %d", mode);
			}
		}
	void Geometry()
		{
		SyncMode();
		iScreen = iDev->SizeInPixels();
		iWin.SetExtent(TPoint(0, 0), iScreen);
		for (TInt i = 0; i < KFaces; i++)
			{
			if (iF[i])
				iDev->ReleaseFont(iF[i]);
			iF[i] = NULL;
			}
		// Fira Sans (the image's typeface): the clock 48 dp light (guide: display 48), the date 21 light, the card title 16 regular, the card text and the hint 14 regular;
		// the standby screen's clock 66 light and its lines 15 regular
		static const TInt px[KFaces] = { 48, 21, 16, 14, 66, 15 };
		for (TInt i = 0; i < KFaces; i++)
			{
			TFontSpec spec = EtFontSpec(i < 2 || i == 4 ? _L("Fira Sans Light") : _L("Fira Sans"), Sc(px[i]));
			CFont* f = NULL;
			if (iDev->GetNearestFontInPixels(f, spec) == KErrNone)
				iF[i] = f;
			}
		}
	static TInt PollTick(TAny* aThis)
		{
		CEtLock* self = static_cast<CEtLock*>(aThis);
		// a call or an alarm that rings stands under this layer: it steps aside for it and is back afterwards
		if (Urgent())
			{
			if (self->iShown)
				{
				self->Hide();
				self->iAside = ETrue;
				RDebug::Printf("PH: [etesianlock] aside for a call or an alarm");
				}
			return 0;
			}
		if (self->iAside)
			{
			self->iAside = EFalse;
			self->Show();
			}
		if (self->iStandby)
			{
			self->StandbyTick();
			return 0;
			}
		const TBool locked = self->iKl.IsKeyLockEnabled() || HasCode();
		TInt on = 1;
		HAL::Get(HAL::EDisplayState, on);
		if (on == 0)
			{
			// the display is off: nothing is drawn (a redraw every tick kept the phone busy). The lock follows the blank, as on the N9: an inactivity
			// blank locks the phone just as the power key does.
			self->iAsking = EFalse;
			if (!self->iDispOff)
				{
				self->iDispOff = ETrue;
				if (!locked && !self->iShown)
					{
					self->iKl.EnableKeyLock();
					RDebug::Printf("PH: [etesianlock] the screen blanked: locked");
					}
				}
			if (locked && !self->iShown)
				self->Show();
			if (self->iShown && self->iWantStandby && TEtStandbyLight::Charge())
				self->Standby();
			return 0;
			}
		if (self->iDispOff)
			{
			self->iDispOff = EFalse;
			self->iDrawn = EFalse;				// the display is back: draw the layer again once
			}
		if (!locked)
			self->iAsking = EFalse;
		if (locked && !self->iShown && !self->iAsking)
			self->Show();
		else if (self->iShown)
			{
			// the layer stays up until the swipe, also when the system lifted the lock (the power key wakes the phone and lifts it); locking again here
			// would blank the display again. The picture is renewed every fifth tick (a window the server redrew would stay the background colour).
			if (++self->iTick % 5 == 0)
				{
				self->iDrawn = EFalse;
				if (self->iSrc.LockMusic())
					self->iSrc.LockMusic()->Check(self->iWs);
				}
			if (NativeMode(*self->iDev) != self->iMode)
				{
				self->Geometry();				// the mode changed under the layer (an application turned the screen): lay out again
				self->iLastMin = -1;
				self->iDrawn = EFalse;
				}
			self->Redraw();
			}
		return 0;
		}
	static TBool Urgent()
		{
		static const TUid KCoreUis = { 0x101F8767 }, KCalls = { 0x102029AC };	// KCoreAppUIsDisableKeyguard: an alarm rings; KCTsyCallState: a call
		TInt v = 0;
		if (RProperty::Get(KCoreUis, 0x102, v) == KErrNone && v == 2)
			return ETrue;
		return RProperty::Get(KCalls, 1, v) == KErrNone && v > 1;
		}
	// ---- the standby screen (etstandby.h): what a locked phone on its charger shows instead of going dark, where the settings say so (CenRep E7015A01
	// key 25, off by default). A touch, a key or anything else that wakes the phone brings the lock screen back, and so does taking it off the charger
	TBool StandbySetting()
		{
		TInt v = 0;
		CRepository* r = NULL;
		TRAPD(e, r = CRepository::NewL(TUid::Uid(0xE7015A01)));
		if (e == KErrNone && r)
			{
			if (r->Get(25, v) != KErrNone)
				v = 0;
			iStyle.Read(*r);
			}
		delete r;
		return v != 0;
		}
	void Standby()
		{
		iStandby = ETrue;
		iDarkNow = EFalse;
		iStandbyTicks = iAsked = 0;
		iIdle = 0;
		iMusicBox = TRect();
		iDrawn = EFalse;
		Redraw();								// first the black picture, then the light
		iLight.On();
		RDebug::Printf("PH: [etesianlock] standby screen");
		}
	void Awake(const char* aWhy)
		{
		if (!iStandby)
			return;
		iStandby = EFalse;
		iDrawn = EFalse;
		if (iShown)
			Redraw();
		iLight.Off();
		RDebug::Printf("PH: [etesianlock] standby screen left: %s", aWhy);
		}
	void StandbyTick()
		{
		iStandbyTicks++;
		if (!TEtStandbyLight::Charge())
			{
			Awake("off the charger");
			return;
			}
		// the time without use starts again with every key and touch, also with those that go to somebody else (the power key)
		const TInt idle = User::InactivityTime().Int();
		if (iStandbyTicks > 4 && idle < iIdle)
			{
			Awake("in use");
			return;
			}
		iIdle = idle;
		// the night hours without a light: the request for it is given back, the system switches the display off after its usual time
		TTime now;
		now.HomeTime();
		const TBool dark = iStyle.iNight == EEtNightDark && TEtStandbyStyle::IsNight(now.DateTime().Hour() * 60 + now.DateTime().Minute());
		if (!dark != !iDarkNow)
			{
			iDarkNow = dark;
			iDrawn = EFalse;
			iAsked = 0;
			if (dark)
				iLight.Off();
			else
				iLight.On();
			RDebug::Printf("PH: [etesianlock] standby: %s", dark ? "dark for the night" : "the night is over");
			}
		if (dark)
			{
			Redraw();
			return;
			}
		if (TEtStandbyLight::Lit())
			{
			iAsked = 0;
			iLight.Dim();
			}
		else if (iStandbyTicks % 4 == 0)
			{
			if (++iAsked > 3)
				{
				iWantStandby = EFalse;			// nobody answers: dark, as without it, until the next lock
				Awake("the light stays off");
				return;
				}
			iLight.Again();
			}
		if (NativeMode(*iDev) != iMode)
			{
			Geometry();
			iDrawn = EFalse;
			}
		else if (iStandbyTicks % 40 == 0)
			iDrawn = EFalse;					// a window the server redrew would stay empty until the next minute
		Redraw();
		}
	void DrawStandby(CWindowGc& aGc, TTime aNow, TInt aMinute)
		{
		if (iDarkNow)
			return;
		TBuf<16> time;
		TRAP_IGNORE(aNow.FormatL(time, _L("%J%:1%T")));
		TEtStandbyBlock b;
		b.iUnit = Min(iScreen.iWidth, iScreen.iHeight);
		b.iClock = iF[4];
		b.iLine = iF[5];
		b.iTime.Set(time);
		if (iStyle.iNight == EEtNightRed && TEtStandbyStyle::IsNight(aMinute))
			{
			b.iColour = TEtStandbyStyle::Colour(4);		// the clock alone
			b.iBattery = EFalse;
			}
		else
			{
			b.iColour = TEtStandbyStyle::Colour(iStyle.iColour);
			b.iPercent = TEtStandbyLight::Percent();
			b.iCharge = TEtStandbyLight::Charge();
			for (TInt i = 0; i < KEtStandbyCounts; i++)
				b.iCount[i] = iSrc.LockCount(CEtEvent::EMissed + i);
			StandbyRows(b, aNow);
			}
		b.Draw(aGc, iShapes, iScreen, aMinute);
		}
	void StandbyRows(TEtStandbyBlock& aB, TTime aNow)
		{
		const TInt look = iStyle.iLook;
		TBuf<TEtStandbyBlock::KRowLength> s;
		if (look == EEtStandbyBoard || look == EEtStandbyAll)
			{ TRAP_IGNORE(aNow.FormatL(s, _L("%F%E %*D %N %Y"))); }
		else
			{ TRAP_IGNORE(aNow.FormatL(s, _L("%F%*E %*D %*N"))); }
		aB.Add(s);
		if (look == EEtStandbySky || look == EEtStandbyAll)
			{
			aB.iSky = iSrc.LockWeather();
			aB.AddSky();
			}
		if (look != EEtStandbyBoard && look != EEtStandbyAll)
			return;
		if (look == EEtStandbyBoard)
			{
			aB.iAlign = TEtStandbyBlock::ERight;
			if (aB.iPercent >= 0)
				{
				s.Format(_L("Battery: %d%%"), aB.iPercent);
				aB.Add(s);
				aB.AddBar();
				}
			}
		const CEtMusic* const music = iSrc.LockMusic();
		if (music && music->Playing())
			{
			s.Copy(music->Artist().Left(s.MaxLength() / 2));
			if (s.Length())
				s.Append(_L(" \x2013 "));
			s.Append(music->Title().Left(s.MaxLength() - s.Length()));
			aB.Add(s);
			}
		else
			aB.Add(_L("No media"));
		if (look != EEtStandbyAll)
			return;
		if (aB.iPercent >= 0)
			{
			s.Format(_L("%d%% "), aB.iPercent);
			s.Append(aB.iCharge == 4 ? _L("Full") : aB.iCharge == 1 ? _L("Charging") : _L("On the charger"));
			aB.Add(s);
			}
		iSrc.LockNext(s);
		aB.Add(s);
		const TInt minutes = TInt(User::NTickCount() / 60000u);
		if (minutes >= 24 * 60)
			s.Format(_L("Up %d d %d h"), minutes / 1440, minutes / 60 % 24);
		else
			s.Format(_L("Up %d h %d min"), minutes / 60, minutes % 60);
		aB.Add(s);
		TVolumeInfo v;
		if (CEikonEnv::Static()->FsSession().Volume(v, EDriveC) == KErrNone && v.iSize > 0)
			{
			s.Format(_L("Storage %d / %d MB"), TInt((v.iSize - v.iFree) >> 20), TInt(v.iSize >> 20));
			aB.Add(s);
			}
		}
	void Show()
		{
		iShown = ETrue;
		if (TEtHand::Now() > 0)
			TEtHand::Set(0);			// a locked phone shows its whole screen
		iWantStandby = StandbySetting();
		iSrc.LockRefresh();
		if (iSrc.LockMusic())
			iSrc.LockMusic()->Check(iWs);
		Geometry();			// the screen mode can differ from the one the layer was made in (the lock turns the phone to portrait)
		iLastMin = -1;
		iDrawn = EFalse;
		iGroup.EnableReceiptOfFocus(ETrue);				// the keys are for nobody while the phone is locked
		iGroup.SetOrdinalPosition(0, 20000);
		iWin.SetVisible(ETrue);
		Redraw();
		RDebug::Printf("PH: [etesianlock] shown (%d cards)", iSrc.LockCardCount());
		}
	// this layer has the keys, not the key guard: it asks the system program for the lights
	void LightsOn()
		{
		TInt wg = 0;
		CApaWindowGroupName::FindByAppUid(TUid::Uid(0x100058F3), iWs, wg);
		if (!wg)
			return;
		TWsEvent e;
		e.SetType(EEikSecurityQueryLights);		// until the usual time-out; EEikKeyLockLightsOnRequest gives 1.5 s, too short for a swipe
		e.SetTimeNow();
		iWs.SendEventToWindowGroup(wg, e);
		}
	void Hide()
		{
		iShown = EFalse;
		Awake("the lock screen goes");
		iWin.SetVisible(EFalse);
		InPlace();
		iGroup.EnableReceiptOfFocus(EFalse);
		iWs.Flush();
		RDebug::Printf("PH: [etesianlock] hidden");
		}
	void Redraw()
		{
		TTime now;
		now.HomeTime();
		TDateTime dt = now.DateTime();
		const TInt key = dt.Hour() * 60 + dt.Minute();
		if (key == iLastMin && iDrawn)
			return;
		iLastMin = key;
		iDrawn = ETrue;
		CWindowGc* gc = NULL;
		if (iDev->CreateContext(gc) != KErrNone || !gc)
			return;
		gc->Activate(iWin);
		iWin.Invalidate();
		iWin.BeginRedraw();
		gc->SetPenStyle(CGraphicsContext::ENullPen);
		gc->SetBrushStyle(CGraphicsContext::ESolidBrush);
		gc->SetBrushColor(TRgb(0, 0, 0));
		gc->DrawRect(TRect(TPoint(0, 0), iScreen));
		if (iStandby)
			{
			DrawStandby(*gc, now, key);
			iWin.EndRedraw();
			gc->Deactivate();
			delete gc;
			iWs.Flush();
			return;
			}
		gc->SetBrushStyle(CGraphicsContext::ENullBrush);		// text is drawn without a background (a stale brush colour filled the text areas)
		if (const CFbsBitmap* wp = iWall ? iWall->Bitmap() : NULL)
			{
			// cover the screen: the largest centred part of the picture with the screen's shape, scaled to it
			const TSize bs = wp->SizeInPixels();
			TRect src(TPoint(0, 0), bs);
			if ((TInt64)bs.iWidth * iScreen.iHeight > (TInt64)bs.iHeight * iScreen.iWidth)
				{
				const TInt cw = (TInt)((TInt64)bs.iHeight * iScreen.iWidth / iScreen.iHeight);
				src = TRect(TPoint((bs.iWidth - cw) / 2, 0), TSize(cw, bs.iHeight));
				}
			else
				{
				const TInt ch = (TInt)((TInt64)bs.iWidth * iScreen.iHeight / iScreen.iWidth);
				src = TRect(TPoint(0, (bs.iHeight - ch) / 2), TSize(bs.iWidth, ch));
				}
			if (!iWallFit || iWallFit->SizeInPixels() != iScreen)
				{
				delete iWallFit;
				iWallFit = NULL;
				TRAP_IGNORE(iWallFit = EtScale::NewL(*wp, src, iScreen));
				}
			if (iWallFit)
				gc->BitBlt(TPoint(0, 0), iWallFit);
			else
				gc->DrawBitmap(TRect(TPoint(0, 0), iScreen), wp, src);
			}
		const TInt w = iScreen.iWidth, h = iScreen.iHeight;
		const TInt mar = Sc(16);
		TInt y = Sc(28);
		TBuf<16> ts;
		TRAP_IGNORE(now.FormatL(ts, _L("%J%:1%T")));
		// the clock and the date are right-aligned (guide 20-phone, lock screen)
		if (iF[0])
			{
			gc->UseFont(iF[0]);
			gc->SetPenStyle(CGraphicsContext::ESolidPen);
			gc->SetPenColor(TRgb(255, 255, 255));
			const TRect r(0, y, w - mar, y + iF[0]->HeightInPixels());
			gc->DrawText(ts, r, iF[0]->AscentInPixels(), CGraphicsContext::ERight);
			y = r.iBr.iY;
			gc->DiscardFont();
			}
		TBuf<40> ds;
			{
			TBuf<16> dn, mn;
			TRAP_IGNORE(now.FormatL(dn, _L("%E")));
			TRAP_IGNORE(now.FormatL(mn, _L("%N")));
			if (mn.Length() == 0)
				{
				static const char* const names[12] = { "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December" };
				const TInt m = (TInt)dt.Month();
				if (m >= 0 && m < 12)
					mn.Copy(TPtrC8((const TUint8*)names[m]));
				}
			ds.Format(_L("%S %d %S"), &dn, dt.Day() + 1, &mn);
			}
		if (iF[1])
			{
			gc->UseFont(iF[1]);
			gc->SetPenColor(TRgb(0xC8, 0xC8, 0xC8));
			const TRect r(0, y, w - mar, y + iF[1]->HeightInPixels());
			gc->DrawText(ds, r, iF[1]->AscentInPixels(), CGraphicsContext::ERight);
			y = r.iBr.iY;
			gc->DiscardFont();
			}
		// what comes next, small, under the date (as on the N9)
		TBuf<80> next;
		iSrc.LockNext(next);
		if (next.Length() && iF[3])
			{
			gc->UseFont(iF[3]);
			gc->SetPenColor(TRgb(0xC8, 0xC8, 0xC8));
			const TRect r(mar, y + Sc(4), w - mar, y + Sc(4) + iF[3]->HeightInPixels());
			gc->DrawText(next.Left(iF[3]->TextCount(next, r.Width())), r, iF[3]->AscentInPixels(), CGraphicsContext::ERight);
			y = r.iBr.iY;
			gc->DiscardFont();
			}
		y += Sc(16);
		// the music that plays, in a card of its own above the others
		iMusicBox = TRect();
		CEtMusic* const music = iSrc.LockMusic();
		if (music && music->There() && iF[2] && iF[3])
			{
			const TRect card(Sc(11), y, w - Sc(11), y + Sc(68));
			iShapes.Fill(*gc, card, Sc(8), TRgb(0x08, 0x0A, 0x0C));
			iMusicBox = TRect(card.iTl.iX + Sc(16), card.iTl.iY, card.iBr.iX - Sc(8), card.iBr.iY);
			music->Draw(*gc, iMusicBox, Sc(256), Sc(44), *iF[2], *iF[3]);
			y = card.iBr.iY + Sc(8);
			}
		// the newest three notification cards (guide 23: #B30C0F12 over black, 8 dp radius, 16 x 12 dp padding, a 44 dp lit squircle, the message 18 regular
		// white, the sender 14 regular at 80 % white)
		const TInt n = iSrc.LockCardCount() > 3 ? 3 : iSrc.LockCardCount();
		for (TInt i = 0; i < n && y + Sc(68) <= h - Sc(40); i++)			// a lying screen has room for fewer
			{
			TBuf<48> title, sub;
			iSrc.LockCard(i, title, sub);
			const TRect card(Sc(11), y, w - Sc(11), y + Sc(68));
			iShapes.Fill(*gc, card, Sc(8), TRgb(0x08, 0x0A, 0x0C));
			const TRect ic(card.iTl.iX + Sc(16), card.iTl.iY + Sc(12), card.iTl.iX + Sc(16) + Sc(44), card.iTl.iY + Sc(12) + Sc(44));
			iSrc.LockCardIcon(*gc, i, ic);
			gc->SetBrushStyle(CGraphicsContext::ENullBrush);
			const TInt tx = ic.iBr.iX + Sc(12);
			if (iF[2])
				{
				gc->UseFont(iF[2]);
				gc->SetPenStyle(CGraphicsContext::ESolidPen);
				gc->SetPenColor(TRgb(255, 255, 255));
				gc->DrawText(title, TRect(tx, card.iTl.iY + Sc(10), card.iBr.iX - Sc(16), card.iTl.iY + Sc(36)), iF[2]->AscentInPixels(), CGraphicsContext::ELeft);
				gc->DiscardFont();
				}
			if (iF[3])
				{
				gc->UseFont(iF[3]);
				gc->SetPenColor(TRgb(204, 204, 204));		// 80 % white
				gc->DrawText(sub, TRect(tx, card.iTl.iY + Sc(36), card.iBr.iX - Sc(16), card.iBr.iY - Sc(6)), iF[3]->AscentInPixels(), CGraphicsContext::ELeft);
				gc->DiscardFont();
				}
			y = card.iBr.iY + Sc(8);
			}
		if (iF[3])
			{
			gc->UseFont(iF[3]);
			gc->SetPenStyle(CGraphicsContext::ESolidPen);
			gc->SetPenColor(TRgb(0xE6, 0xE6, 0xE6));
			gc->DrawText(_L("Swipe sideways to unlock"), TRect(0, h - Sc(40), w, h - Sc(8)), iF[3]->AscentInPixels(), CGraphicsContext::ECenter);
			gc->DiscardFont();
			}
		iWin.EndRedraw();
		gc->Deactivate();
		delete gc;
		iWs.Flush();
		}
	void RunL()
		{
		TWsEvent e;
		iWs.GetEvent(e);
		if (e.Type() == EEventKeyDown && iStandby)
			Awake("a key");
		else if (e.Type() == EEventKeyDown && iShown)
			LightsOn();
		if (e.Type() == EEventPointer && iShown)
			{
			const TPointerEvent& pe = *e.Pointer();
			if (pe.iType == TPointerEvent::EButton1Down)
				{
				if (iFollows)					// a touch while the layer slides: it is where it wants to go
					Arrive();
				iDown = pe.iParentPosition;
				iDownAt = EtTouchTime(e);
				iLastAt = iDown;
				iLastTime = iDownAt;
				iSpeed = 0;
				iWoke = iStandby;				// the touch that wakes the phone presses nothing
				Awake("a touch");
				}
			else if (pe.iType == TPointerEvent::EDrag)
				Dragged(pe.iParentPosition, EtTouchTime(e));
			else if (pe.iType == TPointerEvent::EButton1Up && iFollows)
				LetGo(EtTouchTime(e));
			else if (pe.iType == TPointerEvent::EButton1Up)
				{
				// a swipe so quick that no drag was reported. Guide 23-phone-behaviour: a drag in any direction unlocks past 35 % of the screen on that axis, or on
				// a flick faster than 1000 dp/s
				const TInt dx = pe.iParentPosition.iX - iDown.iX, dy = pe.iParentPosition.iY - iDown.iY;
				const TInt ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
				TInt ms = (TInt)(EtTouchTime(e) - iDownAt);
				if (ms < 1) ms = 1;
				const TInt far = ax > ay ? ax : ay;
				const TBool pastThird = ax * 100 > iScreen.iWidth * 35 || ay * 100 > iScreen.iHeight * 35;
				const TBool flick = far > Sc(8) && far * 1000 / ms > Sc(1000);
				if (pastThird || flick)
					Unlock();
				else if (!iWoke && iMusicBox.Contains(iDown))
					{
					CEtMusic* const music = iSrc.LockMusic();
					const TInt b = music ? music->At(iDown, iMusicBox, Sc(256)) : (TInt)CEtMusic::ENone;
					if (b != CEtMusic::ENone && b == music->At(pe.iParentPosition, iMusicBox, Sc(256)))
						music->Tap(b);
					}
				}
			}
		Listen();
		}

	// ---- the layer follows the finger along one axis; let go, it slides off past 35 % of the display or on a flick (160 ms, else 220 ms), or springs back (260 ms) ----
	TInt Along(const TPoint& aP) const { return iAcross ? aP.iX - iDown.iX : aP.iY - iDown.iY; }
	TInt Span() const { return iAcross ? iScreen.iWidth : iScreen.iHeight; }
	void Dragged(const TPoint& aP, TUint32 aNow)
		{
		if (!iShown || iWoke || iStandby || iFrames->IsActive())
			return;
		if (!iFollows)
			{
			const TInt ax = Abs(aP.iX - iDown.iX), ay = Abs(aP.iY - iDown.iY);
			if (Max(ax, ay) < Sc(6))
				return;
			iAcross = ax >= ay;
			iFollows = ETrue;
			}
		const TInt ms = (TInt)(aNow - iLastTime);
		if (ms >= 30)
			{
			iSpeed = (Along(aP) - Along(iLastAt)) * 1000 / ms;
			iLastAt = aP;
			iLastTime = aNow;
			}
		Put(Along(aP));
		}
	void Put(TInt aFar)
		{
		const TInt span = Span();
		iFar = Max(-span, Min(span, aFar));
		TRect seen(TPoint(0, 0), iScreen);
		if (iAcross)
			(iFar > 0 ? seen.iBr.iX : seen.iTl.iX) = iFar > 0 ? iFar : span + iFar;
		else
			(iFar > 0 ? seen.iBr.iY : seen.iTl.iY) = iFar > 0 ? iFar : span + iFar;
		if (iFar && !HasCode())
			iSrc.LockBehind(Abs(iFar) * 1024 / Max(1, span), seen);
		iWin.SetPosition(iAcross ? TPoint(iFar, 0) : TPoint(0, iFar));
		iWs.Flush();
		}
	void LetGo(TUint32 aNow)
		{
		if (iFrames->IsActive())
			return;
		const TInt way = iFar < 0 ? -1 : 1;
		const TInt speed = (TInt)(aNow - iLastTime) > 100 ? 0 : iSpeed * way;			// the finger stood still before it was lifted
		const TBool flick = speed > Sc(1000);
		iOff = iFar && speed > -Sc(1000) && (flick || Abs(iFar) * 100 > Span() * 35);
		iFrom = iFar;
		iTo = iOff ? way * Span() : 0;
		iMs = iOff ? (flick ? 160 : 220) : 260;
		if (iOff && !HasCode())
			iKl.DisableKeyLock();				// what lies under the layer is there when it has slid off
		iBegun = User::NTickCount();
		iCount = 0;
		iFrames->Start(TCallBack(SlideTick, this));
		}
	static TInt SlideTick(TAny* aSelf)
		{
		CEtLock* const self = static_cast<CEtLock*>(aSelf);
		const TInt ms = (TInt)(User::NTickCount() - self->iBegun);
		if (ms >= self->iMs)
			{
			self->Arrive();
			return 0;
			}
		self->iCount++;
		const TInt left = 1024 - ms * 1024 / self->iMs;				// Decelerate(1.5)
		const TInt cube = (TInt)((TInt64)left * left * left >> 20);
		self->Put(self->iTo + (TInt)((TInt64)(self->iFrom - self->iTo) * cube >> 10));
		return 0;
		}
	void Arrive()
		{
		const TBool off = iFrames->IsActive() && iOff;
		iFrames->Cancel();
		RDebug::Printf("PH: [etesianlock] the layer %s: %d frames in %d ms", off ? "slid off" : "is back", iCount, (TInt)(User::NTickCount() - iBegun));
		if (off)
			Unlock();							// hides the layer, which puts it back in its place
		else
			InPlace();
		}
	void InPlace()
		{
		if (iFrames)
			iFrames->Cancel();
		if (!iFollows)
			return;
		iFollows = EFalse;
		iFar = 0;
		iWin.SetPosition(TPoint(0, 0));
		iWs.Flush();
		iSrc.LockBehindEnd();
		}
public:
	void Unlock()
		{
		if (HasCode())
			{
			// the lock with a code: only the system's autolock program can open it, and it asks for the code at this key. This layer stays away until
			// the phone is open or its display has gone dark, or it would cover the question
			RDebug::Printf("PH: [etesianlock] the lock code is asked for");
			iAsking = ETrue;
			iKl.DisableKeyLock();				// (the key guard only: it would take the taps on the question)
			Hide();
			TKeyEvent k = { EKeyDeviceF, EStdKeyDeviceF, 0, 0 };
			iWs.SimulateKeyEvent(k);
			iWs.Flush();
			return;
			}
		RDebug::Printf("PH: [etesianlock] unlock");
		iKl.DisableKeyLock();
		Hide();
		}
	// locked with the lock code (KCoreAppUIsAutolockStatus: what the system's autolock program publishes), not only by the key guard
	static TBool HasCode()
		{
		static const TUid KCoreUis = { 0x101F8767 };
		TInt v = 0;
		return RProperty::Get(KCoreUis, 0x501, v) == KErrNone && v > 1;
		}
private:
	MEtLockSource& iSrc;
	RWsSession iWs;
	CWsScreenDevice* iDev = NULL;
	CEtShapes iShapes;
	TInt iMode = -1;				// the screen mode the layer is laid out in (none yet: a program starts in the mode for fixed layouts, and the native one can be number 0)
	RWindowGroup iGroup;
	RWindow iWin;
	RAknKeylock2 iKl;
	CPeriodic* iPoll = NULL;
	CEtWallpaper* iWall = NULL;
	CFbsBitmap* iWallFit = NULL;		// it, in the screen's size
	enum { KFaces = 6 };
	CFont* iF[KFaces] = { NULL, NULL, NULL, NULL, NULL, NULL };
	TEtStandbyLight iLight;
	TBool iStandby = EFalse, iWantStandby = EFalse, iWoke = EFalse, iDarkNow = EFalse;
	TEtStandbyStyle iStyle;
	TInt iStandbyTicks = 0, iAsked = 0, iIdle = 0;
	TSize iScreen;
	TPoint iDown;
	TRect iMusicBox;				// the music's card, empty when nothing plays
	CEtFrames* iFrames = NULL;
	TBool iFollows = EFalse, iAcross = EFalse, iOff = EFalse;	// the layer is under the finger or on its way; along x; it goes
	TInt iFar = 0, iFrom = 0, iTo = 0, iMs = 1, iCount = 0, iSpeed = 0;
	TUint iBegun = 0;
	TUint32 iLastTime = 0, iDownAt = 0;
	TPoint iLastAt;
	TBool iShown = EFalse, iDrawn = EFalse, iDispOff = EFalse, iAside = EFalse, iAsking = EFalse;
	TInt iLastMin = -1, iTick = 0;
	};

class CEtHomeAppUi : public CAknAppUi, public MEtEdgeActions, public MEtLockSource, public MEtStatusActions, private MEtBanner, private MEtPower, private MEtBehind
	{
public:
	// the whole screen in the mode this program is in; Home does not take Avkon's rectangle, which belongs to the applications' screen mode
	TRect NativeRect() const { return TRect(TPoint(0, 0), iCoeEnv->ScreenDevice()->SizeInPixels()); }
	void ConstructL()
		{
		BaseConstructL(EAknEnableSkin);
		UseNativeMode(*iCoeEnv->ScreenDevice());
		// the shell draws its own bars: no Avkon status pane, no softkey bar
		if (StatusPane())
			StatusPane()->MakeVisible(EFalse);
		if (Cba())
			Cba()->MakeVisible(EFalse);
		iView = new (ELeave) CEtHomeContainer;
		iView->ConstructL(NativeRect());
		AddToStackL(iView);
		// The Menu key. Symbian^3's cap server captures it at priority 0 and toggles between the idle application and its
		// application menu (matrixmenu): with Home as the idle application, a press while Home is in front opens that menu. Home
		// captures the key itself at a higher priority (the same trick pheshellsel uses to see it at boot), so a short press, from
		// any application, brings Home to the front (Applications) and a long press (0.6 s) shows Open apps; the S^3 menu is never started.
		iMenuKey = iCoeEnv->RootWin().CaptureKeyUpAndDowns(EStdKeyApplication0, 0, 0, 5000);
		RDebug::Printf("PH: [etesianhome] up (menu key capture %d)", iMenuKey);
		// The idle application's contract with the start-up: when the idle screen is ready, publish KPSIdlePhase1Ok = EIdlePhase1Ok
		// (KPSUidStartup 0x43 = 101; the stock idle does it in aifw / hsidlestate). The Phone app's recovery system waits for it before
		// it signals the phone as started, and SSM stays at CriticalPhaseOK until then.
		const TUid KPSUidStartupCat = { 0x101F8766 };
		const TUint32 KPSIdlePhase1OkKey = 0x43;
		TInt ir = RProperty::Set(KPSUidStartupCat, KPSIdlePhase1OkKey, 101);
		RDebug::Printf("PH: [etesianhome] idle phase 1 ok published: %d", ir);
		// the Events page lists new messages and missed calls: the system's notes about them stay away (read by the notifier's server)
		ir = RProperty::Define(KEtesianHomeUid, 0x4E4F5445, RProperty::EInt, TSecurityPolicy(TSecurityPolicy::EAlwaysPass), TSecurityPolicy(ECapabilityWriteDeviceData));
		if (ir == KErrNone || ir == KErrAlreadyExists)
			ir = RProperty::Set(KEtesianHomeUid, 0x4E4F5445, 1);
		RDebug::Printf("PH: [etesianhome] notifications are shown here: %d", ir);
		// the edge gestures (on by default, the N9's own behaviour): they act while Home is in the background
		TRAPD(ee, iEdges = CEtEdges::NewL(*this, iCoeEnv->RootWin().Identifier()));
		RDebug::Printf("PH: [etesianhome] edge gestures: %d", ee);
		TRAPD(le, iLock = CEtLock::NewL(*this));
		RDebug::Printf("PH: [etesianhome] lock screen layer: %d", le);
		TRAPD(be, iBanner = CEtBanner::NewL(*this));
		RDebug::Printf("PH: [etesianhome] banner: %d", be);
		TRAPD(ve, iVolumeBar = CEtVolume::NewL(*this));
		RDebug::Printf("PH: [etesianhome] volume bar: %d", ve);
		TRAPD(pe, iPower = CEtPower::NewL(*this, *this, KEtesianHomeUid));
		RDebug::Printf("PH: [etesianhome] power menu: %d", pe);
		TRAPD(me, iMove = CEtMove::NewL(*this, iEikonEnv->WsSession(), HomeGroup()); iWait = CEtFrames::NewL(CActive::EPriorityStandard));
		RDebug::Printf("PH: [etesianhome] motion of applications: %d", me);
		iView->SetStatusActions(this);
		}
	// ---- applications that come and go (etmove.h)
	TInt HomeGroup() const { return iCoeEnv->RootWin().Identifier(); }
	TSize ScreenNow() const
		{
		CWsScreenDevice* const sd = iCoeEnv->ScreenDevice();
		TPixelsAndRotation now;
		sd->GetScreenModeSizeAndRotation(sd->CurrentScreenMode(), now);
		return now.iPixelSize.iWidth > 0 && now.iPixelSize.iHeight > 0 ? now.iPixelSize : sd->SizeInPixels();
		}
	// the application in front gets ready to leave; the home screen lies right behind it, whatever else is open
	TBool Take(CEtMove::TWay aWay, TInt aAfter)
		{
		if (!iMove || !iView)
			return EFalse;
		RWsSession& ws = iEikonEnv->WsSession();
		TInt place;
		const TInt front = iView->SeenGroup(place);
		CApaWindowGroupName* n = NULL;
		TRAPD(e, n = CApaWindowGroupName::NewL(ws, front));
		const TBool no = e != KErrNone || front == HomeGroup() || n->IsSystem();
		delete n;
		if (no || !iMove->Grab(front, aWay, ScreenNow(), iView->Size()))
			return EFalse;
		StopWaiting();
		iAfter = aAfter;
		if (aAfter == EThenPrevious)
			ws.SetWindowGroupOrdinalPosition(iPrevious, place + 1);
		else
			iCoeEnv->RootWin().SetOrdinalPosition(place + 1);
		return ETrue;
		}
	// an Etesian application whose first page is left (ettell.h)
	MCoeMessageObserver::TMessageResponse HandleMessageL(TUint32 aFrom, TUid aMessage, const TDesC8& aText)
		{
		_LIT8(KLeave, "leave ");
		if (aMessage.iUid != (TInt)TEtTell::KHome || aText.Left(6) != KLeave)
			return CAknAppUi::HandleMessageL(aFrom, aMessage, aText);
		TInt group = 0;
		TLex8 lex(aText.Mid(6));
		if (lex.Val(group) != KErrNone || group <= 0)
			return MCoeMessageObserver::EMessageHandled;
		RWsSession& ws = iEikonEnv->WsSession();
		CArrayFixFlat<TInt>* const ids = new (ELeave) CArrayFixFlat<TInt>(8);
		const TBool mine = ws.WindowGroupList(0, ids) == KErrNone && ids->Count() > 1 && (*ids)[0] == group && (*ids)[1] == HomeGroup();
		delete ids;
		if (mine && !Moving() && Take(CEtMove::EToRight, EThenEnd))
			iMove->LetGo(ETrue, EFalse);
		else
			{
			TApaTask t(ws);
			t.SetWgId(group);
			t.EndTask();
			}
		return MCoeMessageObserver::EMessageHandled;
		}
	TBool EdgeTake(TInt aEdge, TInt aDoes)
		{
		static const CEtMove::TWay ways[] = { CEtMove::EToRight, CEtMove::EToLeft, CEtMove::EToTop, CEtMove::EToBottom };		// CEtEdges: left, right, bottom, top
		if (aEdge >= 0 && aEdge <= CEtEdges::ETop && aDoes == TEtDeck::EPrevious)
			{
			TInt place;
			iPrevious = iView ? iView->PreviousGroup(iView->SeenGroup(place)) : 0;
			if (!iPrevious || !Take(ways[aEdge], EThenPrevious))
				return EFalse;
			iView->CaptureForeground();
			return ETrue;
			}
		if (aEdge < 0 || aEdge > CEtEdges::ETop || !Take(ways[aEdge], aEdge == CEtEdges::ETop && aDoes == TEtDeck::EAsN9 ? EThenClose : EThenHome))
			return EFalse;
		const TUint was = User::NTickCount();
		iView->CaptureForeground();			// for its card, while it is still whole
		const TUint card = User::NTickCount();
		iView->SetPage(aDoes == TEtDeck::EEvents ? EPageEvents : aDoes == TEtDeck::EApps ? EPageApps : EPageOpen);
		RDebug::Printf("PH: [etesianhome] an application follows the finger: its card took %d ms, the page behind %d ms", (TInt)(card - was), (TInt)(User::NTickCount() - card));
		return ETrue;
		}
	void EdgeTo(TInt aFar) { if (iMove) iMove->To(aFar); }
	void EdgeLetGo(TBool aLeave) { if (iMove) iMove->LetGo(aLeave); }
	void EdgeStill() { if (iMove && !iAwaited) iMove->Finish(); }
	void Behind(TInt aShare, const TRect& aSeen)
		{
		if (iView && iAfter != EThenPrevious)
			iView->Behind(aShare, aSeen);
		}
	void Placed(TInt aShare, const TRect& aSeen)
		{
		if (iEdges && iAfter == EThenClose)
			iEdges->Follow(aSeen.iBr.iY, aShare);
		if (iEdges && iAfter == EThenPrevious)
			iEdges->Over(aSeen, aShare);
		}
	void BehindEnd()
		{
		if (iEdges)
			iEdges->Unfollow();
		if (iView)
			iView->BehindEnd();
		Rested();
		}
	void Rested()
		{
		if (iStripsLate && iEdges)
			{
			iStripsLate = EFalse;
			iEdges->SetEnabled(!iHomeFront);
			}
		if (iView)
			iView->Rested();
		}
	void Moved(TInt aWhat)
		{
		const TInt after = iAfter;
		iAfter = EThenHome;
		if (aWhat != CEtMove::EGone)
			return;
		if (after == EThenClose)
			{
			TApaTask t(iEikonEnv->WsSession());
			t.SetWgId(iMove->Group());
			t.EndTask();
			if (iView)
				iView->Leaving(iMove->Group());
			EdgeClosed();
			}
		else if (after == EThenPrevious)
			{
			TApaTask t(iEikonEnv->WsSession());
			t.SetWgId(iPrevious);
			t.BringToForeground();
			}
		else if (after == EThenEnd)
			{
			TApaTask t(iEikonEnv->WsSession());
			t.SetWgId(iMove->Group());
			ToHome(EFalse);
			t.EndTask();
			}
		else
			ToHome(EFalse);
		}
	TInt iLockHome = 0;					// what lies under the lock screen: 1 home, -1 an application, 0 not looked yet
	enum { KLockAside = 6 };
	TInt iLockGroups[KLockAside] = {}, iLockAside = 0;		// window groups of the system's lock, put beside the display meanwhile
	TBool iHomeFront = ETrue, iStripsLate = EFalse;
	TBool Moving() const { return iMove && iMove->On(); }
	TBool BringIn(TInt aGroup) { return ComeBeside(aGroup) && StartIn(aGroup); }
	TBool StartIn(TInt aGroup)
		{
		if (!iMove || iMove->Group() != aGroup)
			return EFalse;
		iMove->Start();
		return ETrue;
		}
	TBool ComeBeside(TInt aGroup)
		{
		RWsSession& ws = iEikonEnv->WsSession();
		if (!iMove || !iView || ws.GetFocusWindowGroup() != HomeGroup() || !iMove->ComeIn(aGroup, ScreenNow(), iView->Size()))
			return EFalse;
		TApaTask t(ws);
		t.SetWgId(aGroup);
		t.BringToForeground();
		return ETrue;
		}
	TBool Awaiting() const { return (iWait && iWait->IsActive()) || (iEdges && iEdges->Tracking()); }
	void Await(TUid aUid)
		{
		if (!iMove || !iWait || ScreenNow() != iView->Size())
			return;
		iMove->Finish();
		iAwait = aUid;
		iAwaited = iReady = 0;
		iAwaitSince = User::NTickCount();
		iHeld = ETrue;
		iOther = 0;
		iCoeEnv->RootWin().SetOrdinalPosition(0, 1);
		TBool there;
		iBelow = Front(0, there);
		iView->Ring(ETrue);
		iWait->Start(TCallBack(WaitTick, this));
		}
	// the window group in front of all the others but Home, which is held above them; aGroup: is it still there?
	TInt Front(TInt aGroup, TBool& aThere)
		{
		aThere = EFalse;
		CArrayFixFlat<TInt>* const ids = new CArrayFixFlat<TInt>(16);
		if (!ids)
			return 0;
		TInt front = 0;
		if (iEikonEnv->WsSession().WindowGroupList(0, ids) == KErrNone)
			for (TInt i = 0; i < ids->Count(); i++)
				{
				if (!front && (*ids)[i] != HomeGroup())
					front = (*ids)[i];
				if ((*ids)[i] == aGroup)
					aThere = ETrue;
				}
		delete ids;
		return front;
		}
	// a call, or another program, has come to the front while the one that was started is awaited
	void StepBehind()
		{
		TBool there;
		RWsSession& ws = iEikonEnv->WsSession();
		const TInt front = Front(iBelow, there);
		if (!front || front == iBelow || (iBelow && !there))
			return;
		CApaWindowGroupName* n = NULL;
		TRAPD(e, n = CApaWindowGroupName::NewL(ws, front));
		// (the group of the awaited program has no name yet when it is made)
		const TBool other = e == KErrNone && !n->IsSystem() && n->AppUid() != KNullUid && n->AppUid() != iAwait;
		delete n;
		if (!other)
			return;
		iHeld = EFalse;
		iOther = front;
		iCoeEnv->RootWin().SetOrdinalPosition(1, 0);
		RDebug::Printf("PH: [etesianhome] window group %d came to the front during a start", front);
		}
	// in front of the program that starts until its window group has been found and put aside: on a busy start that takes a second, and the program
	// would stand there whole before it slides in
	void LetFront(TInt aGroup)
		{
		if (!iHeld)
			return;
		iHeld = EFalse;
		iCoeEnv->RootWin().SetOrdinalPosition(0, 0);
		if (!aGroup)
			return;
		TApaTask task(iEikonEnv->WsSession());
		task.SetWgId(aGroup);
		task.BringToForeground();
		}
	void StopWaiting()
		{
		if (!iWait || !iWait->IsActive())
			return;
		iWait->Cancel();
		LetFront(0);
		iAwaited = 0;
		iView->Ring(EFalse);
		if (!Moving())
			Rested();
		}
	static TInt WaitTick(TAny* aThis)
		{
		static_cast<CEtHomeAppUi*>(aThis)->WaitStep();
		return 0;
		}
	// the program makes its window group first, before it has any window: the group is put beside the display at once. When the program says it is ready it
	// gets a moment for its first drawing, then it slides in
	enum { KRingMost = 10000, KHeldMost = 3000 };		// milliseconds (the first one: the design)
	void WaitStep()
		{
		RWsSession& ws = iEikonEnv->WsSession();
		const TInt ms = (TInt)(User::NTickCount() - iAwaitSince);
		iView->RingStep();
		if (!iAwaited)
			{
			TApaTaskList list(ws);
			TApaTask task(list.FindApp(iAwait));
			if (task.Exists())
				{
				if (!iMove->ComeIn(task.WgId(), ScreenNow(), iView->Size()))
					{
					RDebug::Printf("PH: [etesianhome] %08x comes without motion", iAwait.iUid);
					LetFront(task.WgId());
					StopWaiting();
					return;
					}
				iAwaited = task.WgId();
				iAppeared = ms;
				LetFront(iAwaited);
				}
			else if (ms > KRingMost)
				StopWaiting();
			else if (ms > KHeldMost)
				LetFront(0);
			else if (iHeld)
				StepBehind();
			return;
			}
		CApaWindowGroupName* n = NULL;
		TRAPD(e, n = CApaWindowGroupName::NewL(ws, iAwaited));
		if (e != KErrNone)
			{
			StopWaiting();
			iMove->Drop();				// it has ended
			return;
			}
		if (n->IsAppReady())
			iReady++;
		delete n;
		if (iReady > 3 || ms > KRingMost)
			{
			RDebug::Printf("PH: [etesianhome] %08x: window after %d ms, in after %d ms", iAwait.iUid, iAppeared, ms);
			const TInt group = iAwaited;
			if (ws.GetFocusWindowGroup() == HomeGroup())
				{
				TApaTask task(ws);			// a finger on the home screen meanwhile has put it in front again
				task.SetWgId(iAwaited);
				task.BringToForeground();
				}
			StopWaiting();
			if (iOther && iOther != group && CEtHomeContainer::TShows::Ask(ws, iOther))
				{
				ws.SetWindowGroupOrdinalPosition(group, 1);		// behind the call, which goes on
				iMove->Drop();
				return;
				}
			iMove->Start();
			}
		}
	// ---- MEtEdgeActions: what the edge swipes do
	void EdgeDoes(TInt aWhat)
		{
		RDebug::Printf("PH: [etesianhome] edge swipe: %d", aWhat);
		if (!iView)
			return;
		switch (aWhat)
			{
			case TEtDeck::EEvents:
			case TEtDeck::EApps:
				iView->CaptureForeground();
				iView->SetPage(aWhat == TEtDeck::EEvents ? EPageEvents : EPageApps);
				ToHome(EFalse);
				break;
			case TEtDeck::EPrevious: iView->PreviousApp(); break;
			case TEtDeck::ELock: StatusLock(); break;
			default: iView->EdgeSwitch(aWhat); break;
			}
		}
	void ToHome(TBool aOpenApps)
		{
		if (!iView)
			return;
		if (aOpenApps)
			{
			iView->CaptureForeground();		// the front application's last frame, for its Open apps card
			iView->ShowOpenApps();
			}
		TApaTask self(iEikonEnv->WsSession());
		self.SetWgId(iCoeEnv->RootWin().Identifier());
		self.BringToForeground();
		}
	void EdgeMinimise()
		{
		RDebug::Printf("PH: [etesianhome] edge swipe: minimise to Home");
		ToHome(ETrue);
		}
	TRect EdgeRowStrip(const TSize& aScreen) { return iView ? iView->RowStrip(aScreen) : TRect(); }
	void EdgeDrawRow(CWindowGc& aGc, const TRect& aStrip) { if (iView) iView->DrawRow(aGc, aStrip); }
	TInt EdgeRowHit(const TRect& aStrip, const TPoint& aP) { return iView ? iView->RowHit(aStrip, aP) : -1; }
	void EdgeRowLaunch(TInt aIndex)
		{
		RDebug::Printf("PH: [etesianhome] app row: launch %d", aIndex);
		if (iView)
			iView->LaunchRow(aIndex);
		}
	void EdgeClosed()
		{
		RDebug::Printf("PH: [etesianhome] edge swipe: closed, Open apps");
		if (iView)
			{
			iView->Sound(CEtSounds::EClose);
			iView->ShowOpenApps();
			iView->WatchOpenApps();
			}
		ToHome(EFalse);
		}
	void NoSoftNotes()
		{
		CAknSoftNotifier* sn = NULL;
		TRAPD(e, sn = CAknSoftNotifier::NewL());
		if (e == KErrNone && sn)
			{
			TRAP_IGNORE(sn->SetIdleStateL(EFalse));		// the soft notes ("2 new messages") are shown by the idle application's state; Etesian shows notifications on its Events page
			delete sn;
			}
		}
	void StatusLock() { if (iLock) iLock->Lock(); }
	TBool Locked() const { return iLock && (iLock->Shown() || CEtLock::HasCode()); }
	void PowerLock() { StatusLock(); }
	void PowerCall()
		{
		const TBool code = CEtLock::HasCode();	// (the question for the lock code has its own key for an emergency call)
		if (iLock && iLock->Shown())
			iLock->Unlock();
		if (iView && !code)
			iView->LaunchUid(TUint32(KEtesianPhoneUid));
		}
	void NewEvent(CEtEvent::TKind aKind, TInt aId, const TDesC& aTitle, const TDesC& aText, TInt aIcon)
		{
		if (iLock && iLock->Shown())
			iLock->Renew();						// a card of the lock screen tells it
		else if (iBanner)
			iBanner->Show(aKind, aId, aTitle, aText, aIcon);
		}
	void BannerTouched(CEtEvent::TKind aKind, TInt aId) { if (iView) iView->EventsOpen(aKind, aId); }
	void BannerIcon(CBitmapContext& aGc, CEtEvent::TKind aKind, TInt aId, const TRect& aR, TRgb aGround) { if (iView) iView->BannerIcon(aGc, aKind, aId, aR, aGround); }
	void FaceCome() { if (iBanner) iBanner->Again(); }
	TInt BannerMode(CWsScreenDevice& aDevice)
		{
		UseNativeMode(aDevice);
		return aDevice.CurrentScreenMode();
		}
	void LockRefresh() { if (iView) iView->RefreshEvents(); }
	TInt LockCardCount() { return iView ? iView->LockCardCount() : 0; }
	TInt LockCount(TInt aKind) { return iView ? iView->LockCount(aKind) : 0; }
	void LockCard(TInt aI, TDes& aTitle, TDes& aSub) { if (iView) iView->LockCard(aI, aTitle, aSub); }
	void LockCardIcon(CBitmapContext& aGc, TInt aI, const TRect& aR) { if (iView) iView->LockCardIcon(aGc, aI, aR); }
	void LockNext(TDes& aText) { aText.Zero(); if (iView) iView->LockNext(aText); }
	CEtMusic* LockMusic() { return iView ? iView->Music() : NULL; }
	// under the lock screen: the home screen comes out of the dark when it is the one in front, an application is just there
	void LockBehind(TInt aShare, const TRect& aSeen)
		{
		if (!iView || Moving())
			return;
		if (!iLockHome)
			{
			RWsSession& ws = iEikonEnv->WsSession();
			CArrayFixFlat<TInt>* const ids = new CArrayFixFlat<TInt>(8);
			const TInt r = ids ? ws.WindowGroupList(ids) : KErrNoMemory;			// from the front, all priorities
			const TSize s = ScreenNow();
			iLockHome = -1;
			iLockAside = 0;
			for (TInt i = 0; r == KErrNone && i < ids->Count(); i++)
				{
				const TInt wg = (*ids)[i], priority = ws.GetWindowGroupOrdinalPriority(wg);
				if (priority < 0)
					break;
				TUid uid = KNullUid;
				CApaWindowGroupName* n = NULL;
				TRAPD(e, n = CApaWindowGroupName::NewL(ws, wg));
				if (e == KErrNone)
					uid = n->AppUid();
				delete n;
				// the key guard, the screensaver, the cover and the lock program draw black over everything: they go aside while the layer
				// moves. The windows of this program have no uid in their names
				if (uid.iUid && (uid.iUid == 0x10283322 || (priority > ECoeWinPriorityAlwaysAtFront && priority < 20000)))
					{
					if (iLockAside < KLockAside && PheWgPlace::Place(ws, wg, TRect(TPoint(s.iWidth, 0), s)) == KErrNone)
						iLockGroups[iLockAside++] = wg;
					continue;
					}
				if (priority)
					continue;
				if (wg == HomeGroup())
					iLockHome = 1;
				RDebug::Printf("PH: [etesianlock] behind the layer: %d %08x, %d windows aside", iLockHome, uid.iUid, iLockAside);
				break;
				}
			delete ids;
			}
		if (iLockHome > 0)
			iView->Behind(aShare, aSeen);
		else if (iEdges)
			iEdges->Dark(TPoint(0, 0), aShare);			// an application lies under the layer: it comes out of the dark like the home screen
		}
	void LockBehindEnd()
		{
		if (iLockHome > 0 && iView)
			iView->BehindEnd();
		else if (iLockHome < 0 && iEdges)
			iEdges->Unfollow();
		iLockHome = 0;
		while (iLockAside > 0)
			PheWgPlace::Reset(iEikonEnv->WsSession(), iLockGroups[--iLockAside]);
		}
	CEtWeather* LockWeather() { return iView ? iView->Weather() : NULL; }
	void MusicChanged() { if (iLock && iLock->Shown()) iLock->Renew(); }
	// The other half of the idle application's contract: is the home screen in front (KPSUidAiInformation / KActiveIdleState)? The
	// stock idle application publishes it (aistate.cpp). The Phone application looks up contacts only after it has seen the home
	// screen in front once: without this, calls show the number and never the name.
	void PublishIdleState(TBool aForeground)
		{
		const TUid KPSUidAiInformation = { 0x101FD657 };
		const TUint KActiveIdleState = 2;
		enum { EBackground = 0, EForeground = 1, ENumberEntry = 2 };
		TInt now = EBackground;
		TInt r = RProperty::Get(KPSUidAiInformation, KActiveIdleState, now);
		if (r == KErrNotFound)
			RProperty::Define(KPSUidAiInformation, KActiveIdleState, RProperty::EInt, TSecurityPolicy(TSecurityPolicy::EAlwaysPass), TSecurityPolicy(ECapabilityWriteDeviceData));
		else if (r == KErrNone && !aForeground && now == ENumberEntry)
			return;									// the Phone application takes over a number being typed: its state stays
		r = RProperty::Set(KPSUidAiInformation, KActiveIdleState, aForeground ? EForeground : EBackground);
		if (r != KErrNone)
			RDebug::Printf("PH: [etesianhome] idle state %d: %d", aForeground, r);
		}
	void HandleForegroundEventL(TBool aForeground)
		{
		CAknAppUi::HandleForegroundEventL(aForeground);
		PublishIdleState(aForeground);
		if (iView)
			{
			iView->WatchPreviews(!aForeground);
			iView->SetShown(aForeground);
			}
		if (aForeground)
			NoSoftNotes();
		if (iEdges)
			{
			iHomeFront = aForeground;
			if (aForeground || !(Moving() || (iWait && iWait->IsActive())))
				iEdges->SetEnabled(!aForeground);		// strips in front of the applications only while Home is behind them
			else
				iStripsLate = ETrue;				// an application slides in: when it is there
			}
		}
	void HandleWsEventL(const TWsEvent& aEvent, CCoeControl* aDestination)
		{
		const TInt type = aEvent.Type();
		if ((type == EEventKeyDown || type == EEventKeyUp) && aEvent.Key()->iScanCode == EStdKeyApplication0)
			{
			if (iView)
				{
				if (type == EEventKeyDown)
					iView->MenuDown();
				else if (iView->MenuUp())
					{
					RDebug::Printf("PH: [etesianhome] Menu key: Home to the front");
					// the application leaves as with a swipe, by the side the last one took
					if (!Moving() && iMove && iEikonEnv->WsSession().GetFocusWindowGroup() != HomeGroup() && Take(iMove->Last(), EThenHome))
						iMove->LetGo(ETrue);
					else
						ToHome(EFalse);
					}
				}
			return;
			}
		// the installer asks before it replaces the program and waits ten seconds for the answer; the shell selector starts Home again
		if (type == EEventUser && *(TApaSystemEvent*)aEvent.EventData() == EApaSystemEventShutdown)
			{
			RDebug::Printf("PH: [etesianhome] asked to end");
			PublishIdleState(EFalse);
			RProcess().Terminate(KErrNone);
			}
		CAknAppUi::HandleWsEventL(aEvent, aDestination);
		}
	~CEtHomeAppUi()
		{
		delete iWait;
		iWait = NULL;
		delete iMove;
		iMove = NULL;
		delete iBanner;
		delete iVolumeBar;
		delete iPower;
		delete iLock;
		delete iEdges;
		if (iMenuKey >= 0)
			iCoeEnv->RootWin().CancelCaptureKeyUpAndDowns(iMenuKey);
		if (iView)
			RemoveFromStack(iView);
		delete iView;
		}
	void HandleResourceChangeL(TInt aType)
		{
		CAknAppUi::HandleResourceChangeL(aType);
		if (aType == KEikDynamicLayoutVariantSwitch && iEdges)
			iEdges->Relayout();
		if (aType == KEikDynamicLayoutVariantSwitch && iView)
			{
			UseNativeMode(*iCoeEnv->ScreenDevice());
			iView->Relayout(NativeRect());
			}
		else if (aType == KAknsMessageSkinChange && iView)
			iView->SkinChanged();		// another theme: the app icons come from the active skin
		}
private:
	CEtHomeContainer* iView = NULL;
	TInt iMenuKey = -1;
	enum { EThenHome, EThenClose, EThenEnd, EThenPrevious };		// what happens when the application has left the display
	CEtMove* iMove = NULL;
	CEtFrames* iWait = NULL;			// runs while a program starts
	TUid iAwait = { 0 };
	TInt iPrevious = 0;					// the application behind the one that is swiped away
	TBool iHeld = EFalse;
	TInt iBelow = 0, iOther = 0;		// what was in front when the program was started; what came to the front since
	TInt iAfter = EThenHome, iAwaited = 0, iReady = 0, iAppeared = 0;
	TUint iAwaitSince = 0;
	CEtEdges* iEdges = NULL;
	CEtLock* iLock = NULL;
	CEtBanner* iBanner = NULL;
	CEtVolume* iVolumeBar = NULL;
	CEtPower* iPower = NULL;
	};

class CEtHomeDocument : public CAknDocument
	{
public:
	CEtHomeDocument(CEikApplication& aApp) : CAknDocument(aApp) {}
	CEikAppUi* CreateAppUiL() { return new (ELeave) CEtHomeAppUi; }
	};

class CEtHomeApplication : public CAknApplication
	{
public:
	TUid AppDllUid() const { return KEtesianHomeUid; }
	CApaDocument* CreateDocumentL() { return new (ELeave) CEtHomeDocument(*this); }
	};

LOCAL_C CApaApplication* NewApplication()
	{
	return new CEtHomeApplication;
	}

GLDEF_C TInt E32Main()
	{
	RDebug::Printf("PH: [etesianhome] E32Main");
	return EikStart::RunApplication(NewApplication);
	}
