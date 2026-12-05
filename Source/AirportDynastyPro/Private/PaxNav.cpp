// The walkers' navigation mesh (PaxNav.h).
#include "PaxNav.h"
#include "ADPLog.h"
#include "TerminalPlan.h"
#include "NavigationSystem.h"
#include "NavigationData.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "NavMesh/RecastNavMesh.h"
#include "AI/Navigation/NavigationTypes.h"
#include "Components/BrushComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "PhysicsEngine/BodySetup.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/PlatformTime.h"
#include "NavModifierComponent.h"
#include "NavAreas/NavArea_Null.h"
#include "NavAreas/NavArea_Default.h"
#include "NavLinkComponent.h"
#include "NavFilters/NavigationQueryFilter.h"
#include "BabylonModel.h"
#include "Escalators.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "RoadNetwork.h"
#include "ProceduralMeshComponent.h"
#include "NavMesh/PImplRecastNavMesh.h"
#include "NavMesh/RecastVersion.h"
#include "UObject/FortniteMainBranchObjectVersion.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Misc/Compression.h"
#include "Misc/CommandLine.h"
#include "Misc/Crc.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Async/Async.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "ADPGameMode.h"
#include "Site.h"

namespace
{
	TWeakObjectPtr<UWorld> GNavWorld;
	double GStart = 0.0;
	bool GReady = false, GSeenBuild = false;
	int32 GVolumes = 0;
	bool GBuildAsked = false, GWarned = false;
	// the ready-made map (owner, 2026-11-23: it took a minute and more to make on every start): baked into the release
	// (Tools/bake_paxnav.sh, -PaxNavBake -> the site's Data folder), or kept from the last run (Saved/PaxNav)
	bool GLoaded = false, GSaved = false, GSheetsIn = false;
	FString GKey;
	double GQuietFrom = -1.0, GAllInFrom = -1.0;
	constexpr uint32 NavMagic = 0x564E5041;   // "APNV"
	TArray<FBox> GAreas;   // (the walkable areas of this run)
	constexpr int32 NavRules = 6;             // raised when what is open and what is a barrier (below) changes: the map is made again

	/** The actors whose things move (or open, or come and go): never part of the navmesh. By class name, so this file
	 *  needs none of their headers. */
	bool Moves(const AActor* A)
	{
		static const TSet<FName> Names = {
			TEXT("ADPPeople"), TEXT("PaxFlow"), TEXT("TerminalCrowd"), TEXT("Pet"), TEXT("ADPWalker"),
			TEXT("DepartureBelts"), TEXT("BaggageBelts"),
			TEXT("Coaches"), TEXT("GSE"), TEXT("Tugs"), TEXT("FireTruck"), TEXT("AirTraffic"), TEXT("SimTraffic"),
			TEXT("JetwayRigs"), TEXT("TerminalJetways"), TEXT("JetwayHmi"),
			TEXT("TerminalDoors"), TEXT("FireStationDoors"), TEXT("RollerDoor"), TEXT("TerminalLift"), TEXT("TerminalLifts"), TEXT("DoorPanelUse"),
			TEXT("Seats"), TEXT("WashHose"), TEXT("Flags"), TEXT("WindSocks"), TEXT("LampFlares"), TEXT("Puddles"),
			TEXT("GroundDecals"), TEXT("GrassField"), TEXT("SiteTrees"), TEXT("InteractOutline") };
		for (const UClass* C = A->GetClass(); C && C != AActor::StaticClass(); C = C->GetSuperClass())
			if (Names.Contains(C->GetFName())) return true;
		return false;
	}

	/** A box volume made at run time: its brush's shape is one box (no editor brush builder in a packaged game). */
	template <class T> T* BoxVolume(UWorld* W, const FBox& B)
	{
		const FTransform At(B.GetCenter());
		T* V = W->SpawnActorDeferred<T>(T::StaticClass(), At, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!V) return nullptr;
		if (UBrushComponent* BC = V->GetBrushComponent())
		{
			UBodySetup* BS = NewObject<UBodySetup>(BC);
			const FVector S = B.GetSize();
			BS->AggGeom.BoxElems.Add(FKBoxElem(S.X, S.Y, S.Z));
			BC->BrushBodySetup = BS;
			BC->SetCanEverAffectNavigation(false);
			// (a native component is registered while the actor is spawned, before this shape is given - its bounds
			//  were empty, and so was the walkable area the navigation took from it: "1 empty bounds" in the 18:37 test)
			BC->UpdateBounds();
		}
		V->FinishSpawning(At);
		return V;
	}

	UNavigationSystemV1* Nav(UWorld* W) { return W ? FNavigationSystem::GetCurrent<UNavigationSystemV1>(W) : nullptr; }
	/** The walkers' navmesh: the default one, else the first in the world (the agent is named "Passenger"). */
	ANavigationData* NavData(UWorld* W, UNavigationSystemV1* NS)
	{
		if (ANavigationData* ND = NS->GetDefaultNavDataInstance(FNavigationSystem::DontCreate)) return ND;
		for (TActorIterator<ARecastNavMesh> It(W); It; ++It) return *It;
		return nullptr;
	}
}

namespace
{
	FString BakedFile() { return ADPSite::File(TEXT("paxnav.bin")); }
	FString KeptFile() { return FPaths::ProjectSavedDir() / TEXT("PaxNav") / (ADPSite::Id() + TEXT(".bin")); }

	/** What the map was made from: the engine's navmesh format, the walker, the areas, and the files that place the terminal
	 *  and the roads. A different one anywhere, and the old map isn't used (it is made again, and kept). */
	FString MakeKey(UNavigationSystemV1* NS, const TArray<FBox>& Areas)
	{
		uint32 C = 0;
		auto Add = [&C](const FString& S) { C = FCrc::StrCrc32(*S, C); };
		Add(FString::Printf(TEXT("rules %d"), NavRules));
		for (const FNavDataConfig& A : NS->GetSupportedAgents()) Add(FString::Printf(TEXT("%s %.1f %.1f %.1f"), *A.Name.ToString(), A.AgentRadius, A.AgentHeight, A.AgentStepHeight));
		const ARecastNavMesh* D = GetDefault<ARecastNavMesh>();
		Add(FString::Printf(TEXT("%.1f %.2f %.2f"), D->TileSizeUU, D->GetCellSize(ENavigationDataResolution::Default), D->GetCellHeight(ENavigationDataResolution::Default)));
		for (const FBox& B : Areas) Add(FString::Printf(TEXT("%.0f %.0f %.0f %.0f %.0f %.0f"), B.Min.X, B.Min.Y, B.Min.Z, B.Max.X, B.Max.Y, B.Max.Z));
		auto AddFile = [&C](const FString& F) { TArray<uint8> B; if (FFileHelper::LoadFileToArray(B, *F, FILEREAD_Silent)) C = FCrc::MemCrc32(B.GetData(), B.Num(), C); };
		for (const TCHAR* N : {TEXT("terminal-plan.json"), TEXT("terminal-layout.json"), TEXT("babylon-terminal.json"), TEXT("babylon-jetways.json"), TEXT("escalator.json"), TEXT("airfield.json"), TEXT("terminal-props.json")})
		{
			const FString F = FPaths::ProjectContentDir() / TEXT("Data") / N;
			AddFile(FPaths::FileExists(F) ? F : FPaths::ProjectDir() / TEXT("Data") / N);
		}
		for (const TCHAR* N : {TEXT("roads.json"), TEXT("road-ground.json")}) AddFile(ADPSite::File(N));
		return FString::Printf(TEXT("%s-%d-%08x"), *ADPSite::Id(), int32(NAVMESHVER_LATEST), C);
	}

