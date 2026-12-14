#include "ZombieCharacter.h"
#include "MageAudio.h"
#include "ZombieAIController.h"
#include "MageSessionState.h"
#include "MageVsZombiesCharacter.h"
#include "MageVsZombies.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SphereComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "DrawDebugHelpers.h"
#include "TimerManager.h"

AZombieCharacter::AZombieCharacter()
{
	AIControllerClass = AZombieAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	GetCapsuleComponent()->InitCapsuleSize(40.f, 96.f);
	bUseControllerRotationYaw = false;
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0, 540, 0);
	GetMesh()->SetRelativeLocationAndRotation(FVector(0, 0, -95), FRotator(0, -90, 0));
	// Bone transforms drive gameplay even on a headless server.
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	Hand = CreateDefaultSubobject<USphereComponent>(TEXT("RightHandHitZone"));
	Hand->SetupAttachment(GetMesh(), TEXT("RightHand"));
	Hand->InitSphereRadius(28.f);
	Hand->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Hand->SetCollisionResponseToAllChannels(ECR_Ignore);
	Hand->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Hand->SetGenerateOverlapEvents(true);
	Hand->SetCanEverAffectNavigation(false);
}

void AZombieCharacter::BeginPlay()
{
	Super::BeginPlay();

	// Apply after Blueprint collision profiles. Attack notifies only toggle query availability.
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	GetMesh()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Hand->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);

	Health = MaxHealth;
	Hand->OnComponentBeginOverlap.AddDynamic(this, &AZombieCharacter::OnContact);
}

void AZombieCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bShowRadii || State == EZombieState::Death) return;
	const FVector P = GetActorLocation() - FVector(0, 0, 85);
	auto Circle = [&](float Radius, FColor Color)
	{
		DrawDebugCircle(GetWorld(), P, Radius, 64, Color, false, 0, 0, 2, FVector::ForwardVector, FVector::RightVector, false);
	};
	Circle(DetectionRadius, FColor::Green);
	Circle(RoarRadius, FColor::Orange);
	Circle(AttackRadius, FColor::Red);
	if (Hand->GetCollisionEnabled() != ECollisionEnabled::NoCollision)
		DrawDebugSphere(GetWorld(), Hand->GetComponentLocation(), Hand->GetScaledSphereRadius(), 12, FColor::Red);
}

bool AZombieCharacter::IsDisabled() const
{
	return bSessionEnded || State == EZombieState::Death || State == EZombieState::Stun || State == EZombieState::Freeze;
}

void AZombieCharacter::SetState(EZombieState Next)
{
	if (State == Next || State == EZombieState::Death) return;
	if (State == EZombieState::Freeze)
	{
		GetMesh()->bPauseAnims = bWasPaused;
		GetMesh()->SetOverlayMaterial(PreviousOverlay);
		PreviousOverlay = nullptr;
	}
	if (Next == EZombieState::Freeze)
	{
		PreviousOverlay = GetMesh()->GetOverlayMaterial();
		bWasPaused = GetMesh()->bPauseAnims;
		GetMesh()->bPauseAnims = true;
	}
	State = Next;
	if (Next == EZombieState::Walk || Next == EZombieState::Run)
		GetCharacterMovement()->MaxWalkSpeed = Next == EZombieState::Walk ? WalkSpeed : RunSpeed;
	UE_LOG(LogMageVsZombies, Log, TEXT("%s state %s"), *GetName(), *UEnum::GetValueAsString(State));
}

bool AZombieCharacter::CanStrike() const
{
	return GetWorld()->GetTimeSeconds() >= NextAttack;
}

void AZombieCharacter::BeginAction(EZombieState Action, AMageVsZombiesCharacter* Target)
{
	GetCharacterMovement()->StopMovementImmediately();
	SetActorRotation(FRotator(0, (Target->GetActorLocation() - GetActorLocation()).Rotation().Yaw, 0));
	SetState(Action);
	if (Action == EZombieState::Roar)
	{
		bRoared = bEnraged = bAlert = true;
		UMageAudio::Play(this, EMageSound::Roar, RoarSound);
		PlayAnimMontage(RoarMontage);
	}
	else
	{
		bHit = false;
		NextAttack = GetWorld()->GetTimeSeconds() + AttackCooldown;
		PlayAnimMontage(AttackMontage, 1.7f);
	}
}

bool AZombieCharacter::IsPlayingAction() const
{
	const auto* Anim = GetMesh()->GetAnimInstance();
	return Anim && Anim->Montage_IsPlaying(State == EZombieState::Roar ? RoarMontage : AttackMontage);
}

