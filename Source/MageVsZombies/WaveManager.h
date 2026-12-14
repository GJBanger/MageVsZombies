#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WaveManager.generated.h"

class AZombieCharacter;
class ATargetPoint;
class AMageSessionState;

UCLASS()
class AWaveManager : public AActor
{
	GENERATED_BODY()

public:
	AWaveManager();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	UPROPERTY(EditInstanceOnly, Category="Waves")
	TSubclassOf<AZombieCharacter> ZombieClass;

	UPROPERTY(EditAnywhere, Category="Waves", meta=(ClampMin="1"))
	int32 InitialZombieCount = 5;

	UPROPERTY(EditAnywhere, Category="Waves", meta=(ClampMin="0"))
	int32 ZombiesPerWaveIncrement = 3;

	UPROPERTY(EditAnywhere, Category="Waves", meta=(ClampMin="1"))
	int32 MaxZombiesPerWave = 30;

	UPROPERTY(EditAnywhere, Category="Waves", meta=(ClampMin="1"))
	int32 MaxAliveZombies = 15;

	UPROPERTY(EditAnywhere, Category="Waves", meta=(ClampMin="0"))
	float TimeBetweenWaves = 8.f;

	UPROPERTY(EditAnywhere, Category="Waves", meta=(ClampMin="0.1"))
	float SpawnInterval = 0.7f;

	UPROPERTY(EditAnywhere, Category="Waves", meta=(ClampMin="0"))
	float MinSpawnDistanceFromPlayer = 1200.f;

	UPROPERTY(EditAnywhere, Category="Waves", meta=(ClampMin="0"))
	float PreparationTime = 4.f;

	UPROPERTY(EditAnywhere, Category="Waves", meta=(ClampMin="0"))
	float AlertDelay = 3.f;

	UPROPERTY(EditAnywhere, Category="Waves", meta=(ClampMin="0"))
	float CorpseLifetime = 8.f;

private:
	UPROPERTY(Transient)
	TObjectPtr<AMageSessionState> Session;

	TArray<TWeakObjectPtr<ATargetPoint>> Points;
	TMap<TWeakObjectPtr<AZombieCharacter>, double> Active;
	FTimerHandle UpdateTimer;
	double NextSpawn = 0;
	int32 Pending = 0;
	int32 Cursor = 0;

	void UpdateWaves();
	AZombieCharacter* TrySpawn();
	void PublishCounts();
	void OnZombieDied(AZombieCharacter* Zombie);
	UFUNCTION()
	void StopWaves(int32 Kills, float SurvivalTime);
};
