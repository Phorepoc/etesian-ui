// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etmusic.h -- the music that is playing, with buttons for the track before, play or pause, and the track after: a card on the lock screen and a row in
// the status menu. It follows the active player of the system's playback server. The connection keeps that server in memory, so there is one only while
// the Music application is open.
#ifndef ETMUSIC_H
#define ETMUSIC_H

#include <e32base.h>
#include <apgtask.h>
#include <gdi.h>
#include <akniconutils.h>
#include <f32file.h>
#include <mpxplaybackutility.h>
#include <mpxplaybackobserver.h>
#include <mpxplaybackmessage.h>
#include <mpxmedia.h>
#include <mpxmediageneraldefs.h>
#include <mpxmediamusicdefs.h>
#include <mpxmessagegeneraldefs.h>
#include "etshapes.h"

// a white sign of the package (resource\etesian\ui\glyphs), a vector drawn in the size asked for. Its bitmaps belong to the caller
inline void EtGlyph(RFs& aFs, const TDesC& aName, TInt aSize, CFbsBitmap*& aBitmap, CFbsBitmap*& aMask)
	{
	delete aBitmap;
	aBitmap = NULL;
	delete aMask;
	aMask = NULL;
	TFileName f;
	f.Format(_L("\\resource\\etesian\\ui\\glyphs\\%S.mif"), &aName);
	TFindFile find(aFs);
	if (find.FindByDir(f, KNullDesC) != KErrNone)
		{
		RDebug::Print(_L("PH: [etesianhome] no glyph %S"), &f);
		return;
		}
	f = find.File();
	TRAPD(r, AknIconUtils::CreateIconL(aBitmap, aMask, f, 16384, 16385));
	if (r == KErrNone && aBitmap && aMask)
		{
		AknIconUtils::SetSize(aBitmap, TSize(aSize, aSize), EAspectRatioPreserved);
		AknIconUtils::SetSize(aMask, TSize(aSize, aSize), EAspectRatioPreserved);
		}
	}

