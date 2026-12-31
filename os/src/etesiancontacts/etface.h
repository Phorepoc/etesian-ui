// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etface.h -- the pictures of people, cut to a square of the size asked for; the caller draws them through the mask of its plate. A picture is read and decoded
// when it is asked for the first time, one after the other and only while nothing else is to do; until then, and for people without one, there is none and the
// plate shows the initials. The source is the contact: its small picture, or for a large plate the file the small one was made from.
#ifndef ETFACE_H
#define ETFACE_H

#include <fbs.h>
#include <f32file.h>
#include <imageconversion.h>
#include "etbook.h"

class MEtFaces
	{
public:
	virtual void FaceReady() = 0;
	};

class CEtFaces : public CActive
	{
public:
	CEtFaces(CEtBook& aBook, MEtFaces& aOwner) : CActive(EPriorityIdle), iBook(aBook), iOwner(aOwner) { CActiveScheduler::Add(this); }
	~CEtFaces()
		{
		Cancel();
		Drop();
		iFaces.ResetAndDestroy();
		iFs.Close();
		}
	// the picture of a person, by id or by number (then the id is KNullContactId); NULL = none, or not yet
	const CFbsBitmap* Face(TContactItemId aId, const TDesC& aNumber, TInt aSide)
		{
		if (aSide <= 0 || (aId == KNullContactId && aNumber.Length() < 3))
			return NULL;
		for (TInt i = 0; i < iFaces.Count(); i++)
			{
			CFace* const f = iFaces[i];
			if (f->iSide != aSide || f->iId != aId || (aId == KNullContactId && f->iNumber != aNumber.Left(f->iNumber.MaxLength())))
				continue;
			f->iUsed = ++iClock;
			if (f->iRound != iRound)
				Wake();
			return f->iBmp;
			}
		TRAP_IGNORE(NewFaceL(aId, aNumber, aSide));
		Wake();
		return NULL;
		}
	// the contacts have changed: every picture is read again, the old one stays until then
	void Stale() { iRound++; }

private:
	enum { KFaces = 96, KLargest = 4096 };
	class CFace : public CBase
		{
	public:
		~CFace() { delete iBmp; }
		TContactItemId iId;
		TBuf<48> iNumber;
		TInt iSide, iRound, iUsed;
		CFbsBitmap* iBmp;
		};

	void NewFaceL(TContactItemId aId, const TDesC& aNumber, TInt aSide)
		{
		if (iFaces.Count() >= KFaces)			// the one not drawn for the longest time goes
			{
			TInt old = -1;
			for (TInt i = 0; i < iFaces.Count(); i++)
				if (iFaces[i] != iNow && (old < 0 || iFaces[i]->iUsed < iFaces[old]->iUsed))
					old = i;
			delete iFaces[old];
			iFaces.Remove(old);
			}
		CFace* const f = new (ELeave) CFace;
		CleanupStack::PushL(f);
		f->iId = aId;
		if (aId == KNullContactId)
			f->iNumber = aNumber.Left(f->iNumber.MaxLength());
		f->iSide = aSide;
		f->iRound = iRound - 1;
		f->iUsed = ++iClock;
		iFaces.AppendL(f);
		CleanupStack::Pop(f);
		}
	void Wake()
		{
		if (IsActive() || iBusy)
			return;
		TRequestStatus* s = &iStatus;
		iStatus = KRequestPending;
		SetActive();
		User::RequestComplete(s, KErrNone);
		}
	void Drop()
		{
		delete iDec;
		iDec = NULL;
		delete iRaw;
		iRaw = NULL;
		delete iData;
		iData = NULL;
		}
	void DoCancel()
		{
		if (iDec)
			iDec->Cancel();
		}
	void RunL()
		{
		iBusy = ETrue;			// a page drawn from here asks for pictures again
		const TBool more = Step();
		iBusy = EFalse;
		if (more)
			Wake();
		}
	// ETrue = go on with the next one; else a decoder runs, or nothing is left to do
	TBool Step()
		{
		if (iDec)
			{
			CFbsBitmap* b = NULL;
			TInt r = iStatus.Int();
			if (r == KErrNone || r == KErrUnderflow)
				TRAP(r, b = SquareL(*iRaw, iNow->iSide));
			Done(b, r);
			}
		// the one drawn last comes first
		iNow = NULL;
		for (TInt i = 0; i < iFaces.Count(); i++)
			if (iFaces[i]->iRound != iRound && (!iNow || iFaces[i]->iUsed > iNow->iUsed))
				iNow = iFaces[i];
		if (!iNow)
			return EFalse;
		iNowRound = iRound;
		TBool begun = EFalse;
		TRAPD(r, begun = BeginL());
		if (r == KErrNone && begun)
			return EFalse;
		Done(NULL, r);
		return ETrue;
		}
	void Done(CFbsBitmap* aBmp, TInt aErr)
		{
		Drop();
		if (aErr != KErrNone)
			RDebug::Printf("PH: [etface] a picture cannot be shown: %d", aErr);
		const TBool news = aBmp || iNow->iBmp;
		delete iNow->iBmp;
		iNow->iBmp = aBmp;
		iNow->iRound = iNowRound;
		iNow = NULL;
		if (news)
			iOwner.FaceReady();
		}
	// EFalse = this person has no picture
	TBool BeginL()
		{
		iBook.OpenQuietL();
		TContactItemId id = iNow->iId;
		if (id == KNullContactId)
			{
			TBuf<CEtBook::KName> name;
			id = iBook.WhoL(iNow->iNumber, name);
			if (id == KNullContactId)
				return EFalse;
			}
		if (!iFs.Handle())
			User::LeaveIfError(iFs.Connect());
		TFileName file;
		iData = iBook.PictureL(id, file);
		if (iData)
			{
			iDec = CImageDecoder::DataNewL(iFs, *iData);
			const TSize s = iDec->FrameInfo(0).iOverallSizeInPixels;
			if (file.Length() && Min(s.iWidth, s.iHeight) * 3 < iNow->iSide * 2)
				{
				TRAP_IGNORE(FileL(file));			// too small for this plate: the file, if it is still there
				}
			}
		else if (file.Length())
			FileL(file);
		if (!iDec)
			return EFalse;
		const TSize s = iDec->FrameInfo(0).iOverallSizeInPixels;
		if (s.iWidth <= 0 || s.iHeight <= 0)
			User::Leave(KErrCorrupt);
		// the decoder halves the size up to three times
		TInt n = 0;
		while (n < 3 && (Min(s.iWidth, s.iHeight) >> (n + 1)) >= iNow->iSide)
			n++;
		const TInt up = (1 << n) - 1;
		const TSize to((s.iWidth + up) >> n, (s.iHeight + up) >> n);
		if (to.iWidth > KLargest || to.iHeight > KLargest)
			User::Leave(KErrTooBig);
		iRaw = new (ELeave) CFbsBitmap;
		User::LeaveIfError(iRaw->Create(to, EColor16MU));
		iDec->Convert(&iStatus, *iRaw, 0);
		SetActive();
		return ETrue;
		}
	void FileL(const TDesC& aFile)
		{
		CImageDecoder* const d = CImageDecoder::FileNewL(iFs, aFile, CImageDecoder::EOptionAlwaysThread);
		delete iDec;
		iDec = d;
		}
	// the middle square of the picture at the size of the plate
	static CFbsBitmap* SquareL(CFbsBitmap& aFrom, TInt aSide)
		{
		CFbsBitmap* const to = new (ELeave) CFbsBitmap;
		CleanupStack::PushL(to);
		User::LeaveIfError(to->Create(TSize(aSide, aSide), EColor16MU));
		const TSize s = aFrom.SizeInPixels();
		const TInt side = Min(s.iWidth, s.iHeight), x0 = (s.iWidth - side) / 2, y0 = (s.iHeight - side) / 2;
		const TInt step = (side << 8) / aSide;
		aFrom.LockHeap();
		const TUint8* const from = (const TUint8*)aFrom.DataAddress();
		TUint8* const out = (TUint8*)to->DataAddress();
		const TInt sf = aFrom.DataStride(), st = to->DataStride();
		for (TInt y = 0; y < aSide; y++)
			{
			const TInt fy = Max(0, y * step + step / 2 - 128), y1 = fy >> 8, wy = fy & 255, y2 = Min(y1 + 1, side - 1);
			const TUint32* const a = (const TUint32*)(from + (y0 + y1) * sf) + x0;
			const TUint32* const b = (const TUint32*)(from + (y0 + y2) * sf) + x0;
			TUint32* const line = (TUint32*)(out + y * st);
			for (TInt x = 0; x < aSide; x++)
				{
				const TInt fx = Max(0, x * step + step / 2 - 128), x1 = fx >> 8, wx = fx & 255, x2 = Min(x1 + 1, side - 1);
				TUint32 c = 0xFF000000;
				for (TInt k = 0; k < 24; k += 8)
					{
					const TInt top = ((a[x1] >> k) & 255) * (256 - wx) + ((a[x2] >> k) & 255) * wx;
					const TInt low = ((b[x1] >> k) & 255) * (256 - wx) + ((b[x2] >> k) & 255) * wx;
					c |= (TUint32)((top * (256 - wy) + low * wy + 32768) >> 16) << k;
					}
				line[x] = c;
				}
			}
		aFrom.UnlockHeap();
		CleanupStack::Pop(to);
		return to;
		}

	CEtBook& iBook;
	MEtFaces& iOwner;
	RFs iFs;
	RPointerArray<CFace> iFaces;
	CFace* iNow = NULL;
	CImageDecoder* iDec = NULL;
	CFbsBitmap* iRaw = NULL;
	HBufC8* iData = NULL;
	TInt iRound = 0, iNowRound = 0, iClock = 0;
	TBool iBusy = EFalse;
	};

#endif
