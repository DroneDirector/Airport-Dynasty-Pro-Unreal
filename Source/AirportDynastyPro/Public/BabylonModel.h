// The Babylon edition's own model, placed as it is: the terminal (and with it everything the Babylon scene holds: the
// wave roof, the interior, doors, stairs, pillars, jetways, the museum, the rental car centre, the site). Its meshes,
// materials and textures were imported unchanged from the glTF the Babylon edition exported (Content/Babylon/<Name>);
// this actor reads the model's node tree (Data/babylon-<name>.json) and puts every mesh where the model has it, with
// the same rules Unreal's glTF importer uses (positions (x, z, y), rotations (-x, -z, -y, w), metres to centimetres).
// A mesh used many times (seats, lamps, chairs) becomes one instanced list. Geometry is never changed.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BabylonModel.generated.h"

class UInstancedStaticMeshComponent;

UCLASS()
class AIRPORTDYNASTYPRO_API ABabylonModel : public AActor
{
	GENERATED_BODY()

public:
	/** The lounge fireplace's fire: flame panels, its sound, its lights flickering (Tick). */
	void AddFire(const FVector& LightAt);
	void FlickerFire();
	/** The lounge's fireplace made deeper (owner, 2026-11-10): its front (the dark breast, the golden frames and rays,
	 *  the hearth) out into the room by Depth metres; the fire, its logs and its back wall stay where they are. */
	void DeepenFireplace(float Depth);
	UPROPERTY() TArray<TObjectPtr<class ULocalLightComponent>> FireLights;
	TArray<float> FireBase;
	/** Where the fire is, in the world (for the test pictures). */
	FVector FireWorld = FVector::ZeroVector;
	/** The gate screens' faces by gate number (each its own mesh), for the live gate pictures (Boards.cpp). */
	UPROPERTY() TMap<int32, TObjectPtr<UInstancedStaticMeshComponent>> GateScreens;
	ABabylonModel();
	virtual void Tick(float Dt) override;
	/** An A320's cabin (A320Cabin.h): attached at its origin by Place; hidden, shown and destroyed with it. */
	UPROPERTY() TObjectPtr<ABabylonModel> Cabin;
	virtual void SetActorHiddenInGame(bool bNewHidden) override;
	virtual void Destroyed() override;

	/** Places the model called Name (Data/babylon-<lowercase name>.json, Content/Babylon/<Name>). False when it isn't there. */
	bool Place(const FString& Name);
	/** The model's name as placed ("Terminal", "Jetways" ...). */
	const FString& ModelName() const { return Model; }
	/** The model's lights as Babylon has them (Data/babylon-<name>-lights.json: points and spots, their colours, strengths
	 *  and reach), put in the same places. */
	void AddLights(const FString& Name);
	/** One more lamp of this model (attached to it, candelas, its reach): no shadow, no flare, dimmed by day with the
	 *  model's other lamps (LampsByDaylight). Used by the light fittings and by the cargo terminal's lights. */
	void AddLamp(class ULocalLightComponent* L, const FVector& At, float Candelas, float Reach, const FLinearColor& Col);
	/** The model's name as placed (Office, Ops, Smartphone, Monitor329...). */
	FString Model;
	/** Which of the model's objects an instance is (its node's name, e.g. "laptop~b-131": what you click; the Babylon
	 *  edition's own click name before the ~ where it has one). Empty when unknown. */
	FString NodeAt(const UPrimitiveComponent* C, int32 Item) const;
	/** Where a sliding door is in the world (for the door check, -UIDoor); false when the model has none. */
	bool SlidingDoorAt(FVector& Out) const;

