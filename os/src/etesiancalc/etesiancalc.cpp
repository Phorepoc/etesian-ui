// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etesiancalc.cpp -- Etesian Calculator: the sum so far, the number in orange and the keys, in the look of the design language. Upright there are three columns, on a display that lies six.
#include <e32math.h>
#include "../etesianhome/etview.h"

const TUint32 KOrange = 0xF59B0A;

// the sum: what is typed, the operation that waits, the result
class TEtSum
	{
public:
	enum { KDigits = 12 };

	TEtSum() { Clear(); }
	void Clear()
		{
		iText = _L("0");
		iLine.Zero();
		iOp = iLastOp = 0;
		iLeft = iLastRight = 0;
		iFresh = ETrue;
		iBad = EFalse;
		}
	const TDesC& Text() const { return iText; }		// with '.' and '-'
	const TDesC& Line() const { return iLine; }
	TBool Bad() const { return iBad; }

	// '0'..'9' '.' '+' '-' '*' '/' '=' 'n' (sign) 'b' (last figure away) 'c'
	void Press(TUint aKey)
		{
		if (iBad || aKey == 'c')
			Clear();
		if (aKey >= '0' && aKey <= '9')
			{
			Begin();
			if (iText == _L("0"))
				iText.Zero();
			else if (iText == _L("-0"))
				iText = _L("-");
			if (Figures() < KDigits)
				iText.Append(aKey);
			}
		else if (aKey == '.')
			{
			Begin();
			if (iText.Locate('.') < 0)
				iText.Append('.');
			}
		else if (aKey == 'n')
			{
			if (iText[0] == '-')
				iText.Delete(0, 1);
			else
				iText.Insert(0, _L("-"));
			if (iOp && iFresh)		// the second number is this one
				iFresh = EFalse;
			}
		else if (aKey == 'b')
			{
			if (iFresh)
				iText = _L("0");
			else
				{
				iText.SetLength(iText.Length() - 1);
				if (!iText.Length() || iText == _L("-"))
					iText = _L("0");
				}
			iFresh = EFalse;
			}
		else if (aKey == '=')
			Equals();
		else if (aKey == '+' || aKey == '-' || aKey == '*' || aKey == '/')
			{
			if (iOp && !iFresh)
				Work(iOp, iLeft, Value());
			if (iBad)
				return;
			iLeft = Value();
			iOp = aKey;
			iFresh = ETrue;
			iLine.Zero();
			Add(iLeft);
			AddOp(iOp);
			}
		}

private:
	void Begin()
		{
		if (iFresh)
			{
			iText = _L("0");
			iFresh = EFalse;
			if (!iOp)
				iLine.Zero();
			}
		}
	TInt Figures() const
		{
		TInt n = 0;
		for (TInt i = 0; i < iText.Length(); i++)
			n += iText[i] >= '0' && iText[i] <= '9';
		return n;
		}
	TReal Value() const
		{
		TReal v = 0;
		TLex(iText).Val(v, TChar('.'));
		return v;
		}
	void Equals()
		{
		if (iOp)
			{
			iLastOp = iOp;
			iLastRight = Value();
			}
		else if (iLastOp)		// once more
			iLeft = Value();
		else
			return;
		iLine.Zero();
		Add(iLeft);
		AddOp(iLastOp);
		Add(iLastRight);
		AddOp('=');
		Work(iLastOp, iLeft, iLastRight);
		iOp = 0;
		iFresh = ETrue;
		}
	void Work(TUint aOp, TReal aA, TReal aB)
		{
		const TReal r = aOp == '+' ? aA + aB : aOp == '-' ? aA - aB : aOp == '*' ? aA * aB : aB != 0 ? aA / aB : 0;
		iBad = (aOp == '/' && aB == 0) || !Math::IsFinite(r) || !Print(r, iText);
		}
	static TBool Print(TReal aValue, TDes& aOut)
		{
		TRealFormat f(KDigits + 2);
		f.iType = KRealFormatGeneral | KDoNotUseTriads;
		f.iPoint = '.';
		aOut.Zero();
		const TReal small = 1e-300;		// no "-0"
		return aOut.Num(aValue < small && aValue > -small ? 0 : aValue, f) > 0;
		}
	void Add(TReal aValue)
		{
		TBuf<32> t;
		if (Print(aValue, t) && iLine.Length() + t.Length() <= iLine.MaxLength())
			iLine.Append(t);
		}
	void AddOp(TUint aOp)
		{
		if (iLine.Length() + 3 > iLine.MaxLength())
			return;
		iLine.Append(' ');
		iLine.Append(aOp == '*' ? 0xD7 : aOp == '/' ? 0xF7 : aOp == '-' ? 0x2212 : aOp);
		iLine.Append(' ');
		}

	TBuf<32> iText;
	TBuf<80> iLine;
	TReal iLeft, iLastRight;
	TUint iOp, iLastOp;
	TBool iFresh;		// the next figure begins a new number
	TBool iBad;
	};

