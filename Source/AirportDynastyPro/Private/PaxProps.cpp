// What the passengers carry: the owner's phone and tablet as hand props, one instanced list per device part for the
// whole crowd (PaxProps.h).
#include "PaxProps.h"
#include "A320Parts.h"
#include "A320Sound.h"
#include "GlassRain.h"
#include "SunClock.h"
#include "Components/StaticMeshComponent.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "ADPLog.h"
#include "BabylonModel.h"
#include "PaxAnimInstance.h"
#include "People.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "PerfLog.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace PaxPropsInternal
{
	TWeakObjectPtr<APaxProps> GProps;
	const TCHAR* KitModel[3] = {TEXT("Smartphone"), TEXT("Tablet"), TEXT("ApronHeadset")};
	constexpr float TabletShare = 0.10f, BackpackShare = 0.f, EarphoneShare = 0.f;   // (out of 1; backpack / earphones 0 until to-do 204's models exist)
	constexpr float PropLiftS = 0.7f;   // seconds out of the pocket into the hands (and back)
	float PropEase(float K) { return FMath::SmoothStep(0.f, 1.f, K); }
	/** The hands' own axes (hand-local: along the fingers, out of the palm), per body asset. */
	struct FHands { FVector Along[2], Palm[2]; bool bOk = false; };
	TMap<const UObject*, FHands> GHands;
	const FHands& HandsOf(const USkeletalMeshComponent* B)
	{
		const UObject* Key = B->GetSkinnedAsset();
		if (const FHands* H = GHands.Find(Key)) return *H;
		FHands H;
		H.bOk = UPaxAnimInstance::HandAxes(B, true, H.Along[1], H.Palm[1]) && UPaxAnimInstance::HandAxes(B, false, H.Along[0], H.Palm[0]);
		return GHands.Add(Key, H);
	}
}
using namespace PaxPropsInternal;

APaxProps::APaxProps()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;   // (after the animation: the device sits in this frame's hand)
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

APaxProps* APaxProps::Find(const UWorld* W)
{
	if (GProps.IsValid() && GProps->GetWorld() == W) return GProps.Get();
	if (!W) return nullptr;
	for (TActorIterator<APaxProps> It(W); It; ++It) { GProps = *It; return *It; }
	return nullptr;
}

APaxProps* APaxProps::Get(UWorld* W)
{
	if (APaxProps* F = Find(W)) return F;
	if (!W) return nullptr;
	FActorSpawnParameters P; P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	APaxProps* F = W->SpawnActor<APaxProps>(FVector::ZeroVector, FRotator::ZeroRotator, P);
	GProps = F;
	return F;
}

bool APaxProps::MakeKit(int32 Kind)
{
	FKit& K = Kits[Kind];
	if (K.bTried) return K.bOk;
	K.bTried = true;
	// the owner's model, placed once as ABabylonModel places it for the player (every part where the model has it); its
	// parts are read off it (mesh, materials, place in the device's own frame: screen +z, top -y) and it goes again
	FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ABabylonModel* Tpl = GetWorld()->SpawnActor<ABabylonModel>(FVector::ZeroVector, FRotator::ZeroRotator, SP);
	if (!Tpl || !Tpl->Place(KitModel[Kind])) { if (Tpl) Tpl->Destroy(); ADP_WARN(TEXT("PaxProps: no %s model (/Game/Babylon/%s, Data/babylon-%s.json)"), KitModel[Kind], KitModel[Kind], *FString(KitModel[Kind]).ToLower()); return false; }
	Tpl->SetActorHiddenInGame(true);
	TSet<const UInstancedStaticMeshComponent*> ScreenLists, Shadowed;
	{
		TArray<TTuple<UInstancedStaticMeshComponent*, int32, FString>> L;
		Tpl->InstancesNamed(TEXT("Screen"), false, L); for (const auto& T : L) ScreenLists.Add(T.Get<0>());
		L.Reset(); Tpl->InstancesNamed(TEXT("Back"), false, L); for (const auto& T : L) Shadowed.Add(T.Get<0>());
	}
	UMaterialInstanceDynamic* Lit = nullptr;
	if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Tablet/M_DeviceScreen.M_DeviceScreen")))
	{ Lit = UMaterialInstanceDynamic::Create(Base, this); Lit->SetScalarParameterValue(TEXT("Bright"), 0.8f); }
	const FTransform Frame = Tpl->GetActorTransform();
	const bool bHs = Kind == KHeadset;
	TMap<TPair<const UInstancedStaticMeshComponent*, int32>, FString> Names;
	if (bHs)
	{
		TArray<TTuple<UInstancedStaticMeshComponent*, int32, FString>> L; Tpl->InstancesNamed(FString(), true, L);
		for (const auto& T : L) Names.Add({T.Get<0>(), T.Get<1>()}, T.Get<2>());
	}
	TArray<UInstancedStaticMeshComponent*> Src; Tpl->Parts(Src);
	for (UInstancedStaticMeshComponent* S : Src)
	{
		if (!S || !S->GetStaticMesh()) continue;
		for (int32 i = 0; i < S->GetInstanceCount(); ++i)
		{
			FTransform T; if (!S->GetInstanceTransform(i, T, true)) continue;
			// the headset's parts by their names: the band; the boom's cup with its yoke, boom and volume knob; the other cup
			// with its yoke and press-to-talk. Its cable is not drawn: the radio on the belt it plugs into is not made yet
			// (a cable ending in the air is worse than none)
			FString Nm; int32 Group = 0;
			if (bHs)
			{
				const FString* F = Names.Find({S, i}); Nm = F ? *F : FString();
				if (Nm.StartsWith(TEXT("Cable"))) continue;
				Group = Nm.StartsWith(TEXT("Headband")) ? 0 : (Nm.StartsWith(TEXT("CupL")) || Nm.StartsWith(TEXT("YokeL")) || Nm.StartsWith(TEXT("Boom")) || Nm.StartsWith(TEXT("VolumeKnob"))) ? 1
					: (Nm.StartsWith(TEXT("CupR")) || Nm.StartsWith(TEXT("YokeR")) || Nm.StartsWith(TEXT("PTT"))) ? 2 : -1;
				if (Group < 0) { ADP_WARN(TEXT("PaxProps: headset part '%s' is none the fit knows - not drawn"), *Nm); continue; }
			}
			UInstancedStaticMeshComponent* M = NewObject<UInstancedStaticMeshComponent>(this);
			M->SetMobility(EComponentMobility::Movable);
			M->SetStaticMesh(S->GetStaticMesh());
			const bool bScreen = ScreenLists.Contains(S);
			for (int32 m = 0; m < S->GetNumMaterials(); ++m) M->SetMaterial(m, bScreen && Lit ? Lit : S->GetMaterial(m));
			M->SetCollisionEnabled(ECollisionEnabled::NoCollision); M->SetGenerateOverlapEvents(false);
			M->SetCastShadow(bHs ? (Group == 0 || Nm.StartsWith(TEXT("Cup"))) : Shadowed.Contains(S));   // (one part's shadow is plenty for a phone)
			M->bAffectDistanceFieldLighting = false;
			if (bHs) M->SetCullDistances(4500, 6000);   // (hi-vis cups on the apron are seen further than a phone)
			else M->SetCullDistances(2500, 3500);       // (a phone in a hand is gone from sight well before 35 m)
			M->SetupAttachment(GetRootComponent());
			M->RegisterComponent();
			Lists.Add(M);
			K.Parts.Add({M, T.GetRelativeTransform(Frame), Nm, Group});
		}
	}
	Tpl->Destroy();
	K.bOk = K.Parts.Num() > 0 && (!bHs || MeasureHeadsetKit());
	ADP_LOG(TEXT("PaxProps: the %s for the passengers - %d parts, one instanced list each"), KitModel[Kind], K.Parts.Num());
	return K.bOk;
}

