// The globe: a Cesium georeference at the terminal's origin, turned to the runway's heading; the Earth's ellipsoid as a
// tileset with the Sentinel-2 cloudless 2016 imagery on it.
#include "Globe.h"
#if PLATFORM_WINDOWS
#include "GeoFrame.h"
#include "Site.h"
#include "Windows/WindowsHWrapper.h"   // (Windows' headers the Unreal way, before Cesium's: its own include of windows.h then leaves no min/max/GetObject macros behind for the next files of the build chunk)
#endif
#include "LandCorridor.h"
#include "ADPLog.h"
#include "PerfLog.h"
// (Windows' own OPAQUE macro would break Cesium's glTF names when the build puts a Windows file before this one)
#ifdef OPAQUE
#undef OPAQUE
#endif
#include "CesiumGeoreference.h"
#include "Ocean.h"
#include "Materials/MaterialInterface.h"
#include "TerrainPacks.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonReader.h"
#include "Dom/JsonObject.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "Cesium3DTileset.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Misc/ConfigCacheIni.h"
#include "CesiumUrlTemplateRasterOverlay.h"
#include "CesiumCartographicPolygon.h"
#include "CesiumPolygonRasterOverlay.h"
#include "TerminalPlan.h"
#include "Components/PrimitiveComponent.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "EngineUtils.h"

#pragma region Placing

FString AGlobe::TerrainLayer()
{
	FString Layer = FPaths::ProjectContentDir() / TEXT("Terrain/layer.json");
	// -LocalTerrain (editor only): the converter's fresh output on F: before it is packed and uploaded (a check of a rebuild)
	if (!FPlatformProperties::RequiresCookedData() && FParse::Param(FCommandLine::Get(), TEXT("LocalTerrain")) && FPaths::FileExists(TEXT("F:/ADP-Terrain/tiles-v2/layer.json"))) Layer = TEXT("F:/ADP-Terrain/tiles-v2/layer.json");
	// the world's terrain downloaded by the game (TerrainPacks.h), once every pack is in
	if (!FPaths::FileExists(Layer) && ADPTerrain::Ready()) Layer = ADPTerrain::Dir() / TEXT("layer.json");
	// the converter's output on this PC only when run from the editor (a release uses what it downloaded)
	if (!FPaths::FileExists(Layer) && !FPlatformProperties::RequiresCookedData()) Layer = TEXT("F:/ADP-Terrain/tiles-v2/layer.json");
	return FPaths::FileExists(Layer) ? Layer : FString();
}

