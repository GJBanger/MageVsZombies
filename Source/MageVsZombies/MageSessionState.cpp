#include "MageSessionState.h"
#include "EngineUtils.h"
#include "FireballProjectile.h"
#include "IceCone.h"
#include "ZombieCharacter.h"
#include "MageVsZombiesCharacter.h"
#include "GameFramework/Controller.h"

void AMageSessionState::BeginPlay()
{
	StartedAt = GetWorld()->GetTimeSeconds();
	Super::BeginPlay();
}

float AMageSessionState::GetSurvivalTime() const
{
	return IsGameOver() ? FinalTime : FMath::Max(0.f, float(GetWorld()->GetTimeSeconds() - StartedAt));
}

float AMageSessionState::GetTimeUntilNextWave() const
{
	return IsGameOver() ? 0.f : FMath::Max(0.f, float(NextWaveAt - GetWorld()->GetTimeSeconds()));
}

void AMageSessionState::RecordKill(AController* Source)
{
	if (IsGameOver() || !Source || !Source->IsPlayerController() ||
		!Cast<AMageVsZombiesCharacter>(Source->GetPawn())) return;
	++Kills;
	OnKillsChanged.Broadcast(Kills);
}

void AMageSessionState::FinishSession()
{
	if (IsGameOver()) return;
	FinalTime = GetSurvivalTime();
	Phase = EMageSessionPhase::GameOver;

	// Leave world time running for the death montage.
	for (TActorIterator<AZombieCharacter> It(GetWorld()); It; ++It) It->StopForGameOver();
	for (TActorIterator<AFireballProjectile> It(GetWorld()); It; ++It) It->Destroy();
	for (TActorIterator<AIceCone> It(GetWorld()); It; ++It) It->Destroy();
	OnGameOver.Broadcast(Kills, FinalTime);
}