// a slot nobody holds: half a millimetre big, under the floor - never size nothing: the renderer turns every copy's place
// round (distance fields), and a size of nothing can't be (the Matrix.h check in the log at loading, 2026-11-23)
static const FTransform PaxPropsNone(FQuat::Identity, FVector(0.0, 0.0, -300.0), FVector(0.0005));

int32 APaxProps::TakeSlot(int32 Kind)
{
	FKit& K = Kits[Kind];
	if (!MakeKit(Kind)) return INDEX_NONE;
	if (K.Free.Num()) return K.Free.Pop();
	const FTransform None = PaxPropsNone;
	for (FPart& P : K.Parts) P.List->AddInstance(None, false);
	return K.Slots++;
}

void APaxProps::PutSlot(int32 Kind, int32 Slot, const FTransform& At)
{
	for (FPart& P : Kits[Kind].Parts)
	{
		P.List->UpdateInstanceTransform(Slot, P.Rel * At, false, false, true);
		Dirty.Add(P.List.Get());
	}
}

void APaxProps::Dress(AActor* Passenger, USkeletalMeshComponent* Body, int32 Seed)
{
	if (!Passenger || !Body) return;
	APaxProps* M = Get(Passenger->GetWorld()); if (!M) return;
	FRandomStream R(Seed);
	int32 Ix;
	if (const int32* Have = M->ByActor.Find(Passenger)) Ix = *Have;
	else { Ix = M->FreeWho.Num() ? M->FreeWho.Pop() : M->Who.AddDefaulted(); M->Who[Ix] = FWho(); M->ByActor.Add(Passenger, Ix); }
	FWho& W = M->Who[Ix];
	W.A = Passenger; W.Body = Body;
	W.bTablet = R.FRand() < TabletShare;   // (and everybody a phone)
	// (backpacks: BackpackShare, earphones: EarphoneShare - 0 until to-do 204's models are made; draw them here then)
	const bool bBackpack = R.FRand() < BackpackShare, bEars = R.FRand() < EarphoneShare; (void)bBackpack; (void)bEars;
}

void APaxProps::Hold(AActor* Passenger, int32 Kind, bool bOn)
{
	if (!Passenger) return;
	APaxProps* M = Find(Passenger->GetWorld()); if (!M) return;
	const int32* Ix = M->ByActor.Find(Passenger); if (!Ix) return;
	FWho& W = M->Who[*Ix];
	if (Kind == KTablet && !W.bTablet) return;
	W.bWant[Kind] = bOn;
	if (bOn) W.bWant[1 - Kind] = false;   // (one device at a time)
	M->Anim(W);
}

void APaxProps::HoldPhone(AActor* Passenger, bool bOn) { if (APaxProps* M = Passenger ? Find(Passenger->GetWorld()) : nullptr) M->Hold(Passenger, KPhone, bOn); }
void APaxProps::HoldTablet(AActor* Passenger, bool bOn) { if (APaxProps* M = Passenger ? Find(Passenger->GetWorld()) : nullptr) M->Hold(Passenger, KTablet, bOn); }

bool APaxProps::HasTablet(const AActor* Passenger)
{
	const APaxProps* M = Passenger ? Find(Passenger->GetWorld()) : nullptr;
	const int32* Ix = M ? M->ByActor.Find(Passenger) : nullptr;
	return Ix && M->Who[*Ix].bTablet;
}

void APaxProps::GiveTablet(AActor* Passenger)
{
	APaxProps* M = Passenger ? Find(Passenger->GetWorld()) : nullptr;
	if (const int32* Ix = M ? M->ByActor.Find(Passenger) : nullptr) M->Who[*Ix].bTablet = true;
}

bool APaxProps::IsUsing(const AActor* Passenger)
{
	const APaxProps* M = Passenger ? Find(Passenger->GetWorld()) : nullptr;
	const int32* Ix = M ? M->ByActor.Find(Passenger) : nullptr;
	if (!Ix) return false;
	const FWho& W = M->Who[*Ix];
	return W.bWant[0] || W.bWant[1] || W.K[0] > 0.f || W.K[1] > 0.f;
}

bool APaxProps::UsingPoint(const AActor* Passenger, FVector& Out) const
{
	const int32* Ix = ByActor.Find(Passenger); if (!Ix) return false;
	const FWho& W = Who[*Ix];
	if (W.K[0] < 0.99f && W.K[1] < 0.99f) return false;
	Out = W.Center; return true;
}

void APaxProps::Forget(AActor* Passenger)
{
	APaxProps* M = Passenger ? Find(Passenger->GetWorld()) : nullptr; if (!M) return;
	int32 Ix; if (!M->ByActor.RemoveAndCopyValue(Passenger, Ix)) return;
	FWho& W = M->Who[Ix];
	const FTransform None = PaxPropsNone;
	for (int32 k = 0; k < 2; ++k) if (W.Slot[k] != INDEX_NONE) { M->PutSlot(k, W.Slot[k], None); M->Kits[k].Free.Add(W.Slot[k]); }
	if (W.HsSlot != INDEX_NONE) { M->PutSlot(KHeadset, W.HsSlot, None); M->Kits[KHeadset].Free.Add(W.HsSlot); }
	W = FWho(); M->FreeWho.Add(Ix);
}

void APaxProps::Anim(FWho& W)
{
	USkeletalMeshComponent* B = W.Body.Get(); if (!B) return;
	UPaxAnimInstance* A = Cast<UPaxAnimInstance>(B->GetAnimInstance());
	if (!A && !B->IsRunningParallelEvaluation() && !B->IsPostEvaluatingAnimation()) A = UPaxAnimInstance::Install(B);
	const int32 Dev = W.bWant[KPhone] ? 1 : W.bWant[KTablet] ? 2 : 0;
	if (A) A->Device = Dev;
	// (sat: the seat's own pose holds it - AADPPeople)
	if (!PeopleW.IsValid()) PeopleW = AADPPeople::Get(GetWorld());
	if (AADPPeople* P = PeopleW.Get()) P->SeatDevice(W.A.Get(), Dev);
}