	#pragma region MovingParts
	// Any of the model's parts moved by code (the fire trucks' wheels, suspension, steering wheel, pedals and doors; the
	// fire station's bay doors): a group is a set of the model's nodes with every mesh instance under them, held relative
	// to a pivot; moving the pivot moves them all. Everything in the model's root space (its own frame: a model made in
	// Blender has Blender's (x, y, z) metres at (x, -y, z) * 100 in it).
	/** A group of the nodes named Names (exactly, or Blender's numbered copies "Name.001"; or every name starting so when
	 *  bPrefix), held relative to Pivot. INDEX_NONE when none matched. */
	int32 BindGroup(const TArray<FString>& Names, bool bPrefix, const FTransform& Pivot);
	/** A group of the nodes a test picks (by name, glTF mesh number and place in root space). */
	int32 BindGroupWhere(TFunctionRef<bool(const FString& Name, int32 Mesh, const FVector& At)> Pick, const FTransform& Pivot);
	/** Moves a group's pivot to NewPivot; its parts follow. Call FlushMoves once after a frame's moves. */
	void MoveGroup(int32 Group, const FTransform& NewPivot);
	void FlushMoves();
	/** A node's place in root space; false when the model has no node so named. */
	bool NodeBase(const FString& Name, FTransform& Out) const;
	/** Every node called Name or Name.### (copies of one part): their places in the model's root space. */
	void NodesNamed(const FString& Name, TArray<FTransform>& Out) const;
	/** Every mesh instance of the nodes called Name or Name.### (every name starting so when bPrefix): its list, its
	 *  index in it and the node's name (the fire trucks' lamp lenses, each lit on its own). */
	void InstancesNamed(const FString& Name, bool bPrefix, TArray<TTuple<UInstancedStaticMeshComponent*, int32, FString>>& Out) const;
	/** Every instance list of the model (to put other materials on its parts). */
	void Parts(TArray<UInstancedStaticMeshComponent*>& Out) const { for (const auto& P : ByMesh) if (P.Value) Out.AddUnique(P.Value.Get()); }
	/** The model's root (its frame). */
	USceneComponent* GetModelRoot() const { return Root; }
	/** A place to sit (owner, 2026-11-14: sit on any chair at the airport): the middle of its seat (world), which way you
	 *  face sitting on it, its seat's height over the floor (cm), and its pieces (for the outline). */
	struct FSeatSpot { FVector At = FVector::ZeroVector; FVector Facing = FVector::ForwardVector; float SeatH = 46.f; bool bYours = false, bAisle = false, bOwnerOnly = false; TArray<TPair<UInstancedStaticMeshComponent*, int32>> Parts; };
	/** Every chair, stool, armchair, bench and gate seat in this model. */
	void SeatSpots(TArray<FSeatSpot>& Out) const;
	/** A seat's footprint (to-do: nobody walks into chairs): one box in the seat's own frame (X the way it faces, Z up) round all
	 *  its pieces - Center and Half in the world, Rot its turn. False when it has no pieces, or they make no chair-sized box. */
	static bool SeatBox(const FSeatSpot& S, FVector& Center, FQuat& Rot, FVector& Half);
	/** Changes when the model's parts do (its seats are to be found again). */
	uint32 SeatStamp() const { return uint32(NName.Num()) * 31u + uint32(ByMesh.Num()); }
	/** The garage-door button panel (owner, 2026-11-14: inside the fire station by each bay door, inside each hangar by
	 *  its big door; Art/DoorPanel): put flat on the first wall found from From (inside) looking along Dir, its middle
	 *  1.35 m over Floor. Null when no wall is there. */
	/** Which of a door panel's buttons is lit (owner, 2026-11-14: green by default; press red and red lights, green goes
	 *  dark; green again and it swaps back). */
	static void LightDoorPanel(ABabylonModel* P, bool bGreen);
	/** The same, at a known spot: At on the wall's face, N the way into the room. */
	// the model's parts, for things that move them (the jetways, JetwayRigs.h): a part by its full name, its place in
	// the model (the root's space), its children, and its copy (an instanced mesh and the instance's number)
	int32 NodeIndex(const FString& FullName) const { return NName.IndexOfByKey(FullName); }
	int32 NodeCount() const { return NName.Num(); }
	const FString& NodeName(int32 I) const { return NName[I]; }
	const FTransform& NodeModel(int32 I) const { return NRoot[I]; }
	const TArray<int32>& NodeKids(int32 I) const { return NKids[I]; }
	TPair<UInstancedStaticMeshComponent*, int32> NodeInstance(int32 I) const { return NInst.IsValidIndex(I) ? NInst[I] : TPair<UInstancedStaticMeshComponent*, int32>(nullptr, INDEX_NONE); }
	static ABabylonModel* PlaceDoorPanelAt(UWorld* W, const FVector& At, const FVector& N, float FloorZ);
	static ABabylonModel* PlaceDoorPanel(UWorld* W, const FVector& From, const FVector& Dir, float FloorZ, const TArray<AActor*>& Ignore, float Proud = 0.f);
	/** Collision on or off for all the model's parts (a fire truck collides with its physics body instead). */
	void SetPartsCollision(bool bOn);
	#pragma endregion

private:
	// the layout's nodes that are really in the model (reached from its roots): nodes taken out of the layout stay in its
	// list unreached - without this their seats, doors and lamps were all built at the model's origin
	TArray<bool> NodeInTree;
	UPROPERTY() TObjectPtr<USceneComponent> Root;
	UPROPERTY() TMap<FString, TObjectPtr<UInstancedStaticMeshComponent>> ByMesh;
	TMap<const UInstancedStaticMeshComponent*, TArray<FString>> InstNames;

