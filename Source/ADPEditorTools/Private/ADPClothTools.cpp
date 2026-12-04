#include "ADPClothTools.h"
#include "Dataflow/DataflowInstance.h"
#include "Dataflow/DataflowObject.h"
#include "Modules/ModuleManager.h"
#include "MetaHumanGeometryRemoval.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Texture2D.h"
#include "Rendering/SkeletalMeshModel.h"
#include "MeshDescription.h"

IMPLEMENT_MODULE(FDefaultModuleImpl, ADPEditorTools);

// Marking a variable as overridden is private to Unreal's own details panel (its friend class, which lives in the
// DataflowEditor module we don't link); the same friend here reaches the exported setter
namespace UE::Dataflow::Private
{
	class FVariablesOverridesDetails
	{
	public:
		static void MarkOverridden(FDataflowVariableOverrides& O, const FGuid& Id) { O.SetVariableOverridden(Id, true); }
	};
}

static FDataflowInstance* InstanceOf(UObject* Asset)
{
	IDataflowInstanceInterface* I = Cast<IDataflowInstanceInterface>(Asset);
	return I ? &I->GetDataflowInstance() : nullptr;
}

bool UADPClothTools::SetDataflow(UObject* Asset, UObject* Dataflow, FName Terminal)
{
	FDataflowInstance* I = InstanceOf(Asset); UDataflow* D = Cast<UDataflow>(Dataflow);
	if (!I || !D) return false;
	Asset->Modify();
	I->SetDataflowAsset(D);
	I->SetDataflowTerminal(Terminal);
	I->SyncVariables();
	Asset->MarkPackageDirty();
	return true;
}

bool UADPClothTools::SetSizedOutfitSources(UObject* Asset, FName Variable, const TArray<FChaosSizedOutfitSource>& Sources)
{
	FDataflowInstance* I = InstanceOf(Asset);
	if (!I) return false;
	Asset->Modify();
	I->SyncVariables();
	FDataflowVariableOverrides& O = I->GetVariableOverrides();
	FInstancedPropertyBag& Bag = O.GetVariables();
	const FPropertyBagPropertyDesc* Desc = Bag.FindPropertyDescByName(Variable);
	if (!Desc) return false;
	TValueOrError<FPropertyBagArrayRef, EPropertyBagResult> Arr = Bag.GetMutableArrayRef(Variable);
	if (Arr.HasError()) return false;
	FPropertyBagArrayRef& A = Arr.GetValue();
	A.EmptyValues();
	A.AddValues(Sources.Num());
	for (int32 i = 0; i < Sources.Num(); ++i)
		if (A.SetValueStruct(i, Sources[i]) != EPropertyBagResult::Success) return false;
	UE::Dataflow::Private::FVariablesOverridesDetails::MarkOverridden(O, Desc->ID);
	Asset->MarkPackageDirty();
	return true;
}

bool UADPClothTools::Regenerate(UObject* Asset)
{
	FDataflowInstance* I = InstanceOf(Asset);
	return I && I->UpdateOwnerAsset(true);
}

FString UADPClothTools::DescribeDataflow(UObject* Asset)
{
	FDataflowInstance* I = InstanceOf(Asset);
	if (!I) return TEXT("(no dataflow instance)");
	FString S = FString::Printf(TEXT("dataflow=%s terminal=%s vars:"), *GetPathNameSafe(I->GetDataflowAsset()), *I->GetDataflowTerminal().ToString());
	const FInstancedPropertyBag& V = I->GetVariables();
	if (const UPropertyBag* B = V.GetPropertyBagStruct())
		for (const FPropertyBagPropertyDesc& Desc : B->GetPropertyDescs())
			S += FString::Printf(TEXT(" %s(%s)"), *Desc.Name.ToString(), Desc.CachedProperty ? *Desc.CachedProperty->GetCPPType() : TEXT("?"));
	return S;
}


FString UADPClothTools::GetPropertyText(UObject* Object, FName Property)
{
	FProperty* Prop = Object ? Object->GetClass()->FindPropertyByName(Property) : nullptr;
	if (!Prop) return FString();
	FString Out;
	Prop->ExportTextItem_Direct(Out, Prop->ContainerPtrToValuePtr<void>(Object), nullptr, Object, PPF_None);
	return Out;
}