bool APaxProps::DeviceAt(const FWho& W, int32 Kind, float K, FTransform& Out) const
{
	const USkeletalMeshComponent* B = W.Body.Get(); if (!B) return false;
	const FHands& H = HandsOf(B); if (!H.bOk) return false;
	const FTransform BT = B->GetComponentTransform();
	const FVector Up = FVector::UpVector;
	const FVector Fwd = FVector::VectorPlaneProject(BT.TransformVectorNoScale(FVector(0.f, 1.f, 0.f)), Up).GetSafeNormal();   // (MetaHumans face their +y)
	FVector Rt = FVector::VectorPlaneProject(B->GetSocketLocation(TEXT("upperarm_r")) - B->GetSocketLocation(TEXT("upperarm_l")), Up).GetSafeNormal();   // (the body's right side)
	if (Rt.IsNearlyZero()) Rt = FVector::CrossProduct(Up, Fwd);
	// in the hands: standing, where the passengers' own animation holds it (UPaxAnimInstance's Phone / Tablet pose -
	// both hands at its sides, the head down at it: its frame X the screen's top, Z out of the screen); sat (the seat's
	// pose, AADPPeople::SeatDevice: both hands together in front) between the two palms, the screen up to the face.
	// The model's own frame: its top -y, its screen +z (Art/Smartphone/make_smartphone.py, Art/Tablet/make_tablet.py).
	FTransform Held; float Kw = PropEase(K);
	FTransform G; float Gw = 0.f;
	const UPaxAnimInstance* PA = Cast<UPaxAnimInstance>(B->GetAnimInstance());
	if (PA && PA->GetDeviceGrip(G, Gw))
	{
		Held = FTransform(FRotationMatrix::MakeFromYZ(-G.GetUnitAxis(EAxis::X), G.GetUnitAxis(EAxis::Z)).ToQuat(), G.GetLocation());
		Kw = FMath::Min(Kw, FMath::SmoothStep(0.3f, 1.f, Gw));   // (out of the pocket as the hands come in)
	}
	else
	{
		const FTransform Hr = B->GetSocketTransform(TEXT("hand_r")), Hl = B->GetSocketTransform(TEXT("hand_l"));
		const FVector Nr = Hr.TransformVectorNoScale(H.Palm[1]), Nl = Hl.TransformVectorNoScale(H.Palm[0]);
		const FVector Mid0 = (Hr.GetLocation() + Hr.TransformVectorNoScale(H.Along[1]) * 5.f + Hl.GetLocation() + Hl.TransformVectorNoScale(H.Along[0]) * 5.f) * 0.5f;
		const FVector Eye = B->GetSocketLocation(TEXT("head")) + Fwd * 8.f;
		FVector N = ((Nr + Nl).GetSafeNormal() + (Eye - Mid0).GetSafeNormal()).GetSafeNormal(); if (N.IsNearlyZero()) N = Up;
		FVector Top = FVector::VectorPlaneProject(Fwd, N).GetSafeNormal();
		if (Top.IsNearlyZero()) Top = FVector::VectorPlaneProject(Up, N).GetSafeNormal();
		Held = FTransform(FRotationMatrix::MakeFromYZ(-Top, N).ToQuat(), Mid0 + N * 2.f);
	}
	const FVector Mid = Held.GetLocation();
	W.Center = Mid;
	// put away: the phone upright in the right front trouser pocket, the tablet down at the left side
	FTransform Away;
	if (Kind == KPhone) Away = FTransform(FRotationMatrix::MakeFromYZ(-Up, Rt).ToQuat(), B->GetSocketLocation(TEXT("thigh_r")) + Rt * 9.f + Fwd * 4.f - Up * 12.f);
	else Away = FTransform(FRotationMatrix::MakeFromYZ(-Fwd, -Rt).ToQuat(), B->GetSocketLocation(TEXT("pelvis")) - Rt * 22.f);
	Out.Blend(Away, Held, Kw);
	return true;
}

void APaxProps::Tick(float Dt)
{
	Super::Tick(Dt);
	const FTransform None = PaxPropsNone;
	if (!PeopleW.IsValid()) PeopleW = AADPPeople::Get(GetWorld());
	AADPPeople* People = PeopleW.Get();
	// (the stands' safety areas: every A320 bound now, its footprint and whether an engine or the APU runs - twice a second)
	AreaClock -= Dt;
	if (AreaClock <= 0.f)
	{
		ADP_PERF_SCOPE("PaxProps safety areas", 1.0);
		AreaClock = 0.5f;
		TArray<ABabylonModel*> Ms; ADPA320::Models(Ms);
		Areas.Reset();
		for (ABabylonModel* M : Ms)
		{
			if (!M || M->IsHidden()) continue;
			FVector O, E; M->GetActorBounds(true, O, E);
			FArea Ar;
			// (an A320 is 37.6 x 35.8 m; bounds far past that are something else riding on the actor - its middle and a fixed size then)
			if (E.X > 3000.0 || E.Y > 3000.0 || E.X < 500.0 || E.Y < 500.0)
			{
				static int32 Told = 0;
				if (Told++ < 3) ADP_WARN(TEXT("PaxProps: %s's bounds are %.0f x %.0f m - the safety area uses a 40 m square round its middle"), *M->GetName(), E.X / 50.0, E.Y / 50.0);
				E = FVector(2000.0, 2000.0, E.Z);
			}
			Ar.Box = FBox2D(FVector2D(O.X - E.X, O.Y - E.Y), FVector2D(O.X + E.X, O.Y + E.Y));
			Ar.bHot = ADPA320Snd::FanN1(M, 0) > 3.f || ADPA320Snd::FanN1(M, 1) > 3.f || ADPA320::Now(M, ADPA320::Apu) > 0.5f;
			Areas.Add(Ar);
		}
	}
	for (int32 i = 0; i < Who.Num(); ++i)
	{
		FWho& W = Who[i];
		if (!W.A.IsValid())
		{
			// (gone without a word: its devices go too)
			if (W.Slot[0] == INDEX_NONE && W.Slot[1] == INDEX_NONE && W.HsSlot == INDEX_NONE && !W.Body.IsValid()) continue;
			for (int32 k = 0; k < 2; ++k) if (W.Slot[k] != INDEX_NONE) { PutSlot(k, W.Slot[k], None); Kits[k].Free.Add(W.Slot[k]); }
			if (W.HsSlot != INDEX_NONE) { PutSlot(KHeadset, W.HsSlot, None); Kits[KHeadset].Free.Add(W.HsSlot); }
			for (auto It = ByActor.CreateIterator(); It; ++It) if (It.Value() == i) It.RemoveCurrent();
			W = FWho(); FreeWho.Add(i);
			continue;
		}
		// (apron crew: the headset on the head, no phone or tablet props)
		if (W.bHeadset)
		{
			ADP_PERF_SCOPE("PaxProps headsets", 1.0);
			const AActor* Ac = W.A.Get(); const USkeletalMeshComponent* B = W.Body.Get();
			if (W.HsSlot != INDEX_NONE && B && B->IsVisible() && !Ac->IsHidden()) DonHeadset(W, Dt);
			else PutHeadset(W, false);
			continue;
		}
		if (W.bPilot) { ADP_PERF_SCOPE("PaxProps pilot headwear", 1.0); PilotStep(W, Dt); }
		// (the idle movements' own phone / tablet check - UPaxAnimInstance's, or the seated one in AADPPeople - shows the
		//  owner's device in the hands too, never empty hands)
		bool bAuto[2] = {false, false};
		if (!W.bWant[0] && !W.bWant[1])
		{
			const USkeletalMeshComponent* B = W.Body.Get();
			const UPaxAnimInstance* PA = B ? Cast<UPaxAnimInstance>(B->GetAnimInstance()) : nullptr;
			int32 Fk = PA ? PA->CurrentFidget() : int32(EPaxFidget::None);
			if (!PA && People) { const int32 Sd = People->SeatDeviceNow(W.A.Get()); Fk = Sd == 1 ? int32(EPaxFidget::Phone) : Sd == 2 ? int32(EPaxFidget::Tablet) : Fk; }
			bAuto[0] = Fk == EPaxFidget::Phone;   // (a tablet movement by someone with none: empty hands, rare)
			bAuto[1] = Fk == EPaxFidget::Tablet && W.bTablet;
		}
		for (int32 k = 0; k < 2; ++k)
		{
			const bool bOut = W.bWant[k] || bAuto[k];
			if (!bOut && W.K[k] <= 0.f) continue;
			W.K[k] = FMath::Clamp(W.K[k] + (bOut ? Dt : -Dt) / PropLiftS, 0.f, 1.f);
			if (W.K[k] <= 0.f)
			{
				// (back in the pocket: not drawn, its instances free for the next one)
				if (W.Slot[k] != INDEX_NONE) { PutSlot(k, W.Slot[k], None); Kits[k].Free.Add(W.Slot[k]); W.Slot[k] = INDEX_NONE; }
				continue;
			}
			if (W.Slot[k] == INDEX_NONE) W.Slot[k] = TakeSlot(k);
			if (W.Slot[k] == INDEX_NONE) { W.bWant[k] = false; W.K[k] = 0.f; continue; }
			FTransform At;
			// (a device only just out of the pocket is still in it: drawn from a fifth of the way)
			if (W.K[k] < 0.2f || !DeviceAt(W, k, W.K[k], At) || At.GetScale3D().IsNearlyZero()) At = None;
			PutSlot(k, W.Slot[k], At);
		}
	}
	for (UInstancedStaticMeshComponent* L : Dirty) if (L) L->MarkRenderStateDirty();
	Dirty.Reset();
}

