#include "TUTerrain.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "ProceduralMeshComponent.h"
#include "StaticMeshResources.h"

ATUTerrain::ATUTerrain()
{
	Visual = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Visual"));
	Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Visual->SetMobility(EComponentMobility::Static);
	RootComponent = Visual;

	Collision = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Collision"));
	Collision->SetupAttachment(Visual);
	Collision->bUseComplexAsSimpleCollision = true;
	Collision->bUseAsyncCooking = false;
	Collision->SetCollisionProfileName(TEXT("BlockAll"));
	Collision->SetVisibility(false);
	Collision->SetHiddenInGame(true);
	Collision->SetCastShadow(false);
}

void ATUTerrain::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Visual->SetStaticMesh(TerrainMesh);
}

void ATUTerrain::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	if (GetWorld() && GetWorld()->IsGameWorld())
	{
		BuildCollision();
	}
}

void ATUTerrain::BuildCollision()
{
	if (bCollisionBuilt || !TerrainMesh) { return; }
	const FStaticMeshRenderData* RD = TerrainMesh->GetRenderData();
	if (!RD || RD->LODResources.Num() == 0)
	{
		UE_LOG(LogTemp, Error, TEXT("TUTerrain: no render data for %s"), *TerrainMesh->GetName());
		return;
	}
	const FStaticMeshLODResources& LOD = RD->LODResources[0];
	const FPositionVertexBuffer& PosBuf = LOD.VertexBuffers.PositionVertexBuffer;
	const int32 NumVerts = PosBuf.GetNumVertices();

	TArray<FVector> Verts;
	Verts.SetNumUninitialized(NumVerts);
	for (int32 i = 0; i < NumVerts; ++i) { Verts[i] = FVector(PosBuf.VertexPosition(i)); }

	TArray<uint32> Idx32;
	LOD.IndexBuffer.GetCopy(Idx32);
	TArray<int32> Tris;
	Tris.SetNumUninitialized(Idx32.Num());
	for (int32 i = 0; i < Idx32.Num(); ++i) { Tris[i] = (int32)Idx32[i]; }

	if (NumVerts == 0 || Tris.Num() == 0)
	{
		UE_LOG(LogTemp, Error, TEXT("TUTerrain: mesh data not CPU accessible (verts=%d idx=%d)"), NumVerts, Tris.Num());
		return;
	}

	Collision->CreateMeshSection(0, Verts, Tris, TArray<FVector>(), TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>(), true);
	bCollisionBuilt = true;
	UE_LOG(LogTemp, Display, TEXT("TUTerrain: collision built (%d verts, %d tris)"), NumVerts, Tris.Num() / 3);
}