	/** Passengers never go through here: a box (world) with nothing walkable in it. */
	void Barrier(UWorld* W, const FVector& C, const FVector& Half)
	{
		AActor* K = W->SpawnActor<AActor>(AActor::StaticClass(), FTransform(C));
		if (!K) return;
		USceneComponent* Rc = NewObject<USceneComponent>(K, TEXT("Root"));
		K->SetRootComponent(Rc); Rc->RegisterComponent(); K->SetActorLocation(C);
		UNavModifierComponent* M = NewObject<UNavModifierComponent>(K, TEXT("Shut"));
		M->FailsafeExtent = Half;
		M->AreaClass = UNavArea_Null::StaticClass();
		M->RegisterComponent();
	}

	/** Every chair, bench, stool and gate seat in the walkable areas out of the map (owner 2026-11-26: nobody walks into or
	 *  gets stuck on a chair; only its sitter steps up to it, from the edge in front - ASeats::FrontOf): its footprint, all its
	 *  pieces, and a hand's width round it; the map keeps a body's radius more from it by itself. Once, when everything stands
	 *  (the seats come with the buildings), only while the map is made - baked into the ready-made one. */
	int32 CutSeats(UWorld* W)
	{
		int32 N = 0, Seats = 0, Odd = 0; TSet<FIntVector> Done;
		for (TActorIterator<ABabylonModel> It(W); It; ++It)
		{
			TArray<ABabylonModel::FSeatSpot> Ss; It->SeatSpots(Ss);
			for (const ABabylonModel::FSeatSpot& S : Ss)
			{
				bool bIn = false; for (const FBox& B : GAreas) bIn |= B.IsInsideOrOn(S.At);
				if (!bIn) continue;
				++Seats;
				FVector C, Half; FQuat Q;
				if (!ABabylonModel::SeatBox(S, C, Q, Half)) { if (Odd++ < 6) ADP_WARN(TEXT("PaxNav: seat at (%.0f, %.0f, %.0f) of %s has no chair-sized footprint - not cut out of the walking map"), S.At.X, S.At.Y, S.At.Z, *It->GetName()); continue; }
				// (a gate row's module is every one of its seats' piece: once)
				bool bHad = false; Done.Add(FIntVector(FMath::RoundToInt(C.X / 5.f), FMath::RoundToInt(C.Y / 5.f), FMath::RoundToInt(C.Z / 5.f)), &bHad);
				if (bHad) continue;
				AActor* K = W->SpawnActor<AActor>(AActor::StaticClass(), FTransform(Q, C));
				if (!K) continue;
				USceneComponent* Rc = NewObject<USceneComponent>(K, TEXT("Root"));
				K->SetRootComponent(Rc); Rc->RegisterComponent(); K->SetActorLocationAndRotation(C, Q);
				UNavModifierComponent* M = NewObject<UNavModifierComponent>(K, TEXT("Seat"));
				M->FailsafeExtent = Half + FVector(12.f, 12.f, 10.f);
				M->AreaClass = UNavArea_Null::StaticClass();
				M->RegisterComponent();
				++N;
			}
		}
		ADP_LOG(TEXT("PaxNav: %d seats in the walking areas, %d chair/bench footprints cut out of the map (%d without one)"), Seats, N, Odd);
		return N;
	}

	/** Every baggage belt in the walking areas out of the map, like the chairs (owner 2026-11-30, from a test picture: two
	 *  passengers stood inside a claim belt - "every conveyor belt should have the invisible wall that chairs have; only to
	 *  take their bag off it may they come close"). Each solid piece of the belts (body, bends, frames, boxes - not the
	 *  plates, bags or flaps that move) with a hand's width round it; the one taking a bag off steps up to the edge from
	 *  the map's edge (PaxFlow, ToBag). By class name, so no belt header is needed. */
	int32 CutBelts(UWorld* W)
	{
		int32 N = 0, Belts = 0;
		for (TActorIterator<AActor> It(W); It; ++It)
		{
			const FName Cn = It->GetClass()->GetFName();
			if (Cn != TEXT("BaggageBelts") && Cn != TEXT("DepartureBelts")) continue;
			++Belts;
			TArray<UStaticMeshComponent*> Cs; It->GetComponents<UStaticMeshComponent>(Cs);
			for (UStaticMeshComponent* C : Cs)
			{
				if (!C || C->IsA<UInstancedStaticMeshComponent>() || !C->GetStaticMesh() || C->GetCollisionEnabled() == ECollisionEnabled::NoCollision) continue;
				const FBox Lb = C->GetStaticMesh()->GetBoundingBox();
				const FTransform T = C->GetComponentTransform();
				const FVector Ct = T.TransformPosition(Lb.GetCenter());
				const FVector Half = Lb.GetExtent() * T.GetScale3D().GetAbs();
				bool bIn = false; for (const FBox& B : GAreas) bIn |= B.ExpandBy(Half.Size2D()).IsInsideOrOn(Ct);
				if (!bIn || Half.X < 1.f || Half.Y < 1.f) continue;
				AActor* K = W->SpawnActor<AActor>(AActor::StaticClass(), FTransform(T.GetRotation(), Ct));
				if (!K) continue;
				USceneComponent* Rc = NewObject<USceneComponent>(K, TEXT("Root"));
				K->SetRootComponent(Rc); Rc->RegisterComponent(); K->SetActorLocationAndRotation(Ct, T.GetRotation());
				UNavModifierComponent* M = NewObject<UNavModifierComponent>(K, TEXT("Belt"));
				M->FailsafeExtent = Half + FVector(12.f, 12.f, 20.f);
				M->AreaClass = UNavArea_Null::StaticClass();
				M->RegisterComponent();
				++N;
			}
		}
		if (!Belts) ADP_WARN(TEXT("PaxNav: no baggage belts in the world yet - their footprints are not cut out of the walking map"));
		else ADP_LOG(TEXT("PaxNav: %d baggage belt pieces cut out of the walking map (%d belt systems)"), N, Belts);
		return N;
	}

	/** A door passengers go through one way only: nothing walkable in the doorway, and links across it that lead one way
	 *  (bToHigher: towards the higher plan z, or x). */
	void OneWay(UWorld* W, const FPlanDoor& D, float FloorZ, bool bToHigher)
	{
		const FVector C = FTerminalPlan::ToWorld(D.X, FloorZ, D.Z);
		const FVector Al = D.bAlongX ? FVector(1, 0, 0) : FVector(0, -1, 0);                  // along the opening
		const FVector Ac = (D.bAlongX ? FVector(0, -1, 0) : FVector(1, 0, 0)) * (bToHigher ? 1.f : -1.f);   // through it, the way passengers go
		const FVector Hf = Al.GetAbs() * (D.Width * 50.f + 20.f) + Ac.GetAbs() * 15.f + FVector(0, 0, 120.f);
		Barrier(W, C + FVector(0, 0, 100.f), Hf);
		AActor* K = W->SpawnActor<AActor>(AActor::StaticClass(), FTransform(C));
		if (!K) return;
		USceneComponent* Rc = NewObject<USceneComponent>(K, TEXT("Root"));
		K->SetRootComponent(Rc); Rc->RegisterComponent(); K->SetActorLocation(C);
		UNavLinkComponent* L = NewObject<UNavLinkComponent>(K, TEXT("OneWay"));
		L->SetupAttachment(Rc);
		L->Links.Reset();
		const int32 N = FMath::Max(1, FMath::FloorToInt(D.Width - 1.f));
		for (int32 k = 0; k < N; ++k)
		{
			const FVector S = Al * ((k - (N - 1) * 0.5f) * 100.f) + FVector(0, 0, 10.f);
			FNavigationLink Ln(S - Ac * 70.f, S + Ac * 70.f);
			Ln.Direction = ENavLinkDirection::LeftToRight;
			Ln.SnapRadius = 40.f;
			Ln.MaxFallDownLength = 100.f;
			Ln.SetAreaClass(UNavArea_Default::StaticClass());
			L->Links.Add(Ln);
		}
		L->SetCanEverAffectNavigation(true);
		L->RegisterComponent();
	}

