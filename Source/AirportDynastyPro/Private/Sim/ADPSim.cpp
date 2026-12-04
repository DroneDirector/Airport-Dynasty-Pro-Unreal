// The simulation core - see Sim/ADPSim.h.
#include "Sim/ADPSim.h"
#include "ADPLog.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "HAL/PlatformTime.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "JsonObjectConverter.h"
#include "Sim/ADPWorldData.h"
#include "Sim/ADPFlightsModule.h"
#include "Sim/ADPWeather.h"
#include "Sim/ADPEconomy.h"
#include "Sim/ADPStaff.h"
#include "Sim/ADPRivals.h"
#include "Sim/ADPEvents.h"
#include "Containers/Ticker.h"
#include "Async/Async.h"
#include "PerfLog.h"
#include "Site.h"

// -SimSelfTest: a test module (every 60 s, 2 days of catch-up), the career "closed" 3 days ago - checks the catch-up
// stops at the module's limit, runs in steps without stalling, then goes live; logs the counts and closes the game
namespace
{
	struct FSelfTest : public IADPSimModule
	{
		int64 Steps = 0, Live = 0; FDateTime First, Last; double WorstMs = 0.0;
		virtual FName Name() const override { return TEXT("SelfTest"); }
		virtual double Interval() const override { return 60.0; }
		virtual FTimespan MaxCatchUp() const override { return FTimespan::FromDays(2.0); }
		virtual void Advance(UADPSim&, const FDateTime& From, const FDateTime& To, bool bCatchUp) override
		{ if (!Steps) First = From; ++Steps; if (!bCatchUp) ++Live; Last = To; }
	};
	TSharedPtr<FSelfTest> GSelfTest; double GSelfLiveAt = 0.0, GSelfWorst = 0.0;
}

UADPSim* UADPSim::Get(const UObject* WorldContext)
{
	const UWorld* W = WorldContext ? WorldContext->GetWorld() : nullptr;
	UGameInstance* GI = W ? W->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UADPSim>() : nullptr;
}

