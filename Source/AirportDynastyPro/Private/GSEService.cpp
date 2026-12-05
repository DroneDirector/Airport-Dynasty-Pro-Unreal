// The service vehicles at work (to-do 212; ServiceVehicles.h, docs/Hired-Crew-Plan.md): the cabin cleaning van first. Its
// driver and cleaners - people you have hired - walk to it, get in by their doors and sit, drive to the stand, take their
// things out of the back, go up the jetway's service stair when the last passenger is off, clean, come down with the full
// bags, load them, and drive back to the van's box. Nobody free: the job waits in the queue (UStaffPeople::AskTeam) and the
// flight with it. The other airlines' flights, and yours while you employ fewer than two: the agent, as data, as before.
// There is no cabin inside the aircraft yet (to-do 209): at its door they are out of sight and the rows are worked by time.
#include "GSE.h"
#include "HangarTow.h"
#include "Seats.h"
#include "ServiceVehicles.h"
#include "ApronBus.h"
#include "GSEFuel.h"
#include "GSECater.h"
#include "GSEClean.h"
#include "GSEWater.h"
#include "GSEStairs.h"
#include "GSEDeicer.h"
#include "GSEAmbulift.h"
#include "Airfield.h"
#include "Misc/PackageName.h"
#include "Tugs.h"
#include "StaffPeople.h"
#include "Turnaround.h"
#include "ServiceDrive.h"
#include "Puddles.h"
#include "Sim/ADPSim.h"
#include "JetwayRigs.h"
#include "VehicleRiders.h"
#include "CrewPose.h"
#include "Site.h"
#include "PaxAnimInstance.h"
#include "ADPLog.h"
#include "BabylonModel.h"
#include "Dom/JsonObject.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Unseen.h"
#include "A320Cabin.h"
#include "EngineUtils.h"

namespace
{
	const float SvRowSeconds = 40.f;   // (one person, one row of six: rubbish, belts crossed, tables wiped, the floor)
	const float SvPatience = 2700.f;   // (45 min: stuck - the flight no longer waits for it)
	const FVector SvUp(0, 0, 1);
	FVector SvFace(const FVector& From, const FVector& To) { const FVector D = (To - From).GetSafeNormal2D(); return D.IsNearlyZero() ? FVector(1, 0, 0) : D; }
	// The cleaning kit (Art/CleaningKit/make_cleaningkit.py, stocked by Art/CleaningVan/make_cleaningvan.py's stock()):
	// 0 bag roll, 1 caddy, 2 cordless stick vacuum, 3 full bag, 4 empty bag (open, off the roll), -1 anything else.
	int32 KitKind(const TCHAR* Part)
	{
		const FString P(Part ? Part : TEXT(""));
		return P.Contains(TEXT("BagRoll")) ? 0 : P.Contains(TEXT("Caddy")) ? 1 : P.Contains(TEXT("Vacuum")) ? 2 : P.Contains(TEXT("BagFull")) ? 3 : P.Contains(TEXT("BagEmpty")) ? 4 : -1;
	}
	// (the point of the item held, from its origin, in its group's frame: the vacuum by its wand 45 % down - by the grip,
	// its wand stocked upright, the floor head would hang 1.25 m below the hand, through the ground)
	FVector KitGrip(const TCHAR* Part) { return KitKind(Part) == 2 ? FVector(-7.1f, 0.f, -56.5f) : FVector::ZeroVector; }
	// (the rotation baked into the stocked mesh: Blender rz, ry; y mirrored into Unreal: Rz(-rz) Ry(ry))
	FQuat KitBaked(const TCHAR* Part)
	{
		const int32 K = KitKind(Part); const FString P(Part ? Part : TEXT(""));
		const float Rz = K == 2 || K == 0 ? 180.f : P.EndsWith(TEXT("BagFull_1")) ? 40.f : 0.f, Ry = K == 2 ? 34.6f : 0.f;
		const float C = FMath::Cos(FMath::DegreesToRadians(Ry)), Sn = FMath::Sin(FMath::DegreesToRadians(Ry)), Cz = FMath::Cos(FMath::DegreesToRadians(-Rz)), Sz = FMath::Sin(FMath::DegreesToRadians(-Rz));
		auto Z = [Cz, Sz](const FVector& V) { return FVector(V.X * Cz - V.Y * Sz, V.X * Sz + V.Y * Cz, V.Z); };
		return FQuat(FMatrix(Z(FVector(C, 0.f, -Sn)), Z(FVector(0.f, 1.f, 0.f)), Z(FVector(Sn, 0.f, C)), FVector::ZeroVector));
	}
	// (the group's world rotation that lays the kit's own x (forward) and z (up) along Xw, Zw)
	FQuat KitLay(const TCHAR* Part, const FVector& Xw, const FVector& Zw)
	{
		return FQuat(FMatrix(Xw, FVector::CrossProduct(Zw, Xw), Zw, FVector::ZeroVector)) * KitBaked(Part).Inverse();
	}
	const FServiceSpec& SvSpec(int32 i) { return ADPService::All()[i]; }
	// the empty bag (Stock_BagEmpty_*, 0.14 x 0.50 x 0.66 m held at its rim): folded as it comes off the roll, and its shape
	// filled (60 seats' rubbish) - rounder and lower, near the full bag's 0.42 x 0.42 x 0.56 it is swapped for when tied
	const FVector SvLinerFolded(0.45f, 0.3f, 0.3f), SvLinerFull(1.9f, 0.9f, 0.86f);
	// (person m's empty bag in Ci's hand, or none)
	int32 SvLiner(const AGSE::FTractor& T, int32 m, int32 Ci)
	{
		const FServiceSpec& S = ADPService::All()[T.Svc]; const int32 Ln = S.Liner.IsValidIndex(m) ? S.Liner[m] : INDEX_NONE;
		return T.SvcItems.IsValidIndex(Ln) && Ci != INDEX_NONE && T.SvcItems[Ln].Ci == Ci ? Ln : INDEX_NONE;
	}
	const FServiceDoor& SvDoor(const FServiceSpec& S, int32 d) { return d < S.Doors.Num() ? S.Doors[d] : S.Cab[d - S.Doors.Num()].Door; }   // (its doors, then the Cab seats' own)
	bool SvIs(int32 i, const TCHAR* Task) { return FCString::Strcmp(SvSpec(i).Task, Task) == 0; }
}

const TArray<FServiceSpec>& ADPService::All()
{
	static TArray<FServiceSpec> L;
	if (!L.Num())
	{
		FServiceSpec S;
		S.Task = TEXT("clean"); S.Model = TEXT("CleaningVan"); S.Points = TEXT("cleaningvan"); S.Label = TEXT("cleaning van"); S.Role = TEXT("cleaning"); S.Team = EStaffTask::Cleaning; S.MaxPeople = 4;
		S.HomeX = -259.6f; S.HomeY = 91.f;
		// left of the aircraft behind the wing, ahead of the tailplane (the belt loader's mirror): in from the tail, never along a stand line
		S.Lat = 11.4f; S.Aft = 25.5f; S.TurnR = 620.f; S.MaxSteer = 36.f; S.DoorDeg = 68.f; S.bJetway = true;
		S.Doors = {{TEXT("SlideDoor"), TEXT("PIV_SlideDoor"), TEXT("IK_Handle_SlideDoor_Out"), TEXT("IK_Stand_SlideDoor"), 0.f, true},
			{TEXT("RearDoorR"), TEXT("PIV_RearDoorR"), TEXT("IK_Handle_RearDoorR_Out"), TEXT("IK_Stand_RearDoorR"), -100.f, false},
			{TEXT("RearDoorL"), TEXT("PIV_RearDoorL"), TEXT("IK_Handle_RearDoorL_Edge"), TEXT("IK_Stand_RearDoorL"), 100.f, false}};
		const FVector Shelf(-328.f, -42.f, 0.f), In(-165.f, 5.f, 58.5f), Cage(-215.f, 10.f, 58.5f);
		S.Items = {{TEXT("Stock_BagRoll_0"), true, false, Shelf}, {TEXT("Stock_Caddy_0"), true, false, Shelf}, {TEXT("Stock_Vacuum_0"), true, true, In}, {TEXT("Stock_BagRoll_1"), true, false, Shelf},
			{TEXT("Stock_BagFull_0"), false, true, Cage}, {TEXT("Stock_BagFull_1"), false, true, Cage}, {TEXT("Stock_BagEmpty_0"), false, false, Shelf}, {TEXT("Stock_BagEmpty_1"), false, false, Shelf}};
		S.Take = {0, 1, 2, 3}; S.Bring = {4, -1, -1, 5}; S.Liner = {6, -1, -1, 7};
		S.Seats = {TEXT("IK_Seat_SeatRow2"), TEXT("IK_Seat_SeatRow1"), TEXT("IK_Seat_SeatRow0")};   // (the farthest from the door first)
		S.NameL = TEXT("IK_Name_L"); S.NameR = TEXT("IK_Name_R"); S.NameRear = TEXT("IK_Name_Rear");
		S.Cab = {{TEXT("IK_Seat_SeatPassenger"), {TEXT("DoorPassenger"), TEXT("PIV_DoorPassenger"), TEXT("IK_Handle_DoorPassenger_Out"), TEXT("IK_Stand_DoorPassenger"), -68.f, false}}};
		S.Wipers = {{TEXT("WiperL"), TEXT("PIV_Wiper_L"), FVector(210.6f, -4.f, 143.3f), FVector(176.3f, -50.f, 178.f)}, {TEXT("WiperR"), TEXT("PIV_Wiper_R"), FVector(204.2f, 68.f, 143.3f), FVector(178.2f, 22.f, 178.f)}};
		S.LiveryBody = TEXT("CV_Livery_Body_Paint"); S.LiveryMain = TEXT("CV_Livery_Main_Paint");
		L.Add(S);
		{
			// the refueller: under the right wing's outer part facing the terminal, its platform below the coupling; the way
			// in and out beside the wingtip and under the wing (3.18 m under 3.7 m), clear of the cones, the engine, the belt
			// loader and the baggage train by 1.1 m and more (swept with its mirrors)
			FServiceSpec F;
			F.Task = TEXT("fuel"); F.Model = TEXT("Refueller"); F.Points = TEXT("refueller"); F.Label = TEXT("refueller"); F.Role = TEXT("fuel"); F.Team = EStaffTask::Fuel; F.MaxPeople = 1; F.bFuel = true;
			F.HomeX = -260.2f; F.HomeY = 146.f; F.HomeRoad = 25.f;   // (backed round the corner of the road to the tower, y 171)
			F.Lat = -11.08f; F.Aft = 7.45f; F.InLat = -19.5f; F.InAft = 26.7f; F.InR = 900.f;
			F.HalfL = 510.f; F.HalfW = 123.f; F.TurnR = 660.f; F.MaxSteer = 38.f; F.DoorDeg = 68.f; F.PlayerSpeed = 830.f;
			F.Doors = {{TEXT("PanelDoorL"), TEXT("PIV_PanelDoorL"), TEXT("IK_Handle_PanelDoorL_Out"), TEXT("IK_Stand_PanelDoorL"), -110.f, false},
				{TEXT("PanelDoorR"), TEXT("PIV_PanelDoorR"), TEXT("IK_Handle_PanelDoorR_Out"), TEXT("IK_Stand_PanelDoorR"), 110.f, false}};
			F.Cab = {{TEXT("IK_Seat_SeatPassenger"), {TEXT("DoorPassenger"), TEXT("PIV_DoorPassenger"), TEXT("IK_Handle_DoorPassenger_Out"), TEXT("IK_Stand_DoorPassenger"), -68.f, false}}};
			F.Wipers = {{TEXT("WiperL"), TEXT("PIV_Wiper_L"), FVector(500.5f, -9.f, 186.4f), FVector(487.f, -60.f, 258.f)}, {TEXT("WiperR"), TEXT("PIV_Wiper_R"), FVector(496.8f, 94.f, 186.4f), FVector(489.f, 43.f, 258.f)}};
			F.NameL = TEXT("IK_Name_L"); F.NameR = TEXT("IK_Name_R"); F.NameRear = TEXT("IK_Name_Rear"); F.NameSize = 24.f;
			L.Add(F);
		}
		{
			// the catering high-loader: square on to the front right service door, then the rear one; down the middle between
			// the two wingtips (2.2 m from each with its mirrors), never under a wing; its crew of two in the cab
			FServiceSpec C;
			C.Task = TEXT("cat1"); C.Model = TEXT("CateringTruck"); C.Points = TEXT("cateringtruck"); C.Label = TEXT("catering truck"); C.Role = TEXT("catering"); C.Team = EStaffTask::Catering; C.MaxPeople = 2; C.bCater = true;
			C.HomeX = -253.5f; C.HomeY = 146.f; C.HomeRoad = 25.f;   // (beside the refueller, its own arc of the same way home)
			C.Lat = -7.34f; C.Aft = -0.3f; C.InLat = -20.43f; C.InAft = 6.3f; C.InR = 660.f;
			C.HalfL = 456.f; C.HalfW = 123.f; C.TurnR = 660.f; C.MaxSteer = 38.f; C.DoorDeg = 68.f;
			C.Doors = {{TEXT("DoorPassenger"), TEXT("PIV_DoorPassenger"), TEXT("IK_Handle_DoorPassenger_Out"), TEXT("IK_Stand_DoorPassenger"), -68.f, false},
				{TEXT("BoxDoorL"), TEXT("PIV_BoxDoorL"), TEXT("IK_Handle_BoxDoorL_Out"), TEXT("IK_Stand_BoxDoorL"), 100.f, false}};
			C.Seats = {TEXT("IK_Seat_SeatPassenger")};
			C.Wipers = {{TEXT("WiperL"), TEXT("PIV_Wiper_L"), FVector(446.8f, -9.f, 186.4f), FVector(433.3f, -60.f, 258.f)}, {TEXT("WiperR"), TEXT("PIV_Wiper_R"), FVector(443.1f, 94.f, 186.4f), FVector(435.3f, 43.f, 258.f)}};
			C.NameL = TEXT("IK_Name_L"); C.NameR = TEXT("IK_Name_R"); C.NameRear = TEXT("IK_Name_Rear"); C.NameSize = 30.f; C.NameRearSize = 10.f;
			C.LiveryBody = TEXT("CT_Livery_Body_Paint"); C.LiveryMain = TEXT("CT_Livery_Main_Paint");
			L.Add(C);
		}
		for (int32 k = 1; k <= 2; ++k)
		{
			// the potable water truck and the toilet truck: backed under the tail to the two panels (GSEWater.cpp), one at a time;
			// the water truck's box on the west side, the toilet truck's at the east end
			FServiceSpec W; const bool bT = k == 2;
			W.Wet = uint8(k); W.Task = bT ? TEXT("toilet") : TEXT("water"); W.Model = bT ? TEXT("ToiletTruck") : TEXT("WaterTruck"); W.Points = bT ? TEXT("toilettruck") : TEXT("watertruck"); W.Label = bT ? TEXT("toilet truck") : TEXT("water truck"); W.Role = TEXT("water"); W.Team = bT ? EStaffTask::Toilet : EStaffTask::Water; W.MaxPeople = 1;
			W.HomeX = bT ? 554.6f : -256.4f; W.HomeY = bT ? 110.f : 117.f;
			W.Lat = bT ? -0.85f : 0.6f; W.Aft = bT ? 28.32f : 28.6f;
			W.HalfL = 291.f; W.HalfW = 101.f; W.TurnR = 480.f; W.MaxSteer = 38.f; W.DoorDeg = 68.f;
			W.Doors = {{TEXT("DoorPassenger"), TEXT("PIV_DoorPassenger"), TEXT("IK_Handle_DoorPassenger_Out"), TEXT("IK_Stand_DoorPassenger"), -68.f, false}};
			if (!bT) W.Doors.Add({TEXT("PanelDoorL"), TEXT("PIV_PanelDoorL"), TEXT("IK_Handle_PanelDoorL"), TEXT("IK_Stand_PanelDoorL"), 110.f, false});   // (its fill point)
			W.Seats = {TEXT("IK_Seat_SeatPassenger")};
			W.Wipers = {{TEXT("WiperL"), TEXT("PIV_Wiper_L"), FVector(279.6f, -4.f, 152.4f), FVector(255.5f, -41.f, 203.f)}, {TEXT("WiperR"), TEXT("PIV_Wiper_R"), FVector(273.8f, 76.f, 152.4f), FVector(261.f, 39.f, 203.f)}};
			W.NameL = TEXT("IK_Name_L"); W.NameR = TEXT("IK_Name_R"); W.NameRear = bT ? TEXT("IK_Name_Rear") : TEXT("IK_NamePanel_Rear"); W.NameSize = 13.f; W.NameRearSize = 8.f;
			W.LiveryBody = bT ? TEXT("TT_Livery_Body_Paint") : TEXT("WT_Livery_Body_Paint"); W.LiveryMain = bT ? TEXT("TT_Livery_Main_Paint") : TEXT("WT_Livery_Main_Paint");
			L.Add(W);
		}
		for (int32 k = 0; k < 2; ++k)
		{
			// (open, and the same with a roof over them - that one only when its model is there)
			if (k == 1 && !FPackageName::DoesPackageExist(TEXT("/Game/Babylon/PassengerStairsRoof/passengerstairsroof/StaticMeshes/StairUp"))) continue;
			// the passenger stairs: square on to the front left door, down the lane beside the left wingtip; only where no jetway
			// is. A second one (the rear door too) is another line of this with its own box
			FServiceSpec P;
			P.bStairs = true; P.Task = TEXT("stairs"); P.bRoof = k == 1; P.Model = P.bRoof ? TEXT("PassengerStairsRoof") : TEXT("PassengerStairs"); P.Points = TEXT("passengerstairs"); P.Label = P.bRoof ? TEXT("roofed passenger stairs") : TEXT("passenger stairs"); P.Role = TEXT("ground"); P.Team = EStaffTask::Stairs; P.MaxPeople = 2;
			P.HomeX = P.bRoof ? 551.f : 557.9f; P.HomeY = 140.f;   // (both at the east end, the toilet truck's way out between them)
			P.Lat = 6.19f; P.Aft = -0.3f; P.InLat = 20.43f; P.InAft = 6.3f; P.InR = 460.f;
			P.HalfL = 299.f; P.HalfW = 101.f; P.TurnR = 450.f; P.MaxSteer = 35.f; P.DoorDeg = 68.f; P.PlayerSpeed = 700.f;
			P.Doors = {{TEXT("DoorPassenger"), TEXT("PIV_DoorPassenger"), TEXT("IK_Handle_DoorPassenger_Out"), TEXT("IK_Stand_DoorPassenger"), -68.f, false}};
			P.Seats = {TEXT("IK_Seat_SeatPassenger")};
			P.Wipers = {{TEXT("WiperL"), TEXT("PIV_Wiper_L"), FVector(273.5f, -6.f, 115.7f), FVector(262.5f, -74.f, 177.f)}, {TEXT("WiperR"), TEXT("PIV_Wiper_R"), FVector(271.7f, 75.f, 115.7f), FVector(263.5f, 7.f, 177.f)}};
			P.NameL = TEXT("IK_Name_L"); P.NameR = TEXT("IK_Name_R"); P.NameSize = 13.f; P.LiveryBody = TEXT("PS_Livery_Body_Paint"); P.LiveryMain = TEXT("PS_Livery_Main_Paint");
			L.Add(P);
		}
		{
			// the de-icing truck: its own lanes round the aircraft (GSEDeicer.cpp); backed into its box at the east end from the north
			FServiceSpec D;
			D.bDeicer = true; D.Task = TEXT("deice"); D.Model = TEXT("Deicer"); D.Points = TEXT("deicer"); D.Label = TEXT("de-icing truck"); D.Role = TEXT("deice"); D.Team = EStaffTask::Deice; D.MaxPeople = 2;
			D.HomeX = 561.5f; D.HomeY = 101.5f; D.Lat = 20.43f; D.Aft = 20.f; D.Far = 42.f;
			D.HalfL = 503.f; D.HalfW = 121.f; D.TurnR = 680.f; D.MaxSteer = 38.f; D.DoorDeg = 68.f; D.PlayerSpeed = 830.f;
			D.Doors = {{TEXT("DoorPassenger"), TEXT("PIV_DoorPassenger"), TEXT("IK_Handle_DoorPassenger_Out"), TEXT("IK_Stand_DoorPassenger"), -68.f, false}};
			D.Seats = {TEXT("IK_Seat_SeatPassenger")};
			D.Cab = {{TEXT("IK_Seat_CabinSeat"), {TEXT("CabinDoor"), TEXT("PIV_CabinDoor"), TEXT("IK_Handle_CabinDoor_Out"), TEXT("IK_Stand_DeckSteps"), 0.f, true}}};   // (the spray cabin: its door moves with it)
			D.Wipers = {{TEXT("WiperL"), TEXT("PIV_Wiper_L"), FVector(491.1f, -9.f, 177.7f), FVector(477.6f, -60.f, 249.3f)}, {TEXT("WiperR"), TEXT("PIV_Wiper_R"), FVector(489.4f, 90.f, 177.7f), FVector(481.6f, 39.f, 249.3f)}};
			D.NameL = TEXT("IK_Name_L"); D.NameR = TEXT("IK_Name_R"); D.NameSize = 22.f; D.LiveryBody = TEXT("DI_Livery_Body_Paint"); D.LiveryMain = TEXT("DI_Livery_Main_Paint");
			L.Add(D);
		}
		{
			// the ambulift: down the caterers' lane to R1 (GSEAmbuliftWork.cpp), backed into its box at the east end from the north
			FServiceSpec D;
			D.bAmbu = true; D.Task = TEXT("ambulift"); D.Model = TEXT("Ambulift"); D.Points = TEXT("ambulift"); D.Label = TEXT("ambulift"); D.Role = TEXT("ground"); D.Team = EStaffTask::Ambulift; D.MaxPeople = 2;
			D.HomeX = 550.6f; D.HomeY = 92.f; D.Lat = -20.43f; D.InLat = -20.43f; D.Aft = 14.f; D.InAft = 30.f; D.Far = 42.f; D.InR = 620.f;
			D.HalfL = 504.f; D.HalfW = 121.f; D.TurnR = 620.f; D.MaxSteer = 38.f; D.DoorDeg = 68.f; D.PlayerSpeed = 830.f;
			D.Doors = {{TEXT("DoorPassenger"), TEXT("PIV_DoorPassenger"), TEXT("IK_Handle_DoorPassenger_Out"), TEXT("IK_Stand_DoorPassenger"), -68.f, false}};
			D.Seats = {TEXT("IK_Seat_SeatPassenger")};
			D.NameL = TEXT("IK_Name_L"); D.NameR = TEXT("IK_Name_R"); D.NameRear = TEXT("IK_Name_Rear"); D.NameSize = 20.f; D.NameRearSize = 8.f; D.LiveryBody = TEXT("AL_Livery_Body_Paint"); D.LiveryMain = TEXT("AL_Livery_Main_Paint");
			L.Add(D);
		}
		{
			// the electric apron buses (to-do 277; GSEBus.cpp, AApronBuses): one line for all; no turn-round task asks for them
			// yet. 14 m long, wheelbase 7.10 m: the rear axle's turning circle 10.8 m at 33 degrees; 30 km/h
			FServiceSpec B;
			B.bBus = true; B.Task = TEXT("apronbus"); B.Model = TEXT("ApronBus"); B.Points = TEXT("apronbus"); B.Label = TEXT("apron bus"); B.Role = TEXT("bus"); B.Team = EStaffTask::ApronBus; B.MaxPeople = 1;
			B.HalfL = 699.f; B.HalfW = 151.f; B.TurnR = 1080.f; B.MaxSteer = 30.f; B.DoorDeg = 85.f; B.PlayerSpeed = 833.f;
			B.Wipers = {{TEXT("WiperArm_L"), TEXT("PIV_Wiper_L"), FVector(695.f, 10.f, 118.5f), FVector(691.f, -55.f, 181.f)}, {TEXT("WiperArm_R"), TEXT("PIV_Wiper_R"), FVector(695.f, -10.f, 123.5f), FVector(691.f, 55.f, 186.f)}};
			L.Add(B);
		}
		{
			// the taxi bus (to-do 239; the cleaning van's body, Art/TaxiBus): no turn-round task asks for it, it waits at the
			// landside kerb - in the kerbside parking lane of the forecourt (lane -25.0 .. -21.5 m, the kerb at -21.5), 12 m
			// west of the arrivals hall's east doors (x -39 .. -34), clear of the zebra crossings (x 48 .. 101), facing west
			// with the traffic so its sliding door opens to the pavement. Yours: drive, ride beside the driver or in the back
			// (the sliding door), its doors, lights, horn (TaxiBus.cpp). Its points: Data/taxibus-riders.json (without it the
			// line is skipped with a warning).
			FServiceSpec X;
			X.Task = TEXT("taxi"); X.Model = TEXT("TaxiBus"); X.Points = TEXT("taxibus"); X.Label = TEXT("taxi bus"); X.Role = TEXT("taxi"); X.Team = EStaffTask::Taxi; X.MaxPeople = 1;   // (its hired driver: role taxi, duty TaxiDriver)
			X.HomeX = -48.f; X.HomeY = -23.f; X.HomeHx = -1.f; X.HomeHy = 0.f;
			X.HalfL = 300.f; X.HalfW = 103.f; X.TurnR = 620.f; X.MaxSteer = 36.f; X.DoorDeg = 68.f; X.PlayerSpeed = 830.f;
			X.Doors = {{TEXT("SlideDoor"), TEXT("PIV_SlideDoor"), TEXT("IK_Handle_SlideDoor_Out"), TEXT("IK_Stand_SlideDoor"), 0.f, true},
				{TEXT("RearDoorR"), TEXT("PIV_RearDoorR"), TEXT("IK_Handle_RearDoorR_Out"), TEXT("IK_Stand_RearDoorR"), -100.f, false},
				{TEXT("RearDoorL"), TEXT("PIV_RearDoorL"), TEXT("IK_Handle_RearDoorL_Edge"), TEXT("IK_Stand_RearDoorL"), 100.f, false}};
			// (the passengers' seats behind the sliding door, the farthest from it first; through it with the sitting IK)
			X.Seats = {TEXT("IK_Seat_SeatR3C"), TEXT("IK_Seat_SeatR3B"), TEXT("IK_Seat_SeatR3A"), TEXT("IK_Seat_SeatR2B"), TEXT("IK_Seat_SeatR2A"), TEXT("IK_Seat_SeatR1B"), TEXT("IK_Seat_SeatR1A")};
			X.Cab = {{TEXT("IK_Seat_SeatPassenger"), {TEXT("DoorPassenger"), TEXT("PIV_DoorPassenger"), TEXT("IK_Handle_DoorPassenger_Out"), TEXT("IK_Stand_DoorPassenger"), -68.f, false}}};
			X.Wipers = {{TEXT("WiperL"), TEXT("PIV_Wiper_L"), FVector(210.6f, -4.f, 143.3f), FVector(176.3f, -50.f, 178.f)}, {TEXT("WiperR"), TEXT("PIV_Wiper_R"), FVector(204.2f, 68.f, 143.3f), FVector(178.2f, 22.f, 178.f)}};   // (the van's: the same pivots)
			L.Add(X);
		}
		{
			// the maintenance van (Art/MaintenanceVan, a copy of the cleaning van with MAINTENANCE on its sides and rear
			// door): no turn-round task asks for it yet (the hangar brake rider will drive it). It waits on the hangar apron's
			// north edge between hangars 1 and 2 (plan -355, 1225; door line y 1231), clear of both doors, facing east.
			// Crew and player use it through the same functions as the cleaning van (drive, ride, its doors and lamps).
			FServiceSpec Mv;
			Mv.Task = TEXT("maint"); Mv.Model = TEXT("MaintenanceVan"); Mv.Points = TEXT("maintenancevan"); Mv.Label = TEXT("maintenance van"); Mv.Role = TEXT("mech"); Mv.Team = EStaffTask::Maint; Mv.MaxPeople = 1; Mv.bMaint = true;   // (a hired mechanic, to-do 311)
			Mv.Lat = -19.5f; Mv.Aft = 8.f;   // (the brake rider's: on the right, 1.5 m beyond the wingtip - outside the tow's way)
			Mv.HomeX = -355.f; Mv.HomeY = 1225.f; Mv.HomeHx = 1.f; Mv.HomeHy = 0.f;
			{   // (from the data: midway between the first two hangars, 6 m out from their door line - wherever the hangar apron lies)
				const TArray<FAirfieldData::FHangarSite>& Hs = AAirfield::Shared().Hangars;
				if (Hs.Num() >= 2) { Mv.HomeX = (Hs[0].X + Hs[1].X) * 0.5f; Mv.HomeY = Hs[0].Y - 6.f; }
			}
			Mv.HalfL = 300.f; Mv.HalfW = 103.f; Mv.TurnR = 620.f; Mv.MaxSteer = 36.f; Mv.DoorDeg = 68.f; Mv.PlayerSpeed = 830.f;
			Mv.Doors = {{TEXT("SlideDoor"), TEXT("PIV_SlideDoor"), TEXT("IK_Handle_SlideDoor_Out"), TEXT("IK_Stand_SlideDoor"), 0.f, true},
				{TEXT("RearDoorR"), TEXT("PIV_RearDoorR"), TEXT("IK_Handle_RearDoorR_Out"), TEXT("IK_Stand_RearDoorR"), -100.f, false},
				{TEXT("RearDoorL"), TEXT("PIV_RearDoorL"), TEXT("IK_Handle_RearDoorL_Edge"), TEXT("IK_Stand_RearDoorL"), 100.f, false}};
			Mv.Seats = {TEXT("IK_Seat_SeatRow2"), TEXT("IK_Seat_SeatRow1"), TEXT("IK_Seat_SeatRow0")};   // (the farthest from the door first)
			Mv.NameL = TEXT("IK_Name_L"); Mv.NameR = TEXT("IK_Name_R"); Mv.NameRear = TEXT("IK_Name_Rear");
			Mv.Cab = {{TEXT("IK_Seat_SeatPassenger"), {TEXT("DoorPassenger"), TEXT("PIV_DoorPassenger"), TEXT("IK_Handle_DoorPassenger_Out"), TEXT("IK_Stand_DoorPassenger"), -68.f, false}}};
			Mv.Wipers = {{TEXT("WiperL"), TEXT("PIV_Wiper_L"), FVector(210.6f, -4.f, 143.3f), FVector(176.3f, -50.f, 178.f)}, {TEXT("WiperR"), TEXT("PIV_Wiper_R"), FVector(204.2f, 68.f, 143.3f), FVector(178.2f, 22.f, 178.f)}};
			Mv.LiveryBody = TEXT("MV_Livery_Body_Paint"); Mv.LiveryMain = TEXT("MV_Livery_Main_Paint");
			L.Add(Mv);
		}
	}
	return L;
}

