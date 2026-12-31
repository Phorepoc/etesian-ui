// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etpics.h -- choosing a picture for a person: the pictures in the Images folders of the phone and of its card, newest first (CEtPictures), and the small JPEG
// that goes into the contact, as the stock Phonebook keeps it (CEtSmall).
#ifndef ETPICS_H
#define ETPICS_H

#include <bitdev.h>
#include <bitstd.h>
#include <pathinfo.h>
#include "etface.h"

class MEtPictures
	{
public:
	virtual void PicturesCome() = 0;			// the list is complete
	virtual void SmallDone(TInt aErr, const TDesC8& aData, const TDesC& aFile) = 0;
	};

// one folder at a time, while nothing else is to do
class CEtPictures : public CActive
	{
public:
	CEtPictures(MEtPictures& aOwner) : CActive(EPriorityIdle), iOwner(aOwner) { CActiveScheduler::Add(this); }
	~CEtPictures()
		{
		Cancel();
		iDirs.ResetAndDestroy();
		iPics.ResetAndDestroy();
		iFs.Close();
		}
	void StartL()
		{
		Cancel();
		iDirs.ResetAndDestroy();
		iPics.ResetAndDestroy();
		if (!iFs.Handle())
			User::LeaveIfError(iFs.Connect());
		TFileName root(PathInfo::PhoneMemoryRootPath());
		root.Append(PathInfo::ImagesPath());
		DirL(root);
		root = PathInfo::MemoryCardRootPath();
		root.Append(PathInfo::ImagesPath());
		DirL(root);
		iReady = EFalse;
		Next();
		}
	TBool Ready() const { return iReady; }
	TInt Count() const { return iReady ? iPics.Count() : 0; }
	const TDesC& File(TInt aAt) const { return *iPics[aAt]->iFile; }

private:
	class CPic : public CBase
		{
	public:
		~CPic() { delete iFile; }
		HBufC* iFile;
		TTime iTime;
		};
	static TInt Newer(const CPic& aA, const CPic& aB) { return aA.iTime > aB.iTime ? -1 : aA.iTime < aB.iTime ? 1 : aA.iFile->CompareF(*aB.iFile); }
	static TBool IsPicture(const TDesC& aName)
		{
		const TInt dot = aName.LocateReverse('.');
		if (dot < 0)
			return EFalse;
		const TPtrC e(aName.Mid(dot));
		return !e.CompareF(_L(".jpg")) || !e.CompareF(_L(".jpeg")) || !e.CompareF(_L(".png")) || !e.CompareF(_L(".gif")) || !e.CompareF(_L(".bmp"));
		}
	void DirL(const TDesC& aPath)
		{
		HBufC* const p = aPath.AllocLC();
		iDirs.AppendL(p);
		CleanupStack::Pop(p);
		}
	void Next()
		{
		TRequestStatus* s = &iStatus;
		iStatus = KRequestPending;
		SetActive();
		User::RequestComplete(s, KErrNone);
		}
	void DoCancel() {}
	void RunL()
		{
		if (!iDirs.Count())
			{
			iReady = ETrue;
			RDebug::Printf("PH: [etpics] %d pictures", iPics.Count());
			iOwner.PicturesCome();
			return;
			}
		HBufC* const dir = iDirs[iDirs.Count() - 1];
		iDirs.Remove(iDirs.Count() - 1);
		CleanupStack::PushL(dir);
		TRAP_IGNORE(ReadL(*dir));				// not there, or no card: nothing from here
		CleanupStack::PopAndDestroy(dir);
		Next();
		}
	void ReadL(const TDesC& aDir)
		{
		CDir* list = NULL;
		User::LeaveIfError(iFs.GetDir(aDir, KEntryAttDir, ESortNone, list));		// (no hidden ones)
		CleanupStack::PushL(list);
		TFileName name;
		for (TInt i = 0; i < list->Count(); i++)
			{
			const TEntry& e = (*list)[i];
			if (aDir.Length() + e.iName.Length() + 1 > name.MaxLength())
				continue;
			name = aDir;
			name.Append(e.iName);
			if (e.IsDir())
				{
				name.Append('\\');
				DirL(name);
				}
			else if (IsPicture(e.iName))
				{
				CPic* const p = new (ELeave) CPic;
				CleanupStack::PushL(p);
				p->iFile = name.AllocL();
				p->iTime = e.iModified;
				iPics.InsertInOrderAllowRepeatsL(p, TLinearOrder<CPic>(Newer));
				CleanupStack::Pop(p);
				}
			}
		CleanupStack::PopAndDestroy(list);
		}

	MEtPictures& iOwner;
	RFs iFs;
	RPointerArray<HBufC> iDirs;
	RPointerArray<CPic> iPics;
	TBool iReady = EFalse;
	};

