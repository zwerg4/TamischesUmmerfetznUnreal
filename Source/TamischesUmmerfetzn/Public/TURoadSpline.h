// Version 4 race track: a closed spline that generates the drivable road (asphalt with markings),
// kerbs in corners, gravel shoulders, guardrails and the start/finish line as procedural mesh.
// Move the spline points in the editor and the whole road rebuilds. Also used for lap/sector tracking,
// car reset and the autopilot.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TURoadSpline.generated.h"

class USplineComponent;
class UProceduralMeshComponent;
class UMaterialInterface;

UCLASS()
class TAMISCHESUMMERFETZN_API ATURoadSpline : public AActor
{
	GENERATED_BODY()

public:
	ATURoadSpline();
	virtual void OnConstruction(const FTransform& Transform) override;

	UPROPERTY(VisibleAnywhere) TObjectPtr<USplineComponent> Spline;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UProceduralMeshComponent> RoadMesh;

	/** Initial track centre line (local space). Used to (re)initialise the spline; edit the spline directly afterwards. */
	UPROPERTY(EditAnywhere, Category = "Track") TArray<FVector> TrackPoints;
	UFUNCTION(CallInEditor, Category = "Track") void ResetSplineFromTrackPoints();

	UPROPERTY(EditAnywhere, Category = "Track") float RoadWidth = 1300.f;
	UPROPERTY(EditAnywhere, Category = "Track") float KerbWidth = 110.f;
	UPROPERTY(EditAnywhere, Category = "Track") float ShoulderWidth = 380.f;
	UPROPERTY(EditAnywhere, Category = "Track") float RailHeight = 85.f;
	UPROPERTY(EditAnywhere, Category = "Track") float SampleStep = 250.f;
	/** Kerbs appear where the track turns tighter than this radius (cm). */
	UPROPERTY(EditAnywhere, Category = "Track") float KerbMaxRadius = 25000.f;
	UPROPERTY(EditAnywhere, Category = "Track") bool bGuardrails = true;

	UPROPERTY(EditAnywhere, Category = "Track|Materials") TObjectPtr<UMaterialInterface> RoadMaterial;
	UPROPERTY(EditAnywhere, Category = "Track|Materials") TObjectPtr<UMaterialInterface> KerbMaterial;
	UPROPERTY(EditAnywhere, Category = "Track|Materials") TObjectPtr<UMaterialInterface> ShoulderMaterial;
	UPROPERTY(EditAnywhere, Category = "Track|Materials") TObjectPtr<UMaterialInterface> RailMaterial;
	UPROPERTY(EditAnywhere, Category = "Track|Materials") TObjectPtr<UMaterialInterface> StartLineMaterial;

	// race settings used by ATURaceGameMode
	UPROPERTY(EditAnywhere, Category = "Race") int32 Laps = 2;
	UPROPERTY(EditAnywhere, Category = "Race") int32 Sectors = 4;
	UPROPERTY(EditAnywhere, Category = "Race") FString TrackKey = TEXT("trackAlpine");

	float GetTrackLength() const;
	/** Distance along the track (0 = start/finish line) of the closest point to a world location. */
	float GetDistanceAlongTrack(const FVector& WorldLocation) const;
	/** Road centre transform (heading along the track) at a distance. */
	FTransform GetTrackTransformAtDistance(float Distance) const;
	FTransform GetTrackTransformNear(const FVector& WorldLocation) const;

	UFUNCTION(CallInEditor, Category = "Track") void RebuildMesh();

private:
	void SyncSplineIfNeeded();
};