class CEtMusic : public CBase, private MMPXPlaybackObserver, private MMPXPlaybackCallback
	{
public:
	enum TButton { EPrevious, EPlayPause, ENext, EButtons, ENone = -1 };

	CEtMusic(CEtShapes& aShapes, TCallBack aChanged) : iShapes(aShapes), iChanged(aChanged) {}
	~CEtMusic()
		{
		Close();
		for (TInt i = 0; i < EGlyphs; i++)
			{
			delete iGlyph[i];
			delete iMask[i];
			}
		}

	// before it is shown, and now and then while it is
	void Check(RWsSession& aWs)
		{
		TApaTaskList tasks(aWs);
		const TBool open = tasks.FindApp(TUid::Uid(KMusicUid)).Exists();
		if (open && !iPlayer)
			{
			TRAPD(r, OpenL());
			RDebug::Printf("PH: [etesianhome] music: following the player: %d", r);
			if (r != KErrNone)
				Close();
			}
		else if (!open && iPlayer)
			{
			Close();
			RDebug::Printf("PH: [etesianhome] music: the player is closed");
			}
		}
	TBool Playing() const { return There() && iState == EPbStatePlaying; }
	TPtrC Title() const { return iTitle; }
	TPtrC Artist() const { return iArtist; }
	TBool There() const { return iPlayer && iTitle.Length() && (iState == EPbStatePlaying || iState == EPbStatePaused || iState == EPbStateStopped || iState == EPbStateSeekingForward || iState == EPbStateSeekingBackward); }

	// aUnit: 1 dp in 1/256 pixel; aTile: the size of the sign at the left
	void Draw(CBitmapContext& aGc, const TRect& aR, TInt aUnit, TInt aTile, const CFont& aTitle, const CFont& aText)
		{
		const TInt size = Dp(24, aUnit);
		if (size != iSize)
			{
			iSize = size;
			static const TText* const KNames[EGlyphs] = { _S("previous"), _S("play"), _S("next"), _S("pause"), _S("music") };
			for (TInt i = 0; i < EGlyphs; i++)
				EtGlyph(CEikonEnv::Static()->FsSession(), TPtrC(KNames[i]), size, iGlyph[i], iMask[i]);
			}
		const TRect tile(TPoint(aR.iTl.iX, aR.iTl.iY + (aR.Height() - aTile) / 2), TSize(aTile, aTile));
		iShapes.Squircle(aGc, tile, 0, TRgb(0xCC, 0x00, 0xCC));
		Sign(aGc, EMusic, tile);
		if (!There())		// a widget keeps its place then
			{
			const TInt h = aTitle.HeightInPixels(), y = aR.iTl.iY + (aR.Height() - h) / 2;
			Text(aGc, aTitle, _L("Nothing is playing"), TRect(tile.iBr.iX + Dp(12, aUnit), y, aR.iBr.iX, y + h), TRgb(0x8C, 0x8C, 0x8C));
			return;
			}
		for (TInt i = 0; i < EButtons; i++)
			Sign(aGc, i == EPlayPause && iState != EPbStatePaused && iState != EPbStateStopped ? (TInt)EPause : i, Box(i, aR, aUnit));
		const TRect all(tile.iBr.iX + Dp(12, aUnit), aR.iTl.iY, Box(EPrevious, aR, aUnit).iTl.iX - Dp(4, aUnit), aR.iBr.iY);
		const TInt ht = aTitle.HeightInPixels(), hs = iArtist.Length() ? aText.HeightInPixels() + Dp(2, aUnit) : 0;
		const TInt y = aR.iTl.iY + (aR.Height() - ht - hs) / 2;
		Text(aGc, aTitle, iTitle, TRect(all.iTl.iX, y, all.iBr.iX, y + ht), TRgb(0xFF, 0xFF, 0xFF));
		if (hs)
			Text(aGc, aText, iArtist, TRect(all.iTl.iX, y + ht + Dp(2, aUnit), all.iBr.iX, y + ht + hs), TRgb(0xA0, 0xA0, 0xA0));
		}
	TInt At(const TPoint& aP, const TRect& aR, TInt aUnit) const
		{
		for (TInt i = 0; i < EButtons; i++)
			if (Box(i, aR, aUnit).Contains(aP))
				return i;
		return ENone;
		}
	void Tap(TInt aButton)
		{
		if (!iPlayer || aButton < 0 || aButton >= EButtons)
			return;
		static const TMPXPlaybackCommand KCommands[EButtons] = { EPbCmdPrevious, EPbCmdPlayPause, EPbCmdNext };
		TRAPD(r, iPlayer->CommandL(KCommands[aButton]));
		RDebug::Printf("PH: [etesianhome] music: button %d: %d", aButton, r);
		}

private:
	enum { KMusicUid = 0x102072C3 };
	enum { EPause = EButtons, EMusic, EGlyphs };

	static TInt Dp(TInt aDp, TInt aUnit) { return (aDp * aUnit + 128) >> 8; }
	// the buttons stand at the right end, as high as the card and 40 dp wide, where there is room
	static TRect Box(TInt aButton, const TRect& aR, TInt aUnit)
		{
		const TInt w = Dp(aR.Width() < Dp(290, aUnit) ? 32 : 40, aUnit);		// a column of a lying screen is narrow
		return TRect(TPoint(aR.iBr.iX - (EButtons - aButton) * w, aR.iTl.iY), TSize(w, aR.Height()));
		}
	void Sign(CBitmapContext& aGc, TInt aGlyph, const TRect& aR) const
		{
		if (!iGlyph[aGlyph] || !iMask[aGlyph])
			return;
		const TSize s = iGlyph[aGlyph]->SizeInPixels();
		aGc.SetBrushStyle(CGraphicsContext::ENullBrush);
		aGc.BitBltMasked(TPoint(aR.iTl.iX + (aR.Width() - s.iWidth) / 2, aR.iTl.iY + (aR.Height() - s.iHeight) / 2), iGlyph[aGlyph], TRect(TPoint(0, 0), s), iMask[aGlyph], EFalse);
		}
	static void Text(CBitmapContext& aGc, const CFont& aFont, const TDesC& aText, const TRect& aR, TRgb aColour)
		{
		TBuf<KLength> t(aText);
		if (aFont.TextWidthInPixels(t) > aR.Width())
			{
			while (t.Length() > 1 && aFont.TextWidthInPixels(t) + aFont.CharWidthInPixels(0x2026) > aR.Width())
				t.SetLength(t.Length() - 1);
			t[t.Length() - 1] = 0x2026;
			}
		aGc.UseFont(&aFont);
		aGc.SetBrushStyle(CGraphicsContext::ENullBrush);
		aGc.SetPenStyle(CGraphicsContext::ESolidPen);
		aGc.SetPenColor(aColour);
		EtDrawText(aGc, aFont, t, aR, aFont.AscentInPixels(), CGraphicsContext::ELeft);
		aGc.DiscardFont();
		aGc.SetPenStyle(CGraphicsContext::ENullPen);
		}

	void OpenL()
		{
		iPlayer = MMPXPlaybackUtility::NewL(KPbModeActivePlayer, this);
		iState = iPlayer->StateL();
		AskL();
		}
	void Close()
		{
		if (iPlayer)
			{
			TRAP_IGNORE(iPlayer->RemoveObserverL(*this));
			iPlayer->Close();
			}
		iPlayer = NULL;
		iTitle.Zero();
		iArtist.Zero();
		iState = EPbStateNotInitialised;
		}
	void AskL()
		{
		MMPXSource* const s = iPlayer->Source();
		if (!s)
			return;
		RArray<TMPXAttribute> what;
		CleanupClosePushL(what);
		what.AppendL(KMPXMediaGeneralTitle);
		what.AppendL(KMPXMediaMusicArtist);
		s->MediaL(what.Array(), *this);
		CleanupStack::PopAndDestroy(&what);
		}
	void MessageL(const CMPXMessage& aMessage)
		{
		if (!iPlayer || aMessage.ValueTObjectL<TMPXMessageId>(KMPXMessageGeneralId) != KMPXMessageGeneral)
			return;
		switch (aMessage.ValueTObjectL<TInt>(KMPXMessageGeneralEvent))
			{
		case TMPXPlaybackMessage::EStateChanged:
			iState = static_cast<TMPXPlaybackState>(aMessage.ValueTObjectL<TInt>(KMPXMessageGeneralType));
			iChanged.CallBack();
			break;
		case TMPXPlaybackMessage::EMediaChanged:
		case TMPXPlaybackMessage::EActivePlayerChanged:
			iState = iPlayer->StateL();
			AskL();
			break;
		default:
			break;			// the position, for one, comes every second
			}
		}

	// MMPXPlaybackObserver
	using MMPXPlaybackObserver::HandlePlaybackMessage;
	void HandlePlaybackMessage(CMPXMessage* aMessage, TInt aError)
		{
		if (aError == KErrNone && aMessage)
			TRAP_IGNORE(MessageL(*aMessage));
		}
	// MMPXPlaybackCallback
	void HandlePropertyL(TMPXPlaybackProperty, TInt, TInt) {}
	void HandleSubPlayerNamesL(TUid, const MDesCArray*, TBool, TInt) {}
	void HandleMediaL(const CMPXMedia& aMedia, TInt aError)
		{
		if (aError != KErrNone)
			return;
		iTitle.Copy(aMedia.ValueText(KMPXMediaGeneralTitle).Left(KLength));
		iArtist.Copy(aMedia.ValueText(KMPXMediaMusicArtist).Left(KLength));
		RDebug::Printf("PH: [etesianhome] music: state %d, title of %d characters", iState, iTitle.Length());
		iChanged.CallBack();
		}

	enum { KLength = 80 };
	CEtShapes& iShapes;
	TCallBack iChanged;
	MMPXPlaybackUtility* iPlayer = NULL;
	TMPXPlaybackState iState = EPbStateNotInitialised;
	TBuf<KLength> iTitle, iArtist;
	TInt iSize = 0;
	CFbsBitmap* iGlyph[EGlyphs] = {};
	CFbsBitmap* iMask[EGlyphs] = {};
	};

#endif
