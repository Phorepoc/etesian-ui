// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etstatus.h -- the status menu: a tap on the status bar lets it down over the page. From the top: the profile (Silent, Beep, Ringing, where Ringing is
// also the ringing volume), the volume, what the phone is connected with, the brightness of the display, and two buttons. The rows and their measures are
// those of the Etesian launcher's status menu, in dp of a 320 dp wide screen; a lying screen has two columns.
//
// A row's state stands under its name. A touch switches Bluetooth, flight mode and the turning of the screen; the internet connection and the battery
// open the Control Panel. A row is only there when the device has the thing.
#ifndef ETSTATUS_H
#define ETSTATUS_H

#include <e32base.h>
#include <e32property.h>
#include <centralrepository.h>
#include <akniconutils.h>
#include <akndef.h>
#include <gdi.h>
#include <rconnmon.h>
#include <btengsettings.h>
#include <proengfactory.h>
#include <mproengengine.h>
#include <mproengprofile.h>
#include <mproengtonesettings.h>
#include "pheorient.h"
#include "etshapes.h"
#include "etmusic.h"

class MEtStatusMenu
	{
public:
	virtual void MenuLock() = 0;
	virtual void MenuSettings() = 0;
	};

class CEtStatusMenu : public CBase
	{
public:
	enum TFace { EName, EState, ELabel, EButton, EFaces };

	CEtStatusMenu(MEtStatusMenu& aOwner, CEtShapes& aShapes, CEtMusic& aMusic) : iOwner(aOwner), iShapes(aShapes), iMusic(aMusic) {}
	~CEtStatusMenu()
		{
		for (TInt i = 0; i < EGlyphs; i++)
			{
			delete iGlyph[i];
			delete iGlyphMask[i];
			}
		if (iProfiles)
			iProfiles->Release();
		delete iBt;
		}

	TBool Visible() const { return iVisible; }
	void Hide() { iVisible = EFalse; iHeld = ENothing; }

	// aUnit: 1 dp in 1/256 pixel. The fonts belong to the caller
	void Show(const TRect& aUnder, TInt aUnit, const CFont* const* aFaces, TInt aBattery, TBool aCharging)
		{
		iUnit = aUnit;
		for (TInt i = 0; i < EFaces; i++)
			iFace[i] = aFaces[i];
		iBattery = aBattery;
		iCharging = aCharging;
		Read();
		Lay(aUnder);
		iVisible = ETrue;
		}
	// after the screen has turned
	void Move(const TRect& aUnder, TInt aUnit, const CFont* const* aFaces)
		{
		iUnit = aUnit;
		for (TInt i = 0; i < EFaces; i++)
			iFace[i] = aFaces[i];
		Lay(aUnder);
		}
	void Battery(TInt aBattery, TBool aCharging) { iBattery = aBattery; iCharging = aCharging; }

	// ETrue: draw again
	TBool Pointer(const TPointerEvent& aE)
		{
		const TPoint p = aE.iPosition;
		switch (aE.iType)
			{
		case TPointerEvent::EButton1Down:
			iHeld = At(p);
			return Slide(p);
		case TPointerEvent::EDrag:
			return Slide(p);
		case TPointerEvent::EButton1Up:
			{
			const TInt held = iHeld;
			iHeld = ENothing;
			if (held == ERinging || held == EVolume || held == EBrightness)
				{
				iHeld = held;
				Slide(p);
				iHeld = ENothing;
				if (held == ERinging)
					TRAP_IGNORE(StoreRingingL());
				return ETrue;
				}
			if (held != At(p))
				return EFalse;
			if (held == EMusic)
				{
				iMusic.Tap(iMusic.At(p, iBox[EMusic], iUnit));
				return EFalse;			// the player tells when it has done so
				}
			Tap(held);
			return ETrue;
			}
		default:
			return EFalse;
			}
		}

	void Draw(CBitmapContext& aGc) const
		{
		aGc.SetPenStyle(CGraphicsContext::ENullPen);
		aGc.SetBrushStyle(CGraphicsContext::ESolidBrush);
		aGc.SetBrushColor(TRgb(0, 0, 0));
		aGc.DrawRect(iPanel);
		aGc.SetBrushColor(TRgb(0x39, 0x38, 0x39));
		aGc.DrawRect(TRect(iPanel.iTl.iX, iPanel.iBr.iY - Max(1, Dp(1)), iPanel.iBr.iX, iPanel.iBr.iY));
		if (!iBox[ESilent].IsEmpty())
			{
			Label(aGc, iBox[ESilent], _L("Profile"));
			Segment(aGc, iBox[ESilent], iBox[ESilent], _L("Silent"), iProfile == ESilentId);
			Segment(aGc, iBox[EBeep], iBox[EBeep], _L("Beep"), iProfile == EMeetingId);
			TRect fill = iBox[ERinging];
			const TInt least = iFace[EButton]->TextWidthInPixels(_L("Ringing")) + 2 * Dp(5);
			fill.iBr.iX = Min(fill.iBr.iX, fill.iTl.iX + Max(least, fill.Width() * iRinging / KRingingSteps));
			Segment(aGc, iBox[ERinging], fill, _L("Ringing"), iProfile != ESilentId && iProfile != EMeetingId);
			}
		if (!iBox[EVolume].IsEmpty())
			{
			Label(aGc, iBox[EVolume], _L("Volume"));
			Bar(aGc, iBox[EVolume], iVolume, KVolumeSteps, TRgb(0xCC, 0x00, 0xCC));
			}
		for (TInt r = EInternet; r <= EBattery; r++)
			if (!iBox[r].IsEmpty())
				Row(aGc, r);
		if (!iBox[EMusic].IsEmpty())
			iMusic.Draw(aGc, iBox[EMusic], iUnit, Dp(40), *iFace[EName], *iFace[EState]);
		if (!iBox[EBrightness].IsEmpty())
			{
			Label(aGc, iBox[EBrightness], _L("Brightness"));
			Bar(aGc, iBox[EBrightness], iBrightness, 100, TRgb(0x45, 0x91, 0xFF));
			}
		Button(aGc, iBox[ESettings], _L("Settings"));
		Button(aGc, iBox[ELock], _L("Lock phone"));
		}

private:
	enum TItem { ESilent, EBeep, ERinging, EVolume, EInternet, EBluetooth, EFlight, ERotate, EBattery, EMusic, EBrightness, ESettings, ELock, EItems, ENothing = -1 };
	enum { EGlyphs = EBattery - EInternet + 1 };
	enum { EGeneralId = 0, ESilentId = 1, EMeetingId = 2, EOfflineId = 5 };		// the profile engine's own
	enum { KRingingSteps = 10, KVolumeSteps = 15 };

	TInt Dp(TInt aDp) const { return (aDp * iUnit + 128) >> 8; }

	void Lay(const TRect& aUnder)
		{
		for (TInt i = 0; i < EItems; i++)
			iBox[i] = TRect();
		const TBool wide = aUnder.Width() > aUnder.Height();
		const TInt mar = Dp(12), gap = Dp(16), bar = Dp(18), label = Dp(28), row = Dp(52);
		const TInt cw = wide ? (aUnder.Width() - 2 * mar - gap) / 2 : aUnder.Width() - 2 * mar;
		const TInt x1 = aUnder.iTl.iX + mar, x2 = wide ? x1 + cw + gap : x1;
		TInt y1 = aUnder.iTl.iY, y2 = y1;
		if (iProfiles)
			{
			const TInt y = y1 + label;
			const TInt s = iFace[EButton]->TextWidthInPixels(_L("Silent")) + 3 * Dp(8), b = iFace[EButton]->TextWidthInPixels(_L("Beep")) + 3 * Dp(8);
			iBox[ESilent] = TRect(TPoint(x1, y), TSize(s, bar));
			iBox[EBeep] = TRect(TPoint(x1 + s + Dp(3), y), TSize(b, bar));
			iBox[ERinging] = TRect(x1 + s + b + 2 * Dp(3), y, x1 + cw, y + bar);
			y1 = y + bar;
			}
		if (iVolume >= 0)
			{
			TInt& y = wide ? y2 : y1;
			iBox[EVolume] = TRect(TPoint(x2, y + label), TSize(cw, bar));
			y += label + bar;
			}
		y1 = y2 = Max(y1, y2) + Dp(12);
		// a lying screen has no height to give away: the music takes the place of the battery, whose level is in the status bar as well
		const TBool music = iMusic.There();
		for (TInt r = EInternet; r <= EMusic; r++)
			if (r == EMusic ? music : iThere[r - EInternet] && !(r == EBattery && music && wide))
				{
				TInt& y = wide && y2 < y1 ? y2 : y1;
				iBox[r] = TRect(TPoint(wide && &y == &y2 ? x2 : x1, y), TSize(cw, row));
				y += row;
				}
		TInt y = wide ? Max(y1, y2) : y1;
		if (iBrightness >= 0 && wide && y2 + row <= y1)
			{
			// an odd number of rows leaves a place in the second column: a lying screen has no height to give away
			iBox[EBrightness] = TRect(TPoint(x2, y2 + label), TSize(cw, bar));
			}
		else if (iBrightness >= 0)
			{
			iBox[EBrightness] = TRect(TPoint(x1, y + label), TSize(aUnder.Width() - 2 * mar, bar));
			y += label + bar;
			}
		y += Dp(14);
		const TInt bw = (aUnder.Width() - 2 * mar - gap) / 2, bh = Dp(40);
		iBox[ESettings] = TRect(TPoint(x1, y), TSize(bw, bh));
		iBox[ELock] = TRect(TPoint(x1 + bw + gap, y), TSize(bw, bh));
		iPanel = TRect(aUnder.iTl, TSize(aUnder.Width(), y + bh + Dp(12) - aUnder.iTl.iY));
		TRAP_IGNORE(GlyphsL());
		}

	// the glyphs are vectors, made in the size of this screen
	void GlyphsL()
		{
		const TInt size = Dp(24);
		if (iGlyphSize == size)
			return;
		static const TText* const KNames[EGlyphs] = { _S("internet"), _S("bluetooth"), _S("flight"), _S("rotate"), _S("battery") };
		for (TInt i = 0; i < EGlyphs; i++)
			{
			delete iGlyph[i];
			iGlyph[i] = NULL;
			delete iGlyphMask[i];
			iGlyphMask[i] = NULL;
			}
		iGlyphSize = size;
		for (TInt i = 0; i < EGlyphs; i++)
			EtGlyph(CEikonEnv::Static()->FsSession(), TPtrC(KNames[i]), size, iGlyph[i], iGlyphMask[i]);
		}

	// ---- the states
	void Read()
		{
		if (!iProfiles)
			TRAP_IGNORE(iProfiles = ProEngFactory::NewEngineL());
		if (iProfiles)
			{
			iProfile = iProfiles->ActiveProfileId();
			TRAP_IGNORE(ReadRingingL());
			}
		if (RProperty::Get(KVolumeCategory(), 1, iVolume) != KErrNone)
			iVolume = -1;
		iBrightness = -1;
		CRepository* light = NULL;
		TRAP_IGNORE(light = CRepository::NewL(KLightSettings()));
		if (light && light->Get(KLightIntensityKey, iBrightness) != KErrNone)
			iBrightness = -1;
		delete light;
		if (!iBt)
			TRAP_IGNORE(iBt = CBTEngSettings::NewL());
		TBTPowerStateValue on = EBTPowerOff;
		iThere[EBluetooth - EInternet] = iBt && iBt->GetPowerState(on) == KErrNone;
		iBtOn = on == EBTPowerOn;
		iThere[EInternet - EInternet] = ETrue;
		ReadNetwork();
		iThere[EFlight - EInternet] = iProfiles != NULL;
		TInt pref = 0;
		iThere[ERotate - EInternet] = RProperty::Get(KPheUikPSCategory, KPheUikPreferredOrientation, pref) == KErrNone;
		iOrientation = PheStoredOrientation();
		iThere[EBattery - EInternet] = iBattery >= 0;
		}
	static TUid KVolumeCategory() { return TUid::Uid(0xE70157A1); }		// the volume keys' service
	static TUid KLightSettings() { return TUid::Uid(0x10200C8C); }			// HWRMLightDomainCRKeys.h: KCRUidLightSettings
	enum { KLightIntensityKey = 1 };

	void ReadNetwork()
		{
		iNetwork.Copy(_L("Not connected"));
		iOnline = EFalse;
		RConnectionMonitor mon;
		if (mon.ConnectL() != KErrNone)
			return;
		TUint n = 0;
		TRequestStatus st;
		mon.GetConnectionCount(n, st);
		User::WaitForRequest(st);
		TUint id = 0, sub = 0;
		if (st.Int() == KErrNone && n > 0 && mon.GetConnectionInfo(1, id, sub) == KErrNone)
			{
			iOnline = ETrue;
			TBuf<KConnMonMaxStringAttributeLength> name;
			mon.GetStringAttribute(id, 0, KAccessPointName, name, st);
			User::WaitForRequest(st);
			iNetwork.Copy(st.Int() == KErrNone && name.Length() ? TPtrC(name.Left(iNetwork.MaxLength())) : TPtrC(_L("Connected")));
			}
		mon.Close();
		}
	void ReadRingingL()
		{
		MProEngProfile* const p = iProfiles->ProfileLC(EGeneralId);
		iRinging = p->ToneSettings().RingingVolume();
		CleanupStack::PopAndDestroy();
		}
	void StoreRingingL()
		{
		MProEngProfile* const p = iProfiles->ProfileLC(EGeneralId);
		p->ToneSettings().SetRingingVolume((TProfileRingingVolume)iRinging);
		p->CommitChangeL();
		CleanupStack::PopAndDestroy();
		if (iProfile != EGeneralId)
			ProfileL(EGeneralId);
		}
	void ProfileL(TInt aId)
		{
		iProfiles->SetActiveProfileL(aId);
		iProfile = aId;
		RDebug::Printf("PH: [etesianhome] profile %d", aId);
		}

	// ---- touches
	TInt At(const TPoint& aP) const
		{
		for (TInt i = 0; i < EItems; i++)
			{
			TRect r = iBox[i];
			if (r.IsEmpty())
				continue;
			if (i <= EVolume || i == EBrightness)
				r.Grow(0, Dp(10));		// a bar is thin: it takes the finger a bit above and below
			if (r.Contains(aP))
				return i;
			}
		return ENothing;
		}
	// the bar under the finger follows it
	TBool Slide(const TPoint& aP)
		{
		if (iHeld != ERinging && iHeld != EVolume && iHeld != EBrightness)
			return EFalse;
		const TRect r = iBox[iHeld];
		const TInt x = Max(0, Min(aP.iX - r.iTl.iX, r.Width()));
		if (iHeld == ERinging)
			{
			const TInt v = Max(1, (x * KRingingSteps + r.Width() / 2) / r.Width());
			const TBool same = v == iRinging && iProfile == EGeneralId;
			iRinging = v;
			return !same;
			}
		if (iHeld == EVolume)
			{
			const TInt v = (x * KVolumeSteps + r.Width() / 2) / r.Width();
			if (v == iVolume)
				return EFalse;
			iVolume = v;
			RProperty::Set(KVolumeCategory(), 1, v);
			return ETrue;
			}
		const TInt v = Max(5, x * 100 / r.Width());
		if (v == iBrightness)
			return EFalse;
		iBrightness = v;
		CRepository* light = NULL;
		TRAP_IGNORE(light = CRepository::NewL(KLightSettings()));
		if (light)
			light->Set(KLightIntensityKey, v);
		delete light;
		return ETrue;
		}
	void Tap(TInt aItem)
		{
		TInt r = KErrNone;
		switch (aItem)
			{
		case ESilent:
			TRAP(r, ProfileL(ESilentId));
			break;
		case EBeep:
			TRAP(r, ProfileL(EMeetingId));
			break;
		case EBluetooth:
			r = iBt->SetPowerState(iBtOn ? EBTPowerOff : EBTPowerOn);
			if (r == KErrNone)
				iBtOn = !iBtOn;
			break;
		case EFlight:
			{
			// the Offline profile: the system switches the radios with it; the profile from before comes back afterwards
			const TBool off = iProfile == EOfflineId;
			if (!off)
				iBefore = iProfile;
			TRAP(r, ProfileL(off ? iBefore : (TInt)EOfflineId));
			break;
			}
		case ERotate:
			{
			const TInt next = iOrientation == EPheOrientAuto ? EPheOrientPortrait : (iOrientation == EPheOrientPortrait ? EPheOrientLandscape : EPheOrientAuto);
			CRepository* repo = NULL;
			TRAP(r, repo = CRepository::NewL(KPheDevMenuRepoUid));
			if (repo)
				{
				r = repo->Set(KPheDevKeyOrientation, next);
				if (r == KErrNotFound)
					r = repo->Create(KPheDevKeyOrientation, next);
				delete repo;
				}
			if (r == KErrNone)
				{
				iOrientation = next;
				r = PheApplyOrientation(next);
				}
			break;
			}
		case EInternet:
		case EBattery:
		case ESettings:
			Hide();
			iOwner.MenuSettings();
			break;
		case ELock:
			Hide();
			iOwner.MenuLock();
			break;
		default:
			Hide();			// beside the menu, or on nothing in it
			break;
			}
		if (r != KErrNone)
			RDebug::Printf("PH: [etesianhome] status menu item %d: %d", aItem, r);
		}

	// ---- drawing
	static TInt Base(const CFont& aFont, TInt aHeight) { return (aHeight + aFont.AscentInPixels() - aFont.DescentInPixels()) / 2; }
	static void Text(CBitmapContext& aGc, const CFont& aFont, const TDesC& aText, const TRect& aR, TRgb aColour, CGraphicsContext::TTextAlign aAlign)
		{
		TBuf<80> t(aText.Left(80));
		if (aFont.TextWidthInPixels(t) > aR.Width())
			{
			while (t.Length() > 1 && aFont.TextWidthInPixels(t) + aFont.CharWidthInPixels(0x2026) > aR.Width())
				t.SetLength(t.Length() - 1);
			t.Append(TChar(0x2026));
			}
		aGc.UseFont(&aFont);
		aGc.SetBrushStyle(CGraphicsContext::ENullBrush);
		aGc.SetPenStyle(CGraphicsContext::ESolidPen);
		aGc.SetPenColor(aColour);
		aGc.DrawText(t, aR, Base(aFont, aR.Height()), aAlign);
		aGc.DiscardFont();
		aGc.SetPenStyle(CGraphicsContext::ENullPen);
		}
	static void Box(CBitmapContext& aGc, const TRect& aR, TRgb aColour)
		{
		aGc.SetPenStyle(CGraphicsContext::ENullPen);
		aGc.SetBrushStyle(CGraphicsContext::ESolidBrush);
		aGc.SetBrushColor(aColour);
		aGc.DrawRect(aR);
		}
	void Label(CBitmapContext& aGc, const TRect& aBar, const TDesC& aText) const
		{
		Text(aGc, *iFace[EState], aText, TRect(aBar.iTl.iX, aBar.iTl.iY - Dp(22), iPanel.iBr.iX, aBar.iTl.iY - Dp(2)), TRgb(0xFF, 0xFF, 0xFF), CGraphicsContext::ELeft);
		}
	void Segment(CBitmapContext& aGc, const TRect& aAll, const TRect& aFill, const TDesC& aText, TBool aOn) const
		{
		Box(aGc, aAll, TRgb(0x3A, 0x3A, 0x3A));
		Box(aGc, aFill, aOn ? TRgb(0x4A, 0x9B, 0xFF) : TRgb(0x23, 0x43, 0x6E));
		Text(aGc, *iFace[ELabel], aText, TRect(aAll.iTl.iX + Dp(5), aAll.iTl.iY, aAll.iBr.iX, aAll.iBr.iY),
			aOn ? TRgb(0xFF, 0xFF, 0xFF) : TRgb(0x8A, 0x9B, 0xB4), CGraphicsContext::ELeft);
		}
	void Bar(CBitmapContext& aGc, const TRect& aR, TInt aLevel, TInt aOf, TRgb aColour) const
		{
		Box(aGc, aR, TRgb(0x3A, 0x3A, 0x3A));
		if (aLevel > 0)
			Box(aGc, TRect(aR.iTl, TSize(aR.Width() * Min(aLevel, aOf) / aOf, aR.Height())), aColour);
		}
	void Button(CBitmapContext& aGc, const TRect& aR, const TDesC& aText) const
		{
		iShapes.Fill(aGc, aR, aR.Height() / 2, TRgb(0x2A, 0x2A, 0x2A));
		iShapes.Outline(aGc, aR, aR.Height() / 2, Max(1, Dp(1)), TRgb(0x50, 0x50, 0x50));
		Text(aGc, *iFace[EButton], aText, aR, TRgb(0xFF, 0xFF, 0xFF), CGraphicsContext::ECenter);
		}
	void Row(CBitmapContext& aGc, TInt aItem) const
		{
		TPtrC name, state;
		TBuf<16> level;
		TBool on = EFalse;
		switch (aItem)
			{
		case EInternet:
			name.Set(_L("Internet connection"));
			state.Set(iNetwork);
			on = iOnline;
			break;
		case EBluetooth:
			name.Set(_L("Bluetooth"));
			state.Set(iBtOn ? _L("On") : _L("Off"));
			on = iBtOn;
			break;
		case EFlight:
			name.Set(_L("Flight mode"));
			on = iProfile == EOfflineId;
			state.Set(on ? _L("On") : _L("Off"));
			break;
		case ERotate:
			name.Set(_L("Screen"));
			state.Set(iOrientation == EPheOrientAuto ? _L("Turns by itself") : (iOrientation == EPheOrientPortrait ? _L("Upright") : _L("On its side")));
			on = iOrientation == EPheOrientAuto;
			break;
		default:
			name.Set(_L("Battery"));
			level.Format(_L("%d %%"), (iBattery + 1) * 100 / 8);
			if (iCharging)
				level.Copy(_L("Charging"));
			state.Set(level);
			on = ETrue;
			break;
			}
		const TRect r = iBox[aItem];
		const TInt tile = Dp(40), g = aItem - EInternet;
		const TRect t(TPoint(r.iTl.iX, r.iTl.iY + (r.Height() - tile) / 2), TSize(tile, tile));
		iShapes.Squircle(aGc, t, 0, on ? TRgb(0x4A, 0x9B, 0xFF) : TRgb(0x3A, 0x3A, 0x3A));
		if (iGlyph[g] && iGlyphMask[g])
			{
			const TSize s = iGlyph[g]->SizeInPixels();
			aGc.SetBrushStyle(CGraphicsContext::ENullBrush);
			aGc.BitBltMasked(TPoint(t.iTl.iX + (tile - s.iWidth) / 2, t.iTl.iY + (tile - s.iHeight) / 2), iGlyph[g], TRect(TPoint(0, 0), s), iGlyphMask[g], EFalse);
			}
		const TInt x = t.iBr.iX + Dp(12), hn = iFace[EName]->HeightInPixels(), hs = iFace[EState]->HeightInPixels(), gap = Dp(2);
		const TInt y = r.iTl.iY + (r.Height() - hn - gap - hs) / 2;
		Text(aGc, *iFace[EName], name, TRect(x, y, r.iBr.iX, y + hn), TRgb(0xFF, 0xFF, 0xFF), CGraphicsContext::ELeft);
		Text(aGc, *iFace[EState], state, TRect(x, y + hn + gap, r.iBr.iX, y + hn + gap + hs), TRgb(0xA0, 0xA0, 0xA0), CGraphicsContext::ELeft);
		}

	MEtStatusMenu& iOwner;
	CEtShapes& iShapes;
	CEtMusic& iMusic;
	TBool iVisible = EFalse;
	TInt iUnit = 256;
	const CFont* iFace[EFaces] = {};
	TRect iPanel;
	TRect iBox[EItems];
	TInt iHeld = ENothing;
	MProEngEngine* iProfiles = NULL;
	CBTEngSettings* iBt = NULL;
	TInt iProfile = EGeneralId, iBefore = EGeneralId, iRinging = 7;
	TInt iVolume = -1, iBrightness = -1, iBattery = -1, iOrientation = 0;
	TBool iBtOn = EFalse, iOnline = EFalse, iCharging = EFalse;
	TBool iThere[EGlyphs] = {};
	TBuf<40> iNetwork;
	TInt iGlyphSize = 0;
	CFbsBitmap* iGlyph[EGlyphs] = {};
	CFbsBitmap* iGlyphMask[EGlyphs] = {};
	};

#endif