// ------------------------------------------------------------------ the apron crew's radio headset (Art/ApronHeadset)

bool APaxProps::ApronRole(const FString& RoleId)
{
	// (pushback, belt loader, baggage and the rest of the stand crew are "ground"; the marshaller has no 3D job yet)
	return RoleId == TEXT("ground") || RoleId == TEXT("fuel") || RoleId == TEXT("catering") || RoleId == TEXT("marshaller");
}

namespace PaxPropsInternal
{
	// the headset's own numbers (Art/ApronHeadset/headset_dims.py, metres there, cm here)
	constexpr float HsCushion = 7.5f;    // the cushion face from the cups' midpoint at rest (inner span 150 mm)
	constexpr float HsYoke = 11.f;       // the yoke sleeves (the band's legs) from the midpoint
	constexpr float HsPad = 12.99f;      // the band's pad face above the cup centres, the band in the middle of its slide
	constexpr float HsSlideMax = 2.f;    // the band slides +-20 mm in the yoke sleeves
	constexpr float HsCupSpan = 21.94f;  // the two cups' box centres apart (to read the kit's scale)
	constexpr float HsHair = 0.6f;       // short or tied-up hair under the pad, pressed
	/** The ear line and the crown of one face asset, in its head bone's frame (reference pose). */
	struct FHeadSize { FVector Ear = FVector::ZeroVector, Up = FVector::UpVector, Fwd = FVector::ForwardVector; float HalfW = 7.5f, Crown = 12.5f; bool bEars = false, bCrown = false; };
	TMap<const UObject*, FHeadSize> GHeads;
	FTransform RefComp(const FReferenceSkeleton& R, int32 I)
	{
		FTransform T = R.GetRefBonePose()[I];
		for (int32 P = R.GetParentIndex(I); P != INDEX_NONE; P = R.GetParentIndex(P)) T = T * R.GetRefBonePose()[P];
		return T;
	}
	int32 EarBone(const FReferenceSkeleton& R, const TCHAR* Side)
	{
		const int32 Exact = R.FindBoneIndex(FName(FString::Printf(TEXT("FACIAL_%s_Ear"), Side)));
		if (Exact != INDEX_NONE) return Exact;
		const FString Want = FString::Printf(TEXT("_%s_Ear"), Side);
		for (int32 i = 0; i < R.GetNum(); ++i) if (R.GetBoneName(i).ToString().Contains(Want, ESearchCase::CaseSensitive)) return i;
		return INDEX_NONE;
	}
	const FHeadSize& HeadOf(const USkeletalMeshComponent* Face, const USkeletalMeshComponent* Body)
	{
		const USkeletalMeshComponent* C = Face ? Face : Body;
		const USkeletalMesh* M = C ? Cast<USkeletalMesh>(C->GetSkinnedAsset()) : nullptr;
		if (const FHeadSize* Had = GHeads.Find(M)) return *Had;
		FHeadSize H;
		if (M)
		{
			const FReferenceSkeleton& R = M->GetRefSkeleton();
			const int32 Hd = R.FindBoneIndex(TEXT("head"));
			const int32 L = EarBone(R, TEXT("L")), Rt = EarBone(R, TEXT("R"));
			if (Hd != INDEX_NONE)
			{
				// (MetaHumans: component +z up, +y the face's front; the face mesh's top is the crown's skin)
				const FTransform HeadRef = RefComp(R, Hd);
				FVector Ear = HeadRef.TransformPosition(FVector(0.f, 0.5f, 3.f));   // (no ear bones: the ear canal about there)
				if (L != INDEX_NONE && Rt != INDEX_NONE)
				{
					const FVector El = RefComp(R, L).GetLocation(), Er = RefComp(R, Rt).GetLocation();
					Ear = (El + Er) * 0.5f; H.HalfW = float(FVector::Dist(El, Er)) * 0.5f; H.bEars = true;
				}
				if (Face)
				{
					const FBoxSphereBounds B = M->GetImportedBounds();
					const float Top = float(B.Origin.Z + B.BoxExtent.Z);
					if (Top > Ear.Z + 8.f && Top < Ear.Z + 18.f) { H.Crown = Top - float(Ear.Z); H.bCrown = true; }
				}
				H.Ear = HeadRef.InverseTransformPosition(Ear);
				H.Up = HeadRef.InverseTransformVectorNoScale(FVector::UpVector);
				H.Fwd = HeadRef.InverseTransformVectorNoScale(FVector(0.f, 1.f, 0.f));
			}
		}
		return GHeads.Add(M, H);
	}
}

bool APaxProps::MeasureHeadsetKit()
{
	// where the parts really are in the model's frame (whatever the loader did to the axes): the cups' midpoint, the side
	// of the boom's cup, up (to the band), front (where the boom reaches)
	FVector Cup[2] = {FVector::ZeroVector, FVector::ZeroVector}, Band = FVector::ZeroVector, Boom = FVector::ZeroVector;
	bool bHave[4] = {false, false, false, false};
	int32 BandPart = INDEX_NONE;
	const FKit& K = Kits[KHeadset];
	for (int32 i = 0; i < K.Parts.Num(); ++i)
	{
		const FPart& P = K.Parts[i];
		const UStaticMesh* Mh = P.List ? P.List->GetStaticMesh() : nullptr; if (!Mh) continue;
		const FVector C = P.Rel.TransformPosition(Mh->GetBounds().Origin);
		if (P.Name.StartsWith(TEXT("CupL"))) { Cup[0] = C; bHave[0] = true; }
		else if (P.Name.StartsWith(TEXT("CupR"))) { Cup[1] = C; bHave[1] = true; }
		else if (P.Name.StartsWith(TEXT("Headband"))) { Band = C; bHave[2] = true; BandPart = i; }
		else if (P.Name.StartsWith(TEXT("Boom"))) { Boom = C; bHave[3] = true; }
	}
	if (!bHave[0] || !bHave[1] || !bHave[2] || !bHave[3]) { ADP_WARN(TEXT("PaxProps: the headset misses a cup, the band or the boom (%d%d%d%d) - not worn"), bHave[0], bHave[1], bHave[2], bHave[3]); return false; }
	HsO = (Cup[0] + Cup[1]) * 0.5f;
	HsScaleK = float(FVector::Dist(Cup[0], Cup[1])) / HsCupSpan;
	HsBoomK = (Cup[0] - HsO).GetSafeNormal();
	HsUpK = FVector::VectorPlaneProject(Band - HsO, HsBoomK).GetSafeNormal();
	const FVector Bo = Boom - HsO;
	HsFrontK = (Bo - HsBoomK * FVector::DotProduct(Bo, HsBoomK) - HsUpK * FVector::DotProduct(Bo, HsUpK)).GetSafeNormal();
	const bool bBoomOnL = FVector::DotProduct(Bo, HsBoomK) > 0.f;
	// (Unreal: the left = front ^ up; front and up matched to the head, the boom's cup lands on the wearer's left, or the
	//  model came in mirrored - then it is built mirrored in Blender, never drawn with a negative scale)
	bHsTrue = FVector::DotProduct(HsBoomK, FVector::CrossProduct(HsFrontK, HsUpK)) > 0.f;
	// the band spreads over a wider head (spring steel): its stretch along the cups' line, in the band mesh's own axes
	HsBandAxis = INDEX_NONE;
	if (BandPart != INDEX_NONE)
	{
		const FVector Ax = K.Parts[BandPart].Rel.InverseTransformVectorNoScale(HsBoomK).GetAbs();
		const int32 A = Ax.X >= Ax.Y && Ax.X >= Ax.Z ? 0 : Ax.Y >= Ax.Z ? 1 : 2;
		if (Ax[A] > 0.98) HsBandAxis = A;
	}
	ADP_LOG(TEXT("PaxProps: headset kit - %d parts (cable not drawn), scale %.3f, boom on the %s cup, %s, band stretch axis %d"), K.Parts.Num(), HsScaleK, bBoomOnL ? TEXT("CupL") : TEXT("CupR (unexpected)"),
		bHsTrue ? TEXT("boom on the wearer's LEFT") : TEXT("MIRRORED: boom would sit on the wearer's right"), HsBandAxis);
	if (!bHsTrue) ADP_WARN(TEXT("PaxProps: the headset came in mirrored - rebuild it mirrored in Art/ApronHeadset/make_apronheadset.py"));
	if (FMath::Abs(HsScaleK - 1.f) > 0.05f) ADP_WARN(TEXT("PaxProps: the headset's cups are %.1f cm apart, %.1f expected"), HsScaleK * HsCupSpan, HsCupSpan);
	return true;
}

