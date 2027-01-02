// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etvolume.h -- the volume keys' bar: over the full width at the top, the name on the left, the level beside it, whatever is in front. A finger on it
// sets the level. It goes by itself; it takes no focus. Measures and colours are those of the Etesian ROM's volume dialog.
#ifndef ETVOLUME_H
#define ETVOLUME_H

#include <w32std.h>
#include <e32property.h>
#include <apgwgnam.h>
#include "etbanner.h"
#include "etsounds.h"

class CEtVolume : public CActive
	{
public:
	static CEtVolume* NewL(MEtBanner& aOwner)
		{
		CEtVolume* const v = new (ELeave) CEtVolume(aOwner);
		CleanupStack::PushL(v);
		v->ConstructL();
		CleanupStack::Pop(v);
		return v;
		}
	~CEtVolume()
		{
		Cancel();
		delete iTouch;
		delete iTimer;
		delete iSounds;
		iKeys.Close();
		iWin.Close();
		iGroup.Close();
		if (iFont)
			iDev->ReleaseFont(iFont);
		delete iDev;
		iWs.Close();
		}

private:
	enum { ESettle = 60000, EStand = 2000000, ETop = 15, EKeyEvent = 1, ELevel = 1 };
	static TUid KeyCategory() { return TUid::Uid(0x10207263); }		// KPSUidMediaKeysEventNotifier
	static TUid LevelCategory() { return TUid::Uid(0xE70157A1); }		// the volume keys' service

	// the bar's own window server events
	class CTouch : public CActive
		{
	public:
		CTouch(CEtVolume& aBar) : CActive(EPriorityStandard), iBar(aBar) { CActiveScheduler::Add(this); }
		~CTouch() { Cancel(); }
		void Listen()
			{
			iBar.iWs.EventReady(&iStatus);
			SetActive();
			}
	private:
		void RunL()
			{
			TWsEvent e;
			iBar.iWs.GetEvent(e);
			if (e.Type() == EEventPointer)
				iBar.Touched(*e.Pointer());
			Listen();
			}
		void DoCancel() { iBar.iWs.EventReadyCancel(); }
		CEtVolume& iBar;
		};

	CEtVolume(MEtBanner& aOwner) : CActive(EPriorityStandard), iOwner(aOwner) { CActiveScheduler::Add(this); }
	void ConstructL()
		{
		User::LeaveIfError(iWs.Connect());
		iDev = new (ELeave) CWsScreenDevice(iWs);
		User::LeaveIfError(iDev->Construct());
		iGroup = RWindowGroup(iWs);
		User::LeaveIfError(iGroup.Construct(0x564F4C55, EFalse));
		iGroup.EnableReceiptOfFocus(EFalse);
		iGroup.SetOrdinalPosition(0, 20500);			// above the lock screen as well: music plays there
		CApaWindowGroupName* const name = CApaWindowGroupName::NewLC(iWs, iGroup.Identifier());
		name->SetHidden(ETrue);
		name->SetSystem(ETrue);
		name->SetWindowGroupName(iGroup);
		CleanupStack::PopAndDestroy(name);
		iWin = RWindow(iWs);
		User::LeaveIfError(iWin.Construct(iGroup, 1));
		iWin.SetBackgroundColor(TRgb(0x10, 0x10, 0x10));
		iWin.SetPointerGrab(ETrue);
		iWin.PointerFilter(EPointerFilterDrag, 0);
		iTimer = CPeriodic::NewL(CActive::EPriorityStandard);
		iSounds = new (ELeave) CEtSounds;
		RProperty::Get(LevelCategory(), ELevel, iLevel);
		Geometry();
		iWin.Activate();
		iWin.SetVisible(EFalse);
		iTouch = new (ELeave) CTouch(*this);
		iTouch->Listen();
		User::LeaveIfError(iKeys.Attach(KeyCategory(), EKeyEvent));
		iKeys.Subscribe(iStatus);
		SetActive();
		}
	void RunL()
		{
		const TInt r = iStatus.Int();
		if (r != KErrNone)
			{
			RDebug::Printf("PH: [etesianvolume] keys: %d", r);
			return;
			}
		iKeys.Subscribe(iStatus);
		SetActive();
		iSettling = ETrue;							// the service sets the new level at the same event
		After(ESettle);
		}
	void DoCancel() { iKeys.Cancel(); }

	void After(TInt aMicroSeconds)
		{
		iTimer->Cancel();
		iTimer->Start(aMicroSeconds, aMicroSeconds, TCallBack(Tick, this));
		}
	static TInt Tick(TAny* aThis)
		{
		CEtVolume* const self = static_cast<CEtVolume*>(aThis);
		if (self->iSettling)
			self->Show();
		else if (!self->iDown)
			{
			self->iTimer->Cancel();
			self->iWin.SetVisible(EFalse);
			self->iUp = EFalse;
			self->iWs.Flush();
			}
		return 1;
		}
	void Show()
		{
		iSettling = EFalse;
		TInt level = 0;
		if (RProperty::Get(LevelCategory(), ELevel, level) == KErrNone)
			{
			if (level >= ETop && iLevel >= ETop)
				iSounds->Play(CEtSounds::EVolumeMax);		// the key could not raise it
			iLevel = Max(0, Min((TInt)ETop, level));
			}
		Geometry();
		if (!iUp)
			{
			iUp = ETrue;
			iWin.SetVisible(ETrue);
			RDebug::Printf("PH: [etesianvolume] shown, level %d", iLevel);
			}
		Draw();
		After(EStand);
		}
	void Touched(const TPointerEvent& aEvent)
		{
		if (!iUp)
			return;
		if (aEvent.iType == TPointerEvent::EButton1Down || aEvent.iType == TPointerEvent::EDrag || aEvent.iType == TPointerEvent::EButton1Up)
			{
			iDown = aEvent.iType != TPointerEvent::EButton1Up;
			const TRect t = Track();
			const TInt level = Max(0, Min((TInt)ETop, ((aEvent.iPosition.iX - t.iTl.iX) * ETop + t.Width() / 2) / Max(1, t.Width())));
			if (level != iLevel)
				{
				iLevel = level;
				RProperty::Set(LevelCategory(), ELevel, level);
				Draw();
				}
			After(EStand);
			}
		}

	TInt Dp(TInt aN) const { return (aN * Min(iScreen.iWidth, iScreen.iHeight) + 160) / 320; }
	TRect Track() const { return TRect(TPoint(Dp(12 + 80), (iH - Dp(8)) / 2), TSize(iScreen.iWidth - Dp(12 + 80 + 12), Dp(8))); }
	void Geometry()
		{
		const TInt mode = iOwner.BannerMode(*iDev);
		if (mode == iMode && iFont)
			return;
		iMode = mode;
		iScreen = iDev->SizeInPixels();
		if (iFont)
			iDev->ReleaseFont(iFont);
		iFont = NULL;
		CFont* f = NULL;
		if (iDev->GetNearestFontInPixels(f, EtFontSpec(_L("Fira Sans"), Dp(16))) == KErrNone)
			iFont = f;
		iH = Dp(28);
		iWin.SetExtent(TPoint(0, 0), TSize(iScreen.iWidth, iH));
		}
	void Draw()
		{
		CWindowGc* gc = NULL;
		if (iDev->CreateContext(gc) != KErrNone || !gc)
			return;
		gc->Activate(iWin);
		iWin.Invalidate();
		iWin.BeginRedraw();
		gc->SetPenStyle(CGraphicsContext::ENullPen);
		gc->SetBrushStyle(CGraphicsContext::ESolidBrush);
		gc->SetBrushColor(TRgb(0x10, 0x10, 0x10));
		gc->DrawRect(TRect(TPoint(0, 0), TSize(iScreen.iWidth, iH)));
		TRect t = Track();
		gc->SetBrushColor(TRgb(0x3A, 0x3A, 0x3A));
		gc->DrawRect(t);
		t.iBr.iX = t.iTl.iX + t.Width() * iLevel / ETop;
		if (!t.IsEmpty())
			{
			gc->SetBrushColor(TRgb(0xCC, 0x00, 0xCC));
			gc->DrawRect(t);
			}
		if (iFont)
			{
			gc->SetBrushStyle(CGraphicsContext::ENullBrush);
			gc->SetPenStyle(CGraphicsContext::ESolidPen);
			gc->SetPenColor(TRgb(255, 255, 255));
			gc->UseFont(iFont);
			gc->DrawText(iLevel ? _L("Volume") : _L("Silent"), TPoint(Dp(12), (iH - iFont->HeightInPixels()) / 2 + iFont->AscentInPixels()));
			gc->DiscardFont();
			}
		iWin.EndRedraw();
		gc->Deactivate();
		delete gc;
		iWs.Flush();
		}

	MEtBanner& iOwner;						// for the screen mode
	RWsSession iWs;
	CWsScreenDevice* iDev = NULL;
	RWindowGroup iGroup;
	RWindow iWin;
	CTouch* iTouch = NULL;
	CPeriodic* iTimer = NULL;
	RProperty iKeys;
	CFont* iFont = NULL;
	TSize iScreen;
	TInt iMode = -1, iH = 0, iLevel = 0;
	CEtSounds* iSounds = NULL;
	TBool iUp = EFalse, iDown = EFalse, iSettling = EFalse;
	};

#endif
