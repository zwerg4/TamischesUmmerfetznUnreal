#include "TUSession.h"

#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "TUSportsCar.h"
#include "TUVehiclePawn.h"

FText UTUSession::CarName(ETUCarChoice Choice)
{
	switch (Choice)
	{
	case ETUCarChoice::SportsCar: return FText::FromString(TEXT("SPORTS CAR"));
	case ETUCarChoice::RallyCar: return FText::FromString(TEXT("RALLY CAR (CLASSIC)"));
	default: return FText::FromString(TEXT("TRACK DEFAULT"));
	}
}

UClass* UTUSession::GetCarClass() const
{
	switch (Car)
	{
	case ETUCarChoice::SportsCar: return ATUSportsCar::StaticClass();
	case ETUCarChoice::RallyCar: return ATUVehiclePawn::StaticClass();
	default: return nullptr;
	}
}

UAudioComponent* UTUSession::StartMusic(UObject* WorldContext, const TCHAR* SoundName, bool bPersistAcrossLevels)
{
	USoundBase* S = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/TU/Audio/%s.%s"), SoundName, SoundName));
	if (!S) { return nullptr; }
	UAudioComponent* A = UGameplayStatics::CreateSound2D(WorldContext, S, 1.f, 1.f, 0.f, nullptr, bPersistAcrossLevels, true);
	if (A) { A->FadeIn(MusicFadeIn, MusicVolume); }
	return A;
}
