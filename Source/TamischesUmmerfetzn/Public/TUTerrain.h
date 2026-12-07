// Unity Terrain replacement: the heightmap was exported as a static mesh (visual only).
// Collision is built at load time from the mesh's LOD0 triangles into an invisible procedural mesh,
// because complex collision on the imported 500k-triangle OBJ mesh does not get cooked reliably.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TUTerrain.generated.h"

class UStaticMeshComponent;
class UProceduralMeshComponent;
class UStaticMesh;

UCLASS()
class TAMISCHESUMMERFETZN_API ATUTerrain : public AActor
{
	GENERATED_BODY()

public:
	ATUTerrain();
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void PostInitializeComponents() override;

	UPROPERTY(EditAnywhere, Category = "Terrain") TObjectPtr<UStaticMesh> TerrainMesh;

	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Visual;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UProceduralMeshComponent> Collision;

private:
	void BuildCollision();
	bool bCollisionBuilt = false;
};