void UADPSim::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	ClockBaseSim = ClockBaseReal = FDateTime::UtcNow();
	ADP_LOG(TEXT("Sim: the simulation core is up (real clock, speed %.1f)"), SpeedFactor);
	// -ShotHour=H (photo shoots, cinematic test): the game clock itself at H site time before the world loads, so the sun, the
	// sky light's first capture, the lamps and everything else reading Now() agree (owner 12-04: shoots never use the PC's
	// clock - an 18:59 run gave night pictures: the sky light was captured in the dark). -PhotoTour holds it still.
	{
		float H = -1.f;
		if (FParse::Value(FCommandLine::Get(), TEXT("ShotHour="), H) && H >= 0.f)
		{
			H = FMath::Clamp(H, 0.f, 23.99f);
			const FDateTime U = FDateTime::UtcNow();
			SetClock(U.GetDate() + FTimespan::FromHours(H - ADPSite::UtcOffsetHours(U)));
			if (FParse::Param(FCommandLine::Get(), TEXT("PhotoTour"))) SetSpeed(0.0);
			const FDateTime L = Now() + FTimespan::FromHours(ADPSite::UtcOffsetHours(Now()));
			ADP_LOG(TEXT("Sim: clock set for the shot (-ShotHour=%.2f): %s site time%s"), H, *L.ToString(TEXT("%Y-%m-%d %H:%M")), SpeedFactor == 0.0 ? TEXT(", held still") : TEXT(""));
		}
	}
	ADPWorldData::Load();   // (the airports and aircraft types, on a background thread)
	ADPWeather::Start();    // (the real world's weather, every 15 minutes)
	CareerSelfTest();
	if (FParse::Param(FCommandLine::Get(), TEXT("SimFlyTest")))
	{
		// a small airline flying two routes from Vagar, the career "closed" 2 days ago: the catch-up flies those 2 days
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([this](float) -> bool
		{
			static TSharedPtr<FADPFlightsModule> M; static TSharedPtr<FADPEconomyModule> Eco; static TSharedPtr<FADPStaffModule> Staff; static TSharedPtr<FADPRivalsModule> Riv; static TSharedPtr<FADPEventsModule> Ev; static FString TestJob; static bool bTookJob = false; static double Live = 0.0;
			if (!ADPWorldData::IsReady()) return true;
			if (!M)
			{
				FADPAirline Me; Me.Id = TEXT("me"); Me.Name = TEXT("Test Air"); Me.Icao = TEXT("OY"); Me.Hub = TEXT("EKVG"); Me.bPlayer = true; Me.Balance = 5000000.0; World.Airlines.Add(Me);
				// cabin crew: 8 hired from the pool at the base (each A320 needs 4)
				{ FRandomStream Rs(9); for (int32 k = 0; k < 8; ++k) { FADPPerson Fa = ADPStaff::MakePerson(TEXT("fa"), ADPStaff::CountryOf(World, TEXT("me")), Rs); World.People.Add(Fa); ADPStaff::Hire(World, Fa.Id, TEXT("me"), TEXT("EKVG"), Now() - FTimespan::FromDays(25.0)); World.People.Last().Salary *= 0.7; } }
				World.ConductLevel = 3;
				const TCHAR* Regs[] = {TEXT("OY-RCA"), TEXT("OY-RCB")};
				const TArray<TArray<FString>> Stops = {{TEXT("EKVG"), TEXT("EKCH")}, {TEXT("EKVG"), TEXT("BIKF"), TEXT("EGLL"), TEXT("BIKF")}};
				for (int32 i = 0; i < 2; ++i)
				{
					FADPPerson P; P.Id = FString::Printf(TEXT("pilot%d"), i); P.Name = FString::Printf(TEXT("Captain %d"), i); P.Role = TEXT("captain"); P.AirlineId = TEXT("me"); P.Salary = 2900.0; P.Types.Add(TEXT("A320")); World.People.Add(P);
					FADPRoute R; R.Id = FString::Printf(TEXT("r%d"), i); R.AirlineId = TEXT("me"); R.Stops = Stops[i]; R.TypeId = TEXT("A320"); R.PilotId = P.Id; World.Routes.Add(R);
					FADPAircraft A; A.Reg = Regs[i]; A.TypeId = TEXT("A320"); A.Ownership = i == 0 ? TEXT("owned") : TEXT("leased"); A.AirlineId = TEXT("me"); A.Base = A.Location = TEXT("EKVG"); A.RouteId = R.Id; World.Aircraft.Add(A);
				}
				M = MakeShared<FADPFlightsModule>(); Register(M.ToSharedRef());
				Eco = MakeShared<FADPEconomyModule>(); Register(Eco.ToSharedRef());
				Staff = MakeShared<FADPStaffModule>(); Register(Staff.ToSharedRef());
				Riv = MakeShared<FADPRivalsModule>(); Register(Riv.ToSharedRef());
				Riv->Found(World, 12, Now() - FTimespan::FromDays(25.0));
				Ev = MakeShared<FADPEventsModule>(); Register(Ev.ToSharedRef());
				{
					// a job taken by OY-RCA, a festival, a strike and ash somewhere in the world
					const FDateTime T0 = Now() - FTimespan::FromDays(25.0);
					for (int32 k = 0; k < 6 && TestJob.IsEmpty(); ++k) { TestJob = Ev->PostJob(World, T0); if (FADPJob* J = World.Jobs.FindByPredicate([&](const FADPJob& X) { return X.Id == TestJob; })) { J->Pax = FMath::Min(J->Pax, 100); J->Expires = J->Deadline = Now() + FTimespan::FromDays(5.0); } }
					bTookJob = ADPEvents::TakeJob(World, TestJob, TEXT("OY-RCA"), T0);
					Ev->StartEvent(World, TEXT("festival"), T0); Ev->StartEvent(World, TEXT("strike"), T0); Ev->StartEvent(World, TEXT("volcano"), T0);
				}
				// one of my routes on an AI airline's pair, to see it fight
				for (const FADPRoute& R : World.Routes) if (R.AirlineId == TEXT("ai0")) { FADPRoute Mine = R; Mine.Id = TEXT("r-fight"); Mine.AirlineId = TEXT("me"); Mine.PilotId = TEXT("pilot1"); World.Routes.Add(Mine); break; }
				ADPStaff::StartTypeRating(World, TEXT("pilot0"), TEXT("A321"), Now() - FTimespan::FromDays(20.0));
				ADPEconomy::TakeLoan(World, TEXT("me"), 20000000.0, 0.065, 60, Now() - FTimespan::FromDays(25.0));
				Start(Now() - FTimespan::FromDays(25.0));   // (25 days: paydays and the 1st of the month fall in them)
				return true;
			}
			if (bCatchingUp) return true;
			if (Live == 0.0) { Live = FPlatformTime::Seconds(); return true; }
			if (FPlatformTime::Seconds() - Live < 20.0) return true;   // (a little live flying too)
			ADP_LOG(TEXT("SimFlyTest: 2 days flown - %lld departures, %lld landings, %lld delayed 15+ min, %lld pilot rests, %d in the air now, %d notices"),
				M->Departures, M->Landings, M->Delayed, M->Rests, World.Flights.Num(), World.Notices.Num());
			for (const FADPAircraft& A : World.Aircraft) ADP_LOG(TEXT("SimFlyTest: %s at %s, %s, %.1f h, %d cycles"), *A.Reg, *A.Location, *A.Status, A.HoursMin / 60.0, A.Cycles);
			for (const FADPFlight& F : World.Flights) ADP_LOG(TEXT("SimFlyTest: in the air %s %s-%s: %s, %.0f ft, %.0f kt, at %.2f %.2f, heading %.0f"), *F.Reg, *F.From, *F.To, *F.Phase, F.AltFt, F.GsKt, F.Lat, F.Lon, F.HeadingDeg);
			for (const TCHAR* Ap : {TEXT("EKVG"), TEXT("BIKF"), TEXT("EGLL"), TEXT("EKCH")}) if (const FADPAirportInfo* I = ADPWorldData::Airport(Ap))
			{ const FADPWx X = ADPWeather::At(Ap, I->Lat, I->Lon, Now()); ADP_LOG(TEXT("SimFlyTest: weather %s %s: wind %03.0f/%.0f kt gust %.0f, vis %.0f m, ceiling %.0f ft, %.0f C%s%s - %s"), Ap, X.bLive ? TEXT("LIVE") : TEXT("climate"), X.WindDir, X.WindKt, X.GustKt, X.VisM, X.CeilingFt, X.TempC, X.bSnow ? TEXT(" snow") : TEXT(""), X.bStorm ? TEXT(" storm") : TEXT(""), *X.Raw); }
			ADP_LOG(TEXT("SimFlyTest: %d live reports; weather waits %lld, de-icings %lld, holds %lld, diversions %lld, failures %lld, curfew waits %lld"), ADPWeather::NumReports(), M->WxWaits, M->DeIcings, M->Holds, M->Diversions, M->Failures, M->Curfews); ADP_LOG(TEXT("SimFlyTest: passengers %lld on %lld departures, average load %.0f%%, ticket and cargo money $%.0f"), M->PaxCarried, M->Departures, M->Departures ? M->LoadSum / M->Departures * 100.0 : 0.0, M->RevenueSum); for (const FADPFlight& F : World.Flights) ADP_LOG(TEXT("SimFlyTest: on board %s %s-%s: %d economy, %d business, %d first, %.0f kg cargo, %.0f%% full, $%.0f"), *F.Reg, *F.From, *F.To, F.Pax, F.PaxJ, F.PaxF, F.CargoKg, F.LoadFactor * 100.0, F.Revenue); for (const FADPNotice& N : World.Notices) if (N.Priority >= 1 || N.Kind == TEXT("company")) ADP_LOG(TEXT("SimFlyTest: notice [%s] %s - %s"), *N.Kind, *N.Title, *N.Text.Replace(TEXT("\n"), TEXT(" | ")));
			{
				// buying, leasing, selling, a used one, a campaign - each booked
				const FString B1 = ADPEconomy::BuyAircraft(World, TEXT("me"), TEXT("AT76"), false, TEXT("EKVG"), Now());
				const FString B2 = ADPEconomy::BuyAircraft(World, TEXT("me"), TEXT("A321"), true, TEXT("EKVG"), Now());
				const FString B3 = ADPEconomy::BuyUsed(World, TEXT("me"), 0, TEXT("EKVG"), Now());
				const bool bSold = ADPEconomy::SellAircraft(World, B1, Now());
				ADPEconomy::StartCampaign(World, TEXT("me"), FString(), 2, Now());
				ADP_LOG(TEXT("SimFlyTest: deals - bought %s, leased %s, used %s, sold the first %d; fuel index %.2f, parts %.2f, %d market news, %d used offers"), *B1, *B2, *B3, bSold, World.FuelIndex, World.PartsIndex, Eco->MarketNews, World.UsedMarket.Num());
			}
			{
				TMap<FString, double> ByKind; for (const FADPTxn& T : World.Ledger) ByKind.FindOrAdd(T.Kind) += T.Amount;
				FString Lines; for (const auto& K : ByKind) Lines += FString::Printf(TEXT("%s %.0f, "), *K.Key, K.Value);
				ADP_LOG(TEXT("SimFlyTest: money - %s%d paydays, %d month ends, balance $%.0f (from $5,000,000 + a $20M loan), %d ledger lines"), *Lines, Eco->Paydays, Eco->MonthEnds, World.Airlines[0].Balance, World.Ledger.Num());
			}
			{
				int32 Pool = 0, Mine = 0, Sick = 0; for (const FADPPerson& P : World.People) { if (P.AirlineId.IsEmpty()) ++Pool; else { ++Mine; if (P.Status == TEXT("sick")) ++Sick; } }
				const FADPPerson* Some = World.People.FindByPredicate([](const FADPPerson& P) { return P.AirlineId == TEXT("me") && P.Role == TEXT("fa"); });
				ADP_LOG(TEXT("SimFlyTest: staff - %d employed (%d sick now), %d in the hiring pool, %d sick spells, %d quit, crew waits %lld, ratings %d, strikes %d, conduct reports %d, court cases %d; e.g. %s, %s, %d, $%.0f a week, mood %.0f"),
					Mine, Sick, Pool, Staff->SickDays, Staff->Quits, M->CrewWaits, Staff->Ratings, Staff->Strikes, Staff->Reports, Staff->Trials, Some ? *Some->Name : TEXT("-"), Some ? *Some->Role : TEXT("-"), Some ? Some->Age : 0, Some ? Some->Salary : 0.0, Some ? Some->Mood : 0.0);
			}
			{
				int32 Ai = 0, AiFleet = 0, AiRoutes = 0; for (const FADPAirline& A : World.Airlines) if (!A.bPlayer && !A.Id.StartsWith(TEXT("gone:"))) ++Ai;
				for (const FADPAircraft& C : World.Aircraft) if (C.AirlineId.StartsWith(TEXT("ai"))) ++AiFleet;
				for (const FADPRoute& R : World.Routes) if (R.AirlineId.StartsWith(TEXT("ai"))) ++AiRoutes;
				ADP_LOG(TEXT("SimFlyTest: AI airlines - %d flying, %d aircraft, %d routes; bought %d, opened %d, closed %d, sold %d, bankrupt %d, fare wars %d; %d flights in the air worldwide"), Ai, AiFleet, AiRoutes, Riv->Bought, Riv->Opened, Riv->Closed, Riv->Sold, Riv->Bankrupt, Riv->FareWars, World.Flights.Num());
				for (const FADPAirline& A : World.Airlines) if (!A.bPlayer) { int32 Fl = 0; for (const FADPAircraft& C : World.Aircraft) if (C.AirlineId == A.Id) ++Fl;
					ADP_LOG(TEXT("SimFlyTest: %s (%s) hub %s, %d aircraft, balance $%.1fM, quality %.2f"), *A.Name, *A.Icao, *A.Hub, Fl, A.Balance / 1e6, A.Quality); }
			}
			{
				const FADPCareer& C = World.Career; const FADPJob* J = World.Jobs.FindByPredicate([&](const FADPJob& X) { return X.Id == TestJob; });
				ADP_LOG(TEXT("SimFlyTest: events - %d world events (%d active), %d news, closures waited %lld; jobs posted %d, expired %d, test job %s %s (took %d, done %d); briefings %d, gifts %d"),
					Ev->WorldEvents, World.Events.Num(), World.News.Num(), M->Closures, Ev->JobsPosted, Ev->JobsExpired, *TestJob, J ? *J->Title : TEXT("-"), bTookJob, J ? J->bDone : -1, Ev->Briefings, Ev->Gifts);
				ADP_LOG(TEXT("SimFlyTest: career - %s, %.0f XP, %lld legs, %lld pax, %.0f nm, %d airports, %d countries, streak %d, %d of %d badges, %d of 22 achievements: %s; reputation %.1f (on time %.0f%%)"),
					*ADPEvents::RankName(C.Rank), C.Xp, C.Legs, C.Pax, C.Nm, C.Airports.Num(), C.Countries.Num(), C.BestStreak, C.Badges.Num(), ADPEvents::NumBadges(), C.Achievements.Num(), *FString::Join(C.Achievements, TEXT(",")), World.Airlines[0].Reputation, World.Airlines[0].OnTimeEma * 100.0);
				for (const FADPNews& N : World.News) ADP_LOG(TEXT("SimFlyTest: news [%s] %s"), *N.Topic, *N.Headline);
			}
			ADP_LOG(TEXT("SimFlyTest: %s"), M->Landings >= 8 && M->Rests >= 1 ? TEXT("PASS") : TEXT("FAIL"));
			FPlatformMisc::RequestExit(false);
			return false;
		}), 0.2f);
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("SimProfileTest")))
	{
		// flight plans for known routes, compared by eye with real block times (logged), then the game closes
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([](float) -> bool
		{
			if (!ADPWorldData::IsReady()) return true;
			struct FCase { const TCHAR* T; const TCHAR* A; const TCHAR* B; const TCHAR* Real; };
			const FCase Cases[] = {{TEXT("A320"), TEXT("EKVG"), TEXT("EKCH"), TEXT("about 2 h 25")}, {TEXT("A320"), TEXT("BIKF"), TEXT("EGLL"), TEXT("about 3 h 00")},
				{TEXT("B789"), TEXT("BIKF"), TEXT("KJFK"), TEXT("about 5 h 50 (westbound)")}, {TEXT("AT76"), TEXT("EKVG"), TEXT("BIRK"), TEXT("about 1 h 40")},
				{TEXT("A388"), TEXT("EGLL"), TEXT("OMDB"), TEXT("about 6 h 55")}, {TEXT("DHC6"), TEXT("BIRK"), TEXT("BIVM"), TEXT("about 30 min")}};
			for (const FCase& C : Cases)
			{
				FADPProfile P;
				if (!ADPWorldData::MakeProfile(C.T, C.A, C.B, P)) { ADP_LOG(TEXT("SimProfileTest: %s %s-%s unknown"), C.T, C.A, C.B); continue; }
				const FADPProfile::FState Mid = P.At(P.BlockMin() / 2);
				ADP_LOG(TEXT("SimProfileTest: %s %s-%s %.0f nm, FL%03.0f, block %d h %02d (real %s); half way: %s, %.0f ft, %.0f kt, %.2f %.2f, heading %.0f"),
					C.T, C.A, C.B, P.DistNm, P.CruiseFt / 100.0, int32(P.BlockMin()) / 60, int32(P.BlockMin()) % 60, C.Real, FADPProfile::PhaseName(Mid.Phase), Mid.AltFt, Mid.GsKt, Mid.Lat, Mid.Lon, Mid.HeadingDeg);
			}
			const FADPAirportInfo* V = ADPWorldData::Airport(TEXT("EKVG"));
			ADP_LOG(TEXT("SimProfileTest: %d airports; Vagar %s, %d runway(s), longest %d ft"), ADPWorldData::NumAirports(), V ? *V->Name : TEXT("missing"), V ? V->Runways.Num() : 0, V ? V->LongestFt() : 0);
			FPlatformMisc::RequestExit(false);
			return false;
		}), 0.5f);
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("SimSaveTest")))
	{
		// a small world written, cleared, read back and compared, then removed
		FADPAirline A; A.Id = TEXT("me"); A.Name = TEXT("Test Air"); A.bPlayer = true; A.Balance = 1234567.5; World.Airlines.Add(A);
		for (int32 i = 0; i < 50; ++i) { FADPPerson P; P.Id = FString::Printf(TEXT("p%d"), i); P.Name = FString::Printf(TEXT("Person %d"), i); P.Role = i % 2 ? TEXT("fa") : TEXT("captain"); P.Types.Add(TEXT("A320")); World.People.Add(P); }
		FADPAircraft C; C.Reg = TEXT("TF-ABC"); C.TypeId = TEXT("A320"); C.Condition = 87.25; World.Aircraft.Add(C);
		FADPTxn T; T.At = FDateTime(2026, 11, 20, 8, 0, 0); T.Kind = TEXT("revenue"); T.Amount = 9999.99; World.Ledger.Add(T);
		const bool bSaved = SaveCareer(TEXT("selftest"));
		World = FADPWorld();
		const bool bLoaded = LoadCareer(TEXT("selftest"));
		const bool bSame = bSaved && bLoaded && World.Airlines.Num() == 1 && World.Airlines[0].Balance == 1234567.5 && World.People.Num() == 50 && World.People[49].Types.Num() == 1
			&& World.Aircraft.Num() == 1 && World.Aircraft[0].Condition == 87.25 && World.Ledger.Num() == 1 && World.Ledger[0].At == FDateTime(2026, 11, 20, 8, 0, 0) && CareerSlots().Contains(TEXT("selftest"));
		ADP_LOG(TEXT("SimSaveTest: saved %d, loaded %d, the same %d (%lld bytes) - %s"), bSaved, bLoaded, bSame, IFileManager::Get().FileSize(*CareerFile(TEXT("selftest"))), bSame ? TEXT("PASS") : TEXT("FAIL"));
		IFileManager::Get().Delete(*CareerFile(TEXT("selftest")));
		World = FADPWorld();
		FPlatformMisc::RequestExit(false);
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("SimSelfTest")))
	{
		GSelfTest = MakeShared<FSelfTest>(); Register(GSelfTest.ToSharedRef());
		Start(Now() - FTimespan::FromDays(3.0));
	}
}

