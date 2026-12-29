// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etcall.h -- dials a number the way the system wants it: an emergency number through the Phone application's emergency call (it works without a SIM card and
// with a locked phone), every other number through CTelephony. The Phone application shows the call in both cases.
#ifndef ETCALL_H
#define ETCALL_H

#include <e32base.h>
#include <e32debug.h>
#include <etel3rdparty.h>
#include <CPhCltEmergencyCall.h>
#include <MPhCltEmergencyCallObserver.h>
#include <PhCltTypes.h>

class MEtCaller
	{
public:
	virtual void CallResult(TInt aErr) = 0;
	};

class CEtCall : public CActive, public MPhCltEmergencyCallObserver
	{
public:
	CEtCall(MEtCaller& aOwner) : CActive(EPriorityStandard), iOwner(aOwner), iParamsPckg(iParams) { CActiveScheduler::Add(this); }
	~CEtCall()
		{
		Cancel();
		delete iTel;
		delete iEmergency;
		}

	void DialL(const TDesC& aNumber)
		{
		if (IsActive() || !aNumber.Length())
			return;
		if (IsEmergency(aNumber))
			{
			RDebug::Printf("PH: [etcall] emergency call");
			iEmergency->DialEmergencyCallL(aNumber.Left(KPhCltTelephoneNumberLength));
			return;
			}
		if (!iTel)
			iTel = CTelephony::NewL();
		iParams.iIdRestrict = CTelephony::ESendMyId;
		CTelephony::TTelNumber n(aNumber.Left(CTelephony::KMaxTelNumberSize));
		iTel->DialNewCall(iStatus, iParamsPckg, n, iCallId);
		SetActive();
		}

	void HandleEmergencyDialL(const TInt aStatus) { iOwner.CallResult(aStatus); }

private:
	TBool IsEmergency(const TDesC& aNumber)
		{
		TBool yes = EFalse;
		if (!iEmergency)
			{
			TRAPD(e, iEmergency = CPhCltEmergencyCall::NewL(this));
			if (e != KErrNone)
				RDebug::Printf("PH: [etcall] no emergency calls: %d", e);
			}
		if (iEmergency && iEmergency->IsEmergencyPhoneNumber(aNumber.Left(KPhCltTelephoneNumberLength), yes) != KErrNone)
			yes = EFalse;
		return yes;
		}
	void RunL() { iOwner.CallResult(iStatus.Int()); }
	void DoCancel() { iTel->CancelAsync(CTelephony::EDialNewCallCancel); }

	MEtCaller& iOwner;
	CPhCltEmergencyCall* iEmergency = NULL;
	CTelephony* iTel = NULL;
	CTelephony::TCallId iCallId;
	CTelephony::TCallParamsV1 iParams;
	CTelephony::TCallParamsV1Pckg iParamsPckg;
	};

#endif