void AGlobe::Build(const FAirfieldData& F)
{
	UWorld* W = GetWorld();
	if (!W) return;
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	// the terminal's origin on the Earth: the plan's x runs true 068° (the runway), its y true 338°; the runway's middle
	// (x 81, y 646) is at the airport's coordinates, so the origin is 166.9 m east and 629.3 m south of it
	const double H = FMath::DegreesToRadians(double(F.Heading));
	const double MidX = (F.RwyX0 + F.RwyX1) / 2, MidY = F.RwyY;
	const double East = -MidX * FMath::Sin(H) - MidY * FMath::Sin(H - HALF_PI);
	const double North = -MidX * FMath::Cos(H) - MidY * FMath::Cos(H - HALF_PI);
	const double Lat = F.Lat + North / 111320.0;
	const double Lon = F.Lon + East / (111320.0 * FMath::Cos(FMath::DegreesToRadians(F.Lat)));

	ACesiumGeoreference* G = W->SpawnActor<ACesiumGeoreference>(FVector::ZeroVector, FRotator::ZeroRotator, P);
	if (!G) return;
	// the terrain that ships with the game (Tools/MakeTerrain.py): its layer.json in Content/Terrain (a release), or the
	// converter's output on this PC; the airport's ground height (above the WGS84 ellipsoid) comes with it, so Unreal's
	// ground (z = 0) sits on it. Without terrain: the smooth globe 1 m under the airport.
	const FString Layer = TerrainLayer();
	const bool bTerrain = !Layer.IsEmpty();
	double Ground = -1.0;
	{
		FString Text;
		TSharedPtr<FJsonObject> J;
		for (const FString& F2 : {ADPSite::File(TEXT("terrain.json"))})
			if (bTerrain && FFileHelper::LoadFileToString(Text, *F2) && FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), J) && J.IsValid())
			{ Ground = J->GetNumberField(TEXT("airportHeight")); break; }
	}
	// the terrain's flat airport 40 cm under Unreal's own ground (no flicker where they meet)
	G->SetOriginLongitudeLatitudeHeight(FVector(Lon, Lat, Ground >= 0 ? Ground + 0.4 : 1.0));
	// Unreal's x is east on the globe; turned so it runs along the runway (068°, 22° north of east)
	G->SetActorRotation(FRotator(0, 90.0 - F.Heading, 0));

	ACesium3DTileset* Tiles = W->SpawnActor<ACesium3DTileset>(FVector::ZeroVector, FRotator::ZeroRotator, P);
	if (!Tiles) return;
	Tiles->SetGeoreference(G);
	// held in the georeference's frame, so it turns with it: the Earth under the airport along its runway (2026-11-20:
	// spawned loose it was never turned - the airport lay east-west on the real map; GeoFrame.h)
	Tiles->AttachToActor(G, FAttachmentTransformRules::KeepRelativeTransform);
	// the ground all round you loaded (not only what the camera faces), so it is solid to stand and walk on everywhere,
	// and the grass finds it behind you too; tiles away from the view are kept at a coarser detail
	Tiles->EnableFrustumCulling = false;
	Tiles->EnforceCulledScreenSpaceError = true;
	Tiles->CulledScreenSpaceError = 64.0;
	// the terrain's detail fixed at Normal (owner, 2026-11-14: its setting removed - lower detail let the coarse distant
	// land stand through the roads); a saved older setting is ignored
	LandError = 16.f;
	// (owner, 2026-11-20: locked for everyone - never a player setting, so the ground never breaks; only a developer's test
	// in the editor may try another value with -LandError=N, which a released game ignores)
	if (!FPlatformProperties::RequiresCookedData()) { float Dev = 0.f; if (FParse::Value(FCommandLine::Get(), TEXT("LandError="), Dev) && Dev > 0.f) LandError = Dev; }
	LandError = FMath::Clamp(LandError, 4.f, 32.f);
	Tiles->SetMaximumScreenSpaceError(LandError);
	Tiles->CulledScreenSpaceError = LandError * 4.0;
	if (bTerrain && Ground >= 0)
	{
		Tiles->SetTilesetSource(ETilesetSource::FromUrl);
		Tiles->SetUrl(TEXT("file:///") + FPaths::ConvertRelativePathToFull(Layer));
		// the sea everywhere the terrain's water mask says so (MakeTerrain.py marks it): Cesium's water material
		Tiles->SetEnableWaterMask(!FParse::Param(FCommandLine::Get(), TEXT("NoWaterMat")));
		if (!FParse::Param(FCommandLine::Get(), TEXT("NoWaterMat")))
		if (UMaterialInterface* Water = LoadObject<UMaterialInterface>(nullptr, TEXT("/CesiumForUnreal/Materials/Instances/MI_CesiumThreeOverlaysAndClippingAndWater.MI_CesiumThreeOverlaysAndClippingAndWater")))
			Tiles->SetMaterial(Water);
	}
	else Tiles->SetTilesetSource(ETilesetSource::FromEllipsoid);

	// the terrain cut away inside the airfield (owner, 2026-11-11): its coarse tiles stood up to 0.8 m over the airfield's
	// own ground and hid the taxiways, the runway and the hangar apron under the black sand. Inside the boundary the
	// airfield's own surfaces are the ground (its grass under everything, the aprons, taxiways and runway on it)
	if (bTerrain && Ground >= 0 && !FParse::Param(FCommandLine::Get(), TEXT("NoAirfieldCut")))
	{
		const auto& B = F.Boundary;
		Airfield = FBox2D(FVector2D(FMath::Min(B.X0, B.X1), FMath::Min(B.Y0, B.Y1)), FVector2D(FMath::Max(B.X0, B.X1), FMath::Max(B.Y0, B.Y1)));
		TArray<FVector> Corners;
		TArray<FVector2D> Outline;   // (the fence's own outline when airfield.json draws one, else its box)
		for (const FVector2f& C : F.BoundaryPts) Outline.Add(FVector2D(C));
		if (Outline.Num() < 3) Outline = { FVector2D(B.X0, B.Y0), FVector2D(B.X1, B.Y0), FVector2D(B.X1, B.Y1), FVector2D(B.X0, B.Y1) };
		for (const FVector2D& C : Outline)
			Corners.Add(ADPGeo::ToEarth(G, FTerminalPlan::ToWorld(C.X, 0.f, C.Y)));
		if (ACesiumCartographicPolygon* Poly = W->SpawnActor<ACesiumCartographicPolygon>(FVector::ZeroVector, FRotator::ZeroRotator, P))
		{
			Poly->SetPolygonPoints(ECesiumCoordinateReferenceSystem::LongitudeLatitudeHeight, Corners);
			UCesiumPolygonRasterOverlay* Cut = NewObject<UCesiumPolygonRasterOverlay>(Tiles, TEXT("AirfieldCut"));
			Cut->MaterialLayerKey = TEXT("Clipping");
			Cut->Polygons.Add(Poly);
			// and the band along the roads outside the airfield, where our own land is the ground (LandCorridor.h)
			for (const TArray<FVector2D>& Ring : ALandCorridor::GlobeCut())
			{
				TArray<FVector> LL;
				for (const FVector2D& C : Ring) LL.Add(ADPGeo::ToEarth(G, FTerminalPlan::ToWorld(C.X, 0.f, C.Y)));
				if (ACesiumCartographicPolygon* RP = W->SpawnActor<ACesiumCartographicPolygon>(FVector::ZeroVector, FRotator::ZeroRotator, P))
				{ RP->SetPolygonPoints(ECesiumCoordinateReferenceSystem::LongitudeLatitudeHeight, LL); Cut->Polygons.Add(RP); }
			}
			Cut->ExcludeSelectedTiles = true;
			Tiles->AddInstanceComponent(Cut);
			Cut->RegisterComponent();
			ADP_LOG(TEXT("Globe: the terrain cut away over the airfield (%.0f x %.0f m)"), Airfield.GetSize().X, Airfield.GetSize().Y);
		}
		else ADP_ERROR(TEXT("Globe: the airfield's cut could not be made: the terrain stays over the airfield"));
	}

	// the sea round the airport, meeting the real coastline, at sea level: with the shipped terrain, the airport's
	// ground height less its height above the sea; on the smooth globe, just above it
	if (!FParse::Param(FCommandLine::Get(), TEXT("NoOcean")))   // (-NoOcean: test)
	if (AOcean* Sea = W->SpawnActor<AOcean>(FVector::ZeroVector, FRotator::ZeroRotator, P))
	{
		// a site by a lake (Chablais: Lake Geneva, 372 m): the water at the lake's level instead of the sea's
		double Level = 0.0; if (TSharedPtr<FJsonObject> Si = ADPSite::Info(ADPSite::Id())) Si->TryGetNumberField(TEXT("lakeLevelM"), Level);
		Sea->Build(G, bTerrain && Ground >= 0 ? Ground - F.ElevFt * 0.3048 + Level + 0.1 : 0.25);
	}

	Earth = Tiles;
	Current = this;
	GConfig->GetInt(TEXT("ADP.Graphics"), TEXT("Imagery"), Source, GGameUserSettingsIni);
	Probe(FMath::Clamp(Source, 0, 3));
	ADP_LOG(TEXT("Globe placed: origin %.6f N, %.6f E, runway %.0f°"), Lat, Lon, F.Heading);
	// where the runway's ends really land on the Earth (the georeference's own answer), to check the rotation
	for (const float X : {F.RwyX0, F.RwyX1})
	{
		const FVector L = ADPGeo::ToEarth(G, FTerminalPlan::ToWorld(X, 0.f, F.RwyY));
		ADP_LOG(TEXT("Globe check: runway end x %.0f at %.6f N, %.6f E"), X, L.Y, L.X);
	}
}

