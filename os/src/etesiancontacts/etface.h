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
	// aTop: one of the favourites
	const CFbsBitmap* Face(TContactItemId aId, const TDesC& aNumber, TInt aSide, TBool* aTop = NULL)
		{
		if (aTop)
			*aTop = EFalse;
		if (aSide <= 0 || (aId == KNullContactId && aNumber.Length() < 3))
			return NULL;
		for (TInt i = 0; i < iFaces.Count(); i++)
			{
			CFace* const f = iFaces[i];
			if (f->iFile || f->iSide != aSide || f->iId != aId || (aId == KNullContactId && f->iNumber != aNumber.Left(f->iNumber.MaxLength())))
				continue;
			f->iUsed = ++iClock;
			if (f->iRound != iRound)
				Wake();
			if (aTop)
				*aTop = f->iTop;
			return f->iBmp;
			}
		TRAP_IGNORE(NewFaceL(aId, aNumber, aSide));
		Wake();
		return NULL;
		}
	// the picture in a file
	const CFbsBitmap* Picture(const TDesC& aFile, TInt aSide)
		{
		if (aSide <= 0 || !aFile.Length())
			return NULL;
		for (TInt i = 0; i < iFaces.Count(); i++)
			if (iFaces[i]->iSide == aSide && iFaces[i]->iFile && *iFaces[i]->iFile == aFile)
				{
				iFaces[i]->iUsed = ++iClock;
				return iFaces[i]->iBmp;
				}
		TRAP_IGNORE(NewFaceL(KNullContactId, KNullDesC, aSide, &aFile));
		Wake();
		return NULL;
		}
	// that page is closed
	void DropPictures()
		{
		for (TInt i = iFaces.Count() - 1; i >= 0; i--)
			if (iFaces[i]->iFile && iFaces[i] != iNow)
				{
				delete iFaces[i];
				iFaces.Remove(i);
				}
		}
	// the contacts have changed: every picture is read again, the old one stays until then
	void Stale() { iRound++; }

private:
	enum { KFaces = 96, KBytes = 8 << 20, KLargest = 4096 };
	class CFace : public CBase
		{
	public:
		~CFace()
			{
			delete iBmp;
			delete iFile;
			}
		TContactItemId iId;
		TBuf<48> iNumber;
		HBufC* iFile;			// a picture out of a file: neither id nor number
		TInt iSide, iRound, iUsed;
		CFbsBitmap* iBmp;
		TBool iTop;
		};

	void NewFaceL(TContactItemId aId, const TDesC& aNumber, TInt aSide, const TDesC* aFile = NULL)
		{
		TInt bytes = 4 * aSide * aSide;
		for (TInt i = 0; i < iFaces.Count(); i++)
			bytes += 4 * iFaces[i]->iSide * iFaces[i]->iSide;
		while (iFaces.Count() >= KFaces || (bytes > KBytes && iFaces.Count() > 1))			// the one not drawn for the longest time goes
			{
			TInt old = -1;
			for (TInt i = 0; i < iFaces.Count(); i++)
				if (iFaces[i] != iNow && (old < 0 || iFaces[i]->iUsed < iFaces[old]->iUsed))
					old = i;
			bytes -= 4 * iFaces[old]->iSide * iFaces[old]->iSide;
			delete iFaces[old];
			iFaces.Remove(old);
			}
		CFace* const f = new (ELeave) CFace;
		CleanupStack::PushL(f);
		f->iId = aId;
		if (aId == KNullContactId)
			f->iNumber = aNumber.Left(f->iNumber.MaxLength());
		if (aFile)
			f->iFile = aFile->AllocL();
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
		const TBool news = aBmp || iNow->iBmp || iNow->iTop != iTop;
		iNow->iTop = iTop;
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
		iTop = EFalse;
		if (!iFs.Handle())
			User::LeaveIfError(iFs.Connect());
		if (iNow->iFile)
			{
			FileL(*iNow->iFile);
			return DecodeL();
			}
		iBook.OpenQuietL();
		TContactItemId id = iNow->iId;
		if (id == KNullContactId)
			{
			TBuf<CEtBook::KName> name;
			id = iBook.WhoL(iNow->iNumber, name);
			if (id == KNullContactId)
				return EFalse;
			}
		TFileName file;
		iData = iBook.PictureL(id, file, iTop);
		if (iData)
			{
			TRAPD(turned, iDec = CImageDecoder::DataNewL(iFs, *iData, CImageDecoder::EOptionAutoRotate));
			if (turned != KErrNone)
				iDec = CImageDecoder::DataNewL(iFs, *iData);
			const TSize s = iDec->FrameInfo(0).iOverallSizeInPixels;
			if (file.Length() && Min(s.iWidth, s.iHeight) * 3 < iNow->iSide * 2)
				{
				TRAP_IGNORE(FileL(file));			// too small for this plate: the file, if it is still there
				}
			}
		else if (file.Length())
			FileL(file);
		return iDec && DecodeL();
		}
	TBool DecodeL()
		{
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
		CImageDecoder* const d = OpenL(iFs, aFile);
		delete iDec;
		iDec = d;
		}
	// the middle square of the picture at the size of the plate
	static CFbsBitmap* SquareL(CFbsBitmap& aFrom, TInt aSide)
		{
		const TSize s = aFrom.SizeInPixels();
		const TInt side = Min(s.iWidth, s.iHeight);
		return ScaledL(aFrom, TRect(TPoint((s.iWidth - side) / 2, (s.iHeight - side) / 2), TSize(side, side)), TSize(aSide, aSide));
		}