FString UADPClothTools::SetPropertyFromText(UObject* Object, FName Property, const FString& Text)
{
	FProperty* Prop = Object ? Object->GetClass()->FindPropertyByName(Property) : nullptr;
	if (!Prop)
	{
		UE_LOG(LogTemp, Error, TEXT("ADP SetPropertyFromText: %s has no %s"), Object ? *Object->GetPathName() : TEXT("(none)"), *Property.ToString());
		return FString();
	}
	Object->Modify();
	Object->PreEditChange(Prop);
	if (!Prop->ImportText_Direct(*Text, Prop->ContainerPtrToValuePtr<void>(Object), Object, PPF_None))
	{
		UE_LOG(LogTemp, Error, TEXT("ADP SetPropertyFromText: %s.%s did not take '%s'"), *Object->GetPathName(), *Property.ToString(), *Text);
		return FString();
	}
	FPropertyChangedEvent Event(Prop);
	Object->PostEditChangeProperty(Event);
	Object->MarkPackageDirty();
	return GetPropertyText(Object, Property);
}

// ---- the skin-under-cloth probe (12-02): a mesh's LOD0 in bind pose, as json, for Tools/outfit_skin_mask.py
#include "Engine/SkeletalMesh.h"
#include "Rendering/SkeletalMeshModel.h"
#include "Rendering/SkeletalMeshLODModel.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "ChaosClothAsset/ClothAssetBase.h"
#include "ChaosClothAsset/CollectionClothFacade.h"

static FString MeshJson(const TArray<FVector3f>& V, const TArray<FVector2f>& UV, const TArray<FIntVector3>& T)
{
	FString S; S.Reserve(V.Num() * 60 + T.Num() * 24);
	S += TEXT("{\"v\":[");
	for (int32 i = 0; i < V.Num(); ++i) S += FString::Printf(TEXT("%s[%.4f,%.4f,%.4f]"), i ? TEXT(",") : TEXT(""), V[i].X, V[i].Y, V[i].Z);
	S += TEXT("],\"uv\":[");
	for (int32 i = 0; i < UV.Num(); ++i) S += FString::Printf(TEXT("%s[%.6f,%.6f]"), i ? TEXT(",") : TEXT(""), UV[i].X, UV[i].Y);
	S += TEXT("],\"t\":[");
	for (int32 i = 0; i < T.Num(); ++i) S += FString::Printf(TEXT("%s[%d,%d,%d]"), i ? TEXT(",") : TEXT(""), T[i].X, T[i].Y, T[i].Z);
	S += TEXT("]}");
	return S;
}

