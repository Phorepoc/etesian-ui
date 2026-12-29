// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etscale.h -- a picture in another size, smooth. DrawBitmap takes the nearest pixel: smaller pictures lose thin lines, larger ones show blocks.
// Here every new pixel is the weighted mean of the pixels it covers (a triangle as wide as the step when smaller, linear between two when larger),
// first along the rows, then down the columns.
#ifndef ETSCALE_H
#define ETSCALE_H

#include <e32base.h>
#include <fbs.h>
#include <bitdev.h>
#include <bitstd.h>

class EtScale
	{
public:
	// the part aPart of aSrc in the size aSize, 32 bits a pixel
	static CFbsBitmap* NewL(const CFbsBitmap& aSrc, const TRect& aPart, const TSize& aSize)
		{
		TRect part(aPart);
		part.Intersection(TRect(TPoint(0, 0), aSrc.SizeInPixels()));
		if (part.IsEmpty() || aSize.iWidth <= 0 || aSize.iHeight <= 0)
			User::Leave(KErrArgument);
		// the pixels as plain 32-bit words, whatever the source's form
		CFbsBitmap* const plain = CopyL(aSrc, part, EColor16MU);
		CleanupStack::PushL(plain);
		CFbsBitmap* const dst = new (ELeave) CFbsBitmap;
		CleanupStack::PushL(dst);
		User::LeaveIfError(dst->Create(aSize, EColor16MU));
		if (part.Size() == aSize)
			{
			CleanupStack::Pop(dst);
			CleanupStack::Pop(plain);
			delete dst;
			return plain;
			}
		TUint8* const mid = (TUint8*)User::AllocLC(aSize.iWidth * part.Height() * 4);
		TWeights* const wx = TWeights::NewLC(part.Width(), aSize.iWidth);
		TWeights* const wy = TWeights::NewLC(part.Height(), aSize.iHeight);
		plain->LockHeap();
		const TUint8* const s = (const TUint8*)plain->DataAddress();
		const TInt ss = CFbsBitmap::ScanLineLength(part.Width(), EColor16MU);
		TUint8* const d = (TUint8*)dst->DataAddress();
		const TInt ds = CFbsBitmap::ScanLineLength(aSize.iWidth, EColor16MU);
		for (TInt y = 0; y < part.Height(); y++)
			Pass(s + y * ss, 4, mid + y * aSize.iWidth * 4, 4, *wx);
		for (TInt x = 0; x < aSize.iWidth; x++)
			Pass(mid + x * 4, aSize.iWidth * 4, d + x * 4, ds, *wy);
		plain->UnlockHeap();
		CleanupStack::PopAndDestroy(3, mid);		// wy, wx, mid
		CleanupStack::Pop(dst);
		CleanupStack::PopAndDestroy(plain);
		return dst;
		}

	// a copy of a part in another display mode, the same size
	static CFbsBitmap* CopyL(const CFbsBitmap& aSrc, const TRect& aPart, TDisplayMode aMode)
		{
		CFbsBitmap* const b = new (ELeave) CFbsBitmap;
		CleanupStack::PushL(b);
		User::LeaveIfError(b->Create(aPart.Size(), aMode));
		CFbsBitmapDevice* const dev = CFbsBitmapDevice::NewL(b);
		CleanupStack::PushL(dev);
		CFbsBitGc* gc = NULL;
		User::LeaveIfError(dev->CreateContext(gc));
		gc->BitBlt(TPoint(0, 0), &aSrc, aPart);
		delete gc;
		CleanupStack::PopAndDestroy(dev);
		CleanupStack::Pop(b);
		return b;
		}

private:
	// for every new pixel: the first old one and the shares, 65536 in all
	class TWeights : public CBase
		{
	public:
		static TWeights* NewLC(TInt aFrom, TInt aTo)
			{
			TWeights* const w = new (ELeave) TWeights;
			CleanupStack::PushL(w);
			w->iCount = aTo;
			const TReal step = (TReal)aFrom / aTo;
			const TReal reach = step > 1 ? step : 1;
			w->iTaps = (TInt)(2 * reach) + 2;
			w->iFirst = new (ELeave) TInt[aTo];
			w->iShare = new (ELeave) TInt[aTo * w->iTaps];
			for (TInt i = 0; i < aTo; i++)
				{
				const TReal c = (i + 0.5) * step - 0.5;		// its centre among the old pixels
				TInt first = (TInt)(c - reach + 1);
				first = Max(0, Min(first, aFrom - 1));
				w->iFirst[i] = first;
				TReal sum = 0;
				TInt t;
				for (t = 0; t < w->iTaps; t++)
					sum += Share(first + t, c, reach, aFrom);
				TInt left = 65536, best = 0;
				TInt* const s = w->iShare + i * w->iTaps;
				for (t = 0; t < w->iTaps; t++)
					{
					s[t] = sum > 0 ? (TInt)(Share(first + t, c, reach, aFrom) / sum * 65536) : (t == 0 ? 65536 : 0);
					left -= s[t];
					if (s[t] > s[best])
						best = t;
					}
				s[best] += left;
				}
			return w;
			}
		~TWeights()
			{
			delete[] iFirst;
			delete[] iShare;
			}
		TInt iCount, iTaps;
		TInt* iFirst;
		TInt* iShare;
	private:
		static TReal Share(TInt aAt, TReal aCentre, TReal aReach, TInt aFrom)
			{
			if (aAt >= aFrom)
				return 0;
			const TReal d = aAt < aCentre ? aCentre - aAt : aAt - aCentre;
			return d < aReach ? aReach - d : 0;
			}
		};

	static void Pass(const TUint8* aS, TInt aSStep, TUint8* aD, TInt aDStep, const TWeights& aW)
		{
		const TInt* share = aW.iShare;
		for (TInt i = 0; i < aW.iCount; i++, share += aW.iTaps, aD += aDStep)
			{
			const TUint8* p = aS + aW.iFirst[i] * aSStep;
			TUint32 b = 32768, g = 32768, r = 32768;
			for (TInt t = 0; t < aW.iTaps; t++, p += aSStep)
				if (const TUint32 k = share[t])
					{
					b += p[0] * k;
					g += p[1] * k;
					r += p[2] * k;
					}
			aD[0] = (TUint8)(b >> 16);
			aD[1] = (TUint8)(g >> 16);
			aD[2] = (TUint8)(r >> 16);
			aD[3] = 0xFF;
			}
		}
	};

#endif