#pragma endregion

#pragma region The satellite pictures

int32 AGlobe::Source = 0;
int32 AGlobe::ShownSource = 0;
FString AGlobe::Note;
float AGlobe::LandError = 16.f;

void AGlobe::ApplyLand()
{
	LandError = FMath::Clamp(LandError, 4.f, 32.f);
	if (AGlobe* G = Current.Get())
		if (G->Earth) { G->Earth->SetMaximumScreenSpaceError(LandError); G->Earth->CulledScreenSpaceError = LandError * 4.0; }
}

FString AGlobe::LandName()
{
	return LandError >= 26.f ? TEXT("Soft") : LandError >= 13.f ? TEXT("Normal") : LandError >= 7.f ? TEXT("Sharp") : TEXT("Very sharp");
}
TWeakObjectPtr<AGlobe> AGlobe::Current;

namespace
{
	struct FSource { const TCHAR* Name; const TCHAR* Url; int32 MaxLevel; const TCHAR* Probe; };   // (their credits: Settings - Credits)
	const FSource Sources[] = {
		{TEXT("Sentinel-2 cloudless 2016 (EOX, 10 m)"), TEXT("https://tiles.maps.eox.at/wmts/1.0.0/s2cloudless_3857/default/g/{z}/{reverseY}/{x}.jpg"), 15,
			TEXT("https://tiles.maps.eox.at/wmts/1.0.0/s2cloudless_3857/default/g/0/0/0.jpg")},
		{TEXT("NASA Landsat global mosaic (30 m)"), TEXT("https://gibs.earthdata.nasa.gov/wmts/epsg3857/best/Landsat_WELD_CorrectedReflectance_TrueColor_Global_Annual/default/GoogleMapsCompatible_Level12/{z}/{reverseY}/{x}.jpg"), 12,
			TEXT("https://gibs.earthdata.nasa.gov/wmts/epsg3857/best/Landsat_WELD_CorrectedReflectance_TrueColor_Global_Annual/default/GoogleMapsCompatible_Level12/0/0/0.jpg")},
		{TEXT("NASA Blue Marble (500 m)"), TEXT("https://gibs.earthdata.nasa.gov/wmts/epsg3857/best/BlueMarble_NextGeneration/default/GoogleMapsCompatible_Level8/{z}/{reverseY}/{x}.jpeg"), 8,
			TEXT("https://gibs.earthdata.nasa.gov/wmts/epsg3857/best/BlueMarble_NextGeneration/default/GoogleMapsCompatible_Level8/0/0/0.jpeg")},
		{TEXT("ESA WorldCover land cover (on this PC, 10 m)"), TEXT(""), 8, TEXT("")},
	};