FString UADPClothTools::DumpMeshLOD0(UObject* Asset)
{
	TArray<FVector3f> V; TArray<FVector2f> UV; TArray<FIntVector3> T;
	if (const UChaosClothAssetBase* Cloth = Cast<UChaosClothAssetBase>(Asset))
	{
		for (int32 M = 0; M < Cloth->GetNumClothSimulationModels(); ++M)
		{
			const TArray<TSharedRef<const FManagedArrayCollection>>& Lods = Cloth->GetCollections(M);
			if (Lods.Num() == 0) continue;
			UE::Chaos::ClothAsset::FCollectionClothConstFacade F(Lods[0]);
			if (!F.IsValid()) continue;
			const int32 Base = V.Num();
			TConstArrayView<FVector3f> P = F.GetRenderPosition();
			TConstArrayView<TArray<FVector2f>> U = F.GetRenderUVs();
			for (int32 i = 0; i < P.Num(); ++i) { V.Add(P[i]); UV.Add(U.IsValidIndex(i) && U[i].Num() ? U[i][0] : FVector2f::ZeroVector); }
			for (const FIntVector3& I : F.GetRenderIndices())
				if (I.X >= 0 && I.Y >= 0 && I.Z >= 0 && I.X < P.Num() && I.Y < P.Num() && I.Z < P.Num())
					T.Add(FIntVector3(I.X + Base, I.Y + Base, I.Z + Base));
		}
		return V.Num() ? MeshJson(V, UV, T) : FString();
	}
	const USkeletalMesh* Mesh = Cast<USkeletalMesh>(Asset);
	if (!Mesh) return FString();
	const FSkeletalMeshModel* Model = Mesh->GetImportedModel();
	if (Model && Model->LODModels.Num() > 0 && Model->LODModels[0].Sections.Num() > 0)
	{
		const FSkeletalMeshLODModel& L = Model->LODModels[0];
		V.SetNumZeroed(L.NumVertices); UV.SetNumZeroed(L.NumVertices);
		for (const FSkelMeshSection& Sec : L.Sections)
			for (int32 i = 0; i < Sec.SoftVertices.Num(); ++i)
			{
				const int32 k = (int32)Sec.BaseVertexIndex + i;
				if (k >= V.Num()) { V.SetNumZeroed(k + 1); UV.SetNumZeroed(k + 1); }
				V[k] = Sec.SoftVertices[i].Position; UV[k] = Sec.SoftVertices[i].UVs[0];
			}
		for (int32 i = 0; i + 2 < L.IndexBuffer.Num(); i += 3)
			T.Add(FIntVector3((int32)L.IndexBuffer[i], (int32)L.IndexBuffer[i + 1], (int32)L.IndexBuffer[i + 2]));
		return MeshJson(V, UV, T);
	}
	const FSkeletalMeshRenderData* RD = const_cast<USkeletalMesh*>(Mesh)->GetResourceForRendering();
	if (!RD || RD->LODRenderData.Num() == 0) return FString();
	const FSkeletalMeshLODRenderData& R = RD->LODRenderData[0];
	const uint32 N = R.StaticVertexBuffers.PositionVertexBuffer.GetNumVertices();
	if (N == 0 || !R.StaticVertexBuffers.PositionVertexBuffer.GetAllowCPUAccess()) return FString();
	for (uint32 i = 0; i < N; ++i) { V.Add(R.StaticVertexBuffers.PositionVertexBuffer.VertexPosition(i)); UV.Add(R.StaticVertexBuffers.StaticMeshVertexBuffer.GetVertexUV(i, 0)); }
	TArray<uint32> Idx; R.MultiSizeIndexContainer.GetIndexBuffer(Idx);
	for (int32 i = 0; i + 2 < Idx.Num(); i += 3) T.Add(FIntVector3((int32)Idx[i], (int32)Idx[i + 1], (int32)Idx[i + 2]));
	return MeshJson(V, UV, T);
}