	/** The navmesh's own data (protected in the engine: reached by the name a subclass may use). */
	struct FNavAccess : public ARecastNavMesh
	{
		static FPImplRecastNavMesh* Of(ARecastNavMesh& N) { FPImplRecastNavMesh* (ARecastNavMesh::*F)() = &FNavAccess::GetRecastNavMeshImpl; return (N.*F)(); }
	};

	/** Never generated again by itself: what is in it is all there is. */
	void MakeStatic(ANavigationData* N)
	{
		if (FEnumProperty* P = FindFProperty<FEnumProperty>(ANavigationData::StaticClass(), TEXT("RuntimeGeneration")))
			*P->ContainerPtrToValuePtr<ERuntimeGenerationType>(N) = ERuntimeGenerationType::Static;
		else ADP_WARN(TEXT("PaxFlow: the navmesh couldn't be made static"));
	}

	bool ReadNavFile(const FString& F, const FString& Key, TArray<uint8>& Raw, FString& Why)
	{
		TArray<uint8> File;
		if (!FFileHelper::LoadFileToArray(File, *F, FILEREAD_Silent)) { Why = TEXT("not there"); return false; }
		FMemoryReader A(File, true);
		uint32 Magic = 0; FString K; int32 Size = 0; TArray<uint8> Packed;
		A << Magic; if (Magic != NavMagic) { Why = TEXT("not a walking map"); return false; }
		A << K; if (K != Key) { Why = FString::Printf(TEXT("made for another terminal (%s, this is %s)"), *K, *Key); return false; }
		A << Size; A << Packed;
		if (A.IsError() || Size <= 0 || Size > 512 * 1024 * 1024) { Why = TEXT("damaged"); return false; }
		Raw.SetNumUninitialized(Size);
		if (!FCompression::UncompressMemory(NAME_Zlib, Raw.GetData(), Size, Packed.GetData(), Packed.Num())) { Why = TEXT("damaged"); return false; }
		return true;
	}