FString UADPSim::CareerFile(const FString& Slot) { return FPaths::ProjectSavedDir() / TEXT("Careers") / (Slot + TEXT(".json")); }

TArray<FString> UADPSim::CareerSlots()
{
	TArray<FString> Files; IFileManager::Get().FindFiles(Files, *(FPaths::ProjectSavedDir() / TEXT("Careers") / TEXT("*.json")), true, false);
	for (FString& F : Files) F = FPaths::GetBaseFilename(F);
	return Files;
}

namespace
{
	bool WriteCareer(const FADPWorld& W, const FString& F)
	{
		FString Text;
		if (!FJsonObjectConverter::UStructToJsonObjectString(W, Text)) { ADP_WARN(TEXT("Sim: the career couldn't be written")); return false; }
		// (written beside, then moved over the old one: a crash mid-write never leaves a broken save)
		const FString Tmp = F + TEXT(".tmp");
		if (!FFileHelper::SaveStringToFile(Text, *Tmp, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM) || !IFileManager::Get().Move(*F, *Tmp, true, true))
		{ ADP_WARN(TEXT("Sim: saving %s failed"), *F); return false; }
		return true;
	}
}

void UADPSim::AutosaveCareer()
{
	if (Autosaving.IsValid() && !Autosaving.IsReady()) return;   // (the last one is still being written: 30 s later again)
	ADP_PERF_SCOPE("the career's autosave: its copy (each 30 s)", 4.f);
	World.SavedAt = FDateTime::UtcNow(); World.SimAt = Now();
	World.ModuleTimes.Reset(); for (const FSlot& S : Slots) World.ModuleTimes.Add(S.M->Name().ToString(), S.At);
	TSharedRef<FADPWorld, ESPMode::ThreadSafe> W = MakeShared<FADPWorld, ESPMode::ThreadSafe>(World);
	Autosaving = Async(EAsyncExecution::ThreadPool, [W, F = CareerFile(World.Slot)] { WriteCareer(*W, F); });
}

