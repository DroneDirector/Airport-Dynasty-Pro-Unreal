// The terminal's CCTV (owner, 2026-11-29; plan Tools/make_cctv_blueprint.py -> Data/cctv.json, docs/CCTV-Plan.md):
// the 96 planned cameras really hung in the terminal, each a PTZ dome (the jetways' dome, Art/JetwayCamera) on a short
// wall arm on a flat wall or column face about 3.2 m up, or on a drop pole from the ceiling where no wall works.
// One shared capture rig renders only the camera being watched, at the watching screen's size, ~20 fps, with the CCTV
// overlay (number, name, floor, game date/time, REC, pan/tilt/zoom) drawn into the picture. Step 2 (the CCTV app on
// the office laptop and the tablet) uses Cameras(), Watch(), Pan/Tilt/Zoom() and Texture().
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TerminalCctv.generated.h"

struct FTerminalPlan;

/** PTZ limits, as a real indoor PTZ dome (degrees; speeds in degrees a second). */
namespace CctvPtz
{
	inline constexpr float PanMax = 170.f;
	inline constexpr float TiltUp = 10.f;
	inline constexpr float TiltDown = -70.f;
	inline constexpr float FovWide = 70.f;
	inline constexpr float FovTele = 15.f;
	inline constexpr float PanSpeed = 90.f;
	inline constexpr float TiltSpeed = 60.f;
	inline constexpr float ZoomSpeed = 25.f;
}

/** One camera, as the app lists it. */
struct FCctvCam
{
	int32 Id = 0;            // 1..96, the number on the blueprint
	int32 Floor = 1;
	FString Name, Category;  // what it watches; its room group (Entrances, Grand Hall, Security, ...)
	float PlanX = 0, PlanZ = 0, PlanYaw = 0;   // the plan's spot (metres) and look (degrees, 0 east, 90 airside)
	bool bPlaced = false, bCeiling = false;    // hung at all; on a drop pole (no wall worked)
	FVector Mount = FVector::ZeroVector;       // the dome's plate (world)
	FVector Lens = FVector::ZeroVector;        // where the picture is taken from (world)
	float HomeYaw = 0;                         // world yaw the camera faces at rest
	float Moved = 0;                           // metres from the plan spot
	// the head now and where it is being driven to (degrees; pan relative to HomeYaw)
	float Pan = 0, Tilt = -20.f, Fov = 70.f;
	float PanTo = 0, TiltTo = -20.f, FovTo = 70.f;
	int32 DomeIx = INDEX_NONE;
};

UCLASS()
class AIRPORTDYNASTYPRO_API ATerminalCctv : public AActor
{
	GENERATED_BODY()
public:
	ATerminalCctv();
	/** Hangs every camera of Data/cctv.json (with the terminal). */
	void Build(const FTerminalPlan& Plan);
	virtual void Tick(float Dt) override;
	virtual void EndPlay(const EEndPlayReason::Type Why) override;

	static ATerminalCctv* Get(const UWorld* W);

	/** The cameras (in number order) and the room groups in the order the app shows them. */
	const TArray<FCctvCam>& Cameras() const { return Cams; }
	static const TArray<FString>& Categories();

	/** Watch a camera (its Id): the feed cuts to it once its first picture is complete. False if there is no such camera. */
	bool Watch(int32 Id);
	/** Stop the feed (no capture at all). The feed also stops by itself 2 s after Texture() was last asked for. */
	void StopWatching();
	int32 Watching() const { return LiveId; }
	/** Drive the watched camera's head (degrees; zoom = FOV change, negative zooms in). Motor speed limits apply. */
	void Pan(float DeltaDeg);
	void Tilt(float DeltaDeg);
	void Zoom(float DeltaFovDeg);
	/** The screen's size the feed is drawn at (pixels, e.g. the laptop's or the tablet's CCTV view). */
	void SetScreenSize(int32 W, int32 H);
	/** The feed with its overlay (keep asking while it is shown: that keeps it live). */
	class UTexture* Texture();


private:
	TArray<FCctvCam> Cams;
	UPROPERTY() TObjectPtr<class UInstancedStaticMeshComponent> Domes;
	UPROPERTY() TObjectPtr<class UInstancedStaticMeshComponent> Arms;
	UPROPERTY() TObjectPtr<class UInstancedStaticMeshComponent> Poles;
	UPROPERTY() TObjectPtr<class USceneCaptureComponent2D> Cap;
	UPROPERTY() TObjectPtr<class UTextureRenderTarget2D> Raw;
	UPROPERTY() TObjectPtr<class UTextureRenderTarget2D> Out;
	int32 LiveId = 0, PendingId = 0, PendingFrames = 0;
	int32 ScreenW = 1280, ScreenH = 720;
	float CapClock = 0, AskedAt = -100.f, AnimClock = 0;
	bool bOutValid = false;
	TMap<TWeakObjectPtr<class USkeletalMeshComponent>, uint8> AnimKept;   // people kept animating in the view: their own setting

	bool Place(FCctvCam& C, const FTerminalPlan& Plan);
	bool FindWall(const FCctvCam& C, const FVector& Spot, float FloorZ, float CeilZ, float MountZ, FVector& Hit, FVector& Normal) const;
	FCctvCam* Find(int32 Id);
	void EnsureRig();
	void ViewOf(const FCctvCam& C, FVector& At, FRotator& Rot) const;
	void Capture(const FCctvCam& C);
	void DrawOverlay(const FCctvCam& C);
	void KeepPeopleAnimating(const FCctvCam* C);
	void TurnDome(const FCctvCam& C);
	static TWeakObjectPtr<ATerminalCctv> Current;
};
