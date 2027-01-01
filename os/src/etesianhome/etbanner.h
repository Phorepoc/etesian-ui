// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etbanner.h -- a new message, mail or missed call: CEtNews notices it, CEtBanner shows it. The banner drops from the top over the status bar, whatever
// is in front, and goes by itself after a few seconds. A touch opens what it tells of, a swipe up puts it away. It has no buttons and takes no focus.
// Two kinds (CenRep E7015A01 key 31): 0 or absent: one black line as high as the status bar, which scrolls to the end of the text; 1: a strip with picture.
#ifndef ETBANNER_H
#define ETBANNER_H

#include <w32std.h>
#include <apgwgnam.h>
#include <msvapi.h>
#include <centralrepository.h>
#include "etevents.h"
#include "etfont.h"
#include "etframe.h"
#include "etmusic.h"

// ---------------------------------------------------------------------------------------------------------------------------------------------------
class MEtNews
	{
public:
	virtual void NewsCome() = 0;			// something changed: read the events again
	};

// the message server's events and the log application's number of new missed calls. Several changes in a row are told once
class CEtNews : public CActive, public MMsvSessionObserver
	{
public:
	static CEtNews* NewL(MEtNews& aOwner)
		{
		CEtNews* const n = new (ELeave) CEtNews(aOwner);
		CleanupStack::PushL(n);
		n->iTimer = CPeriodic::NewL(CActive::EPriorityLow);
		n->iCalls = CRepository::NewL(TUid::Uid(0x101F874E));		// KCRUidLogs
		n->Listen();
		n->Later(ESoon);
		CleanupStack::Pop(n);
		return n;
		}
	~CEtNews()
		{
		Cancel();
		delete iTimer;
		delete iSession;
		delete iCalls;
		}

private:
	enum { ESoon = 800000, EAgain = 10000000 };
	CEtNews(MEtNews& aOwner) : CActive(EPriorityLow), iOwner(aOwner) { CActiveScheduler::Add(this); }
	void Listen()
		{
		if (iCalls->NotifyRequest(6, iStatus) == KErrNone)			// KLogsNewMissedCalls
			SetActive();
		}
	void RunL()
		{
		Listen();
		Later(ESoon);
		}
	void DoCancel() { iCalls->NotifyCancel(6); }
	void Later(TInt aMicroSeconds)
		{
		if (iTimer->IsActive())
			return;
		iTimer->Start(aMicroSeconds, aMicroSeconds, TCallBack(Tick, this));
		}
	static TInt Tick(TAny* aThis)
		{
		CEtNews* const self = static_cast<CEtNews*>(aThis);
		self->iTimer->Cancel();
		if (self->iClosed)
			{
			delete self->iSession;			// not in its own callback
			self->iSession = NULL;
			self->iClosed = EFalse;
			}
		if (!self->iSession)
			{
			TRAPD(r, self->iSession = CMsvSession::OpenAsyncL(*self));
			if (r != KErrNone)
				self->Later(EAgain);
			}
		self->iOwner.NewsCome();
		return 0;
		}
	void HandleSessionEventL(TMsvSessionEvent aEvent, TAny*, TAny*, TAny*)
		{
		switch (aEvent)
			{
		case EMsvEntriesCreated:
		case EMsvEntriesChanged:
		case EMsvEntriesDeleted:
		case EMsvEntriesMoved:
		case EMsvServerReady:
			Later(ESoon);
			break;
		case EMsvCloseSession:
		case EMsvServerTerminated:
		case EMsvGeneralError:
		case EMsvServerFailedToStart:
			iClosed = ETrue;
			Later(EAgain);
			break;
		default:
			break;
			}
		}

	MEtNews& iOwner;
	CPeriodic* iTimer = NULL;
	CMsvSession* iSession = NULL;
	CRepository* iCalls = NULL;
	TBool iClosed = EFalse;
	};

