// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etlocation.h -- whether programs may ask where the device is: the positioning methods of the location server, all of them on or all of them off.
//
// The server keeps its methods as one text, "number,available,cost" one after the other, and watches it: a change counts for the next request. The working
// copy (key 4) is empty until the server has run for the first time; the list the system came with (key 1) then holds.
#ifndef ETLOCATION_H
#define ETLOCATION_H

#include <e32base.h>
#include <centralrepository.h>

class TEtLocation
	{
public:
	enum { ENone = -1, EOff, EOn };
	// ENone = this system has no positioning method
	static TInt Now()
		{
		TInt state = ENone;
		TRAP_IGNORE(ChangeL(ENone, state));
		return state;
		}
	static TInt Set(TBool aOn)
		{
		TInt state = ENone;
		TRAPD(r, ChangeL(aOn ? EOn : EOff, state));
		return r != KErrNone ? r : (state == ENone ? KErrNotFound : KErrNone);
		}
private:
	enum { KShipped = 1, KWorking = 4 };
	// aState: whether a method was available; aTo is written when it is not ENone
	static void ChangeL(TInt aTo, TInt& aState)
		{
		CRepository* const repo = CRepository::NewLC(TUid::Uid(0x101F500C));		// LocationSettingsPrivateCRKeys.h: KCRUidLocationSettings
		HBufC* const text = HBufC::NewLC(NCentralRepositoryConstants::KMaxUnicodeStringLength);
		TPtr list(text->Des());
		if (repo->Get(KWorking, list) != KErrNone || !list.Length())
			User::LeaveIfError(repo->Get(KShipped, list));
		TInt field = 0;
		for (TInt i = 0; i < list.Length(); i++)
			{
			if (list[i] == ',')
				{
				field++;
				continue;
				}
			if (field % 3 != 1 || (list[i] != '0' && list[i] != '1'))
				continue;
			if (aState != EOn)
				aState = list[i] == '1' ? EOn : EOff;
			if (aTo != ENone)
				list[i] = aTo == EOn ? '1' : '0';
			}
		if (aTo != ENone && aState != ENone)
			User::LeaveIfError(repo->Set(KWorking, list));
		CleanupStack::PopAndDestroy(2, repo);
		}
	};

#endif