void APaxProps::Headset(AActor* Worker, USkeletalMeshComponent* Body)
{
	if (!Worker || !Body) { ADP_WARN(TEXT("PaxProps: no headset for %s - %s"), Worker ? *Worker->GetName() : TEXT("nobody"), Body ? TEXT("?") : TEXT("no body")); return; }
	APaxProps* M = Get(Worker->GetWorld()); if (!M) return;
	int32 Ix;
	if (const int32* Have = M->ByActor.Find(Worker)) Ix = *Have;
	else { Ix = M->FreeWho.Num() ? M->FreeWho.Pop() : M->Who.AddDefaulted(); M->Who[Ix] = FWho(); M->ByActor.Add(Worker, Ix); }
	FWho& W = M->Who[Ix];
	W.A = Worker; W.Body = Body; W.bHeadset = true; W.bWant[0] = W.bWant[1] = false;
	if (W.HsSlot == INDEX_NONE) W.HsSlot = M->TakeSlot(KHeadset);
	if (W.HsSlot == INDEX_NONE) { ADP_WARN(TEXT("PaxProps: %s gets no headset - the model is not there (/Game/Babylon/ApronHeadset)"), *Worker->GetName()); return; }
	M->FitHead(W);
}

bool APaxProps::FitHead(FWho& W)
{
	USkeletalMeshComponent* B = W.Body.Get(); AActor* A = W.A.Get(); if (!B || !A) return false;
	USkeletalMeshComponent* Face = nullptr;
	TArray<USkeletalMeshComponent*> Sk; A->GetComponents<USkeletalMeshComponent>(Sk);
	for (USkeletalMeshComponent* S : Sk) if (S && S != B && S->GetName().StartsWith(TEXT("Face"))) { Face = S; break; }
	const FHeadSize& H = HeadOf(Face, B);
	const float Sc = float(B->GetComponentScale().Z), Kc = HsScaleK;
	W.HsEar = H.Ear; W.HsUp = H.Up; W.HsFwd = H.Fwd;
	W.HsHalfW = FMath::Clamp(H.HalfW * Sc, 6.5f, 9.f); W.HsCrown = H.Crown * Sc;
	// the cups out to the head (the cushions on the skin round the ear; a narrow head: the band's spring holds them in)
	W.HsDx = FMath::Clamp(W.HsHalfW - HsCushion * Kc, -1.f, 3.f);
	W.HsStretch = (HsYoke * Kc + W.HsDx) / (HsYoke * Kc);
	// the band down onto the crown: its slide first, the rest moves the cups off the ear line (a warning past 1.5 cm)
	const float Need = W.HsCrown + HsHair - HsPad * Kc;
	W.HsSlide = FMath::Clamp(Need, -HsSlideMax, HsSlideMax);
	W.HsRise = Need - W.HsSlide;
	W.bHsFit = true;
	const USkeletalMeshComponent* Src = Face ? Face : B;
	const FString Asset = Src->GetSkinnedAsset() ? Src->GetSkinnedAsset()->GetName() : FString(TEXT("?"));
	ADP_LOG(TEXT("PaxProps: headset on %s (%s): head %.1f cm wide at the ears%s, crown %.1f cm above them%s; cups %+.1f cm each side (cushions %.1f apart, band spread x%.3f), band slide %+.1f cm, cups %+.1f cm off the ear line, boom %s"),
		*A->GetName(), *Asset, W.HsHalfW * 2.f, H.bEars ? TEXT("") : TEXT(" (no ear bones: a standard head)"), W.HsCrown, H.bCrown ? TEXT("") : TEXT(" (no face mesh: a standard crown)"),
		W.HsDx, (HsCushion * Kc + W.HsDx) * 2.f, W.HsStretch, W.HsSlide, W.HsRise, bHsTrue ? TEXT("left") : TEXT("RIGHT (mirrored model)"));
	if (FMath::Abs(W.HsRise) > 1.5f) ADP_WARN(TEXT("PaxProps: %s's head is past the band's slide - the cups sit %.1f cm %s the ears"), *A->GetName(), FMath::Abs(W.HsRise), W.HsRise > 0.f ? TEXT("above") : TEXT("below"));
	return true;
}

void APaxProps::PutHeadset(const FWho& W, bool bShow, float Up01, FVector* OutCup, FVector* OutIn, FVector* OutUp)
{
	const FKit& K = Kits[KHeadset];
	if (W.HsSlot == INDEX_NONE || !K.bOk) return;
	const USkeletalMeshComponent* B = W.Body.Get();
	if (!bShow || !B || !W.bHsFit) { PutSlot(KHeadset, W.HsSlot, PaxPropsNone); return; }
	// the head as animated this frame: its ear line, up and front
	const FTransform Hd = B->GetSocketTransform(TEXT("head"));
	const FVector Up = Hd.TransformVectorNoScale(W.HsUp).GetSafeNormal();
	const FVector Fwd = FVector::VectorPlaneProject(Hd.TransformVectorNoScale(W.HsFwd), Up).GetSafeNormal();
	if (Up.IsNearlyZero() || Fwd.IsNearlyZero()) { PutSlot(KHeadset, W.HsSlot, PaxPropsNone); return; }
	const FQuat KitQ = FRotationMatrix::MakeFromXZ(HsFrontK, HsUpK).ToQuat().Inverse();
	FQuat Q = FRotationMatrix::MakeFromXZ(Fwd, Up).ToQuat() * KitQ;
	FVector Mid = Hd.TransformPosition(W.HsEar) + Up * W.HsRise;   // (where the cups' midpoint goes)
	if (Up01 < 1.f)
	{
		// round the neck (owner 12-04): the band behind the nape, the cups either side of the throat, the boom turned up -
		// the head's frame turned 110 degrees back about the ear line, on the body's up (a nod does not swing it)
		const FVector BUp = B->GetComponentTransform().TransformVectorNoScale(FVector::UpVector).GetSafeNormal();
		const FVector FH = FVector::VectorPlaneProject(Fwd, BUp).GetSafeNormal();
		const int32 Nb = B->GetBoneIndex(TEXT("neck_01"));
		if (!FH.IsNearlyZero() && Nb != INDEX_NONE)
		{
			const float C = FMath::Cos(FMath::DegreesToRadians(110.f)), Sn = FMath::Sin(FMath::DegreesToRadians(110.f));
			const FVector NUp = BUp * C - FH * Sn, NFwd = FH * C + BUp * Sn;
			const FQuat QN = FRotationMatrix::MakeFromXZ(NFwd, NUp).ToQuat() * KitQ;
			const FVector MidN = B->GetBoneLocation(TEXT("neck_01")) + FH * 5.f - BUp * 1.f;
			const float E = FMath::SmoothStep(0.f, 1.f, FMath::Clamp(Up01, 0.f, 1.f));
			Q = FQuat::Slerp(QN, Q, E).GetNormalized();
			Mid = FMath::Lerp(MidN, Mid, E);
		}
		else
		{
			static bool bTold = false;
			if (!bTold) { bTold = true; ADP_WARN(TEXT("PaxProps: %s has no neck_01 bone - the headset stays on the ears (no neck place)"), W.A.IsValid() ? *W.A->GetName() : TEXT("?")); }
		}
	}
	const FTransform At(Q, Mid - Q.RotateVector(HsO));
	// (the right ear's cup: bHsTrue puts the boom on the left, so the other cup; its outer face for the palm)
	const float Side = bHsTrue ? -1.f : 1.f;
	if (OutCup) *OutCup = At.TransformPosition(HsO + HsBoomK * Side * (PaxPropsInternal::HsCupSpan * 0.5f * HsScaleK + W.HsDx + 3.5f));
	if (OutIn) *OutIn = At.TransformVectorNoScale(HsBoomK * -Side).GetSafeNormal();
	if (OutUp) *OutUp = At.TransformVectorNoScale(HsUpK).GetSafeNormal();
	for (const FPart& P : K.Parts)
	{
		FTransform Rel = P.Rel;
		if (P.Group == 1 || P.Group == 2) Rel.AddToTranslation(HsBoomK * (P.Group == 1 ? W.HsDx : -W.HsDx));
		else
		{
			// the band: up its slide, spread about the midpoint along the cups' line
			FVector Sl = Rel.GetScale3D(), Sk(1.f);
			if (HsBandAxis != INDEX_NONE) { Sl[HsBandAxis] *= W.HsStretch; Sk += HsBoomK.GetAbs() * (W.HsStretch - 1.f); }
			Rel.SetScale3D(Sl);
			Rel.SetTranslation(HsO + (Rel.GetTranslation() - HsO) * Sk + HsUpK * W.HsSlide);
		}
		P.List->UpdateInstanceTransform(W.HsSlot, Rel * At, true, false, true);
		Dirty.Add(P.List.Get());
	}
}

