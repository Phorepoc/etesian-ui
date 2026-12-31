// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etbook.h -- the contacts of the phone for the Etesian Contacts application: the sorted list (a view of the contacts engine, which follows every change), one
// person's card, and writing it back. The database is the phone's own, the same as the stock Phonebook's.
#ifndef ETBOOK_H
#define ETBOOK_H

#include <e32debug.h>
#include <cntdb.h>
#include <cntitem.h>
#include <cntfield.h>
#include <cntfldst.h>
#include <cntview.h>
#include <cntviewbase.h>

class MEtBook
	{
public:
	virtual void BookChanged() = 0;
	};

// what the editor offers; the order is the order on the page
enum TEtSlot { ESlotGiven, ESlotFamily, ESlotCompany, ESlotMobile, ESlotHome, ESlotWork, ESlotPhone, ESlotMail, ESlotUrl, ESlotNote, ESlotCount };

// one line of a card
class CEtLine : public CBase
	{
public:
	enum TKind { EPhone, EMail, EUrl, EPlain };
	~CEtLine() { delete iText; }
	TKind iKind;
	TBuf<24> iLabel;
	HBufC* iText;
	};

class CEtBook : public CBase, public MContactViewObserver
	{
public:
	enum { KText = 256, KName = 128 };

	CEtBook(MEtBook& aOwner) : iOwner(aOwner) {}
	~CEtBook()
		{
		if (iView)
			iView->Close(*this);
		iOrder.Close();
		delete iDb;
		}
	// without the list: for a number and a picture now and then
	void OpenQuietL()
		{
		if (!iDb)
			iDb = CContactDatabase::OpenL();
		}
	void OpenL()
		{
		TRAPD(r, iDb = CContactDatabase::OpenL());
		if (r == KErrNotFound || r == KErrPathNotFound)
			iDb = CContactDatabase::CreateL();
		else
			User::LeaveIfError(r);
		iOrder.AppendL(KUidContactFieldGivenName);
		iOrder.AppendL(KUidContactFieldFamilyName);
		iOrder.AppendL(KUidContactFieldCompanyName);
		iView = CContactLocalView::NewL(*this, *iDb, iOrder, (TContactViewPreferences)(EContactsOnly | EUnSortedAtEnd));
		}
	TBool Ready() const { return iReady; }
	TInt CountL() const { return iReady ? iView->CountL() : 0; }
	TContactItemId IdL(TInt aAt) const { return iView->AtL(aAt); }
	// the name in the list; EFalse = the person has none
	TBool NameL(TInt aAt, TDes& aName) const
		{
		const CViewContact& c = iView->ContactAtL(aAt);
		aName.Zero();
		for (TInt i = 0; i < 2 && i < c.FieldCount(); i++)
			Add(aName, c.Field(i));
		if (!aName.Length() && c.FieldCount() > 2)
			Add(aName, c.Field(2));
		return aName.Length() > 0;
		}

	// the card: the name, the company and the lines below it
	void ReadL(TContactItemId aId, TDes& aName, TDes& aCompany, RPointerArray<CEtLine>& aLines)
		{
		aLines.ResetAndDestroy();
		aName.Zero();
		aCompany.Zero();
		CContactItem* const item = iDb->ReadContactLC(aId);
		const CContactItemFieldSet& set = item->CardFields();
		const TInt given = set.Find(KUidContactFieldGivenName), family = set.Find(KUidContactFieldFamilyName), company = set.Find(KUidContactFieldCompanyName);
		if (given != KErrNotFound)
			Add(aName, Text(set[given]));
		if (family != KErrNotFound)
			Add(aName, Text(set[family]));
		if (company != KErrNotFound)
			Add(aCompany, Text(set[company]));
		if (!aName.Length())
			{
			aName.Copy(aCompany.Left(aName.MaxLength()));
			aCompany.Zero();
			}
		// numbers first, then addresses to write to, then the rest
		for (TInt pass = 0; pass < 3; pass++)
			for (TInt i = 0; i < set.Count(); i++)
				{
				const CContactItemField& f = set[i];
				const CContentType& t = f.ContentType();
				const TBool phone = t.ContainsFieldType(KUidContactFieldPhoneNumber) || t.ContainsFieldType(KUidContactFieldFax);
				const TBool mail = t.ContainsFieldType(KUidContactFieldEMail);
				if (pass != (phone ? 0 : mail ? 1 : 2) || f.IsHidden())
					continue;
				if (f.StorageType() == KStorageTypeDateTime)
					{
					if (!t.ContainsFieldType(KUidContactFieldBirthday) && !t.ContainsFieldType(KUidContactFieldAnniversary))
						continue;
					TBuf<64> date;
					f.DateTimeStorage()->Time().FormatL(date, _L("%F%*D %N %Y"));
					AddL(aLines, CEtLine::EPlain, t.ContainsFieldType(KUidContactFieldBirthday) ? _L("Birthday") : _L("Anniversary"), date);
					continue;
					}
				const TPtrC text = Text(f);
				if (!text.Length())
					continue;
				if (phone)
					AddL(aLines, CEtLine::EPhone, PhoneLabel(t), text);
				else if (mail)
					AddL(aLines, CEtLine::EMail, _L("E-mail"), text);
				else if (t.ContainsFieldType(KUidContactFieldUrl))
					AddL(aLines, CEtLine::EUrl, _L("Web"), text);
				else if (t.ContainsFieldType(KUidContactFieldNote))
					AddL(aLines, CEtLine::EPlain, _L("Note"), text);
				else if (IsAddress(t))
					AddressL(aLines, text);
				else if (t.ContainsFieldType(KUidContactFieldJobTitle))
					AddL(aLines, CEtLine::EPlain, _L("Job title"), text);
				}
		CleanupStack::PopAndDestroy(item);
		}

	// the editor's texts; a slot the person has nothing for is empty
	void SlotsL(TContactItemId aId, CDesCArray& aTexts)
		{
		CContactItem* const item = iDb->ReadContactLC(aId);
		const CContactItemFieldSet& set = item->CardFields();
		for (TInt s = 0; s < ESlotCount; s++)
			{
			const TInt at = SlotField(set, (TEtSlot)s);
			aTexts.AppendL(at == KErrNotFound ? TPtrC() : Text(set[at]));
			}
		CleanupStack::PopAndDestroy(item);
		}
	// KNullContactId = a new person; returns the id
	TContactItemId SaveL(TContactItemId aId, const CDesCArray& aTexts)
		{
		if (aId == KNullContactId)
			{
			CContactItem* const item = CContactCard::NewLC();
			PutL(*item, aTexts);
			aId = iDb->AddNewContactL(*item);
			CleanupStack::PopAndDestroy(item);
			return aId;
			}
		CContactItem* const item = iDb->OpenContactL(aId);
		CleanupStack::PushL(item);
		TRAPD(r, PutL(*item, aTexts); iDb->CommitContactL(*item));
		if (r != KErrNone)
			{
			TRAP_IGNORE(iDb->CloseContactL(aId));
			User::Leave(r);
			}
		CleanupStack::PopAndDestroy(item);
		return aId;
		}
	void DeleteL(TContactItemId aId) { iDb->DeleteContactL(aId); }
	// another picture (a small JPEG and the file it is from), or none: no data
	void SetPictureL(TContactItemId aId, const TDesC8& aData, const TDesC& aFile)
		{
		CContactItem* const item = iDb->OpenContactL(aId);
		CleanupStack::PushL(item);
		TRAPD(r, PutPictureL(*item, aData, aFile); iDb->CommitContactL(*item));
		if (r != KErrNone)
			{
			TRAP_IGNORE(iDb->CloseContactL(aId));
			User::Leave(r);
			}
		CleanupStack::PopAndDestroy(item);
		}
	// one of the favourites of the phonebook, or not: the same mark as the stock Phonebook sets, a field with the place in their order
	void SetTopL(TContactItemId aId, TBool aTop)
		{
		CContactItem* const item = iDb->OpenContactL(aId);
		CleanupStack::PushL(item);
		TRAPD(r, PutTopL(*item, aTop); iDb->CommitContactL(*item));
		if (r != KErrNone)
			{
			TRAP_IGNORE(iDb->CloseContactL(aId));
			User::Leave(r);
			}
		CleanupStack::PopAndDestroy(item);
		}
	// the small picture of a person, or NULL, and the file it was made from, which may be gone. The caller owns the data
	HBufC8* PictureL(TContactItemId aId, TDes& aFile, TBool& aTop)
		{
		aTop = EFalse;
		aFile.Zero();
		CContactItem* const item = iDb->ReadContactLC(aId);
		const CContactItemFieldSet& set = item->CardFields();
		HBufC8* data = NULL;
		for (TInt i = 0; i < set.Count(); i++)
			{
			const CContactItemField& f = set[i];
			if (f.ContentType().ContainsFieldType(TUid::Uid(KTopField)))
				aTop = ETrue;
			else if (f.ContentType().ContainsFieldType(TUid::Uid(KFileField)))
				{
				const TPtrC t = Text(f);
				if (t.Length() <= aFile.MaxLength())
					aFile = t;
				}
			else if (!data && f.StorageType() == KStorageTypeStore && f.ContentType().ContainsFieldType(KUidContactFieldPicture) && f.StoreStorage()->Thing() && f.StoreStorage()->Thing()->Length())
				{
				data = f.StoreStorage()->Thing()->AllocL();
				CleanupStack::PushL(data);
				}
			}
		if (data)
			CleanupStack::Pop(data);
		CleanupStack::PopAndDestroy(item);
		return data;
		}
	// the person with this number and the name, or KNullContactId and nothing; the last digits decide
	TContactItemId WhoL(const TDesC& aNumber, TDes& aName)
		{
		TContactItemId who = KNullContactId;
		aName.Zero();
		if (!iDb || aNumber.Length() < 3)
			return who;
		CContactIdArray* const ids = iDb->MatchPhoneNumberL(aNumber, 8);
		CleanupStack::PushL(ids);
		if (ids->Count())
			{
			who = (*ids)[0];
			CContactItem* const item = iDb->ReadContactLC(who);
			const CContactItemFieldSet& set = item->CardFields();
			static const TInt32 part[] = { KUidContactFieldGivenNameValue, KUidContactFieldFamilyNameValue, KUidContactFieldCompanyNameValue };
			for (TInt i = 0; i < 3 && !(i == 2 && aName.Length()); i++)
				{
				const TInt at = set.Find(TUid::Uid(part[i]));
				if (at != KErrNotFound)
					Add(aName, Text(set[at]));
				}
			CleanupStack::PopAndDestroy(item);
			}
		CleanupStack::PopAndDestroy(ids);
		return who;
		}

	// a word of the name begins with what is searched for
	static TBool Matches(const TDesC& aName, const TDesC& aQuery)
		{
		if (!aQuery.Length())
			return ETrue;
		TBool start = ETrue;
		for (TInt i = 0; i + aQuery.Length() <= aName.Length(); i++)
			{
			if (start && aName.Mid(i, aQuery.Length()).CompareF(aQuery) == 0)
				return ETrue;
			start = aName[i] == ' ' || aName[i] == '-';
			}
		return EFalse;
		}
	// a number without the spaces and lines it may be written with
	static void Dialled(const TDesC& aFrom, TDes& aTo)
		{
		aTo.Zero();
		for (TInt i = 0; i < aFrom.Length() && aTo.Length() < aTo.MaxLength(); i++)
			{
			const TText c = aFrom[i];
			if ((c >= '0' && c <= '9') || c == '+' || c == '*' || c == '#' || c == 'p' || c == 'w')
				aTo.Append(c);
			}
		}

	static TPtrC Label(TInt aSlot)
		{
		switch (aSlot)
			{
		case ESlotGiven: return _L("First name");
		case ESlotFamily: return _L("Last name");
		case ESlotCompany: return _L("Company");
		case ESlotMobile: return _L("Mobile");
		case ESlotHome: return _L("Telephone, home");
		case ESlotWork: return _L("Telephone, work");
		case ESlotPhone: return _L("Telephone");
		case ESlotMail: return _L("E-mail");
		case ESlotUrl: return _L("Web");
		default: return _L("Note");
			}
		}

private:
	enum { KTopField = 0x200100E3 };		// KUidContactFieldTopContactValue of the virtual phonebook
	enum { KFileField = 0x101F8841 };		// the stock Phonebook's field for the file (KUidContactFieldCodImageValue of its private header)
	static void PutPictureL(CContactItem& aItem, const TDesC8& aData, const TDesC& aFile)
		{
		for (TInt i = aItem.CardFields().Count() - 1; i >= 0; i--)
			{
			const CContentType& t = aItem.CardFields()[i].ContentType();
			if (t.ContainsFieldType(KUidContactFieldPicture) || t.ContainsFieldType(TUid::Uid(KFileField)))
				aItem.RemoveField(i);
			}
		if (!aData.Length())
			return;
		CContactItemField* const p = CContactItemField::NewLC(KStorageTypeStore, KUidContactFieldPicture);
		p->SetMapping(KUidContactFieldVCardMapPHOTO);
		p->StoreStorage()->SetThingL(aData);
		aItem.AddFieldL(*p);
		CleanupStack::Pop(p);
		CContactItemField* const f = CContactItemField::NewLC(KStorageTypeText, TUid::Uid(KFileField));
		f->SetMapping(KUidContactFieldVCardMapNotRequired);
		f->TextStorage()->SetTextL(aFile);
		aItem.AddFieldL(*f);
		CleanupStack::Pop(f);
		}
	static TInt TopField(const CContactItemFieldSet& aSet)
		{
		for (TInt i = 0; i < aSet.Count(); i++)
			if (aSet[i].ContentType().ContainsFieldType(TUid::Uid(KTopField)))
				return i;
		return KErrNotFound;
		}
	static void PutTopL(CContactItem& aItem, TBool aTop)
		{
		const TInt at = TopField(aItem.CardFields());
		if (!aTop)
			{
			if (at != KErrNotFound)
				aItem.RemoveField(at);
			return;
			}
		if (at != KErrNotFound)
			return;
		CContactItemField* const f = CContactItemField::NewLC(KStorageTypeText, TUid::Uid(KTopField));
		f->SetMapping(KUidContactFieldVCardMapNotRequired);
		f->TextStorage()->SetTextL(_L("9999"));			// behind those the stock Phonebook has put in order
		aItem.AddFieldL(*f);
		CleanupStack::Pop(f);
		}
	void HandleContactViewEvent(const CContactViewBase&, const TContactViewEvent& aEvent)
		{
		if (aEvent.iEventType == TContactViewEvent::EReady)
			{
			iReady = ETrue;
			TInt n = 0;
			TRAP_IGNORE(n = iView->CountL());
			RDebug::Printf("PH: [etesiancontacts] %d contacts", n);
			}
		else if (aEvent.iEventType == TContactViewEvent::EUnavailable)
			iReady = EFalse;
		else if (aEvent.iEventType == TContactViewEvent::ESortError || aEvent.iEventType == TContactViewEvent::EServerError)
			RDebug::Printf("PH: [etesiancontacts] the list: event %d, %d", aEvent.iEventType, aEvent.iInt);
		iOwner.BookChanged();
		}

	static void Add(TDes& aTo, const TDesC& aPart)
		{
		if (!aPart.Length())
			return;
		if (aTo.Length() && aTo.Length() < aTo.MaxLength())
			aTo.Append(' ');
		aTo.Append(aPart.Left(aTo.MaxLength() - aTo.Length()));
		aTo.Trim();
		}
	static TPtrC Text(const CContactItemField& aField)
		{
		return aField.StorageType() == KStorageTypeText && aField.TextStorage() ? aField.TextStorage()->Text() : TPtrC();
		}
	static void AddL(RPointerArray<CEtLine>& aLines, CEtLine::TKind aKind, const TDesC& aLabel, const TDesC& aText)
		{
		CEtLine* const l = new (ELeave) CEtLine;
		CleanupStack::PushL(l);
		l->iKind = aKind;
		l->iLabel = aLabel.Left(l->iLabel.MaxLength());
		l->iText = aText.Left(KText).AllocL();
		// a text of several lines is shown in one
		TPtr p(l->iText->Des());
		for (TInt i = 0; i < p.Length(); i++)
			if (p[i] < ' ' || p[i] == 0x2028 || p[i] == 0x2029)
				p[i] = ' ';
		aLines.AppendL(l);
		CleanupStack::Pop(l);
		}
	// the parts of the address follow each other in the card: one line of them
	static void AddressL(RPointerArray<CEtLine>& aLines, const TDesC& aText)
		{
		CEtLine* const last = aLines.Count() ? aLines[aLines.Count() - 1] : NULL;
		if (!last || last->iLabel != _L("Address"))
			{
			AddL(aLines, CEtLine::EPlain, _L("Address"), aText);
			return;
			}
		HBufC* const both = HBufC::NewL(last->iText->Length() + 2 + aText.Length());
		both->Des().Copy(*last->iText);
		both->Des().Append(_L(", "));
		both->Des().Append(aText);
		delete last->iText;
		last->iText = both;
		}
	static TBool IsAddress(const CContentType& aT)
		{
		return aT.ContainsFieldType(KUidContactFieldAddress) || aT.ContainsFieldType(KUidContactFieldPostOffice) || aT.ContainsFieldType(KUidContactFieldExtendedAddress) ||
			aT.ContainsFieldType(KUidContactFieldLocality) || aT.ContainsFieldType(KUidContactFieldRegion) || aT.ContainsFieldType(KUidContactFieldPostcode) ||
			aT.ContainsFieldType(KUidContactFieldCountry);
		}
	static TPtrC PhoneLabel(const CContentType& aT)
		{
		if (aT.ContainsFieldType(KUidContactFieldFax) || aT.ContainsFieldType(KUidContactFieldVCardMapFAX))
			return _L("Fax");
		if (aT.ContainsFieldType(KUidContactFieldVCardMapPAGER))
			return _L("Pager");
		const TBool home = aT.ContainsFieldType(KUidContactFieldVCardMapHOME), work = aT.ContainsFieldType(KUidContactFieldVCardMapWORK);
		if (aT.ContainsFieldType(KUidContactFieldVCardMapCELL))
			return home ? _L("Mobile, home") : work ? _L("Mobile, work") : _L("Mobile");
		return home ? _L("Telephone, home") : work ? _L("Telephone, work") : _L("Telephone");
		}

	static TFieldType SlotType(TEtSlot aSlot)
		{
		switch (aSlot)
			{
		case ESlotGiven: return KUidContactFieldGivenName;
		case ESlotFamily: return KUidContactFieldFamilyName;
		case ESlotCompany: return KUidContactFieldCompanyName;
		case ESlotMail: return KUidContactFieldEMail;
		case ESlotUrl: return KUidContactFieldUrl;
		case ESlotNote: return KUidContactFieldNote;
		default: return KUidContactFieldPhoneNumber;
			}
		}
	static TUid SlotMapping(TEtSlot aSlot)
		{
		switch (aSlot)
			{
		case ESlotGiven: case ESlotFamily: return KUidContactFieldVCardMapUnusedN;
		case ESlotCompany: return KUidContactFieldVCardMapORG;
		case ESlotMail: return KUidContactFieldVCardMapEMAILINTERNET;
		case ESlotUrl: return KUidContactFieldVCardMapURL;
		case ESlotNote: return KUidContactFieldVCardMapNOTE;
		default: return KUidContactFieldVCardMapTEL;
			}
		}
	// the field a slot stands for: the first one of its kind. Every other field of the person stays as it is
	static TInt SlotField(const CContactItemFieldSet& aSet, TEtSlot aSlot)
		{
		const TFieldType type = SlotType(aSlot);
		for (TInt i = 0; i < aSet.Count(); i++)
			{
			const CContentType& t = aSet[i].ContentType();
			if (aSet[i].StorageType() != KStorageTypeText || !t.ContainsFieldType(type))
				continue;
			if (type != KUidContactFieldPhoneNumber)
				return i;
			const TBool cell = t.ContainsFieldType(KUidContactFieldVCardMapCELL), home = t.ContainsFieldType(KUidContactFieldVCardMapHOME),
				work = t.ContainsFieldType(KUidContactFieldVCardMapWORK);
			const TBool other = t.ContainsFieldType(KUidContactFieldVCardMapFAX) || t.ContainsFieldType(KUidContactFieldFax) || t.ContainsFieldType(KUidContactFieldVCardMapPAGER);
			if (other)
				continue;
			if ((aSlot == ESlotMobile && cell) || (aSlot == ESlotHome && home && !cell) || (aSlot == ESlotWork && work && !cell) || (aSlot == ESlotPhone && !cell && !home && !work))
				return i;
			}
		return KErrNotFound;
		}
	static void PutL(CContactItem& aItem, const CDesCArray& aTexts)
		{
		for (TInt s = 0; s < ESlotCount; s++)
			{
			const TEtSlot slot = (TEtSlot)s;
			const TPtrC text(aTexts[s]);
			CContactItemFieldSet& set = aItem.CardFields();
			const TInt at = SlotField(set, slot);
			if (at != KErrNotFound)
				{
				if (!text.Length() && slot > ESlotCompany)
					aItem.RemoveField(at);
				else if (Text(set[at]) != text)
					set[at].TextStorage()->SetTextL(text);
				continue;
				}
			if (!text.Length())
				continue;
			CContactItemField* const f = CContactItemField::NewLC(KStorageTypeText, SlotType(slot));
			f->SetMapping(SlotMapping(slot));
			if (slot == ESlotMobile)
				f->AddFieldTypeL(KUidContactFieldVCardMapCELL);
			else if (slot == ESlotHome)
				f->AddFieldTypeL(KUidContactFieldVCardMapHOME);
			else if (slot == ESlotWork)
				f->AddFieldTypeL(KUidContactFieldVCardMapWORK);
			f->TextStorage()->SetTextL(text);
			aItem.AddFieldL(*f);
			CleanupStack::Pop(f);
			}
		}

	MEtBook& iOwner;
	CContactDatabase* iDb;
	CContactLocalView* iView;
	RContactViewSortOrder iOrder;
	TBool iReady;
	};

#endif