bool UADPSim::SaveCareer(const FString& Slot)
{
	WaitAutosave();
	World.Slot = Slot; World.SavedAt = FDateTime::UtcNow(); World.SimAt = Now();
	World.ModuleTimes.Reset(); for (const FSlot& S : Slots) World.ModuleTimes.Add(S.M->Name().ToString(), S.At);
	return WriteCareer(World, CareerFile(Slot));
}

bool UADPSim::LoadCareer(const FString& Slot)
{
	WaitAutosave();
	FString Text;
	if (!FFileHelper::LoadFileToString(Text, *CareerFile(Slot))) return false;
	FADPWorld W;
	if (!FJsonObjectConverter::JsonObjectStringToUStruct(Text, &W, 0, 0)) { ADP_WARN(TEXT("Sim: the career %s couldn't be read"), *Slot); return false; }
	World = MoveTemp(W); ++Loads;
	ADP_LOG(TEXT("Sim: career %s loaded (version %d, saved %s, %d airlines, %d aircraft, %d people)"), *Slot, World.Version, *World.SavedAt.ToString(), World.Airlines.Num(), World.Aircraft.Num(), World.People.Num());
	return true;
}

void UADPSim::Deinitialize()
{
	if (bRunning && !World.Slot.IsEmpty()) SaveCareer(World.Slot);   // (closing the game saves the career)
	WaitAutosave();
	bRunning = false;
	Slots.Reset();
	Super::Deinitialize();
}

