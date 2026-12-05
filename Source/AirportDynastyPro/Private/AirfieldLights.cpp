#include "AirfieldLights.h"
#include "Airfield.h"
#include "TerminalPlan.h"
#include "SunClock.h"
#include "ADPLog.h"
#include "PerfLog.h"
#include "ADPKeep.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/DirectionalLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Components/PointLightComponent.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

AAirfieldLights::AAirfieldLights()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.f;   // (every frame for the sequenced flashers; the rest on its own clock)
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

namespace
{
	float TwyLightSegDist(const FVector2f& P, const FVector2f& A, const FVector2f& B)
	{
		const FVector2f D = B - A; const float L2 = D.SizeSquared();
		const float T = L2 > 0.f ? FMath::Clamp(FVector2f::DotProduct(P - A, D) / L2, 0.f, 1.f) : 0.f;
		return FVector2f::Distance(P, A + D * T);
	}
}

void AAirfieldLights::Place(const FAirfieldData& F)
{
	UStaticMesh* EdgeM = ADPKeep(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/AirfieldLights/SM_TwyEdge.SM_TwyEdge")));
	UStaticMesh* CentreM = ADPKeep(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/AirfieldLights/SM_TwyCentre.SM_TwyCentre")));
	if (!EdgeM || !CentreM) { ADP_WARN(TEXT("Taxiway lights: the fittings are missing (Tools/import_airfield_lights.py)")); return; }
	auto MakeList = [this](UStaticMesh* M, const TCHAR* Name)
	{
		UInstancedStaticMeshComponent* K = NewObject<UInstancedStaticMeshComponent>(this, Name);
		K->SetupAttachment(GetRootComponent()); K->SetStaticMesh(M);
		K->SetCollisionEnabled(ECollisionEnabled::NoCollision); K->SetCastShadow(false);
		K->SetNumCustomDataFloats(1);
		K->RegisterComponent();
		const int32 Slot = K->GetMaterialIndex(TEXT("JwBcnLens"));
		if (Slot != INDEX_NONE)
			if (UMaterialInterface* L = K->GetMaterial(Slot))
			{
				UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(L, this); K->SetMaterial(Slot, D);
				float G = 10.f; L->GetScalarParameterValue(FHashedMaterialParameterInfo(TEXT("Glow")), G);
				Lenses.Add(D); LensGlow.Add(G);
			}
		return K;
	};
	Edge = MakeList(EdgeM, TEXT("TwyEdge")); Centre = MakeList(CentreM, TEXT("TwyCentre"));

	// what is paved besides a taxiway's own edge: the runways with their shoulders, the aprons, the other taxiways
	const TArray<FRwy> Rwys = ReadRunways(F);
	auto OnRunway = [&Rwys](const FVector2f& P, float Margin)
	{
		for (const FRwy& R : Rwys)
			if (P.X > FMath::Min(R.X0, R.X1) - 5.f && P.X < FMath::Max(R.X0, R.X1) + 5.f && FMath::Abs(P.Y - R.Y) < R.W * 0.5f + 7.5f + Margin) return true;
		return false;
	};
	auto OnApron = [&F](const FVector2f& P, float Margin)
	{
		for (const FAirfieldData::FRect& A : F.Aprons) if (P.X > A.X0 - Margin && P.X < A.X1 + Margin && P.Y > A.Y0 - Margin && P.Y < A.Y1 + Margin) return true;
		return false;
	};
	auto InsideTaxiway = [&F](const FVector2f& P)
	{
		for (const FAirfieldData::FTwy& T : F.Taxiways)
			for (int32 i = 0; i + 1 < T.Pts.Num(); ++i)
				if (TwyLightSegDist(P, T.Pts[i], T.Pts[i + 1]) < T.W * 0.5f - 1.f) return true;
		return false;
	};
	TArray<FVector2f> DoneE, DoneC;
	auto Taken = [](const TArray<FVector2f>& Done, const FVector2f& P, float R) { for (const FVector2f& Q : Done) if (FVector2f::DistSquared(P, Q) < R * R) return true; return false; };
	FHitResult H; FCollisionQueryParams Q(SCENE_QUERY_STAT(TwyLight), true);
	auto Put = [&](UInstancedStaticMeshComponent* K, const FVector2f& P, const FVector2f& Dir)
	{
		FVector At = FTerminalPlan::ToWorld(P.X, 0.f, P.Y);
		if (GetWorld()->LineTraceSingleByChannel(H, At + FVector(0, 0, 3000.f), At - FVector(0, 0, 3000.f), ECC_Visibility, Q)) At.Z = H.ImpactPoint.Z;
		const FVector W = FTerminalPlan::ToWorld(Dir.X, 0.f, Dir.Y);
		const int32 Ix = K->AddInstance(FTransform(FRotator(0.f, FMath::RadiansToDegrees(FMath::Atan2(W.Y, W.X)) - 90.f, 0.f), At), true);
		K->SetCustomDataValue(Ix, 0, 1.f, false);
	};
	int32 NE = 0, NC = 0;
	for (const FAirfieldData::FTwy& T : F.Taxiways)
	{
		const bool bCurve = T.Kind == TEXT("curve"), bLane = T.Kind == TEXT("taxilane");
		for (int32 i = 0; i + 1 < T.Pts.Num(); ++i)
		{
			const FVector2f A = T.Pts[i], B = T.Pts[i + 1]; const float L = FVector2f::Distance(A, B);
			if (L < 0.1f) continue;
			const FVector2f Dir = (B - A) / L, N(-Dir.Y, Dir.X);
			// the green centreline (on taxilanes too), never on the runway
			{
				const float Gap = bCurve ? 7.5f : 30.f; const int32 n = FMath::Max(1, FMath::CeilToInt(L / Gap));
				for (int32 k = 0; k <= n; ++k)
				{
					const FVector2f P = A + Dir * (L * k / n);
					if (OnRunway(P, 0.f) || Taken(DoneC, P, bCurve ? 4.f : 10.f)) continue;
					Put(Centre, P, Dir); DoneC.Add(P); ++NC;
				}
			}
			// the blue edges (taxilanes are edged by their aprons: none), both sides, skipping where other paving joins
			if (bLane) continue;
			const float Gap = bCurve ? 15.f : 50.f; const int32 n = FMath::Max(1, FMath::CeilToInt(L / Gap));
			for (const float S : {-1.f, 1.f})
				for (int32 k = 0; k <= n; ++k)
				{
					const FVector2f P = A + Dir * (L * k / n) + N * (S * (T.W * 0.5f + 0.75f));   // (75 cm out from the paving's edge)
					if (OnRunway(P, 1.f) || OnApron(P, 1.f) || F.OnRemote(P, 0.5f) || InsideTaxiway(P) || Taken(DoneE, P, 8.f)) continue;
					Put(Edge, P, Dir); DoneE.Add(P); ++NE;
				}
		}
	}
	// the remote stands' pads (worked out with their outlines: Tools/make_remote_stands.py)
	for (const FAirfieldData::FRemote::FLight& L : F.Remote.Lights)
		if (!Taken(DoneE, L.At, 6.f)) { Put(Edge, L.At, L.Dir); DoneE.Add(L.At); ++NE; }
	Edge->MarkRenderStateDirty(); Centre->MarkRenderStateDirty();
	ADP_LOG(TEXT("Taxiway lights: %d blue edge, %d green centreline"), NE, NC);
	PlaceRunways(Rwys, [&InsideTaxiway](const FVector2f& P) { return InsideTaxiway(P); });
}

void AAirfieldLights::Tick(float Dt)
{
	ADP_PERF_SCOPE("the airfield lights (flashers each frame, PAPI 20/s, levels 2/s)", 1.f);
	Super::Tick(Dt);
	const double Now = FPlatformTime::Seconds();   // (real time: the flashers and PAPI never run at 60x)
	UpdateFlashers();
	if (Now >= NextPapi) { NextPapi = Now + 0.05; UpdatePapi(); }
	if (Now < NextSlow) return;
	NextSlow = Now + 0.5;
	// on at dusk like the masts (and all day in fog or storms); by day they burn too, far weaker than the sun
	static TWeakObjectPtr<ADirectionalLight> Sun;
	if (!Sun.IsValid()) Sun = Cast<ADirectionalLight>(UGameplayStatics::GetActorOfClass(this, ADirectionalLight::StaticClass()));
	const float El = Sun.IsValid() ? -Sun->GetActorRotation().Pitch : 30.f;
	const bool bLowVis = ASunClock::Theme == 4 || ASunClock::Theme == 6;
	const float Night = bLowVis ? 1.f : 1.f - FMath::SmoothStep(-8.f, 4.f, El);
	const float Want = 0.12f + 0.88f * Night;
	if (FMath::Abs(Want - Level) < 0.01f) return;
	Level = Want;
	for (int32 i = 0; i < Lenses.Num(); ++i) if (Lenses[i]) Lenses[i]->SetScalarParameterValue(TEXT("Glow"), LensGlow[i] * Level);
	// the lamp lights (threshold bars, approach crossbars): only after dusk, never by day
	const float LampK = FMath::Clamp((Level - 0.12f) / 0.88f, 0.f, 1.f);
	for (int32 i = 0; i < Lamps.Num(); ++i) if (Lamps[i]) { Lamps[i]->SetIntensity(LampBase[i] * LampK); Lamps[i]->SetVisibility(LampK > 0.02f); }
}

#pragma region Runway lights

// both runways from Data/airfield.json ("runway", "runway2": x0, x1, y, w, ends [{id, x, dir, disp}]). RWY 1's paving
// is the airfield's own (a site may move it: FAirfieldData); its ends snap to that paving.
TArray<AAirfieldLights::FRwy> AAirfieldLights::ReadRunways(const FAirfieldData& F)
{
	TArray<FRwy> Out;
	FString Path = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("Data/airfield.json"));
	if (!FPaths::FileExists(Path)) Path = FPaths::Combine(FPaths::ProjectDir(), TEXT("Data/airfield.json"));
	FString Txt; TSharedPtr<FJsonObject> Root;
	if (FFileHelper::LoadFileToString(Txt, *Path)) { TSharedRef<TJsonReader<>> Rd = TJsonReaderFactory<>::Create(Txt); FJsonSerializer::Deserialize(Rd, Root); }
	if (!Root.IsValid()) ADP_WARN(TEXT("Runway lights: %s could not be read - RWY 1 from the airfield's data only"), *Path);
	for (int32 n = 0; n < 2; ++n)
	{
		const TCHAR* Key = n == 0 ? TEXT("runway") : TEXT("runway2");
		const TSharedPtr<FJsonObject>* J = nullptr;
		FRwy R;
		if (Root.IsValid() && Root->TryGetObjectField(Key, J) && J && J->IsValid())
		{
			const FJsonObject& O = **J; double V = 0;
			O.TryGetStringField(TEXT("id"), R.Id);
			if (O.TryGetNumberField(TEXT("x0"), V)) R.X0 = V;
			if (O.TryGetNumberField(TEXT("x1"), V)) R.X1 = V;
			if (O.TryGetNumberField(TEXT("y"), V)) R.Y = V;
			if (O.TryGetNumberField(TEXT("w"), V)) R.W = V;
			const TArray<TSharedPtr<FJsonValue>>* Es = nullptr;
			if (O.TryGetArrayField(TEXT("ends"), Es))
				for (const TSharedPtr<FJsonValue>& EV : *Es)
				{
					const TSharedPtr<FJsonObject> E = EV.IsValid() ? EV->AsObject() : nullptr; if (!E.IsValid()) continue;
					FRwyEnd End; E->TryGetStringField(TEXT("id"), End.Id);
					if (E->TryGetNumberField(TEXT("x"), V)) End.X = V;
					if (E->TryGetNumberField(TEXT("dir"), V)) End.Dir = V < 0 ? -1.f : 1.f;
					if (E->TryGetNumberField(TEXT("disp"), V)) End.Disp = FMath::Max(0.f, (float)V);
					R.Ends.Add(End);
				}
		}
		else if (n == 1) { ADP_LOG(TEXT("Runway lights: no \"runway2\" in airfield.json - RWY 1 lit only")); continue; }
		else R.Id = TEXT("RWY 1");
		if (n == 0) { R.X0 = F.RwyX0; R.X1 = F.RwyX1; R.Y = F.RwyY; R.W = F.RwyW; }
		if (FMath::Abs(R.X1 - R.X0) < 300.f || R.W < 10.f) { ADP_WARN(TEXT("Runway lights: %s is too short or narrow in airfield.json (x0 %.0f x1 %.0f w %.0f) - not lit"), *R.Id, R.X0, R.X1, R.W); continue; }
		// one end at each extremity, landing inwards (a missing one: no displacement)
		const float Lo = FMath::Min(R.X0, R.X1), Hi = FMath::Max(R.X0, R.X1);
		FRwyEnd ELo, EHi; ELo.Dir = 1.f; ELo.X = Lo; EHi.Dir = -1.f; EHi.X = Hi; ELo.Id = R.Id + TEXT(" W"); EHi.Id = R.Id + TEXT(" E");
		for (const FRwyEnd& E : R.Ends) { FRwyEnd& T = E.Dir > 0 ? ELo : EHi; T.Id = E.Id; T.Disp = E.Disp; }
		R.Ends = {ELo, EHi};
		Out.Add(R);
	}
	return Out;
}

// the ground under a plan point (world cm); trees and other instanced things are looked through
float AAirfieldLights::GroundZ(const FVector2f& P, bool* bHit) const
{
	const FVector At = FTerminalPlan::ToWorld(P.X, 0.f, P.Y);
	FCollisionQueryParams Q(SCENE_QUERY_STAT(RwyLight), true); Q.AddIgnoredActor(this);
	FHitResult H;
	FVector From = At + FVector(0, 0, 8000.f);
	for (int32 i = 0; i < 6; ++i)
	{
		if (!GetWorld()->LineTraceSingleByChannel(H, From, At - FVector(0, 0, 30000.f), ECC_Visibility, Q)) break;
		if (Cast<UInstancedStaticMeshComponent>(H.GetComponent())) { Q.AddIgnoredComponent(H.GetComponent()); continue; }
		if (bHit) *bHit = true;
		return H.ImpactPoint.Z;
	}
	if (bHit) *bHit = false;
	return At.Z;
}

// one instanced Nanite list per fitting (and colour pair); its lenses' glow follows the day (nullptr: not imported)
UInstancedStaticMeshComponent* AAirfieldLights::List(const FString& Mesh, const FString& Name)
{
	if (TObjectPtr<UInstancedStaticMeshComponent>* Had = RwyLists.Find(Name)) return *Had;
	UStaticMesh* M = ADPKeep(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/AirfieldLights/%s.%s"), *Mesh, *Mesh)));
	UInstancedStaticMeshComponent* K = nullptr;
	if (M)
	{
		K = NewObject<UInstancedStaticMeshComponent>(this, FName(*Name));
		K->SetupAttachment(GetRootComponent()); K->SetStaticMesh(M);
		K->SetCollisionEnabled(ECollisionEnabled::NoCollision); K->SetCastShadow(false);
		K->SetNumCustomDataFloats(1);
		K->RegisterComponent();
		for (int32 Slot = 0; Slot < K->GetNumMaterials(); ++Slot)
			if (UMaterialInterface* L = K->GetMaterial(Slot))
			{
				float G = 0.f;   // (only the lit lenses have a Glow; a blank side "0" is plain dark metal)
				if (!L->GetScalarParameterValue(FHashedMaterialParameterInfo(TEXT("Glow")), G)) continue;
				UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(L, this); K->SetMaterial(Slot, D);
				Lenses.Add(D); LensGlow.Add(G);
				if (Level >= 0.f) D->SetScalarParameterValue(TEXT("Glow"), G * Level);
			}
	}
	RwyLists.Add(Name, K);   // (a miss is remembered too: logged once in PlaceRunways)
	return K;
}

void AAirfieldLights::PlaceRunways(const TArray<FRwy>& Rwys, const TFunctionRef<bool(const FVector2f&)>& JoinsTaxiway)
{
	int32 NEdge = 0, NThr = 0, NEnd = 0, NCl = 0, NTdz = 0, NBar = 0, NInsetAppr = 0, NFlash = 0, NPapi = 0, NNoGround = 0, NTall = 0;
	TSet<FString> MissingMeshes;
	auto PutOne = [this](UInstancedStaticMeshComponent* K, const FVector& At, const FVector2f& Dir, const FVector& Scale) -> int32
	{
		const FVector W = FTerminalPlan::ToWorld(Dir.X, 0.f, Dir.Y);
		const int32 Ix = K->AddInstance(FTransform(FRotator(0.f, FMath::RadiansToDegrees(FMath::Atan2(W.Y, W.X)) - 90.f, 0.f), At, Scale), true);
		K->SetCustomDataValue(Ix, 0, 1.f, false);
		return Ix;
	};
	auto GroundPt = [&](const FVector2f& P)
	{
		bool b = false; const float Z = GroundZ(P, &b); if (!b) ++NNoGround;
		const FVector W = FTerminalPlan::ToWorld(P.X, 0.f, P.Y); return FVector(W.X, W.Y, Z);
	};
	auto GetList = [&](const FString& Mesh) -> UInstancedStaticMeshComponent*
	{
		UInstancedStaticMeshComponent* K = List(Mesh, Mesh);
		if (!K && !MissingMeshes.Contains(Mesh)) MissingMeshes.Add(Mesh);
		return K;
	};
	// a bidirectional fitting: colour CA seen from plan -x (landing towards +x), CB from +x; '0' = no lens that way.
	// Its LensF faces the mesh +Y, turned towards Dir: the variant "<CA><CB>" faces -x, else "<CB><CA>" faces +x.
	auto PutTwo = [&](const TCHAR* Fit, TCHAR CA, TCHAR CB, const FVector2f& P, int32& Count)
	{
		const FString A = FString::Printf(TEXT("%s_%c%c"), Fit, CA, CB), B = FString::Printf(TEXT("%s_%c%c"), Fit, CB, CA);
		UInstancedStaticMeshComponent* K = List(A, A);
		FVector2f Dir(-1.f, 0.f);
		if (!K) { K = List(B, B); Dir = FVector2f(1.f, 0.f); }
		if (!K) { MissingMeshes.Add(A); return; }
		PutOne(K, GroundPt(P), Dir, FVector::OneVector); ++Count;
	};
	auto MakeLamp = [&](const FVector& At, float Candelas, float ReachM, const FLinearColor& LCol)
	{
		if (FParse::Param(FCommandLine::Get(), TEXT("NoLampLights"))) return;   // (-NoLampLights: test, as ABabylonModel::AddLamp)
		UPointLightComponent* L = NewObject<UPointLightComponent>(this);
		L->SetupAttachment(GetRootComponent()); L->SetWorldLocation(At);
		L->SetIntensityUnits(ELightUnits::Candelas); L->SetIntensity(0.f); L->SetLightColor(LCol);
		L->SetAttenuationRadius(ReachM * 100.f); L->SetCastShadows(false);
		L->MaxDrawDistance = 250000.f; L->MaxDistanceFadeRange = 50000.f;   // (the lamp system's distance limit; no flares)
		L->RegisterComponent(); L->SetVisibility(false);
		Lamps.Add(L); LampBase.Add(Candelas);
	};
	UInstancedStaticMeshComponent* ApprBaseK = GetList(TEXT("SM_ApprBase"));
	UInstancedStaticMeshComponent* ApprMastK = GetList(TEXT("SM_ApprMast"));
	UInstancedStaticMeshComponent* ApprBarK = GetList(TEXT("SM_ApprBar"));
	Flash = GetList(TEXT("SM_ApprFlash"));
	UInstancedStaticMeshComponent* PapiBox = GetList(TEXT("SM_PapiBox"));
	PapiRed = GetList(TEXT("SM_PapiLens_R")); PapiWhite = GetList(TEXT("SM_PapiLens_W"));

	for (const FRwy& R : Rwys)
	{
		const float Lo = FMath::Min(R.X0, R.X1), Hi = FMath::Max(R.X0, R.X1), Len = Hi - Lo, HalfW = R.W * 0.5f;
		const FRwyEnd& ELo = R.Ends[0]; const FRwyEnd& EHi = R.Ends[1];
		const float ThrLo = Lo + ELo.Disp, ThrHi = Hi - EHi.Disp;
		auto OnPaving = [&](const FVector2f& P) { return P.X >= Lo && P.X <= Hi && FMath::Abs(P.Y - R.Y) <= HalfW; };

		// edge lights: <= 60 m apart, 1.5 m out on the shoulder; seen landing one way: red before that way's displaced
		// threshold, yellow the last 600 m, else white. Inset (flush) where a taxiway joins the runway.
		{
			const int32 n = FMath::CeilToInt(Len / 60.f);
			for (int32 k = 0; k <= n; ++k)
			{
				const float X = Lo + Len * k / n;
				const TCHAR CA = X < ThrLo - 0.5f ? 'R' : (Hi - X < 600.f ? 'Y' : 'W');   // (seen landing towards +x)
				const TCHAR CB = X > ThrHi + 0.5f ? 'R' : (X - Lo < 600.f ? 'Y' : 'W');   // (seen landing towards -x)
				for (const float S : {-1.f, 1.f})
				{
					const FVector2f P(X, R.Y + S * (HalfW + 1.5f));
					PutTwo(JoinsTaxiway(P) ? TEXT("SM_RwyInset") : TEXT("SM_RwyEdge"), CA, CB, P, NEdge);
				}
			}
		}
		// threshold (green, towards the approach) and runway end (red, towards the runway) bars, inset across the width
		for (const FRwyEnd& E : R.Ends)
		{
			const float D = E.Dir, Thr = E.X + D * E.Disp;
			const bool bLo = D > 0;
			const int32 nT = FMath::FloorToInt((R.W - 3.f) / 3.f);   // (3 m apart, ICAO precision approach runway)
			for (int32 k = 0; k <= nT; ++k)
			{
				const FVector2f P(Thr + D * 0.6f, R.Y - HalfW + 1.5f + 3.f * k);
				if (E.Disp < 1.f) { PutTwo(TEXT("SM_RwyInset"), bLo ? 'G' : 'R', bLo ? 'R' : 'G', P, NThr); continue; }   // (threshold = end)
				PutTwo(TEXT("SM_RwyInset"), bLo ? 'G' : '0', bLo ? '0' : 'G', P, NThr);
			}
			if (E.Disp >= 1.f)   // the runway's end for the other way, at this extremity: red, <= 6 m apart
			{
				const int32 nE = FMath::CeilToInt((R.W - 3.f) / 6.f);
				for (int32 k = 0; k <= nE; ++k)
					PutTwo(TEXT("SM_RwyInset"), bLo ? '0' : 'R', bLo ? 'R' : '0', FVector2f(E.X + D * 0.6f, R.Y - HalfW + 1.5f + (R.W - 3.f) * k / nE), NEnd);
			}
			MakeLamp(GroundPt(FVector2f(Thr + D * 2.f, R.Y)) + FVector(0, 0, 150.f), 900.f, 40.f, FLinearColor(0.15f, 1.f, 0.3f));
		}
		// centreline: 15 m, 60 cm off the centre line (ICAO allows it: clear of the approach barrettes); seen landing one
		// way: white, red/white alternating from 900 m before that way's runway end, red the last 300 m
		{
			auto ClColour = [](float Rem, int32 k) -> TCHAR { return Rem < 300.f ? 'R' : (Rem < 900.f ? ((k & 1) ? 'W' : 'R') : 'W'); };
			int32 k = 0;
			for (float X = Lo + 7.5f; X <= Hi - 7.4f; X += 15.f, ++k)
				PutTwo(TEXT("SM_RwyInsetS"), ClColour(Hi - X, k), ClColour(X - Lo, k), FVector2f(X, R.Y + 0.6f), NCl);
		}
		// touchdown zone: from 60 m past each threshold to 900 m, every 60 m a pair of 3-light barrettes (innermost lights
		// 18 m apart, 1.5 m spacing), white towards the approach
		for (const FRwyEnd& E : R.Ends)
		{
			const float D = E.Dir, Thr = E.X + D * E.Disp; const bool bLo = D > 0;
			for (float S = 60.f; S <= 900.f; S += 60.f)
				for (const float Side : {-1.f, 1.f})
					for (int32 j = 0; j < 3; ++j)
						PutTwo(TEXT("SM_RwyInsetS"), bLo ? 'W' : '0', bLo ? '0' : 'W', FVector2f(Thr + D * S, R.Y + Side * (9.f + 1.5f * j)), NTdz);
		}
		// CAT I approach lights: 900 m of 4 m barrettes every 30 m on the extended centre line, a 30 m crossbar at 300 m,
		// lamps in one plane 60 cm over the threshold where the ground lets them (frangible masts, >= 0.9 m); inset on the
		// runway's own paving (before a displaced threshold); sequenced flashers from 900 m in to 330 m, outermost first
		for (const FRwyEnd& E : R.Ends)
		{
			const float D = E.Dir, Thr = E.X + D * E.Disp; const bool bLo = D > 0;
			const float ThrZ = GroundZ(FVector2f(Thr, R.Y));
			const FVector2f Face(-D, 0.f);   // (lenses towards the approaching aircraft)
			FFlashRun FlRun; FlRun.First = Flash ? Flash->GetInstanceCount() : 0;
			for (float S = 900.f; S >= 29.f; S -= 30.f)
			{
				const float X = Thr - D * S;
				TArray<float> Offs = {0.f};
				if (FMath::IsNearlyEqual(S, 300.f)) Offs.Append({-4.6f, 4.6f, -8.9f, 8.9f, -13.2f, 13.2f});
				for (const float Off : Offs)
				{
					const FVector2f P(X, R.Y + Off);
					if (OnPaving(P))
					{
						for (int32 j = -2; j <= 2; ++j) PutTwo(TEXT("SM_RwyInsetS"), bLo ? 'W' : '0', bLo ? '0' : 'W', FVector2f(X, R.Y + Off + j), NInsetAppr);
						continue;
					}
					if (!ApprBaseK || !ApprMastK || !ApprBarK) continue;
					const FVector G = GroundPt(P);
					float Top = ThrZ + 60.f - 38.f;   // (the mast's top: the lamps' centres sit 38 cm over it)
					Top = FMath::Max(Top, G.Z + 90.f);
					if (Top > G.Z + 2000.f) { Top = G.Z + 2000.f; ++NTall; }
					PutOne(ApprBaseK, G, Face, FVector::OneVector);
					PutOne(ApprMastK, G + FVector(0, 0, 20.f), Face, FVector(1.f, 1.f, (Top - 2.f - (G.Z + 20.f)) / 100.f));
					PutOne(ApprBarK, FVector(G.X, G.Y, Top), Face, FVector::OneVector); ++NBar;
					if (Off == 0.f && S > 315.f && Flash) { Flash->SetCustomDataValue(PutOne(Flash, FVector(G.X, G.Y, Top), Face, FVector::OneVector), 0, 0.f, false); ++FlRun.Num; ++NFlash; }
					if (Off == 0.f && FMath::IsNearlyEqual(S, 300.f)) MakeLamp(FVector(G.X, G.Y, Top + 60.f), 1500.f, 35.f, FLinearColor(1.f, 0.92f, 0.8f));
				}
			}
			if (FlRun.Num) { FlashRuns.Add(FlRun); FlashLit.Add(INDEX_NONE); }
		}
		// PAPI: four units on the left (the right if a taxiway is there), first 15 m from the runway's edge, 9 m apart,
		// 300 m past the threshold; set 3 deg 30', 3 deg 10', 2 deg 50', 2 deg 30' from the runway outwards (3 deg slope)
		if (PapiBox && PapiRed && PapiWhite)
			for (const FRwyEnd& E : R.Ends)
			{
				const float D = E.Dir, X = E.X + D * (E.Disp + 300.f);
				float Side = D;   // (plan +y is the pilot's left landing towards +x: plan y is world -y)
				auto Blocked = [&](float Sd) { for (int32 b = 0; b < 4; ++b) if (JoinsTaxiway(FVector2f(X, R.Y + Sd * (HalfW + 15.f + 9.f * b)))) return true; return false; };
				if (Blocked(Side)) { ADP_LOG(TEXT("Runway lights: %s PAPI moved to the right - a taxiway on the left"), *E.Id); Side = -Side; }
				const float Angles[4] = {3.5f, 3.f + 10.f / 60.f, 2.f + 50.f / 60.f, 2.5f};
				for (int32 b = 0; b < 4; ++b)
				{
					const FVector G = GroundPt(FVector2f(X, R.Y + Side * (HalfW + 15.f + 9.f * b)));
					PutOne(PapiBox, G, FVector2f(-D, 0.f), FVector::OneVector);
					FPapi Pp; Pp.At = G + FVector(0, 0, 66.f); Pp.Angle = Angles[b];
					Pp.Approach = FVector2f(-D, 0.f);
					Pp.Red = PutOne(PapiRed, G, FVector2f(-D, 0.f), FVector::OneVector);
					Pp.White = PutOne(PapiWhite, G, FVector2f(-D, 0.f), FVector(0.001f));
					Papis.Add(Pp); ++NPapi;
				}
			}
	}
	for (TPair<FString, TObjectPtr<UInstancedStaticMeshComponent>>& L : RwyLists) if (L.Value) L.Value->MarkRenderStateDirty();
	if (MissingMeshes.Num()) ADP_WARN(TEXT("Runway lights: fittings not imported (Tools/import_runway_lights.py): %s"), *FString::Join(MissingMeshes.Array(), TEXT(", ")));
	ADP_LOG(TEXT("Runway lights on %d runways: %d edge, %d threshold, %d end, %d centreline, %d touchdown zone, %d approach barrettes (+%d inset), %d flashers, %d PAPI units, %d lamp lights; %d points without ground under them, %d masts cut to 20 m"),
		Rwys.Num(), NEdge, NThr, NEnd, NCl, NTdz, NBar, NInsetAppr, NFlash, NPapi, Lamps.Num(), NNoGround, NTall);
}

// the PAPI as the camera sees it: each unit white above its angle, red below; dark outside its beam (+-12 deg)
void AAirfieldLights::UpdatePapi()
{
	if (!Papis.Num() || !PapiRed || !PapiWhite) return;
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || !PC->PlayerCameraManager) return;
	const FVector C = PC->PlayerCameraManager->GetCameraLocation();
	bool bDirty = false;
	for (FPapi& P : Papis)
	{
		const FVector V = C - P.At; const FVector2D H(V.X, V.Y);
		const FVector A3 = FTerminalPlan::ToWorld(P.Approach.X, 0.f, P.Approach.Y).GetSafeNormal();
		const double Along = H.X * A3.X + H.Y * A3.Y, Across = FMath::Abs(H.X * A3.Y - H.Y * A3.X);
		const bool bInBeam = Along > 100.0 && Across < Along * 0.2126;   // (tan 12 deg)
		const double Elev = FMath::RadiansToDegrees(FMath::Atan2(V.Z, H.Size()));
		const int8 Want = !bInBeam ? 2 : (Elev > P.Angle ? 1 : 0);
		if (Want == P.Shown) continue;
		P.Shown = Want; bDirty = true;
		FTransform T; PapiRed->GetInstanceTransform(P.Red, T, true);
		T.SetScale3D(FVector(Want == 1 ? 0.001f : 1.f)); PapiRed->UpdateInstanceTransform(P.Red, T, true, false, true);
		T.SetScale3D(FVector(Want == 1 ? 1.f : 0.001f)); PapiWhite->UpdateInstanceTransform(P.White, T, true, false, true);
		PapiRed->SetCustomDataValue(P.Red, 0, Want == 0 ? 1.f : 0.f, false);
	}
	if (bDirty) { PapiRed->MarkRenderStateDirty(); PapiWhite->MarkRenderStateDirty(); }
}

// the sequenced flashers: twice a second a flash runs from the outermost barrette in towards the threshold (20 ms
// each), after dusk and in low visibility
void AAirfieldLights::UpdateFlashers()
{
	if (!Flash || !FlashRuns.Num()) return;
	const bool bOn = Level > 0.35f;
	const double Phase = FMath::Fmod(FPlatformTime::Seconds(), 0.5);
	bool bDirty = false;
	for (int32 r = 0; r < FlashRuns.Num(); ++r)
	{
		const FFlashRun& FRn = FlashRuns[r];
		const int32 Step = FMath::FloorToInt(Phase / 0.02);
		const int32 Want = bOn && Step < FRn.Num ? FRn.First + Step : INDEX_NONE;
		if (Want == FlashLit[r]) continue;
		if (FlashLit[r] != INDEX_NONE) Flash->SetCustomDataValue(FlashLit[r], 0, 0.f, false);
		if (Want != INDEX_NONE) Flash->SetCustomDataValue(Want, 0, 1.f, false);
		FlashLit[r] = Want; bDirty = true;
	}
	if (bDirty) Flash->MarkRenderStateDirty();
}

#pragma endregion
