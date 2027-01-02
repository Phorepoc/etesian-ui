// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etkeep.h -- the settings of the shell in a backup of the phone. They live in the store of the developer menu, which no backup saves; so a copy of them is
// kept in a file of the shell, whose folder is saved. File and store carry the same number, a new one at each change. A file with another number was put
// there by a restored backup: its settings go into the store. With the same number the store is right, and what differs in it goes into the file.
#ifndef ETKEEP_H
#define ETKEEP_H

#include <f32file.h>
#include <e32debug.h>
#include <centralrepository.h>

class CEtKeep : public CActive
	{
public:
	// before anything reads a setting
	static CEtKeep* NewL()
		{
		CEtKeep* const k = new (ELeave) CEtKeep;
		CleanupStack::PushL(k);
		k->iStore = CRepository::NewL(TUid::Uid(0xE7015A01));
		k->iTimer = CPeriodic::NewL(EPriorityIdle);
		k->Start();
		CleanupStack::Pop(k);
		return k;
		}
	~CEtKeep()
		{
		Cancel();
		delete iTimer;
		delete iStore;
		}

private:
	// edge gestures, back swipe, squircles, double tap, Widgets, standby, single hand size, badges, row; 29 is the number; 30 the ground of applications, 31 the kind of banner, 32 the swipe distance, 33 to 35 look, colour and night of the standby screen, 36 to 39 what the edges do
	enum { KFirst = 20, KLast = 39, KNumber = 29, KCount = KLast - KFirst + 1, KSoon = 2000000 };
	struct TSettings
		{
		TInt iNumber;
		TBool iHas[KCount];
		TInt iValue[KCount];
		};

	CEtKeep() : CActive(EPriorityLow) { CActiveScheduler::Add(this); }
	void Start()
		{
		TSettings file;
		if (Load(file) && file.iNumber != Stored(KNumber))
			{
			TInt n = 0;
			for (TInt i = 0; i < KCount; i++)
				if (file.iHas[i])
					{
					Store(KFirst + i, file.iValue[i]);
					n++;
					}
			Store(KNumber, file.iNumber);
			RDebug::Printf("PH: [etesianhome] %d settings taken from a backup", n);
			}
		Listen();
		Later();
		}
	TInt Stored(TUint32 aKey) const
		{
		TInt v = 0;
		return iStore->Get(aKey, v) == KErrNone ? v : 0;
		}
	void Store(TUint32 aKey, TInt aValue)
		{
		TInt r = iStore->Set(aKey, aValue);
		if (r == KErrNotFound)
			r = iStore->Create(aKey, aValue);
		if (r != KErrNone)
			RDebug::Printf("PH: [etesianhome] setting %d not stored: %d", (TInt)aKey, r);
		}
	void Listen()
		{
		if (!IsActive() && iStore->NotifyRequest(0, 0, iStatus) == KErrNone)
			SetActive();
		}
	void RunL()
		{
		// the result is the changed key, or the mark for several of them, which is no error although it is below zero
		if (iStatus.Int() < KErrNone && (TUint32)iStatus.Int() != NCentralRepositoryConstants::KUnspecifiedKey)
			return;					// the store does not tell: the next start compares
		Listen();
		Later();
		}
	void DoCancel() { iStore->NotifyCancel(0, 0); }
	void Later()
		{
		iTimer->Cancel();
		iTimer->Start(KSoon, KSoon, TCallBack(Tick, this));
		}
	static TInt Tick(TAny* aSelf)
		{
		CEtKeep* const self = (CEtKeep*)aSelf;
		self->iTimer->Cancel();
		self->Keep();
		return EFalse;
		}
	void Keep()
		{
		TSettings now, file;
		TBool any = EFalse;
		for (TInt i = 0; i < KCount; i++)
			{
			now.iValue[i] = 0;
			now.iHas[i] = KFirst + i != KNumber && iStore->Get(KFirst + i, now.iValue[i]) == KErrNone;
			any = any || now.iHas[i];
			}
		const TBool there = Load(file);
		TBool same = there && file.iNumber == Stored(KNumber);
		for (TInt i = 0; i < KCount && same; i++)
			same = now.iHas[i] == file.iHas[i] && (!now.iHas[i] || now.iValue[i] == file.iValue[i]);
		if (same || (!there && !any))
			return;
		TTime t;
		t.UniversalTime();
		now.iNumber = I64LOW(t.Int64() / 1000) & 0x7FFFFFFF;
		if (there && now.iNumber == file.iNumber)
			now.iNumber ^= 1;
		// the file first: if the phone stops between the two, the next start takes the same settings from it
		if (Save(now) == KErrNone)
			Store(KNumber, now.iNumber);
		}
	static TInt Open(RFs& aFs)
		{
		TInt r = aFs.Connect();
		if (r != KErrNone)
			return r;
		aFs.CreatePrivatePath(EDriveC);
		return aFs.SetSessionToPrivate(EDriveC);
		}
	// lines of two numbers: setting, value
	static TBool Load(TSettings& aTo)
		{
		Mem::FillZ(&aTo, sizeof(aTo));
		RFs fs;
		TBuf8<512> all;
		TInt r = Open(fs);
		if (r == KErrNone)
			{
			RFile f;
			r = f.Open(fs, _L("settings.txt"), EFileRead | EFileShareReadersOnly);
			if (r == KErrNone)
				{
				r = f.Read(all);
				f.Close();
				}
			}
		fs.Close();
		if (r != KErrNone)
			return EFalse;
		TLex8 l(all);
		for (;;)
			{
			TInt key = 0, value = 0;
			l.SkipSpace();
			if (l.Val(key) != KErrNone)
				break;
			l.SkipSpace();
			if (l.Val(value) != KErrNone)
				break;
			if (key == KNumber)
				aTo.iNumber = value;
			else if (key >= KFirst && key <= KLast)
				{
				aTo.iHas[key - KFirst] = ETrue;
				aTo.iValue[key - KFirst] = value;
				}
			}
		return aTo.iNumber != 0;
		}
	static TInt Save(const TSettings& aFrom)
		{
		TBuf8<512> all;
		for (TInt i = 0; i < KCount; i++)
			if (aFrom.iHas[i])
				all.AppendFormat(_L8("%d %d\n"), KFirst + i, aFrom.iValue[i]);
		all.AppendFormat(_L8("%d %d\n"), KNumber, aFrom.iNumber);		// last: a file cut short has none and counts as absent
		RFs fs;
		TInt r = Open(fs);
		if (r == KErrNone)
			{
			RFile f;
			r = f.Replace(fs, _L("settings.txt"), EFileWrite);
			if (r == KErrNone)
				{
				r = f.Write(all);
				if (r == KErrNone)
					r = f.Flush();
				f.Close();
				}
			}
		fs.Close();
		RDebug::Printf("PH: [etesianhome] settings kept for a backup: %d", r);
		return r;
		}

	CRepository* iStore = NULL;
	CPeriodic* iTimer = NULL;
	};

#endif