class CEtCalcView : public CEtView
	{
public:
	enum { KUid = 0xE7016B5A };

	~CEtCalcView() { FreeOwn(); }
	void ConstructL(const TRect& aRect)
		{
		StartL(aRect);
		ActivateL();
		}

private:
	enum { KKeys = 18, KErase = KKeys };

	// ---- measures ----------------------------------------------------------------------------------------------------------------------------------------------
	TBool Lying() const { return iW > iH; }
	TInt TopH() const { return Lying() ? Sc(84) : iH * 24 / 100; }
	TRect Band() const { return TRect(0, 0, iW, iH - iToolH); }
	TInt PageHeight() const { return 0; }
	static TUint At(TInt aKey, TBool aLying)
		{
		static const char up[] = "c/*n-+7894561230.=", flat[] = "789/*c456-+n1230.=";
		return (aLying ? flat : up)[aKey];
		}
	TRect KeyRect(TInt aKey) const
		{
		if (aKey == KErase)
			return TRect(iW - Sc(56), TopH() / 2 - Sc(12), iW - Sc(8), TopH() / 2 + Sc(36));
		const TInt cols = Lying() ? 6 : 3, rows = KKeys / cols, top = TopH() + Sc(6), side = Sc(12);
		const TInt w = (iW - 2 * side) / cols, h = (iH - iToolH - top) / rows;
		return TRect(TPoint(side + aKey % cols * w, top + aKey / cols * h), TSize(w, h));
		}
	void LaidOut()
		{
		FreeOwn();
		static const TInt px[] = { 54, 34, 32 };
		for (TInt i = 0; i < EOwn; i++)
			{
			TFontSpec spec = EtFontSpec(i == EKey ? KEtFont() : KEtFontLight(), Sc(px[i]));
			if (iCoeEnv->ScreenDevice()->GetNearestFontInPixels(iOwn[i], spec) != KErrNone)
				iOwn[i] = NULL;
			}
		}
	void FreeOwn()
		{
		for (TInt i = 0; i < EOwn; i++)
			{
			if (iOwn[i])
				iCoeEnv->ScreenDevice()->ReleaseFont(iOwn[i]);
			iOwn[i] = NULL;
			}
		}
	TBool StepBack() { return EFalse; }
	void SheetPicked(TInt, TInt) {}

	// ---- drawing -----------------------------------------------------------------------------------------------------------------------------------------------
	void Big(CBitmapContext& aGc, const CFont* aFont, const TDesC& aText, const TRect& aR, TRgb aColour, CGraphicsContext::TTextAlign aAlign) const
		{
		if (!aFont)
			return;
		aGc.SetBrushStyle(CGraphicsContext::ENullBrush);
		aGc.SetPenStyle(CGraphicsContext::ESolidPen);
		aGc.SetPenColor(aColour);
		aGc.UseFont(aFont);
		EtDrawText(aGc, *aFont, aText, aR, Baseline(aFont, aR), aAlign);
		aGc.DiscardFont();
		aGc.SetPenStyle(CGraphicsContext::ENullPen);
		}
	// the sign of the language for the point, a real minus
	static void Shown(const TDesC& aFrom, TDes& aTo)
		{
		aTo.Zero();
		const TChar point = TLocale().DecimalSeparator();
		for (TInt i = 0; i < aFrom.Length() && aTo.Length() < aTo.MaxLength(); i++)
			aTo.Append(aFrom[i] == '.' ? TUint(point) : aFrom[i] == '-' ? 0x2212u : TUint(aFrom[i]));
		}
	TBool Black() const { return ETrue; }			// as the one it is modelled on
	void DrawFrame(CBitmapContext& aGc) const { Key(aGc, LeftKey(), EBack); }
	void DrawPage(CBitmapContext& aGc, const TRect&) const
		{
		const TRect erase = KeyRect(KErase);
		TBuf<80> t;
		Shown(iSum.Line(), t);
		Text(aGc, EFBody, t, TRect(Sc(16), Sc(4), iW - Sc(16), Sc(28)), EtRgb(iInk.faint), CGraphicsContext::ERight);
		Shown(iSum.Text(), t);
		if (iSum.Bad())
			t = _L("No result");
		const TRect r(Sc(12), erase.iTl.iY - Sc(8), erase.iTl.iX - Sc(6), erase.iBr.iY + Sc(8));
		const CFont* f = iOwn[ENumber];
		if (f && f->TextWidthInPixels(t) > r.Width())
			f = iOwn[ELong];
		Big(aGc, f, t, r, EtRgb(KOrange), CGraphicsContext::ERight);
		DrawErase(aGc, erase);
		Bar(aGc, TRect(Sc(16), TopH(), iW - Sc(16), TopH() + Max(1, Sc(1))), EtRgb(iInk.line));
		for (TInt i = 0; i < KKeys; i++)
			{
			const TRect k = KeyRect(i);
			if (i == iHeld)
				iShapes->Ends(aGc, k, k.Height() / 2, 0, EtRgb(iInk.field));
			const TUint c = At(i, Lying());
			TBuf<2> s;
			s.Append(c == '*' ? 0xD7 : c == '/' ? 0xF7 : c == '-' ? 0x2212 : c == 'n' ? 0xB1 : c == 'c' ? 'C' : c == '.' ? TUint(TLocale().DecimalSeparator()) : c);
			const TBool figure = (c >= '0' && c <= '9') || c == '.';
			Big(aGc, iOwn[EKey], s, k, figure ? EtRgb(iInk.text) : c == '=' ? EtRgb(KOrange) : EtRgb(iInk.dim), CGraphicsContext::ECenter);
			}
		}
	// an arrow to the left with a cross in it
	void DrawErase(CBitmapContext& aGc, const TRect& aR) const
		{
		static const TInt8 edge[] = { 20, 50, 38, 28, 80, 28, 80, 72, 38, 72, 20, 50 }, a[] = { 50, 42, 66, 58 }, b[] = { 50, 58, 66, 42 };
		const TRgb c = EtRgb(iHeld == KErase ? iInk.accent : iInk.dim);
		const TInt pen = Max(1, Sc(3) / 2);
		Way(aGc, aR, edge, 6, pen, c);
		Way(aGc, aR, a, 2, pen, c);
		Way(aGc, aR, b, 2, pen, c);
		}

	// ---- touches and keys --------------------------------------------------------------------------------------------------------------------------------------
	TInt Hit(const TPoint& aP) const
		{
		for (TInt i = 0; i <= KKeys; i++)
			if (KeyRect(i).Contains(aP))
				return i;
		return -1;
		}
	void Press(TUint aKey)
		{
		iSum.Press(aKey);
		iRoll->Stale();
		DrawBand();
		}
	void TappedL(const TPoint& aP, TInt aHeld)
		{
		if (aHeld >= 0 && aHeld == Hit(aP))
			Press(aHeld == KErase ? 'b' : At(aHeld, Lying()));
		}
	TBool LongL(TInt aKey)
		{
		if (aKey != KErase)
			return EFalse;
		Press('c');
		return ETrue;
		}
	TBool KeyL(TUint c)
		{
		if (c == EKeyEnter || c == EKeyDevice3)
			c = '=';
		else if (c == EKeyBackspace)
			c = 'b';
		else if (c == EKeyDelete || c == 'C')
			c = 'c';
		else if (c == ',')
			c = '.';
		static const char all[] = "0123456789.+-*/=bc";
		for (const char* k = all; *k; k++)
			if (c == TUint(*k))
				{
				Press(c);
				return ETrue;
				}
		return EFalse;
		}

	enum TOwn { ENumber, ELong, EKey, EOwn };
	TEtSum iSum;
	CFont* iOwn[EOwn];
	};

GLDEF_C TInt E32Main() { return RunEtesian<CEtCalcView>(); }