	// the land cover (Tools/MakeLandCover.py) downloaded with the world's terrain, or the converter's output (editor)
	FString LandCover()
	{
		const FString D = ADPTerrain::Dir() / TEXT("landcover");
		if (FPaths::FileExists(D / TEXT("world/0/0/0.jpg"))) return D;
		if (!FPlatformProperties::RequiresCookedData() && FPaths::FileExists(TEXT("F:/ADP-Terrain/landcover/world/0/0/0.jpg"))) return TEXT("F:/ADP-Terrain/landcover");
		return FString();
	}
}

FString AGlobe::SourceName(int32 S) { return Sources[FMath::Clamp(S, 0, 3)].Name; }

void AGlobe::UseSource(int32 S)
{
	S = FMath::Clamp(S, 0, 3);
	Source = S;   // the one asked for (the probe reports against it)
	GConfig->SetInt(TEXT("ADP.Graphics"), TEXT("Imagery"), S, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
	if (AGlobe* G = Current.Get()) G->Probe(S);
}

void AGlobe::Probe(int32 S)
{
	// one small picture first: when the source refuses (or can't be reached), the next one is used
	// the land cover is on this PC: nothing to ask
	if (S == 3)
	{
		const bool bHave = !LandCover().IsEmpty();
		SetImagery(bHave ? 3 : 2);
		Note = bHave ? TEXT("Ground: the land cover on this PC (ESA WorldCover).") : TEXT("The land cover isn't on this PC yet (it comes with the world's terrain): NASA Blue Marble meanwhile.");
		Source = 3;
		return;
	}
	Note = FString::Printf(TEXT("Trying %s…"), *SourceName(S));
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> R = FHttpModule::Get().CreateRequest();
	R->SetURL(Sources[S].Probe);
	R->SetVerb(TEXT("GET"));
	TWeakObjectPtr<AGlobe> Me(this);
	const int32 Wanted = FMath::Clamp(Source, 0, 3);
	R->OnProcessRequestComplete().BindLambda([Me, S, Wanted](FHttpRequestPtr, FHttpResponsePtr Res, bool bOk)
	{
		AGlobe* G = Me.Get();
		if (!G) return;
		const bool bWorks = bOk && Res.IsValid() && Res->GetResponseCode() == 200;
		// nothing online answers: the land cover on this PC, if it is there
		if (!bWorks && S >= 2 && !LandCover().IsEmpty())
		{
			G->SetImagery(3);
			Note = TEXT("No satellite pictures can be reached, so the game shows the land cover on this PC (ESA WorldCover).");
			return;
		}
		if (bWorks || S >= 2)
		{
			G->SetImagery(S);
			ADP_LOG(TEXT("Globe pictures: %s (asked for %s, answer %d)"), *SourceName(S), *SourceName(Wanted), Res.IsValid() ? Res->GetResponseCode() : 0);
			Note = S == Wanted || !bWorks ? FString::Printf(TEXT("Satellite pictures: %s."), *SourceName(S))
				: FString::Printf(TEXT("%s isn't answering, so the game uses %s."), *SourceName(Wanted), *SourceName(S));
			return;
		}
		G->Probe(S + 1);
	});
	R->ProcessRequest();
	Source = Wanted;
}

bool AGlobe::AddSitePhoto(const TCHAR* Key)
{
	// where the site's photo tiles are: downloaded with the terrain (a release), the site's data folder, or (editor) the
	// converter's output named in site.json "imageryDev"
	FString Dir;
	TArray<FString> Try = {ADPTerrain::Dir() / TEXT("Sites") / ADPSite::Id() / TEXT("imagery"), ADPSite::File(TEXT("imagery"))};
	if (!FPlatformProperties::RequiresCookedData())
		if (TSharedPtr<FJsonObject> I = ADPSite::Info(ADPSite::Id())) { FString Dev; if (I->TryGetStringField(TEXT("imageryDev"), Dev)) Try.Add(Dev); }
	for (const FString& D : Try) if (FPaths::FileExists(D / TEXT("tiles.json"))) { Dir = FPaths::ConvertRelativePathToFull(D); break; }
	if (Dir.IsEmpty()) return false;
	FString Text; TSharedPtr<FJsonObject> J;
	if (!FFileHelper::LoadFileToString(Text, *(Dir / TEXT("tiles.json"))) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), J) || !J.IsValid()) return false;
	UCesiumUrlTemplateRasterOverlay* O = NewObject<UCesiumUrlTemplateRasterOverlay>(Earth, TEXT("SitePhoto"));
	// numbered inside the area's own rectangle (its first web-Mercator level's tiles as the roots), rows from the north
	O->TemplateUrl = TEXT("file:///") + Dir / TEXT("{z}/{x}/{reverseY}.jpg");
	O->Projection = ECesiumUrlTemplateRasterOverlayProjection::WebMercator;
	O->bSpecifyTilingScheme = true;
	O->RootTilesX = int32(J->GetNumberField(TEXT("rootX"))); O->RootTilesY = int32(J->GetNumberField(TEXT("rootY")));
	O->RectangleWest = J->GetNumberField(TEXT("west")); O->RectangleSouth = J->GetNumberField(TEXT("south"));
	O->RectangleEast = J->GetNumberField(TEXT("east")); O->RectangleNorth = J->GetNumberField(TEXT("north"));
	O->MinimumLevel = int32(J->GetNumberField(TEXT("minLevel"))); O->MaximumLevel = int32(J->GetNumberField(TEXT("maxLevel")));
	O->TileWidth = 256; O->TileHeight = 256;
	O->MaterialLayerKey = Key;
	if (FBoolProperty* Show = FindFProperty<FBoolProperty>(UCesiumRasterOverlay::StaticClass(), TEXT("ShowCreditsOnScreen"))) Show->SetPropertyValue_InContainer(O, false);
	O->RegisterComponent();
	Earth->AddInstanceComponent(O);
	SitePhoto = O;
	ADP_LOG(TEXT("Globe: the site's photo from %s (to level %d)"), *Dir, O->MaximumLevel);
	return true;
}

