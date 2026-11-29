// The terminal's CCTV (TerminalCctv.h; docs/CCTV-Plan.md).
#include "TerminalCctv.h"
#include "TerminalPlan.h"
#include "ADPLog.h"
#include "ADPKeep.h"
#include "PerfLog.h"
#include "Sim/ADPSim.h"
#include "Sim/ADPBoards.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "CanvasItem.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "ContentStreaming.h"
#include "Engine/OverlapResult.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

TWeakObjectPtr<ATerminalCctv> ATerminalCctv::Current;

namespace
{
	// the mount, as real airport PTZ domes hang (metres -> cm): a PTZ dome of about 24 cm (the jetway dome at 1.6x), on a
	// wall arm 30 cm out from the wall, about 3.2 m up (2.8 - 3.5 m), its arm at least 40-60 cm under the ceiling
	constexpr float CctvDomeScale = 1.6f;
	constexpr float CctvArmOut = 30.f;          // wall face to the dome's middle
	constexpr float CctvArmSide = 5.f;          // the arm's square section
	constexpr float CctvUp = 320.f, CctvUpMin = 280.f, CctvUpMax = 350.f, CctvCeilClear = 50.f, CctvCeilClearMin = 40.f;
	constexpr float CctvFlatCos = 0.99984770f;  // cos 1 deg: the wall's face within 1 degree of the same plane
	constexpr float CctvUprightSin = 0.01745241f;   // sin 1 deg: the face's normal horizontal within 1 degree
	constexpr float CctvLensR = 0.055f * 100.f * CctvDomeScale;   // the dome's glass half sphere
	constexpr float CctvLensZ = 0.034f * 100.f * CctvDomeScale;   // its middle under the plate

	const FCollisionQueryParams& CctvQuery()
	{
		static FCollisionQueryParams Q(SCENE_QUERY_STAT(TerminalCctv), true);
		return Q;
	}
	bool CctvIsGlass(const FHitResult& H)
	{
		int32 Sec = 0;
		UMaterialInterface* Mi = H.GetComponent() ? H.GetComponent()->GetMaterialFromCollisionFaceIndex(H.FaceIndex, Sec) : nullptr;
		const FString Mn = Mi ? Mi->GetName() : FString();
		return Mn.Contains(TEXT("glass"), ESearchCase::IgnoreCase) || Mn.Contains(TEXT("window"), ESearchCase::IgnoreCase);
	}
	bool CctvSolid(const FHitResult& H) { return H.GetActor() == nullptr || !H.GetActor()->IsA<APawn>(); }
	FVector CctvDir(float WorldYaw, float PitchDeg)
	{
		return FRotator(PitchDeg, WorldYaw, 0.f).Vector();
	}
}

ATerminalCctv::ATerminalCctv()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;   // (after the people have moved: the picture shows where they are)
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

ATerminalCctv* ATerminalCctv::Get(const UWorld* W)
{
	ATerminalCctv* C = Current.Get();
	return C && C->GetWorld() == W ? C : nullptr;
}

const TArray<FString>& ATerminalCctv::Categories()
{
	static const TArray<FString> L = {
		TEXT("Entrances"), TEXT("Grand Hall"), TEXT("Security"), TEXT("Airside lobby"), TEXT("Stairs & escalators"),
		TEXT("Lounge & staff"), TEXT("Baggage claim & customs"), TEXT("Arrivals"), TEXT("Baggage hall"), TEXT("Ramp & gate doors"),
		TEXT("Floor 2 landing & food"), TEXT("Gate walkway"), TEXT("Gates"), TEXT("Tax free"), TEXT("Arrivals corridor") };
	return L;
}

#pragma region Placing the cameras

