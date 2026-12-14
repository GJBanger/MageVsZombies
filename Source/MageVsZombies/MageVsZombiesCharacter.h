// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Logging/LogMacros.h"
#include "MageVsZombiesCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UInputAction;
class AFireballProjectile;
class AIceCone;
struct FInputActionValue;

DECLARE_LOG_CATEGORY_EXTERN(LogTemplateCharacter, Log, All);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FMageHealthChanged, float, CurrentHealth, float, MaxHealth);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FMageDied);

/**
 *  A simple player-controllable third person character
 *  Implements a controllable orbiting camera
 */
UCLASS(abstract)
class AMageVsZombiesCharacter : public ACharacter
{
	GENERATED_BODY()

	/** Camera boom positioning the camera behind the character */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	USpringArmComponent* CameraBoom;

	/** Follow camera */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UCameraComponent* FollowCamera;
	
protected:

	UPROPERTY(EditDefaultsOnly, Category="Input")
	TObjectPtr<UInputAction> SprintAction;

	void StartSprint();
	void StopSprint();

	UPROPERTY(EditDefaultsOnly, Category="Input")
	TObjectPtr<UInputAction> FireballAction;

	UPROPERTY(EditDefaultsOnly, Category="Fireball")
	TObjectPtr<UAnimMontage> FireballMontage;

	UPROPERTY(EditDefaultsOnly, Category="Fireball")
	TSubclassOf<AFireballProjectile> FireballClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Fireball", meta=(ClampMin="0"))
	float FireballCooldown = 1.2f;

	/** Keep the camera's center ray clear of the caster's silhouette. */
	UPROPERTY(EditDefaultsOnly, Category="Fireball")
	FVector AimCameraOffset = FVector(0, 82, 35);

	UPROPERTY(EditDefaultsOnly, Category="Input")
	TObjectPtr<UInputAction> IceSpellAction;

	UPROPERTY(EditDefaultsOnly, Category="Ice")
	TObjectPtr<UAnimMontage> IceMontage;

	UPROPERTY(EditDefaultsOnly, Category="Ice")
	TSubclassOf<AIceCone> IceClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ice", meta=(ClampMin="0"))
	float IceCooldown = 4.f;

	double NextFireballTime = 0;
	double NextIceTime = 0;
	TWeakObjectPtr<UAnimMontage> CastingMontage;
	bool bReleasePending = false;
	bool bSprintHeld = false;
	void UpdateMoveSpeed();
	void OnCastEnded(UAnimMontage* Montage, bool bInterrupted);
	void StartSpell(UAnimMontage* Montage, float Rate, float Cooldown, double& ReadyTime);
	bool ConsumeRelease(UAnimMontage* Montage);
	void CastFireball();
	void CastIce();

	/** Jump Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* JumpAction;

	/** Move Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* MoveAction;

	/** Look Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* LookAction;

	/** Mouse Look Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* MouseLookAction;

public:

	/** Constructor */
	AMageVsZombiesCharacter();	

	void ReleaseFireball();
	void ReleaseIce();
	float SpellTimeLeft(bool bIce) const;
	float SpellCooldown(bool bIce) const { return bIce ? IceCooldown : FireballCooldown; }

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Health", meta=(ClampMin="1"))
	float MaxHealth = 100.f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Health")
	float CurrentHealth = 100.f;

	UFUNCTION(BlueprintPure, Category="Health")
	bool IsDead() const { return CurrentHealth <= 0.f; }

	UPROPERTY(BlueprintAssignable, Category="Health")
	FMageHealthChanged OnHealthChanged;

	UPROPERTY(BlueprintAssignable, Category="Health")
	FMageDied OnDeath;

	virtual float TakeDamage(float Damage, const FDamageEvent& Event, AController* InstigatorController, AActor* Causer) override;

private:
	UPROPERTY(EditDefaultsOnly, Category="Health")
	TObjectPtr<UAnimMontage> HitMontage;

	UPROPERTY(EditDefaultsOnly, Category="Health")
	TObjectPtr<UAnimMontage> DeathMontage;

	UPROPERTY(EditDefaultsOnly, Category="Health", meta=(ClampMin="0"))
	float HitReactionInterval = 1.f;

	double NextReaction = 0;
	void Die();
	virtual void BeginPlay() override;

protected:

	/** Initialize input action bindings */
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

protected:

	/** Called for movement input */
	void Move(const FInputActionValue& Value);

	/** Called for looking input */
	void Look(const FInputActionValue& Value);

public:

	/** Handles move inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoMove(float Right, float Forward);

	/** Handles look inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoLook(float Yaw, float Pitch);

	/** Handles jump pressed inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpStart();

	/** Handles jump pressed inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpEnd();

public:

	/** Returns CameraBoom subobject **/
	FORCEINLINE class USpringArmComponent* GetCameraBoom() const { return CameraBoom; }

	/** Returns FollowCamera subobject **/
	FORCEINLINE class UCameraComponent* GetFollowCamera() const { return FollowCamera; }
};

