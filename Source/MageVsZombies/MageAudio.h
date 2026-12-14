#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "MageAudio.generated.h"

class USoundBase;

enum class EMageSound : uint8
{
	Roar, Claw, Impact, Fire, Blast, Ice, Wave, Death, Courtyard, Count
};

UCLASS()
class UMageAudio : public UWorldSubsystem
{
	GENERATED_BODY()
public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	static void Play(const AActor* Source, EMageSound Event, USoundBase* Override = nullptr);
private:
	UPROPERTY()
	TArray<TObjectPtr<USoundBase>> Sounds;
};