// ------------------------------------------------------------------ the vehicle

const TCHAR* AGSE::SvcModel(int32 Svc) { return SvSpec(Svc).Model; }
FVector AGSE::SvcP(const FTractor& T, const TCHAR* Name) const { const FVector* V = T.Pt.Find(Name); return V ? *V : FVector::ZeroVector; }

/** One vehicle of line i of the table into its place (n: the bus's row; Sp: a bought one, on its place at the vehicle area). */
bool AGSE::SvcSpawn(int32 i, int32 n, const FSpareAt* Sp)
{
	const FServiceSpec& S = SvSpec(i);
	FVehicleSpec V; if (!V.Load(S.Points)) return false;
	AApronBuses* Bs = S.bBus ? AApronBuses::Get(GetWorld()) : nullptr; if (S.bBus && !Bs) return false;
	FTractor T; T.Svc = i; T.Pt = V.P; T.Name = S.Label;
	float Yw = 0.f; T.Home = T.At = PlanPose(S.HomeX, S.HomeY, S.HomeHx, S.HomeHy, Yw);
	if (Bs && !Sp) { const AApronBuses::FBus& Bx = Bs->All()[n]; const float H = FMath::DegreesToRadians(Bx.Heading); T.Name = Bx.Name; T.Home = T.At = PlanPose(Bx.X, Bx.Y, FMath::Cos(H), FMath::Sin(H), Yw); }
	if (Sp) { const float H = FMath::DegreesToRadians(Sp->Heading); T.bSpare = true; T.SpareId = Sp->Id; T.Owner = Sp->Owner; T.Name = Sp->Name; T.Home = T.At = PlanPose(Sp->X, Sp->Y, FMath::Cos(H), FMath::Sin(H), Yw); }
	T.HomeYaw = T.Yaw = Yw;
	static const TCHAR* W[] = {TEXT("FL"), TEXT("FR"), TEXT("RL"), TEXT("RR")};
	for (int32 w = 0; w < 4; ++w) T.KWheel[w] = V.At(*(FString(TEXT("PIV_Wheel_")) + W[w]));
	for (int32 w = 0; w < 2; ++w) T.KKing[w] = V.At(*(FString(TEXT("PIV_Steer_")) + W[w]));
	T.KHinge = V.At(TEXT("PIV_DoorDriver")); T.KWheelC = V.At(TEXT("PIV_SteeringWheel")); T.KStand = V.At(TEXT("IK_Stand_DoorDriver")); T.KHandle = V.At(TEXT("IK_Handle_DoorDriver_Out"));
	T.KStep = V.At(TEXT("IK_Step_DoorDriver")); T.KGrabOut = V.At(TEXT("IK_Grab_L")); T.KGrabIn = T.KGrabOut + FVector(8.f, 4.f, -12.f); T.KSeat = V.At(TEXT("IK_Seat_SeatDriver"));
	T.KBrake = V.At(TEXT("IK_Foot_Rest")); T.KAccel = V.At(TEXT("IK_Foot_Accel")); T.KHandL = V.At(TEXT("IK_Hand_Wheel_L")); T.KHandR = V.At(TEXT("IK_Hand_Wheel_R"));
	T.KRadF = float(T.KWheel[0].Z); T.KRadR = float(T.KWheel[2].Z); T.KWB = float(T.KWheel[0].X - T.KWheel[2].X); T.KTrack = float(FMath::Abs(T.KWheel[0].Y) * 2.0); T.KFloor = S.Wet ? 82.f : float(V.At(TEXT("IK_Aisle_Row0")).Z);
	if (S.bStairs || S.bAmbu) T.Pt.Remove(TEXT("IK_Step_DoorDriver_Low"));   // (one low step, not a truck's two)
	T.KHalfL = S.HalfL; T.KHalfW = S.HalfW; T.KCentreX = 0.f; T.KTurnR = S.TurnR; T.KMaxSteer = S.MaxSteer; T.KDoorDeg = S.DoorDeg;
	T.SndStart = TEXT(""); T.SndLoop = TEXT("BLDriveLoop"); T.SndStop = TEXT(""); T.SndDoorOpen = TEXT("BLDoorOpen"); T.SndDoorClose = TEXT("BLDoorClose"); T.SndBeep = TEXT("BLReverseBeep"); T.SndHorn = TEXT("BLHorn");   // (the diesel horn, as its motor and doors: no horn of its own kind yet)
	if (Bs) { T.KWheelAx = FVector(-0.5145f, 0.f, 0.8575f); T.SndStart = TEXT("ABReady"); T.SndLoop = TEXT("ABDriveLoop"); T.SndStop = TEXT("ABShutdown"); T.SndDoorOpen = TEXT("ABDoorOpen"); T.SndDoorClose = TEXT("ABDoorClose"); T.SndBeep = TEXT("ABReverseBeep"); T.SndHorn = TEXT("ABHorn"); }
	if (!SpawnTractor(T)) return false;
	if (Bs) Bs->Adopt(n, T.M.Get());
	Tractors.Add(T); SvcLivery(Tractors.Last());
	if (S.bStairs) { ADP_LOG(TEXT("GSE: %s in its box at plan (%.0f, %.0f)"), *T.Name, T.Home.X / 100.f, -T.Home.Y / 100.f); return true; }   // (solid by its own boxes: you can walk up them)
	// (solid for you on foot - its parts have no collision of their own)
	UBoxComponent* B = NewObject<UBoxComponent>(T.M.Get()); B->SetupAttachment(T.M->GetRootComponent()); B->SetRelativeLocation(FVector(0.f, 0.f, S.bFuel || S.bBus ? 165.f : S.bCater ? 190.f : 135.f)); B->SetBoxExtent(FVector(T.KHalfL - 4.f, T.KHalfW - 4.f, S.bBus ? 146.f : S.bFuel ? 135.f : S.bCater ? 160.f : 105.f));
	B->SetCollisionEnabled(ECollisionEnabled::QueryOnly); B->SetCollisionObjectType(ECC_WorldDynamic); B->SetCollisionResponseToAllChannels(ECR_Ignore); B->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block); B->SetCanEverAffectNavigation(false); B->RegisterComponent(); T.M->AddInstanceComponent(B);
	ADP_LOG(TEXT("GSE: %s in its box at plan (%.0f, %.0f)"), *T.Name, T.Home.X / 100.f, -T.Home.Y / 100.f);
	return true;
}

void AGSE::SvcSetup()
{
	for (int32 i = 0; i < ADPService::All().Num(); ++i)
	{
		const FServiceSpec& S = SvSpec(i);
		// (the apron buses: one a row of their own table; every other line is one vehicle)
		AApronBuses* Bs = S.bBus ? AApronBuses::Get(GetWorld()) : nullptr; if (S.bBus && !Bs) continue;
		if (Bs) Bs->Load();
		if (S.bMaint)
		{
			// (to-do 311: three maintenance vans for the tow's crew, each in its own place on the hangar apron - between the
			// hangars, nose east, about 13 m apart and 12 m off the lane along their doors)
			static const FVector2f Vp[] = {{-385.f, 1225.f}, {-350.f, 1225.f}, {-205.f, 1225.f}};
			for (int32 n = 0; n < 3; ++n)
			{
				FSpareAt At; At.Id = FString::Printf(TEXT("maint-%d"), n + 1); At.Name = FString::Printf(TEXT("maintenance van %d"), n + 1); At.X = Vp[n].X; At.Y = Vp[n].Y; At.Heading = 0.f;
				if (SvcSpawn(i, n, &At)) { FTractor& T = Tractors.Last(); T.bSpare = false; T.SpareId.Reset(); T.Owner.Reset(); }   // (the airport's own from the start: never a bought one)
			}
			continue;
		}
		for (int32 n = 0; n < (Bs ? Bs->All().Num() : 1); ++n)
			SvcSpawn(i, n, nullptr);
	}
	HallStairsSetup();   // (the hangar halls' own passenger stairs, GSEHangarStair.cpp)
}

void AGSE::SvcDress(FTractor& T)
{
	const FServiceSpec& S = SvSpec(T.Svc); ABabylonModel* M = T.M.Get(); if (!M) return;
	for (const FServiceDoor& D : S.Doors) { FTractor::FSvcDoor X; X.Piv = SvcP(T, D.Pivot); X.G = M->BindGroup({FString(D.Prefix)}, true, FTransform(X.Piv)); T.SvcDoors.Add(X); }
	for (const FServiceCab& C : S.Cab) { FTractor::FSvcDoor X; X.Piv = SvcP(T, C.Door.Pivot); X.G = M->BindGroup({FString(C.Door.Prefix)}, true, FTransform(X.Piv)); T.SvcDoors.Add(X); }
	T.GPedal[0] = M->BindGroup({TEXT("Pedal_Accel")}, true, FTransform(SvcP(T, TEXT("PIV_Pedal_Accel")))); T.GPedal[1] = M->BindGroup({TEXT("Pedal_Brake")}, true, FTransform(SvcP(T, TEXT("PIV_Pedal_Brake"))));
	for (const FServiceWiper& W : S.Wipers) T.GWiper.Add(M->BindGroup({FString(W.Prefix), FString(W.Prefix).Replace(TEXT("WiperArm_"), TEXT("WiperBlade_"))}, true, FTransform(SvcP(T, W.Pivot))));
	for (const FServiceItem& I : S.Items) { FTractor::FSvcItem X; X.Piv = SvcP(T, I.Part); X.bShow = I.bAtHome; X.G = M->BindGroup({FString(I.Part)}, true, FTransform(X.Piv)); T.SvcItems.Add(X); }
	CabDress(T);
	if (S.bBus) BusDress(T);
	if (SvIs(T.Svc, TEXT("clean"))) CleanDress(T);
	if (S.bFuel) FuelDress(T);
	if (S.bCater) CaterDress(T);
	if (S.Wet) WetDress(T);
	if (S.bStairs) StairsDress(T);
	if (S.bDeicer) DeicerDress(T);
	if (S.bAmbu) AmbuDress(T);
	// the airport's name, at run time
	FString Name; if (!ADPSite::AirportBlock()->TryGetStringField(TEXT("name"), Name) || Name.IsEmpty()) return;
	auto Text = [&](const TCHAR* At, float Yaw, float Size)
	{
		if (!At || !T.Pt.Contains(At)) return;
		UTextRenderComponent* X = NewObject<UTextRenderComponent>(M);
		X->SetupAttachment(M->GetRootComponent()); X->SetText(FText::FromString((Name.EndsWith(TEXT("Airport")) ? Name.LeftChop(7).TrimEnd() : Name).ToUpper() + TEXT(" AIRPORT")));
		X->SetHorizontalAlignment(EHTA_Center); X->SetVerticalAlignment(EVRTA_TextCenter);
		X->SetWorldSize(FMath::Min(Size, Size * 15.f / float(Name.Len() + 8))); X->SetTextRenderColor(FColor(16, 30, 64));   // (a long name smaller: it stays on its panel)
		X->SetRelativeLocationAndRotation(SvcP(T, At) + FRotator(0.f, Yaw, 0.f).Vector() * 1.2f, FRotator(0.f, Yaw, 0.f));
		X->SetCollisionEnabled(ECollisionEnabled::NoCollision); X->RegisterComponent(); M->AddInstanceComponent(X);
		if ((S.bCater || S.bAmbu) && (At == S.NameL || At == S.NameR)) X->ComponentTags.Add(TEXT("SvcBody"));   // (it rides with the body)
		if (At == S.NameRear) X->ComponentTags.Add(TEXT("SvcRear"));
		if (S.bStairs && FCString::Strstr(At, TEXT("_Plat_"))) X->ComponentTags.Add(TEXT("SvcUp"));   // (they ride with the platform)
	};
	if (S.bStairs) { Text(TEXT("IK_Name_Plat_L"), -90.f, 10.f); Text(TEXT("IK_Name_Plat_R"), 90.f, 10.f); Text(TEXT("IK_Name_Front"), 0.f, 8.f); }
	Text(S.NameL, -90.f, S.NameSize); Text(S.NameR, 90.f, S.NameSize); Text(S.NameRear, 180.f, S.NameRearSize);
}

void AGSE::SvcLivery(FTractor& T)
{
	// your airline's colours (FADPAirline LiveryBody / LiveryMain, "#rrggbb"; empty: the model's own) on its livery paint
	const UADPSim* Sim = UADPSim::Get(this); const FServiceSpec& S = SvSpec(T.Svc); FString B, Mn; if (S.bBus) return;   // (AApronBuses paints its own)
	if (Sim) for (const FADPAirline& A : Sim->World.Airlines) if (A.bPlayer) { B = A.LiveryBody; Mn = A.LiveryMain; }
	const FString Want = B + TEXT("|") + Mn; ABabylonModel* M = T.M.Get();
	if (!M || Want == T.Livery || (T.Livery.IsEmpty() && Want.Len() < 2)) return;
	T.Livery = Want;
	TArray<UInstancedStaticMeshComponent*> Ps; M->Parts(Ps);
	for (UInstancedStaticMeshComponent* K : Ps)
		for (int32 i = 0; i < K->GetNumMaterials(); ++i)
		{
			const UStaticMesh* Sm = K->GetStaticMesh(); const UMaterialInterface* Own = Sm ? Sm->GetMaterial(i) : nullptr; if (!Own) continue;
			const FString N = Own->GetName(); const FString* C = S.LiveryBody && N == S.LiveryBody ? &B : S.LiveryMain && N == S.LiveryMain ? &Mn : nullptr;
			if (!C || C->IsEmpty()) continue;
			UMaterialInstanceDynamic* D = Cast<UMaterialInstanceDynamic>(K->GetMaterial(i)); if (!D) D = K->CreateDynamicMaterialInstance(i, K->GetMaterial(i));   // (the dirt's own paint, or the model's)
			const FLinearColor L(FColor::FromHex(*C)); if (D) { D->SetVectorParameterValue(TEXT("BC"), L); D->SetVectorParameterValue(TEXT("BaseColorFactor"), L); }
		}
}

void AGSE::SvcRestock(FTractor& T)
{
	const FServiceSpec& S = SvSpec(T.Svc); T.bUsed = false; T.BoxT = 0.f;
	for (int32 i = 0; i < T.SvcItems.Num(); ++i) { T.SvcItems[i].bShow = S.Items[i].bAtHome; T.SvcItems[i].Ci = INDEX_NONE; T.SvcItems[i].bMoved = true; T.SvcItems[i].Hold = 0; T.SvcItems[i].Fill = FVector::OneVector; }
	if (S.bCater) CaterRestock(T);
	if (S.bDeicer) DeicerRestock(T);
	if (S.bAmbu) AmbuRestock(T);
	ADP_LOG(TEXT("GSE: the %s %s, shut in its box"), *T.Name, S.bFuel || S.bDeicer || S.Wet == 1 ? TEXT("filled up") : S.Wet == 2 ? TEXT("emptied and refilled") : TEXT("restocked"));
}

void AGSE::SvcParts(FTractor& T, float Dt)
{
	const FServiceSpec& S = SvSpec(T.Svc); ABabylonModel* M = T.M.Get(); if (!M) return;
	// (full bags and used rolls go, new ones come, only while it stands shut in its box and nobody is in it)
	if (T.bUsed)
	{
		bool bShut = T.Job == EJob::None && !T.Player.IsValid() && FVector::Dist2D(T.At, T.Home) < 200.f && !(T.Cl && T.Cl->Out()); for (const FTractor::FSvcDoor& D : T.SvcDoors) if (D.Now > 0.f) bShut = false;
		if ((T.BoxT = bShut ? T.BoxT + Dt : 0.f) > 30.f) SvcRestock(T);
	}
	// the load doors you sent open or shut: one leaf after the other, the last to open the first to shut
	if (T.LoadWant != INDEX_NONE)
	{
		bool bDone = true; const int32 N = S.Doors.Num();
		for (int32 k = 1; k < N && bDone; ++k)
		{
			FTractor::FSvcDoor& D = T.SvcDoors[T.LoadWant ? k : N - k];
			if (D.Want != float(T.LoadWant)) { D.Want = float(T.LoadWant); if (T.LoadWant) Sound(*T.SndDoorOpen, TW(T, D.Piv)); }
			if (D.Now != D.Want) bDone = false;
		}
		if (bDone) T.LoadWant = INDEX_NONE;
	}
	// the pedals: pressed by you, or as it speeds up and slows
	if (!(SvcYours(T) && T.PlayerSeat == 0)) { const bool bBr = T.BrakeHold > 0.f || T.MeasSpeed < 0.05f; T.PedalB = FMath::FInterpTo(T.PedalB, T.bOn && bBr ? 0.5f : 0.f, Dt, 5.f); T.PedalA = FMath::FInterpTo(T.PedalA, T.bOn && !bBr && T.MeasSpeed > 0.1f ? 0.45f : 0.f, Dt, 5.f); }
	for (int32 p = 0; p < 2; ++p) if (T.GPedal[p] != INDEX_NONE && T.bOn) M->MoveGroup(T.GPedal[p], FTransform(FQuat(FVector::RightVector, FMath::DegreesToRadians(-13.f * (p ? T.PedalB : T.PedalA))), SvcP(T, p ? TEXT("PIV_Pedal_Brake") : TEXT("PIV_Pedal_Accel"))));
	// the wipers: in rain with the drive on (a second and a half there and back, a pause in light rain); parked lying down
	if ((T.RainIn -= Dt) < 0.f) { T.RainIn = 1.f; const APuddles* P = APuddles::Get(); T.bRain = P && P->GetRain() > 0.03f; T.WipeNow = P ? P->GetRain() : 0.f; SvcLivery(T); }
	const bool bWipe = T.bOn && (T.WipMode == 0 ? T.bRain : T.WipMode < 3);
	if (T.GWiper.Num() && (bWipe || T.WipeT > 0.f))
	{
		T.WipeT += Dt; const float Cyc = T.WipMode == 2 || (T.WipMode == 0 && T.WipeNow > 0.4f) ? 1.5f : 3.5f; if (T.WipeT > Cyc) T.WipeT = bWipe ? T.WipeT - Cyc : 0.f;
		const float E = T.WipeT < 1.5f ? 0.5f - 0.5f * FMath::Cos(2.f * PI * T.WipeT / 1.5f) : 0.f;
		for (int32 w = 0; w < T.GWiper.Num(); ++w)
			if (T.GWiper[w] != INDEX_NONE)
			{
				// (from its rest to wiped up, in the plane of both: along the glass; lifted a little over the glass's bulge)
				const FVector Pv = SvcP(T, S.Wipers[w].Pivot), A = (S.Wipers[w].Rest - Pv).GetSafeNormal(), B = (S.Wipers[w].Up - Pv).GetSafeNormal();
				const FVector Ax = FVector::CrossProduct(A, B).GetSafeNormal(); const float Ang = FMath::Acos(FMath::Clamp(float(FVector::DotProduct(A, B)), -1.f, 1.f));
				M->MoveGroup(T.GWiper[w], FTransform(FQuat(Ax, Ang * E), Pv + FVector(0.73f, 0.f, 0.68f) * (1.f * FMath::Sin(PI * E))));
			}
	}
	if (S.Wipers.Num())
	{
		if (!T.GlassWip.bWired && T.Dirt.IsValid())
		{
			TArray<FGlassBlade> Bl;
			for (const FServiceWiper& W : S.Wipers)
			{
				FGlassBlade B; B.Pivot = SvcP(T, W.Pivot); const FVector A = W.Rest - B.Pivot, U = (W.Up - B.Pivot).GetSafeNormal();
				B.Rest = A.GetSafeNormal(); B.Axis = FVector::CrossProduct(B.Rest, U).GetSafeNormal(); B.ROut = A.Size(); B.RIn = T.Bu ? 2.f : 6.f;
				B.Sweep = FMath::Acos(FMath::Clamp(float(FVector::DotProduct(B.Rest, U)), -1.f, 1.f)); Bl.Add(B);
			}
			T.Dirt.WireWipers(T.GlassWip, Bl, T.Bu ? 2.5f : 4.5f);
		}
		T.GlassWip.Tick(Dt, T.WipeT, 1.5f);
	}
	if (T.Bu) { BusParts(T, Dt); return; }   // (its seven doors of two leaves)
	for (int32 d = 0; d < T.SvcDoors.Num(); ++d)
	{
		FTractor::FSvcDoor& D = T.SvcDoors[d]; const FServiceDoor& K = SvDoor(S, d);
		if (D.Now == D.Want || (T.Cl && CleanInWay(T, d))) continue;   // (you in a leaf's way: it waits)
		D.Now = FMath::FInterpConstantTo(D.Now, D.Want, Dt, 0.75f);
		FTransform X(D.Piv);
		if (K.bSlide)
		{
			// (out of its opening first, then straight back along its rail)
			const float Sg = D.Piv.Y >= 0.f ? 1.f : -1.f, A = FMath::Clamp(D.Now / 0.15f, 0.f, 1.f), B = FMath::Clamp((D.Now - 0.15f) / 0.85f, 0.f, 1.f);
			X.SetLocation(D.Piv + FVector(-4.f * A - 126.f * B, 12.5f * A * Sg, 0.f));
		}
		else X.SetRotation(FQuat(SvUp, FMath::DegreesToRadians(K.Deg * FMath::SmoothStep(0.f, 1.f, D.Now))));
		if (D.G != INDEX_NONE) M->MoveGroup(D.G, X);
		if (S.NameRear && FCString::Strcmp(K.Prefix, TEXT("RearDoorL")) == 0)
			for (UActorComponent* C : M->GetComponents())
				if (C && C->ComponentHasTag(TEXT("SvcRear")))
				{ const FTransform Rel = FTransform(FRotator(0.f, 180.f, 0.f), SvcP(T, S.NameRear) - FVector(1.2f, 0.f, 0.f)) * FTransform(D.Piv).Inverse() * X; Cast<USceneComponent>(C)->SetRelativeLocationAndRotation(Rel.GetLocation(), Rel.GetRotation()); }
		if (D.Now == D.Want && D.Want == 0.f) Sound(*T.SndDoorClose, TW(T, D.Piv));
	}
	if (T.Cl) CleanParts(T, Dt);
	if (S.bFuel) FuelParts(T, Dt);
	if (S.bCater) CaterParts(T, Dt);
	if (S.Wet) WetParts(T, Dt);
	if (S.bStairs) StairsParts(T, Dt);
	if (S.bDeicer) DeicerParts(T, Dt);
	if (S.bAmbu) AmbuParts(T, Dt);
	for (FTractor::FSvcItem& I : T.SvcItems)
	{
		if (FTransform Yx; I.G != INDEX_NONE && T.Cl && CleanItem(T, int32(&I - T.SvcItems.GetData()), Yx)) { M->MoveGroup(I.G, Yx); continue; }   // (yours)
		if (I.G == INDEX_NONE || (I.Ci == INDEX_NONE && !I.bMoved)) continue;
		FTransform X(FQuat::Identity, I.Piv, I.bShow ? FVector::OneVector : FVector(0.001f));
		if (I.Ci != INDEX_NONE)
		{
			const USkeletalMeshComponent* B = Body(I.Ci); const ATugs* G = Tg(); const FTransform Van(FRotator(0.f, T.Yaw, 0.f), T.At);
			const bool bSeen = B && G && G->Crew[I.Ci].A.IsValid() && !G->Crew[I.Ci].A->IsHidden();
			const int32 Ix = int32(&I - T.SvcItems.GetData()); const TCHAR* Part = S.Items.IsValidIndex(Ix) ? S.Items[Ix].Part : nullptr;
			if (I.Hold == 2) X = FTransform(Van.GetRotation().Inverse() * I.WQ, Van.InverseTransformPosition(I.W), I.Fill);   // (set down, or being worked)
			else if (bSeen)
			{
				const AActor* A = G->Crew[I.Ci].A.Get(); const FQuat Q(FRotator(0.f, float(A->GetActorRotation().Yaw) + 90.f, 0.f));
				const FVector At = I.Hold == 3 ? B->GetBoneLocation(TEXT("pelvis")) + A->GetActorRightVector() * 21.f - SvUp * 12.f   // (the roll on its hip clip)
					: UPaxAnimInstance::HeldAt(B, I.Hold != 1) - Q.RotateVector(KitGrip(Part));
				X = FTransform(Van.GetRotation().Inverse() * Q, Van.InverseTransformPosition(At), I.Fill);
				if (I.Hold == 0 || I.Hold == 1) UPaxAnimInstance::HoldIn(const_cast<USkeletalMeshComponent*>(B), I.Hold == 0, I.Hold == 1);   // (its handle in the closed hand)
			}
			else X.SetScale3D(FVector(0.001f));
		}
		I.bMoved = false; M->MoveGroup(I.G, X);
	}
}