FDateTime UADPSim::Now() const
{
	const FTimespan Real = FDateTime::UtcNow() - ClockBaseReal;
	return ClockBaseSim + FTimespan::FromSeconds(Real.GetTotalSeconds() * SpeedFactor);
}

void UADPSim::SetSpeed(double S)
{
	// (re-based so the clock never jumps when the speed changes)
	ClockBaseSim = Now(); ClockBaseReal = FDateTime::UtcNow();
	SpeedFactor = FMath::Clamp(S, 0.0, 1000.0);
	ADP_LOG(TEXT("Sim: speed %.1f"), SpeedFactor);
}

void UADPSim::SetClock(const FDateTime& To)
{
	ClockBaseSim = To; ClockBaseReal = FDateTime::UtcNow();
	for (FSlot& S : Slots) S.At = To;
	ADP_LOG(TEXT("Sim: clock set to %s UTC"), *To.ToString());
}

void UADPSim::Register(TSharedRef<IADPSimModule> Module)
{
	for (const FSlot& S : Slots) if (S.M->Name() == Module->Name()) { ADP_WARN(TEXT("Sim: module %s registered twice"), *Module->Name().ToString()); return; }
	FSlot& S = Slots.Add_GetRef(FSlot(Module));
	S.At = Now();
	ADP_LOG(TEXT("Sim: module %s (every %.0f s, catches up %.0f days)"), *Module->Name().ToString(), Module->Interval(), Module->MaxCatchUp().GetTotalDays());
}

