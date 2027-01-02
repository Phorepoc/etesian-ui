// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// ettell.h -- opens another Etesian program with a text for it (CEtView::AskedL there), whether it runs already or not; and asks home to take this one out.
#ifndef ETTELL_H
#define ETTELL_H

#include <apacmdln.h>
#include <apgcli.h>
#include <apgtask.h>
#include <w32std.h>

class TEtTell
	{
public:
	enum { KHome = 0xE7016B50 };
	// this program's first page is left: home slides the window out and ends the program. EFalse: there is no home, end at once
	static TBool Leave(RWsSession& aWs, TInt aGroup)
		{
		const TUid home = { (TInt)KHome };
		TApaTaskList all(aWs);
		TApaTask task(all.FindApp(home));
		TBuf8<24> text;
		text.Format(_L8("leave %d"), aGroup);
		return task.Exists() && task.SendMessage(home, text) == KErrNone;
		}
	static void OpenL(RWsSession& aWs, TUid aProgram, const TDesC8& aText)
		{
		TApaTaskList all(aWs);
		TApaTask task(all.FindApp(aProgram));
		if (task.Exists())
			{
			User::LeaveIfError(task.SendMessage(aProgram, aText));
			task.BringToForeground();
			return;
			}
		RApaLsSession ls;
		User::LeaveIfError(ls.Connect());
		CleanupClosePushL(ls);
		TApaAppInfo info;
		User::LeaveIfError(ls.GetAppInfo(info, aProgram));
		CApaCommandLine* const cmd = CApaCommandLine::NewLC();
		cmd->SetExecutableNameL(info.iFullName);
		cmd->SetCommandL(EApaCommandRun);
		cmd->SetTailEndL(aText);
		User::LeaveIfError(ls.StartApp(*cmd));
		CleanupStack::PopAndDestroy(2, &ls);
		}
	};

#endif