// ---------------------------------------------------------------------------------------------------------------------------------------------------
class MEtBanner
	{
public:
	virtual void BannerTouched(CEtEvent::TKind aKind, TInt aId) = 0;
	virtual void BannerIcon(CBitmapContext& aGc, CEtEvent::TKind aKind, TInt aId, const TRect& aR, TRgb aGround) = 0;
	virtual TInt BannerMode(CWsScreenDevice& aDevice) = 0;			// the device takes the screen mode in effect; returns it
	};

class CEtBanner : public CActive
	{
public:
	static CEtBanner* NewL(MEtBanner& aOwner)
		{
		CEtBanner* const b = new (ELeave) CEtBanner(aOwner);
		CleanupStack::PushL(b);
		b->ConstructL();
		CleanupStack::Pop(b);
		return b;
		}
	~CEtBanner()
		{
		Cancel();
		delete iTimer;
		delete iFrames;
		delete iSign;
		delete iSignMask;
		iWin.Close();
		iGroup.Close();
		DropFonts();
		delete iDev;
		iWs.Close();
		}
	// aIcon: the side of the picture BannerIcon draws, in pixels
	void Show(CEtEvent::TKind aKind, TInt aId, const TDesC& aTitle, const TDesC& aText, TInt aIcon)
		{
		iKind = aKind;
		iId = aId;
		iTitle = aTitle.Left(iTitle.MaxLength());
		iText = aText.Left(iText.MaxLength());
		iIcon = aIcon;
		for (TInt i = 0; i < iText.Length(); i++)
			if (iText[i] < ' ' || iText[i] == 0x2028 || iText[i] == 0x2029)
				iText[i] = ' ';
		iLine = ALine();
		Geometry();
		iOffset = iOver = 0;
		if (iLine)
			LayLine();
		iY = -iH;
		iState = EDropping;
		iWin.SetPosition(TPoint(0, iY));
		iWin.SetVisible(ETrue);
		Draw();
		Move();
		RDebug::Printf("PH: [etesianbanner] shown (%d)", iKind);
		}
	// the picture of the person has come
	void Again()
		{
		if (iState == EDropping || iState == EStanding || iState == EScrolling)
			Draw();
		}
	void Hide()
		{
		if (iState == EHidden)
			return;
		iState = ELeaving;
		Move();
		}

private:
	enum TState { EHidden, EDropping, EStanding, EScrolling, ELeaving };
	enum { EStand = 5000000, ESteps = 17, ERead = 900000, EEnd = 1200000, ESpeed = 60 };		// ESpeed: of the line, dp a second

	CEtBanner(MEtBanner& aOwner) : CActive(EPriorityStandard), iOwner(aOwner) { CActiveScheduler::Add(this); }
	void ConstructL()
		{
		User::LeaveIfError(iWs.Connect());
		iDev = new (ELeave) CWsScreenDevice(iWs);
		User::LeaveIfError(iDev->Construct());
		iGroup = RWindowGroup(iWs);
		User::LeaveIfError(iGroup.Construct(0x42414E4E, EFalse));
		iGroup.EnableReceiptOfFocus(EFalse);						// keys stay with the application
		iGroup.SetOrdinalPosition(0, 1600);						// above the applications and the edge strips, below the lock screen
		CApaWindowGroupName* const name = CApaWindowGroupName::NewLC(iWs, iGroup.Identifier());
		name->SetHidden(ETrue);
		name->SetSystem(ETrue);
		name->SetWindowGroupName(iGroup);
		CleanupStack::PopAndDestroy(name);
		iWin = RWindow(iWs);
		User::LeaveIfError(iWin.Construct(iGroup, 1));
		iWin.SetBackgroundColor(TRgb(0, 0, 0));
		iWin.SetPointerGrab(ETrue);
		iWin.PointerFilter(EPointerFilterDrag | EPointerFilterMove | EPointerFilterEnterExit, 0);
		iTimer = CPeriodic::NewL(CActive::EPriorityStandard);
		iFrames = CEtFrames::NewL(CActive::EPriorityStandard);
		Geometry();
		iWin.Activate();
		iWin.SetVisible(EFalse);
		iWs.EventReady(&iStatus);
		SetActive();
		}
	TInt Dp(TInt aN) const { return (aN * Min(iScreen.iWidth, iScreen.iHeight) + 160) / 320; }
	void DropFonts()
		{
		for (TInt i = 0; i < 2; i++)
			{
			if (iFont[i])
				iDev->ReleaseFont(iFont[i]);
			iFont[i] = NULL;
			}
		}
	void Geometry()
		{
		const TInt mode = iOwner.BannerMode(*iDev);
		if (mode == iMode && iLine == iLineOf && iFont[0])
			return;
		iMode = mode;
		iLineOf = iLine;
		iScreen = iDev->SizeInPixels();
		DropFonts();
		for (TInt i = 0; i < 2; i++)
			{
			TFontSpec spec = EtFontSpec(_L("Fira Sans"), Dp(i || iLine ? 13 : 15));
			if (!i)
				spec.iFontStyle.SetStrokeWeight(EStrokeWeightBold);
			CFont* f = NULL;
			if (iDev->GetNearestFontInPixels(f, spec) == KErrNone)
				iFont[i] = f;
			}
		iH = Dp(iLine ? 24 : 56);
		iWin.SetExtent(TPoint(0, -iH), TSize(iScreen.iWidth, iH));
		}
	void Quiet()
		{
		iTimer->Cancel();
		iFrames->Cancel();
		}
	void Move()
		{
		Quiet();
		iFrames->Start(TCallBack(TimerTick, this));
		}
	void Stand()
		{
		Quiet();
		if (!iOffset)
			iStood = User::NTickCount();
		// five seconds in all; a long line scrolls in that time and stays a moment at its end
		const TInt t = iLine && iOver ? (iOffset < iOver ? TInt(ERead) : Max(TInt(EEnd), EStand - TInt(User::NTickCount() - iStood) * 1000)) : TInt(EStand);
		iTimer->Start(t, t, TCallBack(TimerTick, this));
		}
	static TInt TimerTick(TAny* aThis) { static_cast<CEtBanner*>(aThis)->Step(); return 1; }
	void Step()
		{
		switch (iState)
			{
		case EDropping:
			iY += Max(1, -iY * 3 / ESteps);			// quick first, slow at the end
			if (iY >= 0)
				{
				iY = 0;
				iState = EStanding;
				Stand();
				}
			Place();
			break;
		case EStanding:
			if (iDown)
				break;
			if (iOffset < iOver)
				{
				iState = EScrolling;
				iFrom = User::NTickCount();
				Move();
				}
			else
				Hide();
			break;
		case EScrolling:
			iOffset = Min(iOver, TInt((User::NTickCount() - iFrom) * Dp(ESpeed) / 1000));
			Draw();
			if (iOffset == iOver)
				{
				iState = EStanding;
				Stand();
				}
			break;
		case ELeaving:
			iY -= Max(1, iH * 2 / ESteps);
			if (iY <= -iH)
				{
				iState = EHidden;
				Quiet();
				iWin.SetVisible(EFalse);
				iWs.Flush();
				break;
				}
			Place();
			break;
		default:
			Quiet();
			break;
			}
		}
	void Place()
		{
		iWin.SetPosition(TPoint(0, iY));
		iWs.Flush();
		}
	static TBool ALine()
		{
		TInt v = 0;
		CRepository* r = NULL;
		TRAPD(e, r = CRepository::NewL(TUid::Uid(0xE7015A01)));
		if (e == KErrNone && r->Get(31, v) != KErrNone)
			v = 0;
		delete r;
		return v != 1;
		}
	// the line: from where to where its text goes, and how far that has to scroll
	TRect LineText() const { return TRect(Dp(8) + Dp(14) + Dp(8), 0, iScreen.iWidth - Dp(8), iH); }
	TInt LineGap() const { return Dp(7); }
	void LayLine()
		{
		static const TText* const KNames[] = { _S("missed"), _S("message"), _S("mail") };
		const TInt size = Dp(14);
		if (iSignOf != iKind || iSignSize != size)
			{
			iSignOf = iKind;
			iSignSize = size;
			EtGlyph(CEikonEnv::Static()->FsSession(), TPtrC(KNames[iKind == CEtEvent::EMissed ? 0 : (iKind == CEtEvent::EMail ? 2 : 1)]), size, iSign, iSignMask);
			}
		if (iFont[0] && iFont[1])
			iOver = Max(0, iFont[0]->TextWidthInPixels(iTitle) + (iText.Length() ? LineGap() + iFont[1]->TextWidthInPixels(iText) : 0) - LineText().Width());
		}
	void DrawLine(CWindowGc& aGc) const
		{
		aGc.SetPenStyle(CGraphicsContext::ENullPen);
		aGc.SetBrushStyle(CGraphicsContext::ESolidBrush);
		aGc.SetBrushColor(TRgb(0, 0, 0));
		aGc.DrawRect(TRect(0, 0, iScreen.iWidth, iH));
		aGc.SetBrushStyle(CGraphicsContext::ENullBrush);
		if (iSign && iSignMask)
			{
			const TSize s = iSign->SizeInPixels();
			aGc.BitBltMasked(TPoint(Dp(8) + (iSignSize - s.iWidth) / 2, (iH - s.iHeight) / 2), iSign, TRect(TPoint(0, 0), s), iSignMask, EFalse);
			}
		if (!iFont[0] || !iFont[1])
			return;
		const TRect r = LineText();
		const TInt base = (iH - iFont[1]->HeightInPixels()) / 2 + iFont[1]->AscentInPixels(), x = r.iTl.iX - iOffset;
		aGc.SetClippingRect(r);
		aGc.SetPenStyle(CGraphicsContext::ESolidPen);
		aGc.SetPenColor(TRgb(255, 255, 255));
		aGc.UseFont(iFont[0]);
		aGc.DrawText(iTitle, TPoint(x, base));
		aGc.UseFont(iFont[1]);
		aGc.DrawText(iText, TPoint(x + iFont[0]->TextWidthInPixels(iTitle) + LineGap(), base));
		aGc.DiscardFont();
		aGc.CancelClippingRect();
		}
	void Fit(TDes& aText, const CFont& aFont, TInt aWidth) const
		{
		if (aFont.TextWidthInPixels(aText) <= aWidth)
			return;
		while (aText.Length() > 1 && aFont.TextWidthInPixels(aText) + aFont.CharWidthInPixels(0x2026) > aWidth)
			aText.SetLength(aText.Length() - 1);
		aText.TrimRight();
		if (aText.Length() < aText.MaxLength())
			aText.Append(TChar(0x2026));
		}
	void Draw()
		{
		CWindowGc* gc = NULL;
		if (iDev->CreateContext(gc) != KErrNone || !gc)
			return;
		gc->Activate(iWin);
		iWin.Invalidate();
		iWin.BeginRedraw();
		if (iLine)
			DrawLine(*gc);
		else
			DrawStrip(*gc);
		iWin.EndRedraw();
		gc->Deactivate();
		delete gc;
		iWs.Flush();
		}
	void DrawStrip(CWindowGc& aGc)
		{
		CWindowGc* const gc = &aGc;
		gc->SetPenStyle(CGraphicsContext::ENullPen);
		gc->SetBrushStyle(CGraphicsContext::ESolidBrush);
		gc->SetBrushColor(TRgb(0x12, 0x12, 0x12));
		gc->DrawRect(TRect(0, 0, iScreen.iWidth, iH));
		gc->SetBrushColor(TRgb(0x45, 0x91, 0xFF));
		gc->DrawRect(TRect(0, iH - Max(1, Dp(1)), iScreen.iWidth, iH));
		gc->SetBrushStyle(CGraphicsContext::ENullBrush);
		const TInt x = Dp(11);
		iOwner.BannerIcon(*gc, iKind, iId, TRect(TPoint(x, (iH - iIcon) / 2), TSize(iIcon, iIcon)), TRgb(0x12, 0x12, 0x12));
		gc->SetBrushStyle(CGraphicsContext::ENullBrush);
		gc->SetPenStyle(CGraphicsContext::ESolidPen);
		if (iFont[0] && iFont[1])
			{
			const TInt left = x + iIcon + Dp(11), width = iScreen.iWidth - left - Dp(11);
			const TInt h0 = iFont[0]->HeightInPixels(), h1 = iText.Length() ? iFont[1]->HeightInPixels() : 0;
			const TInt gap = h1 ? Dp(3) : 0, top = (iH - h0 - gap - h1) / 2;
			TBuf<80> title(iTitle);
			Fit(title, *iFont[0], width);
			gc->UseFont(iFont[0]);
			gc->SetPenColor(TRgb(255, 255, 255));
			gc->DrawText(title, TPoint(left, top + iFont[0]->AscentInPixels()));
			if (h1)
				{
				TBuf<160> text(iText);
				Fit(text, *iFont[1], width);
				gc->UseFont(iFont[1]);
				gc->SetPenColor(TRgb(0xC8, 0xC8, 0xC8));
				gc->DrawText(text, TPoint(left, top + h0 + gap + iFont[1]->AscentInPixels()));
				}
			gc->DiscardFont();
			}
		}
	void RunL()
		{
		TWsEvent e;
		iWs.GetEvent(e);
		if (e.Type() == EEventPointer)
			Pointer(*e.Pointer());
		iWs.EventReady(&iStatus);
		SetActive();
		}
	void DoCancel() { iWs.EventReadyCancel(); }
	void Pointer(const TPointerEvent& aE)
		{
		const TInt y = aE.iParentPosition.iY;				// the group's coordinates: the window moves
		switch (aE.iType)
			{
		case TPointerEvent::EButton1Down:
			iDown = ETrue;
			iMoved = EFalse;
			iDownY = y;
			break;
		case TPointerEvent::EDrag:
			if (iDown && (iState == EStanding || iState == EScrolling) && y - iDownY < -Dp(6))
				{
				iMoved = ETrue;
				iY = Max(-iH, y - iDownY);
				Place();
				}
			break;
		case TPointerEvent::EButton1Up:
			if (!iDown)
				break;
			iDown = EFalse;
			Hide();
			if (!iMoved)
				iOwner.BannerTouched(iKind, iId);
			break;
		default:
			break;
			}
		}

	MEtBanner& iOwner;
	RWsSession iWs;
	CWsScreenDevice* iDev = NULL;
	RWindowGroup iGroup;
	RWindow iWin;
	CPeriodic* iTimer = NULL;
	CEtFrames* iFrames = NULL;
	CFont* iFont[2] = { NULL, NULL };
	TSize iScreen;
	TInt iMode = -1, iH = 0, iY = 0, iIcon = 0, iDownY = 0;
	TState iState = EHidden;
	TBool iLine = ETrue, iLineOf = EFalse;
	TInt iOffset = 0, iOver = 0, iSignOf = -1, iSignSize = 0;
	TUint iFrom = 0;
	TUint iStood = 0;											// when the line had come down
	CFbsBitmap* iSign = NULL;
	CFbsBitmap* iSignMask = NULL;
	TBool iDown = EFalse, iMoved = EFalse;
	CEtEvent::TKind iKind = CEtEvent::EMessage;
	TInt iId = 0;
	TBuf<80> iTitle;
	TBuf<160> iText;
	};

#endif
