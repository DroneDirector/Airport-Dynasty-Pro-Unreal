// The game's code module: Airport Dynasty Pro, PC version. On start it opens the problem log.
#include "Modules/ModuleManager.h"
#include "ProblemLog.h"
#include "PerfLog.h"
#include "HAL/PlatformMisc.h"
#include "Misc/Paths.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CoreDelegates.h"
#include "ADPLog.h"

#pragma region Module

class FAirportDynastyProModule : public FDefaultGameModuleImpl
{
	TUniquePtr<FProblemLog> Problems;

	virtual void StartupModule() override
	{
		Problems = MakeUnique<FProblemLog>();
		if (GLog) GLog->AddOutputDevice(Problems.Get());
		ADPPerfLog::Start();      // very slow frames and their cause: Saved/Logs/ADP-Perf.log
		// (owner 11-29, to-do 393: hair jumped about on walking people. A MetaHuman groom is bent by the face's skin, not
		//  moved as a whole, so the engine wrote no motion for its cards and meshes; the frame generation then took the hair
		//  for standing still while the head walked on, and every in-between frame left it behind. The engine's own switch
		//  makes every groom write its motion; it is read when a groom is made, so it is set before any person exists)
		auto HairMotion = [](bool bSay) { IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(TEXT("r.HairStrands.ForceVelocityOutput")); if (V) V->Set(1, ECVF_SetByCode);
			if (bSay) { if (V) ADP_LOG(TEXT("Hair: grooms write their motion (r.HairStrands.ForceVelocityOutput %d)"), V->GetInt()); else ADP_WARN(TEXT("Hair: r.HairStrands.ForceVelocityOutput not found - hair may jump with frame generation")); } };
		HairMotion(false);
		FCoreDelegates::OnPostEngineInit.AddLambda([HairMotion] { HairMotion(true); });
#if !WITH_EDITOR
		// where the game is installed, remembered for the installer (owner, 2026-11-14: a new installer downloaded outside
		// the game must always find this copy and install over it): HKCU\Software\DroneDirector\AirportDynastyPro\InstallDir
		FPlatformMisc::SetStoredValue(TEXT("DroneDirector"), TEXT("AirportDynastyPro"), TEXT("InstallDir"), FPaths::ConvertRelativePathToFull(FPaths::RootDir()));
#endif
	}
	virtual void ShutdownModule() override
	{
		ADPPerfLog::Stop();
		if (GLog && Problems) GLog->RemoveOutputDevice(Problems.Get());
		Problems.Reset();
	}
};

IMPLEMENT_PRIMARY_GAME_MODULE(FAirportDynastyProModule, AirportDynastyPro, "AirportDynastyPro");

#pragma endregion