// ------------------------------------------------------------------ on and off by hand (owner 12-04: to-do 403, stop-note 6)
// One reversible clock per part: forward puts it on, backward takes it off, so a change of mind half-way runs the same
// moves back. The hand is the passengers' and doors' two-bone reach (UPaxAnimInstance::SetReach), eased in and out.

namespace PaxDon
{
	constexpr float HeadsetEnd = 1.35f;   // 0..0.35 the hand to the cup, ..0.95 neck -> ears, ..1.35 the hand back down
	constexpr float PilotEnd = 1.5f;      // 0..0.35 fades in in the hand, ..0.95 the hand up, ..1.1 onto the head, ..1.5 the hand down
	constexpr float EraM = 750.f;         // the stand's safety area round a parked aircraft (cm)
	constexpr float HotM = 2500.f;        // round one with an engine or the APU running
	float Ease01(float X) { return FMath::SmoothStep(0.f, 1.f, FMath::Clamp(X, 0.f, 1.f)); }
	float HeadsetHand(float U) { return U < 0.35f ? Ease01(U / 0.35f) : U < 0.95f ? 1.f : 1.f - Ease01((U - 0.95f) / 0.4f); }
	float PilotHand(float U) { return U < 0.35f ? 0.f : U < 0.95f ? Ease01((U - 0.35f) / 0.6f) : U < 1.1f ? 1.f : 1.f - Ease01((U - 1.1f) / 0.4f); }
	float PilotSeat(float U) { return U < 0.95f ? 0.f : Ease01((U - 0.95f) / 0.15f); }
	UPaxAnimInstance* HandsOf(USkeletalMeshComponent* B)
	{
		if (!B) return nullptr;
		UPaxAnimInstance* A = Cast<UPaxAnimInstance>(B->GetAnimInstance());
		if (!A && !B->IsRunningParallelEvaluation() && !B->IsPostEvaluatingAnimation()) A = UPaxAnimInstance::Install(B);
		return A;
	}
	bool InArea(const TArray<FBox2D>& Boxes, const FVector& At, float Margin)
	{
		for (const FBox2D& Bx : Boxes) if (Bx.ExpandBy(FVector2D(Margin, Margin)).IsInside(FVector2D(At.X, At.Y))) return true;
		return false;
	}
}

bool APaxProps::HeadsetOnEars(const AActor* Worker)
{
	const APaxProps* M = Worker ? Find(Worker->GetWorld()) : nullptr;
	const int32* Ix = M ? M->ByActor.Find(Worker) : nullptr;
	return Ix && M->Who.IsValidIndex(*Ix) && M->Who[*Ix].bHeadset && M->Who[*Ix].HsU >= PaxDon::HeadsetEnd - KINDA_SMALL_NUMBER;
}

void APaxProps::DonHeadset(FWho& W, float Dt)
{
	AActor* A = W.A.Get(); USkeletalMeshComponent* B = W.Body.Get();
	if (!A || !B) return;
	// where they are, twice a second: in a stand's safety area (wider round running engines or the APU, 2 m to spare
	// before it counts as left), outdoors, or inside the terminal
	// (riding in or on a vehicle: the hands are on its controls - it changes once they are out, never while driving)
	W.HsCheck -= Dt;
	if (W.HsCheck <= 0.f && !A->GetAttachParentActor())
	{
		W.HsCheck = 0.4f + 0.1f * FMath::FRand();
		const FVector P = A->GetActorLocation();
		bool bIn = false, bHot = false;
		for (const FArea& Ar : Areas)
		{
			const float Mg = (Ar.bHot ? PaxDon::HotM : PaxDon::EraM) + (W.bHsArea ? 200.f : 0.f);
			if (Ar.Box.ExpandBy(FVector2D(Mg, Mg)).IsInside(FVector2D(P.X, P.Y))) { bIn = true; bHot |= Ar.bHot; }
		}
		// owner 12-05: on the ears all the time at work outdoors; round the neck only inside the terminal (a roof over the
		// head, one ray up as the pilots' sunglasses use). The safety area always wins (under a wing or the jetway: on).
		// Indoors must hold for 3 checks (~1.3 s) so a doorway or a canopy passed under doesn't flick it off and on.
		const FVector Hd = B->GetBoneLocation(TEXT("head"));
		const bool bRoof = !bIn && UGlassRain::Roofed(GetWorld(), Hd.IsZero() ? P + FVector(0, 0, 160.f) : Hd, A);
		W.HsSame = bRoof ? uint8(FMath::Min<int32>(W.HsSame + 1, 9)) : 0;
		const bool bWant = !(bRoof && W.HsSame >= 3);
		if (bIn != W.bHsArea || bHot != W.bHsHot || bWant != W.bHsWant)
			ADP_LOG(TEXT("PaxProps: %s %s%s - headset %s"), *A->GetName(), bIn ? TEXT("in a stand's safety area") : bWant ? TEXT("outdoors at work") : TEXT("inside the terminal"),
				bHot ? TEXT(" (engine or APU running)") : TEXT(""), bWant ? TEXT("on the ears") : TEXT("down round the neck"));
		W.bHsArea = bIn; W.bHsHot = bHot; W.bHsWant = bWant;
	}
	const float Was = W.HsU;
	W.HsU = FMath::Clamp(W.HsU + (W.bHsWant ? Dt : -Dt), 0.f, PaxDon::HeadsetEnd);
	if (Was != W.HsU && (W.HsU == 0.f || W.HsU == PaxDon::HeadsetEnd))
		ADP_LOG(TEXT("PaxProps: %s's headset is %s"), *A->GetName(), W.HsU > 0.f ? TEXT("on the ears") : TEXT("round the neck"));
	FVector Cup, In, Up;
	PutHeadset(W, true, PaxDon::Ease01((W.HsU - 0.35f) / 0.6f), &Cup, &In, &Up);
	// the right hand on the cup's outer face while it moves (palm in toward the head, the fingers along the band)
	const float Hw = W.HsU > 0.f && W.HsU < PaxDon::HeadsetEnd ? PaxDon::HeadsetHand(W.HsU) : 0.f;
	if (Hw > 0.f || W.bHsReach)
	{
		if (UPaxAnimInstance* An = PaxDon::HandsOf(B)) An->SetReach(1, Cup, In, Up, 0.35f, false, Hw);
		else if (Hw > 0.f && !W.bHsReach) ADP_WARN(TEXT("PaxProps: %s has no hand IK (anim %s) - the headset moves without the hand"), *A->GetName(), B->GetAnimInstance() ? *B->GetAnimInstance()->GetClass()->GetName() : TEXT("none"));
		W.bHsReach = Hw > 0.f;
	}
}

