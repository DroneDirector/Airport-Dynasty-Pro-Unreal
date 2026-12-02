// Photo mode: set views of the airport, each a picture without the interface, then the game closes.
#include "PhotoTour.h"
#include "TerminalPlan.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "UnrealClient.h"
#include "ShaderCompiler.h"
#include "People.h"
#include "PaxProps.h"
#include "ADPLog.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/PointLight.h"
#include "Engine/GameViewportClient.h"
#include "HighResScreenshot.h"

#pragma region Views
namespace
{
	struct FView { const TCHAR* Name; FVector From, To; }; // plan metres: x, height, z
	const FView Views[] = {
		{TEXT("Terminal_Back"),  FVector(300, 110, 330), FVector(80, 5, 60)},
		{TEXT("Terminal_Front"), FVector(-90, 75, -170), FVector(75, 8, 15)},
		{TEXT("Jetways"),        FVector(58, 12, 120),   FVector(28, 4, 95)},
	};
	constexpr float Settle = 25.f, Each = 6.f;
	// the people pictures: a person 15 m into the Grand Hall, facing the main entrance; each gets 10 s (clothes, hair
	// and textures follow a frame at a time), the full-length picture at 6 s, the face at 9 s
	const FVector PersonAt(78.f, 0.f, 16.f), FullFrom(78.f, 1.05f, 12.6f), FaceFrom(78.f, 1.62f, 15.05f);
	constexpr float PersonEach = 10.f, FullAt = 6.f, FaceAt = 9.f;
}
#pragma endregion

#pragma region Taking the pictures

APhotoTour::APhotoTour()
{
	PrimaryActorTick.bCanEverTick = true;
}

void APhotoTour::Tick(float Dt)
{
	Super::Tick(Dt);
	// wait until every material's shaders are compiled (new materials show a grey stand-in until then)
	if (Shot < 0 && GShaderCompilingManager && GShaderCompilingManager->GetNumRemainingJobs() > 0) { Clock = 0; return; }
	Clock += Dt;
	if (Shot < 0 && !Who.Num())
	{
		FString List;
		if (FParse::Value(FCommandLine::Get(), TEXT("PeopleShots="), List, false)) List.ParseIntoArray(Who, TEXT(","), true);
		if (Who.Num()) ADP_LOG(TEXT("PhotoTour: pictures of %d people"), Who.Num());
	}
	if (Who.Num()) { PeopleTick(); return; }
	const int32 Want = Clock < Settle ? -1 : FMath::FloorToInt((Clock - Settle) / Each);
	if (Want == Shot) return;
	Shot = Want;
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!PC) return;
	if (Shot >= UE_ARRAY_COUNT(Views)) { FGenericPlatformMisc::RequestExit(false); return; }
	// the camera at this view
	const FView& V = Views[Shot];
	const FVector From = FTerminalPlan::ToWorld(V.From.X, V.From.Y, V.From.Z), To = FTerminalPlan::ToWorld(V.To.X, V.To.Y, V.To.Z);
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (ACameraActor* ViewCam = GetWorld()->SpawnActor<ACameraActor>(From, (To - From).Rotation(), P))
	{
		PC->SetViewTargetWithBlend(ViewCam, 0.f);
		// the picture a moment later, once the view has rendered (lighting and streaming settled)
		FTimerHandle T;
		const FString Name = V.Name;
		GetWorldTimerManager().SetTimer(T, [Name]() { FScreenshotRequest::RequestScreenshot(Name, false, false); }, Each * 0.6f, false);
	}
}

#pragma endregion

#pragma region People pictures

// a 16:9 4K picture whatever the window's shape (his screen is 32:9; the window is 1920x1080, rendered at twice that)
void APhotoTour::Shoot(const FString& Name)
{
	FHighResScreenshotConfig& C = GetHighResScreenshotConfig();
	C.SetResolution(3840, 2160);
	C.SetFilename(FPaths::ScreenShotDir() / Name);
	C.bCaptureHDR = false;
	if (GEngine && GEngine->GameViewport && GEngine->GameViewport->Viewport) GEngine->GameViewport->Viewport->TakeHighResScreenShot();
	else FScreenshotRequest::RequestScreenshot(Name, false, false);
}