bool AGSE::SvcPersonAhead(const FTractor& T, const FVector& Move) const
{
	const ATugs* G = Tg(); if (!G) return false;
	const FVector Sd(-Move.Y, Move.X, 0.f);
	for (const float y : {-85.f, 0.f, 85.f}) for (const float r : {70.f, 180.f}) if (G->PersonAhead(T.At + Move * T.KHalfL + Sd * y, Move, r)) return true;
	return false;
}

// ------------------------------------------------------------------ the jobs

bool AGSE::SvcFor(const TCHAR* Task, float StandX) const
{
	const UStaffPeople* Sp = UStaffPeople::Get(GetWorld()); float S = 0.f, N = 0.f, Sn = 36.f;
	if (bTest || !Sp || !StandGeo(StandX, S, N, Sn)) return false;
	for (const FTractor& T : Tractors)
		if (T.Svc != INDEX_NONE && (!T.bSpare || SpareOk(T, UADPSim::Me())) && SvIs(T.Svc, Task) && Sp->HiresRole(SvSpec(T.Svc).Role))
		{
			if (const FAirfieldData::FStand* Sz = AAirfield::Shared().StandAt(StandX); Sn > 40.f && (!Sz || !Sz->HasTug() || Sz->bCargo) && !SvSpec(T.Svc).bStairs) return false;   // (the big passenger stands too, to-do 277 E1c; not the big cargo and remote ones)
			if (SvSpec(T.Svc).bDeicer) { const FAirfieldData::FStand* St = AAirfield::Shared().StandAt(StandX); return St && !St->bCargo; }
			if (SvSpec(T.Svc).bAmbu && !T.Am) continue;
			if (SvSpec(T.Svc).bStairs)
			{
				// (only where no jetway is: never at a gate that has one)
				const FAirfieldData::FStand* St = AAirfield::Shared().StandAt(StandX); return St && !St->bJetway && !St->bCargo;
			}
			if (!SvSpec(T.Svc).bJetway) return true;
			const AJetwayRigs* J = AJetwayRigs::Get(GetWorld()); TArray<FVector> St; float Hw = 0.f; FVector Mid, Out;
			const FAirfieldData::FStand* Sd = AAirfield::Shared().StandAt(StandX);   // (a remote stand has no jetway to go up)
			const int32 Ji = J && Sd && !Sd->bRemote ? J->Nearest(PlanAt(Sd->Frame(), 5.f, 2.f)) : INDEX_NONE;
			return Ji != INDEX_NONE && J->ServiceSteps(Ji, St, Hw) && J->ServiceDoorFrame(Ji, Mid, Out);   // (no way up: the agent)
		}
	return false;
}

bool AGSE::SvcAsk(const TCHAR* Task, float StandX, const FString& Reg, const FString& Flight, const FDateTime& When, float Litres, const FDateTime& Want, bool bRear)
{
	for (TPair<int32, FSvcJob>& P : SvcJobs) if (P.Value.Reg == Reg && P.Value.Phase < 3 && SvIs(P.Value.Svc, Task)) { P.Value.When = When; P.Value.Flight = Flight; return P.Value.Phase > 0; }
	for (int32 i = 0; i < ADPService::All().Num(); ++i)
		if (SvIs(i, Task))
		{
			FSvcJob J; J.Svc = i; J.Litres = FMath::Clamp(Litres, 500.f, 19500.f); J.StandX = StandX; J.Reg = Reg; J.Flight = Flight; J.When = When; J.Want = Want.GetTicks() ? Want : When; if (SvSpec(i).bCater) J.Rows = 11;
			if (SvSpec(i).Wet) J.Litres = SvSpec(i).Wet == 2 ? 360.f : 240.f;   // (seconds: draining and rinsing; filling)
			float S = 0.f, N = 0.f, Sn = 36.f; const AJetwayRigs* R = AJetwayRigs::Get(GetWorld());
			if (const FAirfieldData::FStand* Sd = AAirfield::Shared().StandAt(StandX); R && Sd && !Sd->bRemote) J.Jet = R->Nearest(PlanAt(Sd->Frame(), 5.f, 2.f));
			SvcJobs.Add(SvcNext++, J);
			if (SvSpec(i).bStairs && bRear)
			{
				// (more than one vehicle: the rear left door too, if one is free for it - the flight waits only for the front one)
				int32 Nv = 0; for (const FServiceSpec& Q : ADPService::All()) if (Q.bStairs) ++Nv;
				if (Nv > 1) { J.CtDoor = 1; SvcJobs.Add(SvcNext++, J); }
			}
			break;
		}
	return false;
}

void AGSE::SvcGo(const TCHAR* Task, float StandX)
{
	for (TPair<int32, FSvcJob>& P : SvcJobs) if (FMath::Abs(P.Value.StandX - StandX) < 1.f && SvIs(P.Value.Svc, Task)) P.Value.bGo = true;
}

bool AGSE::SvcBusy(const TCHAR* Task, float StandX) const
{
	for (const TPair<int32, FSvcJob>& P : SvcJobs)
	{
		const FSvcJob& J = P.Value;
		// (the catering's two tasks are one job: the front door's until that is done, the rear one's after it)
		if (SvSpec(J.Svc).bCater) { const int32 Bit = FCString::Strcmp(Task, TEXT("cat1")) == 0 ? 1 : FCString::Strcmp(Task, TEXT("cat2")) == 0 ? 2 : 0; if (Bit && FMath::Abs(J.StandX - StandX) < 1.f && J.Phase < 3 && J.T <= SvPatience * J.Slow && !(J.CtDone & Bit)) return true; continue; }
		if (FMath::Abs(J.StandX - StandX) > 1.f || !SvIs(J.Svc, Task) || J.Phase >= 3 || J.T > SvPatience * J.Slow) continue;
		for (const FSvcMan& M : J.Men) if (!M.bGone && !M.bDown) return true;
	}
	return false;
}

void AGSE::SvcGone(float StandX) { for (auto It = SvcJobs.CreateIterator(); It; ++It) if (It.Value().Phase == 0 && FMath::Abs(It.Value().StandX - StandX) < 1.f) It.RemoveCurrent(); }

bool AGSE::SvcWaits(const FString& Flight, float StandX, FString& Why) const
{
	if (DeiceLooks(Flight)) { Why = TEXT("it is being looked over for ice"); return true; }
	for (const TPair<int32, FSvcJob>& P : SvcJobs)
	{
		const FSvcJob& J = P.Value; const FServiceSpec& S = SvSpec(J.Svc);
		if ((J.Flight != Flight && FMath::Abs(J.StandX - StandX) > 1.f) || J.T > (S.bDeicer ? 3.f : 1.f) * SvPatience * J.Slow) continue;
		if (S.bAmbu)
		{
			if (AmbuBusy(J.StandX, J.CtDoor == 1, Why)) return true;
			const FTractor* Av = Tractors.IsValidIndex(J.Ti) ? &Tractors[J.Ti] : nullptr;
			if (Av && (J.Phase == 2 || (J.Phase == 3 && Av->Job == EJob::AtStand)) && FVector::Dist2D(Av->At, J.Place) < 6000.f) { Why = TEXT("the ambulift is leaving the stand"); return true; }
			continue;
		}
		if (S.bDeicer)
		{
			const FTractor* Dv = Tractors.IsValidIndex(J.Ti) ? &Tractors[J.Ti] : nullptr; if (J.Phase > 3 || (J.Phase == 3 && !(Dv && Dv->Job == EJob::AtStand))) continue;
			Why = J.Phase == 0 ? FString::Printf(TEXT("de-icing waits: %s"), J.Why.IsEmpty() ? TEXT("its people are being called") : *J.Why) : !J.Why.IsEmpty() ? FString::Printf(TEXT("the de-icing truck waits: %s"), *J.Why) : J.Phase == 1 ? FString(TEXT("the de-icing truck is on its way")) : J.Phase == 3 ? FString(TEXT("the de-icing truck is driving off")) : Dv && Dv->Di ? FString::Printf(TEXT("it is being de-iced (stop %d of %d)"), Dv->Di->Stop + 1, Dv->Di->Stops.Num()) : FString(TEXT("it is being de-iced"));
			return true;
		}
		const FTractor* Tv = Tractors.IsValidIndex(J.Ti) ? &Tractors[J.Ti] : nullptr; bool bDown = J.Phase == 2; for (const FSvcMan& M : J.Men) if (!M.bGone && !M.bDown) bDown = false;
		if (Tv && J.Phase == 2 && !SvcHere(P.Key) && !(S.bCater && Tv->Job == EJob::Out))
		{
			// (yours, or left somewhere: its crew wait for it or fetch it; the flight only waits for the cabin)
			if (bDown && FVector::Dist2D(Tv->At, J.Place) > 6000.f) continue;
			Why = SvcYours(*Tv) ? FString::Printf(TEXT("you have the %s - its crew wait for it"), S.Label) : FString::Printf(TEXT("the %s's crew fetch it back"), S.Label); return true;
		}
		if (S.bStairs && J.Phase == 0 && StairsYou(J.StandX, J.CtDoor) != INDEX_NONE) { Why = TEXT("your passenger stairs stand at its door"); return true; }
		if (S.bStairs) { if (J.Phase < 3 ? J.Phase > 0 || J.CtDoor == 0 : Tv && Tv->Job == EJob::AtStand) { Why = J.Phase == 0 ? FString::Printf(TEXT("the passenger stairs wait: %s"), J.Why.IsEmpty() ? TEXT("their people are being called") : *J.Why) : FString(J.Phase < 3 && J.Stage < 3 ? TEXT("the passenger stairs are coming") : TEXT("the passenger stairs are being taken away")); return true; } continue; }
		if (J.Phase == 0) { Why = FString::Printf(TEXT("the %s waits: %s"), S.Label, J.Why.IsEmpty() ? TEXT("its people are being called") : *J.Why); return true; }
		if (J.Phase == 1 && Tv && Tv->Brk > 1) { Why = J.Why.IsEmpty() ? FString::Printf(TEXT("the %s has broken down"), S.Label) : J.Why; return true; }
		if (S.bFuel && J.Phase < 3) { Why = J.Phase < 2 ? FString(TEXT("the refueller is on its way")) : J.Stage < 4 ? FString(TEXT("the refueller is being connected")) : J.Stage > 4 ? FString(TEXT("the refueller is being disconnected")) : FString::Printf(TEXT("it is being fuelled (%.0f of %.0f l)"), J.Pumped, J.Litres); return true; }
		if (S.bCater && J.Phase < 3) { Why = J.Phase < 2 ? FString(TEXT("the catering truck is on its way")) : !J.Why.IsEmpty() ? FString::Printf(TEXT("the catering truck waits: %s"), *J.Why) : FString::Printf(TEXT("the catering truck is at the %s right door (%d of %d trolleys in)"), J.CtDoor ? TEXT("rear") : TEXT("front"), J.RowsDone, J.Rows); return true; }
		if (S.Wet && J.Phase < 3) { Why = !J.Why.IsEmpty() ? FString::Printf(TEXT("the %s waits: %s"), S.Label, *J.Why) : J.Phase < 2 ? FString::Printf(TEXT("the %s is on its way"), S.Label) : S.Wet == 2 ? FString::Printf(TEXT("its toilets are being emptied (%.0f %%)"), 100.f * J.Pumped / J.Litres) : FString::Printf(TEXT("it is being filled with water (%.0f of 200 l)"), 200.f * J.Pumped / J.Litres); return true; }
		if (J.Phase < 3) { Why = FString::Printf(TEXT("the %s is still at work (%d of %d rows)"), S.Label, J.RowsDone, J.Rows); return true; }
		if (Tractors.IsValidIndex(J.Ti) && Tractors[J.Ti].Job == EJob::AtStand) { Why = FString::Printf(TEXT("the %s is leaving the stand"), S.Label); return true; }
	}
	return false;
}

bool AGSE::SvcAll(int32 Job, TFunctionRef<bool(const FSvcMan&)> Is) { FSvcJob* J = SvcJ(Job); if (!J) return true; for (const FSvcMan& M : J->Men) if (!M.bGone && !Is(M)) return false; return true; }

bool AGSE::SvcLost(int32 Ci, bool& bDrop)
{
	ATugs* G = Tg(); if (!G) return false;
	if (CleanLost(Ci)) { bDrop = true; return true; }
	for (TPair<int32, FSvcJob>& P : SvcJobs)
		for (int32 m = 0; m < P.Value.Men.Num(); ++m)
		{
			FSvcMan& M = P.Value.Men[m]; if (M.Ci != Ci || M.bGone) continue;
			const int32 Job = P.Key;
			if (Tractors.IsValidIndex(P.Value.Ti)) for (FTractor::FSvcItem& I : Tractors[P.Value.Ti].SvcItems) if (I.Ci == Ci) { I.Ci = INDEX_NONE; I.bMoved = true; }
			ATugs::FCrew& C = G->Crew[Ci];
			if (SvSpec(P.Value.Svc).bCater) { if (!CaterLost(Job, m)) bDrop = true; return true; }
			if (SvSpec(P.Value.Svc).bStairs) { StairsLost(Job, m); return true; }
			if (SvSpec(P.Value.Svc).bDeicer) { DeicerLost(Job, m); return true; }
			if (SvSpec(P.Value.Svc).bAmbu) { AmbuLost(Job, m); return true; }
			if (SvSpec(P.Value.Svc).Wet)
			{
				WetLost(Job); C.bUp = false; C.bRelWet = true;
				if (P.Value.Phase == 2) { C.Q.Reset(); C.Hold = nullptr; Do(Ci, [this, Job] { Later([this, Job] { WetWork(Job); }); }); }
				return true;
			}
			if (SvSpec(P.Value.Svc).bFuel)
			{
				FuelLost(Job); C.bUp = false; C.bRelFuel = true;
				if (P.Value.Phase == 2) { C.Q.Reset(); Do(Ci, [this, Job] { Later([this, Job] { SvcFuelWork(Job); }); }); }   // (from the last stage finished)
				return true;
			}
			if (C.bUp)
			{
				C.bUp = false; M.bIn = false;
				if (TPair<int8, int32>* U = SvcStairUse.Find(P.Value.Jet)) U->Value = FMath::Max(0, U->Value - 1);
				if (m == 0) { C.Q.Reset(); M.bDown = M.bStowed = true; Do(Ci, [this, Job] { Later([this, Job] { SvcLeave(Job); }); }); }   // (whoever takes over drives the others home)
			}
			if (m == 0) { C.bRelClean = true; return true; }        // (the vehicle stands until somebody takes over)
			M.bGone = true; bDrop = true; return true;              // (the others do their rows)
		}
	return false;
}

// ------------------------------------------------------------------ the taxi bus's driver (to-do 239b piece 2b)

// The hired taxi bus driver comes on duty landside (UStaffPeople: the car park, the crossing at x 48, the pavement to their
// place behind the bus). While the bus stands at its kerb, free and not yours, they walk along the pavement round its front
// (never between it and the kerb, never through it) to the driver's door on the road side and take the wheel (ClimbIn: the
// riders' IK_Stand_DoorDriver, IK_Seat_SeatDriver, IK_Hand_Wheel_L/R - as every service vehicle's driver). Shift over: out,
// round the front back onto the pavement, and given back (UStaffPeople walks them home to the car park).
// Its fare (to-do 239b piece 3), owned by the same tick: free and on duty (its driver at the wheel, or you) the roof sign
// is lit; with a fare aboard it goes dark and the taximeter's digits run (AGSE::Lamps: GTaxiSign, GTaxiMeter). The meter
// counts as a real one does: by the distance while it drives, by the time while it stands or crawls (under 15 km/h).
// A plain tariff, not any one town's: CHF 6.50 on the flag, 3.50 a kilometre, 1.00 a minute waiting.
// What starts a fare: the meter's button (TaxiBus.cpp - you at the wheel), or a passenger (piece 4): an arrival with no bag
// (APaxFlow::OutToTaxi) is kept the bus (TaxiClaim), walks to its sliding door and is handed over there (TaxiBoard): the crew's
// climb to a rear seat (SvcClimbFn / SvcSeatFn, as the service vans' crews), the fare starts, the bus pulls out into the
// forecourt's bus lane (roads.json AIRPORT-FORECOURT, right lane 6 - the coaches' lane) and drives west along it; out of
// sight it is hidden like a car leaving the car park; a few minutes later the fare ends, the passenger is gone, and once its
// kerb is out of sight the bus stands there again, free. No drop-off scene, no way back on the roads (the owner's choice).
bool AGSE::TaxiOnDuty(const FTractor& T) const { return (TaxiStage == 2 && T.Driver == TaxiCi && TaxiCi != INDEX_NONE) || (SvcYours(T) && T.PlayerSeat == 0); }

float AGSE::TaxiFareChf() const { return bTaxiFare ? 6.5f + 3.5f * TaxiFareM / 1000.f + 1.f * TaxiFareWaitS / 60.f : 0.f; }

void AGSE::TaxiFare(bool bOn, const TCHAR* Who)
{
	if (bOn == bTaxiFare) return;
	if (!Tractors.IsValidIndex(TaxiTi)) { ADP_WARN(TEXT("GSE: a taxi fare (%s) but no taxi bus"), Who); return; }
	if (bOn)
	{
		bTaxiFare = true; TaxiFareM = TaxiFareS = TaxiFareWaitS = 0.f; TaxiFareAt = Tractors[TaxiTi].At;
		ADP_LOG(TEXT("GSE: the taxi bus is hired (%s) - the sign goes dark, the meter runs"), Who);
	}
	else
	{
		ADP_LOG(TEXT("GSE: the taxi bus's fare is over (%s): CHF %.2f for %.1f km, %.0f min (%.0f min waiting)"), Who, TaxiFareChf(), TaxiFareM / 1000.f, TaxiFareS / 60.f, TaxiFareWaitS / 60.f);
		bTaxiFare = false;
	}
}

FString AGSE::TaxiMeterSay() const
{
	return bTaxiFare ? FString::Printf(TEXT("Taximeter: CHF %.2f, %.1f km, %d min - stop"), TaxiFareChf(), TaxiFareM / 1000.f, FMath::FloorToInt(TaxiFareS / 60.f)) : FString(TEXT("Taximeter: free - start a fare"));
}

void AGSE::TaxiTick(float Dt)
{
	if (bTaxiFare && Tractors.IsValidIndex(TaxiTi) && Dt > 0.f)
	{
		const FVector At = Tractors[TaxiTi].At; const float D = FVector::Dist2D(At, TaxiFareAt); TaxiFareAt = At;
		TaxiFareS += Dt;
		if (bTaxiHidden) TaxiFareM += 11.1f * Dt;   // (out of sight: as a drive at 40 km/h)
		else if (D / Dt >= 417.f) TaxiFareM += D / 100.f; else TaxiFareWaitS += Dt;   // (15 km/h: by the distance above, by the time below)
	}
	TaxiTripTick(Dt);
	if ((TaxiPoll -= Dt) > 0.f) return;
	TaxiPoll = 2.f;
	ATugs* G = Tg(); UStaffPeople* Sp = UStaffPeople::Get(GetWorld());
	if (!G || !Sp) return;
	if (!Tractors.IsValidIndex(TaxiTi))
	{
		TaxiTi = INDEX_NONE;
		const TArray<FServiceSpec>& All = ADPService::All();
		for (int32 t = 0; t < Tractors.Num() && TaxiTi == INDEX_NONE; ++t) if (All.IsValidIndex(Tractors[t].Svc) && All[Tractors[t].Svc].Task && FCString::Strcmp(All[Tractors[t].Svc].Task, TEXT("taxi")) == 0) TaxiTi = t;
		if (TaxiTi == INDEX_NONE) return;
	}
	const int32 Ti = TaxiTi; FTractor& T = Tractors[Ti];
	const FServiceSpec& X = ADPService::All()[T.Svc];
	// (round its front: along the heading past the bumper, then out to the pavement side (right) or the road side (left))
	const float L = X.HalfL / 100.f + 2.2f;
	const FVector Pave = Plan(X.HomeX + X.HomeHx * L + X.HomeHy * 3.5f, X.HomeY + X.HomeHy * L - X.HomeHx * 3.5f);
	const FVector Road = Plan(X.HomeX + X.HomeHx * L - X.HomeHy * 1.9f, X.HomeY + X.HomeHy * L + X.HomeHx * 1.9f);
	if (TaxiStage)
	{
		// (their body gone, or the crew place taken by somebody else: the bus is free again)
		// (on a trip the trip goes on: it ends at its kerb - TaxiTripTick)
		if (TaxiTrip >= 2) return;
		if (!G->Crew.IsValidIndex(TaxiCi) || !G->Crew[TaxiCi].A.IsValid() || G->Crew[TaxiCi].bSlotFree || T.Driver != TaxiCi)
		{
			ADP_WARN(TEXT("GSE: the taxi bus's driver is lost (stage %d) - the bus is free again"), int32(TaxiStage));
			TaxiFare(false, TEXT("its driver lost"));
			if (T.Key == TEXT("taxi")) { T.Job = EJob::None; T.Key.Reset(); T.Driver = INDEX_NONE; }
			TaxiCi = INDEX_NONE; TaxiStage = 0;
			return;
		}
		if (TaxiStage != 2 || TaxiTrip || Sp->OnShift(G->Crew[TaxiCi].StaffId)) return;   // (a passenger getting in: after them)
		// shift over: out on the road side, round the front onto the pavement, given back
		const int32 Ci = TaxiCi; TaxiStage = 3;
		ADP_LOG(TEXT("GSE: %s's shift is over - gets out of the taxi bus"), *G->Crew[Ci].Name);
		TaxiFare(false, TEXT("the driver's shift over"));
		ClimbOut(Ci, Ti, nullptr);
		WalkTo(Ci, [Road] { return Road; }, 30.f);
		WalkTo(Ci, [Pave] { return Pave; }, 30.f);
		Do(Ci, [this, Ti] { FTractor& V = Tractors[Ti]; V.Job = EJob::None; V.Key.Reset(); V.Driver = INDEX_NONE; TaxiCi = INDEX_NONE; TaxiStage = 0; });
		G->LeaveAct(G->Crew[Ci]);
		return;
	}
	// (at its kerb, nobody at it, not yours)
	if (T.Job != EJob::None || T.Driver != INDEX_NONE || T.Player.IsValid() || !T.M.IsValid() || FVector::Dist2D(T.At, T.Home) > 150.f || !Sp->HiresRole(TEXT("taxi"))) return;
	TArray<UStaffPeople::FTaken> Team;
	if (!Sp->AskTeam(TEXT("taxi:kerb"), EStaffTask::Taxi, FDateTime(2000, 1, 1), T.At, TEXT("taxi bus at the kerb"), Team) || !Team.Num()) return;   // (asked again)
	const int32 Ci = G->Enlist(Team[0].A.Get(), Team[0].Id, UStaffPeople::DutyName(Team[0].Duty));
	if (Ci == INDEX_NONE) { ADP_WARN(TEXT("GSE: no crew place for the taxi bus's driver")); return; }
	G->Crew[Ci].bGse = true;
	T.Driver = Ci; T.Job = EJob::Boarding; T.Key = TEXT("taxi"); T.JobT = 0.f;
	TaxiCi = Ci; TaxiStage = 1;
	ADP_LOG(TEXT("GSE: %s goes to the taxi bus's wheel"), *G->Crew[Ci].Name);
	WalkTo(Ci, [Pave] { return Pave; }, 30.f);   // (along the pavement, past its front)
	WalkTo(Ci, [Road] { return Road; }, 30.f);   // (round the bumper to the road side)
	ClimbIn(Ci, Ti, [this] { if (TaxiStage == 1) { TaxiStage = 2; ADP_LOG(TEXT("GSE: the taxi bus's driver is at the wheel")); } });
}