void AZombieCharacter::SetHitWindow(bool bOpen)
{
	const bool bActive = bOpen && !bSessionEnded && State == EZombieState::Attack && !bHit && IsPlayingAction();
	if (bActive) UMageAudio::Play(this, EMageSound::Claw);
	Hand->SetCollisionEnabled(bActive ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
}

void AZombieCharacter::OnContact(UPrimitiveComponent*, AActor* Other, UPrimitiveComponent* OtherComponent,
	int32, bool, const FHitResult&)
{
	auto* Hero = Cast<AMageVsZombiesCharacter>(Other);
	if (!Hero || Hero->IsDead() || OtherComponent != Hero->GetCapsuleComponent() || bHit ||
		State != EZombieState::Attack || Hand->GetCollisionEnabled() == ECollisionEnabled::NoCollision ||
		!GetController() || !GetController()->LineOfSightTo(Hero)) return;
	bHit = true;
	if (bShowRadii) UE_LOG(LogMageVsZombies, Log, TEXT("%s hit hero at %.1f cm"), *GetName(), GetDistanceTo(Hero));
	UGameplayStatics::ApplyDamage(Hero, AttackDamage, GetController(), this, nullptr);
}

void AZombieCharacter::InterruptAction()
{
	SetHitWindow(false);
	if (State == EZombieState::Attack || State == EZombieState::Roar)
		StopAnimMontage(State == EZombieState::Attack ? AttackMontage : RoarMontage);
}

void AZombieCharacter::StopAI()
{
	GetWorldTimerManager().ClearTimer(RecoveryTimer);
	if (auto* AI = Cast<AZombieAIController>(GetController()))
	{
		if (auto* Tree = Cast<UBehaviorTreeComponent>(AI->GetBrainComponent()))
			Tree->StopTree(EBTStopMode::Forced);
		AI->StopMovement();
	}
	InterruptAction();
	GetCharacterMovement()->StopMovementImmediately();
}

void AZombieCharacter::StopForGameOver()
{
	if (bSessionEnded || State == EZombieState::Death) return;
	bSessionEnded = true;
	StopAI();
	SetState(EZombieState::Idle);
	GetCharacterMovement()->DisableMovement();
}

void AZombieCharacter::ApplyControl(EZombieState Effect, float Duration)
{
	if (bSessionEnded || State == EZombieState::Death) return;
	StopAI();
	SetState(Effect);
	// Both effects lock on to the hero and consume the one-time roar.
	bAlert = bRoared = true;
	bEnraged = Effect == EZombieState::Stun;
	GetCharacterMovement()->MaxWalkSpeed = 0;
	GetWorldTimerManager().SetTimer(RecoveryTimer, this, &AZombieCharacter::Recover, Duration);
}

void AZombieCharacter::Recover()
{
	if (bSessionEnded || State == EZombieState::Death) return;
	SetState(EZombieState::Idle);
	if (auto* AI = Cast<AZombieAIController>(GetController())) AI->RunBehaviorTree(BehaviorTree);
}

void AZombieCharacter::ApplyFreeze()
{
	ApplyControl(EZombieState::Freeze, FreezeDuration);
}

void AZombieCharacter::ReceiveIce(float Damage, UMaterialInterface* Frost, AController* Source, AActor* Causer)
{
	if (bSessionEnded || Health <= 0 || State == EZombieState::Death) return;
	const float Applied = FMath::Min(Damage, Health - 1.f);
	if (Applied > 0.f) UGameplayStatics::ApplyDamage(this, Applied, Source, Causer, nullptr);
	if (State == EZombieState::Death) return;
	ApplyFreeze();
	if (Frost) GetMesh()->SetOverlayMaterial(Frost);
}

void AZombieCharacter::ApplyExplosion(float Damage)
{
	UGameplayStatics::ApplyDamage(this, Damage, nullptr, nullptr, nullptr);
	ApplyControl(EZombieState::Stun, StunDuration);
}

float AZombieCharacter::TakeDamage(float Damage, const FDamageEvent& Event, AController* Source, AActor* Causer)
{
	if (bSessionEnded || State == EZombieState::Death || Damage <= 0 || Cast<AZombieCharacter>(Causer)) return 0;
	const float Applied = FMath::Clamp(Super::TakeDamage(Damage, Event, Source, Causer), 0.f, Health);
	Health -= Applied;
	UE_LOG(LogMageVsZombies, Log, TEXT("%s damage %.1f, health %.1f"), *GetName(), Applied, Health);
	if (Health <= 0) Die(Source);
	return Applied;
}

void AZombieCharacter::FireballDirectHit(AController* Source)
{
	Die(Source);
}

float AZombieCharacter::DeathAnimationLength() const
{
	return DeathMontage ? DeathMontage->GetPlayLength() : 0.f;
}

void AZombieCharacter::Die(AController* Source)
{
	if (bSessionEnded || State == EZombieState::Death) return;
	Health = 0;
	StopAI();
	SetState(EZombieState::Death);
	GetCharacterMovement()->DisableMovement();
	SetActorEnableCollision(false);
	PlayAnimMontage(DeathMontage);
	if (auto* Session = GetWorld()->GetGameState<AMageSessionState>()) Session->RecordKill(Source);
	OnDied.Broadcast(this);
}
