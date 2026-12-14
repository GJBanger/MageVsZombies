#include "WaveManager.h"
#include "MageAudio.h"
#include "MageSessionState.h"
#include "ZombieCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Engine/TargetPoint.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "NavigationSystem.h"
#include "NavigationPath.h"
#include "TimerManager.h"

AWaveManager::AWaveManager()
{
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Origin")));
}

void AWaveManager::BeginPlay()
{
	Super::BeginPlay();
	Session = GetWorld()->GetGameState<AMageSessionState>();
	if (!Session || Session->IsGameOver() || !ZombieClass) return;

	for (TActorIterator<ATargetPoint> It(GetWorld()); It; ++It)
		if (It->ActorHasTag(TEXT("ZombieSpawn"))) Points.Add(*It);
	if (!ensure(!Points.IsEmpty())) return;

	Session->OnGameOver.AddDynamic(this, &AWaveManager::StopWaves);
	UMageAudio::Play(this, EMageSound::Courtyard);
	Session->NextWaveAt = GetWorld()->GetTimeSeconds() + PreparationTime;
	GetWorldTimerManager().SetTimer(UpdateTimer, this, &AWaveManager::UpdateWaves, .1f, true);
}

void AWaveManager::EndPlay(const EEndPlayReason::Type Reason)
{
	GetWorldTimerManager().ClearTimer(UpdateTimer);
	if (IsValid(Session)) Session->OnGameOver.RemoveDynamic(this, &AWaveManager::StopWaves);
	Super::EndPlay(Reason);
}

void AWaveManager::StopWaves(int32, float)
{
	GetWorldTimerManager().ClearTimer(UpdateTimer);
	Session->NextWaveAt = -1;
}

void AWaveManager::PublishCounts()
{
	Session->AliveZombies = Active.Num();
	Session->RemainingZombies = Pending + Active.Num();
	if (Session->RemainingZombies == 0 && Session->NextWaveAt < 0)
		Session->NextWaveAt = GetWorld()->GetTimeSeconds() + TimeBetweenWaves;
	Session->OnWaveChanged.Broadcast(Session->CurrentWave, Session->AliveZombies, Session->RemainingZombies);
}

void AWaveManager::OnZombieDied(AZombieCharacter* Zombie)
{
	if (!Active.Remove(Zombie)) return;
	Zombie->SetLifeSpan(FMath::Max(CorpseLifetime, Zombie->DeathAnimationLength() + .5f));
	if (!Session->IsGameOver()) PublishCounts();
}

void AWaveManager::UpdateWaves()
{
	if (Session->IsGameOver()) return;
	const double Now = GetWorld()->GetTimeSeconds();
	if (Session->NextWaveAt >= 0)
	{
		if (Now < Session->NextWaveAt) return;
		Session->NextWaveAt = -1;
		const int64 Desired = InitialZombieCount + int64(Session->CurrentWave) * ZombiesPerWaveIncrement;
		Pending = FMath::Clamp<int64>(Desired, 1, MaxZombiesPerWave);
		++Session->CurrentWave;
		UMageAudio::Play(this, EMageSound::Wave);
		NextSpawn = Now;
		PublishCounts();
	}

	const int32 Before = Active.Num();
	for (auto It = Active.CreateIterator(); It; ++It)
	{
		auto* Zombie = It.Key().Get();
		if (!Zombie) It.RemoveCurrent();
		else if (Now >= It.Value() && !Zombie->IsAlert()) Zombie->AlertToHero();
	}
	if (Before != Active.Num()) PublishCounts();

	if (Pending == 0 || Active.Num() >= MaxAliveZombies || Now < NextSpawn) return;
	NextSpawn = Now + SpawnInterval;
	if (auto* Zombie = TrySpawn())
	{
		--Pending;
		Active.Add(Zombie, Now + AlertDelay);
		Zombie->OnDied.AddUObject(this, &AWaveManager::OnZombieDied);
		PublishCounts();
	}
}

AZombieCharacter* AWaveManager::TrySpawn()
{
	auto* World = GetWorld();
	auto* Hero = UGameplayStatics::GetPlayerCharacter(World, 0);
	auto* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	if (!Hero || !Nav || !Nav->GetDefaultNavDataInstance()) return nullptr;

	const auto* Capsule = ZombieClass.GetDefaultObject()->GetCapsuleComponent();
	const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
	const auto Shape = FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius() + 4.f, HalfHeight);
	// Bound work per tick even if every point is occupied or the player is airborne.
	for (int32 Attempt = 0; Attempt < FMath::Min(Points.Num(), 4); ++Attempt)
	{
		const auto* Point = Points[Cursor].Get();
		Cursor = (Cursor + 1) % Points.Num();
		if (!Point) continue;
		FNavLocation Projected;
		if (!Nav->ProjectPointToNavigation(Point->GetActorLocation(), Projected, FVector(45,45,120))) continue;
		const FVector Spawn = Projected.Location + FVector(0,0,HalfHeight + 4);
		if (FVector::Dist2D(Spawn, Hero->GetActorLocation()) < MinSpawnDistanceFromPlayer ||
			World->OverlapBlockingTestByChannel(Spawn, FQuat::Identity, ECC_Pawn, Shape)) continue;
		const auto* Path = UNavigationSystemV1::FindPathToLocationSynchronously(World, Projected.Location,
			Hero->GetNavAgentLocation(), Hero);
		if (!Path || !Path->IsValid() || Path->IsPartial()) continue;
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::DontSpawnIfColliding;
		return World->SpawnActor<AZombieCharacter>(ZombieClass, Spawn, Point->GetActorRotation(), Params);
	}
	return nullptr;
}