// ------------------------------------------------------------------ the taxi bus's passenger (to-do 239b piece 4)

bool AGSE::TaxiUnseen(const FVector& At) const
{
	// (as the landside staff's cars are made and taken: never within 30 m of you, nor within 150 m in front of your camera)
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC) return true;
	if (const APawn* P = PC->GetPawn()) if (FVector::Dist2D(P->GetActorLocation(), At) < 3000.f) return false;
	if (!PC->PlayerCameraManager) return true;
	const FVector C = PC->PlayerCameraManager->GetCameraLocation(); const float D = FVector::Dist(C, At);
	if (D > 15000.f) return true;
	if (D < 3000.f) return false;
	return FVector::DotProduct(PC->PlayerCameraManager->GetCameraRotation().Vector(), (At - C) / D) < 0.35f;
}

bool AGSE::TaxiClaim(const FString& Who, FVector& Stand)
{
	if (!Tractors.IsValidIndex(TaxiTi)) return false;
	const FTractor& T = Tractors[TaxiTi];
	const double Now = GetWorld()->GetTimeSeconds();
	if (!TaxiFor.IsEmpty() && Now - TaxiForT < 240.0) return false;   // (kept for someone on their way; lapses after 4 min)
	if (TaxiStage != 2 || T.Driver != TaxiCi || TaxiCi == INDEX_NONE || bTaxiFare || TaxiTrip || T.Player.IsValid() || T.Path.Num() || FVector::Dist2D(T.At, T.Home) > 150.f) return false;
	const FServiceSpec& S = SvSpec(T.Svc); if (!S.Doors.Num() || !S.Seats.Num()) return false;
	TaxiFor = Who; TaxiForT = Now;
	Stand = TW(T, SvcP(T, S.Doors[0].Stand));
	ADP_LOG(TEXT("GSE: the taxi bus is kept for %s (walking to its sliding door)"), *Who);
	return true;
}

bool AGSE::TaxiBoard(AActor* A, const FString& Who, const FString& Name)
{
	ATugs* G = Tg();
	const bool bMine = TaxiFor == Who; if (bMine) TaxiFor.Reset();
	if (!A || !G || !bMine || !Tractors.IsValidIndex(TaxiTi)) { ADP_WARN(TEXT("GSE: %s at the taxi bus, but it is %s"), *Who, bMine ? TEXT("not there") : TEXT("kept for someone else")); return false; }
	const int32 Ti = TaxiTi; const FTractor& T = Tractors[Ti];
	if (TaxiStage != 2 || T.Driver != TaxiCi || bTaxiFare || TaxiTrip || T.Player.IsValid() || T.Path.Num() || FVector::Dist2D(T.At, T.Home) > 150.f)
	{ ADP_WARN(TEXT("GSE: %s at the taxi bus, but it is no longer free (driver %d, fare %d, trip %d)"), *Who, int32(TaxiStage), int32(bTaxiFare), int32(TaxiTrip)); return false; }
	const FServiceSpec& S = SvSpec(T.Svc);
	// (the first row's inner seat: beside the sliding door's aisle, nobody climbed over; else the farthest)
	int32 Seat = S.Seats.IndexOfByPredicate([](const TCHAR* N) { return FCString::Strcmp(N, TEXT("IK_Seat_SeatR1B")) == 0; }) + 1;
	if (Seat <= 0) Seat = 1;
	const int32 Ci = G->Enlist(A, FString(), TEXT("taxi passenger"));
	if (Ci == INDEX_NONE) { ADP_WARN(TEXT("GSE: no crew place for %s, the taxi passenger"), *Who); return false; }
	G->Crew[Ci].bGse = true; G->Crew[Ci].Name = Name;
	TaxiPaxCi = Ci; TaxiTrip = 1; TaxiTripT = 0.f; TaxiWho = Who; TaxiLegs = 0;
	ADP_LOG(TEXT("GSE: %s (%s) gets into the taxi bus by its sliding door"), *Name, *Who);
	const FVector Stand = SvcP(T, S.Doors[0].Stand);
	ClaimSeat(Ci, Ti, Seat);
	WalkTo(Ci, [this, Ti, Stand] { return TW(Tractors[Ti], Stand); }, 15.f);
	ClaimSeat(Ci, Ti, Seat); Do(Ci, [this, Ci] { SeatTaken(Ci); });
	// (a sliding door: it opens by itself)
	Do(Ci, [this, Ti] { FTractor& V = Tractors[Ti]; if (V.SvcDoors[0].Want < 0.5f && !V.SndDoorOpen.IsEmpty()) Sound(*V.SndDoorOpen, TW(V, V.SvcDoors[0].Piv)); V.SvcDoors[0].Want = 1.f; });
	WaitFor(Ci, [this, Ti](float E) { return E > 5.f || Tractors[Ti].SvcDoors[0].Now > 0.99f; });
	PoseAct(Ci, SvcClimbFn(Ti, Seat, true), 5.f, true);
	Do(Ci, [this, Ci, Ti, Seat]
	{
		if (ATugs* H = Tg()) H->Crew[Ci].Hold = SvcSeatFn(Ti, Seat);
		FTractor& V = Tractors[Ti]; V.SvcDoors[0].Want = 0.f;
		if (TaxiStage == 2 && V.Driver == TaxiCi && TaxiCi != INDEX_NONE) { TaxiFare(true, *TaxiWho); TaxiTrip = 2; TaxiTripT = 0.f; return; }
		// (its driver was lost meanwhile: they sit and give up, gone once nobody sees the bus)
		ADP_WARN(TEXT("GSE: %s sits in the taxi bus, but its driver is gone - no ride"), *TaxiWho);
		TaxiTrip = 4; TaxiTripT = 60.f;
	});
	return true;
}

void AGSE::TaxiShow(bool bOn)
{
	if (!Tractors.IsValidIndex(TaxiTi)) return;
	bTaxiHidden = !bOn;
	if (ABabylonModel* M = Tractors[TaxiTi].M.Get()) M->SetActorHiddenInGame(!bOn);   // (its lamps are its own: hidden with it)
	if (ATugs* G = Tg()) for (const int32 Ci : {TaxiCi, TaxiPaxCi}) if (G->Crew.IsValidIndex(Ci)) if (AActor* A = G->Crew[Ci].A.Get()) A->SetActorHiddenInGame(!bOn);
}

void AGSE::TaxiPaxGone(const TCHAR* Why)
{
	ATugs* G = Tg();
	if (G && G->Crew.IsValidIndex(TaxiPaxCi) && !G->Crew[TaxiPaxCi].bSlotFree)
	{
		AActor* A = G->Crew[TaxiPaxCi].A.Get();
		G->Discharge(TaxiPaxCi);
		if (A) A->Destroy();
	}
	ADP_LOG(TEXT("GSE: the taxi bus's passenger %s is gone (%s)"), *TaxiWho, Why);
	TaxiPaxCi = INDEX_NONE; TaxiWho.Reset();
}

void AGSE::TaxiTripTick(float Dt)
{
	if (!TaxiTrip) return;
	if (!Tractors.IsValidIndex(TaxiTi)) { TaxiTrip = 0; TaxiPaxCi = INDEX_NONE; return; }
	FTractor& T = Tractors[TaxiTi];
	ATugs* G = Tg();
	TaxiTripT += Dt;
	switch (TaxiTrip)
	{
	case 1:
		// (getting in: their body taken away meanwhile - the bus is free again)
		if (!G || !G->Crew.IsValidIndex(TaxiPaxCi) || !G->Crew[TaxiPaxCi].A.IsValid() || G->Crew[TaxiPaxCi].bSlotFree)
		{ ADP_WARN(TEXT("GSE: the taxi bus's passenger %s is lost getting in"), *TaxiWho); TaxiPaxCi = INDEX_NONE; TaxiTrip = 0; T.SvcDoors[0].Want = 0.f; }
		return;
	case 2:
	{
		// (door shut, nobody of yours aboard: out of its kerb place into the bus lane, west along the forecourt)
		if (TaxiTripT < 2.f || T.SvcDoors[0].Now > 0.01f || T.Player.IsValid()) return;
		const FVector Fwd = FRotator(0.f, T.Yaw, 0.f).Vector();
		FVehicleLane Lane; TArray<FVector> Path;
		if (FVehicleLane::FromRoad(TEXT("AIRPORT-FORECOURT"), true, 6, Lane)) Path = Lane.PullOut(T.At, Fwd, 1400.f, 12000.f);
		if (Path.Num() < 10)
		{
			ADP_WARN(TEXT("GSE: the taxi bus finds no forecourt bus lane (%d points) - straight on along its kerb lane"), Path.Num());
			Path.Reset(); for (int32 i = 1; i <= 60; ++i) Path.Add(T.At + Fwd * (200.f * i));
		}
		Motor(T, true);
		ADP_LOG(TEXT("GSE: the taxi bus pulls out with %s (%d points along the forecourt)"), *TaxiWho, Path.Num());
		TaxiTrip = 3; TaxiTripT = 0.f;
		Go(T, MoveTemp(Path), false, [this] { if (TaxiTrip == 3) TaxiTripT = -1.f; });   // (-1: at the end of the stretch)
		return;
	}
	case 3:
	{
		if (T.Path.Num() || (TaxiTripT >= 0.f && TaxiTripT < 3.f)) return;
		// (the bus with its fare, gone only where no camera sees it: to-do 294)
		if (!T.Player.IsValid() && ADPUnseen::May(GetWorld(), T.At, 230.f, 270.f, Tractors[TaxiTi].M.Get()))
		{
			TaxiShow(false); TaxiTrip = 4; TaxiTripT = -FMath::FRandRange(240.f, 600.f);   // (the trip itself: 4 to 10 minutes out of sight)
			ADP_LOG(TEXT("GSE: the taxi bus is out of sight with %s - away for %.0f s"), *TaxiWho, -TaxiTripT);
			return;
		}
		// (still seen: on along the lane, a further 60 m, at most four times; then it waits there till nobody looks)
		TaxiTripT = 0.f;   // (asked again in 3 s)
		if (TaxiLegs < 4)
		{
			++TaxiLegs; FVehicleLane Lane; TArray<FVector> Path;
			if (FVehicleLane::FromRoad(TEXT("AIRPORT-FORECOURT"), true, 6, Lane)) Path = Lane.PullOut(T.At, FRotator(0.f, T.Yaw, 0.f).Vector(), 300.f, 6000.f);
			if (Path.Num() >= 4) Go(T, MoveTemp(Path), false, [this] { if (TaxiTrip == 3) TaxiTripT = -1.f; });
		}
		return;
	}
	case 4:
		// (away: the fare runs - by distance, TaxiTick; with no ride, the passenger gives up)
		if (TaxiTripT < 0.f) return;
		if (!bTaxiHidden && !ADPUnseen::May(GetWorld(), T.At, 230.f, 270.f, Tractors[TaxiTi].M.Get())) return;
		if (bTaxiFare) TaxiFare(false, *TaxiWho);
		TaxiPaxGone(bTaxiHidden ? TEXT("dropped off, out of sight") : TEXT("no ride - left unseen"));
		TaxiTrip = bTaxiHidden ? 5 : 0;
		return;
	case 5:
		// (back at its kerb, free, once nobody sees that kerb)
		if (!ADPUnseen::May(GetWorld(), T.Home, 230.f, 270.f, Tractors[TaxiTi].M.Get())) return;
		T.Path.Reset(); T.OnArrive = nullptr; T.Speed = 0.f; T.At = T.Home; T.Yaw = T.HomeYaw; Pose(T); Motor(T, false);
		TaxiShow(true); TaxiTrip = 0; TaxiLegs = 0;
		ADP_LOG(TEXT("GSE: the taxi bus is back at its kerb, free"));
		return;
	default: TaxiTrip = 0; return;
	}
}

void AGSE::SvcTick(float Dt)
{
	ATugs* G = Tg(); UStaffPeople* Sp = UStaffPeople::Get(GetWorld()); if (!G || !Sp || !SvcJobs.Num()) return;
	// (the cabin, row by row, by everyone who is in it)
	for (TPair<int32, FSvcJob>& P : SvcJobs)
	{
		FSvcJob& J = P.Value; const float Was = J.T;
		if (SvSpec(J.Svc).bStairs && J.Phase == 1 && Tractors.IsValidIndex(J.Ti))
		{
			// (to-do 296: how long it has not got on - its people called and walking to it, or on its way)
			const FVector At = Tractors[J.Ti].At + FVector(0., 0., Tractors[J.Ti].Job == EJob::Out ? 1000. : 0.);
			if (FVector::Dist(At, J.StillAt) > 100.) { J.StillAt = At; J.StillT = 0.f; } else J.StillT += Dt;
		}
	 if (J.Phase > 0 && !SvSpec(J.Svc).bMaint && !(SvSpec(J.Svc).bAmbu && J.Phase == 1 && CaterAtFront(J.StandX))) J.T += Dt;   // (the ambulift waiting for the caterers at the same door: not its time)
	
		if (Was <= SvPatience * J.Slow && J.T > SvPatience * J.Slow) ADP_WARN(TEXT("GSE: the %s at stand x %.0f has been at %s for 45 min - the flight no longer waits for it"), SvSpec(J.Svc).Label, J.StandX, *J.Reg);
		FuelTick(J, Dt); WetTick(J, Dt); if (SvSpec(J.Svc).bStairs) StairsTick(J, Dt);
		if (SvSpec(J.Svc).bDeicer) DeicerTick(P.Key, Dt);
		if (SvSpec(J.Svc).bCater || SvSpec(J.Svc).Wet || SvSpec(J.Svc).bStairs || SvSpec(J.Svc).bDeicer || SvSpec(J.Svc).bAmbu || SvSpec(J.Svc).bMaint) continue;
		const FSvcClean* Cl = Tractors.IsValidIndex(J.Ti) ? Tractors[J.Ti].Cl.Get() : nullptr; int32 In = 0;
		for (int32 m = 0; m < J.Men.Num(); ++m)
		{
			// (you have this one's kit in your hand or stood it down: its rows wait for it, two minutes after you last did something no longer)
			const int32 Kt = SvSpec(J.Svc).Take.IsValidIndex(m) ? SvSpec(J.Svc).Take[m] : INDEX_NONE;
			const bool bMiss = Cl && J.Men[m].bNoKit && Cl->IdleT < 120.f && Cl->Things.IsValidIndex(Kt) && (Cl->Things[Kt].State == FSvcClean::Hand || Cl->Things[Kt].State == FSvcClean::Laid);
			if (J.Men[m].bIn && !J.Men[m].bGone && !bMiss) ++In;
		}
		if (!In || J.RowsDone >= J.Rows || J.bCabin) continue;   // (in an A320's own cabin the rows are counted as they are really done: SvcCabRow)
		for (J.RowT += Dt * In / J.Slow; J.RowT >= SvRowSeconds && J.RowsDone < J.Rows; J.RowT -= SvRowSeconds)
			if (++J.RowsDone % 10 == 0 || J.RowsDone == J.Rows) ADP_LOG(TEXT("GSE: %s cleaned to row %d of %d, %d people"), *J.Reg, J.RowsDone, J.Rows, In);
	}
	if ((SvcClock += Dt) < 2.f) return;
	SvcClock = 0.f;
	TArray<int32> Start, Take, Order, Ordered; TMap<int32, FString> Held;
	// (the passenger stairs in the order their aircraft come on or go off blocks, whoever's they are: the first keeps the pair it gets)
	for (const TPair<int32, FSvcJob>& P : SvcJobs) if (P.Value.Phase == 0) (SvSpec(P.Value.Svc).bStairs ? Ordered : Order).Add(P.Key);
	Ordered.StableSort([this](int32 A, int32 B) { const FSvcJob &X = SvcJobs[A], &Y = SvcJobs[B]; return X.CtDoor != Y.CtDoor ? X.CtDoor < Y.CtDoor : X.Urgent != Y.Urgent ? X.Urgent > Y.Urgent : X.Want < Y.Want; });
	Order.Append(Ordered);
	for (const int32 Jk : Order)
	{
		FSvcJob& J = SvcJobs[Jk];
		const FServiceSpec& S = SvSpec(J.Svc);
		int32 Ti = INDEX_NONE; for (int32 i = 0; i < Tractors.Num() && Ti == INDEX_NONE; ++i) if (Tractors[i].Svc == J.Svc && Tractors[i].Job == EJob::None && Tractors[i].M.IsValid() && !Tractors[i].bSpare && !Tractors[i].Brk) Ti = i;
		// (none of the airport's own free, or it is yours or being restocked: one you have bought, from the vehicle area)
		if (!S.bStairs && (Ti == INDEX_NONE || Tractors[Ti].Player.IsValid() || (Tractors[Ti].bUsed && FVector::Dist2D(Tractors[Ti].At, Tractors[Ti].Home) < 200.f)))
			if (const int32 Si = SparePick(J.Svc, J.Reg); Si != INDEX_NONE) Ti = Si;
		if (S.bStairs)
		{
			// (the roofed one first in rain and snow, the open one first when it is dry; a rear door only when no front door waits)
			const APuddles* Pu = APuddles::Get(); const bool bWeather = Pu && (Pu->GetRain() > 0.03f || Pu->GetSnowOnPavingCm() > 0.3f); int32 Best = -1; Ti = INDEX_NONE;
			bool bFront = false; if (J.CtDoor) for (const TPair<int32, FSvcJob>& O : SvcJobs) if (O.Value.Phase == 0 && O.Value.CtDoor == 0 && SvSpec(O.Value.Svc).bStairs) bFront = true;
			const FHallStair* Hj = HallOf(J.StandX);   // (a hall's job: its own stair only; the halls' never at a stand)
			for (int32 i = 0; i < Tractors.Num() && !bFront; ++i)
			{
				if (Hj ? Hj->Ti != i : HallTi(i)) continue;
				const FTractor& V = Tractors[i]; if (V.Svc == INDEX_NONE || !SvSpec(V.Svc).bStairs || V.Job != EJob::None || !V.M.IsValid() || V.Brk || Held.Contains(i) || (V.bSpare && (V.Player.IsValid() || (V.bUsed && FVector::Dist2D(V.At, V.Home) < 200.f) || !SpareOk(V, SpareAirline(J.Reg))))) continue;
				if (V.Ps && V.Ps->YouStandX > -1e5f) continue;   // (yours, at a door: below)
				const int32 Sc = (SvcYours(V) || !StairsStowed(V) ? 0 : V.bSpare ? 2 : 4) + (SvSpec(V.Svc).bRoof == bWeather ? 1 : 0); if (Sc > Best) { Best = Sc; Ti = i; }
			}
		}
		// (yours stand at its door: yours as long as you are there, and while the door is open; left there, its crew go on with them)
		bool bTake = false;
		if (S.bStairs)
		{
			const int32 Yi = StairsYou(J.StandX, J.CtDoor);
			if (Yi != INDEX_NONE)
			{
				const FTractor& V = Tractors[Yi]; const FSvcStairs& F = *V.Ps;
				if (F.bServed && !J.bGo) { J.Why = TEXT("your passenger stairs stand at its door"); continue; }
				if (V.Player.IsValid() || F.LeftT < 120.f || F.Users > 0 || F.YouStandX < -1e5f) { J.Why = TEXT("you work with the passenger stairs"); continue; }
				Ti = Yi; bTake = true;
			}
		}
		if (float Sill = 0.f; S.bStairs && !bTake && !StairsReach(J.StandX, J.CtDoor, Sill)) { J.Why = FString::Printf(TEXT("its door sill is %.0f cm up, the passenger stairs reach 235 to 425 cm"), Sill); continue; }
		if (Ti == INDEX_NONE && S.bStairs && HallOf(J.StandX)) { J.Why = TEXT("the hangar's stair is busy"); continue; }
		if (Ti == INDEX_NONE && S.bStairs && J.CtDoor == 0)
		{
			// (the other aircraft's: the one they go to or stand at; a pair at a rear door, nobody on it, comes away for a front door)
			const FSvcJob* By = nullptr; FSvcJob* Rear = nullptr; int32 nAway = 0;
			for (TPair<int32, FSvcJob>& O : SvcJobs)
			{
				FSvcJob& X = O.Value; if (!SvSpec(X.Svc).bStairs || X.Phase == 0 || !Tractors.IsValidIndex(X.Ti) || HallOf(X.StandX)) continue;
				if (X.bGo || X.Phase == 3) ++nAway;
				if (!By || X.Want < By->Want) By = &X;
				const FTractor& V = Tractors[X.Ti]; if (X.CtDoor && X.Phase == 2 && X.Stage == 3 && !X.bGo && V.Ps && V.Ps->Users == 0 && V.Ps->YouStandX < -1e5f) Rear = &X;
			}
			if (Rear && !nAway) { Rear->bGo = true; ADP_LOG(TEXT("GSE: the passenger stairs leave %s's rear door - %s needs them at its front door"), *Rear->Reg, *J.Reg); }
			FString First = By ? By->Reg : FString(); if (Held.Num()) for (const TPair<int32, FString>& H : Held) First = H.Value;   // (it waits for its people)
			if (!First.IsEmpty()) { J.bQueued = true; J.Why = FString::Printf(TEXT("the passenger stairs serve %s first"), *First); continue; }
		}
		if (Ti == INDEX_NONE)
		{
			const FTractor* Bv = Tractors.FindByPredicate([&](const FTractor& X) { return X.Svc == J.Svc && X.Brk; });
			J.Why = Bv ? FString::Printf(TEXT("the %s has broken down, no other one is free"), S.Label) : FString::Printf(TEXT("no %s free"), S.Label); continue;
		}
		if (S.bStairs) Held.Add(Ti, J.Reg);
		const FTractor& Tv = Tractors[Ti]; J.Svc = Tv.Svc;   // (any of the stairs)
		if (S.bStairs && !bTake && !StairsStowed(Tv)) { J.Why = TEXT("the stairs are up"); continue; }
		if (S.bAmbu && (!AmbuStowed(Tv) || Tv.Player.IsValid())) { J.Why = TEXT("you have the ambulift"); continue; }
		if (FString Cw; CleanHeld(Tv, Cw)) { J.Why = Cw; continue; }
		if (YouServe(Tv.Svc, J.StandX)) { J.Why = FString::Printf(TEXT("you work with the %s"), S.Label); continue; }
		if (S.bCater && (!CaterStowed(Tv) || Tv.Player.IsValid())) { J.Why = TEXT("you have the catering truck"); continue; }
		if ((S.bFuel && !FuelStowed(Tv)) || (S.Wet && !WaterStowed(Tv))) { J.Why = FString::Printf(TEXT("you have the %s"), S.Label); continue; }
		if (S.bDeicer && DeicerYou(J.StandX)) { J.Why = TEXT("you work with the de-icing truck"); continue; }
		if (SvcYours(Tv) || (S.bDeicer && (Tv.Player.IsValid() || !DeicerShut(Tv)))) { J.Why = FString::Printf(TEXT("you have the %s"), S.Label); continue; }
		const bool bHome = FVector::Dist2D(Tv.At, Tv.Home) < 200.f && FMath::Abs(FMath::FindDeltaAngleDegrees(Tv.Yaw, Tv.HomeYaw)) < 20.f;
		if (bHome && Tv.bUsed) { J.Why = FString::Printf(TEXT("the %s is being %s"), S.Label, S.bFuel || S.bDeicer || S.Wet == 1 ? TEXT("filled up") : S.Wet == 2 ? TEXT("emptied") : TEXT("emptied and restocked")); continue; }
		{ bool bOpen = false; for (const FTractor::FSvcDoor& D : Tv.SvcDoors) if (D.Now > 0.01f) bOpen = true; if (bOpen && Tv.Player.IsValid()) { J.Why = FString::Printf(TEXT("you are getting into the %s"), S.Label); continue; } }
		if (!bHome && !bTake) { TArray<FVector> W; if (!Apron(W, Tv.At, HomeMouth(Tv), &Tv) && !(S.bDeicer && DeicerGets(Ti))) { J.Why = FString::Printf(TEXT("the %s stands where it cannot be driven from - bring it back to the apron"), S.Label); continue; } }
		const FString Key = FString::Printf(TEXT("%s:%s%s"), S.Task, *J.Reg, (S.bStairs || S.bAmbu) && J.CtDoor ? TEXT(":2") : TEXT("")), What = FString::Printf(TEXT("%s %s"), J.Flight.IsEmpty() ? *J.Reg : *J.Flight, UStaffPeople::TaskName(S.Team));
		TArray<UStaffPeople::FTaken> Team;
		if (!Sp->AskTeam(Key, S.Team, J.When - FTimespan::FromMinutes(20.0 + 60.0 * J.Urgent), Tractors[Ti].At, What, Team)) { J.Why = Sp->WaitsFor(Key); continue; }
		// (more of them, as many as no other waiting job needs)
		while (Team.Num() && Team.Num() < S.MaxPeople) { UStaffPeople::FTaken X; if (!Sp->AskExtra(Team.Last().Duty, Tractors[Ti].At, What, X)) break; Team.Add(X); }
		TArray<FSvcMan> Men;
		for (const UStaffPeople::FTaken& X : Team)
		{
			FSvcMan M; M.Ci = G->Enlist(X.A.Get(), X.Id, UStaffPeople::DutyName(X.Duty)); if (M.Ci == INDEX_NONE) continue;
			G->Crew[M.Ci].bGse = true; M.Seat = Men.Num(); Men.Add(M);
		}
		if (Men.Num() < FMath::Min(2, S.MaxPeople)) { for (const FSvcMan& M : Men) G->Discharge(M.Ci); J.Why = TEXT("no place for more people"); continue; }
		J.Men = Men; if (Tractors[Ti].bSpare) ADP_LOG(TEXT("GSE: %s is served with the bought vehicle %s from the vehicle area"), *J.Reg, *Tractors[Ti].Name);
		J.Slow = UStaffPeople::SlowOf(GetWorld(), Team);   // (beginners: their fuelling, draining and cleaning takes longer - to-do 301)
		J.Ti = Ti; J.Phase = 1; J.Why.Reset(); Tractors[Ti].Job = EJob::Boarding; (bTake ? Take : Start).Add(Jk);
	}
	// (why another vehicle's job waits where you have bought one of its kind: once for each reason)
	for (const int32 Jk : Order)
		if (FSvcJob& J = SvcJobs[Jk]; J.Phase == 0 && !SvSpec(J.Svc).bStairs && J.Why != J.WhyLog && Tractors.ContainsByPredicate([&](const FTractor& T) { return T.bSpare && !T.bAway && T.Svc == J.Svc; }))
		{ J.WhyLog = J.Why; if (!J.Why.IsEmpty()) ADP_LOG(TEXT("GSE: the %s for %s (stand x %.0f) waits: %s"), SvSpec(J.Svc).Label, *J.Reg, J.StandX, *J.Why); }
	// (why a pair of stairs waits: once for each reason)
	for (const int32 Jk : Ordered)
		if (FSvcJob& J = SvcJobs[Jk]; J.Phase == 0 && J.Why != J.WhyLog) { J.WhyLog = J.Why; if (!J.Why.IsEmpty()) ADP_LOG(TEXT("GSE: the passenger stairs for %s (stand x %.0f, %s door) wait: %s"), *J.Reg, J.StandX, J.CtDoor ? TEXT("rear") : TEXT("front"), *J.Why); }
	for (const int32 Job : Start) SvcStart(Job);
	for (const int32 Job : Take) StairsTake(Job);
	for (auto It = SvcJobs.CreateIterator(); It; ++It) if (It.Value().Phase == 9) It.RemoveCurrent();
}

