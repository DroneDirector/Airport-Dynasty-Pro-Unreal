#include "ADPClothTools.h"
#include "Dataflow/DataflowInstance.h"
#include "Dataflow/DataflowObject.h"
#include "Modules/ModuleManager.h"
#include "MetaHumanGeometryRemoval.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Texture2D.h"
#include "Rendering/SkeletalMeshModel.h"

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