FDateTime UADPSim::ModuleTime(FName Module) const
{
	for (const FSlot& S : Slots) if (S.M->Name() == Module) return S.At;
	return FDateTime();
}

void UADPSim::Start(const FDateTime& LastRun)
{
	const FDateTime NowT = Now();
	for (FSlot& S : Slots)
	{
		// (a module catches up no further back than its own limit, as the web game did)
		const FDateTime Oldest = NowT - S.M->MaxCatchUp();
		S.At = LastRun > Oldest ? LastRun : Oldest;
		if (S.At > NowT) S.At = NowT;
	}
	bRunning = true; bCatchingUp = true;
	ADP_LOG(TEXT("Sim: started - catching up %.1f hours since the career was last run"), (NowT - LastRun).GetTotalHours());
}

bool UADPSim::Step(FSlot& S, const FDateTime& To, bool bCatchUp, double Budget)
{
	const double T0 = FPlatformTime::Seconds();
	const FTimespan Iv = FTimespan::FromSeconds(FMath::Max(0.05, S.M->Interval()));
	while (S.At + Iv <= To)
	{
		const FDateTime From = S.At;
		S.At = From + Iv;
		S.M->Advance(*this, From, S.At, bCatchUp);
		if (FPlatformTime::Seconds() - T0 > Budget) return false;   // (more next frame)
	}
	return true;
}

