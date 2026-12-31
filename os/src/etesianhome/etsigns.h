// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etsigns.h -- the small signs of the status bar, each there only while its state is: a WiFi connection in use, the position in use, Bluetooth on, an alarm
// set, a silent profile. The system publishes every one of them as a property or as a key of a central repository; a source this device lacks has no sign.
#ifndef ETSIGNS_H
#define ETSIGNS_H

#include <e32base.h>
#include <e32debug.h>
#include <e32property.h>
#include <centralrepository.h>
#include "etmusic.h"

struct TEtSignSource
	{
	const TText* iGlyph;
	TUint iUid, iKey;
	TBool iProperty;		// else a key of a repository
	TInt iFrom, iTo;		// the values that show the sign
	};

class CEtSign : public CActive
	{
public:
	static CEtSign* NewL(const TEtSignSource& aSource, const TCallBack& aChanged)
		{
		CEtSign* const s = new (ELeave) CEtSign(aSource, aChanged);
		CleanupStack::PushL(s);
		if (aSource.iProperty)
			User::LeaveIfError(s->iState.Attach(TUid::Uid(aSource.iUid), aSource.iKey));
		else
			s->iRepo = CRepository::NewL(TUid::Uid(aSource.iUid));
		CActiveScheduler::Add(s);
		s->Read();
		CleanupStack::Pop(s);
		return s;
		}
	~CEtSign()
		{
		Cancel();
		iState.Close();
		delete iRepo;
		delete iBitmap;
		delete iMask;
		}
	// aSize high and wide, with its right side at aRight
	void Draw(CBitmapContext& aGc, TInt aRight, TInt aMiddle, TInt aSize)
		{
		if (iSize != aSize)
			{
			iSize = aSize;
			EtGlyph(CEikonEnv::Static()->FsSession(), TPtrC(iSource.iGlyph), aSize, iBitmap, iMask);
			}
		if (!iBitmap || !iMask)
			return;
		const TSize s = iBitmap->SizeInPixels();
		aGc.SetBrushStyle(CGraphicsContext::ENullBrush);
		aGc.BitBltMasked(TPoint(aRight - (aSize + s.iWidth) / 2, aMiddle - s.iHeight / 2), iBitmap, TRect(TPoint(0, 0), s), iMask, EFalse);
		}
	TBool On() const { return iOn; }
private:
	CEtSign(const TEtSignSource& aSource, const TCallBack& aChanged) : CActive(EPriorityLow), iSource(aSource), iChanged(aChanged) {}
	void Read()
		{
		TInt v = -1, r = KErrNone;
		if (iRepo)
			{
			r = iRepo->NotifyRequest(iSource.iKey, iStatus);
			if (r == KErrNone)
				SetActive();
			r = iRepo->Get(iSource.iKey, v);
			}
		else
			{
			iState.Subscribe(iStatus);		// a property nobody has made yet: it waits until the state is there
			SetActive();
			r = iState.Get(v);
			}
		const TBool on = r == KErrNone && v >= iSource.iFrom && v <= iSource.iTo;
		if (on == iOn)
			return;
		iOn = on;
		RDebug::Print(_L("PH: [etesianhome] sign %s: %d"), iSource.iGlyph, iOn);
		iChanged.CallBack();
		}
	void RunL()
		{
		if (iStatus.Int() != KErrPermissionDenied)
			Read();
		}
	void DoCancel()
		{
		if (iRepo)
			iRepo->NotifyCancel(iSource.iKey);
		else
			iState.Cancel();
		}

	const TEtSignSource& iSource;
	TCallBack iChanged;
	RProperty iState;
	CRepository* iRepo = NULL;
	TBool iOn = EFalse;
	TInt iSize = 0;
	CFbsBitmap* iBitmap = NULL;
	CFbsBitmap* iMask = NULL;
	};

class CEtSigns : public CBase
	{
public:
	// aChanged: the status bar is to be drawn again
	CEtSigns(const TCallBack& aChanged)
		{
		static const TEtSignSource KSources[ECount] =
			{
			{ _S("internet"), 0x101F8EC5, 2, ETrue, 2, 3 },				// wlaninternalpskeys.h KPSWlanIndicator: active, active and secure
			{ _S("location"), 0x101F7A79, 1, ETrue, 1, 2 },				// locationfwdomainpskeys.h KPosIntGpsHwStatus: on, finding or giving positions
			{ _S("bluetooth"), 0x10204DA9, 1, EFalse, 1, 1 },			// btserversdkcrkeys.h KBTPowerState
			{ _S("alarm"), 0x101F5027, 102, ETrue, 101, 101 },			// ASShdAlarm.h KWakeupAlarmPubSubKey: EActiveWakeupAlarmSet
			{ _S("silent"), 0x101F8798, 0x7E000002, EFalse, 4, 4 },		// ProfileEngineSDKCRKeys.h KProEngActiveRingingType
			};
		for (TInt i = 0; i < ECount; i++)
			TRAP_IGNORE(iSign[i] = CEtSign::NewL(KSources[i], aChanged));
		}
	~CEtSigns()
		{
		for (TInt i = 0; i < ECount; i++)
			delete iSign[i];
		}
	// from aRight to the left, as far as there is room up to aLeft
	void Draw(CBitmapContext& aGc, TInt aLeft, TInt aRight, TInt aMiddle, TInt aSize, TInt aGap)
		{
		for (TInt i = 0; i < ECount; i++)
			{
			if (!iSign[i] || !iSign[i]->On())
				continue;
			if (aRight - aSize < aLeft)
				return;
			iSign[i]->Draw(aGc, aRight, aMiddle, aSize);
			aRight -= aSize + aGap;
			}
		}
private:
	enum { ECount = 5 };
	CEtSign* iSign[ECount] = {};
	};

#endif