// ------------------------------------------------------------------ the pilots' sunglasses and cap (to-do 403)

namespace PaxDon
{
	struct FSeats { bool bRead = false; FVector Axes = FVector(1.0); TMap<FString, FTransform> Glasses, Cap; };
	FSeats& Seats()
	{
		static FSeats S;
		if (S.bRead) return S;
		S.bRead = true;
		FString Text;
		FString Path = FPaths::ProjectContentDir() / TEXT("Data/pilot-headwear.json");
		if (!FFileHelper::LoadFileToString(Text, *Path)) Path = FPaths::ProjectDir() / TEXT("Data/pilot-headwear.json");
		if (Text.IsEmpty() && !FFileHelper::LoadFileToString(Text, *Path)) { ADP_WARN(TEXT("PaxProps: no %s (Tools/pilot_headwear_json.py) - pilots wear no sunglasses or cap"), *Path); return S; }
		TSharedPtr<FJsonObject> Root;
		if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) || !Root.IsValid()) { ADP_WARN(TEXT("PaxProps: %s unreadable"), *Path); return S; }
		const TArray<TSharedPtr<FJsonValue>>* Ax = nullptr;
		if (Root->TryGetArrayField(TEXT("mesh_axes"), Ax) && Ax->Num() == 3) S.Axes = FVector((*Ax)[0]->AsNumber(), (*Ax)[1]->AsNumber(), (*Ax)[2]->AsNumber());
		auto PdRead = [&Root](const TCHAR* Kind, TMap<FString, FTransform>& Out)
		{
			const TSharedPtr<FJsonObject>* Ps = nullptr;
			if (!Root->TryGetObjectField(Kind, Ps)) return;
			for (const auto& KV : (*Ps)->Values)
			{
				const TSharedPtr<FJsonObject> O = KV.Value->AsObject();
				const TArray<TSharedPtr<FJsonValue>>* L = nullptr;
				if (!O.IsValid() || !O->TryGetArrayField(TEXT("location_cm"), L) || L->Num() < 3) { ADP_WARN(TEXT("PaxProps: pilot-headwear.json %s/%s has no location_cm"), Kind, *KV.Key); continue; }
				double Tilt = 0.0; O->TryGetNumberField(TEXT("tilt_deg"), Tilt);
				// (face component space: +y the face's front, +z up; the tilt turns the bottom back about x)
				Out.Add(KV.Key, FTransform(FQuat(FVector::XAxisVector, FMath::DegreesToRadians(-float(Tilt))), FVector((*L)[0]->AsNumber(), (*L)[1]->AsNumber(), (*L)[2]->AsNumber())));
			}
		};
		PdRead(TEXT("sunglasses"), S.Glasses); PdRead(TEXT("cap"), S.Cap);
		ADP_LOG(TEXT("PaxProps: pilot headwear seats - sunglasses for %d pilots, cap for %d"), S.Glasses.Num(), S.Cap.Num());
		return S;
	}
	UStaticMesh* PilotPart(const TCHAR* Path, const TCHAR* What)
	{
		UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, Path);
		if (!M) ADP_WARN(TEXT("PaxProps: the pilots' %s is not imported (%s) - not worn (logged once)"), What, Path);
		else M->AddToRoot();   // (kept for good, like the people's blend space)
		return M;
	}
}

void APaxProps::PilotHeadwear(AActor* Pilot, USkeletalMeshComponent* Body, const FString& Name, const FString& Whom)
{
	if (!Pilot || !Body) { ADP_WARN(TEXT("PaxProps: pilot headwear for %s skipped - %s"), Pilot ? *Pilot->GetName() : TEXT("nobody"), Body ? TEXT("?") : TEXT("no body")); return; }
	APaxProps* M = Get(Pilot->GetWorld()); if (!M) { ADP_WARN(TEXT("PaxProps: no props actor - %s wears no sunglasses or cap"), *Name); return; }
	int32 Ix;
	if (const int32* Have = M->ByActor.Find(Pilot)) Ix = *Have;
	else { Ix = M->FreeWho.Num() ? M->FreeWho.Pop() : M->Who.AddDefaulted(); M->Who[Ix] = FWho(); M->ByActor.Add(Pilot, Ix); }
	FWho& W = M->Who[Ix];
	W.A = Pilot; W.Body = Body; W.bPilot = true; W.PName = Name; W.PWho = Whom; W.PDay = -1;
	W.PGrip = UPaxAnimInstance::GripInHand(Body, true);
	TArray<USkeletalMeshComponent*> Sk; Pilot->GetComponents<USkeletalMeshComponent>(Sk);
	for (USkeletalMeshComponent* S : Sk) if (S && S != Body && S->GetName().StartsWith(TEXT("Face"))) { W.Face = S; break; }
	const USkeletalMeshComponent* Src = W.Face.IsValid() ? W.Face.Get() : Body;
	const USkeletalMesh* Sm = Cast<USkeletalMesh>(Src->GetSkinnedAsset());
	const int32 Hb = Sm ? Sm->GetRefSkeleton().FindBoneIndex(TEXT("head")) : INDEX_NONE;
	if (Hb == INDEX_NONE) { ADP_WARN(TEXT("PaxProps: %s (%s) has no head bone - no sunglasses or cap"), *Name, *Pilot->GetName()); W.bPilot = false; return; }
	const FTransform HeadRef = RefComp(Sm->GetRefSkeleton(), Hb);
	const PaxDon::FSeats& S = PaxDon::Seats();
	if (const FTransform* G = S.Glasses.Find(Name)) { W.GlSeat = *G * HeadRef.Inverse(); W.bGlSeat = true; }
	else ADP_LOG(TEXT("PaxProps: %s has no sunglasses seat (not fitted) - none worn"), *Name);
	if (const FTransform* C = S.Cap.Find(Name)) { W.CapSeat = *C * HeadRef.Inverse(); W.bCapSeat = true; }
	else ADP_LOG(TEXT("PaxProps: %s has no cap fit yet (Art/PilotCap fit check) - no cap worn"), *Name);
	// the parts themselves: own components on the head, hidden until a hand brings them (each fades on its own material)
	static UStaticMesh* GlM = PaxDon::PilotPart(TEXT("/Game/People/PilotKit/SM_Sunglasses.SM_Sunglasses"), TEXT("sunglasses"));
	static UStaticMesh* CapM = PaxDon::PilotPart(TEXT("/Game/People/PilotKit/SM_PilotCap.SM_PilotCap"), TEXT("cap"));
	auto PdMake = [Pilot](UStaticMesh* Mesh, const TCHAR* Nm) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Pilot, Nm);
		C->SetStaticMesh(Mesh); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCastShadow(true);
		C->SetUsingAbsoluteLocation(true); C->SetUsingAbsoluteRotation(true); C->SetUsingAbsoluteScale(true);
		C->SetupAttachment(Pilot->GetRootComponent()); C->RegisterComponent(); Pilot->AddInstanceComponent(C);
		C->SetVisibility(false);
		return C;
	};
	if (GlM && W.bGlSeat && !W.GlC.IsValid()) W.GlC = PdMake(GlM, TEXT("PilotKit_Sunglasses"));
	if (CapM && W.bCapSeat && !W.CapC.IsValid()) W.CapC = PdMake(CapM, TEXT("PilotKit_Cap"));
	ADP_LOG(TEXT("PaxProps: %s (%s) - sunglasses %s, cap %s"), *Name, *Whom, W.GlC.IsValid() ? TEXT("ready") : TEXT("none"), W.CapC.IsValid() ? TEXT("ready") : TEXT("none"));
}