// a picture file -> a JPEG of at most KBox points a side, in its own proportions
class CEtSmall : public CActive
	{
public:
	CEtSmall(MEtPictures& aOwner) : CActive(EPriorityStandard), iOwner(aOwner) { CActiveScheduler::Add(this); }
	~CEtSmall()
		{
		Cancel();
		Drop();
		iFs.Close();
		}
	void StartL(const TDesC& aFile)
		{
		Cancel();
		Drop();
		if (!iFs.Handle())
			User::LeaveIfError(iFs.Connect());
		iFile = aFile;
		iDec = CEtFaces::OpenL(iFs, aFile);
		const TSize s = iDec->FrameInfo(0).iOverallSizeInPixels;
		if (s.iWidth <= 0 || s.iHeight <= 0)
			User::Leave(KErrCorrupt);
		TInt n = 0;
		while (n < 3 && (Max(s.iWidth, s.iHeight) >> (n + 1)) >= KBox)
			n++;
		const TInt up = (1 << n) - 1;
		iRaw = new (ELeave) CFbsBitmap;
		User::LeaveIfError(iRaw->Create(TSize((s.iWidth + up) >> n, (s.iHeight + up) >> n), EColor16MU));
		iDec->Convert(&iStatus, *iRaw, 0);
		SetActive();
		}

private:
	enum { KBox = 200, KQuality = 85 };
	void Drop()
		{
		delete iDec;
		iDec = NULL;
		delete iEnc;
		iEnc = NULL;
		delete iHow;
		iHow = NULL;
		delete iRaw;
		iRaw = NULL;
		delete iOut;
		iOut = NULL;
		delete iData;
		iData = NULL;
		}
	void DoCancel()
		{
		if (iDec)
			iDec->Cancel();
		if (iEnc)
			iEnc->Cancel();
		}
	void RunL()
		{
		TInt r = iStatus.Int();
		if (iDec)
			{
			if (r == KErrNone || r == KErrUnderflow)
				{
				TRAP(r, EncodeL());
				if (r == KErrNone)
					return;
				}
			}
		else if (r == KErrNone && !iData)
			r = KErrGeneral;
		RDebug::Printf("PH: [etpics] small picture: %d, %d bytes", r, iData ? iData->Length() : 0);
		HBufC8* const data = iData;
		iData = NULL;
		Drop();
		CleanupStack::PushL(data);
		iOwner.SmallDone(r, data ? TPtrC8(*data) : TPtrC8(), iFile);
		CleanupStack::PopAndDestroy(data);
		}
	void EncodeL()
		{
		delete iDec;
		iDec = NULL;
		const TSize s = iRaw->SizeInPixels();
		const TInt most = Max(s.iWidth, s.iHeight);
		const TSize to = most <= KBox ? s : TSize(Max(1, s.iWidth * KBox / most), Max(1, s.iHeight * KBox / most));
		CFbsBitmap* const b = CEtFaces::ScaledL(*iRaw, TRect(s), to);
		CleanupStack::PushL(b);
		// 24 bits a point: what every JPEG encoder takes
		iOut = new (ELeave) CFbsBitmap;
		User::LeaveIfError(iOut->Create(to, EColor16M));
		CFbsBitmapDevice* const dev = CFbsBitmapDevice::NewL(iOut);
		CleanupStack::PushL(dev);
		CFbsBitGc* gc = NULL;
		User::LeaveIfError(dev->CreateContext(gc));
		gc->BitBlt(TPoint(0, 0), b);
		delete gc;
		CleanupStack::PopAndDestroy(2, b);
		delete iRaw;
		iRaw = NULL;
		iEnc = CImageEncoder::DataNewL(iData, _L8("image/jpeg"), CImageEncoder::EOptionAlwaysThread);
		iHow = CFrameImageData::NewL();
		TJpegImageData* const j = new (ELeave) TJpegImageData;
		j->iSampleScheme = TJpegImageData::EColor420;
		j->iQualityFactor = KQuality;
		const TInt r = iHow->AppendImageData(j);
		if (r != KErrNone)
			{
			delete j;
			User::Leave(r);
			}
		iEnc->Convert(&iStatus, *iOut, iHow);
		SetActive();
		}

	MEtPictures& iOwner;
	RFs iFs;
	TFileName iFile;
	CImageDecoder* iDec = NULL;
	CImageEncoder* iEnc = NULL;
	CFrameImageData* iHow = NULL;
	CFbsBitmap* iRaw = NULL;
	CFbsBitmap* iOut = NULL;
	HBufC8* iData = NULL;
	};

#endif
