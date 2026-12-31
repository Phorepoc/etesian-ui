// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etweather.h -- the weather in the head of the Events page, from Open-Meteo (https://open-meteo.com, free, no account), as the Etesian launcher shows it.
// Nothing is asked before a place was chosen, and then only while the device is connected anyway, every half hour at most. The system's wget fetches the
// answer over https into a file.
#ifndef ETWEATHER_H
#define ETWEATHER_H

#include <e32base.h>
#include <e32math.h>
#include <f32file.h>
#include <rconnmon.h>
#include <utf.h>
#include "etmusic.h"

class MEtWeather
	{
public:
	virtual void WeatherChanged() = 0;
	virtual void PlacesFound() = 0;			// after Search(): Places() of them, perhaps none
	};

class CEtWeather : public CActive
	{
public:
	enum { KPlaces = 6, KName = 48 };
	struct TPlace
		{
		TBuf<KName> iName, iWhere;			// the place; region and country
		TReal iLat, iLon;
		};

	static CEtWeather* NewL(MEtWeather& aOwner)
		{
		CEtWeather* const w = new (ELeave) CEtWeather(aOwner);
		TRAP_IGNORE(w->LoadL());
		return w;
		}
	~CEtWeather()
		{
		Cancel();
		delete iIcon;
		delete iMask;
		}

	TBool HasPlace() const { return iPlace.iName.Length() > 0; }
	TPtrC PlaceName() const { return iPlace.iName; }		// a TPtrC: "a ? PlaceName() : _L(x)" would cut a TDesC& down to its head
	TBool Known() const { return iCode >= 0; }
	TInt Degrees() const { return iDegrees; }

	// when the Events page comes up or stays up
	void Refresh(TBool aAsked = EFalse)
		{
		if (!HasPlace() || IsActive())
			return;
		TTime now;
		now.UniversalTime();
		TTimeIntervalMinutes old(0);
		if (iAsked.Int64() != 0 && now.MinutesFrom(iAsked, old) == KErrNone && old.Int() < (aAsked ? 1 : Known() ? 30 : 5))
			return;
		if (!aAsked && !Online())
			return;
		iAsked = now;
		TBuf<256> url;
		url.Copy(_L("https://api.open-meteo.com/v1/forecast?latitude="));
		Number(url, iPlace.iLat);
		url.Append(_L("&longitude="));
		Number(url, iPlace.iLon);
		url.Append(_L("&current=temperature_2m,weather_code,is_day&timezone=auto"));
		Fetch(url, EForecast);
		}
	void Search(const TDesC& aName)
		{
		Cancel();
		iPlaces = 0;
		TBuf8<3 * KName> utf;
		CnvUtfConverter::ConvertFromUnicodeToUtf8(utf, aName.Left(KName));
		TBuf<256> url;
		url.Copy(_L("https://geocoding-api.open-meteo.com/v1/search?count=6&name="));
		for (TInt i = 0; i < utf.Length() && url.Length() < 250; i++)
			if ((utf[i] >= 'a' && utf[i] <= 'z') || (utf[i] >= 'A' && utf[i] <= 'Z') || (utf[i] >= '0' && utf[i] <= '9'))
				url.Append(utf[i]);
			else
				url.AppendFormat(_L("%%%02X"), utf[i]);
		Fetch(url, ESearch);
		}
	TInt Places() const { return iPlaces; }
	const TPlace& Place(TInt aI) const { return iFound[aI]; }
	void Choose(TInt aI)
		{
		if (aI < 0 || aI >= iPlaces)
			return;
		iPlace = iFound[aI];
		iCode = -1;
		iAsked = TTime(0);
		TRAP_IGNORE(StoreL());
		Refresh(ETrue);			// the user's own wish: this may open the connection
		}

	// the symbol for the sky, a vector in the size asked for
	void DrawSky(CBitmapContext& aGc, const TPoint& aAt, TInt aSize)
		{
		if (!Known())
			return;
		const TInt sky = Sky();
		if (sky != iSky || aSize != iSize)
			{
			iSky = sky;
			iSize = aSize;
			static const TText* const KNames[] = { _S("sky-clear"), _S("sky-night"), _S("sky-few"), _S("sky-few-night"), _S("sky-cloudy"), _S("sky-fog"),
				_S("sky-drizzle"), _S("sky-rain"), _S("sky-snow"), _S("sky-thunder") };
			EtGlyph(CEikonEnv::Static()->FsSession(), TPtrC(KNames[sky]), aSize, iIcon, iMask);
			}
		if (!iIcon || !iMask)
			return;
		aGc.SetBrushStyle(CGraphicsContext::ENullBrush);
		aGc.BitBltMasked(aAt, iIcon, TRect(TPoint(0, 0), iIcon->SizeInPixels()), iMask, EFalse);
		}

private:
	enum TWhat { EForecast, ESearch };
	enum TSky { EClear, ENight, EFew, EFewNight, ECloudy, EFog, EDrizzle, ERain, ESnow, EThunder };

	CEtWeather(MEtWeather& aOwner) : CActive(EPriorityLow), iOwner(aOwner)
		{
		CActiveScheduler::Add(this);
		iPlace.iLat = iPlace.iLon = 0;
		}

	TInt Sky() const			// WMO weather codes
		{
		switch (iCode)
			{
		case 0:
			return iDay ? EClear : ENight;
		case 1: case 2:
			return iDay ? EFew : EFewNight;
		case 45: case 48:
			return EFog;
		case 51: case 53: case 55: case 56: case 57:
			return EDrizzle;
		case 61: case 63: case 65: case 66: case 67: case 80: case 81: case 82:
			return ERain;
		case 71: case 73: case 75: case 77: case 85: case 86:
			return ESnow;
		case 95: case 96: case 99:
			return EThunder;
		default:
			return ECloudy;
			}
		}
	TBuf<48> File() const
		{
		TBuf<48> name;
		name.Format(_L("C:\\system\\temp\\etweather%d.txt"), iTurn);
		return name;
		}
	static void Number(TDes& aTo, TReal aValue)
		{
		TRealFormat form(12, 3);
		form.iType = KRealFormatFixed | KDoNotUseTriads;
		form.iPoint = '.';
		TBuf<16> n;
		if (n.Num(aValue, form) > 0)
			aTo.Append(n);
		}
	static TBool Online()
		{
		RConnectionMonitor mon;
		if (mon.ConnectL() != KErrNone)
			return EFalse;
		TUint n = 0;
		TRequestStatus st;
		mon.GetConnectionCount(n, st);
		User::WaitForRequest(st);
		mon.Close();
		return st.Int() == KErrNone && n > 0;
		}

	void Fetch(const TDesC& aUrl, TWhat aWhat)
		{
		iWhat = aWhat;
		RFs& fs = CEikonEnv::Static()->FsSession();
		iTurn = (iTurn + 1) % 8;			// one that was given up may still write its own file
		fs.MkDirAll(File());
		fs.Delete(File());
		TBuf<400> args;
		args.Format(_L("-q -T 15 -O C:/system/temp/etweather%d.txt "), iTurn);
		args.Append(aUrl);
		const TInt r = iProcess.Create(_L("wget.exe"), args);
		if (r != KErrNone)
			{
			RDebug::Printf("PH: [etesianhome] weather: no wget: %d", r);
			if (aWhat == ESearch)
				iOwner.PlacesFound();
			return;
			}
		iProcess.Logon(iStatus);
		SetActive();
		iProcess.Resume();
		}
	void RunL()
		{
		const TInt code = iProcess.ExitReason();
		iProcess.Close();
		HBufC8* text = NULL;
		if (code == 0)
			TRAP_IGNORE(text = ReadL());
		RDebug::Printf("PH: [etesianhome] weather: %s, wget %d, %d bytes", iWhat == ESearch ? "places" : "forecast", code, text ? text->Length() : 0);
		if (iWhat == ESearch)
			{
			if (text)
				ParsePlaces(*text);
			delete text;
			iOwner.PlacesFound();
			return;
			}
		if (text && ParseForecast(*text))
			iOwner.WeatherChanged();
		delete text;
		}
	// it ends by itself, within seconds: ending another process takes a right this program does not have
	void DoCancel()
		{
		iProcess.LogonCancel(iStatus);
		iProcess.Close();
		}
	HBufC8* ReadL()
		{
		RFile f;
		User::LeaveIfError(f.Open(CEikonEnv::Static()->FsSession(), File(), EFileRead));
		CleanupClosePushL(f);
		TInt size = 0;
		User::LeaveIfError(f.Size(size));
		HBufC8* const b = HBufC8::NewLC(Min(size, 0x10000));
		TPtr8 p(b->Des());
		User::LeaveIfError(f.Read(p));
		CleanupStack::Pop(b);
		CleanupStack::PopAndDestroy(&f);
		return b;
		}

	// ---- the little of JSON the two answers need: the value behind a name, from the start of aText on
	static TBool Value(const TDesC8& aText, const TDesC8& aName, TPtrC8& aValue)
		{
		TBuf8<40> key;
		key.Append('"');
		key.Append(aName);
		key.Append(_L8("\":"));
		const TInt at = aText.Find(key);
		if (at < 0)
			return EFalse;
		aValue.Set(aText.Mid(at + key.Length()));
		return ETrue;
		}
	static TBool Real(const TDesC8& aText, const TDesC8& aName, TReal& aTo)
		{
		TPtrC8 v;
		if (!Value(aText, aName, v))
			return EFalse;
		TLex8 lex(v);
		return lex.Val(aTo, TChar('.')) == KErrNone;
		}
	static void String(const TDesC8& aText, const TDesC8& aName, TDes& aTo)
		{
		aTo.Zero();
		TPtrC8 v;
		if (!Value(aText, aName, v) || !v.Length() || v[0] != '"')
			return;
		v.Set(v.Mid(1));
		const TInt end = v.Locate('"');
		if (end > 0)
			CnvUtfConverter::ConvertToUnicodeFromUtf8(aTo, v.Left(end));		// what is too long is cut
		}
	void ParsePlaces(const TDesC8& aText)
		{
		_LIT8(KObject, "{\"id\":");
		TPtrC8 rest(aText);
		TInt at = rest.Find(KObject);
		while (at >= 0 && iPlaces < KPlaces)
			{
			rest.Set(rest.Mid(at + KObject().Length()));
			at = rest.Find(KObject);
			const TPtrC8 one(at < 0 ? rest.Mid(0) : rest.Left(at));
			TPlace& p = iFound[iPlaces];
			TBuf<KName> country;
			String(one, _L8("name"), p.iName);
			String(one, _L8("admin1"), p.iWhere);
			String(one, _L8("country"), country);
			if (country.Length() && p.iWhere.Length() + 2 + country.Length() <= p.iWhere.MaxLength())
				{
				if (p.iWhere.Length())
					p.iWhere.Append(_L(", "));
				p.iWhere.Append(country);
				}
			if (p.iName.Length() && Real(one, _L8("latitude"), p.iLat) && Real(one, _L8("longitude"), p.iLon))
				iPlaces++;
			}
		}
	TBool ParseForecast(const TDesC8& aText)
		{
		TPtrC8 now;
		TReal degrees = 0, code = -1, day = 1;
		if (!Value(aText, _L8("current"), now) || !Real(now, _L8("temperature_2m"), degrees) || !Real(now, _L8("weather_code"), code))
			return EFalse;
		Real(now, _L8("is_day"), day);
		TInt32 whole = 0;
		TReal round = 0;
		Math::Round(round, degrees, 0);
		Math::Int(whole, round);
		iDegrees = whole;
		iCode = (TInt)code;
		iDay = day != 0;
		return ETrue;
		}

	// weather.txt in the private directory (UTF-8): latitude, longitude, name
	void LoadL()
		{
		RFs fs;
		User::LeaveIfError(fs.Connect());
		CleanupClosePushL(fs);
		fs.SetSessionToPrivate(EDriveC);
		RFile f;
		User::LeaveIfError(f.Open(fs, _L("weather.txt"), EFileRead));
		CleanupClosePushL(f);
		TBuf8<256> b;
		User::LeaveIfError(f.Read(b));
		TLex8 lex(b);
		User::LeaveIfError(lex.Val(iPlace.iLat, TChar('.')));
		lex.SkipSpace();
		User::LeaveIfError(lex.Val(iPlace.iLon, TChar('.')));
		lex.SkipSpace();
		CnvUtfConverter::ConvertToUnicodeFromUtf8(iPlace.iName, lex.Remainder());
		CleanupStack::PopAndDestroy(2, &fs);
		}
	void StoreL()
		{
		RFs fs;
		User::LeaveIfError(fs.Connect());
		CleanupClosePushL(fs);
		fs.CreatePrivatePath(EDriveC);
		fs.SetSessionToPrivate(EDriveC);
		RFile f;
		User::LeaveIfError(f.Replace(fs, _L("weather.txt"), EFileWrite));
		CleanupClosePushL(f);
		TBuf<64> where;
		Number(where, iPlace.iLat);
		where.Append(' ');
		Number(where, iPlace.iLon);
		where.Append(' ');
		TBuf8<256> b;
		b.Copy(where);
		TBuf8<3 * KName> name;
		CnvUtfConverter::ConvertFromUnicodeToUtf8(name, iPlace.iName);
		b.Append(name);
		User::LeaveIfError(f.Write(b));
		CleanupStack::PopAndDestroy(2, &fs);
		}

	MEtWeather& iOwner;
	RProcess iProcess;
	TInt iTurn = 0;
	TWhat iWhat = EForecast;
	TPlace iPlace;
	TPlace iFound[KPlaces];
	TInt iPlaces = 0;
	TTime iAsked = TTime(0);
	TInt iDegrees = 0, iCode = -1, iSky = -1, iSize = 0;
	TBool iDay = ETrue;
	CFbsBitmap* iIcon = NULL;
	CFbsBitmap* iMask = NULL;
	};

#endif
