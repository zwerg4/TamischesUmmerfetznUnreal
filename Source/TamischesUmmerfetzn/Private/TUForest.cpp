#include "TUForest.h"

#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

ATUForest::ATUForest()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	auto Make = [this](const FName Name) {
		UHierarchicalInstancedStaticMeshComponent* C = CreateDefaultSubobject<UHierarchicalInstancedStaticMeshComponent>(Name);
		C->SetupAttachment(RootComponent);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCullDistances(0, 60000);
		return C;
	};
	InstancesA = Make(TEXT("TreesA"));
	InstancesB = Make(TEXT("TreesB"));

	Trunks = CreateDefaultSubobject<UHierarchicalInstancedStaticMeshComponent>(TEXT("Trunks"));
	Trunks->SetupAttachment(RootComponent);
	Trunks->SetCollisionProfileName(TEXT("BlockAll"));
	Trunks->SetVisibility(false);
	Trunks->SetHiddenInGame(true);
	Trunks->SetCastShadow(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cyl(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (Cyl.Succeeded()) { Trunks->SetStaticMesh(Cyl.Object); }
}

void ATUForest::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Rebuild();
}

void ATUForest::Rebuild()
{
	InstancesA->ClearInstances();
	InstancesB->ClearInstances();
	Trunks->ClearInstances();
	InstancesA->SetStaticMesh(TreeMeshA);
	InstancesB->SetStaticMesh(TreeMeshB);
	for (const FTransform& T : TreesA) { InstancesA->AddInstance(T, true); Trunks->AddInstance(TrunkA * T, true); }
	for (const FTransform& T : TreesB) { InstancesB->AddInstance(T, true); Trunks->AddInstance(TrunkB * T, true); }
}