// ------------------------------------------------------------------ in and out

TFunction<void(float, float, FDriverPose&)> AGSE::SvcSeatFn(int32 Ti, int32 Seat) const
{
	if (Tractors[Ti].Svc == INDEX_NONE) return SeatFn(Ti);   // (the belt loader: one seat)
	const FServiceSpec& S = SvSpec(Tractors[Ti].Svc); const int32 c = Seat - 1 - S.Seats.Num();
	if (!S.Seats.IsValidIndex(Seat - 1) && !S.Cab.IsValidIndex(c)) return SeatFn(Ti);
	if (S.bDeicer && S.Cab.IsValidIndex(c)) return DeicerSeatFn(Ti);
	const FVector H = SvcP(Tractors[Ti], S.Cab.IsValidIndex(c) ? S.Cab[c].Seat : S.Seats[Seat - 1]) + SvUp * 10.f;
	return [this, Ti, H](float, float PH, FDriverPose& P)
	{
		const FTractor& T = Tractors[Ti];
		P = FDriverPose(); P.Facing = FRotator(0.f, T.Yaw, 0.f).Vector(); P.Pelvis = TW(T, H); P.Lean = -5.f;
		P.Foot[0] = TW(T, FVector(H.X + 50.f, H.Y - 11.f, T.KFloor)); P.Foot[1] = TW(T, FVector(H.X + 50.f, H.Y + 11.f, T.KFloor));
		P.bHand[0] = P.bHand[1] = true; P.Hand[0] = TW(T, H + FVector(30.f, -12.f, 4.f)); P.Hand[1] = TW(T, H + FVector(30.f, 12.f, 4.f)); P.Grip[0] = P.Grip[1] = 0.25f;
	};
}

TFunction<void(float, float, FDriverPose&)> AGSE::SvcClimbFn(int32 Ti, int32 Seat, bool bIn) const
{
	// through the crew's door: the step, up, along in front of the row to the seat, turned and down onto it
	const FTractor& T0 = Tractors[Ti]; const FServiceSpec& S = SvSpec(T0.Svc);
	if (IsTall(T0) || S.bStairs || S.bAmbu) return SvcClimbAny(Ti, Seat, bIn);   // (a truck's cab: the driver's two steps, mirrored)
	const FVector Stand = SvcP(T0, S.Doors[0].Stand), Step = SvcP(T0, *(FString(TEXT("IK_Step_")) + S.Doors[0].Prefix)), H = SvcP(T0, S.Seats[Seat - 1]);
	const float Sg = Stand.Y >= 0.f ? -1.f : 1.f;   // (in: to the left from a right door)
	const int32 Hs = Sg < 0.f ? 1 : 0;              // (the hand on the opening's front edge)
	return [this, Ti, Seat, bIn, Stand, Step, H, Sg, Hs](float K0, float PH, FDriverPose& P)
	{
		const FTractor& T = Tractors[Ti]; const float K = bIn ? K0 : 1.f - K0;
		const FVector In = FRotator(0.f, T.Yaw + 90.f * Sg, 0.f).Vector(), Fwd = FRotator(0.f, T.Yaw, 0.f).Vector();
		const FVector Edge = TW(T, FVector(Step.X + 22.f, Step.Y, 150.f));
		auto Stoop = [&](const FVector& A, float Lean) { FDriverPose Q = ADPPose::Standing(TW(T, A), In, PH); Q.Pelvis.Z -= 16.f; Q.Lean = Lean; return Q; };
		auto Key = [&](int32 i)
		{
			FDriverPose Q;
			switch (i)
			{
			case 0: Q = ADPPose::Standing(TW(T, Stand), In, PH); break;
			case 1:
				Q = ADPPose::Standing(TW(T, FVector(Step.X, Step.Y - Sg * 30.f, 0.f)), In, PH); Q.Pelvis = TW(T, FVector(Step.X, Step.Y - Sg * 22.f, PH + 12.f)); Q.Lean = 14.f;
				Q.Foot[1 - Hs] = TW(T, Step + FVector(-8.f, 0.f, 0.f)); Q.Foot[Hs] = TW(T, FVector(Step.X + 10.f, Step.Y - Sg * 45.f, 0.f));
				Q.bHand[Hs] = true; Q.Hand[Hs] = Edge; Q.Grip[Hs] = 0.8f; break;
			case 2: Q = Stoop(FVector(Step.X + 4.f, Step.Y + Sg * 14.f, T.KFloor), 24.f); Q.bHand[Hs] = true; Q.Hand[Hs] = Edge; Q.Grip[Hs] = 0.6f; break;
			case 3: Q = Stoop(FVector(H.X + 59.f, (H.Y + Step.Y) * 0.5f, T.KFloor), 20.f); break;
			case 4: Q = Stoop(FVector(H.X + 52.f, H.Y, T.KFloor), 22.f); Q.Facing = (In * 0.15f + Fwd).GetSafeNormal2D(); Q.Pelvis = TW(T, FVector(H.X + 34.f, H.Y, T.KFloor + PH - 26.f)); break;
			default: SvcSeatFn(Ti, Seat)(1.f, PH, Q); break;
			}
			return Q;
		};
		const float X = K * 5.f; const int32 i = FMath::Clamp(FMath::FloorToInt(X), 0, 4);
		P = ADPPose::Lerp(Key(i), Key(i + 1), FMath::SmoothStep(0.f, 1.f, X - i));
	};
}

void AGSE::SvcDoor(int32 Ci, int32 Ti, int32 Door, bool bOpen)
{
	// the hand to the handle, the door moved (shutting: where the handle is now)
	const FServiceDoor D = SvSpec(Tractors[Ti].Svc).Doors[Door]; const FTractor& T0 = Tractors[Ti];
	const FVector Stand = SvcP(T0, D.Stand), H0 = SvcP(T0, D.Handle), Piv = SvcP(T0, D.Pivot);
	const FVector HO = D.bSlide ? H0 + FVector(-130.f, Piv.Y >= 0.f ? 12.5f : -12.5f, 0.f) : Piv + FRotator(0.f, D.Deg, 0.f).RotateVector(H0 - Piv);
	// (a slid-back door's handle is 1.3 m behind: beside it; a swung leaf's free edge: from between the two leaves)
	const FVector At = bOpen ? Stand : D.bSlide ? Stand + FVector(-105.f, 0.f, 0.f) : FVector(HO.X - 22.f, HO.Y + (Piv.Y > 0.f ? -45.f : 45.f), 0.f), Hand = bOpen ? H0 : HO;
	WalkTo(Ci, [this, Ti, At] { return TW(Tractors[Ti], At); }, 15.f);
	PoseAct(Ci, [this, Ti, At, Hand](float K, float PH, FDriverPose& P) { const FTractor& T = Tractors[Ti]; P = ADPPose::Reach(TW(T, At), SvFace(TW(T, At), TW(T, Hand)), 1, TW(T, Hand), 0.8f, PH, FMath::Sin(PI * K)); }, 1.1f);
	Do(Ci, [this, Ti, Door, bOpen] { FTractor& T = Tractors[Ti]; T.SvcDoors[Door].Want = bOpen ? 1.f : 0.f; if (bOpen) Sound(*T.SndDoorOpen, TW(T, T.SvcDoors[Door].Piv)); });
	WaitFor(Ci, [this, Ti, Door](float E) { const FTractor::FSvcDoor& X = Tractors[Ti].SvcDoors[Door]; return E > 5.f || X.Now == X.Want; });
}

void AGSE::SvcBoard(int32 Job, int32 m)
{
	FSvcMan* M = SvcM(Job, m); if (!M) return;
	const int32 Ci = M->Ci, Ti = SvcJ(Job)->Ti;
	const FVector Stand = SvcP(Tractors[Ti], SvSpec(Tractors[Ti].Svc).Doors[0].Stand);
	// one after the other, the farthest seat first; the last one shuts the door from his seat
	ClaimSeat(Ci, Ti, m);
	WaitFor(Ci, [this, Job, m](float) { return SvcAll(Job, [m](const FSvcMan& X) { return X.Seat == 0 || X.Seat >= m || X.bSeated; }); });
	if (m == 1) SvcDoor(Ci, Ti, 0, true);
	WalkTo(Ci, [this, Ti, Stand] { return TW(Tractors[Ti], Stand); }, 15.f);
	ClaimSeat(Ci, Ti, m); Do(Ci, [this, Ci] { SeatTaken(Ci); });
	Do(Ci, [this, Ti] { Tractors[Ti].SvcDoors[0].Want = 1.f; });
	WaitFor(Ci, [this, Ti](float E) { return E > 5.f || Tractors[Ti].SvcDoors[0].Now > 0.99f; });
	PoseAct(Ci, SvcClimbFn(Ti, m, true), 5.f, true);
	Do(Ci, [this, Job, m, Ci, Ti]
	{
		if (ATugs* G = Tg()) G->Crew[Ci].Hold = SvcSeatFn(Ti, m);
		if (FSvcMan* X = SvcM(Job, m)) { X->bSeated = true; X->bOut = false; }
		if (SvcAll(Job, [](const FSvcMan& Y) { return Y.Seat == 0 || Y.bSeated; })) Tractors[Ti].SvcDoors[0].Want = 0.f;
	});
}

void AGSE::SvcAlight(int32 Job, int32 m)
{
	FSvcMan* M = SvcM(Job, m); if (!M) return;
	const int32 Ci = M->Ci, Ti = SvcJ(Job)->Ti;
	const FVector Off = SvcP(Tractors[Ti], SvSpec(Tractors[Ti].Svc).Doors[0].Stand);
	// the nearest to the door first
	WaitFor(Ci, [this, Job, m](float) { return SvcAll(Job, [m](const FSvcMan& X) { return X.Seat <= m || !X.bSeated; }); });
	Do(Ci, [this, Ti] { FTractor& T = Tractors[Ti]; if (T.SvcDoors[0].Want < 0.5f) Sound(*T.SndDoorOpen, TW(T, T.SvcDoors[0].Piv)); T.SvcDoors[0].Want = 1.f; });
	WaitFor(Ci, [this, Ti](float E) { return E > 4.f || Tractors[Ti].SvcDoors[0].Now > 0.99f; });
	Do(Ci, [this, Ci] { if (ATugs* G = Tg()) G->Crew[Ci].Hold = nullptr; });
	PoseAct(Ci, SvcClimbFn(Ti, m, false), 4.4f, true);
	Do(Ci, [this, Ci] { SeatLeft(Ci); });
	WalkTo(Ci, [this, Ti, Off, m] { return TW(Tractors[Ti], Off + FVector(70.f * m, Off.Y >= 0.f ? 70.f : -70.f, 0.f)); }, 30.f);
	Do(Ci, [this, Job, m] { if (FSvcMan* X = SvcM(Job, m)) { X->bSeated = false; X->bOut = true; } });
	// (the last one out shuts it)
	if (m == 1) SvcDoor(Ci, Ti, 0, false);
}

// ------------------------------------------------------------------ there

void AGSE::SvcStart(int32 Job)
{
	FSvcJob* J = SvcJ(Job); if (!J) return;
	if (HallOf(J->StandX)) { HallStart(Job); return; }   // (a hangar hall's own stair)
	const int32 Ti = J->Ti; FTractor& T = Tractors[Ti];
	bWorked = true;
	T.Driver = J->Men[0].Ci; T.JobT = 0.f; T.StandX = J->StandX; T.Key = J->Flight.IsEmpty() ? J->Reg : J->Flight;
	ADP_LOG(TEXT("GSE: the %s to %s at stand x %.0f with %d people"), *T.Name, *T.Key, T.StandX, J->Men.Num());
	for (int32 m = 0; m < J->Men.Num(); ++m)
	{
		const int32 Ci = J->Men[m].Ci;
		HiredWay(Ci, T.At, 0.f);
		if (m > 0) { SvcBoard(Job, m); continue; }
		ClimbIn(Ci, Ti, [this, Job] { if (FSvcMan* X = SvcM(Job, 0)) X->bSeated = true; });
		WaitFor(Ci, [this, Job, Ti](float) { return SvcAll(Job, [](const FSvcMan& X) { return X.bSeated; }) && Tractors[Ti].SvcDoors[0].Now < 0.01f; });
		Do(Ci, [this, Job, Ti]
		{
			FTractor& V = Tractors[Ti]; Motor(V, true);
			if (!V.bUsed) { SvcApron(Job); return; }
			// (left somewhere else with full bags in it: to its box first, exchanged there, shut)
			V.Job = EJob::Out;
			SvcDriveHome(Job, [this, Job, Ti]
			{
				const double Go = GetWorld()->GetTimeSeconds() + 30.0;
				Tractors[Ti].Until = [this, Go] { return GetWorld()->GetTimeSeconds() > Go; };
				Tractors[Ti].AfterUntil = [this, Job, Ti] { SvcRestock(Tractors[Ti]); SvcApron(Job); };
			});
		});
	}
}

void AGSE::SvcApron(int32 Job)
{
	FSvcJob* J = SvcJ(Job); if (!J) return;
	const int32 Ti = J->Ti; FTractor& T = Tractors[Ti];
	const FServiceSpec& Sv = SvSpec(J->Svc);
	if (Sv.bDeicer) { DeicerApron(Job); return; }
	if (Sv.bMaint && ATugs::SideOf(T.At.Y) == 2)
	{
		// (a maintenance van on the hangars' side: over the runway only at the tows' crossing, held short until it is clear)
		FVector2f Cs, Cn; if (!AHangarTow::Crossing(GetWorld(), Cs, Cn)) { RetryIn(Ti, 15.f, [this, Job] { SvcApron(Job); }); return; }
		VanCross(Ti, Plan(Cs.X, Cs.Y - 25.f), [this, Job] { SvcApron(Job); }); return;
	}
	// (one at a time on the aircraft's right, between its wing and the next one's)
	if (Sv.Wet && T.Job != EJob::Out && !WetMay(Job)) return;   // (its turn under the tail; asked again)
	if (Sv.Lat < 0.f && !Sv.Wet && T.Job != EJob::Out && SvcSideBusy(Ti, J->StandX)) { RetryIn(Ti, 6.f, [this, Job] { SvcApron(Job); }); return; }
	// (the front right door: the caterers' or the ambulift's, whoever is first; the other one keeps out of the lane meanwhile)
	if (Sv.bCater && T.Job != EJob::Out && AmbuAtFront(J->StandX, true)) { RetryIn(Ti, 8.f, [this, Job] { SvcApron(Job); }); return; }
	if (Sv.bAmbu && T.Job != EJob::Out && (CaterAtFront(J->StandX) || CaterRear(J->StandX))) { RetryIn(Ti, 8.f, [this, Job] { SvcApron(Job); }); return; }
	T.Job = EJob::Out;
	float S = 0.f, N = 0.f, Sp = 36.f; StandGeo(J->StandX, S, N, Sp);
	TArray<FVector> W;
	if (FVector::Dist2D(T.At, T.Home) < 200.f && FMath::Abs(FMath::FindDeltaAngleDegrees(T.Yaw, T.HomeYaw)) < 20.f) HomeOut(T, W, PlanT(S, S, N));
	const float X = S + (Sv.InR > 0.f ? Sv.InLat : Sv.Wet ? Sv.Lat + 2.f * T.KTurnR / 100.f : Sv.Lat), Xp = S + Sv.Lat, Y1 = N + Sv.Far + 6.f, Y2 = N + Sv.Aft;
	const FVector From = W.Num() ? W.Last() : T.At;
	if (!Apron(W, From, PlanT(S, X, Y1), &T)) { RetryIn(Ti, 8.f, [this, Job] { SvcApron(Job); }); return; }
	Go(T, MoveTemp(W), false, [this, Job, Ti, S, N, X, Xp, Y1, Y2]
	{
		const FVector Nose = PlanT(S, S, N);
		if (SvSpec(Tractors[Ti].Svc).Wet)
		{
			// (nothing moving where it turns round; not longer than a minute for that)
			Tractors[Ti].Until = [this, Nose, Ti, Mid = PlanT(S, S + 6.f, N + 42.f), T0 = GetWorld()->GetTimeSeconds()]
			{
				if (PlaneNear(Nose, 6000.f)) return false;
				if (GetWorld()->GetTimeSeconds() - T0 < 60.0) for (int32 o = 0; o < Tractors.Num(); ++o) if (o != Ti && Tractors[o].M.IsValid() && Tractors[o].Speed > 1.f && FVector::Dist2D(Tractors[o].At, Mid) < 1500.f) return false;
				return true;
			};
			Tractors[Ti].AfterUntil = [this, Job] { WetIn(Job); };
			return;
		}
		Tractors[Ti].Until = [this, Nose, Ti, Sx = Tractors[Ti].StandX, T0 = GetWorld()->GetTimeSeconds()] { if (SvSpec(Tractors[Ti].Svc).bStairs && GetWorld()->GetTimeSeconds() - T0 < 120.0 && !StairsLane(Ti, Sx)) return false; return !PlaneNear(Nose, 6000.f) && !((SvSpec(Tractors[Ti].Svc).bCater || SvSpec(Tractors[Ti].Svc).bAmbu) && SvcSideBusy(Ti, Sx)) && !(SvSpec(Tractors[Ti].Svc).bCater && AmbuAtFront(Sx, true)) && !(SvSpec(Tractors[Ti].Svc).bAmbu && CaterAtFront(Sx)); };
		Tractors[Ti].AfterUntil = [this, Job, Ti, S, N, X, Xp, Y1, Y2]
		{
			TArray<FVector> W2; const FServiceSpec& Sq = SvSpec(Tractors[Ti].Svc);
			if (Sq.bCater || Sq.bAmbu) { if (FSvcJob* Jw = SvcJ(Job)) { CaterIn(*Jw, Sq.bAmbu ? 0 : Jw->CtDoor, Y1, W2); Jw->InWay = W2; } }
			else if (Sq.bStairs) { FSvcJob* Jw = SvcJ(Job); if (Jw && !StairsIn(*Jw, Y1, W2)) { ADP_WARN(TEXT("GSE: the passenger stairs do not go to %s: no aircraft there"), *Jw->Reg); Jw->Phase = 3; Tractors[Ti].Job = EJob::Back; SvcHome(Job); return; } }
			else if (Sq.InR > 0.f)
			{
				const float Dl = FMath::Abs(Sq.Lat - Sq.InLat) * 100.f, La = 2.f * Sq.InR / 100.f * FMath::Sin(FMath::Acos(1.f - Dl / (2.f * Sq.InR))), Ye = N + Sq.InAft - La - 0.1f;
				LegT(S, W2, X, Y1, 0.f, -1.f, X, N + Sq.InAft, 0.f, -1.f, Sq.InR); LegT(S, W2, X, N + Sq.InAft, 0.f, -1.f, Xp, Ye, 0.f, -1.f, Sq.InR); LegT(S, W2, Xp, Ye, 0.f, -1.f, Xp, Y2, 0.f, -1.f, Sq.InR);
				if (FSvcJob* Jw = SvcJ(Job)) Jw->InWay = W2;
			}
			else LegT(S, W2, X, Y1, 0.f, -1.f, X, Y2, 0.f, -1.f, Tractors[Ti].KTurnR);
			Go(Tractors[Ti], MoveTemp(W2), false, [this, Job] { SvcWork(Job); });
		};
	});
}

void AGSE::SvcWork(int32 Job)
{
	FSvcJob* J = SvcJ(Job); if (!J) return;
	J->Phase = 2; FTractor& T = Tractors[J->Ti]; T.Job = EJob::AtStand; Motor(T, false);
	J->Place = T.At; J->PlaceYaw = T.Yaw;
	if (J->bFetch)
	{
		// (fetched back after you had it: its crew go on with it)
		J->bFetch = false;
		ClimbOut(J->Men[0].Ci, J->Ti, [this, Job] { if (FSvcMan* X = SvcM(Job, 0)) { X->bSeated = false; X->bOut = true; } Later([this, Job] { SvcReturn(Job, 0); }); });
		Wait(J->Men[0].Ci, 0.5f);
		return;
	}
	ADP_LOG(TEXT("GSE: the %s parked beside %s"), *T.Name, *T.Key);
	if (SvSpec(J->Svc).bFuel) { FuelArrive(Job); SvcFuelWork(Job); return; }
	if (SvSpec(J->Svc).bCater) { CaterArrive(Job); CaterStage(Job); return; }
	if (SvSpec(J->Svc).bAmbu) { AmbuArrive(Job); AmbuStage(Job); return; }
	if (SvSpec(J->Svc).bStairs) { J->Stage = 0; StairsWork(Job); StairsHelper(Job); return; }
	if (SvSpec(J->Svc).Wet) { WetArrive(Job); WetWork(Job); return; }
	if (SvSpec(J->Svc).bMaint) { MaintAt(Job); return; }
	for (int32 m = 0; m < J->Men.Num(); ++m) if (!J->Men[m].bGone) SvcManAt(Job, m);
}

TFunction<void(float, float, FDriverPose&)> AGSE::SvcDeepFn(int32 Ti, const FVector& At, bool bIn)
{
	const FVector Rear(-375.f, 0.f, 0.f); const float Fl = Tractors[Ti].KFloor;
	return [this, Ti, At, Rear, Fl, bIn](float K0, float PH, FDriverPose& P)
	{
		// ground, the rear step, the load floor (bent under the door's head), along it
		const FTractor& T = Tractors[Ti]; const float X = (bIn ? K0 : 1.f - K0) * 4.f;
		const FVector Fw = FRotator(0.f, T.Yaw, 0.f).Vector();
		auto Key = [&](int32 i)
		{
			FDriverPose Q = ADPPose::Standing(TW(T, i == 0 ? Rear : i == 1 ? FVector(-345.f, 0.f, 0.f) : i == 2 ? FVector(-285.f, 0.f, Fl) : i == 3 ? FVector((At.X - 285.f) * 0.5f, At.Y * 0.5f, Fl) : At), Fw, PH);
			if (i == 1) { Q.Foot[0] = TW(T, FVector(-305.f, -10.f, 46.f)); Q.Pelvis = TW(T, FVector(-325.f, 0.f, PH + 14.f)); Q.Lean = 16.f; }
			if (i == 2) { Q.Pelvis.Z -= 14.f; Q.Lean = 22.f; Q.Foot[1] = TW(T, FVector(-305.f, 10.f, 46.f)); }
			return Q;
		};
		const int32 i = FMath::Clamp(FMath::FloorToInt(X), 0, 3);
		P = ADPPose::Lerp(Key(i), Key(i + 1), FMath::SmoothStep(0.f, 1.f, X - i));
	};
}

