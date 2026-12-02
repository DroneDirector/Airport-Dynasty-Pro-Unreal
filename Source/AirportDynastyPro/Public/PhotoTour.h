// Photo mode for screenshots of the airport (started with -PhotoTour): after the world has settled it puts a camera
// at each set view in turn (the terminal from behind at an angle, from the front at an angle, close to the jetways),
// takes a picture without the interface into Saved/Screenshots, and closes the game.
// -PeopleShots=MH_137_police,MH_138_police,... (owner, 2026-12-01: a picture of every new airport worker and some
// passengers): instead of the views, each person stands in turn on the apron behind stands 10 and 11 (12-02), a full-length picture and one of the
// face and shoulders, then the next; the files are named after the person.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PhotoTour.generated.h"

UCLASS()
class AIRPORTDYNASTYPRO_API APhotoTour : public AActor
{
	GENERATED_BODY()

public:
	APhotoTour();
	virtual void Tick(float DeltaSeconds) override;

private:
	float Clock = 0;
	int32 Shot = -1;
	// the people pictures
	TArray<FString> Who;
	TWeakObjectPtr<AActor> Standing;
	class ACameraActor* Cam = nullptr;
	class APointLight* Fill = nullptr;
	float HeadZ = 160.f;
	// the apron spot (world, on the measured surface), the way from the person to the camera, the sun on the face
	bool bSpotSet = false, bParked = false, bSunSet = false;
	FVector Spot = FVector::ZeroVector, CamWay = FVector(0.f, -1.f, 0.f);
	bool bTermMeasured = false;   // (the terminal measured once for the passengers' pictures)
	FVector TermTop = FVector::ZeroVector, TermL = FVector::ZeroVector, TermR = FVector::ZeroVector;
	float MidSide = 1.f;   // (the medium shot's turn: +1 or -1, towards the sun for passengers)
	float SunLux = 10.f, SunOnFace = 0.f;
	void Shoot(const FString& Name);
	void PeopleTick();
};
