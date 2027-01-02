// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etsounds.h -- the sounds of the home screen: edit mode begins, an application is closed, all are closed, a volume key at the top of the
// scale. They are part of the package
// (tools/uisounds.py). A profile without keypad tones has none of them, nor has the silent profile. A player exists only while it plays.
#ifndef ETSOUNDS_H
#define ETSOUNDS_H

#include <centralrepository.h>
#include <mdaaudiosampleplayer.h>
#include <ProfileEngineSDKCRKeys.h>

class CEtSounds : public CActive, public MMdaAudioPlayerCallback
	{
public:
	enum TSound { EEdit, EClose, ECloseAll, EVolumeMax };
	CEtSounds() : CActive(EPriorityLow) { CActiveScheduler::Add(this); }
	~CEtSounds() { Cancel(); delete iPlayer; }
	void Play(TSound aSound)
		{
		TInt type = 0, volume = 0;
		CRepository* profile = NULL;
		TRAPD(e, profile = CRepository::NewL(KCRUidProfileEngine));
		if (e == KErrNone)
			{
			profile->Get(KProEngActiveRingingType, type);
			profile->Get(KProEngActiveKeypadVolume, volume);
			}
		delete profile;
		if (type == KSilent || volume <= 0)
			return;
		Cancel();
		delete iPlayer;
		iPlayer = NULL;
		iVolume = Min(volume, KVolumes);
		TFileName name(_L("?:\\resource\\etesian\\ui\\sounds\\"));
		name[0] = RProcess().FileName()[0];					// the drive of the package
		name.Append(aSound == EEdit ? _L("popup.wav") : aSound == EClose ? _L("close.wav") : aSound == ECloseAll ? _L("close_multiple.wav") : _L("volume_max.wav"));
		TRAP(e, iPlayer = CMdaAudioPlayerUtility::NewFilePlayerL(name, *this, EMdaPriorityMin, EMdaPriorityPreferenceNone));
		}
private:
	void MapcInitComplete(TInt aError, const TTimeIntervalMicroSeconds&)
		{
		if (aError)
			{ RDebug::Printf("PH: [etesianhome] sound: %d", aError); Done(); return; }
		iPlayer->SetVolume(iPlayer->MaxVolume() * iVolume / KVolumes);
		iPlayer->Play();
		}
	void MapcPlayComplete(TInt aError)
		{
		RDebug::Printf("PH: [etesianhome] sound played: %d", aError);
		Done();
		}
	// the player calls us here, so it goes a moment later
	void Done()
		{
		if (IsActive())
			return;
		TRequestStatus* s = &iStatus;
		iStatus = KRequestPending;
		SetActive();
		User::RequestComplete(s, KErrNone);
		}
	void RunL() { delete iPlayer; iPlayer = NULL; }
	void DoCancel() {}

	static const TInt KSilent = 4;							// EProfileRingingTypeSilent
	static const TInt KVolumes = 3;							// EProfileKeypadVolumeLevel3
	CMdaAudioPlayerUtility* iPlayer = NULL;
	TInt iVolume = 0;
	};

#endif