TFunction<void(float, float, FDriverPose&)> AGSE::SvcHandFn(int32 Ti, const FVector& At, const FVector& Place)
{
	return [this, Ti, At, Place](float K2, float PH, FDriverPose& P) { const FTractor& T = Tractors[Ti]; P = ADPPose::Reach(TW(T, At), SvFace(TW(T, At), TW(T, Place)), 1, TW(T, Place), 0.8f, PH, 1.f); P.Lean = 16.f; P = ADPPose::Lerp(ADPPose::Standing(TW(T, At), SvFace(TW(T, At), TW(T, Place)), PH), P, ADPPose::Ramp(K2)); };
}

void AGSE::SvcReach(int32 Ci, int32 Ti, int32 It, TFunction<void()> Pass)
{
	const FServiceItem K = SvSpec(Tractors[Ti].Svc).Items[It]; const FVector At = K.Stand, Rear(-375.f, 0.f, 0.f);
	const TFunction<void(float, float, FDriverPose&)> Hand = SvcHandFn(Ti, At, Tractors[Ti].SvcItems[It].Piv);
	WalkTo(Ci, [this, Ti, At, Rear, bDeep = K.bDeep] { return TW(Tractors[Ti], bDeep ? Rear : At); }, 12.f);
	if (K.bDeep) { WaitFor(Ci, [this, Ti](float E) { return E > 30.f || !CleanYouIn(Tractors[Ti]); }); PoseAct(Ci, SvcDeepFn(Ti, At, true), 4.f, true); }
	PoseAct(Ci, [Hand](float K2, float PH, FDriverPose& P) { Hand(K2 * 0.5f, PH, P); }, 0.9f); Do(Ci, MoveTemp(Pass)); PoseAct(Ci, [Hand](float K2, float PH, FDriverPose& P) { Hand(0.5f + K2 * 0.5f, PH, P); }, 0.8f);
	if (K.bDeep) PoseAct(Ci, SvcDeepFn(Ti, At, false), 4.f, true);
}

void AGSE::SvcTake(int32 Job, int32 m, bool bTake)
{
	// out of its place, or back into it: from the rear, or from inside (up over the rear step)
	FSvcMan* M = SvcM(Job, m); FSvcJob* J = SvcJ(Job); if (!M || !J) return;
	const int32 Ci = M->Ci, Ti = J->Ti; const FServiceSpec& Sv = SvSpec(J->Svc);
	const FVector Off(-420.f - 70.f * m, m % 2 ? 130.f : -130.f, 0.f);   // (clear of the back for the next one)
	if (!Sv.Take.IsValidIndex(m)) return;
	if (!bTake)
	{
		// back in the reverse order of taking (the last out first back), the full bag into the cage, then his kit onto its place
		WaitFor(Ci, [this, Job, m](float) { return SvcAll(Job, [m](const FSvcMan& X) { return X.Seat <= m || X.bStowed; }); });
		const int32 Put[2] = { M->Bag, M->Item };
		for (int32 k = 0; k < 2; ++k)
		{
			const int32 Pi = Put[k]; if (!Tractors[Ti].SvcItems.IsValidIndex(Pi) || CleanYours(Tractors[Ti], Pi)) continue;
			if (k == 1 && Tractors[Ti].SvcItems[Pi].Hold == 3) SvcKitHand(Ci, Ti, Pi, 3, 0);   // (the roll off its hip clip into the hand first)
			SvcReach(Ci, Ti, Pi, [this, Job, m, Ti, Pi, k]
			{
				FTractor::FSvcItem& I = Tractors[Ti].SvcItems[Pi]; I.Ci = INDEX_NONE; I.bShow = true; I.bMoved = true; I.Hold = 0; I.Fill = FVector::OneVector;
				if (FSvcMan* X = SvcM(Job, m)) { if (k == 0) X->Bag = INDEX_NONE; else X->Item = INDEX_NONE; }
			});
		}
		Do(Ci, [this, Job, m] { if (FSvcMan* X = SvcM(Job, m)) X->bStowed = true; });
		WalkTo(Ci, [this, Ti, Off] { return TW(Tractors[Ti], Off); }, 25.f);
		return;
	}
	int32 It = !bTake && Sv.Bring.IsValidIndex(m) && Sv.Bring[m] >= 0 ? Sv.Bring[m] : Sv.Take[m];
	// (kit you have, or carried for this one: nothing to take, nothing to put back)
	if (!bTake && Tractors[Ti].Cl && M->Item != INDEX_NONE && M->Item != It) It = M->Item;
	const bool bNone = bTake ? CleanYours(Tractors[Ti], It) : M->bNoKit && M->Item == INDEX_NONE;
	WaitFor(Ci, [this, Job, m, bTake](float) { return SvcAll(Job, [m, bTake](const FSvcMan& X) { return X.Seat >= m || (bTake ? X.Item != INDEX_NONE || X.bNoKit : X.bStowed); }); });   // (one at a time at the back)
	auto Pass = [this, Job, m, Ci, Ti, It, bTake]
	{
		if (CleanYours(Tractors[Ti], It)) { if (FSvcMan* X = SvcM(Job, m)) if (bTake) X->bNoKit = true; return; }
		FTractor::FSvcItem& I = Tractors[Ti].SvcItems[It];
		I.Ci = bTake ? Ci : INDEX_NONE; I.bShow = true; I.bMoved = true;
		if (FSvcMan* X = SvcM(Job, m)) if (!bTake || !X->bStowed) X->Item = bTake ? It : INDEX_NONE;
	};
	if (!bNone) SvcReach(Ci, Ti, It, Pass); else if (bTake) Do(Ci, [this, Job, m] { if (FSvcMan* X = SvcM(Job, m)) X->bNoKit = true; });
	if (!bTake) Do(Ci, [this, Job, m] { if (FSvcMan* X = SvcM(Job, m)) X->bStowed = true; });
	WalkTo(Ci, [this, Ti, Off] { return TW(Tractors[Ti], Off); }, 25.f);
}

void AGSE::SvcUp(int32 Job, int32 m, bool bUp)
{
	// the jetway's service stair: step by step, the left hand on the rail; its landing, the door, the tunnel, the aircraft's door
	FSvcMan* M = SvcM(Job, m); FSvcJob* J = SvcJ(Job); if (!M || !J) return;
	const int32 Ci = M->Ci, Jet = J->Jet;
	auto Rig = [this] { return AJetwayRigs::Get(GetWorld()); };
	auto StairPt = [this, Rig, Jet](bool bTop, float Out) { TArray<FVector> St; float Hw = 40.f; AJetwayRigs* R = Rig(); if (!R || !R->ServiceSteps(Jet, St, Hw)) return FVector(FVector::ZeroVector); const FVector Dn = SvFace(St.Last(), St[0]); return FVector(bTop ? St.Last() - Dn * Out : St[0] + Dn * Out); };
	auto DoorPt = [Rig, Jet](float Out) { FVector Md(0.f), O(0.f); AJetwayRigs* R = Rig(); if (R) R->ServiceDoorFrame(Jet, Md, O); return FVector(Md + O * Out); };
	auto CabPt = [Rig, Jet](float Fw) { FVector Md(0.f), F(0.f); AJetwayRigs* R = Rig(); if (R) R->CabView(Jet, Md, F); return FVector(Md + F * Fw); };
	auto Stair = [this, Ci, Jet, Rig](bool bUpward)
	{
		TArray<FVector> St0; float Hw0 = 40.f; AJetwayRigs* R0 = Rig(); const int32 Ns = R0 && R0->ServiceSteps(Jet, St0, Hw0) ? St0.Num() : 22;
		PoseAct(Ci, [this, Jet, Rig, bUpward](float K, float PH, FDriverPose& P)
		{
			TArray<FVector> St; float Hw = 40.f; AJetwayRigs* R = Rig(); if (!R || !R->ServiceSteps(Jet, St, Hw)) return;
			const int32 N = St.Num(); const FVector Dn = SvFace(St.Last(), St[0]), Face = bUpward ? -Dn : Dn;
			// (the place of step i; before the first: the ground, after the last: the landing)
			auto At = [&](int32 i) { if (i < 0) { FVector G = St[0] + Dn * (28.f * -i); G.Z = Plan(G.X / 100.f, -G.Y / 100.f).Z; return G; } return i >= N ? FVector(St[N - 1] - Dn * (28.f * (i - N + 1))) : St[i]; };
			// (one foot stands on step i, the other swings from i - 1 to i + 1; going down the same way backwards)
			const float U = (bUpward ? K : 1.f - K) * (N + 1) - 1.f; const int32 i = FMath::FloorToInt(U); const float F = U - i, Sm = FMath::SmoothStep(0.15f, 0.85f, F);
			const FVector Lt = ADPPose::LeftOf(Face); FVector Ft[2];
			for (int32 s = 0; s < 2; ++s)
			{
				const bool bStand = ((i & 1) == 0) == (s == 0);
				Ft[s] = (bStand ? At(i) : FMath::Lerp(At(i - 1), At(i + 1), Sm) + SvUp * (FMath::Sin(PI * Sm) * 9.f)) + Lt * (s == 0 ? 11.f : -11.f);
			}
			P = FDriverPose(); P.Facing = Face; P.Foot[0] = Ft[0]; P.Foot[1] = Ft[1]; P.Lean = bUpward ? 9.f : 2.f;
			const FVector Mid = FMath::Lerp(At(i), At(i + 1), F); P.Pelvis = FVector(Mid.X, Mid.Y, FMath::Min(Ft[0].Z, Ft[1].Z) + PH + 4.f);
			P.bHand[0] = true; P.Hand[0] = Mid + Lt * Hw + Face * 18.f + SvUp * 92.f; P.Grip[0] = 0.7f;   // (the right one carries)
		}, Ns * 0.62f, true);
	};
	// (one way at a time on it)
	auto Enter = [this, Ci, Jet](int8 Dir) { WaitFor(Ci, [this, Jet, Dir](float) { TPair<int8, int32>& U = SvcStairUse.FindOrAdd(Jet, TPair<int8, int32>(0, 0)); if (U.Value > 0 && U.Key != Dir) return false; U.Key = Dir; ++U.Value; return true; }); };
	auto Exit = [this, Ci, Jet] { Do(Ci, [this, Jet] { if (TPair<int8, int32>* U = SvcStairUse.Find(Jet)) U->Value = FMath::Max(0, U->Value - 1); }); };
	auto Level = [this, Ci](bool b) { Do(Ci, [this, Ci, b] { if (ATugs* G = Tg()) G->Crew[Ci].bUp = b; }); };
	auto Door = [this, Ci, Jet, Rig, DoorPt](bool bFromOut, bool bOpen)
	{
		PoseAct(Ci, [this, Ci, DoorPt, bFromOut](float K, float PH, FDriverPose& P)
		{
			// (standing where the walk ended, the left hand to the leaf's free side at handle height)
			const FVector H = DoorPt(bFromOut ? 6.f : -6.f), Out = (DoorPt(60.f) - DoorPt(0.f)).GetSafeNormal2D(); FVector St = DoorPt(bFromOut ? 62.f : -62.f);
			const ATugs* G = Tg(); St.Z = G && G->Crew[Ci].A.IsValid() ? G->Crew[Ci].A->GetActorLocation().Z : H.Z - 105.f;
			P = ADPPose::Reach(St, bFromOut ? -Out : Out, 0, FVector(H.X, H.Y, St.Z + 104.f), 0.7f, PH, FMath::Sin(PI * K));
		}, 0.9f);
		Do(Ci, [Rig, Jet, bOpen] { if (AJetwayRigs* R = Rig()) R->SetServiceDoor(Jet, bOpen); });
	};
	if (bUp)
	{
		Wait(Ci, 0.1f + 2.2f * m);   // (behind one another, not on one another's heels)
		Enter(1);
		WalkTo(Ci, [StairPt] { return StairPt(false, 130.f); }, 25.f); WalkTo(Ci, [StairPt] { return StairPt(false, 34.f); }, 12.f);
		Level(true); Stair(true);
		WalkTo(Ci, [StairPt] { return StairPt(true, 34.f); }, 20.f); WalkTo(Ci, [DoorPt] { return DoorPt(62.f); }, 15.f);
		Door(true, true); Wait(Ci, 1.4f);
		WalkTo(Ci, [DoorPt] { return DoorPt(-75.f); }, 20.f); Exit();
		WalkTo(Ci, [CabPt] { return CabPt(0.f); }, 40.f); WalkTo(Ci, [CabPt] { return CabPt(95.f); }, 25.f);
		// (an A320 with its own cabin: in, seen, row by row - SvcCabStart; any other type still has none (to-do 209): out of sight at the aircraft's door, as the passengers in the tunnel)
		Do(Ci, [this, Job, m, Ci] { if (SvcCabStart(Job, m)) return; if (ATugs* G = Tg()) if (AActor* A = G->Crew[Ci].A.Get()) A->SetActorHiddenInGame(true); if (FSvcMan* X = SvcM(Job, m)) X->bIn = true; });
		return;
	}
	Do(Ci, [this, Job, m, Ci] { if (FSvcMan* X = SvcM(Job, m)) X->bIn = false; if (ATugs* G = Tg()) if (AActor* A = G->Crew[Ci].A.Get()) A->SetActorHiddenInGame(false); });
	WalkTo(Ci, [CabPt] { return CabPt(0.f); }, 40.f); WalkTo(Ci, [DoorPt] { return DoorPt(-62.f); }, 15.f);
	Enter(2);
	Door(false, true); Wait(Ci, 1.4f);
	WalkTo(Ci, [DoorPt] { return DoorPt(62.f); }, 15.f); WalkTo(Ci, [StairPt] { return StairPt(true, 34.f); }, 12.f);
	Stair(false); Level(false); Exit();
	WalkTo(Ci, [StairPt] { return StairPt(false, 150.f); }, 25.f);
	Do(Ci, [this, Job, m, Jet, Rig] { if (FSvcMan* X = SvcM(Job, m)) X->bDown = true; if (SvcAll(Job, [](const FSvcMan& Y) { return Y.bDown; })) if (AJetwayRigs* R = Rig()) R->SetServiceDoor(Jet, false); });
}

#pragma region CabinCleaning
// The cleaners in an A320's own cabin (2026-11-30, owner: as in real life). In at L1 after the last passenger and the
// arriving crew are off (SvcManAt's wait), the team splits the rows into blocks, one each: the rear half works from the
// back forward, the front half from the front back. At each row they stand on the aisle facing the seats: per seat the
// pocket and the table (wiped), then the belt crossed. One aisle: never past or into one another - they wait behind.
// Rows done = rows really done. Then out along the aisle to the door and the usual way down (SvcUp(..., false)).
FVector AGSE::SvcCabAisle(const FSvcJob& J, int32 r) const
{
	FVector Sum(0.f); int32 Nn = 0; if (!J.CabRow.IsValidIndex(r)) return J.CabBase;
	const FString Rn = FString::FromInt(J.CabRow[r]);
	for (const FString& Sn : J.CabSeats) { FVector Pt; if (Sn.LeftChop(1) == Rn && ADPA320Cabin::SeatPoint(Sn, TEXT("AisleStand"), Pt)) { Sum += Pt; ++Nn; } }
	return Nn ? Sum / Nn : J.CabBase;
}

void AGSE::SvcCabSplice(int32 Ci, int32 N0)
{
	ATugs* G = Tg(); if (!G || !G->Crew.IsValidIndex(Ci)) return;
	TArray<ATugs::FCrewAct>& Q = G->Crew[Ci].Q; if (N0 >= Q.Num() || N0 < 1) return;
	TArray<ATugs::FCrewAct> Nw; for (int32 i = N0; i < Q.Num(); ++i) Nw.Add(MoveTemp(Q[i]));
	Q.SetNum(N0); Q.Insert(MoveTemp(Nw), 1);   // (index 0 is the act running now - the Do that queued them)
}

bool AGSE::SvcAisleFree(int32 Job, int32 m, float ToS)
{
	FSvcJob* J = SvcJ(Job); ATugs* G = Tg(); if (!J || !G || !J->CabPl.IsValid() || !J->CabPl->GetModelRoot() || !J->Men.IsValidIndex(m)) return true;
	const FTransform Rt = J->CabPl->GetModelRoot()->GetComponentTransform();
	auto SOf = [&](const FSvcMan& X, float& Out) { const AActor* A = G->Crew.IsValidIndex(X.Ci) ? G->Crew[X.Ci].A.Get() : nullptr; if (!A) return false; Out = FVector::DotProduct(Rt.InverseTransformPosition(A->GetActorLocation()), J->CabAx); return true; };
	float Me = 0.f; if (!SOf(J->Men[m], Me)) return true;
	// (in the way: between them and the point, or within 70 cm beyond it)
	auto InWay = [Me, ToS](float So) { return FMath::Abs(ToS - Me) < 10.f ? FMath::Abs(So - ToS) < 70.f : ToS > Me ? (So > Me + 10.f && So < ToS + 70.f) : (So < Me - 10.f && So > ToS - 70.f); };
	for (int32 o = 0; o < J->Men.Num(); ++o)
	{
		const FSvcMan& X = J->Men[o]; float So = 0.f;
		if (o == m || X.Cab != 1 || X.bGone || !SOf(X, So)) continue;
		if (InWay(So)) return false;
		if (J->CabRow.IsValidIndex(X.CabR)) { const float Sr = FVector::DotProduct(SvcCabAisle(*J, X.CabR), J->CabAx); if (FMath::Abs(Sr - So) > 20.f && InWay(Sr)) return false; }   // (on the way to their row)
	}
	return true;
}

bool AGSE::SvcCabStart(int32 Job, int32 m)
{
	FSvcJob* J = SvcJ(Job); FSvcMan* M = SvcM(Job, m); ATugs* G = Tg(); if (!J || !M || !G || !G->Crew.IsValidIndex(M->Ci)) return false;
	const int32 Ci = M->Ci; AActor* Me = G->Crew[Ci].A.Get(); if (!Me) return false;
	if (!J->bCabin)
	{
		// (the flight's own aircraft with a cabin, near the door they stand at - as APaxFlow::CabinPlane)
		ABabylonModel* Pl = nullptr;
		const FName Sim(*(TEXT("SIM/") + J->Reg)), Mov(*(TEXT("MOVE/") + J->Reg));
		for (TActorIterator<ABabylonModel> It(GetWorld()); It; ++It)
			if ((It->Tags.Contains(Sim) || It->Tags.Contains(Mov)) && It->Cabin && It->GetModelRoot() && FVector::Dist2D(It->GetActorLocation(), Me->GetActorLocation()) < 4000.f) { Pl = *It; break; }
		if (!Pl) { ADP_LOG(TEXT("GSE: %s has no cabin of its own - cleaner %d works out of sight at its door (to-do 209)"), *J->Reg, m); return false; }
		TArray<FString> Seats; ADPA320Cabin::SeatNumbers(Seats);
		TArray<int32> RowNo; for (const FString& Sn : Seats) { const int32 Rw = FCString::Atoi(*Sn.LeftChop(1)); if (Rw > 0) RowNo.AddUnique(Rw); }
		RowNo.Sort();
		if (RowNo.Num() < 2) { ADP_WARN(TEXT("GSE: the A320 cabin's seat file gives %d rows - %s cleaned out of sight"), RowNo.Num(), *J->Reg); return false; }
		J->CabSeats = MoveTemp(Seats); J->CabRow = MoveTemp(RowNo); J->CabSt.Init(0, J->CabRow.Num()); J->CabPl = Pl;
		const FVector F0 = SvcCabAisle(*J, 0), F1 = SvcCabAisle(*J, J->CabRow.Num() - 1);
		if ((F1 - F0).Size2D() < 100.f) { ADP_WARN(TEXT("GSE: the A320 cabin's aisle points of %s make no aisle - cleaned out of sight"), *J->Reg); J->CabRow.Reset(); return false; }
		J->CabBase = F0; J->CabAx = (F1 - F0).GetSafeNormal2D();
		// (the door's own spot on the aisle line: across from where they stand in the doorway)
		const FVector Dr = Pl->GetModelRoot()->GetComponentTransform().InverseTransformPosition(Me->GetActorLocation());
		J->CabDoor = F0 + J->CabAx * FVector::DotProduct(Dr - F0, J->CabAx); J->CabDoor.Z = F0.Z;
		J->bCabin = true; J->Rows = J->CabRow.Num(); J->RowsDone = 0; J->RowT = 0.f;
		ADP_LOG(TEXT("GSE: %s - the cleaners work in its cabin, %d rows (%d to %d), %d people"), *J->Reg, J->Rows, J->CabRow[0], J->CabRow.Last(), J->Men.Num());
	}
	if (!J->CabPl.IsValid() || !J->CabPl->GetModelRoot()) return false;
	M->bIn = true; M->Cab = 1; M->CabR = INDEX_NONE;
	const int32 N0 = G->Crew[Ci].Q.Num();
	const float Sd = FVector::DotProduct(J->CabDoor, J->CabAx); const FVector Dp = J->CabDoor;
	WaitFor(Ci, [this, Job, m, Sd](float) { return SvcAisleFree(Job, m, Sd); });
	ATugs::FCrewAct W; W.Kind = ATugs::FCrewAct::Walk; W.Stop = 10.f; W.Max = 70.f;
	W.To = [this, Job, Ci, Dp] { const FSvcJob* X = SvcJ(Job); ATugs* T = Tg(); if (X && X->CabPl.IsValid() && X->CabPl->GetModelRoot()) return X->CabPl->GetModelRoot()->GetComponentTransform().TransformPosition(Dp); return T && T->Crew[Ci].A.IsValid() ? T->Crew[Ci].A->GetActorLocation() : FVector::ZeroVector; };
	G->Crew[Ci].Q.Add(W);
	Do(Ci, [this, Job, m] { SvcCabRow(Job, m); });
	SvcCabSplice(Ci, N0);
	return true;
}

