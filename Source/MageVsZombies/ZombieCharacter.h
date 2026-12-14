#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "ZombieCharacter.generated.h"

class UBehaviorTree;
class USphereComponent;
class AMageVsZombiesCharacter;

UENUM(BlueprintType)
enum class EZombieState : uint8
{
	Idle, Walk, Roar, Run, Attack, Stun, Freeze, Death
};

UCLASS()
class AZombieCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AZombieCharacter();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual float TakeDamage(float Damage, const FDamageEvent& Event, AController* Source, AActor* Causer) override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Zombie|Senses", meta=(ClampMin="0.01"))
	float DetectionRadius = 2200.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Zombie|Senses", meta=(ClampMin="0.01"))
	float RoarRadius = 700.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Zombie|Senses", meta=(ClampMin="0.01"))
	float AttackRadius = 150.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Zombie|Movement", meta=(ClampMin="0.01"))
	float WalkSpeed = 280.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Zombie|Movement", meta=(ClampMin="0.01"))
	float RunSpeed = 380.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Zombie|Combat", meta=(ClampMin="0.01"))
	float MaxHealth = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Zombie|Combat", meta=(ClampMin="0.01"))
	float AttackDamage = 15.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Zombie|Combat", meta=(ClampMin="0.01"))
	float AttackCooldown = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Zombie|Combat", meta=(ClampMin="0.01"))
	float StunDuration = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Zombie|Combat", meta=(ClampMin="0.01"))
	float FreezeDuration = 2.f;

	UPROPERTY(EditAnywhere, Category="Zombie|Debug")
	bool bShowRadii = false;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Zombie")
	float Health = 0.f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Zombie")
	EZombieState State = EZombieState::Idle;

	UPROPERTY(EditDefaultsOnly, Category="Zombie|AI")
	TObjectPtr<UBehaviorTree> BehaviorTree;

	UPROPERTY(EditDefaultsOnly, Category="Zombie|Animation")
	TObjectPtr<UAnimMontage> RoarMontage;

	UPROPERTY(EditDefaultsOnly, Category="Zombie|Animation")
	TObjectPtr<UAnimMontage> AttackMontage;

	UPROPERTY(EditDefaultsOnly, Category="Zombie|Animation")
	TObjectPtr<UAnimMontage> DeathMontage;

	UPROPERTY(EditDefaultsOnly, Category="Zombie|Audio")
	TObjectPtr<USoundBase> RoarSound;

	UPROPERTY(VisibleAnywhere, Category="Zombie|Combat")
	TObjectPtr<USphereComponent> Hand;

	UFUNCTION(BlueprintCallable, Category="Zombie|Effects")
	void FireballDirectHit(AController* Source = nullptr);

	void StopForGameOver();
	void AlertToHero() { bAlert = true; }
	float DeathAnimationLength() const;
	DECLARE_EVENT_OneParam(AZombieCharacter, FZombieDied, AZombieCharacter*);
	FZombieDied OnDied;

	UFUNCTION(BlueprintCallable, Category="Zombie|Effects")
	void ApplyExplosion(float Damage);

	UFUNCTION(BlueprintCallable, Category="Zombie|Effects")
	void ApplyFreeze();
	void ReceiveIce(float Damage, UMaterialInterface* Frost, AController* Source, AActor* Causer);

	bool IsDisabled() const;
	bool HasRoared() const { return bRoared; }
	bool IsEnraged() const { return bEnraged; }
	bool IsAlert() const { return bAlert; }
	bool CanStrike() const;
	void SetState(EZombieState Next);
	void BeginAction(EZombieState Action, AMageVsZombiesCharacter* Target);
	bool IsPlayingAction() const;
	void InterruptAction();
	void SetHitWindow(bool bOpen);

private:
	void StopAI();
	void ApplyControl(EZombieState Effect, float Duration);
	void Recover();
	void Die(AController* Source);

	UFUNCTION()
	void OnContact(UPrimitiveComponent* Component, AActor* Other, UPrimitiveComponent* OtherComponent,
		int32 BodyIndex, bool bSweep, const FHitResult& Hit);

	FTimerHandle RecoveryTimer;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> PreviousOverlay;
	bool bWasPaused = false;
	double NextAttack = 0;
	bool bAlert = false;
	bool bRoared = false;
	bool bEnraged = false;
	bool bHit = false;
	bool bSessionEnded = false;
};
