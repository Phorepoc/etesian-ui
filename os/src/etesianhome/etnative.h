// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etnative.h -- a program of the shell in the display's own size
#ifndef ETNATIVE_H
#define ETNATIVE_H

#include <w32std.h>

// The largest screen mode with the rotation of the current one. Where the display is larger than the screen that the applications' layouts exist for, the
// window server shows the applications enlarged and has modes of the display's own size as well: the shell draws in those, every icon and letter at the
// display's resolution. With one size only it is the current mode.
static TInt NativeMode(CWsScreenDevice& aDev)
	{
	const TInt cur = aDev.CurrentScreenMode();
	TPixelsAndRotation now;
	aDev.GetScreenModeSizeAndRotation(cur, now);
	TInt best = cur, area = now.iPixelSize.iWidth * now.iPixelSize.iHeight;
	const TInt n = aDev.NumScreenModes();
	for (TInt i = 0; i < n; i++)
		{
		TPixelsAndRotation m;
		aDev.GetScreenModeSizeAndRotation(i, m);
		if (m.iRotation == now.iRotation && m.iPixelSize.iWidth * m.iPixelSize.iHeight > area)
			{
			best = i;
			area = m.iPixelSize.iWidth * m.iPixelSize.iHeight;
			}
		}
	return best;
	}

static void UseNativeMode(CWsScreenDevice& aDev)
	{
	const TInt was = aDev.CurrentScreenMode(), mode = NativeMode(aDev);
	aDev.SetAppScreenMode(mode);
	// for the whole system, and only with this right: the home screen has it and sets it for the other programs of the shell
	if (mode != was && RProcess().HasCapability(ECapabilityWriteDeviceData))
		aDev.SetScreenModeEnforcement(ESizeEnforcementNone);
	const TSize s = aDev.SizeInPixels();
	RDebug::Printf("PH: [etesian] screen mode %d: %dx%d", mode, s.iWidth, s.iHeight);
	}

#endif
