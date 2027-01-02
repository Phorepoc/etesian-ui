// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// ettell.h -- opens another Etesian program with a text for it (CEtView::AskedL there), whether it runs already or not.
#ifndef ETTELL_H
#define ETTELL_H

#include <apacmdln.h>
#include <apgcli.h>
#include <apgtask.h>
#include <w32std.h>

class TEtTell
	{
public:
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
