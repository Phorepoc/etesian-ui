// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etesianbootend.cpp -- the sound of the Etesian start-up animation. The shell description names this program (bootend=, core's
// os/src/phedevmenu/pheshells.h): the start-up animation runs it when the system is up, and begins its end when this program rendezvouses,
// which it does as the sound starts. The sound has the volume of the active profile's ringing tone; a silent profile has none, then the
// animation's end comes at once. The sound is made by tools/startup.py.
#include <e32base.h>
#include <e32debug.h>
#include <centralrepository.h>
#include <mdaaudiosampleplayer.h>
#include <ProfileEngineSDKCRKeys.h>

_LIT(KSound, "?:\\resource\\etesian\\ui\\startup.wav");
const TInt KRingingTypeSilent = 4;							// ProfileEngineSDKCRKeys.h, KProEngActiveRingingType
const TInt KRingingVolumes = 10;							// 1 .. 10
const TInt KLongest = 8000000;								// the sound has 4.2 s; a device without sound may never answer

class CEtBootEnd : public CTimer, public MMdaAudioPlayerCallback
	{
public:
	CEtBootEnd() : CTimer(EPriorityStandard) { CActiveScheduler::Add(this); }
	~CEtBootEnd() { Cancel(); delete iPlayer; }
	void StartL(TInt aVolume)
		{
		ConstructL();
		iVolume = aVolume;
		TFileName name(KSound);
		name[0] = RProcess().FileName()[0];					// the drive of the package
		iPlayer = CMdaAudioPlayerUtility::NewFilePlayerL(name, *this);
		After(KLongest);
		}
private:
	void MapcInitComplete(TInt aError, const TTimeIntervalMicroSeconds&)
		{
		if (aError)
			{ RDebug::Printf("PH: [etesianbootend] the sound: %d", aError); CActiveScheduler::Stop(); return; }
		iPlayer->SetVolume(iPlayer->MaxVolume() * iVolume / KRingingVolumes);
		iPlayer->Play();
		RProcess::Rendezvous(KErrNone);
		}
	void MapcPlayComplete(TInt) { CActiveScheduler::Stop(); }
	void RunL() { CActiveScheduler::Stop(); }

	CMdaAudioPlayerUtility* iPlayer;
	TInt iVolume;
	};

static void MainL()
	{
	CRepository* profile = CRepository::NewLC(KCRUidProfileEngine);
	TInt type = 0, volume = KRingingVolumes / 2;
	profile->Get(KProEngActiveRingingType, type);
	profile->Get(KProEngActiveRingingVolume, volume);
	CleanupStack::PopAndDestroy(profile);
	if (type == KRingingTypeSilent || volume <= 0)
		return;
	CActiveScheduler* scheduler = new (ELeave) CActiveScheduler;
	CleanupStack::PushL(scheduler);
	CActiveScheduler::Install(scheduler);
	CEtBootEnd* end = new (ELeave) CEtBootEnd;
	CleanupStack::PushL(end);
	end->StartL(Min(volume, KRingingVolumes));
	CActiveScheduler::Start();
	CleanupStack::PopAndDestroy(2);
	}

GLDEF_C TInt E32Main()
	{
	CTrapCleanup* cleanup = CTrapCleanup::New();
	TRAPD(e, MainL());
	delete cleanup;
	return e;										// the end of the process answers the rendezvous as well
	}