	bool LoadReady(UWorld* W, UNavigationSystemV1* NS)
	{
		if (FParse::Param(FCommandLine::Get(), TEXT("PaxNavBake")) || FParse::Param(FCommandLine::Get(), TEXT("NoPaxNavFile")) || !NS->GetSupportedAgents().Num()) return false;
		const double T0 = FPlatformTime::Seconds();
		TArray<uint8> Raw; FString From, Why;
		for (const FString& F : {BakedFile(), KeptFile()})
		{
			if (ReadNavFile(F, GKey, Raw, Why)) { From = F; break; }
			ADP_LOG(TEXT("PaxFlow: ready-made walking map %s: %s"), *F, *Why);
		}
		if (From.IsEmpty()) return false;
		ARecastNavMesh* RN = Cast<ARecastNavMesh>(NavData(W, NS));
		if (RN) { RN->CancelBuild(); MakeStatic(RN); RN->ConditionalConstructGenerator(); }   // (one already made, empty: no generator for it any more)
		else
		{
			RN = W->SpawnActorDeferred<ARecastNavMesh>(ARecastNavMesh::StaticClass(), FTransform::Identity, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
			if (!RN) return false;
			MakeStatic(RN);
			RN->SetConfig(NS->GetSupportedAgents()[0]);
			RN->FinishSpawning(FTransform::Identity);
		}
		FPImplRecastNavMesh* Impl = FNavAccess::Of(*RN);
		if (!Impl) return false;
		FMemoryReader Ar(Raw, true);
		FCustomVersionContainer V; V.SetVersion(FFortniteMainBranchObjectVersion::GUID, FFortniteMainBranchObjectVersion::LatestVersion, TEXT("Main"));
		Ar.SetCustomVersions(V);
		Impl->Serialize(Ar, NAVMESHVER_LATEST);
		const int32 Tiles = RN->GetRecastMesh() ? RN->GetNavMeshTilesCount() : 0;
		if (Ar.IsError() || Tiles <= 0)
		{
			ADP_WARN(TEXT("PaxFlow: the ready-made walking map couldn't be used (%d tiles) - making it"), Tiles);
			RN->Destroy();
			return false;
		}
		GLoaded = true; GReady = true;
		ADP_LOG(TEXT("PaxFlow: navmesh ready, ready-made (%s, %d tiles, %.0f ms)"), From == KeptFile() ? TEXT("kept from the last run") : TEXT("with the game"), Tiles, (FPlatformTime::Seconds() - T0) * 1000.0);
		return true;
	}

	/** Made in this run and everything built (roads and town too), quiet for 10 s: kept for the next start - or, with
	 *  -PaxNavBake, written where the release takes it from, and the game closes. */
	void KeepWhenDone(UNavigationSystemV1* NS, ARecastNavMesh* RN)
	{
		if (GLoaded || GSaved || !RN) return;
		const double T = FPlatformTime::Seconds();
		if (ADPLateWorld::Done() && GAllInFrom < 0.0) GAllInFrom = T;
		// the roads' own sheet - the car parks' tarmac is in it - was made empty and filled afterwards, so the map never had
		// it: the car park was the airfield's ground 25 cm under it, a 60 cm step down from the pavement (2026-11-23). Put
		// in again once everything stands.
		if (ADPLateWorld::Done() && !GSheetsIn)
		{
			GSheetsIn = true;
			int32 N = 0;
			for (TActorIterator<ARoadNetwork> It(RN->GetWorld()); It; ++It)
			{
				TArray<UProceduralMeshComponent*> Ps; It->GetComponents<UProceduralMeshComponent>(Ps);
				for (UProceduralMeshComponent* P : Ps) if (P->CanEverAffectNavigation()) { P->SetCanEverAffectNavigation(false); P->SetCanEverAffectNavigation(true); ++N; }
			}
			ADP_LOG(TEXT("PaxFlow: %d road sheets put into the walking map"), N);
			CutSeats(RN->GetWorld());
			CutBelts(RN->GetWorld());
			GQuietFrom = -1.0;
			return;
		}
		const bool bBusy = !ADPLateWorld::Done() || NS->IsNavigationBuildInProgress() || NS->HasDirtyAreasQueued() || NS->GetNumRemainingBuildTasks() + NS->GetNumRunningBuildTasks() > 0;
		if (bBusy) { GQuietFrom = -1.0; return; }
		if (GQuietFrom < 0.0) GQuietFrom = T;
		if (T - GQuietFrom < 10.0) return;
		GSaved = true;
		ADP_LOG(TEXT("PaxFlow: walking map check (made here): %s"), *PaxNav::Check(RN->GetWorld()));
		const bool bBake = FParse::Param(FCommandLine::Get(), TEXT("PaxNavBake"));
		FPImplRecastNavMesh* Impl = FNavAccess::Of(*RN); if (!Impl) return;
		TArray<uint8> Raw;
		FMemoryWriter Ar(Raw, true);
		Ar.UsingCustomVersion(FFortniteMainBranchObjectVersion::GUID);
		Impl->Serialize(Ar, NAVMESHVER_LATEST);
		const FString File = bBake ? FPaths::ProjectDir() / TEXT("Data") / (ADPSite::IsDefault() ? FString() : TEXT("Sites") / ADPSite::Id()) / TEXT("paxnav.bin") : KeptFile();
		const int32 Tiles = RN->GetNavMeshTilesCount();
		const double Made = GQuietFrom - GStart;
		// (all of it is in it now: never generated again in this run - the doors and whatever moves cost nothing)
		MakeStatic(RN); RN->ConditionalConstructGenerator();
		Async(EAsyncExecution::ThreadPool, [Raw = MoveTemp(Raw), Key = GKey, File, Tiles, Made, bBake]() mutable
		{
			int32 Size = Raw.Num(), PackedSize = FCompression::CompressMemoryBound(NAME_Zlib, Size);
			TArray<uint8> Packed; Packed.SetNum(PackedSize);
			bool bOk = FCompression::CompressMemory(NAME_Zlib, Packed.GetData(), PackedSize, Raw.GetData(), Size);
			Packed.SetNum(PackedSize);
			TArray<uint8> Out; FMemoryWriter A(Out, true);
			uint32 Magic = NavMagic; A << Magic; A << Key; A << Size; A << Packed;
			const FString Tmp = File + TEXT(".part");
			bOk = bOk && FFileHelper::SaveArrayToFile(Out, *Tmp) && IFileManager::Get().Move(*File, *Tmp, true, true);
			AsyncTask(ENamedThreads::GameThread, [File, bOk, Tiles, MB = Out.Num() / 1048576.0, Key, Made, bBake]()
			{
				ADP_LOG(TEXT("PaxNav bake: %s %s (%d tiles, %.1f MB, key %s, all in %.0f s after it started)"), *File, bOk ? TEXT("written") : TEXT("NOT written"), Tiles, MB, *Key, Made);
				if (bBake) FGenericPlatformMisc::RequestExit(false);
			});
		});
	}
}

void PaxNav::NoNav(AActor* A)
{
	if (!A) return;
	TArray<UPrimitiveComponent*> Ps; A->GetComponents<UPrimitiveComponent>(Ps);
	for (UPrimitiveComponent* P : Ps) if (P->CanEverAffectNavigation()) P->SetCanEverAffectNavigation(false);
}

void PaxNav::Sweep(UWorld* W)
{
	if (!W) return;
	for (TActorIterator<AActor> It(W); It; ++It)
	{
		AActor* A = *It;
		if (Moves(A)) { NoNav(A); continue; }
		// (a skeletal mesh anywhere is a person, an animal or a moving part)
		TArray<USkeletalMeshComponent*> Sk; A->GetComponents<USkeletalMeshComponent>(Sk);
		for (USkeletalMeshComponent* S : Sk) if (S->CanEverAffectNavigation()) S->SetCanEverAffectNavigation(false);
	}
}

void PaxNav::Start(UWorld* W, const FTerminalPlan& Plan, const FBox& Landside)
{
	if (!W || GNavWorld.Get() == W) return;
	UNavigationSystemV1* NS = Nav(W);
	if (!NS) { ADP_WARN(TEXT("PaxFlow: no navigation system in this world - walkers keep their straight ways")); return; }
	GNavWorld = W; GReady = false; GSeenBuild = false; GBuildAsked = false; GWarned = false; GVolumes = 0; GStart = FPlatformTime::Seconds();
	GLoaded = GSaved = GSheetsIn = false; GQuietFrom = GAllInFrom = -1.0;
	Sweep(W);   // (before anything is gathered: nothing that moves goes in)
	// the walkable bounds: only where passengers really walk (a little over the walls, so the doorways join) - the
	// Grand Hall and its entrances, security, the airside lobby and corridor, the escalator room, Floor 2's landing,
	// link, gallery, gate walkway and gate rooms, the baggage claim wing and its way out; the landside pavement strip
	// and the car park with its crossings. Nothing else of the building (the 18:59 test: the whole building was 60+ s)
	const float F2 = Plan.F2Y;
	TArray<FBox> Boxes;
	auto Area = [&](int32 Floor, float X0, float Z0, float X1, float Z1, float Pad)
	{
		const float Y0 = Floor >= 2 ? F2 - 0.4f : -2.f, Y1 = Floor >= 2 ? Plan.Roof + 1.f : F2 - 0.4f;
		FBox B(ForceInit);
		B += FTerminalPlan::ToWorld(FMath::Min(X0, X1) - Pad, Y0, FMath::Min(Z0, Z1) - Pad);
		B += FTerminalPlan::ToWorld(FMath::Max(X0, X1) + Pad, Y1, FMath::Max(Z0, Z1) + Pad);
		Boxes.Add(B);
	};
	static const TSet<FString> Ids = {
		TEXT("F1-HALL"), TEXT("F1-ENTR-W"), TEXT("F1-ENTR-C"), TEXT("F1-ENTR-E"), TEXT("F1-SECURITY"), TEXT("F1-AIRSIDE"),
		TEXT("F1-AIRSIDE-CORR"), TEXT("F1-ESC-PASS"), TEXT("F1-MUSEUM"),
		// (the east side, part 1: its entrances, the halls behind them and the link - its other rooms have no doors yet)
		TEXT("F1-ENTR-EAST1"), TEXT("F1-ENTR-EAST2"), TEXT("F1-ENTR-EAST3"), TEXT("F1-ENTR-EAST4"), TEXT("F1-LINK"), TEXT("F1-EAST-HALL"), TEXT("F1-PROMENADE"), TEXT("F1-COACH-STATION"),
		TEXT("F2-LANDING"), TEXT("F2-LINK"), TEXT("F2-FOOD"), TEXT("F2-TAXFREE"), TEXT("F2-WALK") };
	int32 StaffOnly = 0;
	for (const FPlanRoom& R : Plan.Rooms)
	{
		if (R.bStaffOnly) { ++StaffOnly; continue; }   // (the crew section, to-do 406: staff only - never a passenger's way, whatever its kind)
		if (R.Kind != TEXT("empty") && (Ids.Contains(R.Id) || R.Kind == TEXT("gate2") || R.Kind == TEXT("eatery")))
			Area(R.Floor, R.X0, R.Z0, R.X1, R.Z1, 0.6f);
		// (to-do 405: the gap rooms N1-N7 on both floors - built, with floors, their spiral stairs walked on the map - and the
		//  bus gate (gate 17, N7 Floor 1); the Floor 1 and Floor 2 boxes meet, so the spiral stair between them is one walk)
		else if (R.Id.Contains(TEXT("-GAP-")) || R.Kind == TEXT("busgate"))
			Area(R.Floor, R.X0, R.Z0, R.X1, R.Z1, 0.6f);
	}
	ADP_LOG(TEXT("PaxNav: %d staff-only crew rooms left out of the passengers' walkable areas"), StaffOnly);
	Area(2, 0.f, 8.f, 16.f, 30.f, 0.6f);      // (Floor 2 over the escalators' top: off the landing to the link)
	Area(1, -82.f, -1.f, 0.f, 52.f, 0.6f);    // (the baggage claim wing - not in the plan file yet - with its belts and the arrivals escalators' foot)
	// the landside: the pavement in front of the terminal (the arrivals' doors to the departures' entrances) and the car
	// park with the crossings - its ground heights from the roads' own ground
	auto Land = [&](float X0, float Z0, float X1, float Z1)
	{
		FBox B(ForceInit);
		for (float X = X0; X <= X1 + 0.1f; X += FMath::Max(5.f, (X1 - X0) / 12.f))
			for (float Z = Z0; Z <= Z1 + 0.1f; Z += FMath::Max(5.f, (Z1 - Z0) / 12.f))
			{
				const FVector P = FTerminalPlan::ToWorld(X, 0.f, Z); const float G = float(ARoadNetwork::GroundAt(X, Z) * 100.0);
				B += FVector(P.X, P.Y, G - 300.f); B += FVector(P.X, P.Y, G + 500.f);
			}
		Boxes.Add(B);
	};
	Land(-45.f, -14.f, 133.f, 1.f);
	Land(17.f, -150.f, 133.f, -14.f);
	Land(133.f, -14.f, 344.f, 1.f);      // (along the east side's front)
	Land(344.f, -14.f, 555.f, 1.f);
	Land(2020.f, -1820.f, 2340.f, -1510.f);   // (the town coach hub, to-do 373: shelter, bays and the hub's way out - roads TOWN-HUB, -SPUR, -STREET)
	(void)Landside;   // (PaxFlow's own landside box: the two above cover it, smaller)
	// ready-made for exactly this terminal: loaded in a moment, nothing generated
	GKey = MakeKey(NS, Boxes);
	GAreas = Boxes;
	if (LoadReady(W, NS)) return;
	for (const FBox& B : Boxes) if (ANavMeshBoundsVolume* V = BoxVolume<ANavMeshBoundsVolume>(W, B)) { NS->OnNavigationBoundsUpdated(V); ++GVolumes; }
	// the revolving doors' drums: no navmesh in them (owner 2026-11-21) - nobody is ever routed through the glass; the
	// riders go round with a compartment instead (PaxFlow: the revolving ride, off the navmesh like the escalators)
	int32 Drums = 0, Shut = 0, One = 0;
	for (const FPlanDoor& D : Plan.Doors)
	{
		const FVector C = FTerminalPlan::ToWorld(D.X, Plan.FloorY(D.Floor), D.Z) + FVector(0, 0, 100.f);
		const float E = D.Width * 50.f + 20.f;
		if (D.Type == TEXT("revolving")) { Barrier(W, C, FVector(E, E, 120.f)); ++Drums; }
		// (locked for passengers, whatever stands open when the map is made: the staff's card-reader doors and the roller doors)
		else if (D.Type == TEXT("secure") || D.Type == TEXT("roller")) { Barrier(W, C, D.bAlongX ? FVector(E, 20.f, 120.f) : FVector(20.f, E, 120.f)); ++Shut; }
		// (out of security into the airside lobby and never back: the plan's A is the room it opens into)
		else if (D.Type == TEXT("oneway"))
		{
			const FPlanRoom* A = Plan.Rooms.FindByPredicate([&](const FPlanRoom& R) { return R.Id == D.A; });
			const bool bHigher = !A || (D.bAlongX ? (A->Z0 + A->Z1) * 0.5f > D.Z : (A->X0 + A->X1) * 0.5f > D.X);
			OneWay(W, D, Plan.FloorY(D.Floor), bHigher); ++One;
		}
	}
	const int32 Open = ABabylonModel::OpenPassengerDoors();   // (the passengers' sliding doors, open in the map: they open for them)
	ADP_LOG(TEXT("PaxFlow: navmesh - %d walkable areas (where passengers walk, both floors + the landside), %d revolving door drums and %d locked doors kept out, %d one-way, %d passenger doors open in it, generating in the background"), GVolumes, Drums, Shut, One, Open);
}

void PaxNav::Kick(UWorld* W)
{
	if (!W || GNavWorld.Get() == W) return;
	// (as early as play begins: the terminal's pieces are placed in the very first frame - its walls are what the
	//  navmesh is made from)
	if (!W->HasBegunPlay()) return;
	FTerminalPlan Plan; if (!Plan.Load()) return;
	Start(W, Plan, FBox(ForceInit));
}

bool PaxNav::Failed(UWorld* W) { return W && GNavWorld.Get() == W && !GReady && GWarned && FPlatformTime::Seconds() - GStart > 120.0; }

int32 PaxNav::JobsLeft(UWorld* W)
{
	UNavigationSystemV1* NS = Nav(W);
	return NS ? NS->GetNumRemainingBuildTasks() + NS->GetNumRunningBuildTasks() : 0;
}

bool PaxNav::Making()
{
	if (!GNavWorld.IsValid() || GLoaded || GSaved) return false;
	if (GAllInFrom < 0.0 && ADPLateWorld::Done()) GAllInFrom = FPlatformTime::Seconds();
	return GAllInFrom < 0.0 || FPlatformTime::Seconds() - GAllInFrom < 180.0;
}

bool PaxNav::Started(UWorld* W) { return W && GNavWorld.Get() == W; }

bool PaxNav::Ready(UWorld* W)
{
	if (!W || GNavWorld.Get() != W) return false;
	UNavigationSystemV1* NS = Nav(W); if (!NS) return false;
	if (GReady)
	{
		// the sheets-in toggle (KeepWhenDone, above) marks the road sheets' tiles dirty for a fresh rebuild: not ready
		// again until that settles, or a leg check run right after would still see the sheets out and the car park
		// fall through to the airfield's own ground underneath it (2026-11-24, the car park's legs failing both at
		// bake and in the packaged game's own new-game test)
		if (!GLoaded && !GSaved) KeepWhenDone(NS, Cast<ARecastNavMesh>(NavData(W, NS)));
		if (NS->IsNavigationBuildInProgress() || NS->HasDirtyAreasQueued()) return false;
		return true;
	}
	const double T = FPlatformTime::Seconds() - GStart;
	ANavigationData* ND = NavData(W, NS);
	if (!ND)
	{
		// (the navigation makes its navmesh actor itself when the first walkable area comes in; if it hasn't after 5 s,
		//  ask for the build outright - once, a short wait while it is made)
		if (T > 5.0 && !GBuildAsked)
		{
			GBuildAsked = true;
			ADP_WARN(TEXT("PaxFlow: no navmesh after %.0f s (%d walkable areas registered) - building it now"), T, NS->GetNavigationBounds().Num());
			NS->Build();
		}
		if (T > 60.0 && !GWarned) { GWarned = true; ADP_WARN(TEXT("PaxFlow: the navmesh never came (60 s, %d walkable areas registered, no navmesh actor) - walkers keep their straight ways"), NS->GetNavigationBounds().Num()); }
		return false;
	}
	const bool bBuilding = NS->IsNavigationBuildInProgress() || NS->HasDirtyAreasQueued();
	if (bBuilding)
	{
		GSeenBuild = true;
		if (T > 60.0 && !GWarned) { GWarned = true; ADP_WARN(TEXT("PaxFlow: the navmesh is still building after 60 s (%d tile jobs left, %d tiles done) - walkers keep their straight ways until it is done"), NS->GetNumRemainingBuildTasks() + NS->GetNumRunningBuildTasks(), Cast<ARecastNavMesh>(ND) ? Cast<ARecastNavMesh>(ND)->GetNavMeshTilesCount() : 0); }
		return false;
	}
	if (!GSeenBuild && T < 2.0) return false;   // (the first tiles not even queued yet)
	const ARecastNavMesh* RN = Cast<ARecastNavMesh>(ND);
	const int32 Tiles = RN ? RN->GetNavMeshTilesCount() : 0;
	if (Tiles <= 0)
	{
		if (!GWarned && T > 60.0) { GWarned = true; ADP_WARN(TEXT("PaxFlow: the navmesh came out empty (0 tiles after 60 s) - walkers keep their straight ways")); }
		return false;
	}
	GReady = true;
	ADP_LOG(TEXT("PaxFlow: navmesh ready, made here (%d tiles, %.0f ms)"), Tiles, T * 1000.0);
	return true;
}

int32 PaxNav::Legs(UWorld* W, FString* Summary)
{
	FTerminalPlan Plan; if (!W || !Plan.Load()) { if (Summary) *Summary = TEXT("no plan"); return 1; }
	int32 Good = 0, All = 0; double Len = 0.0; FString Not;
	const float F2 = Plan.F2Y;
	auto G = [](float X, float Z) { FVector P = FTerminalPlan::ToWorld(X, 0.f, Z); P.Z = ARoadNetwork::GroundAt(X, Z) * 100.0 + 10.0; return P; };
	auto F1 = [](float X, float Z) { return FTerminalPlan::ToWorld(X, 0.1f, Z); };
	auto Up = [F2](float X, float Z) { return FTerminalPlan::ToWorld(X, F2 + 0.1f, Z); };
	// a leg: through every point in turn (bShut: a way that must NOT be there)
	auto Leg = [&](const FString& Name, const TArray<FVector>& Pts, bool bShut = false)
	{
		++All; double L = 0.0; FString Bad;
		for (int32 k = 1; k < Pts.Num() && Bad.IsEmpty(); ++k)
		{
			TArray<FVector> P; const EPath R = Path(W, Pts[k - 1], Pts[k], P);
			for (int32 i = 1; i < P.Num(); ++i) L += FVector::Dist(P[i - 1], P[i]);
			if (R != Full)
			{
				Bad = FString::Printf(TEXT("%s from plan (%.1f, %.1f) to (%.1f, %.1f)"), R == NoWay ? TEXT("no way") : R == Partial ? TEXT("part of the way") : TEXT("off the map"),
					Pts[k - 1].X / 100.f, -Pts[k - 1].Y / 100.f, Pts[k].X / 100.f, -Pts[k].Y / 100.f);
				if (P.Num()) Bad += FString::Printf(TEXT(", stops at (%.1f, %.1f) height %.2f m"), P.Last().X / 100.f, -P.Last().Y / 100.f, P.Last().Z / 100.f);
				// (what is there: the ground straight on from where it stops, every 40 cm, and what it is)
				if (P.Num() && !bShut)
				{
					const FVector To = (Pts[k] - P.Last()).GetSafeNormal2D(); FString Was;
					for (int32 s = -3; s <= 8; ++s)
					{
						const FVector At = P.Last() + To * (s * 40.0);
						FHitResult H; FCollisionQueryParams Q(SCENE_QUERY_STAT(PaxNavProbe), false);
						if (!W->LineTraceSingleByChannel(H, At + FVector(0, 0, 160.0), At - FVector(0, 0, 250.0), ECC_Visibility, Q)) { Bad += TEXT(" | -"); continue; }
						const FString N = (H.GetActor() ? H.GetActor()->GetName() : FString()) + TEXT("/") + (H.GetComponent() ? H.GetComponent()->GetName() : FString());
						Bad += FString::Printf(TEXT(" | %.2f%s"), H.ImpactPoint.Z / 100.0, N != Was ? *(TEXT(" ") + N) : TEXT("")); Was = N;
					}
				}
			}
		}
		const bool bOk = bShut ? !Bad.IsEmpty() : Bad.IsEmpty();
		if (bOk) { ++Good; if (!bShut) Len += L; } else Not += (Not.IsEmpty() ? TEXT("") : TEXT(", ")) + Name;
		if (bOk) ADP_LOG(TEXT("PaxNav leg OK     %-56s %s"), *Name, bShut ? *(TEXT("shut, as it must be (") + Bad + TEXT(")")) : *FString::Printf(TEXT("%7.1f m"), L / 100.0));
		else ADP_WARN(TEXT("PaxNav leg FAILED %-56s %s"), *Name, bShut ? *FString::Printf(TEXT("there IS a way (%.1f m), there must be none"), L / 100.0) : *Bad);
	};
	// ---- in: car park -> forecourt -> every entrance
	TArray<FVector> Cars;
	{
		FString Text; TSharedPtr<FJsonObject> Root; const TArray<TSharedPtr<FJsonValue>>* Lots = nullptr; const TArray<TSharedPtr<FJsonValue>>* RowsJ = nullptr;
		if (FFileHelper::LoadFileToString(Text, *ADPSite::File(TEXT("roads.json"))) && FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) && Root.IsValid()
			&& Root->TryGetArrayField(TEXT("lots"), Lots) && Lots->Num() && (*Lots)[0]->AsObject()->TryGetArrayField(TEXT("rows"), RowsJ))
		{
			TSet<int32> Ys;   // (a row is in several pieces where a lane or a footway cuts it: each lane once)
			for (const TSharedPtr<FJsonValue>& V : *RowsJ)
			{
				// (the lane a car in this row opens onto, where one walks from it: 2 m out of the space)
				const TSharedPtr<FJsonObject> R = V->AsObject(); const double Y = R->GetNumberField(TEXT("y")) - R->GetNumberField(TEXT("dir")) * 2.0;
				bool bHad = false; Ys.Add(FMath::RoundToInt(Y * 100.0), &bHad);
				if (Y > -140.0 && !bHad) for (const float X : {30.f, 75.f, 120.f}) Cars.Add(G(X, float(Y)));
			}
		}
	}
	for (int32 k = 0; k < Cars.Num(); ++k) Leg(FString::Printf(TEXT("car park place %d -> forecourt"), k + 1), { Cars[k], G(75.f, -8.f) });
	if (!Cars.Num()) Leg(TEXT("car park (no spaces in the roads file)"), { G(75.f, -60.f), G(75.f, -8.f) });
	Leg(TEXT("forecourt -> main entrance -> Grand Hall"), { G(75.f, -8.f), F1(75.f, -2.f), F1(75.f, 2.5f), F1(78.f, 8.f) });
	for (const float X : {50.f, 101.f})
	{
		Leg(FString::Printf(TEXT("forecourt -> revolving door x %.0f, the kerb's side"), X), { G(75.f, -8.f), G(X, -7.2f) });
		Leg(FString::Printf(TEXT("revolving door x %.0f, the lobby's side -> Grand Hall"), X), { F1(X, -1.f), F1(X, 2.5f), F1(78.f, 8.f) });
	}
	Leg(TEXT("forecourt -> arrivals doors, east -> claim hall"), { G(75.f, -8.f), G(-36.5f, -7.f), F1(-36.5f, -1.5f), F1(-36.5f, 8.f) });
	Leg(TEXT("forecourt -> arrivals doors, west -> claim hall"), { G(75.f, -8.f), G(-43.5f, -7.f), F1(-43.5f, -1.5f), F1(-43.5f, 8.f) });
	const struct { const TCHAR* Id; float X, Z; } East[] = { {TEXT("F1-ENTR-EAST1"), 194.f, 8.f}, {TEXT("F1-ENTR-EAST2"), 295.f, 3.f}, {TEXT("F1-ENTR-EAST3"), 401.f, 3.f}, {TEXT("F1-ENTR-EAST4"), 520.f, 8.f} };
	for (const auto& Ea : East)
		if (Plan.Rooms.ContainsByPredicate([&](const FPlanRoom& R) { return R.Id == Ea.Id; }))
			Leg(FString::Printf(TEXT("forecourt -> %s -> the hall behind"), Ea.Id), { G(75.f, -8.f), G(Ea.X, -7.f), F1(Ea.X, -2.f), F1(Ea.X, Ea.Z) });
	// ---- the hall -> check-in -> security -> airside -> the escalators' foot
	for (const int32 D : {1, 5, 10, 11, 15, 20}) Leg(FString::Printf(TEXT("Grand Hall -> check-in desk %d"), D), { F1(75.f, 2.5f), F1(50.f + D * 2.08f, 15.35f) });
	const float Lanes[] = {53.f, 59.2f, 65.3f, 71.5f, 77.7f, 83.8f};
	for (int32 l = 0; l < 6; ++l)
	{
		const float Dx = Lanes[l] < 70.f ? 62.f : 78.f, Wt = Lanes[l] < 70.f ? 62.35f : 78.95f;
		Leg(FString::Printf(TEXT("Grand Hall -> security lane %d -> airside lobby"), l + 1), { F1(75.f, 2.5f), F1(Wt, 9.8f), F1(Wt, 21.8f), F1(Dx, 28.8f), F1(Dx, 30.9f), F1(Lanes[l] + 1.675f, 31.2f),
			F1(Lanes[l] + 1.675f, 34.6f), F1(Lanes[l] + 1.675f, 38.f), F1(70.f, 41.f), F1(70.f, 44.5f) });
	}
	const float L = AEscalatorPair::LengthAlong(), Foot = 16.f + L;
	Leg(TEXT("airside lobby -> corridor -> escalators' foot"), { F1(70.f, 44.5f), F1(52.f, 48.f), F1(14.f, 48.f), F1(10.f, 46.f), F1(10.f, 32.f), F1(10.f, 27.5f), F1(31.5f, 23.f), F1(Foot + 2.5f, 14.2f) });
	Leg(TEXT("the whole way in: car park -> escalators' foot"), { Cars.Num() ? Cars[0] : G(75.f, -60.f), F1(Foot + 2.5f, 14.2f) });
	// ---- Floor 2: the escalators' top -> the walkway -> every gate, up to its jetway's door; and back to the arrivals escalators
	const FVector Top = Up(14.4f, 14.2f), ArrTop = Up(-77.18f, 37.46f + L + 1.2f);
	Leg(TEXT("escalators' top -> Floor 2 walkway"), { Top, Up(10.f, 27.5f), Up(10.f, 31.5f), Up(10.f, 54.f) });
	for (const TCHAR* Id : {TEXT("F2-TAXFREE"), TEXT("F2-LANDING")})
		if (const FPlanRoom* R = Plan.Rooms.FindByPredicate([&](const FPlanRoom& Q) { return Q.Id == Id; }))
			Leg(FString::Printf(TEXT("escalators' top -> %s"), Id), { Top, Up((R->X0 + R->X1) * 0.5f, (R->Z0 + R->Z1) * 0.5f) });
	for (const FPlanRoom& R : Plan.Rooms)
	{
		if (R.Kind != TEXT("gate2")) continue;
		const FPlanDoor* Jw = Plan.Doors.FindByPredicate([&](const FPlanDoor& D) { return D.A == R.Id && D.Type == TEXT("jetway"); });
		const FPlanDoor* In = Plan.Doors.FindByPredicate([&](const FPlanDoor& D) { return D.A == R.Id && D.Type == TEXT("open"); });
		// (the plan has no doors yet for the newer gates: placed as today's are - the way in 12 m, the jetway's door 22 m along)
		const FVector Ga = Jw ? Up(Jw->X, FMath::Min(Jw->Z, 82.f) - 1.5f) : Up(R.X0 + 22.f, FMath::Min(R.Z1, 82.f) - 1.5f);
		const FVector Gi = In ? Up(In->X, In->Z + 1.5f) : Up(R.X0 + 12.f, R.Z0 + 1.5f);
		Leg(FString::Printf(TEXT("escalators' top -> %s -> its jetway door"), *R.Id), { Top, Gi, Ga });
		Leg(FString::Printf(TEXT("%s's jetway door -> arrivals escalators' top"), *R.Id), { Ga, ArrTop });
	}
	// ---- the bus gate (to-do 405, gate 17 in gap room N7): off the Floor 2 walk through its sliding door, down the spiral stair
	//      (the plan's walkStairs walk line) to Floor 1 and the bus door to the apron; and back up for the arrivals
	for (const FPlanRoom& R : Plan.Rooms)
	{
		if (R.Kind != TEXT("busgate")) continue;
		const FPlanStair* St = Plan.WalkStairs.FindByPredicate([&](const FPlanStair& S) { return S.From == R.Id && S.Kind == TEXT("stair"); });
		const FPlanDoor* InD = St ? Plan.Doors.FindByPredicate([&](const FPlanDoor& D) { return D.Floor == 2 && ((D.A == St->To && D.B == TEXT("F2-WALK")) || (D.B == St->To && D.A == TEXT("F2-WALK"))); }) : nullptr;
		const FPlanDoor* ApronD = Plan.Doors.FindByPredicate([&](const FPlanDoor& D) { return (D.A == R.Id && D.B == TEXT("APRON")) || (D.B == R.Id && D.A == TEXT("APRON")); });
		if (!St || !InD || !ApronD) { ++All; Not += (Not.IsEmpty() ? TEXT("") : TEXT(", ")) + R.Id + TEXT(" (no walk stair, Floor 2 door or apron door in the plan)"); ADP_WARN(TEXT("PaxNav leg FAILED %s: the plan has no %s"), *R.Id, !St ? TEXT("walk stair") : !InD ? TEXT("door from the Floor 2 walk") : TEXT("door to the apron")); continue; }
		TArray<FVector> Down = { Top, Up(InD->X, InD->Z - 1.5f), Up(InD->X, InD->Z + 1.5f) };
		for (int32 k = St->Path.Num() - 1; k >= 0; --k) Down.Add(FTerminalPlan::ToWorld(St->Path[k].X, St->Path[k].Y + 0.1f, St->Path[k].Z));
		Down.Add(F1(ApronD->X, ApronD->Z - 1.5f));
		Leg(FString::Printf(TEXT("escalators' top -> %s's door -> spiral stair %s -> %s's apron door"), *St->To, *St->Id, *R.Id), Down);
		TArray<FVector> Back; for (int32 k = Down.Num() - 1; k >= 1; --k) Back.Add(Down[k]);
		Back.Add(ArrTop);
		Leg(FString::Printf(TEXT("%s's apron door -> up spiral stair %s -> arrivals escalators' top"), *R.Id, *St->Id), Back);
	}
	Leg(TEXT("SHUT: the Floor 2 walk into the crew stair + lift lobby"), { Up(-240.f, 56.f), Up(-240.f, 48.f) }, true);
	// ---- out: the arrivals escalators' foot -> every belt -> the doors -> a car
	const FVector ArrFoot = F1(-77.18f, 37.46f - 1.6f);
	const float Claim[] = {-60.8f, -48.15f, -35.5f, -22.85f, -10.2f};
	for (int32 k = 0; k < 5; ++k) Leg(FString::Printf(TEXT("arrivals escalators' foot -> belt %d -> out of the doors"), k + 1), { ArrFoot, F1(Claim[k] - 3.4f, 28.f), F1(-36.5f, 8.f), F1(-36.5f, -1.5f), G(-36.5f, -7.f) });
	Leg(TEXT("the whole way out: arrivals escalators' foot -> car park"), { ArrFoot, Cars.Num() ? Cars[0] : G(75.f, -60.f) });
	// ---- and what must stay shut for passengers
	Leg(TEXT("SHUT: airside lobby back into security"), { F1(70.f, 47.f), F1(70.f, 40.f) }, true);
	Leg(TEXT("SHUT: airside corridor back to the Grand Hall"), { F1(30.f, 48.f), F1(75.f, 10.f) }, true);
	Leg(TEXT("SHUT: the airside into the claim hall"), { F1(10.f, 32.f), F1(-36.5f, 8.f) }, true);
	Leg(TEXT("SHUT: airside corridor into the service room"), { F1(26.f, 48.f), F1(26.f, 37.f) }, true);
	Leg(TEXT("SHUT: the Grand Hall into the baggage rooms"), { F1(110.f, 15.f), F1(125.f, 15.f) }, true);
	Leg(TEXT("SHUT: the east's unfinished rooms (the east claim hall)"), { G(290.f, -8.f), F1(274.f, 30.f) }, true);
	Leg(TEXT("SHUT: a gate down to the airside lobby off the escalators"), { Up(19.95f, 70.f), F1(70.f, 47.f) }, true);
	const FString S = FString::Printf(TEXT("%d of %d legs as they must be (%.1f m)%s"), Good, All, Len / 100.0, Not.IsEmpty() ? TEXT("") : *(TEXT("; NOT: ") + Not));
	ADP_LOG(TEXT("PaxNav legs: %s: %s"), Good == All ? TEXT("ALL REACHED") : TEXT("FAILED"), *S);
	if (Summary) *Summary = S;
	return All - Good;
}