void AGSE::SvcCabRow(int32 Job, int32 m)
{
	FSvcJob* J = SvcJ(Job); FSvcMan* M = SvcM(Job, m); ATugs* G = Tg(); if (!J || !M || !G || !G->Crew.IsValidIndex(M->Ci)) return;
	const int32 Ci = M->Ci, N0 = G->Crew[Ci].Q.Num(), Jet = J->Jet; AActor* Me = G->Crew[Ci].A.Get();
	if (!Me || !J->CabPl.IsValid() || !J->CabPl->GetModelRoot())
	{
		// (the aircraft gone from under them: as before the cabin - out of sight at its door)
		ADP_WARN(TEXT("GSE: %s - the cabin is gone while cleaner %d works in it: out of sight at the door"), *J->Reg, m);
		if (Me) Me->SetActorHiddenInGame(true);
		M->Cab = 2; M->CabR = INDEX_NONE;
		if (Tractors.IsValidIndex(J->Ti)) for (FTractor::FSvcItem& I : Tractors[J->Ti].SvcItems) if (I.Ci == M->Ci && I.Hold == 2) { I.Hold = 0; I.bMoved = true; }   // (what they had laid down: with them)
		for (uint8& Rs : J->CabSt) if (Rs != 2) { Rs = 2; ++J->RowsDone; }
		return;
	}
	const FTransform Rt = J->CabPl->GetModelRoot()->GetComponentTransform();
	const float MyS = FVector::DotProduct(Rt.InverseTransformPosition(Me->GetActorLocation()), J->CabAx);
	auto WorldOf = [this, Job, Ci](const FVector& Root) -> TFunction<FVector()> { return [this, Job, Ci, Root] { const FSvcJob* X = SvcJ(Job); ATugs* T = Tg(); if (X && X->CabPl.IsValid() && X->CabPl->GetModelRoot()) return X->CabPl->GetModelRoot()->GetComponentTransform().TransformPosition(Root); return T && T->Crew[Ci].A.IsValid() ? T->Crew[Ci].A->GetActorLocation() : FVector::ZeroVector; }; };
	auto CabWalk = [G, Ci](TFunction<FVector()> To, float Stop, float Max) { ATugs::FCrewAct W; W.Kind = ATugs::FCrewAct::Walk; W.To = MoveTemp(To); W.Stop = Stop; W.Max = Max; G->Crew[Ci].Q.Add(W); };
	// the next row: their own block first, in their direction; then any row left that they reach without passing anyone
	const int32 Nr = J->CabRow.Num(), Nm = FMath::Max(1, J->Men.Num()), Bk = FMath::Clamp(Nm - 1 - m, 0, Nm - 1);
	const int32 Lo = Bk * Nr / Nm, Hi = (Bk + 1) * Nr / Nm; const bool bFwd = Bk >= (Nm + 1) / 2;   // (the first in take the rear blocks and work forward)
	auto RowS = [this, J](int32 r) { return float(FVector::DotProduct(SvcCabAisle(*J, r), J->CabAx)); };
	int32 Pick = INDEX_NONE; bool bLeft = false, bWait = false;
	for (int32 k = 0; k < Hi - Lo; ++k)
	{
		const int32 r = bFwd ? Hi - 1 - k : Lo + k; if (J->CabSt[r] != 0) continue;
		if (SvcAisleFree(Job, m, RowS(r))) Pick = r; else bWait = true;
		break;
	}
	if (Pick == INDEX_NONE && !bWait)
	{
		float Best = 1e9f;
		for (int32 r = 0; r < Nr; ++r)
		{
			if (J->CabSt[r] != 0) continue;
			bLeft = true;
			const float Sr = RowS(r); if (FMath::Abs(Sr - MyS) < Best && SvcAisleFree(Job, m, Sr)) { Best = FMath::Abs(Sr - MyS); Pick = r; }
		}
		bWait = Pick == INDEX_NONE && bLeft;
	}
	if (Pick == INDEX_NONE && bWait)
	{
		// (a row left to them, but someone stands between: they wait where they are)
		WaitFor(Ci, [](float E) { return E > 1.5f; });
		Do(Ci, [this, Job, m] { SvcCabRow(Job, m); });
		SvcCabSplice(Ci, N0); return;
	}
	if (Pick == INDEX_NONE)
	{
		// no row left: out along the aisle to the door, then into the doorway (the way down: SvcUp(..., false))
		M->CabR = INDEX_NONE;
		const float Sd = FVector::DotProduct(J->CabDoor, J->CabAx);
		WaitFor(Ci, [this, Job, m, Sd](float) { return SvcAisleFree(Job, m, Sd); });
		CabWalk(WorldOf(J->CabDoor), 10.f, 70.f);
		CabWalk([this, Jet] { FVector Md(0.f), F(0.f); if (AJetwayRigs* Rg = AJetwayRigs::Get(GetWorld())) Rg->CabView(Jet, Md, F); return FVector(Md + F * 95.f); }, 25.f, 90.f);
		Do(Ci, [this, Job, m] { if (FSvcMan* X = SvcM(Job, m)) X->Cab = 2; });
		SvcCabSplice(Ci, N0); return;
	}
	J->CabSt[Pick] = 1; M->CabR = Pick;
	const FVector Ar = SvcCabAisle(*J, Pick); const float SrP = RowS(Pick);
	WaitFor(Ci, [this, Job, m, SrP](float) { return SvcAisleFree(Job, m, SrP); });
	CabWalk(WorldOf(Ar), 8.f, 70.f);
	// (your hand has this one's kit: the row waits for it, two minutes after you last did something no longer - as the timer did)
	WaitFor(Ci, [this, Job, m](float)
	{
		const FSvcJob* X = SvcJ(Job); if (!X || !X->Men.IsValidIndex(m) || !Tractors.IsValidIndex(X->Ti)) return true;
		const FSvcClean* Cl = Tractors[X->Ti].Cl.Get(); const int32 Kt = SvSpec(X->Svc).Take.IsValidIndex(m) ? SvSpec(X->Svc).Take[m] : INDEX_NONE;
		return !(Cl && X->Men[m].bNoKit && Cl->IdleT < 120.f && Cl->Things.IsValidIndex(Kt) && (Cl->Things[Kt].State == FSvcClean::Hand || Cl->Things[Kt].State == FSvcClean::Laid));
	});
	// the seats: the left side aisle to window, then the right side aisle to window
	const FString Rn = FString::FromInt(J->CabRow[Pick]); TArray<FString> SL, SR;
	for (const FString& Sn : J->CabSeats) if (Sn.LeftChop(1) == Rn) (FChar::ToUpper(Sn[Sn.Len() - 1]) <= TEXT('C') ? SL : SR).Add(Sn);
	SL.Sort([](const FString& X, const FString& Y) { return X > Y; }); SR.Sort();
	TArray<FString> Seq = SL; Seq.Append(SR);
	const float Dur = SvRowSeconds * J->Slow / FMath::Max(1, Seq.Num());
	auto FaceTo = [this, Job, Ci, Ar](const FString& Sn, FVector& St, FVector& Face)
	{
		const FSvcJob* X = SvcJ(Job); ATugs* T = Tg(); FVector Hp;
		if (!X || !T || !X->CabPl.IsValid() || !X->CabPl->GetModelRoot() || !ADPA320Cabin::SeatPointWorld(X->CabPl.Get(), Sn, TEXT("Hips"), Hp)) return false;
		St = X->CabPl->GetModelRoot()->GetComponentTransform().TransformPosition(Ar); if (const AActor* A = T->Crew[Ci].A.Get()) St.Z = A->GetActorLocation().Z;
		Face = FVector(Hp - St).GetSafeNormal2D(); return !Face.IsNearlyZero();
	};
	// (turned from the aisle to the first side; later from one side to the other: never a snap)
	const FVector Walked = FVector(Rt.TransformVector(J->CabAx * (SrP >= MyS ? 1.f : -1.f))).GetSafeNormal2D();
	// their kit at the row: a bag off the roll (once), the caddy or the vacuum set down in the aisle - both hands free for the seats
	const FServiceSpec& Sk = SvSpec(J->Svc); const int32 Ti = J->Ti;
	const int32 Kd = Tractors[Ti].SvcItems.IsValidIndex(M->Item) && Tractors[Ti].SvcItems[M->Item].Ci == Ci && !CleanYours(Tractors[Ti], M->Item) ? KitKind(Sk.Items[M->Item].Part) : -1;
	const int32 Bg = Sk.Bring.IsValidIndex(m) ? Sk.Bring[m] : INDEX_NONE;
	const bool bBagger = M->Bag != INDEX_NONE || (Kd == 0 && Tractors[Ti].SvcItems.IsValidIndex(Bg) && !CleanYours(Tractors[Ti], Bg));
	if (bBagger && M->Bag == INDEX_NONE) SvcKitBag(Job, m, Ar, Walked);
	if (Kd == 1 || Kd == 2) SvcKitPut(Job, m, Ar, Walked, true);
	for (int32 k = 0; k < Seq.Num(); ++k)
	{
		if (k == 0 || (k == SL.Num() && SL.Num() > 0))
		{
			const FString Was = k == 0 ? FString() : Seq[k - 1], Nx = Seq[k];
			PoseAct(Ci, [FaceTo, Was, Nx, Walked](float K, float PH, FDriverPose& P)
			{
				FVector St, F1, St0, F0 = Walked; if (!FaceTo(Nx, St, F1)) return;
				if (!Was.IsEmpty()) FaceTo(Was, St0, F0);
				const float A0 = F0.Rotation().Yaw, A1 = F1.Rotation().Yaw;
				const float Yw = A0 + FRotator::NormalizeAxis(A1 - A0) * FMath::SmoothStep(0.f, 1.f, K);
				P = ADPPose::Standing(St, FRotator(0.f, Yw, 0.f).Vector(), PH);
			}, 0.9f, true);
		}
		const FString Sn = Seq[k];
		if (bBagger)
		{
			// (the bag held open in the left hand by the seat; the right: the seat pocket emptied into it, the table wiped, the belt crossed)
			PoseAct(Ci, [this, Job, FaceTo, Sn](float K, float PH, FDriverPose& P)
			{
				const FSvcJob* X = SvcJ(Job); FVector St, Face, Tr, Bu; if (!X || !X->CabPl.IsValid() || !FaceTo(Sn, St, Face)) return;
				const ABabylonModel* Pl = X->CabPl.Get();
				if (!ADPA320Cabin::SeatPointWorld(Pl, Sn, TEXT("TrayLatch"), Tr) || !ADPA320Cabin::SeatPointWorld(Pl, Sn, TEXT("Buckle"), Bu)) return;
				const FVector Lt = ADPPose::LeftOf(Face), Bag = St + SvUp * 78.f + Lt * 32.f + Face * 5.f, Mouth = Bag + SvUp * 8.f - Lt * 6.f, Pk = Tr - SvUp * 24.f;
				FVector H = K < 0.22f ? Pk : K < 0.32f ? FMath::Lerp(Pk, Mouth, FMath::SmoothStep(0.22f, 0.32f, K)) : K < 0.40f ? FMath::Lerp(Mouth, Tr, FMath::SmoothStep(0.32f, 0.40f, K))
					: K < 0.72f ? FVector(Tr + Lt * (FMath::Sin(K * 40.f) * 7.f)) : FMath::Lerp(Tr, Bu, FMath::SmoothStep(0.72f, 0.88f, K));
				const FVector Off = H - St; const FVector Fl(Off.X, Off.Y, 0.f); const float Ln = Fl.Size();
				if (Ln > 80.f) H = St + Fl / Ln * 80.f + FVector(0.f, 0.f, Off.Z);
				const float E = FMath::SmoothStep(0.f, 0.15f, K) * (1.f - FMath::SmoothStep(0.85f, 1.f, K));
				P = ADPPose::Stoop(St, Face, 1, H, 0.6f, PH, E);
				P.bHand[0] = true; P.Hand[0] = FMath::Lerp(St + SvUp * 70.f + Lt * 24.f, Bag, E); P.Grip[0] = 0.9f;
			}, Dur);
			Do(Ci, [this, Job, m, Ti]
			{
				FSvcMan* X = SvcM(Job, m); if (!X || !Tractors[Ti].SvcItems.IsValidIndex(X->Bag)) return;
				++X->BagSeats; const int32 Ln = SvLiner(Tractors[Ti], m, X->Ci); const float Fu = FMath::Min(1.f, X->BagSeats / 60.f);
				if (Ln != INDEX_NONE) { FTractor::FSvcItem& E = Tractors[Ti].SvcItems[Ln]; E.Fill = FMath::Lerp(FVector::OneVector, SvLinerFull, Fu); E.bMoved = true; }   // (the open bag rounder and lower with every seat)
				else { FTractor::FSvcItem& B = Tractors[Ti].SvcItems[X->Bag]; B.Fill = FMath::Lerp(FVector(0.75f, 0.3f, 0.85f), FVector::OneVector, Fu); B.bMoved = true; }   // (fuller with every seat)
			});
			continue;
		}
		PoseAct(Ci, [this, Job, FaceTo, Sn](float K, float PH, FDriverPose& P)
		{
			const FSvcJob* X = SvcJ(Job); FVector St, Face, Tr, Bu, Hp; if (!X || !X->CabPl.IsValid() || !FaceTo(Sn, St, Face)) return;
			const ABabylonModel* Pl = X->CabPl.Get();
			if (!ADPA320Cabin::SeatPointWorld(Pl, Sn, TEXT("TrayLatch"), Tr) || !ADPA320Cabin::SeatPointWorld(Pl, Sn, TEXT("Buckle"), Bu) || !ADPA320Cabin::SeatPointWorld(Pl, Sn, TEXT("Hips"), Hp)) return;
			// (the pocket and the table first, wiped side to side; then the belt crossed on the seat)
			const FVector Lt = ADPPose::LeftOf(Face);
			FVector H = K < 0.55f ? FVector(Tr + Lt * (FMath::Sin(K * 40.f) * 7.f)) : FMath::Lerp(Tr, Bu, FMath::SmoothStep(0.55f, 0.72f, K));
			// (from the aisle: an arm's length into the row, no further - the window seat leaned to, not walked into)
			const FVector Off = H - St; const FVector Fl(Off.X, Off.Y, 0.f); const float Ln = Fl.Size();
			if (Ln > 80.f) H = St + Fl / Ln * 80.f + FVector(0.f, 0.f, Off.Z);
			const int32 Side = FVector::DotProduct(Hp - St, Lt) > 0.f ? 0 : 1;
			const float E = FMath::SmoothStep(0.f, 0.15f, K) * (1.f - FMath::SmoothStep(0.85f, 1.f, K));
			P = ADPPose::Stoop(St, Face, Side, H, 0.6f, PH, E);
		}, Dur);
	}
	// (the vacuum along the row's floor and the aisle; the caddy or the vacuum taken up again before moving on)
	if (Kd == 2) SvcKitVac(Job, m, Ar, Walked, SL, SR, Dur);
	if (Kd == 1 || Kd == 2) SvcKitPut(Job, m, Ar, Walked, false);
	Do(Ci, [this, Job, m, Pick]
	{
		FSvcJob* X = SvcJ(Job); if (!X || !X->CabSt.IsValidIndex(Pick)) return;
		if (X->CabSt[Pick] != 2) { X->CabSt[Pick] = 2; ++X->RowsDone; }
		if (FSvcMan* Y = SvcM(Job, m)) Y->CabR = INDEX_NONE;
		if (X->RowsDone % 5 == 0 || X->RowsDone >= X->Rows) ADP_LOG(TEXT("GSE: %s cabin - row %d cleaned by cleaner %d, %d of %d rows done"), *X->Reg, X->CabRow[Pick], m, X->RowsDone, X->Rows);
	});
	Do(Ci, [this, Job, m] { SvcCabRow(Job, m); });
	SvcCabSplice(Ci, N0);
}

bool AGSE::SvcCabSt(int32 Job, int32 Ci, const FVector& Ar, FVector& St) const
{
	// (the aisle spot of a row, in the world, at their feet)
	const FSvcJob* J = SvcJobs.Find(Job); const ATugs* G = Tg();
	if (!J || !G || !G->Crew.IsValidIndex(Ci) || !J->CabPl.IsValid() || !J->CabPl->GetModelRoot()) return false;
	St = J->CabPl->GetModelRoot()->GetComponentTransform().TransformPosition(Ar);
	if (const AActor* A = G->Crew[Ci].A.Get()) St.Z = A->GetActorLocation().Z;
	return true;
}

void AGSE::SvcKitHand(int32 Ci, int32 Ti, int32 It, uint8 From, uint8 To, int32 Swap)
{
	// from one hand (or the hip clip) into the other, the two hands meeting at it - never a jump. Swap: the item in the
	// first hand that becomes It where the hands meet (the open bag tied: the full bag), put away unseen
	auto Meet = [this, Ci, From, To](float K, float PH, FDriverPose& P)
	{
		const ATugs* G = Tg(); const AActor* A = G && G->Crew.IsValidIndex(Ci) ? G->Crew[Ci].A.Get() : nullptr; if (!A) return;
		const FVector At = A->GetActorLocation(), F = A->GetActorForwardVector().GetSafeNormal2D(), L = ADPPose::LeftOf(F);
		const FVector Hip = At + SvUp * (PH - 12.f) - L * 23.f, Mid = At + SvUp * (PH + 8.f) + F * 30.f;
		const float E = FMath::Sin(PI * K);
		if (From == 3 || To == 3) P = ADPPose::Reach(At, F, 1, Hip, 0.8f, PH, E);
		else P = ADPPose::Both(At, F, Mid + L * 5.f, Mid - L * 5.f, 0.8f, PH, E);
	};
	PoseAct(Ci, [Meet](float K, float PH, FDriverPose& P) { Meet(K * 0.5f, PH, P); }, 0.5f);
	Do(Ci, [this, Ti, It, Ci, To, Swap]
	{
		if (!Tractors.IsValidIndex(Ti) || !Tractors[Ti].SvcItems.IsValidIndex(It)) return;
		if (Tractors[Ti].SvcItems.IsValidIndex(Swap) && Tractors[Ti].SvcItems[Swap].Ci == Ci) { FTractor::FSvcItem& W = Tractors[Ti].SvcItems[Swap]; W.Ci = INDEX_NONE; W.Hold = 0; W.bShow = false; W.bMoved = true; W.Fill = FVector::OneVector; }
		FTractor::FSvcItem& I = Tractors[Ti].SvcItems[It]; I.Ci = Ci; I.Hold = To; I.bShow = I.bMoved = true;
	});
	PoseAct(Ci, [Meet](float K, float PH, FDriverPose& P) { Meet(0.5f + K * 0.5f, PH, P); }, 0.5f);
}

void AGSE::SvcKitPut(int32 Job, int32 m, const FVector& Ar, const FVector& Walked, bool bPut)
{
	// the caddy down on the aisle floor beside the row (squatted to); the vacuum stood up there - and picked up again before moving on
	FSvcJob* J = SvcJ(Job); FSvcMan* M = SvcM(Job, m); if (!J || !M) return;
	const int32 Ci = M->Ci, Ti = J->Ti, It = M->Item;
	if (!Tractors[Ti].SvcItems.IsValidIndex(It) || Tractors[Ti].SvcItems[It].Ci != Ci || CleanYours(Tractors[Ti], It)) return;
	const TCHAR* Part = SvSpec(J->Svc).Items[It].Part; const int32 Kd = KitKind(Part); if (Kd != 1 && Kd != 2) return;
	const TSharedRef<FVector> F0 = MakeShared<FVector>(FVector::ZeroVector);
	auto Pose = [this, Job, Ci, Ar, Walked, Kd, F0](float K, float PH, FDriverPose& P)
	{
		FVector St; if (!SvcCabSt(Job, Ci, Ar, St)) return;
		const ATugs* G = Tg(); const AActor* A = G ? G->Crew[Ci].A.Get() : nullptr;
		if (F0->IsNearlyZero() && A) *F0 = A->GetActorForwardVector().GetSafeNormal2D();   // (turned from where they faced: never a snap)
		const FVector Fa = F0->IsNearlyZero() ? Walked : *F0;
		const float Y0 = Fa.Rotation().Yaw, Y1 = Walked.Rotation().Yaw;
		const FVector Face = FRotator(0.f, Y0 + FRotator::NormalizeAxis(Y1 - Y0) * FMath::SmoothStep(0.f, 0.35f, K), 0.f).Vector();
		const FVector Hp = St + Walked * 45.f + SvUp * (Kd == 1 ? 34.f : 74.5f);
		const float E = FMath::SmoothStep(0.25f, 1.f, K);
		if (Kd == 1) { P = ADPPose::Squat(St, Face, Hp, PH, E); P.bHand[0] = false; P.Hand[1] = FMath::Lerp(P.Hand[1], Hp, E); }   // (the right hand on the caddy's handle)
		else P = ADPPose::Reach(St, Face, 1, Hp, 0.8f, PH, E);
	};
	// (down: the hand to the floor spot; up again: from it)
	PoseAct(Ci, [Pose](float K, float PH, FDriverPose& P) { Pose(K, PH, P); }, 1.1f);
	Do(Ci, [this, Job, m, Ti, It, Ci, Ar, Walked, Kd, Part, bPut]
	{
		FTractor::FSvcItem& I = Tractors[Ti].SvcItems[It]; FSvcMan* X = SvcM(Job, m); FVector St;
		if (!bPut) { I.Hold = 0; I.bMoved = true; return; }
		if (!X || !SvcCabSt(Job, Ci, Ar, St)) return;
		const FQuat Q(FRotator(0.f, Walked.Rotation().Yaw + 90.f, 0.f)); const FVector Hp = St + Walked * 45.f + SvUp * (Kd == 1 ? 34.f : 74.5f);
		I.W = Hp - SvUp * 6.f - Q.RotateVector(KitGrip(Part)); I.WQ = Q; I.Hold = 2; I.bMoved = true; X->KitHold = Hp;
	});
	PoseAct(Ci, [Pose](float K, float PH, FDriverPose& P) { Pose(1.f - K * 0.999f, PH, P); }, 0.8f);
}

void AGSE::SvcKitBag(int32 Job, int32 m, const FVector& Ar, const FVector& Walked)
{
	// a bag torn off the roll and shaken open: the bag in the left hand, the roll onto the hip clip - the right hand free to work
	FSvcJob* J = SvcJ(Job); FSvcMan* M = SvcM(Job, m); if (!J || !M) return;
	const int32 Ci = M->Ci, Ti = J->Ti, Ro = M->Item; const FServiceSpec& Sv = SvSpec(J->Svc);
	const int32 Bg = Sv.Bring.IsValidIndex(m) ? Sv.Bring[m] : INDEX_NONE;
	if (!Tractors[Ti].SvcItems.IsValidIndex(Ro) || !Tractors[Ti].SvcItems.IsValidIndex(Bg) || M->Bag != INDEX_NONE || CleanYours(Tractors[Ti], Bg) || CleanYours(Tractors[Ti], Ro)) return;
	auto Tear = [this, Job, Ci, Ar, Walked](float K, float PH, FDriverPose& P)
	{
		FVector St; if (!SvcCabSt(Job, Ci, Ar, St)) return;
		const FVector L = ADPPose::LeftOf(Walked), R = St + SvUp * 98.f + Walked * 28.f - L * 6.f;
		const FVector Lh = R + L * (6.f + 26.f * FMath::SmoothStep(0.45f, 0.8f, K)) + SvUp * 2.f;
		P = ADPPose::Both(St, Walked, Lh, R, 0.8f, PH, FMath::SmoothStep(0.f, 0.3f, K) * (1.f - FMath::SmoothStep(0.85f, 1.f, K)));
	};
	PoseAct(Ci, [Tear](float K, float PH, FDriverPose& P) { Tear(K * 0.5f, PH, P); }, 0.7f);
	const int32 Ln = Sv.Liner.IsValidIndex(m) && Tractors[Ti].SvcItems.IsValidIndex(Sv.Liner[m]) ? Sv.Liner[m] : INDEX_NONE;
	Do(Ci, [this, Job, m, Ti, Bg, Ci, Ln]
	{
		// (off the roll: the empty bag, still folded, in the left hand where the hands meet; the full bag of the stock stays in the van until it is tied)
		if (Ln != INDEX_NONE) { FTractor::FSvcItem& E = Tractors[Ti].SvcItems[Ln]; E.Ci = Ci; E.Hold = 1; E.bShow = E.bMoved = true; E.Fill = SvLinerFolded; }
		else { FTractor::FSvcItem& B = Tractors[Ti].SvcItems[Bg]; B.Ci = Ci; B.Hold = 1; B.bShow = B.bMoved = true; B.Fill = FVector(0.75f, 0.3f, 0.85f); }
		if (FSvcMan* X = SvcM(Job, m)) { X->Bag = Bg; X->BagSeats = 0; }
		Tractors[Ti].bUsed = true;
	});
	PoseAct(Ci, [this, Tear, Ti, Ln, Ci](float K, float PH, FDriverPose& P)
	{
		Tear(0.5f + K * 0.5f, PH, P);
		if (Ln != INDEX_NONE && Tractors.IsValidIndex(Ti) && Tractors[Ti].SvcItems.IsValidIndex(Ln) && Tractors[Ti].SvcItems[Ln].Ci == Ci)   // (shaken open)
		{ FTractor::FSvcItem& E = Tractors[Ti].SvcItems[Ln]; E.Fill = FMath::Lerp(SvLinerFolded, FVector::OneVector, FMath::SmoothStep(0.f, 0.8f, K)); E.bMoved = true; }
	}, 0.9f);
	SvcKitHand(Ci, Ti, Ro, 0, 3);
}

void AGSE::SvcKitVac(int32 Job, int32 m, const FVector& Ar, const FVector& Walked, const TArray<FString>& SL, const TArray<FString>& SR, float Dur)
{
	// the stick vacuum lifted from where it stands, both hands on it: under the left seats (aisle, window, aisle), the right, then the aisle behind
	FSvcJob* J = SvcJ(Job); FSvcMan* M = SvcM(Job, m); if (!J || !M) return;
	const int32 Ci = M->Ci, Ti = J->Ti, It = M->Item;
	if (!Tractors[Ti].SvcItems.IsValidIndex(It) || Tractors[Ti].SvcItems[It].Ci != Ci || KitKind(SvSpec(J->Svc).Items[It].Part) != 2) return;
	const TCHAR* Part = SvSpec(J->Svc).Items[It].Part;
	TArray<FString> Ends; if (SL.Num()) { Ends.Add(SL[0]); Ends.Add(SL.Last()); } if (SR.Num()) { Ends.Add(SR[0]); Ends.Add(SR.Last()); }
	const TSharedRef<FTransform> Rest = MakeShared<FTransform>(); const TSharedRef<bool> bHave = MakeShared<bool>(false);
	PoseAct(Ci, [this, Job, Ci, Ti, It, Ar, Walked, Ends, Part, Rest, bHave](float K, float PH, FDriverPose& P)
	{
		const FSvcJob* X = SvcJ(Job); FVector St; if (!X || !X->CabPl.IsValid() || !SvcCabSt(Job, Ci, Ar, St)) return;
		FTractor::FSvcItem& I = Tractors[Ti].SvcItems[It]; if (I.Hold != 2) return;   // (not set down: nothing to lift)
		if (!*bHave) { *Rest = FTransform(I.WQ, I.W); *bHave = true; }
		// (the head's way: each seat's leg room - between its cushion and the table ahead - on the floor; the aisle behind)
		TArray<FVector> Way; const float Fz = St.Z + 3.f;
		auto Leg = [&](const FString& Sn) { FVector Hp, Tr; if (!ADPA320Cabin::SeatPointWorld(X->CabPl.Get(), Sn, TEXT("Hips"), Hp) || !ADPA320Cabin::SeatPointWorld(X->CabPl.Get(), Sn, TEXT("TrayLatch"), Tr)) return; FVector Q = (Hp + Tr) * 0.5f; Q.Z = Fz; Way.Add(Q); };
		for (int32 e = 0; e + 1 < Ends.Num(); e += 2) { Leg(Ends[e]); Leg(Ends[e + 1]); Leg(Ends[e]); }
		FVector B1 = St - Walked * 55.f, B2 = St - Walked * 100.f; B1.Z = B2.Z = Fz; Way.Add(B1); Way.Add(B2); Way.Add(B1);
		const float U = FMath::Clamp((K - 0.2f) / 0.6f, 0.f, 1.f) * (Way.Num() - 1); const int32 i = FMath::Min(FMath::FloorToInt(U), Way.Num() - 2);
		const FVector H = FMath::Lerp(Way[i], Way[i + 1], FMath::SmoothStep(0.f, 1.f, U - i));
		// (the grip from the head: the wand's 1.215 m, the hands no further than an arm from the body)
		FVector Dir = FVector(H - St).GetSafeNormal2D(); if (Dir.IsNearlyZero()) Dir = Walked;
		const float D = FVector::Dist2D(H, St), Gx = FMath::Clamp(D - 60.f, 20.f, 62.f), Dd = FMath::Clamp(D - Gx, 0.f, 115.f), Hh = FMath::Sqrt(FMath::Square(121.5f) - Dd * Dd);
		const FVector Gp = St + Dir * Gx + FVector(0.f, 0.f, Fz - St.Z + Hh);
		const float Dl = FMath::Atan2(-Hh, Dd) - FMath::Atan2(-91.f, 80.5f), Cd = FMath::Cos(Dl), Sd = FMath::Sin(Dl);
		const FVector Xw = Dir * Cd + SvUp * Sd, Zw = SvUp * Cd - Dir * Sd;
		// (lifted from where it stood, and stood there again)
		const float Bl = FMath::SmoothStep(0.1f, 0.2f, K) * (1.f - FMath::SmoothStep(0.8f, 0.9f, K));
		I.W = FMath::Lerp(Rest->GetLocation(), Gp, Bl); I.WQ = FQuat::Slerp(Rest->GetRotation(), KitLay(Part, Xw, Zw), Bl); I.bMoved = true;
		const FVector Rh = I.W + SvUp * 6.f, Lh = I.W + I.WQ.RotateVector(KitBaked(Part).RotateVector(FVector(20.f, 0.f, -17.f)));
		FVector Face = FMath::Lerp(Walked, Dir, Bl).GetSafeNormal2D(); if (Face.IsNearlyZero()) Face = Dir;
		const float E = FMath::SmoothStep(0.f, 0.1f, K) * (1.f - FMath::SmoothStep(0.9f, 1.f, K));
		P = ADPPose::Both(St, Face, Lh, Rh, 0.9f, PH, E, 10.f);
	}, FMath::Max(8.f, Dur * 2.f));
}
#pragma endregion