void UADPSim::Tick(float Dt)
{
	if (!bRunning || !bRunsWorld) return;
	if (!World.Slot.IsEmpty() && (AutosaveClock += Dt) >= 30.0) { AutosaveClock = 0.0; AutosaveCareer(); }
	const double TickT0 = FPlatformTime::Seconds();
	const FDateTime NowT = Now();
	// catching up: a few milliseconds of work a frame until every module is at now; then live
	const double Budget = bCatchingUp ? 0.004 : 0.002;
	bool bAllDone = true;
	for (FSlot& S : Slots) bAllDone &= Step(S, NowT, bCatchingUp, Budget / FMath::Max(1, Slots.Num()));
	if (bCatchingUp && bAllDone) { bCatchingUp = false; ADP_LOG(TEXT("Sim: caught up - running live")); if (GSelfTest) GSelfLiveAt = FPlatformTime::Seconds(); }
	if (GSelfTest)
	{
		GSelfWorst = FMath::Max(GSelfWorst, (FPlatformTime::Seconds() - TickT0) * 1000.0);
		if (GSelfLiveAt > 0.0 && FPlatformTime::Seconds() - GSelfLiveAt > 130.0)
		{
			ADP_LOG(TEXT("SimSelfTest: %lld steps (%lld live), from %s to %s (%.2f days back, limit 2), worst frame of sim work %.2f ms - %s"),
				GSelfTest->Steps, GSelfTest->Live, *GSelfTest->First.ToString(), *GSelfTest->Last.ToString(), (NowT - GSelfTest->First).GetTotalDays(), GSelfWorst,
				GSelfTest->Steps >= 2880 && GSelfTest->Live >= 2 && (NowT - GSelfTest->First).GetTotalDays() < 2.01 && GSelfWorst < 8.0 ? TEXT("PASS") : TEXT("FAIL"));
			GSelfTest.Reset(); FPlatformMisc::RequestExit(false);
		}
	}
}