FString PaxNav::Check(UWorld* W) { FString S; Legs(W, &S); return S; }

bool PaxNav::Along(UWorld* W, const FVector& From, const FVector& To, FVector& Out)
{
	UNavigationSystemV1* NS = Nav(W); if (!NS || !GReady) return false;
	ANavigationData* ND = NavData(W, NS); ARecastNavMesh* RM = Cast<ARecastNavMesh>(ND); if (!RM) return false;
	FNavLocation A; if (!NS->ProjectPointToNavigation(From, A, FVector(25.f, 25.f, 100.f), ND)) return false;
	FNavLocation R; if (!RM->FindMoveAlongSurface(A, FVector(To.X, To.Y, A.Location.Z), R)) return false;
	Out = R.Location; return true;
}

bool PaxNav::Covers(UWorld* W, const FVector& P)
{
	if (!W || GNavWorld.Get() != W) return false;
	for (const FBox& B : GAreas) if (B.IsInsideOrOn(P)) return true;
	return false;
}

bool PaxNav::Nearest(UWorld* W, const FVector& From, float Reach, FVector& Out)
{
	UNavigationSystemV1* NS = Nav(W); if (!NS || !GReady) return false;
	ANavigationData* ND = NavData(W, NS); if (!ND) return false;
	FNavLocation A; if (!NS->ProjectPointToNavigation(From, A, FVector(Reach, Reach, 60.f), ND)) return false;
	Out = A.Location; return FVector::Dist2D(From, Out) <= Reach && FMath::Abs(From.Z - Out.Z) < 60.f;
}

