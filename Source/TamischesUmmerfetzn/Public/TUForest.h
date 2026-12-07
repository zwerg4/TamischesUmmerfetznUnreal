// Holds the 343 Tree_2 / Tree_4 prefab instances of the Unity scene as instanced meshes.
// Unity trees had an invisible capsule trunk collider (child "Cylinder"); that is reproduced
// with a hidden instanced cylinder that only provides collision.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TUForest.generated.h"

class UHierarchicalInstancedStaticMeshComponent;
class UStaticMesh;

UCLASS()
class TAMISCHESUMMERFETZN_API ATUForest : public AActor
{
	GENERATED_BODY()

public:
	ATUForest();
	virtual void OnConstruction(const FTransform& Transform) override;

	UPROPERTY(EditAnywhere, Category = "Forest") TObjectPtr<UStaticMesh> TreeMeshA;
	UPROPERTY(EditAnywhere, Category = "Forest") TObjectPtr<UStaticMesh> TreeMeshB;
	UPROPERTY(EditAnywhere, Category = "Forest") TArray<FTransform> TreesA;
	UPROPERTY(EditAnywhere, Category = "Forest") TArray<FTransform> TreesB;
	/** Trunk collider transform relative to the tree root (Unity "Cylinder" child, 2m tall cylinder). */
	UPROPERTY(EditAnywhere, Category = "Forest") FTransform TrunkA;
	UPROPERTY(EditAnywhere, Category = "Forest") FTransform TrunkB;

	UFUNCTION(CallInEditor, Category = "Forest") void Rebuild();

	UPROPERTY(VisibleAnywhere) TObjectPtr<UHierarchicalInstancedStaticMeshComponent> InstancesA;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UHierarchicalInstancedStaticMeshComponent> InstancesB;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UHierarchicalInstancedStaticMeshComponent> Trunks;
};