FString UADPClothTools::StripHiddenFaces(UObject* Asset, UTexture2D* Map, float MaxCullValue, float MinKeepValue, float MaxShrinkDistance, bool SkinSlotsOnly)
{
	using namespace UE::MetaHuman::GeometryRemoval;
	USkeletalMesh* Mesh = Cast<USkeletalMesh>(Asset);
	if (!Mesh || !Map || !Mesh->GetImportedModel()) return TEXT("no mesh or no map");
	FHiddenFaceMapTexture Tex; Tex.Texture = Map;
	Tex.Settings.MaxCullValue = MaxCullValue; Tex.Settings.MinKeepValue = MinKeepValue; Tex.Settings.MaxShrinkDistance = MaxShrinkDistance;
	TArray<FHiddenFaceMapImage> Images; FText Why;
	if (!TryConvertHiddenFaceMapTexturesToImages(MakeArrayView(&Tex, 1), Images, Why) || Images.Num() != 1)
		return FString::Printf(TEXT("map not readable: %s"), *Why.ToString());
	auto Tris = [Mesh](int32 L) { return Mesh->GetImportedModel()->LODModels.IsValidIndex(L) ? Mesh->GetImportedModel()->LODModels[L].IndexBuffer.Num() / 3 : -1; };
	FString R;
	for (int32 L = 0; L < Mesh->GetLODNum(); ++L)
	{
		if (!Mesh->GetImportedModel()->LODModels.IsValidIndex(L)) continue;
		// 12-03: the build's own removal picks the face's skin by Materials[Section.MaterialIndex]. After the HIGH build
		// strips LODs and their slots, a section's MaterialIndex no longer names its own slot (the per-LOD material map
		// does): the head's skin was never matched and a few hundred triangles of another section were tested instead.
		// Here a section is skin when the material it is DRAWN with (the LOD's material map first) is a head skin slot;
		// the removal is then given the names its MaterialIndex points to - only if no other section shares them.
		const TArray<FSkeletalMaterial>& Mats = Mesh->GetMaterials();
		const FSkeletalMeshLODInfo* Info = Mesh->GetLODInfo(L);
		const TArray<FSkelMeshSection>& Secs = Mesh->GetImportedModel()->LODModels[L].Sections;
		TArray<FName> Raw, Other; FString Desc;
		for (int32 S = 0; S < Secs.Num(); ++S)
		{
			const int32 Idx = Secs[S].MaterialIndex;
			const int32 Drawn = (Info && Info->LODMaterialMap.IsValidIndex(S) && Info->LODMaterialMap[S] != INDEX_NONE) ? Info->LODMaterialMap[S] : Idx;
			const FName RawName = Mats.IsValidIndex(Idx) ? Mats[Idx].MaterialSlotName : NAME_None;
			const FName DrawnName = Mats.IsValidIndex(Drawn) ? Mats[Drawn].MaterialSlotName : NAME_None;
			const bool bSkin = !SkinSlotsOnly || (DrawnName.ToString().StartsWith(TEXT("head_")) && DrawnName.ToString().EndsWith(TEXT("_shader_shader")));
			(bSkin ? Raw : Other).AddUnique(RawName);
			Desc += FString::Printf(TEXT("%s%d:%s>%s:%d"), S ? TEXT(",") : TEXT(""), S, *RawName.ToString(), *DrawnName.ToString(), Secs[S].NumTriangles);
		}
		const int32 Before = Tris(L);
		FString Res;
		if (SkinSlotsOnly && Raw.ContainsByPredicate([&Other](const FName& N) { return Other.Contains(N); }))
			Res = TEXT("NOT STRIPPED (a skin section's slot is shared with another section)");
		else if (SkinSlotsOnly && Raw.Num() == 0)
			Res = TEXT("no skin section");
		else
			Res = RemoveAndShrinkGeometry(Mesh, L, Images[0], SkinSlotsOnly ? TArray<FName>(Raw) : TArray<FName>()) ? TEXT("ok") : TEXT("FAILED");
		R += FString::Printf(TEXT("LOD%d [%s] %s: %d -> %d tris; "), L, *Desc, *Res, Before, Tris(L));
	}
	Mesh->MarkPackageDirty();
	return R;
}

// 12-04: women pilots' open V showed a slit at the bottom of the neck - the face mesh's lowest skin ended behind and above
// the body's top edge (MH_069: 0.6 cm behind, 0.56 cm above; MH_060 overlaps 1.7 cm). The face's bottom band at the front
// of the neck is lowered and brought forward so it overlaps the body by WantOverlap cm, just in front of the body skin.
static float AdpSmooth(float E0, float E1, float X)
{
	const float T = FMath::Clamp((X - E0) / FMath::Max(E1 - E0, 1e-4f), 0.f, 1.f);
	return T * T * (3.f - 2.f * T);
}