PaxNav::EPath PaxNav::Path(UWorld* W, const FVector& From, const FVector& To, TArray<FVector>& Out)
{
	Out.Reset();
	UNavigationSystemV1* NS = Nav(W); if (!NS || !GReady) return OffMesh;
	ANavigationData* ND = NavData(W, NS); if (!ND) return OffMesh;
	// (both ends onto the navmesh: within a stride sideways, a knee's height up or down)
	const FVector Ext(60.f, 60.f, 120.f);
	FNavLocation A, B;
	if (!NS->ProjectPointToNavigation(From, A, Ext, ND) || !NS->ProjectPointToNavigation(To, B, Ext, ND)) return OffMesh;
	// (a long way through many small pieces takes more than the engine's 2048 steps: without this it came back as "part of the way")
	FSharedNavQueryFilter Filter = ND->GetDefaultQueryFilter()->GetCopy();
	Filter->SetMaxSearchNodes(16384);
	FPathFindingQuery Q(nullptr, *ND, A.Location, B.Location, Filter);
	const FPathFindingResult R = NS->FindPathSync(Q);
	if (!R.IsSuccessful() || !R.Path.IsValid()) return NoWay;
	for (const FNavPathPoint& Pt : R.Path->GetPathPoints()) Out.Add(Pt.Location);
	if (Out.Num() < 2) return NoWay;
	// (owner 2026-11-29: walking, nobody brushes a wall - every bend of the way kept 40 cm clear of walls (body middle), where
	//  the room allows; the two ends stay where they are: going up to something by a wall, or leaning on it, still reaches it)
	if (ARecastNavMesh* RM = Cast<ARecastNavMesh>(ND))
	{
		constexpr float Clear = 40.f;
		FCollisionQueryParams Qw(SCENE_QUERY_STAT(PaxNavWallClear), false);
		const FCollisionObjectQueryParams Ob(ECC_WorldStatic);
		for (int32 k = 1; k < Out.Num() - 1; ++k)
		{
			FVector Pk = Out[k];
			for (int32 Pass = 0; Pass < 2; ++Pass)
			{
				const FVector Knee = Pk + FVector(0, 0, 50.f);
				FVector Push = FVector::ZeroVector;
				for (int32 d = 0; d < 12; ++d)
				{
					const float Ang = d * UE_TWO_PI / 12.f; const FVector Dir(FMath::Cos(Ang), FMath::Sin(Ang), 0.f);
					FHitResult H;
					if (W->LineTraceSingleByObjectType(H, Knee, Knee + Dir * Clear, Ob, Qw) && !H.bStartPenetrating)
						Push -= Dir * (Clear - H.Distance) / 3.f;   // (a flat wall is met by about three of the twelve rays)
				}
				if (Push.SizeSquared2D() < 4.f) break;
				FNavLocation A0; if (!NS->ProjectPointToNavigation(Pk, A0, FVector(40.f, 40.f, 100.f), ND)) break;
				FNavLocation R0; if (!RM->FindMoveAlongSurface(A0, Pk + Push.GetClampedToMaxSize2D(Clear), R0)) break;
				Pk = FVector(R0.Location.X, R0.Location.Y, Pk.Z);
			}
			Out[k] = Pk;
		}
	}
	return R.IsPartial() ? Partial : Full;
}