void AGlobe::AddGrassColour(const TCHAR* Key)
{
	// the airfield's grass colour over the globe in the ring round the airport and round our own land (owner,
	// 2026-11-15: "cover it by grass ... several kilometres ... the exact same grass"): Tools/make_grass_area.py's
	// tiles (geographic, y from the south, see-through outside the area and over water), on top of the picture
	if (GrassColour) { GrassColour->DestroyComponent(); GrassColour = nullptr; }
	const FString Dir = FPaths::ConvertRelativePathToFull(ADPSite::File(TEXT("grass-tiles")));
	FString Text; TSharedPtr<FJsonObject> J;
	if (!FFileHelper::LoadFileToString(Text, *(Dir / TEXT("tiles.json"))) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), J) || !J.IsValid()) { ADP_WARN(TEXT("Globe: no grass colour tiles (Tools/make_grass_area.py)")); return; }
	UCesiumUrlTemplateRasterOverlay* O = NewObject<UCesiumUrlTemplateRasterOverlay>(Earth, TEXT("GrassColour"));
	O->TemplateUrl = TEXT("file:///") + Dir / TEXT("{z}/{x}/{y}.png");
	O->Projection = ECesiumUrlTemplateRasterOverlayProjection::Geographic;
	O->bSpecifyTilingScheme = true;
	O->RootTilesX = 1; O->RootTilesY = 1;   // (one root tile over the area: Cesium numbers the tiles inside the rectangle)
	O->RectangleWest = J->GetNumberField(TEXT("west")); O->RectangleSouth = J->GetNumberField(TEXT("south"));
	O->RectangleEast = J->GetNumberField(TEXT("east")); O->RectangleNorth = J->GetNumberField(TEXT("north"));
	O->MinimumLevel = int32(J->GetNumberField(TEXT("minLevel"))); O->MaximumLevel = int32(J->GetNumberField(TEXT("maxLevel")));
	O->TileWidth = 256; O->TileHeight = 256;
	O->MaterialLayerKey = Key;
	if (FBoolProperty* Show = FindFProperty<FBoolProperty>(UCesiumRasterOverlay::StaticClass(), TEXT("ShowCreditsOnScreen"))) Show->SetPropertyValue_InContainer(O, false);
	O->RegisterComponent();
	Earth->AddInstanceComponent(O);
	GrassColour = O;
}

