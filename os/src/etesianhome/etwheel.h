// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etwheel.h -- a page with wheels: the chosen value in the middle, the ones before and after it above and below. The finger turns a wheel, a touch above or below goes one step.
#ifndef ETWHEEL_H
#define ETWHEEL_H

#include "etview.h"

class CEtWheelView : public CEtView
	{
protected:
	// ---- what an application says ------------------------------------------------------------------------------------------------------------------------------
	virtual TInt Wheels() const = 0;											// how many there are now
	virtual TRect WheelRect(TInt aWheel) const = 0;								// three cells high
	virtual void WheelText(TInt aWheel, TInt aStep, TDes& aOut) const = 0;		// what stands aStep below the chosen one
	virtual void TurnWheel(TInt aWheel, TInt aBy) = 0;
	virtual void WheelTaken() {}												// the finger is on one now

	TInt Cell() const { return Sc(44); }
	TInt WheelAt(const TPoint& aP) const
		{
		for (TInt i = 0; i < Wheels(); i++)
			if (WheelRect(i).Contains(aP))
				return i;
		return -1;
		}
	void DrawWheel(CBitmapContext& aGc, TInt aWheel, TBool aLit) const
		{
		const TRect r = WheelRect(aWheel);
		const TInt cell = Cell(), mid = r.iTl.iY + cell, off = iTurning == aWheel ? iMoved : 0;
		iShapes->Ends(aGc, r, Sc(22), 0, EtRgb(iInk.field));
		iShapes->Ends(aGc, TRect(r.iTl.iX + Sc(4), mid, r.iBr.iX - Sc(4), mid + cell), Sc(22), 0, EtRgb(aLit || iTurning == aWheel ? iInk.held : iInk.line));
		for (TInt i = -2; i <= 2; i++)
			{
			const TRect c(TPoint(r.iTl.iX, mid + i * cell + off), TSize(r.Width(), cell));
			if (c.iTl.iY < r.iTl.iY - cell / 4 || c.iBr.iY > r.iBr.iY + cell / 4)		// shown only whole
				continue;
			TBuf<32> t;
			WheelText(aWheel, i, t);
			const TInt away = c.iTl.iY - mid;
			const TBool chosen = away < cell / 2 && away > -cell / 2;
			Text(aGc, chosen ? EFRow : EFBody, t, c, EtRgb(chosen ? iInk.text : iInk.faint), CGraphicsContext::ECenter);
			}
		}

	TBool Grab(const TPoint& aP)
		{
		const TInt w = WheelAt(aP);
		if (w < 0)
			return EFalse;
		iTurning = w;
		iFar = iSteps = 0;
		WheelTaken();
		return ETrue;
		}
	void Grabbed(const TPoint& aP)
		{
		const TInt off = aP.iY - iDown.iY, cell = Cell(), steps = (off + (off < 0 ? -cell / 2 : cell / 2)) / cell;
		iFar = Max(iFar, off < 0 ? -off : off);
		if (steps != iSteps)
			TurnWheel(iTurning, iSteps - steps);
		iSteps = steps;
		iMoved = off - steps * cell;
		iRoll->Stale();
		DrawBand();
		}
	void Released()
		{
		if (iFar < Sc(8))		// touched, not turned
			{
			const TInt at = iDown.iY - WheelRect(iTurning).iTl.iY;
			if (at < Cell())
				TurnWheel(iTurning, -1);
			else if (at >= 2 * Cell())
				TurnWheel(iTurning, 1);
			}
		iMoved = 0;
		iTurning = -1;
		iRoll->Stale();
		}

	// the hour and the minute as the language writes them
	static void HourText(TInt aHour, TDes& aOut)
		{
		if (TLocale().TimeFormat() == ETime12)
			{
			aOut.Num(aHour % 12 ? aHour % 12 : 12);
			aOut.Append(aHour < 12 ? _L(" AM") : _L(" PM"));
			}
		else
			aOut.Format(_L("%02d"), aHour);
		}
	static TInt Round(TInt aValue, TInt aOf) { return (aValue % aOf + aOf) % aOf; }

private:
	TInt iTurning = -1, iMoved = 0, iSteps = 0, iFar = 0;
	};

#endif