void AGSE::SvcManAt(int32 Job, int32 m)
{
	FSvcJob* J = SvcJ(Job); FSvcMan* M = SvcM(Job, m); if (!J || !M) return;
	const int32 Ci = M->Ci, Ti = J->Ti, Jet = J->Jet; const FServiceSpec& Sv = SvSpec(J->Svc);
	float S = 0.f, N = 0.f, Sp = 36.f; StandGeo(J->StandX, S, N, Sp);
	if (m == 0)
	{
		ClimbOut(Ci, Ti, [this, Job] { if (FSvcMan* X = SvcM(Job, 0)) { X->bSeated = false; X->bOut = true; } });
		WalkTo(Ci, [this, Ti] { return TW(Tractors[Ti], FVector(-345.f, -175.f, 0.f)); }, 30.f);   // (round the back's corner)
		for (int32 d = 1; d < Sv.Doors.Num(); ++d) SvcDoor(Ci, Ti, d, true);
	}
	else SvcAlight(Job, m);
	if (m > 0) WalkTo(Ci, [this, Ti, m] { return TW(Tractors[Ti], FVector(-430.f - 60.f * m, 130.f, 0.f)); }, 40.f);
	WaitFor(Ci, [this, Ti](float) { const FTractor& T = Tractors[Ti]; for (int32 d = 1; d < SvSpec(T.Svc).Doors.Num(); ++d) if (T.SvcDoors[d].Now < 0.99f) return false; return true; });
	SvcTake(Job, m, true);
	if (m == 0 && Sv.Take.Num())
	{
		// (the last one has their kit and is out of the back: the load doors shut by hand until they come back)
		WaitFor(Ci, [this, Job](float E) { return E > 120.f || SvcAll(Job, [](const FSvcMan& X) { return X.Item != INDEX_NONE || X.bNoKit; }); });
		Wait(Ci, 5.5f);
		Do(Ci, [this, Ci, Ti]
		{
			ATugs* G = Tg(); if (!G || !G->Crew.IsValidIndex(Ci) || Tractors[Ti].Cl) return;   // (yours: you have the van's kit to reach)
			const int32 N0 = G->Crew[Ci].Q.Num();
			for (int32 d = SvSpec(Tractors[Ti].Svc).Doors.Num() - 1; d >= 1; --d) SvcDoor(Ci, Ti, d, false);
			SvcCabSplice(Ci, N0);
		});
	}
	// (everyone off the aircraft, the jetway at it)
	WaitFor(Ci, [this, Job, Jet](float) { const FSvcJob* X = SvcJ(Job); AJetwayRigs* R = AJetwayRigs::Get(GetWorld()); return X && X->bGo && (!R || Jet == INDEX_NONE || R->State(Jet) == AJetwayRigs::EState::Docked); });
	const float Xw = S + Sp * 0.5f + 1.4f;   // (outside the wingtip, inside the stand's line)
	WalkTo(Ci, [this, Xw, N, S] { return PlanT(S, Xw, N + 23.f); }, 50.f); WalkTo(Ci, [this, Xw, N, S] { return PlanT(S, Xw, N + 6.f); }, 50.f);
	Do(Ci, [this, Job, m, Ci] { Later([this, Job, m] { SvcCabin(Job, m); }); });
	Wait(Ci, 0.5f);
}

void AGSE::SvcCabin(int32 Job, int32 m)
{
	// (planned here, at the stair's foot: the jetway stands now, so the stair has its steps)
	FSvcJob* J = SvcJ(Job); FSvcMan* M = SvcM(Job, m); if (!J || !M || M->bGone) return;
	const int32 Ci = M->Ci, Ti = J->Ti; const FServiceSpec& Sv = SvSpec(J->Svc);
	float S = 0.f, N = 0.f, Sp = 36.f; StandGeo(J->StandX, S, N, Sp); const float Xw = S + Sp * 0.5f + 1.4f;
	if (Sv.bJetway) SvcUp(Job, m, true); else Do(Ci, [this, Job, m] { if (FSvcMan* X = SvcM(Job, m)) X->bIn = true; });
	WaitFor(Ci, [this, Job](float E) { const FSvcJob* X = SvcJ(Job); return !X || X->RowsDone >= X->Rows || E > 2400.f; });
	// the rubbish into bags: the full ones carried down
	Do(Ci, [this, Job, m, Ci, Ti]
	{
		const FServiceSpec& K = SvSpec(Tractors[Ti].Svc); FSvcMan* X = SvcM(Job, m);
		if (FSvcClean* Cl = Tractors[Ti].Cl.Get(); X && Cl && X->Item == INDEX_NONE && K.Take.IsValidIndex(m) && Cl->Things[K.Take[m]].State == FSvcClean::Cabin)
		{ X->Item = K.Take[m]; Cl->Things[X->Item].State = FSvcClean::Van; FTractor::FSvcItem& Y = Tractors[Ti].SvcItems[X->Item]; Y.Ci = Ci; Y.bShow = Y.bMoved = true; }   // (the kit you carried up)
		if (!X) return;
		for (FTractor::FSvcItem& I : Tractors[Ti].SvcItems) if (I.Ci == Ci && I.Hold == 2) { I.Hold = 0; I.bMoved = true; }   // (nothing left lying in the aisle)
		ATugs* G = Tg(); const int32 N0 = G && G->Crew.IsValidIndex(Ci) ? G->Crew[Ci].Q.Num() : 0;
		if (Tractors[Ti].SvcItems.IsValidIndex(X->Bag))
		{
			// (the full bag tied and moved to the right hand: the left free for the stair's rail)
			FTractor::FSvcItem& F = Tractors[Ti].SvcItems[X->Bag]; F.Fill = FVector::OneVector; F.bMoved = true; Tractors[Ti].bUsed = true;
			if (const int32 Ln = SvLiner(Tractors[Ti], m, Ci); Ln != INDEX_NONE) { SvcKitHand(Ci, Ti, X->Bag, 1, 0, Ln); SvcCabSplice(Ci, N0); }   // (the open bag closed and tied where the hands meet: the full bag on)
			else if (F.Hold == 1) { SvcKitHand(Ci, Ti, X->Bag, 1, 0); SvcCabSplice(Ci, N0); }
			return;
		}
		if (!K.Bring.IsValidIndex(m) || K.Bring[m] < 0 || CleanYours(Tractors[Ti], K.Bring[m])) return;   // (you carry the full bag)
		if (X->Cab != 0 && G && G->Crew.IsValidIndex(Ci) && G->Crew[Ci].A.IsValid() && !G->Crew[Ci].A->IsHidden()) return;   // (in sight and no bag torn off: no rubbish of theirs, nothing from nowhere)
		// (cleaned out of sight: they come out with the full bag in the hand, the roll on the hip)
		if (Tractors[Ti].SvcItems.IsValidIndex(X->Item) && Tractors[Ti].SvcItems[X->Item].Ci == Ci) { FTractor::FSvcItem& O = Tractors[Ti].SvcItems[X->Item]; O.Hold = 3; O.bMoved = true; }
		X->Bag = K.Bring[m]; FTractor::FSvcItem& F = Tractors[Ti].SvcItems[X->Bag]; F.Ci = Ci; F.bShow = true; F.bMoved = true; F.Hold = 0; F.Fill = FVector::OneVector; Tractors[Ti].bUsed = true;
	});
	Wait(Ci, 0.1f + 3.f * m);
	if (Sv.bJetway) SvcUp(Job, m, false); else Do(Ci, [this, Job, m] { if (FSvcMan* X = SvcM(Job, m)) { X->bIn = false; X->bDown = true; } });
	WalkTo(Ci, [this, Xw, N, S] { return PlanT(S, Xw, N + 6.f); }, 50.f); WalkTo(Ci, [this, Xw, N, S] { return PlanT(S, Xw, N + 23.f); }, 50.f);
	Do(Ci, [this, Job, m] { Later([this, Job, m] { SvcReturn(Job, m); }); });
	Wait(Ci, 0.5f);
}

bool AGSE::SvcHere(int32 Job) const
{
	const FSvcJob* J = SvcJobs.Find(Job); if (!J || !Tractors.IsValidIndex(J->Ti)) return false;
	const FTractor& T = Tractors[J->Ti];
	return T.Job == EJob::AtStand && !J->bFetch && !SvcYours(T) && T.Speed < 1.f && FVector::Dist2D(T.At, J->Place) < 1200.f;
}

void AGSE::SvcFetch(int32 Job)
{
	// you drove it off and left it: its driver walks to it and brings it back to its place
	FSvcJob* J = SvcJ(Job); if (!J || !J->Men.Num()) return;
	FTractor& T = Tractors[J->Ti]; const int32 Ci = J->Men[0].Ci, Ti = J->Ti;
	TArray<FVector> W;
	if (SvcHere(Job) || SvcYours(T) || T.Player.IsValid() || !Apron(W, T.At, SvSpec(J->Svc).InR > 0.f ? (StandFrame(J->StandX).K > 0.f ? Plan(J->StandX + SvSpec(J->Svc).InLat, 171.f) : PlanAt(StandFrame(J->StandX), SvSpec(J->Svc).InLat, 45.9f)) : J->Place, &T))
	{
		// (with you again, or where it cannot be driven from: asked again)
		Wait(Ci, 8.f); Do(Ci, [this, Job] { Later([this, Job] { SvcReturn(Job, 0); }); }); Wait(Ci, 0.5f); return;
	}
	J->bFetch = true; T.Job = EJob::Boarding; T.Driver = Ci;
	ADP_LOG(TEXT("GSE: the %s's driver fetches it back to stand x %.0f"), *T.Name, J->StandX);
	HiredWay(Ci, T.At, 0.f);
	ClimbIn(Ci, Ti, [this, Job] { if (FSvcMan* X = SvcM(Job, 0)) X->bSeated = true; });
	Do(Ci, [this, Job, Ti] { for (FTractor::FSvcDoor& D : Tractors[Ti].SvcDoors) D.Want = 0.f; Motor(Tractors[Ti], true); SvcApron(Job); });
}

void AGSE::SvcReturn(int32 Job, int32 m)
{
	// back at the vehicle - if it is there (you may have taken it meanwhile: they wait, the driver fetches it when you have left it)
	FSvcJob* J = SvcJ(Job); FSvcMan* M = SvcM(Job, m); if (!J || !M || M->bGone) return;
	const int32 Ci = M->Ci, Ti = J->Ti; const FServiceSpec& Sv = SvSpec(J->Svc);
	if (!SvcHere(Job))
	{
		if (m == 0) { WaitFor(Ci, [this, Job, Ti](float) { return SvcHere(Job) || (!Tractors[Ti].Player.IsValid() && Tractors[Ti].Speed < 1.f); }); Do(Ci, [this, Job] { Later([this, Job] { if (SvcHere(Job)) SvcReturn(Job, 0); else SvcFetch(Job); }); }); }
		else { WaitFor(Ci, [this, Job](float) { return SvcHere(Job); }); Do(Ci, [this, Job, m] { Later([this, Job, m] { SvcReturn(Job, m); }); }); }
		Wait(Ci, 0.5f);
		return;
	}
	// (its load doors: shut by you, or for the way back)
	if (m == 0) for (int32 d = 1; d < Sv.Doors.Num(); ++d) if (Tractors[Ti].SvcDoors[d].Want < 0.5f) SvcDoor(Ci, Ti, d, true);
	WalkTo(Ci, [this, Ti, m] { return TW(Tractors[Ti], FVector(-430.f - 60.f * m, m % 2 ? 130.f : -130.f, 0.f)); }, 40.f);
	auto Open = [this, Ti] { const FTractor& T = Tractors[Ti]; for (int32 d = 1; d < SvSpec(T.Svc).Doors.Num(); ++d) if (T.SvcDoors[d].Now < 0.99f) return false; return true; };
	WaitFor(Ci, [Open](float E) { return E > 60.f || Open(); });
	Do(Ci, [this, Ci, Ti]
	{
		// (still shut after a minute: opened by their own hand - nobody reaches through a shut door)
		ATugs* G = Tg(); if (!G || !G->Crew.IsValidIndex(Ci)) return; const int32 N0 = G->Crew[Ci].Q.Num();
		for (int32 d = 1; d < SvSpec(Tractors[Ti].Svc).Doors.Num(); ++d) if (Tractors[Ti].SvcDoors[d].Want < 0.5f) SvcDoor(Ci, Ti, d, true);
		SvcCabSplice(Ci, N0);
	});
	WaitFor(Ci, [Open](float) { return Open(); });
	SvcTake(Job, m, false);
	if (m == 0)
	{
		WaitFor(Ci, [this, Job](float) { return SvcAll(Job, [](const FSvcMan& X) { return X.bStowed; }); });
		if (Tractors[Ti].Cl)
		{
			// (what you still carry: two minutes for you to bring it)
			WaitFor(Ci, [this, Ti](float E) { const FTractor& T = Tractors[Ti]; return !CleanYouIn(T) && (E > 120.f || T.Cl->Held() == INDEX_NONE); });
			Do(Ci, [this, Job] { Later([this, Job] { CleanLast(Job); }); }); Wait(Ci, 0.5f);
			return;
		}
		for (int32 d = Sv.Doors.Num() - 1; d >= 1; --d) SvcDoor(Ci, Ti, d, false);
		Do(Ci, [this, Job] { Later([this, Job] { SvcLeave(Job); }); });
		Wait(Ci, 0.5f);
	}
	else { WaitFor(Ci, [this, Job](float) { const FSvcJob* X = SvcJ(Job); return !X || X->Phase == 3; }); SvcBoard(Job, m); }
}

// ------------------------------------------------------------------ and back

void AGSE::SvcLeave(int32 Job)
{
	FSvcJob* J = SvcJ(Job); if (!J || J->Phase == 3) return;
	if (HallOf(J->StandX)) { HallLeave(Job); return; }   // (a hangar hall's own stair: back into its place in the hall)
	J->Phase = 3; const int32 Ti = J->Ti, Ci = J->Men[0].Ci;
	if (!SvSpec(J->Svc).bFuel && !SvSpec(J->Svc).bCater && !SvSpec(J->Svc).bAmbu && !SvSpec(J->Svc).Wet && !SvSpec(J->Svc).bStairs) WalkTo(Ci, [this, Ti] { return TW(Tractors[Ti], FVector(-345.f, -175.f, 0.f)); }, 30.f);
	if (!J->Men[0].bSeated) ClimbIn(Ci, Ti, [this, Job] { if (FSvcMan* X = SvcM(Job, 0)) X->bSeated = true; });   // (seated: the catering truck that gave up the rear door)
	WaitFor(Ci, [this, Job, Ti](float) { return SvcAll(Job, [](const FSvcMan& X) { return X.bSeated; }) && Tractors[Ti].SvcDoors[0].Now < 0.01f; });
	if (SvSpec(J->Svc).Lat < 0.f && !SvSpec(J->Svc).Wet) WaitFor(Ci, [this, Ti, Sx = J->StandX](float E) { return E > 300.f || !SvcSideBusy(Ti, Sx); });   // (its turn on the aircraft's right)
	Do(Ci, [this, Job, Ti]
	{
		FSvcJob* X = SvcJ(Job); if (!X) return;
		FTractor& T = Tractors[Ti]; Motor(T, true);
		for (FTractor::FSvcDoor& D : T.SvcDoors) D.Want = 0.f;   // (a load door left open by somebody who is gone)
		// straight back behind the tail (the beeper), its back round to the side, then forward
		float S = 0.f, N = 0.f, Sp = 36.f, Yw = 0.f; StandGeo(X->StandX, S, N, Sp);
		const FServiceSpec& Sv = SvSpec(X->Svc); const float Ln = Sv.InR > 0.f ? Sv.InLat : Sv.Lat; const FVector A = PlanT(S, S + Ln, N + Sv.Far), B = PoseT(S, S + Ln + 8.f, N + Sv.Far + 8.f, -1.f, 0.f, Yw);
		// (you left it a little off its place: straight on from there)
		if (FVector::Dist2D(T.At, Sv.bCater || Sv.bAmbu || Sv.bStairs ? X->Place : PlanT(S, S + Sv.Lat, N + Sv.Aft)) > 120.f || FMath::Abs(FMath::FindDeltaAngleDegrees(T.Yaw, X->PlaceYaw)) > 8.f) { T.Job = EJob::Back; SvcHome(Job); return; }
		TArray<FVector> R;
		if (Sv.Wet)
		{
			// (it stands with its nose away from the aircraft: straight out)
			const FVector F = T.At, E = PlanT(S, S + Sv.Lat, N + Sv.Far + 4.f); for (int32 i = 1; i <= 30; ++i) R.Add(FMath::Lerp(F, E, i / 30.f));
			Go(T, MoveTemp(R), false, [this, Job, Ti] { Tractors[Ti].Job = EJob::Back; SvcHome(Job); });
			return;
		}
		if (Sv.InR > 0.f)
		{
			// (back out the way it came: under the wing and round to the lane beside the wingtip)
			for (int32 i = X->InWay.Num() - 1; i >= 0; --i) if (AftY(S, X->InWay[i]) < N + Sv.Far - 0.5f) R.Add(X->InWay[i]);
			R.Add(A);
		}
		else for (int32 i = 1; i <= 30; ++i) R.Add(FMath::Lerp(T.At, A, i / 30.f));
		float Ya = T.Yaw; if (Sv.bCater || Sv.bAmbu || Sv.bStairs) PoseT(S, S + Ln, N + Sv.Far, 0.f, -1.f, Ya);   // (its lane's way, not the door's)
		Dubins(R, A, Ya + 180.f, B, Yw + 180.f, T.KTurnR);
		Go(T, MoveTemp(R), true, [this, Job, Ti] { Tractors[Ti].Job = EJob::Back; SvcHome(Job); });
	});
}

void AGSE::SvcDriveHome(int32 Job, TFunction<void()> Then)
{
	FSvcJob* J = SvcJ(Job); if (!J) return;
	const int32 Ti = J->Ti; FTractor& T = Tractors[Ti]; const FServiceSpec& Sv = SvSpec(J->Svc);
	if (T.bSpare) { SpareHome(Ti, MoveTemp(Then)); return; }   // (its place at the vehicle area)
	if (Sv.bMaint && Across(T.At, T.Home))
	{
		// (home to the hangars' side: over the runway only at the tows' crossing)
		FVector2f Cs, Cn; if (!AHangarTow::Crossing(GetWorld(), Cs, Cn)) { RetryIn(Ti, 15.f, [this, Job, Then] { SvcDriveHome(Job, Then); }); return; }
		VanCross(Ti, Plan(Cn.X, Cn.Y + 25.f), [this, Job, Then] { SvcDriveHome(Job, Then); }); return;
	}
	// down beside its box's way (two turning circles off it, clear of the next stand's line), round to point away, straight back in: nose out
	TArray<FVector> H; const FVector2f Ho = Sv.bMaint ? FVector2f(T.Home.X / 100.f, -T.Home.Y / 100.f) : FVector2f(Sv.HomeX, Sv.HomeY), Hd(Sv.HomeHx, Sv.HomeHy), Sd(Sv.HomeHy, -Sv.HomeHx);
	if (Sv.bDeicer || Sv.bAmbu)
	{
		// (the apron's east edge: no room for a loop - from the west between the toilet truck's box and the stairs', round to face north, straight back in)
		const float Yl = Ho.Y + 21.f, R = T.KTurnR / 100.f;
		if (!Apron(H, T.At, Plan(Ho.X - R - 14.f, Yl), &T)) { if (Sv.bDeicer && DeicerBack(Ti, [this, Job, Then] { SvcDriveHome(Job, Then); })) return; RetryIn(Ti, 8.f, [this, Job, Then] { SvcDriveHome(Job, Then); }); return; }
		Leg(H, Ho.X - R - 14.f, Yl, 1.f, 0.f, Ho.X - R - 0.4f, Yl, 1.f, 0.f, T.KTurnR); Leg(H, Ho.X - R - 0.4f, Yl, 1.f, 0.f, Ho.X, Yl + R + 0.4f, 0.f, 1.f, T.KTurnR); Leg(H, Ho.X, Yl + R + 0.4f, 0.f, 1.f, Ho.X, Yl + R + 4.f, 0.f, 1.f, T.KTurnR);
		Go(T, MoveTemp(H), false, [this, Then, Ti]
		{
			FTractor& U = Tractors[Ti]; TArray<FVector> Rv; for (int32 i = 1; i <= 50; ++i) Rv.Add(FMath::Lerp(U.At, U.Home, i / 50.f));
			Go(U, MoveTemp(Rv), true, Then);
		});
		return;
	}
	if (Sv.HomeRoad > 0.f)
	{
		// along the road past the corner, then backed round it and straight back into the box
		const FVector2f Lf = -Sd, Cn = Ho + Hd * Sv.HomeRoad, P0 = Cn - Lf * 22.f, P1 = Cn + Lf * (T.KTurnR / 100.f);
		if (!Apron(H, T.At, Plan(P0.X, P0.Y), &T)) { RetryIn(Ti, 8.f, [this, Job, Then] { SvcDriveHome(Job, Then); }); return; }
		Leg(H, P0.X, P0.Y, Lf.X, Lf.Y, P1.X, P1.Y, Lf.X, Lf.Y, T.KTurnR);
		Go(T, MoveTemp(H), false, [this, Then, Ti, P1, Lf, Hd, Cn]
		{
			FTractor& U = Tractors[Ti]; TArray<FVector> R; float Y0 = 0.f, Y1 = 0.f; const FVector2f Q = Cn - Hd * (U.KTurnR / 100.f);
			const FVector Pa = PlanPose(P1.X, P1.Y, Lf.X, Lf.Y, Y0), Pb = PlanPose(Q.X, Q.Y, Hd.X, Hd.Y, Y1);
			Dubins(R, U.At, U.Yaw + 180.f, Pb, Y1 + 180.f, U.KTurnR * 0.98f);
			for (int32 i = 1; i <= 40; ++i) R.Add(FMath::Lerp(Pb, U.Home, i / 40.f));
			Go(U, MoveTemp(R), true, Then);
		});
		return;
	}
	const FVector2f A = Ho + Sd * (2.f * Sv.TurnR / 100.f) + Hd * 15.f, In = A + Hd * 34.f, B = Ho + Hd * 15.f, C = Ho + Hd * 19.f;
	if (!Apron(H, T.At, Plan(In.X, In.Y), &T)) { RetryIn(Ti, 8.f, [this, Job, Then] { SvcDriveHome(Job, Then); }); return; }
	Leg(H, In.X, In.Y, -Hd.X, -Hd.Y, A.X, A.Y, -Hd.X, -Hd.Y, T.KTurnR);
	Leg(H, A.X, A.Y, -Hd.X, -Hd.Y, B.X, B.Y, Hd.X, Hd.Y, T.KTurnR);
	Leg(H, B.X, B.Y, Hd.X, Hd.Y, C.X, C.Y, Hd.X, Hd.Y, T.KTurnR);
	Go(T, MoveTemp(H), false, [this, Then, Ti]
	{
		FTractor& U = Tractors[Ti]; TArray<FVector> R;
		for (int32 i = 1; i <= 40; ++i) R.Add(FMath::Lerp(U.At, U.Home, i / 40.f));
		Go(U, MoveTemp(R), true, Then);
	});
}

void AGSE::SvcHome(int32 Job)
{
	FSvcJob* J = SvcJ(Job); if (!J) return;
	const int32 Ti = J->Ti;
	auto End = [this, Job, Ti]
		{
			FTractor& X = Tractors[Ti]; X.Job = EJob::Home; Motor(X, false); ADP_LOG(TEXT("GSE: the %s parked, switched off"), *X.Name);
			FSvcJob* J2 = SvcJ(Job); if (!J2) return;
			for (int32 m = 0; m < J2->Men.Num(); ++m)
			{
				const int32 Ci = J2->Men[m].Ci; if (J2->Men[m].bGone) continue;
				if (m > 0) { SvcAlight(Job, m); Do(Ci, [this, Job, m] { if (FSvcMan* Y = SvcM(Job, m)) Y->bGone = true; }); GiveBack(Ci); continue; }
				Wait(Ci, 2.f);
				ClimbOut(Ci, Ti, [this, Job] { if (FSvcMan* Y = SvcM(Job, 0)) { Y->bSeated = false; Y->bOut = true; } });
				WaitFor(Ci, [this, Job](float E) { return E > 120.f || SvcAll(Job, [](const FSvcMan& Y) { return Y.Seat == 0; }); });
				Do(Ci, [this, Job, Ti] { FTractor& Y = Tractors[Ti]; Y.Job = EJob::None; Y.Key.Reset(); Y.StandX = 0.f; Y.Driver = INDEX_NONE; if (FSvcJob* Z = SvcJ(Job)) Z->Phase = 9; });
				GiveBack(Ci);
			}
		};
	// (it never left its box: nothing to drive)
	if (FVector::Dist2D(Tractors[Ti].At, Tractors[Ti].Home) < 200.f && FMath::Abs(FMath::FindDeltaAngleDegrees(Tractors[Ti].Yaw, Tractors[Ti].HomeYaw)) < 20.f) End(); else SvcDriveHome(Job, End);
}
