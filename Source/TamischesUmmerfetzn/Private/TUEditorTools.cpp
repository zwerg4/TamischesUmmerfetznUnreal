#include "TUEditorTools.h"

#include "Engine/World.h"
#include "Landscape.h"
#include "LandscapeInfo.h"
#include "LandscapeProxy.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"

ALandscape* UTUEditorTools::CreateLandscapeFromRaw(UObject* WorldContextObject, const FString& HeightmapPath, int32 ComponentsPerSide,
	int32 SectionsPerComponent, int32 QuadsPerSection, FVector Location, FVector Scale, UMaterialInterface* Material)
{
#if WITH_EDITOR
	UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!World) { UE_LOG(LogTemp, Error, TEXT("CreateLandscapeFromRaw: no world")); return nullptr; }

	const int32 Size = ComponentsPerSide * SectionsPerComponent * QuadsPerSection + 1;
	TArray<uint8> Bytes;
	if (!FFileHelper::LoadFileToArray(Bytes, *HeightmapPath) || Bytes.Num() != Size * Size * 2)
	{
		UE_LOG(LogTemp, Error, TEXT("CreateLandscapeFromRaw: %s has %d bytes, expected %d"), *HeightmapPath, Bytes.Num(), Size * Size * 2);
		return nullptr;
	}
	TArray<uint16> Heights;
	Heights.SetNumUninitialized(Size * Size);
	FMemory::Memcpy(Heights.GetData(), Bytes.GetData(), Bytes.Num());

	TMap<FGuid, TArray<uint16>> HeightDataPerLayers;
	HeightDataPerLayers.Add(FGuid(), MoveTemp(Heights));
	TMap<FGuid, TArray<FLandscapeImportLayerInfo>> MaterialLayerDataPerLayers;
	MaterialLayerDataPerLayers.Add(FGuid(), TArray<FLandscapeImportLayerInfo>());

	ALandscape* Landscape = World->SpawnActor<ALandscape>(Location, FRotator::ZeroRotator);
	Landscape->LandscapeMaterial = Material;
	Landscape->SetActorRelativeScale3D(Scale);
	Landscape->StaticLightingLOD = 0;
	Landscape->Import(FGuid::NewGuid(), 0, 0, Size - 1, Size - 1, SectionsPerComponent, QuadsPerSection, HeightDataPerLayers,
		nullptr, MaterialLayerDataPerLayers, ELandscapeImportAlphamapType::Additive, TArrayView<const FLandscapeLayer>());

	if (ULandscapeInfo* Info = Landscape->GetLandscapeInfo())
	{
		Info->UpdateLayerInfoMap(Landscape);
	}
	Landscape->SetActorLabel(TEXT("Landscape"));
	UE_LOG(LogTemp, Display, TEXT("CreateLandscapeFromRaw: created %dx%d landscape"), Size, Size);
	return Landscape;
#else
	return nullptr;
#endif
}
