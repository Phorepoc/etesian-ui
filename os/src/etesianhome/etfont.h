// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etfont.h -- the font request of every Etesian program: smooth glyphs. A plain TFontSpec asks for the font store's default, which is
// one bit a pixel here; the programs with S60's own layouts ask for smooth ones through their layout data.
#ifndef ETFONT_H
#define ETFONT_H

#include <gdi.h>

inline TFontSpec EtFontSpec(const TDesC& aName, TInt aPx)
	{
	TFontSpec spec(aName, aPx);
	spec.iFontStyle.SetBitmapType(EAntiAliasedGlyphBitmap);
	return spec;
	}

#endif
