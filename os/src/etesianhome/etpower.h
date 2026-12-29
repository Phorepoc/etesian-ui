// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etpower.h -- the power key's menu as a sheet over whatever is in front, the lock screen included. The system asks for it: the application that owns the
// power key (SysAp) finds the property 'POWR' in the home screen's category, sets it to EAsked and does what the answer says. Without an answer it shows
// its own menu.
#ifndef ETPOWER_H
#define ETPOWER_H

#include <w32std.h>
#include <e32property.h>
#include <apgwgnam.h>
#include "etbanner.h"
#include "etsheet.h"

class MEtPower
	{
public:
	virtual void PowerLock() = 0;
	virtual void PowerCall() = 0;				// the dialler, past the lock screen
	};

class CEtPower : public CActive, private MEtSheet
	{
public:
	enum { KKey = 0x504F5752 };				// 'POWR'
	enum TState { ENone, EAsked, EShown, ESwitchOff, ERestart };

	static CEtPower* NewL(MEtBanner& aScreen, MEtPower& aOwner, TUid aCategory)
		{
		CEtPower* const p = new (ELeave) CEtPower(aScreen, aOwner, aCategory);
		CleanupStack::PushL(p);
		p->ConstructL();
		CleanupStack::Pop(p);
		return p;
		}
	~CEtPower()
		{
		Cancel();
		RProperty::Delete(iCategory, KKey);			// the system shows its own menu again
		iAsk.Close();
		delete iEvents;
		delete iSheet;
		delete iShapes;
		iWin.Close();
		iGroup.Close();
		DropFonts();
		delete iDev;
		iWs.Close();
		}

private:
	enum TRow { ERowOff, ERowRestart, ERowLock, ERowCall };

	class CEvents : public CActive
		{
	public:
		CEvents(CEtPower& aMenu) : CActive(EPriorityStandard), iMenu(aMenu) { CActiveScheduler::Add(this); }
		~CEvents() { Cancel(); }
		void Listen()
			{
			iMenu.iWs.EventReady(&iStatus);
			SetActive();
			}
	private:
		void RunL()
			{
			TWsEvent e;
			iMenu.iWs.GetEvent(e);
			iMenu.Event(e);
			Listen();
			}
		void DoCancel() { iMenu.iWs.EventReadyCancel(); }
		CEtPower& iMenu;
		};

	CEtPower(MEtBanner& aScreen, MEtPower& aOwner, TUid aCategory) : CActive(EPriorityStandard), iScreenOwner(aScreen), iOwner(aOwner), iCategory(aCategory)
		{
		CActiveScheduler::Add(this);
		iFont[0] = iFont[1] = NULL;
		}
	void ConstructL()
		{
		User::LeaveIfError(iWs.Connect());
		iDev = new (ELeave) CWsScreenDevice(iWs);
		User::LeaveIfError(iDev->Construct());
		iGroup = RWindowGroup(iWs);
		User::LeaveIfError(iGroup.Construct(0x504F5752, EFalse));
		iGroup.EnableReceiptOfFocus(EFalse);
		iGroup.SetOrdinalPosition(0, 21000);				// above the lock screen
		CApaWindowGroupName* const name = CApaWindowGroupName::NewLC(iWs, iGroup.Identifier());
		name->SetHidden(ETrue);
		name->SetSystem(ETrue);
		name->SetWindowGroupName(iGroup);
		CleanupStack::PopAndDestroy(name);
		iWin = RWindow(iWs);
		User::LeaveIfError(iWin.Construct(iGroup, 1));
		iSeeThrough = iWin.SetTransparencyAlphaChannel() == KErrNone;
		iWin.SetBackgroundColor(iSeeThrough ? TRgb(0, 0, 0, 0) : TRgb(0, 0, 0));
		iWin.SetPointerGrab(ETrue);
		iWin.PointerFilter(EPointerFilterDrag, 0);
		iShapes = new (ELeave) CEtShapes;
		iSheet = new (ELeave) CEtSheet(*this, *iShapes);
		Geometry();
		iWin.Activate();
		iWin.SetVisible(EFalse);
		iEvents = new (ELeave) CEvents(*this);
		iEvents->Listen();
		RProperty::Delete(iCategory, KKey);
		User::LeaveIfError(RProperty::Define(iCategory, KKey, RProperty::EInt, TSecurityPolicy(TSecurityPolicy::EAlwaysPass),
			TSecurityPolicy(ECapabilityWriteDeviceData)));
		User::LeaveIfError(RProperty::Set(iCategory, KKey, ENone));
		User::LeaveIfError(iAsk.Attach(iCategory, KKey));
		iAsk.Subscribe(iStatus);
		SetActive();
		}
	void RunL()
		{
		if (iStatus.Int() != KErrNone)
			return;
		iAsk.Subscribe(iStatus);
		SetActive();
		TInt state = ENone;
		if (iAsk.Get(state) == KErrNone && state == EAsked)
			Show();
		}
	void DoCancel() { iAsk.Cancel(); }

	void Show()
		{
		RProperty::Set(iCategory, KKey, EShown);
		Geometry();
		iSheet->Begin(0, KNullDesC);
		iSheet->Row(_L("Switch off"));
		iSheet->Row(_L("Restart"));
		iSheet->Row(_L("Lock phone"));
		iSheet->Row(_L("Emergency call"));
		iSheet->Show(TRect(iScreen), Unit(), *iFont[0], *iFont[1]);
		iGroup.EnableReceiptOfFocus(ETrue);
		iWin.SetVisible(ETrue);
		Draw();
		RDebug::Printf("PH: [etesianpower] shown (see-through %d)", iSeeThrough);
		}
	void Away(TState aState)
		{
		iWin.SetVisible(EFalse);
		iGroup.EnableReceiptOfFocus(EFalse);
		iWs.Flush();
		RProperty::Set(iCategory, KKey, aState);
		RDebug::Printf("PH: [etesianpower] answer %d", aState);
		}
	void SheetPicked(TInt, TInt aRow) { iPicked = aRow; }
	void Event(const TWsEvent& aEvent)
		{
		if (!iSheet->Visible())
			return;
		iPicked = -1;
		if (aEvent.Type() == EEventPointer)
			{
			if (!iSheet->Pointer(*aEvent.Pointer()))
				return;
			}
		else if (aEvent.Type() == EEventKey)
			iSheet->Key(aEvent.Key()->iCode);
		else
			return;
		if (iSheet->Visible())
			{
			Draw();
			return;
			}
		Away(iPicked == ERowOff ? ESwitchOff : (iPicked == ERowRestart ? ERestart : ENone));
		if (iPicked == ERowLock)
			iOwner.PowerLock();
		else if (iPicked == ERowCall)
			iOwner.PowerCall();
		}

	TInt Unit() const { return Min(iScreen.iWidth, iScreen.iHeight) * 256 / 320; }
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
		const TInt mode = iScreenOwner.BannerMode(*iDev);
		if (mode == iMode && iFont[1])
			return;
		iMode = mode;
		iScreen = iDev->SizeInPixels();
		DropFonts();
		for (TInt i = 0; i < 2; i++)
			{
			TFontSpec spec = EtFontSpec(_L("Fira Sans"), ((i ? 17 : 14) * Unit() + 128) >> 8);
			spec.iFontStyle.SetStrokeWeight(EStrokeWeightBold);
			CFont* f = NULL;
			if (iDev->GetNearestFontInPixels(f, spec) == KErrNone)
				iFont[i] = f;
			}
		iWin.SetExtent(TPoint(0, 0), iScreen);
		}
	void Draw()
		{
		CWindowGc* gc = NULL;
		if (!iFont[0] || !iFont[1] || iDev->CreateContext(gc) != KErrNone || !gc)
			return;
		gc->Activate(iWin);
		iWin.Invalidate();
		iWin.BeginRedraw();
		iSheet->Draw(*gc);
		iWin.EndRedraw();
		gc->Deactivate();
		delete gc;
		iWs.Flush();
		}

	MEtBanner& iScreenOwner;				// for the screen mode
	MEtPower& iOwner;
	TUid iCategory;
	RWsSession iWs;
	CWsScreenDevice* iDev = NULL;
	RWindowGroup iGroup;
	RWindow iWin;
	CEvents* iEvents = NULL;
	CEtShapes* iShapes = NULL;
	CEtSheet* iSheet = NULL;
	RProperty iAsk;
	CFont* iFont[2];
	TSize iScreen;
	TInt iMode = -1, iPicked = -1;
	TBool iSeeThrough = EFalse;
	};

#endif