void ATerminalCctv::Build(const FTerminalPlan& Plan)
{
	ADP_PERF_SCOPE("TerminalCctv::Build", 400.f);
	Current = this;
	FString Path = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("Data/cctv.json"));
	if (!FPaths::FileExists(Path)) Path = FPaths::Combine(FPaths::ProjectDir(), TEXT("Data/cctv.json"));
	FString Text; TSharedPtr<FJsonObject> Root;
	if (!FFileHelper::LoadFileToString(Text, *Path) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) || !Root.IsValid())
	{ ADP_ERROR(TEXT("CCTV: no camera list at %s (python Tools/make_cctv_blueprint.py --json)"), *Path); return; }

	UStaticMesh* DomeM = ADPKeep(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/JetwayCamera/SM_JwCamDome.SM_JwCamDome")));
	UStaticMesh* CubeM = ADPKeep(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	UStaticMesh* CylM = ADPKeep(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
	if (!DomeM || !CubeM || !CylM) { ADP_WARN(TEXT("CCTV: camera meshes missing (dome %d, cube %d, cylinder %d; Tools/import_jetway_camera.py)"), DomeM != nullptr, CubeM != nullptr, CylM != nullptr); return; }
	// the arm and the pole in the dome's own white housing paint (its JwCamBody slot), so nothing has a bare slot
	UMaterialInterface* Body = nullptr;
	for (int32 s = 0; s < DomeM->GetStaticMaterials().Num(); ++s)
		if (DomeM->GetStaticMaterials()[s].MaterialSlotName.ToString().Contains(TEXT("Body"))) Body = DomeM->GetMaterial(s);
	if (!Body) { Body = DomeM->GetMaterial(0); ADP_WARN(TEXT("CCTV: the dome has no JwCamBody slot - its first material on the arms")); }
	auto MakeK = [this](UStaticMesh* Me, UMaterialInterface* Mat, const TCHAR* Nm)
	{
		UInstancedStaticMeshComponent* K = NewObject<UInstancedStaticMeshComponent>(this, Nm);
		K->SetStaticMesh(Me); K->SetMobility(EComponentMobility::Movable); K->SetupAttachment(RootComponent);
		if (Mat) K->SetMaterial(0, Mat);
		K->SetCollisionEnabled(ECollisionEnabled::NoCollision); K->SetCastShadow(true);
		K->SetCullDistances(0, 6000); K->RegisterComponent(); return K;
	};
	Domes = MakeK(DomeM, nullptr, TEXT("CctvDomes"));
	Arms = MakeK(CubeM, Body, TEXT("CctvArms"));
	Poles = MakeK(CylM, Body, TEXT("CctvPoles"));

	int32 NWall = 0, NCeil = 0, NFail = 0, NMoved = 0;
	for (const TSharedPtr<FJsonValue>& V : Root->GetArrayField(TEXT("cameras")))
	{
		const TSharedPtr<FJsonObject> O = V->AsObject(); if (!O) continue;
		FCctvCam C;
		C.Id = (int32)O->GetNumberField(TEXT("id")); C.Floor = (int32)O->GetNumberField(TEXT("floor"));
		C.PlanX = (float)O->GetNumberField(TEXT("x")); C.PlanZ = (float)O->GetNumberField(TEXT("z")); C.PlanYaw = (float)O->GetNumberField(TEXT("yaw"));
		C.Name = O->GetStringField(TEXT("name")); C.Category = O->GetStringField(TEXT("category"));
		C.HomeYaw = -C.PlanYaw;   // (plan north is world -Y: plan degrees anticlockwise from east, world yaw clockwise)
		if (!Categories().Contains(C.Category)) ADP_WARN(TEXT("CCTV: camera %d has an unknown group '%s'"), C.Id, *C.Category);
		if (Place(C, Plan))
		{
			(C.bCeiling ? NCeil : NWall)++;
			const FVector P = C.Mount;
			ADP_LOG(TEXT("CCTV %02d %s: %s at plan (%.1f, %.1f) %.2f m up on floor %d, looking %.0f deg; %.1f m from the plan spot"),
				C.Id, *C.Name, C.bCeiling ? TEXT("ceiling pole") : TEXT("wall arm"), P.X / 100.f, -P.Y / 100.f, (P.Z - Plan.FloorY(C.Floor) * 100.f) / 100.f, C.Floor, C.PlanYaw, C.Moved);
			if (C.Moved > 3.f) { ++NMoved; ADP_WARN(TEXT("CCTV %02d %s: moved %.1f m from its plan spot (%.1f, %.1f) - no flat wall nearer"), C.Id, *C.Name, C.Moved, C.PlanX, C.PlanZ); }
		}
		else { ++NFail; ADP_WARN(TEXT("CCTV %02d %s: NOT placed - no flat wall or ceiling near plan (%.1f, %.1f) floor %d"), C.Id, *C.Name, C.PlanX, C.PlanZ, C.Floor); }
		Cams.Add(C);
	}
	Cams.Sort([](const FCctvCam& A, const FCctvCam& B) { return A.Id < B.Id; });
	for (UInstancedStaticMeshComponent* K : {Domes.Get(), Arms.Get(), Poles.Get()}) K->MarkRenderStateDirty();
	ADP_LOG(TEXT("CCTV: %d cameras - %d on wall arms, %d on ceiling poles, %d not placed, %d moved over 3 m"), Cams.Num(), NWall, NCeil, NFail, NMoved);
}

bool ATerminalCctv::FindWall(const FCctvCam& C, const FVector& Spot, float FloorZ, float CeilZ, float MountZ, FVector& BestP, FVector& BestN) const
{
	UWorld* W = GetWorld();
	const FVector D = CctvDir(C.HomeYaw, 0.f);
	float Best = 1e9f;
	// one face: upright and flat over the arm's plate (and down the wall below it), not glass, the arm and the dome clear
	// of everything, and the camera's look not blocked by the wall it is on or something right in front of it
	auto Try = [&](const FHitResult& H, const FVector& RayDir)
	{
		if (!CctvSolid(H) || FMath::Abs(H.ImpactNormal.Z) > CctvUprightSin || FVector::DotProduct(H.ImpactNormal, RayDir) > -0.05f) return;
		const FVector N = FVector(H.ImpactNormal.X, H.ImpactNormal.Y, 0.f).GetSafeNormal();
		const float Face = FVector::DotProduct(N, D);
		if (Face < 0.2f) return;   // (the wall must face the way the camera looks: at most ~78 degrees off)
		const FVector P(H.ImpactPoint.X, H.ImpactPoint.Y, MountZ);
		const float Score = FVector::Dist2D(P, Spot) / 100.f + 2.f * (1.f - Face);
		if (Score >= Best) return;
		if (CctvIsGlass(H)) return;
		const FVector T = FVector::CrossProduct(FVector::UpVector, N);
		// flat: the plate's corners and the wall 1.2 m under it on the same plane, the same way (1 degree)
		for (const FVector2D& O : {FVector2D(-12, 10), FVector2D(12, 10), FVector2D(-12, -12), FVector2D(12, -12), FVector2D(0, -120), FVector2D(0, 0)})
		{
			const FVector A = P + T * O.X + FVector(0, 0, O.Y);
			FHitResult F;
			if (!W->LineTraceSingleByChannel(F, A + N * 30.f, A - N * 30.f, ECC_Visibility, CctvQuery()) || !CctvSolid(F)) return;
			if (FVector::DotProduct(F.ImpactNormal, N) < CctvFlatCos || FMath::Abs(FVector::DotProduct(F.ImpactPoint - P, N)) > 0.5f) return;
		}
		// the arm, the dome and the ceiling clear
		FHitResult F;
		for (const float Zo : {2.5f, -CctvLensZ})
			if (W->LineTraceSingleByChannel(F, FVector(P.X, P.Y, MountZ + Zo) + N * 1.f, FVector(P.X, P.Y, MountZ + Zo) + N * (CctvArmOut + CctvLensR + 10.f), ECC_Visibility, CctvQuery())) return;
		if (W->LineTraceSingleByChannel(F, P + N * CctvArmOut, P + N * CctvArmOut + FVector(0, 0, CctvCeilClearMin + 5.f), ECC_Visibility, CctvQuery())) return;
		// the look: ahead a little down, and 30 degrees either side, at least 2.5 m free
		const FVector L = P + N * CctvArmOut - FVector(0, 0, CctvLensZ);
		for (const FVector2D& Lk : {FVector2D(0, -20), FVector2D(-30, -20), FVector2D(30, -20)})
		{
			const FVector V = CctvDir(C.HomeYaw + Lk.X, Lk.Y);
			if (W->LineTraceSingleByChannel(F, L + V * (CctvLensR + 2.f), L + V * 250.f, ECC_Visibility, CctvQuery()) && CctvSolid(F)) return;
		}
		Best = Score; BestP = P; BestN = N;
	};
	auto Scan = [&](const FVector& O)
	{
		for (int32 k = 0; k < 16; ++k)
		{
			const FVector R = CctvDir(C.HomeYaw + 180.f + k * 22.5f, 0.f);
			FHitResult H;
			if (W->LineTraceSingleByChannel(H, O, O + R * 600.f, ECC_Visibility, CctvQuery())) Try(H, R);
		}
	};
	// from the plan's spot first; only if nothing works there, from spots round it 2.5 m and 5 m away
	const FVector S0(Spot.X, Spot.Y, MountZ);
	Scan(S0);
	for (const float Rr : {250.f, 500.f})
	{
		if (Best < 1e8f) break;
		for (int32 k = 0; k < 8; ++k)
		{
			const FVector O = S0 + CctvDir(k * 45.f, 0.f) * Rr;
			FHitResult H;   // (only a spot reachable from the plan's spot: not inside the next room or a wall)
			if (W->LineTraceSingleByChannel(H, S0, O, ECC_Visibility, CctvQuery()) && CctvSolid(H)) continue;
			Scan(O);
		}
	}
	return Best < 1e8f;
}

bool ATerminalCctv::Place(FCctvCam& C, const FTerminalPlan& Plan)
{
	UWorld* W = GetWorld();
	const FVector Spot = FTerminalPlan::ToWorld(C.PlanX, Plan.FloorY(C.Floor) + 1.6f, C.PlanZ);
	// the real floor and ceiling over the spot (the model's own), the plan's where nothing is hit
	float FloorZ = Plan.FloorY(C.Floor) * 100.f, CeilZ = Plan.CeilY(C.Floor) * 100.f;
	FHitResult H; bool bCeil = false;
	if (W->LineTraceSingleByChannel(H, Spot, Spot - FVector(0, 0, 250.f), ECC_Visibility, CctvQuery()) && CctvSolid(H) && H.ImpactNormal.Z > 0.9f && FMath::Abs(H.ImpactPoint.Z - FloorZ) < 50.f) FloorZ = H.ImpactPoint.Z;   // (not a desk top)
	if (W->LineTraceSingleByChannel(H, Spot, Spot + FVector(0, 0, 900.f), ECC_Visibility, CctvQuery()) && CctvSolid(H) && H.ImpactNormal.Z < -0.9f) { CeilZ = H.ImpactPoint.Z; bCeil = true; }
	float MountZ = FMath::Clamp(FMath::Min(FloorZ + CctvUp, CeilZ - CctvCeilClear - CctvArmSide), FloorZ + CctvUpMin, FloorZ + CctvUpMax);
	if (MountZ + CctvArmSide > CeilZ - CctvCeilClearMin) MountZ = CeilZ - CctvCeilClearMin - CctvArmSide;   // (a low ceiling: stay 40 cm under it)
	if (MountZ < FloorZ + 220.f) { ADP_WARN(TEXT("CCTV %02d: the ceiling is %.2f m over the floor - too low for a camera"), C.Id, (CeilZ - FloorZ) / 100.f); return false; }

	const FVector DomeScale(CctvDomeScale);
	FVector P, N;
	if (FindWall(C, Spot, FloorZ, CeilZ, MountZ, P, N))
	{
		// the plate on the wall (half in it, so no face lies on the wall's face), the arm out to the dome, the dome under it
		const FRotator R = N.Rotation();
		Arms->AddInstance(FTransform(R, P, FVector(0.02f, 0.14f, 0.18f)), true);
		Arms->AddInstance(FTransform(R, P + N * ((CctvArmOut + 3.f) / 2.f) + FVector(0, 0, CctvArmSide / 2.f), FVector((CctvArmOut + 3.f + 2.f) / 100.f, CctvArmSide / 100.f, CctvArmSide / 100.f)), true);
		C.Mount = P + N * CctvArmOut + FVector(0, 0, 1.f);   // (the dome's plate 1 cm up inside the arm)
		C.bCeiling = false;
	}
	else
	{
		// no wall: a drop pole from the ceiling, the dome at the same height
		if (!bCeil) return false;
		FHitResult F;
		const FVector At(Spot.X, Spot.Y, MountZ);
		if (W->SweepSingleByChannel(F, FVector(At.X, At.Y, CeilZ - 40.f), At - FVector(0, 0, CctvLensZ + CctvLensR), FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(CctvLensR * 1.5f), CctvQuery())) return false;
		const float Len = CeilZ - MountZ + 2.f;
		Arms->AddInstance(FTransform(FRotator(0, C.HomeYaw, 0), FVector(At.X, At.Y, CeilZ), FVector(0.14f, 0.14f, 0.02f)), true);
		Poles->AddInstance(FTransform(FRotator::ZeroRotator, FVector(At.X, At.Y, MountZ - 1.f + Len / 2.f), FVector(0.05f, 0.05f, Len / 100.f)), true);
		C.Mount = At;
		C.bCeiling = true;
	}
	C.DomeIx = Domes->AddInstance(FTransform(FRotator(0, C.HomeYaw, 0), C.Mount, DomeScale), true);
	C.Lens = C.Mount - FVector(0, 0, CctvLensZ);
	C.Moved = FVector::Dist2D(C.Mount, Spot) / 100.f;
	C.bPlaced = true;
	return true;
}

#pragma endregion

#pragma region The feed

FCctvCam* ATerminalCctv::Find(int32 Id)
{
	for (FCctvCam& C : Cams) if (C.Id == Id && C.bPlaced) return &C;
	return nullptr;
}

void ATerminalCctv::EnsureRig()
{
	if (!Raw)
	{
		Raw = NewObject<UTextureRenderTarget2D>(this); Raw->RenderTargetFormat = RTF_RGBA8_SRGB; Raw->ClearColor = FLinearColor::Black;
		Raw->InitAutoFormat(ScreenW, ScreenH); Raw->UpdateResourceImmediate(true);
		Out = NewObject<UTextureRenderTarget2D>(this); Out->RenderTargetFormat = RTF_RGBA8_SRGB; Out->ClearColor = FLinearColor::Black;
		Out->InitAutoFormat(ScreenW, ScreenH); Out->UpdateResourceImmediate(true);
	}
	if (!Cap)
	{
		Cap = NewObject<USceneCaptureComponent2D>(this, TEXT("CctvCapture"));
		Cap->SetupAttachment(RootComponent); Cap->SetUsingAbsoluteLocation(true); Cap->SetUsingAbsoluteRotation(true);
		Cap->TextureTarget = Raw; Cap->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
		Cap->bCaptureEveryFrame = false; Cap->bCaptureOnMovement = false; Cap->bAlwaysPersistRenderingState = true;
		Cap->LODDistanceFactor = 1.f;   // (the same detail as the main view: no lower LODs in the feed)
		Cap->ShowFlags.SetMotionBlur(false); Cap->ShowFlags.SetDepthOfField(false);
		// the CCTV look, kept light: a little less colour and contrast, a faint grain, softer corners
		FPostProcessSettings& P = Cap->PostProcessSettings;
		P.bOverride_ColorSaturation = true; P.ColorSaturation = FVector4(0.78f, 0.78f, 0.78f, 1.f);
		P.bOverride_ColorContrast = true; P.ColorContrast = FVector4(0.94f, 0.94f, 0.94f, 1.f);
		P.bOverride_FilmGrainIntensity = true; P.FilmGrainIntensity = 0.18f;
		P.bOverride_VignetteIntensity = true; P.VignetteIntensity = 0.45f;
		P.bOverride_SceneFringeIntensity = true; P.SceneFringeIntensity = 0.6f;
		P.bOverride_BloomIntensity = true; P.BloomIntensity = 0.35f;
		P.bOverride_AutoExposureSpeedUp = true; P.AutoExposureSpeedUp = 6.f;
		P.bOverride_AutoExposureSpeedDown = true; P.AutoExposureSpeedDown = 6.f;
		Cap->PostProcessBlendWeight = 1.f;
		Cap->RegisterComponent();
	}
}

void ATerminalCctv::ViewOf(const FCctvCam& C, FVector& At, FRotator& Rot) const
{
	Rot = FRotator(C.Tilt, C.HomeYaw + C.Pan, 0.f);
	// the picture is taken just outside the dome's glass, the way the head looks (never the dome's own inside)
	At = C.Lens + Rot.Vector() * (CctvLensR + 1.5f);
}

void ATerminalCctv::SetScreenSize(int32 InW, int32 InH)
{
	InW = FMath::Clamp(InW, 320, 3840); InH = FMath::Clamp(InH, 180, 2160);
	if (InW == ScreenW && InH == ScreenH) return;
	ScreenW = InW; ScreenH = InH;
	if (Raw) { Raw->ResizeTarget(ScreenW, ScreenH); Out->ResizeTarget(ScreenW, ScreenH); }
}

bool ATerminalCctv::Watch(int32 Id)
{
	FCctvCam* C = Find(Id);
	if (!C) { ADP_WARN(TEXT("CCTV: no camera %d to watch"), Id); return false; }
	AskedAt = GetWorld()->GetTimeSeconds();
	if (Id == LiveId || Id == PendingId) return true;
	EnsureRig();
	// the switch: the new view's textures and meshes start streaming in now; its pictures are taken behind the old one,
	// and the feed cuts once in a single step when the new one is complete (no pop-in after the cut)
	FVector At; FRotator Ro; ViewOf(*C, At, Ro);
	IStreamingManager::Get().AddViewInformation(At, ScreenW, ScreenW / FMath::Tan(FMath::DegreesToRadians(C->Fov / 2.f)), 1.f, false, 3.f);
	PendingId = Id; PendingFrames = 0;
	ADP_LOG(TEXT("CCTV: switching to camera %d (%s)"), Id, *C->Name);
	return true;
}

void ATerminalCctv::StopWatching()
{
	if (LiveId || PendingId) ADP_LOG(TEXT("CCTV: feed stopped"));
	LiveId = PendingId = 0; bOutValid = false;
	KeepPeopleAnimating(nullptr);
}

void ATerminalCctv::Pan(float D) { if (FCctvCam* C = Find(LiveId)) C->PanTo = FMath::Clamp(C->PanTo + D, -CctvPtz::PanMax, CctvPtz::PanMax); }
void ATerminalCctv::Tilt(float D) { if (FCctvCam* C = Find(LiveId)) C->TiltTo = FMath::Clamp(C->TiltTo + D, CctvPtz::TiltDown, CctvPtz::TiltUp); }
void ATerminalCctv::Zoom(float D) { if (FCctvCam* C = Find(LiveId)) C->FovTo = FMath::Clamp(C->FovTo + D, CctvPtz::FovTele, CctvPtz::FovWide); }

UTexture* ATerminalCctv::Texture()
{
	AskedAt = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	EnsureRig();
	return Out;
}

void ATerminalCctv::TurnDome(const FCctvCam& C)
{
	// the head turns with the picture (the dome's glass is round: its body turns about the plate)
	if (Domes && C.DomeIx != INDEX_NONE)
		Domes->UpdateInstanceTransform(C.DomeIx, FTransform(FRotator(0, C.HomeYaw + C.Pan, 0), C.Mount, FVector(CctvDomeScale)), true, true);
}

void ATerminalCctv::Capture(const FCctvCam& C)
{
	FVector At; FRotator Ro; ViewOf(C, At, Ro);
	Cap->FOVAngle = C.Fov;
	Cap->SetWorldLocationAndRotation(At, Ro);
	// the feed's view counts for streaming as the main view does (textures and meshes at its distance and zoom)
	IStreamingManager::Get().AddViewInformation(At, ScreenW, ScreenW / FMath::Tan(FMath::DegreesToRadians(C.Fov / 2.f)));
	Cap->CaptureScene();
}

void ATerminalCctv::DrawOverlay(const FCctvCam& C)
{
	UCanvas* Cv = nullptr; FVector2D Sz; FDrawToRenderTargetContext Ctx;
	UKismetRenderingLibrary::BeginDrawCanvasToRenderTarget(this, Out, Cv, Sz, Ctx);
	if (!Cv) return;
	FCanvasTileItem Pic(FVector2D::ZeroVector, Raw->GetResource(), Sz, FLinearColor::White);
	Pic.BlendMode = SE_BLEND_Opaque; Cv->DrawItem(Pic);
	UFont* Font = GEngine ? GEngine->GetMediumFont() : nullptr;
	if (Font)
	{
		const float S = Sz.Y / 720.f * 1.25f;
		const FLinearColor Ink(0.93f, 0.95f, 0.97f, 0.95f);
		auto Txt = [&](const FString& T, float X, float Y, bool bRight = false)
		{
			FCanvasTextItem It(FVector2D(X, Y), FText::FromString(T), Font, Ink);
			It.Scale = FVector2D(S); It.EnableShadow(FLinearColor(0, 0, 0, 0.8f), FVector2D(1.5f, 1.5f));
			if (bRight) { float W = 0, H = 0; Cv->StrLen(Font, T, W, H); It.Position.X = X - W * S; }
			Cv->DrawItem(It);
		};
		const float M = 18.f * S, Lh = 22.f * S;
		Txt(FString::Printf(TEXT("CAM %02d  %s"), C.Id, *C.Name.ToUpper()), M, M);
		Txt(FString::Printf(TEXT("FLOOR %d  -  %s"), C.Floor, *C.Category.ToUpper()), M, M + Lh);
		const UADPSim* Sim = UADPSim::Get(this);
		const FDateTime T = Sim && ADPBoards::Live(this) ? ADPBoards::Local(Sim->Now()) : FDateTime::Now();   // (the airport's own clock)
		Txt(T.ToString(TEXT("%d.%m.%Y  %H:%M:%S")), Sz.X - M, M, true);
		// REC: a red dot, slow blink
		const bool bOn = FMath::Fmod(GetWorld()->GetTimeSeconds(), 1.2f) < 0.8f;
		Txt(TEXT("REC"), Sz.X - M, M + Lh, true);
		if (bOn)
		{
			float W = 0, H = 0; Cv->StrLen(Font, TEXT("REC"), W, H);
			FCanvasNGonItem Dot(FVector2D(Sz.X - M - W * S - 12.f * S, M + Lh + H * S * 0.55f), FVector2D(6.f * S), 24, FLinearColor(0.9f, 0.08f, 0.06f, 1.f));
			Cv->DrawItem(Dot);
		}
		const float Zx = FMath::Tan(FMath::DegreesToRadians(CctvPtz::FovWide / 2.f)) / FMath::Tan(FMath::DegreesToRadians(C.Fov / 2.f));
		Txt(FString::Printf(TEXT("PAN %+04.0f   TILT %+03.0f   ZOOM %.1fx"), C.Pan, C.Tilt, Zx), M, Sz.Y - M - Lh);
	}
	UKismetRenderingLibrary::EndDrawCanvasToRenderTarget(this, Ctx);
}

void ATerminalCctv::KeepPeopleAnimating(const FCctvCam* C)
{
	// people only the feed sees: their pose must move (most are set to animate only when rendered, and URO thins far ones
	// out). Every half second the people in the camera's view are set to always tick their pose, until they leave it.
	ADP_PERF_SCOPE("TerminalCctv::KeepPeopleAnimating", 2.f);
	TSet<TWeakObjectPtr<USkeletalMeshComponent>> Now;
	if (C)
	{
		FVector At; FRotator Ro; ViewOf(*C, At, Ro);
		const FVector V = Ro.Vector();
		const float Reach = 4000.f, CosHalf = FMath::Cos(FMath::DegreesToRadians(FMath::Min(C->Fov * 0.75f, 80.f)));
		TArray<FOverlapResult> Hits;
		GetWorld()->OverlapMultiByObjectType(Hits, At + V * Reach * 0.5f, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(Reach * 0.5f));
		TSet<AActor*> Seen;
		for (const FOverlapResult& O : Hits)
		{
			AActor* A = O.GetActor(); if (!A || Seen.Contains(A)) continue; Seen.Add(A);
			const FVector To = A->GetActorLocation() - At;
			if (FVector::DotProduct(To.GetSafeNormal(), V) < CosHalf) continue;
			TArray<USkeletalMeshComponent*> Sk; A->GetComponents(Sk);
			for (USkeletalMeshComponent* S : Sk) Now.Add(S);
		}
	}
	for (auto It = AnimKept.CreateIterator(); It; ++It)
		if (!Now.Contains(It.Key()))
		{
			if (USkeletalMeshComponent* S = It.Key().Get()) { S->VisibilityBasedAnimTickOption = (EVisibilityBasedAnimTickOption)(It.Value() & 0x7f); S->bEnableUpdateRateOptimizations = (It.Value() & 0x80) != 0; }
			It.RemoveCurrent();
		}
	for (const TWeakObjectPtr<USkeletalMeshComponent>& W : Now)
	{
		USkeletalMeshComponent* S = W.Get(); if (!S || AnimKept.Contains(W)) continue;
		AnimKept.Add(W, uint8(S->VisibilityBasedAnimTickOption) | (S->bEnableUpdateRateOptimizations ? 0x80 : 0));
		if (S->VisibilityBasedAnimTickOption > EVisibilityBasedAnimTickOption::AlwaysTickPose) S->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPose;
		S->bEnableUpdateRateOptimizations = false;
	}
}

void ATerminalCctv::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!LiveId && !PendingId) return;
	ADP_PERF_SCOPE("TerminalCctv::Tick", 2.f);
	const float Now = GetWorld()->GetTimeSeconds();
	if (Now - AskedAt > 2.f) { StopWatching(); return; }   // (nobody is looking at it any more)
	// the head's motors: limited speeds, slower when zoomed in (as real PTZ domes, so a close view stays steady)
	if (FCctvCam* C = Find(LiveId))
	{
		const float Prop = FMath::Max(C->Fov / CctvPtz::FovWide, 0.25f);
		const float P0 = C->Pan;
		C->Pan = FMath::FInterpConstantTo(C->Pan, C->PanTo, Dt, CctvPtz::PanSpeed * Prop);
		C->Tilt = FMath::FInterpConstantTo(C->Tilt, C->TiltTo, Dt, CctvPtz::TiltSpeed * Prop);
		C->Fov = FMath::FInterpConstantTo(C->Fov, C->FovTo, Dt, CctvPtz::ZoomSpeed);
		if (P0 != C->Pan) TurnDome(*C);
	}
	AnimClock -= Dt;
	if (AnimClock <= 0.f) { AnimClock = 0.5f; KeepPeopleAnimating(Find(PendingId ? PendingId : LiveId)); }
	CapClock -= Dt;
	if (CapClock > 0.f) return;
	CapClock = 1.f / 20.f;   // (about 20 pictures a second)
	EnsureRig();
	if (PendingId)
	{
		// the new camera's pictures behind the old one: the cut once at least six are taken and streaming has caught up
		// (or after 1.5 s at most)
		if (FCctvCam* C = Find(PendingId)) Capture(*C); else { PendingId = 0; return; }
		++PendingFrames;
		if (PendingFrames >= 6 && (IStreamingManager::Get().GetNumWantingResources() == 0 || PendingFrames >= 30))
		{
			if (FCctvCam* Old = Find(LiveId)) TurnDome(*Old);
			LiveId = PendingId; PendingId = 0;
			if (FCctvCam* C = Find(LiveId)) { DrawOverlay(*C); bOutValid = true; ADP_LOG(TEXT("CCTV: camera %d live after %d pictures"), LiveId, PendingFrames); }
		}
		return;
	}
	if (FCctvCam* C = Find(LiveId)) { Capture(*C); DrawOverlay(*C); bOutValid = true; }
}

void ATerminalCctv::EndPlay(const EEndPlayReason::Type Why)
{
	KeepPeopleAnimating(nullptr);
	if (Current.Get() == this) Current = nullptr;
	Super::EndPlay(Why);
}

#pragma endregion
