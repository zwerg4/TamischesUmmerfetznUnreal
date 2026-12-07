// PreEndTrigger / EndTrigger / CaveTrigger from the Unity scene.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TURaceTrigger.generated.h"

class UBoxComponent;

UENUM(BlueprintType)
enum class ETUTriggerType : uint8
{
	PreEnd,
	End,
};

UCLASS()
class TAMISCHESUMMERFETZN_API ATURaceTrigger : public AActor
{
	GENERATED_BODY()

public:
	ATURaceTrigger();

	UPROPERTY(VisibleAnywhere) TObjectPtr<UBoxComponent> Box;
	UPROPERTY(EditAnywhere, Category = "Trigger") ETUTriggerType TriggerType = ETUTriggerType::PreEnd;
	/** Unity GameObject active state at scene start (EndTrigger starts inactive). */
	UPROPERTY(EditAnywhere, Category = "Trigger") bool bStartActive = true;

	void SetTriggerActive(bool bActive);
	bool IsTriggerActive() const { return bIsActive; }

protected:
	virtual void BeginPlay() override;

	UFUNCTION()
	void HandleOverlap(UPrimitiveComponent* OverlappedComp, AActor* Other, UPrimitiveComponent* OtherComp, int32 BodyIndex, bool bFromSweep, const FHitResult& Sweep);

	bool bIsActive = true;
};