public:
	// a photo that lies on its side and says so is decoded upright, by a decoder that can; the size it reports is the upright one
	static CImageDecoder* OpenL(RFs& aFs, const TDesC& aFile)
		{
		CImageDecoder* d = NULL;
		TRAPD(r, d = CImageDecoder::FileNewL(aFs, aFile, (CImageDecoder::TOptions)(CImageDecoder::EOptionAlwaysThread | CImageDecoder::EOptionAutoRotate)));
		if (r != KErrNone)
			d = CImageDecoder::FileNewL(aFs, aFile, CImageDecoder::EOptionAlwaysThread);
		return d;
		}
	// a part of a picture (32 bits a point) at another size
	static CFbsBitmap* ScaledL(CFbsBitmap& aFrom, const TRect& aPart, const TSize& aTo)
		{
		CFbsBitmap* const to = new (ELeave) CFbsBitmap;
		CleanupStack::PushL(to);
		User::LeaveIfError(to->Create(aTo, EColor16MU));
		const TInt x0 = aPart.iTl.iX, y0 = aPart.iTl.iY, stepX = (aPart.Width() << 8) / aTo.iWidth, stepY = (aPart.Height() << 8) / aTo.iHeight;
		aFrom.LockHeap();
		const TUint8* const from = (const TUint8*)aFrom.DataAddress();
		TUint8* const out = (TUint8*)to->DataAddress();
		const TInt sf = aFrom.DataStride(), st = to->DataStride();
		for (TInt y = 0; y < aTo.iHeight; y++)
			{
			const TInt fy = Max(0, y * stepY + stepY / 2 - 128), y1 = fy >> 8, wy = fy & 255, y2 = Min(y1 + 1, aPart.Height() - 1);
			const TUint32* const a = (const TUint32*)(from + (y0 + y1) * sf) + x0;
			const TUint32* const b = (const TUint32*)(from + (y0 + y2) * sf) + x0;
			TUint32* const line = (TUint32*)(out + y * st);
			for (TInt x = 0; x < aTo.iWidth; x++)
				{
				const TInt fx = Max(0, x * stepX + stepX / 2 - 128), x1 = fx >> 8, wx = fx & 255, x2 = Min(x1 + 1, aPart.Width() - 1);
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

private:
	CEtBook& iBook;
	MEtFaces& iOwner;
	RFs iFs;
	RPointerArray<CFace> iFaces;
	CFace* iNow = NULL;
	CImageDecoder* iDec = NULL;
	CFbsBitmap* iRaw = NULL;
	HBufC8* iData = NULL;
	TInt iRound = 0, iNowRound = 0, iClock = 0;
	TBool iBusy = EFalse, iTop = EFalse;
	};

#endif