void AGlobe::SetImagery(int32 S)
{
	if (!Earth) return;
	if (Imagery) { Imagery->DestroyComponent(); Imagery = nullptr; }
	if (Detail) { Detail->DestroyComponent(); Detail = nullptr; }
	if (SitePhoto) { SitePhoto->DestroyComponent(); SitePhoto = nullptr; }
	AddGrassColour(S == 3 ? TEXT("Overlay2") : TEXT("Overlay1"));
	if (!GrassColour) AddSitePhoto(S == 3 ? TEXT("Overlay2") : TEXT("Overlay1"));   // (a site with its own photo has no grass tiles yet)
	if (S == 3)
	{
		// the land cover: the world (geographic, 2 x 1 root tiles, to level 8) and the North Atlantic over it (its own
		// 4 x 2 root tiles, to level 7 = the world's 12: about 19 m a pixel), both JPEGs counted from the south (Cesium's {y} counts from the south too; the web map servers count from the north, so they get {reverseY})
		const FString D = TEXT("file:///") + FPaths::ConvertRelativePathToFull(LandCover());
		auto Make = [this](const TCHAR* Name, const FString& Url, int32 Max, int32 Rx, int32 Ry, double W, double S2, double E, double N, const TCHAR* Key)
		{
			UCesiumUrlTemplateRasterOverlay* O = NewObject<UCesiumUrlTemplateRasterOverlay>(Earth, Name);
			O->TemplateUrl = Url;
			O->Projection = ECesiumUrlTemplateRasterOverlayProjection::Geographic;
			O->bSpecifyTilingScheme = true;
			O->RootTilesX = Rx; O->RootTilesY = Ry;
			O->RectangleWest = W; O->RectangleSouth = S2; O->RectangleEast = E; O->RectangleNorth = N;
			O->MinimumLevel = 0; O->MaximumLevel = Max;
			O->TileWidth = 256; O->TileHeight = 256;
			O->MaterialLayerKey = Key;
			if (FBoolProperty* Show = FindFProperty<FBoolProperty>(UCesiumRasterOverlay::StaticClass(), TEXT("ShowCreditsOnScreen"))) Show->SetPropertyValue_InContainer(O, false);
			O->RegisterComponent();
			Earth->AddInstanceComponent(O);
			return O;
		};
		Imagery = Make(TEXT("LandCover"), D / TEXT("world/{z}/{x}/{y}.jpg"), 8, 2, 1, -180, -90, 180, 90, TEXT("Overlay0"));
		Detail = Make(TEXT("LandCoverNorthAtlantic"), D / TEXT("region/{z}/{x}/{y}.jpg"), 7, 4, 2, -28.125, 56.25, -5.625, 67.5, TEXT("Overlay1"));
		ShownSource = S;
		return;
	}
	Imagery = NewObject<UCesiumUrlTemplateRasterOverlay>(Earth, FName(*FString::Printf(TEXT("Imagery%d"), S)));
	Imagery->TemplateUrl = Sources[S].Url;
	Imagery->Projection = ECesiumUrlTemplateRasterOverlayProjection::WebMercator;
	Imagery->MaximumLevel = Sources[S].MaxLevel;
	// the credits are in the game's own credit line (no text on top of the map); the switch has no setter, so by name
	if (FBoolProperty* Show = FindFProperty<FBoolProperty>(UCesiumRasterOverlay::StaticClass(), TEXT("ShowCreditsOnScreen"))) Show->SetPropertyValue_InContainer(Imagery, false);
	Imagery->RegisterComponent();
	Earth->AddInstanceComponent(Imagery);
	ShownSource = S;
}

