#include "TURaceTrigger.h"

#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "TURaceGameMode.h"
#include "TUVehiclePawn.h"

ATURaceTrigger::ATURaceTrigger()
{
	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	Box->SetBoxExtent(FVector(50.f));      // Unity unit cube; actor scale = Unity scale
	Box->SetCollisionProfileName(TEXT("Trigger"));
	Box->SetGenerateOverlapEvents(true);
	Box->ShapeColor = FColor::Green;
	RootComponent = Box;
}

void ATURaceTrigger::BeginPlay()
{
	Super::BeginPlay();
	Box->OnComponentBeginOverlap.AddDynamic(this, &ATURaceTrigger::HandleOverlap);
	SetTriggerActive(bStartActive);
}

void ATURaceTrigger::SetTriggerActive(bool bActive)
{
	bIsActive = bActive;
	Box->SetCollisionEnabled(bActive ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
	if (bActive) { Box->UpdateOverlaps(); }
}

void ATURaceTrigger::HandleOverlap(UPrimitiveComponent*, AActor* Other, UPrimitiveComponent*, int32, bool, const FHitResult&)
{
	const APawn* Pawn = Cast<APawn>(Other);
	if (!bIsActive || !Pawn || !Pawn->IsPlayerControlled()) { return; }
	if (ATURaceGameMode* GM = GetWorld()->GetAuthGameMode<ATURaceGameMode>())
	{
		GM->OnRaceTrigger(this);
	}
}
