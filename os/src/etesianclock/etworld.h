// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etworld.h -- the cities of the world clock and what time it is there. The names come from the system's own list of cities, the times from its time
// zone rules (summer time included). The chosen cities are kept in the program's private folder.
#ifndef ETWORLD_H
#define ETWORLD_H

#include <e32base.h>
#include <f32file.h>
#include <s32file.h>
#include <tz.h>
#include <tzid.h>
#include <tzlocalizer.h>
#include <tzlocalizationdatatypes.h>

const TInt KEtCityName = 40;

class TEtCity
	{
public:
	TBuf<KEtCityName> iName;
	TBuf<KEtCityName> iLand;
	TInt iZone = 0;
	};

class CEtWorld : public CBase
	{
public:
	enum { KMost = 32 };

	~CEtWorld()
		{
		iChosen.Close();
		iAll.Close();
		iFound.Close();
		iTz.Close();
		iFs.Close();
		}
	void ConstructL()
		{
		User::LeaveIfError(iFs.Connect());
		User::LeaveIfError(iTz.Connect());
		TRAPD(r, ReadL());
		if (r != KErrNone && r != KErrNotFound && r != KErrPathNotFound)
			RDebug::Printf("PH: [etesianclock] the list of cities is not read: %d", r);
		}

	// ---- the chosen ones
	TInt Count() const { return iChosen.Count(); }
	const TEtCity& At(TInt aI) const { return iChosen[aI]; }
	// the date and time in a zone at this moment
	TTime There(TInt aZone) const
		{
		TTime t;
		t.UniversalTime();
		TRAPD(r, ThereL(t, aZone));
		if (r != KErrNone)
			t.HomeTime();
		return t;
		}
	void AddL(const TEtCity& aCity)
		{
		for (TInt i = 0; i < iChosen.Count(); i++)
			if (iChosen[i].iName == aCity.iName && iChosen[i].iZone == aCity.iZone)
				return;
		if (iChosen.Count() >= KMost)
			User::Leave(KErrOverflow);
		iChosen.AppendL(aCity);
		WriteL();
		}
	void RemoveL(TInt aI)
		{
		iChosen.Remove(aI);
		WriteL();
		}

	// ---- all of them, for the choice
	void AllL()
		{
		if (iAll.Count())
			return;
		CTzLocalizer* const l = CTzLocalizer::NewLC();
		CTzLocalizedCityGroupArray* const lands = l->GetAllCityGroupsL();
		CleanupStack::PushL(lands);
		CTzLocalizedCityArray* const cities = l->GetCitiesL(CTzLocalizer::ETzAlphaNameAscending);
		CleanupStack::PushL(cities);
		iAll.ReserveL(cities->Count());
		for (TInt i = 0; i < cities->Count(); i++)
			{
			const CTzLocalizedCity& from = cities->At(i);
			TEtCity c;
			c.iName = from.Name().Left(KEtCityName);
			c.iZone = from.TimeZoneId();
			for (TInt k = 0; k < lands->Count(); k++)
				if (lands->At(k).Id() == from.GroupId())
					{
					c.iLand = lands->At(k).Name().Left(KEtCityName);
					break;
					}
			iAll.AppendL(c);
			}
		CleanupStack::PopAndDestroy(3, l);
		RDebug::Printf("PH: [etesianclock] %d cities to choose from", iAll.Count());
		}
	// the ones with a word in their own name that begins with the text, then those of a country with one
	void Find(const TDesC& aText)
		{
		iFound.Reset();
		for (TInt pass = 0; pass < (aText.Length() ? 2 : 1); pass++)
			for (TInt i = 0; i < iAll.Count(); i++)
				{
				const TBool own = Begins(iAll[i].iName, aText);
				if (pass ? !own && Begins(iAll[i].iLand, aText) : own)
					iFound.Append(i);
				}
		}
	TInt Found() const { return iFound.Count(); }
	const TEtCity& FoundAt(TInt aI) const { return iAll[iFound[aI]]; }

private:
	static TBool Begins(const TDesC& aName, const TDesC& aText)
		{
		TPtrC rest(aName);
		for (;;)
			{
			if (rest.Length() >= aText.Length() && rest.Left(aText.Length()).CompareC(aText, 0, NULL) == 0)
				return ETrue;
			const TInt at = rest.Locate(' ');
			if (at < 0)
				return EFalse;
			rest.Set(rest.Mid(at + 1));
			}
		}
	void ThereL(TTime& aTime, TInt aZone) const
		{
		CTzId* const id = CTzId::NewL(aZone);
		const TInt r = iTz.ConvertToLocalTime(aTime, *id);
		delete id;
		User::LeaveIfError(r);
		}
	void NameL(TDes& aOut) const
		{
		User::LeaveIfError(iFs.PrivatePath(aOut));
		aOut.Insert(0, _L("C:"));
		aOut.Append(_L("cities.dat"));
		}
	enum { KVersion = 1 };
	void ReadL()
		{
		TFileName name;
		NameL(name);
		RFileReadStream in;
		User::LeaveIfError(in.Open(iFs, name, EFileRead));
		CleanupClosePushL(in);
		if (in.ReadInt32L() != KVersion)
			User::Leave(KErrNotSupported);
		const TInt n = in.ReadInt32L();
		for (TInt i = 0; i < n && i < KMost; i++)
			{
			TEtCity c;
			in >> c.iName >> c.iLand;
			c.iZone = in.ReadInt32L();
			iChosen.AppendL(c);
			}
		CleanupStack::PopAndDestroy(&in);
		}
	void WriteL()
		{
		TFileName name;
		NameL(name);
		const TInt r = iFs.MkDirAll(name);
		if (r != KErrNone && r != KErrAlreadyExists)
			User::Leave(r);
		RFileWriteStream out;
		User::LeaveIfError(out.Replace(iFs, name, EFileWrite));
		CleanupClosePushL(out);
		out.WriteInt32L(KVersion);
		out.WriteInt32L(iChosen.Count());
		for (TInt i = 0; i < iChosen.Count(); i++)
			{
			out << iChosen[i].iName << iChosen[i].iLand;
			out.WriteInt32L(iChosen[i].iZone);
			}
		out.CommitL();
		CleanupStack::PopAndDestroy(&out);
		}

	RFs iFs;
	RTz iTz;
	RArray<TEtCity> iChosen, iAll;
	RArray<TInt> iFound;
	};

#endif
