// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etcallbar.h -- the call that runs, for the status bar: green while there is one, with its state and its time (as on the N9); a touch goes back to the call.
// The state is the telephony server's property, so every program's call counts.
#ifndef ETCALLBAR_H
#define ETCALLBAR_H

#include <e32base.h>
#include <e32debug.h>
#include <e32property.h>
#include <ctsydomainpskeys.h>

class MEtCallBar
	{
public:
	virtual void CallBarChanged() = 0;
	};

class CEtCallBar : public CActive
	{
public:
	enum { KPhone = 0x100058B3 };		// the Phone application

	static CEtCallBar* NewL(MEtCallBar& aOwner)
		{
		CEtCallBar* const c = new (ELeave) CEtCallBar(aOwner);
		CleanupStack::PushL(c);
		User::LeaveIfError(c->iProperty.Attach(KPSUidCtsyCallInformation, KCTsyCallState));
		c->iSecond = CPeriodic::NewL(CActive::EPriorityLow);
		CActiveScheduler::Add(c);
		c->Read();
		CleanupStack::Pop(c);
		return c;
		}
	~CEtCallBar()
		{
		Cancel();
		delete iSecond;
		iProperty.Close();
		}
	TBool There() const { return iState > EPSCTsyCallStateNone; }
	void Text(TDes& aText) const
		{
		switch (iState)
			{
		case EPSCTsyCallStateRinging:
			aText = _L("Incoming call");
			break;
		case EPSCTsyCallStateAlerting:
		case EPSCTsyCallStateDialling:
			aText = _L("Calling");
			break;
		case EPSCTsyCallStateHold:
			aText = _L("Call on hold");
			break;
		case EPSCTsyCallStateDisconnecting:
			aText = _L("Call ended");
			break;
		default:
			aText = _L("Call");
			if (iState == EPSCTsyCallStateConnected && iSince)
				{
				const TInt s = (TInt)((TInt64)(User::NTickCount() - iSince) / 1000);
				aText.AppendFormat(_L("  %d:%02d"), s / 60, s % 60);
				}
			}
		}

private:
	CEtCallBar(MEtCallBar& aOwner) : CActive(EPriorityStandard), iOwner(aOwner) {}
	void Read()
		{
		iProperty.Subscribe(iStatus);
		SetActive();
		TInt v = EPSCTsyCallStateNone;
		if (iProperty.Get(v) != KErrNone)
			v = EPSCTsyCallStateNone;
		if (v == iState)
			return;
		// the time runs from the moment the other side answers; a call that was already there when this program started shows none
		if (v == EPSCTsyCallStateConnected && iState > EPSCTsyCallStateNone && !iSince)
			iSince = User::NTickCount() | 1;
		if (v <= EPSCTsyCallStateNone)
			iSince = 0;
		iState = v;
		if (iState == EPSCTsyCallStateConnected && iSince)
			{
			if (!iSecond->IsActive())
				iSecond->Start(1000000, 1000000, TCallBack(Second, this));
			}
		else
			iSecond->Cancel();
		RDebug::Printf("PH: [etesianhome] call state %d", iState);
		iOwner.CallBarChanged();
		}
	static TInt Second(TAny* aSelf)
		{
		static_cast<CEtCallBar*>(aSelf)->iOwner.CallBarChanged();
		return 1;
		}
	void RunL() { Read(); }
	void DoCancel() { iProperty.Cancel(); }

	MEtCallBar& iOwner;
	RProperty iProperty;
	CPeriodic* iSecond = NULL;
	TInt iState = EPSCTsyCallStateNone;
	TUint32 iSince = 0;
	};

#endif