FString UADPClothTools::OverlapNeckSeam(UObject* FaceAsset, UObject* BodyAsset, float WantOverlap, float Clear, float Band, float HalfWidth)
{
	USkeletalMesh* Face = Cast<USkeletalMesh>(FaceAsset);
	USkeletalMesh* Body = Cast<USkeletalMesh>(BodyAsset);
	if (!Face || !Body || !Body->HasMeshDescription(0)) return TEXT("no face/body mesh description");
	const FMeshDescription* BMD = Body->GetMeshDescription(0);
	if (!BMD || BMD->IsEmpty()) return TEXT("body mesh description empty");
	// Body front-centre top edge and the body skin in front of the neck (points kept for the per-point clearance below)
	TArray<FVector3f> BP;
	float ZB = -1e9f;
	{
		TVertexAttributesConstRef<FVector3f> Pos = BMD->GetVertexPositions();
		for (const FVertexID V : BMD->Vertices().GetElementIDs())
		{
			const FVector3f P = Pos[V];
			if (P.Y > 2.f && FMath::Abs(P.X) < 2.f * HalfWidth + 1.f) BP.Add(P);
			if (P.Y > 2.f && FMath::Abs(P.X) < 1.5f) ZB = FMath::Max(ZB, P.Z);
		}
	}
	if (ZB < -1e8f) return TEXT("no body front edge");
	auto BodyFrontY = [&BP](float X, float Z, float R) { float Y = -1e9f; for (const FVector3f& P : BP) if (FMath::Abs(P.X - X) < R && FMath::Abs(P.Z - Z) < R) Y = FMath::Max(Y, P.Y); return Y; };
	FString Rep = FString::Printf(TEXT("body front top z %.2f; "), ZB);
	bool bAny = false;
	FScopedSkeletalMeshPostEditChange Scope(Face);
	Face->InvalidateDeriveDataCacheGUID();
	for (int32 L = 0; L < Face->GetLODNum(); ++L)
	{
		if (!Face->HasMeshDescription(L)) { Rep += FString::Printf(TEXT("LOD%d no MD; "), L); continue; }
		const FMeshDescription* Src = Face->GetMeshDescription(L);
		if (!Src || Src->IsEmpty()) continue;
		FMeshDescription MD = *Src;
		TVertexAttributesRef<FVector3f> Pos = MD.GetVertexPositions();
		// Face bottom at the front centre, and the bottom profile across the front (0.5 cm columns)
		float ZF = 1e9f, YF = 0.f;
		const int32 NB = FMath::CeilToInt(4.f * HalfWidth / 0.5f) + 3;
		TArray<float> Bottom; Bottom.Init(1e9f, NB);
		auto Col = [&](float X) { return FMath::Clamp(FMath::FloorToInt((X + 2.f * HalfWidth + 0.5f) / 0.5f), 0, NB - 1); };
		for (const FVertexID V : MD.Vertices().GetElementIDs())
		{
			const FVector3f P = Pos[V];
			if (P.Y <= 2.f || FMath::Abs(P.X) > 2.f * HalfWidth + 0.5f) continue;
			Bottom[Col(P.X)] = FMath::Min(Bottom[Col(P.X)], P.Z);
			if (FMath::Abs(P.X) < 1.5f && P.Z < ZF) { ZF = P.Z; YF = P.Y; }
		}
		if (ZF > 1e8f) { Rep += FString::Printf(TEXT("LOD%d no front edge; "), L); continue; }
		const float Drop = FMath::Max(0.f, ZF - ZB + WantOverlap);
		// (12-04 15:50) The body's front top must be the neck's edge. Under a closed shirt whose map removes the chest skin it
		// is found at the waist (MH_069: 85.6 cm, a 43 cm drop) and the chin was dragged into notches: never move that far.
		if (Drop > Band) { Rep += FString::Printf(TEXT("LOD%d skipped: drop %.2f > band %.2f (body front top is not the neck edge); "), L, Drop, Band); continue; }
		const float BY = BodyFrontY(0.f, ZF - Drop, 0.6f);
		const float DyC = BY > -1e8f ? FMath::Max(0.f, BY + Clear - YF) : 0.f;
		int32 Moved = 0, Pushed = 0;
		if (Drop > 0.f || DyC > 0.f)
		{
			for (const FVertexID V : MD.Vertices().GetElementIDs())
			{
				FVector3f P = Pos[V];
				const float Wx = 1.f - AdpSmooth(HalfWidth, 2.f * HalfWidth, FMath::Abs(P.X));
				const float Wy = AdpSmooth(YF - 5.f, YF - 3.f, P.Y);
				if (Bottom[Col(P.X)] > 1e8f) continue;
				const float Wz = 1.f - AdpSmooth(0.f, Band, P.Z - Bottom[Col(P.X)]);
				const float W = Wx * Wy * Wz;
				if (W <= 0.f) continue;
				P.Z -= W * Drop; P.Y += W * DyC; ++Moved;
				const float Y = BodyFrontY(P.X, P.Z, 0.8f);
				if (Y > -1e8f && P.Y < Y + Clear * W) { P.Y = Y + Clear * W; ++Pushed; }
				Pos[V] = P;
			}
			Face->CreateMeshDescription(L, MoveTemp(MD));
			Face->CommitMeshDescription(L);
			bAny = true;
		}
		Rep += FString::Printf(TEXT("LOD%d face front bottom y %.2f z %.2f, drop %.2f fwd %.2f, %d moved %d pushed; "), L, YF, ZF, Drop, DyC, Moved, Pushed);
	}
	if (bAny) Face->MarkPackageDirty();
	return Rep;
}

