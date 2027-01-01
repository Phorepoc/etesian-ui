// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etink.h -- the colours of a page and of the bar at its lower edge, for each of the grounds the user can choose: black, light, dark grey. The choice is the
// number in key 30 of the developer-menu repository; without it pages are black. A page that shows pictures or figures on black whatever is chosen asks for
// EEtBlack itself.
#ifndef ETINK_H
#define ETINK_H

#include <centralrepository.h>
#include <gdi.h>

inline TRgb EtRgb(TUint32 a) { return TRgb((a >> 16) & 0xFF, (a >> 8) & 0xFF, a & 0xFF); }

enum TEtGround { EEtBlack, EEtLight, EEtGrey, EEtGrounds };

struct TEtInk
	{
	TUint32 page, text, dim, faint;			// the ground, what is written on it, second and third lines
	TUint32 line, field, held;				// rules; fields, cards and the row that is chosen; the row under the finger
	TUint32 accent, fill;					// the accent as a sign or a word, and as a ground behind white words
	TUint32 warm, bad;						// the second colour, something that went wrong
	TUint32 barTop, barEnd, barEdge;		// the bar, from its upper end to the lower one, and the line at its upper edge
	TUint32 sign, lip, lit;					// a sign on the bar, the edge that lights it, the ground of the one that is chosen
	TUint32 keyTop, keyMid, keyEnd, keyRimTop, keyRimEnd;		// a lit key
	TUint32 padTop, padEnd, padRimTop, padRimEnd;				// larger lit things: the keys of a telephone, the face of a clock
	TInt lipY;								// where the lip lies: below dark signs, above light ones
	};

inline const TEtInk& EtInk(TInt aGround)
	{
	static const TEtInk k[EEtGrounds] = {
		{ 0x000000, 0xFFFFFF, 0xC8C8C8, 0x8C8C8C, 0x393839, 0x262626, 0x1F3F6E, 0x4591FF, 0x036AFF, 0xF26522, 0xE0544A,
		  0x2A2A2C, 0x0E0E10, 0x48484C, 0xFFFFFF, 0x080809, 0x454548, 0x3A3A3C, 0x262628, 0x161618, 0x505052, 0x2E2E30,
		  0x2A2A2A, 0x080808, 0x505050, 0x393839, -1 },
		{ 0xE6E6E6, 0x191919, 0x5A5A5A, 0x6E6E6E, 0xC8C8CA, 0xF9F9F9, 0xC9DDF6, 0x036AFF, 0x036AFF, 0xD84A00, 0xC4261D,
		  0xD6D6D8, 0xADADB0, 0x6E6E72, 0x1A1A1A, 0xF0F0F1, 0xE8E8EA, 0xF7F7F8, 0xE6E6E8, 0xD4D4D7, 0xC2C2C5, 0x9C9CA0,
		  0xFCFCFC, 0xDCDCDF, 0xFFFFFF, 0xA8A8AC, 1 },
		{ 0x121212, 0xFFFFFF, 0xC8C8C8, 0x969696, 0x3A3A3A, 0x2C2C2C, 0x1F3F6E, 0x4591FF, 0x036AFF, 0xF26522, 0xE0544A,
		  0x3A3A3A, 0x141414, 0x5A5A5C, 0xFFFFFF, 0x0C0C0D, 0x505053, 0x4A4A4C, 0x343436, 0x222224, 0x646466, 0x3A3A3C,
		  0x3A3A3A, 0x161616, 0x5E5E5E, 0x444444, -1 } };
	return k[aGround >= 0 && aGround < EEtGrounds ? aGround : EEtBlack];
	}

// what the user has chosen
inline TInt EtGroundChosen()
	{
	TInt v = EEtBlack;
	CRepository* r = NULL;
	TRAPD(e, r = CRepository::NewL(TUid::Uid(0xE7015A01)));
	if (e == KErrNone && r->Get(30, v) != KErrNone)
		v = EEtBlack;
	delete r;
	return v >= 0 && v < EEtGrounds ? v : EEtBlack;
	}

// the bar: one colour a line, and its edge
inline void EtBar(CBitmapContext& aGc, const TRect& aR, const TEtInk& aInk, TInt aEdge)
	{
	aGc.SetPenStyle(CGraphicsContext::ENullPen);
	aGc.SetBrushStyle(CGraphicsContext::ESolidBrush);
	const TInt h = Max(1, aR.Height() - aEdge);
	for (TInt y = 0; y < aR.Height(); y++)
		{
		TUint32 c = aInk.barEdge;
		if (y >= aEdge)
			{
			c = 0;
			for (TInt s = 0; s <= 16; s += 8)
				{
				const TInt a = (aInk.barTop >> s) & 0xFF, b = (aInk.barEnd >> s) & 0xFF;
				c |= (TUint32)(a + (b - a) * (y - aEdge) / h) << s;
				}
			}
		aGc.SetBrushColor(EtRgb(c));
		aGc.DrawRect(TRect(aR.iTl.iX, aR.iTl.iY + y, aR.iBr.iX, aR.iTl.iY + y + 1));
		}
	aGc.SetBrushStyle(CGraphicsContext::ENullBrush);
	}

#endif
