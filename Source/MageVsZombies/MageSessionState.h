#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "MageSessionState.generated.h"

UENUM(BlueprintType)
enum class EMageSessionPhase : uint8
{
	Playing,
	GameOver
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FMageKillsChanged, int32, Kills);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FMageGameOver, int32, Kills, float, SurvivalTime);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FMageWaveChanged, int32, Wave, int32, Alive, int32, Remaining);

UCLASS()
class AMageSessionState : public AGameStateBase
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;

	UFUNCTION(BlueprintPure, Category="Session")
	bool IsGameOver() const { return Phase == EMageSessionPhase::GameOver; }

	UFUNCTION(BlueprintPure, Category="Session")
	int32 GetKills() const { return Kills; }

	UFUNCTION(BlueprintPure, Category="Session")
	float GetSurvivalTime() const;

	UFUNCTION(BlueprintPure, Category="Session")
	int32 GetTotalKills() const { return GetKills(); }

	UFUNCTION(BlueprintPure, Category="Waves")
	float GetTimeUntilNextWave() const;

	UPROPERTY(BlueprintReadOnly, Category="Waves")
	int32 CurrentWave = 0;

	UPROPERTY(BlueprintReadOnly, Category="Waves")
	int32 AliveZombies = 0;

	/** Living enemies plus those still waiting to spawn in this wave. */
	UPROPERTY(BlueprintReadOnly, Category="Waves")
	int32 RemainingZombies = 0;

	UPROPERTY(BlueprintAssignable, Category="Waves")
	FMageWaveChanged OnWaveChanged;

	UPROPERTY(BlueprintAssignable, Category="Session")
	FMageKillsChanged OnKillsChanged;

	UPROPERTY(BlueprintAssignable, Category="Session")
	FMageGameOver OnGameOver;

	void RecordKill(AController* Source);
	void FinishSession();

private:
	friend class AWaveManager;
	double NextWaveAt = -1;
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Session", meta=(AllowPrivateAccess="true"))
	EMageSessionPhase Phase = EMageSessionPhase::Playing;

	int32 Kills = 0;
	double StartedAt = 0;
	float FinalTime = 0;
};