static float GTuckDiag[4];   // (no arm found, measured, sum arm radius, sum cuff radius: the report)
static void AdpTuckSide(TArray<FVector3f>& P, const TArray<FVector3f>& Arm, int32 Side, float Band, float Clear, float MinAbsX, int32& Moved, float& MaxShift, float& ZOut)
{
	TArray<int32> Near; float ZMin = 1e9f;
	for (int32 i = 0; i < P.Num(); ++i) if (P[i].X * Side > MinAbsX && P[i].Z > 80.f && P[i].Z < 125.f) ZMin = FMath::Min(ZMin, P[i].Z);
	ZOut = ZMin;
	if (ZMin > 1e8f) return;
	for (int32 i = 0; i < P.Num(); ++i) if (P[i].X * Side > MinAbsX && P[i].Z >= ZMin && P[i].Z < ZMin + Band) Near.Add(i);
	TArray<FVector3f> Orig; for (int32 i : Near) Orig.Add(P[i]);
	for (int32 k = 0; k < Near.Num(); ++k)
	{
		const FVector3f V = Orig[k];
		const float W = 1.f - AdpSmooth(0.f, Band, V.Z - ZMin);
		if (W <= 0.f) continue;
		// the cuff ring's own centre in this slice, then only the arm points round it (at cuff height the hip is near too:
		// taking every point past MinAbsX put the hip in the "arm" and nothing was ever pulled in)
		FVector2f Cc(0, 0); int32 Nc = 0;
		for (const FVector3f& O : Orig) if (FMath::Abs(O.Z - V.Z) < 1.f) { Cc += FVector2f(O.X, O.Y); ++Nc; }
		if (Nc < 4) continue;
		Cc /= (float)Nc;
		FVector2f C(0, 0); int32 N = 0;
		for (const FVector3f& A : Arm) if (A.X * Side > 0.f && FMath::Abs(A.Z - V.Z) < 1.f && FVector2f::Distance(FVector2f(A.X, A.Y), Cc) < 9.f) { C += FVector2f(A.X, A.Y); ++N; }
		if (N < 6) { ++GTuckDiag[0]; continue; }
		C /= (float)N;
		FVector2f D(V.X - C.X, V.Y - C.Y); const float R = D.Size(); if (R < 0.5f) continue; D /= R;
		float ArmR = -1.f;
		for (const FVector3f& A : Arm)
		{
			if (A.X * Side <= 0.f || FMath::Abs(A.Z - V.Z) > 1.f || FVector2f::Distance(FVector2f(A.X, A.Y), Cc) >= 9.f) continue;
			const FVector2f Q(A.X - C.X, A.Y - C.Y); const float Along = FVector2f::DotProduct(Q, D);
			if (Along > 0.f && FMath::Abs(Q.X * D.Y - Q.Y * D.X) < 1.f) ArmR = FMath::Max(ArmR, Along);
		}
		if (ArmR < 0.f) continue;
		float RIn = R;
		for (const FVector3f& O : Orig)
		{
			if (FMath::Abs(O.Z - V.Z) > 0.75f) continue;
			const FVector2f Q(O.X - C.X, O.Y - C.Y); const float Along = FVector2f::DotProduct(Q, D);
			if (Along > 0.f && FMath::Abs(Q.X * D.Y - Q.Y * D.X) < 1.2f) RIn = FMath::Min(RIn, Along);
		}
		GTuckDiag[1] += 1.f; GTuckDiag[2] += ArmR; GTuckDiag[3] += RIn;
		// (the rolled cuff has an inner layer already inside the arm: limiting the pull by the innermost layer moved nothing.
		// Each point outside the arm is pulled to Clear off it; points already inside stay)
		const float Shift = W * FMath::Max(0.f, R - (ArmR + Clear));
		if (Shift <= 0.f) continue;
		P[Near[k]].X -= D.X * Shift; P[Near[k]].Y -= D.Y * Shift; ++Moved; MaxShift = FMath::Max(MaxShift, Shift);
	}
}