	#pragma region Doors
	// The model's doors move as in the Babylon edition (terminal/doors.ts): sliding leaves part, swing leaves turn on their
	// hinges, as you come up to them (the same floor, within reach), and shut behind you; revolving doors turn all the
	// time. Each moving part is a node of the model (a sliding leaf, a hinge, the revolving wings) with the mesh instances
	// under it; moving it moves them (and their collision).
	struct FInst { UInstancedStaticMeshComponent* K; int32 I; FTransform Rel; };
	struct FPart { FTransform Base, Parent; TArray<FInst> Inst; float Slide = 0; float Swing = 0; bool bSpin = false; FVector SlAx = FVector(1, 0, 0), SwAx = FVector::UpVector; float Sc0 = 1.f, Sc1 = 1.f; USceneComponent* Sticker = nullptr; FTransform StickerRel; float LastE = -1.f, LastSpin = -1e9f; FTransform LastParent; };   // (Last*: perf 11-29, a part left where it is is not re-sent)
	// (to-do 406 C5: SlAx / SwAx - the local axis it slides along / turns about (a drawer out along +Y, a wall cupboard's flap
	//  up about X); Sc0 -> Sc1 - its scale shut -> open (a TV's picture, a lamp's glow, a curtain drawn, the coffee's stream))
	/** The furniture's kinds (to-do 406 C5): a door or drawer (the closer pulls it shut 4 s after you've gone), a switch (stays
	 *  as set: TV, lamp, curtain, recliner) or a push button (goes back by itself after a few seconds: the coffee machine). */
	enum class EFurn : uint8 { Door, Switch, Push };
	// (owner's door rule, 2026-11-12 / to-do 20: only sliding doors open by themselves; every other door with the use key
	// E / X, shown in the Buttons panel, and a door closer pulls it shut 4 s after you've gone)
	struct FDoor { FString Id; FVector At; float Reach = 2.6f; float K = 0; TArray<FPart> Parts; bool bSpin = false; bool bSlide = false; bool bOpen = false; float Away = 0.f; bool bPax = false; bool bHand = false; bool bFurn = false; EFurn Kind = EFurn::Door; float Hold = 4.f; FVector HandleW = FVector::ZeroVector; int32 JwGate = 0; int32 JwIx = -2; FVector AtW = FVector::ZeroVector; };   // bPax: a sliding door passengers use (AtW: where, world)
	/** A gate's jetway door: is its jetway (the one whose rotunda is right outside it; JwIx, found once) docked at an aircraft now? */
	bool JetwayDocked(FDoor& D);
	/** The no-smoking sticker on an entrance door's sliding leaf (owner, 2026-11-12): a small square on the glass at eye
	 *  height, seen from both sides, carried along as the leaf slides (/Game/Signs, Tools/set_no_smoking_sign.py). */
	void AddSticker(FPart& Leaf);
	TArray<FDoor> Doors;
	/** The gate seats left out of the way into a jetway door (ReplaceSeats; model space): never a place to sit. */
	TArray<FVector> LaneSeats;
public:
	/** A hinged door within reach of you that you face (world feet position, the way you look): its open state; false when none. */
	static bool DoorNear(const FVector& Feet, const FVector& Facing, bool& bIsOpen);
	/** E / X at a hinged door you face: opens or closes it. True when there was one. */
	static bool UseDoor(const APawn* Me);
	/** A hinged staff door whose middle is within 2 m of a point, for staff (their badge): bOpen keeps it open this frame (it
	 *  shuts by itself 4 s after the last one). How far it is open (0..1); -1: no such door here. */
	static float StaffDoor(const FVector& World, bool bOpen);
	/** Shuts that door again behind a staff member (OfficeCall: the office door closed by hand). */
	static void StaffDoorShut(const FVector& World);
	/** That door moved by a hand on its handle (OfficeCall: the leaf follows the hand): put at K (0..1) now, this frame
	 *  (its closer and the doorway rule leave it alone while held). False: no such door. */
	static bool StaffDoorHold(const FVector& World, float K);
	/** Where a point on that door's leaf (given where it is with the door shut, world) is now, and how far it is open. */
	static bool StaffDoorPoint(const FVector& World, const FVector& RestPoint, FVector& Now, float& K);
	/** The crew section's furniture doors (to-do 406 C4a: a locker's, a shower's or a WC's door, the badge gate's flaps -
	 *  nodes F1-CREW-.../DOOR and .../FLAP-W/-E), found by their exact node name. Where its hinge is (world), where its
	 *  handle is now (world, moved with the leaf) and how far it is open. False: no such door in any model. */
	static bool FurnDoor(const FString& Id, FVector& HingeW, FVector& HandleW, float& K);
	/** That furniture door moved by a hand on its handle: put at K (0..1) this frame (left alone by its closer while held). */
	static bool FurnDoorHold(const FString& Id, float K);
	/** That furniture door opened (a badge gate's flap after the badge tap) or let go to its closer; how far it is open, -1: none. */
	static float FurnDoorOpen(const FString& Id, bool bOpen);
	/** The thing you face within reach (E / X): what it is ("door", "drawer", "flap", "switch", "curtain", "recline", "coffee",
	 *  "locker"), whether it is open / on, and the mesh instance to outline. False: none. (to-do 406 C5) */
	static bool UseNear(const FVector& Eye, const FVector& Facing, FString& What, bool& bIsOpen, class UPrimitiveComponent** Mesh = nullptr, int32* Item = nullptr);
	/** A crew-section locker's owner (FADPPerson.Locker), "" when nobody has it: the player opens only a free one or their own
	 *  (the first free one they open becomes theirs for the session; ADP.MasterKey 1 opens all, the manager's key). */
	static FString LockerOwner(const UObject* Ctx, const FString& LockerId);
	static FString PlayerLocker;
	/** UseDoor's short note for the screen ("Locked - ...'s locker"), empty when none. */
	static FString UseNote;
	/** For the -UIDoorRule test: a hinged door's place (world) and how many doors slide / swing. */
	static bool TestHingedDoor(FVector& At, int32& NSlide, int32& NHinged);
	/** The passengers' sliding doors (entrances, arrivals, security, into the airside lobby) opened now: the walkers' map
	 *  is made with them open (PaxNav.h). The staff's, the apron's and the jetways' stay shut. */
	static int32 OpenPassengerDoors();
	/** The gates' jetway doors (D-F2-GATE-<n>-JW): how far each is open (0..1; -1: the gate has none), and the gates (bit n - 1)
	 *  whose door may open for passengers now - its jetway docked and a flight boarding or getting off there (APaxFlow::GateDoors). */
	static float GateDoorK[33];
	static uint32 GateDoorsOn;
private:
	int32 FindDoor(const FVector& Feet, const FVector& Facing) const;
	/** A furniture part you look at: its handle within 1.7 m of your eyes and within about 25 degrees of where you look. */
	int32 FindFurn(const FVector& Eye, const FVector& Facing, float& BestD) const;
	/** A furniture door's handle where it is now (world): carried along with its leaf / drawer. */
	FVector HandleNow(const FDoor& D) const;
	static TArray<TWeakObjectPtr<ABabylonModel>> AllModels;
	// every node kept after placing (for the moving parts): its name, glTF mesh, place in root space, children, instance
	TArray<FString> NName; TArray<int32> NMesh; TArray<FTransform> NRoot; TArray<TArray<int32>> NKids;
	TArray<TPair<UInstancedStaticMeshComponent*, int32>> NInst;
	struct FGroup { TArray<FInst> Inst; FTransform Last; bool bMoved = false; };   // (Last: where it was put, perf 11-29: the same place again is not re-sent)
	TArray<FGroup> Groups;
	TSet<UInstancedStaticMeshComponent*> MovedLists;
	int32 MakeGroup(const TArray<int32>& Picked, const FTransform& Pivot);
	float Clock = 0;
	void MovePart(FPart& P, float E, float Spin);
	/** A part's place (in its parent's frame) at E (0 shut .. 1 open): slid, turned, scaled. */
	static FTransform Pose(const FPart& P, float E);
	/** The model's light fittings made to shine (Babylon draws them glowing; here they also light the rooms): the hall's
	 *  downlights under the wave roof as spotlights, the rooms' ceiling lamps as soft lights, the jetways' LED strips as
	 *  rows of lights; and every glowing material brighter so it blooms. */
	/** The lamps' light into the rooms and their base brightness: always on, but by day the daylight outshines them
	 *  (owner, 2026-11-09), so how much they light the walls and floors follows the sun: full in the dark, dusk and
	 *  dawn, about a fifth at midday, changing as smoothly as the daylight does. The lamps' faces stay lit. */
	UPROPERTY() TArray<TObjectPtr<class ULocalLightComponent>> LampLights;
	/** Every room lamp's panel(s) and light, checked once the model stands (owner, 2026-11-18: square lamps floating in
	 *  the sky outside): a lamp with no ceiling right over it - nothing for it to hang from - is taken out, its light
	 *  too, and written to the log (its room, where it is, whether there is a floor under it). */
	struct FLampRec { TArray<TPair<UInstancedStaticMeshComponent*, int32>> Panels, Fits; FBox Face = FBox(ForceInit); class ULocalLightComponent* Light = nullptr; FString Room; };
	TArray<FLampRec> LampRecs; float LampCheckIn = -1.f;
	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> PanelLists;
	void CheckLamps();
	TArray<float> LampBase;
	float LampScale = -1.f;
	void LampsByDaylight();
	/** The model's paint scheme from Data/babylon-<name>-livery.json ("livery": "adp" / "white"; -Livery=<name> on the
	 *  command line wins): each named material of the import swapped for the livery's material instance (the A320's house
	 *  livery: Tools/make_a320_livery.py). "white" or no file: the import's own materials. */
	void ApplyLivery(const FString& Name);
	/** Whites as real paint, strong non-lamp glows halved (Unreal lights them far more than Babylon did). */
	void ToneDown();
	/** The entrance canopies' undersides matte (not lamps), the entrance doors' glass as the facade's. */
	void MatchSurfaces();
	/** The gates' (and every other) row of seats: the Babylon boxes hidden, our detailed Nanite seating in their place
	 *  (Tools/make_gate_seat.py: a seat per place on the beam, X-legs with armrests at the ends and every third seat,
	 *  armrests between the others). */
	void ReplaceSeats(const TArray<TSharedPtr<FJsonValue>>& Nodes, const TArray<FTransform>& NodeWorld, const TArray<TPair<UInstancedStaticMeshComponent*, int32>>& NodeInst);
	void LightFittings(const TArray<TSharedPtr<FJsonValue>>& Nodes, const TArray<FTransform>& NodeWorld, const TArray<TPair<UInstancedStaticMeshComponent*, int32>>& NodeInst);
	void FinishWalkways(const TArray<TSharedPtr<FJsonValue>>& Nodes, const TArray<FTransform>& NodeWorld, const TArray<TPair<UInstancedStaticMeshComponent*, int32>>& NodeInst);
	#pragma endregion
};