void APhotoTour::PeopleTick()
{
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	AADPPeople* People = AADPPeople::Get(GetWorld());
	if (!PC || !People || Clock < Settle) return;
	const float T = Clock - Settle;
	const int32 I = FMath::FloorToInt(T / PersonEach);
	const float In = T - I * PersonEach;
	if (I >= Who.Num()) { ADP_LOG(TEXT("PhotoTour: people pictures done")); FGenericPlatformMisc::RequestExit(false); return; }
	const FString Name = Who[I].TrimStartAndEnd();
	const FVector Spot = FTerminalPlan::ToWorld(PersonAt.X, PersonAt.Y, PersonAt.Z);
	if (I != Shot)
	{
		Shot = I;
		if (AActor* Old = Standing.Get()) Old->Destroy();
		// facing the camera (towards the entrance: plan -z)
		const FVector Toward = FTerminalPlan::ToWorld(FullFrom.X, 0.f, FullFrom.Z);
		Standing = People->Spawn(Name, Spot, (Toward - Spot).Rotation().Yaw);
		if (!Standing.IsValid()) { ADP_WARN(TEXT("PhotoTour: %s could not be placed, skipped"), *Name); return; }
		ADP_LOG(TEXT("PhotoTour: %s standing in the Grand Hall"), *Name);
		// apron roles wear their radio headset in the pictures too, as on duty (StaffPeople, TugCrew): the role is the
		// name's last part (MH_080_ground)
		{
			FString Role; Name.Split(TEXT("_"), nullptr, &Role, ESearchCase::IgnoreCase, ESearchDir::FromEnd);
			if (APaxProps::ApronRole(Role))
			{
				AADPPeople::FWho* Hw = People->Find(Standing.Get());
				if (Hw && Hw->Body) APaxProps::Headset(Standing.Get(), Hw->Body);
				else ADP_WARN(TEXT("PhotoTour: %s has no body to fit the headset to"), *Name);
			}
		}
		FActorSpawnParameters P; P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (!Cam) Cam = GetWorld()->SpawnActor<ACameraActor>(FVector::ZeroVector, FRotator::ZeroRotator, P);
		if (Cam) { PC->SetViewTargetWithBlend(Cam, 0.f); Cam->GetCameraComponent()->bConstrainAspectRatio = false; }
		// lit from the front, never on the dark side (owner 12-01: test pictures of outfits and vehicles must show every
		// detail): a soft light beside the camera and a brighter key light 45 degrees to one side, no shadows
		auto MakeLight = [&](float Candelas) -> APointLight*
		{
			APointLight* A = GetWorld()->SpawnActor<APointLight>(FVector::ZeroVector, FRotator::ZeroRotator, P);
			if (UPointLightComponent* L = A ? A->PointLightComponent : nullptr)
			{
				L->SetMobility(EComponentMobility::Movable);
				L->SetIntensityUnits(ELightUnits::Candelas); L->SetIntensity(Candelas);
				L->SetSourceRadius(80.f); L->SetAttenuationRadius(1200.f); L->SetCastShadows(false);
				L->SetLightColor(FLinearColor(1.f, 0.96f, 0.9f));
			}
			return A;
		};
		if (!Fill) Fill = MakeLight(300.f);   // (owner 12-01: lit, but not washed out)
		if (!Key) Key = MakeLight(450.f);
		// the head's height from the skeleton (people are 1.55 to 1.95 m tall)
		HeadZ = 160.f;
		TArray<USkeletalMeshComponent*> Meshes; Standing->GetComponents(Meshes);
		for (USkeletalMeshComponent* M : Meshes)
			if (M && M->GetBoneIndex(TEXT("head")) != INDEX_NONE) { HeadZ = M->GetBoneLocation(TEXT("head")).Z - Spot.Z + 5.f; break; }
		ADP_LOG(TEXT("PhotoTour: %s head at %.0f cm"), *Name, HeadZ);
	}
	if (!Cam || !Standing.IsValid()) return;
	// the head measured again every frame until the face picture: right after the person is placed the skeleton is not
	// yet in its standing pose (MH_144_police's face shot was framed on the chest, 12-01); the highest head bone wins
	if (In < FaceAt)
	{
		TArray<USkeletalMeshComponent*> Meshes; Standing->GetComponents(Meshes);
		float Best = -1.f;
		for (USkeletalMeshComponent* M : Meshes)
			if (M && M->GetBoneIndex(TEXT("head")) != INDEX_NONE) Best = FMath::Max(Best, float(M->GetBoneLocation(TEXT("head")).Z - Spot.Z + 5.f));
		if (Best > 100.f && Best < 220.f && !FMath::IsNearlyEqual(Best, HeadZ, 1.f))
		{
			if (In >= FullAt) ADP_LOG(TEXT("PhotoTour: %s head now at %.0f cm (was %.0f)"), *Name, Best, HeadZ);
			HeadZ = Best;
		}
	}
	// the camera: full length (head to shoes, a little floor) first, then face and shoulders
	const bool bFace = In >= FullAt + 0.5f;
	FVector From = FTerminalPlan::ToWorld(bFace ? FaceFrom.X : FullFrom.X, bFace ? FaceFrom.Y : FullFrom.Y, bFace ? FaceFrom.Z : FullFrom.Z);
	if (bFace) From.Z = Spot.Z + HeadZ + 5.f;   // eye height (the head bone sits at the jaw), looking at the face
	const FVector Look = Spot + FVector(0, 0, bFace ? HeadZ - 2.f : 95.f);   // (face: head and shoulders; full length: shoes to the top of the head)
	if (Fill) Fill->SetActorLocation(From + FVector(0, 0, 60.f) + (From - Spot).GetSafeNormal2D() * 30.f);
	if (Key) Key->SetActorLocation(Spot + FVector(0, 0, 150.f) + (From - Spot).GetSafeNormal2D().RotateAngleAxis(45.f, FVector::UpVector) * 260.f);
	Cam->SetActorLocationAndRotation(From, (Look - From).Rotation());
	Cam->GetCameraComponent()->SetFieldOfView(bFace ? 55.f : 65.f);   // (65: 2.4 m of height at 3.4 m - the tallest, 1.95 m, whole)
	static int32 Taken = -1;
	const int32 Pic = In < FullAt ? -1 : I * 2 + (In >= FaceAt ? 1 : 0);
	if (Pic >= 0 && Pic != Taken) { Taken = Pic; Shoot(Name + (Pic % 2 ? TEXT("_face") : TEXT("_full"))); }
}

#pragma endregion
