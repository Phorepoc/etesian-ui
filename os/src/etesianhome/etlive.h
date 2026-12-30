// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etlive.h -- the live pictures of the open applications. They come from phegroupview.dll, which belongs to Phorepoc and is not on other phones: the library
// is loaded when it is there. Without it nothing is shown live, and the cards keep the still pictures the home screen takes itself.
#ifndef ETLIVE_H
#define ETLIVE_H

#include <e32std.h>
#include <phorepoc/pheliveviews.h>

class TEtLive
	{
public:
	void StartL(MPheLiveViewObserver& aObserver)
		{
		if (iViews || iLibrary.Load(_L("phegroupview.dll")) != KErrNone)
			return;
		typedef CPheLiveViews* (*TNewL)(MPheLiveViewObserver&);
		const TNewL newL = (TNewL)iLibrary.Lookup(ENewL);
		iShow = (TShow)iLibrary.Lookup(EShow);
		iStop = (TStop)iLibrary.Lookup(EStop);
		iPicture = (TPicture)iLibrary.Lookup(EPicture);
		iScale = (TScale)iLibrary.Lookup(EScale);
		if (newL && iShow && iStop && iPicture && iScale)
			iViews = newL(aObserver);
		}
	void Close()
		{
		delete static_cast<CBase*>(iViews);
		iViews = NULL;
		iLibrary.Close();
		}
	void Show(const RArray<TInt>& aWgIds)
		{
		if (iViews)
			iShow(iViews, aWgIds);
		}
	void Stop()
		{
		if (iViews)
			iStop(iViews);
		}
	const CFbsBitmap* Picture(TInt aWgId) const { return iViews ? iPicture(iViews, aWgId) : NULL; }
	void Scale(CFbsBitmap& aCard, const CFbsBitmap& aPicture, const TRect& aChanged) const
		{
		if (iViews)
			iScale(aCard, aPicture, aChanged);
		}

private:
	enum { ENewL = 8, EShow = 9, EStop = 10, EPicture = 11, EScale = 12 };		// phegroupview.def; exported numbers never change
	typedef void (*TShow)(CPheLiveViews*, const RArray<TInt>&);
	typedef void (*TStop)(CPheLiveViews*);
	typedef const CFbsBitmap* (*TPicture)(const CPheLiveViews*, TInt);
	typedef void (*TScale)(CFbsBitmap&, const CFbsBitmap&, const TRect&);

	RLibrary iLibrary;
	CPheLiveViews* iViews = NULL;
	TShow iShow = NULL;
	TStop iStop = NULL;
	TPicture iPicture = NULL;
	TScale iScale = NULL;
	};

#endif
