// Editor-only helpers exposed to Python (Tools/TrackV4/ue_build_v4.py).
#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "TUEditorTools.generated.h"

class ALandscape;
class UMaterialInterface;

UCLASS()
class TAMISCHESUMMERFETZN_API UTUEditorTools : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Creates a native Landscape from a raw 16-bit little-endian heightmap (SizeVerts x SizeVerts,
	 * SizeVerts = ComponentsPerSide * SectionsPerComponent * QuadsPerSection + 1).
	 */
	UFUNCTION(BlueprintCallable, Category = "TU|Editor", meta = (WorldContext = "WorldContextObject"))
	static ALandscape* CreateLandscapeFromRaw(UObject* WorldContextObject, const FString& HeightmapPath, int32 ComponentsPerSide,
		int32 SectionsPerComponent, int32 QuadsPerSection, FVector Location, FVector Scale, UMaterialInterface* Material);
};