void APaxProps::PilotStep(FWho& W, float Dt)
{
	AActor* A = W.A.Get(); USkeletalMeshComponent* B = W.Body.Get();
	if (!A || !B) return;
	// the day's roll, per pilot per game day: the cap none / terminal / aircraft / both, sunglasses kept on indoors, in the cockpit
	const int32 DayKey = ASunClock::Month * 32 + ASunClock::Day;
	if (DayKey != W.PDay)
	{
		W.PDay = DayKey;
		FRandomStream R(int32(GetTypeHash(W.PWho) ^ (uint32(DayKey) * 2654435761u)));
		W.CapMode = uint8(R.RandRange(0, 3)); W.bShadesIn = R.FRand() < 0.25f; W.bShadesCockpit = R.FRand() < 0.4f;
		static const TCHAR* CapName[4] = {TEXT("no cap"), TEXT("cap in the terminal and outside"), TEXT("cap in the aircraft"), TEXT("cap all day")};
		ADP_LOG(TEXT("PaxProps: %s (%s) on %s: %s, sunglasses indoors %s, in the cockpit %s"), *W.PWho, *W.PName, *ASunClock::DateName(),
			CapName[W.CapMode], W.bShadesIn ? TEXT("yes") : TEXT("no"), W.bShadesCockpit ? TEXT("yes") : TEXT("no"));
	}
	if (!W.GlC.IsValid() && !W.CapC.IsValid()) return;
	// where they are, about every 0.75 s: outside (no roof over the head: one ray up), in an aircraft, or indoors / under the jetway roof
	W.PCheck -= Dt;
	if (W.PCheck <= 0.f && !W.bWant[0] && !W.bWant[1])
	{
		W.PCheck = 0.6f + 0.3f * FMath::FRand();
		const FVector Hd = B->GetBoneLocation(TEXT("head"));
		const bool bOut = !UGlassRain::Roofed(GetWorld(), Hd, A);
		TArray<FBox2D> Boxes; for (const FArea& Ar : Areas) Boxes.Add(Ar.Box);
		const bool bPlane = !bOut && PaxDon::InArea(Boxes, Hd, 0.f) && Hd.Z > A->GetActorLocation().Z + 150.f;
		const bool bSun = ASunClock::SunElevation > 8.f && ASunClock::Theme <= 2;
		bool bGl = W.bGlWant;
		if (bOut) { if (!W.bWasOut) bGl = bSun && FMath::FRand() < 0.75f; else if (FMath::FRand() < 0.01f) bGl = bSun && !bGl; if (!bSun) bGl = false; }
		else bGl = bPlane ? W.bShadesCockpit && bSun : W.bShadesIn;
		const bool bCap = W.CapMode == 3 || (W.CapMode == 1 && !bPlane) || (W.CapMode == 2 && bPlane);
		if (bGl != W.bGlWant && W.GlC.IsValid()) ADP_LOG(TEXT("PaxProps: %s sunglasses %s (%s%s)"), *W.PWho, bGl ? TEXT("on") : TEXT("off"), bOut ? TEXT("outside") : bPlane ? TEXT("in the aircraft") : TEXT("indoors / under a roof"), bOut && !bSun ? TEXT(", no sun") : TEXT(""));
		if (bCap != W.bCapWant && W.CapC.IsValid()) ADP_LOG(TEXT("PaxProps: %s cap %s (%s)"), *W.PWho, bCap ? TEXT("on") : TEXT("off"), bPlane ? TEXT("in the aircraft") : TEXT("out of the aircraft"));
		W.bGlWant = bGl; W.bCapWant = bCap; W.bWasOut = bOut;
	}
	// one hand, one part at a time: the cap waits while the glasses move and the other way round
	const bool bGlMoving = W.GlU > 0.f && W.GlU < PaxDon::PilotEnd, bCapMoving = W.CapU > 0.f && W.CapU < PaxDon::PilotEnd;
	if (W.GlC.IsValid() && !bCapMoving) W.GlU = FMath::Clamp(W.GlU + (W.bGlWant ? Dt : -Dt), 0.f, PaxDon::PilotEnd);
	if (W.CapC.IsValid() && !(W.GlU > 0.f && W.GlU < PaxDon::PilotEnd) && !bGlMoving) W.CapU = FMath::Clamp(W.CapU + (W.bCapWant ? Dt : -Dt), 0.f, PaxDon::PilotEnd);
	const USkeletalMeshComponent* HeadSrc = W.Face.IsValid() ? W.Face.Get() : B;
	const FTransform HeadW = HeadSrc->GetSocketTransform(TEXT("head"));
	const FTransform HandW = B->GetSocketTransform(TEXT("hand_r"));
	const FVector GripW = HandW.TransformPosition(W.PGrip);
	float Hw = 0.f; FVector At = FVector::ZeroVector, Palm = FVector::ZeroVector, Fing = FVector::ZeroVector;
	auto PdPlace = [&](UStaticMeshComponent* C, const FTransform& SeatLocal, float U, bool bCapPart)
	{
		const float Fade = FMath::Clamp(U / 0.35f, 0.f, 1.f);
		C->SetVisibility(Fade > 0.01f);
		if (Fade <= 0.01f) return;
		C->SetScalarParameterValueOnMaterials(TEXT("Fade"), Fade);
		const FTransform Seat = SeatLocal * HeadW;
		const FVector Fwd = Seat.GetUnitAxis(EAxis::Y), SUp = Seat.GetUnitAxis(EAxis::Z);
		const FVector Right = FVector::CrossProduct(SUp, Fwd).GetSafeNormal();
		// (where the hand holds it: the right temple's hinge, or the cap's peak on its right)
		const FVector Hold = bCapPart ? Seat.GetLocation() + Fwd * 10.f + Right * 3.f : Seat.GetLocation() + Right * 7.f;
		const float K = PaxDon::PilotSeat(U);
		FTransform T = Seat;
		T.SetLocation(FMath::Lerp(Seat.GetLocation() + (GripW - Hold), Seat.GetLocation(), K));
		C->SetWorldTransform(T);
		const float H = U < PaxDon::PilotEnd ? PaxDon::PilotHand(U) : 0.f;
		if (H > Hw) { Hw = H; At = Hold; Palm = bCapPart ? -SUp : -Right; Fing = Fwd; }
	};
	if (UStaticMeshComponent* C = W.GlC.Get()) if (W.bGlSeat) PdPlace(C, W.GlSeat, W.GlU, false);
	if (UStaticMeshComponent* C = W.CapC.Get()) if (W.bCapSeat) PdPlace(C, W.CapSeat, W.CapU, true);
	if (Hw > 0.f || W.bPReach)
	{
		if (UPaxAnimInstance* An = PaxDon::HandsOf(B)) An->SetReach(1, At, Palm, Fing, 0.6f, false, Hw);
		else if (Hw > 0.f && !W.bPReach) ADP_WARN(TEXT("PaxProps: %s has no hand IK - the sunglasses / cap move without the hand"), *W.PWho);
		W.bPReach = Hw > 0.f;
	}
}