FString UADPClothTools::TuckCuffs(UObject* OutfitMesh, UObject* BodyMesh, float Band, float Clear, float MinAbsX)
{
	// The built person's outfit is a baked skeletal mesh (People/Built/<name>/Clothing/<name>_Outfits), edited like the face
	USkeletalMesh* Cloth = Cast<USkeletalMesh>(OutfitMesh);
	USkeletalMesh* Body = Cast<USkeletalMesh>(BodyMesh);
	if (!Cloth) return FString::Printf(TEXT("outfit is not a skeletal mesh (%s)"), OutfitMesh ? *OutfitMesh->GetClass()->GetName() : TEXT("null"));
	if (!Body || !Body->HasMeshDescription(0)) return TEXT("no body mesh description");
	const FMeshDescription* BMD = Body->GetMeshDescription(0);
	if (!BMD || BMD->IsEmpty()) return TEXT("body mesh description empty");
	TArray<FVector3f> Arm;
	{
		TVertexAttributesConstRef<FVector3f> Pos = BMD->GetVertexPositions();
		for (const FVertexID V : BMD->Vertices().GetElementIDs()) { const FVector3f P = Pos[V]; if (FMath::Abs(P.X) > MinAbsX - 4.f && P.Z > 70.f && P.Z < 130.f) Arm.Add(P); }
	}
	FString Rep = FString::Printf(TEXT("arm pts %d; "), Arm.Num());
	bool bAny = false;
	FScopedSkeletalMeshPostEditChange Scope(Cloth);
	Cloth->InvalidateDeriveDataCacheGUID();
	for (int32 L = 0; L < Cloth->GetLODNum(); ++L)
	{
		if (!Cloth->HasMeshDescription(L)) { Rep += FString::Printf(TEXT("LOD%d no MD; "), L); continue; }
		const FMeshDescription* Src = Cloth->GetMeshDescription(L);
		if (!Src || Src->IsEmpty()) continue;
		FMeshDescription MD = *Src;
		TVertexAttributesRef<FVector3f> Pos = MD.GetVertexPositions();
		TArray<FVertexID> Ids; TArray<FVector3f> P;
		for (const FVertexID V : MD.Vertices().GetElementIDs()) { Ids.Add(V); P.Add(Pos[V]); }
		int32 Moved = 0;
		for (int32 Side = -1; Side <= 1; Side += 2)
		{
			int32 M = 0; float MaxShift = 0.f, Z = 0.f;
			FMemory::Memzero(GTuckDiag, sizeof(GTuckDiag));
			AdpTuckSide(P, Arm, Side, Band, Clear, MinAbsX, M, MaxShift, Z);
			Moved += M;
			const float Nm = FMath::Max(1.f, GTuckDiag[1]);
			Rep += FString::Printf(TEXT("LOD%d %s cuff z %.1f: %d moved, max %.2f cm (no arm %d, measured %d, mean arm r %.2f, cuff r %.2f); "), L, Side > 0 ? TEXT("+x") : TEXT("-x"), Z, M, MaxShift, (int32)GTuckDiag[0], (int32)GTuckDiag[1], GTuckDiag[2] / Nm, GTuckDiag[3] / Nm);
		}
		if (Moved == 0) continue;
		for (int32 i = 0; i < Ids.Num(); ++i) Pos[Ids[i]] = P[i];
		Cloth->CreateMeshDescription(L, MoveTemp(MD));
		Cloth->CommitMeshDescription(L);
		bAny = true;
	}
	if (bAny) Cloth->MarkPackageDirty();
	return Rep;
}