#pragma endregion

#pragma region The airfield ground

AGlobe::AGlobe()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.5f;
}

void AGlobe::Tick(float Dt)
{
	Super::Tick(Dt);
	// (248: the engine's water floats nothing here, and its buoyancy manager went through all of the terrain's thousands of
	//  parts again for every tile that came or went - the longest halts at the jetways. Without it nothing looks for floats)
	if (!bNoBuoyancy && GetWorld()->GetTimeSeconds() >= NextBuoyancy && (NextBuoyancy = GetWorld()->GetTimeSeconds() + 1.0) > 0.0)   // (a look once a second until it is found)
		for (TActorIterator<AActor> It(GetWorld()); It; ++It)
			if (It->GetClass()->GetFName() == TEXT("BuoyancyManager")) { It->Destroy(); bNoBuoyancy = true; ADP_LOG(TEXT("Globe: the engine's buoyancy manager is off, nothing floats here")); break; }
	// (278: terrain tiles more than 100 km across the middle - the far side of the Earth, in view only from hundreds of
	//  kilometres away - cast no shadow: each covers the whole shadow map and fills the engine's marking queue. The land
	//  round you is always drawn from tiles far smaller than that and keeps its shadows)
	if (Earth)
	{
		ADP_PERF_SCOPE("Globe shadows", 1.f);
		int32 Off = 0;
		TInlineComponentArray<UPrimitiveComponent*> Tiles(Earth);
		for (UPrimitiveComponent* C : Tiles)
			if (C && C->IsRegistered() && C->CastShadow && C->Bounds.SphereRadius > 1.e7) { C->SetCastShadow(false); ++Off; }
		if (Off) ADP_LOG(TEXT("Globe: %d of %d terrain tiles too large for a shadow cast none"), Off, Tiles.Num());
	}
	// inside the airfield you stand on its own ground: the (cut away, unseen) terrain lets you through there; outside it,
	// and anywhere else in the world, the terrain is the ground
	if (!Earth || !Airfield.bIsValid) return;
	const APawn* P = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!P) return;
	const FVector L = P->GetActorLocation();
	const bool bInside = Airfield.IsInside(FVector2D(L.X / 100.0, -L.Y / 100.0)) && AAirfield::Shared().InsideM(L.X / 100.0, -L.Y / 100.0) > 0.0;
	const ECollisionResponse R = bInside ? ECR_Ignore : ECR_Block;
	Earth->BodyInstance.SetResponseToChannel(ECC_Pawn, R);
	TArray<UPrimitiveComponent*> Parts; Earth->GetComponents(Parts);
	for (UPrimitiveComponent* C : Parts)
		if (C && C->GetCollisionResponseToChannel(ECC_Pawn) != R) C->SetCollisionResponseToChannel(ECC_Pawn, R);
	if (PawnOnTerrain != int32(!bInside)) { PawnOnTerrain = int32(!bInside); ADP_LOG(TEXT("Globe: you walk on %s"), bInside ? TEXT("the airfield's own ground") : TEXT("the terrain")); }
}

#pragma endregion
