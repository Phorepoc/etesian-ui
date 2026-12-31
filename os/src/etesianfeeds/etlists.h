// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etlists.h -- lists of feeds as files (OPML), the way readers hand them to one another: finds those that lie where downloads and received files do, and writes one.
// Reading one is EtFeed::TParser::List().
#ifndef ETLISTS_H
#define ETLISTS_H

#include <e32base.h>
#include <apparc.h>
#include <f32file.h>
#include <s32file.h>
#include <utf.h>
#include "etstories.h"

class CEtLists : public CBase
	{
public:
	~CEtLists() { iFiles.ResetAndDestroy(); }
	TInt Count() const { return iFiles.Count(); }
	const TDesC& File(TInt aI) const { return *iFiles[aI]; }			// with its folder

	void FindL(RFs& aFs)
		{
		static const TText* const KFolders[] = { _S("E:\\Downloads\\"), _S("E:\\Others\\"), _S("E:\\"), _S("C:\\data\\Downloads\\"), _S("C:\\data\\Others\\"), _S("C:\\data\\") };
		iFiles.ResetAndDestroy();
		for (TUint k = 0; k < sizeof(KFolders) / sizeof(KFolders[0]); k++)
			{
			const TPtrC folder(KFolders[k]);
			TBuf<40> which(folder);
			which.Append(_L("*.opml"));
			CDir* list = NULL;
			if (aFs.GetDir(which, KEntryAttNormal, ESortByName, list) != KErrNone)
				continue;			// no card, no such folder
			CleanupStack::PushL(list);
			for (TInt i = 0; i < list->Count(); i++)
				{
				const TDesC& name = (*list)[i].iName;
				HBufC* const file = HBufC::NewLC(folder.Length() + name.Length());
				file->Des().Append(folder);
				file->Des().Append(name);
				iFiles.AppendL(file);
				CleanupStack::Pop(file);
				}
			CleanupStack::PopAndDestroy(list);
			}
		}

	// the feeds of aStories as a file among the downloads; aFile: its name
	static void WriteL(RFs& aFs, const CEtStories& aStories, TFileName& aFile)
		{
		TDriveInfo card;
		const TBool there = aFs.Drive(card, EDriveE) == KErrNone && card.iType != EMediaNotPresent;
		aFile = there ? _L("E:\\Downloads\\Feeds.opml") : _L("C:\\data\\Downloads\\Feeds.opml");
		const TInt r = aFs.MkDirAll(aFile);
		if (r != KErrNone && r != KErrAlreadyExists)
			User::Leave(r);
		User::LeaveIfError(CApaApplication::GenerateFileName(aFs, aFile));			// what is there already stays
		RFileWriteStream out;
		User::LeaveIfError(out.Create(aFs, aFile, EFileWrite));
		CleanupClosePushL(out);
		out.WriteL(_L8("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<opml version=\"2.0\">\n<head><title>Etesian Feeds</title></head>\n<body>\n"));
		for (TInt i = 0; i < aStories.Feeds(); i++)
			{
			const CEtFeed& f = aStories.Feed(i);
			HBufC8* const title = CnvUtfConverter::ConvertFromUnicodeToUtf8L(f.iTitle);
			CleanupStack::PushL(title);
			out.WriteL(_L8("<outline type=\"rss\" text=\""));
			QuotedL(out, *title);
			out.WriteL(_L8("\" xmlUrl=\""));
			QuotedL(out, *f.iUrl);
			out.WriteL(_L8("\"/>\n"));
			CleanupStack::PopAndDestroy(title);
			}
		out.WriteL(_L8("</body>\n</opml>\n"));
		out.CommitL();
		CleanupStack::PopAndDestroy(&out);
		}

private:
	static void QuotedL(RWriteStream& aOut, const TDesC8& aText)
		{
		for (TInt i = 0; i < aText.Length(); i++)
			switch (aText[i])
				{
			case '&':
				aOut.WriteL(_L8("&amp;"));
				break;
			case '<':
				aOut.WriteL(_L8("&lt;"));
				break;
			case '>':
				aOut.WriteL(_L8("&gt;"));
				break;
			case '"':
				aOut.WriteL(_L8("&quot;"));
				break;
			default:
				aOut.WriteUint8L(aText[i]);
				break;
				}
		}

	RPointerArray<HBufC> iFiles;
	};

#endif
