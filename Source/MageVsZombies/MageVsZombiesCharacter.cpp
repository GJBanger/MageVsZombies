// Copyright Epic Games, Inc. All Rights Reserved.

#include "MageVsZombiesCharacter.h"
#include "MageAudio.h"
#include "Engine/LocalPlayer.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/Controller.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputActionValue.h"
#include "MageVsZombies.h"
#include "GameFramework/PlayerController.h"
#include "FireballProjectile.h"
#include "IceCone.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "MageSessionState.h"

void AMageVsZombiesCharacter::BeginPlay()
{
	MaxHealth = FMath::Max(1.f, MaxHealth);
	CurrentHealth = MaxHealth;
	Super::BeginPlay();
	OnHealthChanged.Broadcast(CurrentHealth, MaxHealth);
}

float AMageVsZombiesCharacter::TakeDamage(float Damage, const FDamageEvent& Event, AController* InstigatorController, AActor* Causer)
{
	if (IsDead() || Damage <= 0.f || !FMath::IsFinite(Damage)) return 0.f;
	const float Actual = Super::TakeDamage(Damage, Event, InstigatorController, Causer);
	if (IsDead() || Actual <= 0.f || !FMath::IsFinite(Actual)) return 0.f;
	const float Applied = FMath::Min(Actual, CurrentHealth);
	CurrentHealth = FMath::Clamp(CurrentHealth - Applied, 0.f, MaxHealth);
	UMageAudio::Play(this, IsDead() ? EMageSound::Death : EMageSound::Impact);
	UE_LOG(LogMageVsZombies, Log, TEXT("Hero damage %.1f, health %.1f"), Applied, CurrentHealth);
	if (IsDead())
	{
		Die();
		OnHealthChanged.Broadcast(CurrentHealth, MaxHealth);
		OnDeath.Broadcast();
		return Applied;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (HitMontage && Now >= NextReaction && !GetCurrentMontage() && GetCharacterMovement()->IsMovingOnGround())
	{
		PlayAnimMontage(HitMontage, 2.4f);
		NextReaction = Now + HitReactionInterval;
	}
	OnHealthChanged.Broadcast(CurrentHealth, MaxHealth);
	return Applied;
}

void AMageVsZombiesCharacter::Die()
{
	CastingMontage.Reset();
	bReleasePending = false;
	StopJumping();
	auto* Movement = GetCharacterMovement();
	Movement->StopMovementImmediately();
	Movement->ClearAccumulatedForces();
	ConsumeMovementInputVector();
	FFindFloorResult Floor = Movement->CurrentFloor;
	if (Movement->IsFalling() || !Floor.IsWalkableFloor())
	{
		// Settle an airborne death on the floor before locking the capsule.
		Movement->ComputeFloorDist(GetActorLocation(), 5000.f, 5000.f, Floor,
			GetCapsuleComponent()->GetScaledCapsuleRadius());
		if (Floor.IsWalkableFloor() && Floor.GetDistanceToFloor() > 2.f)
			AddActorWorldOffset(FVector(0, 0, 2.f - Floor.GetDistanceToFloor()), true);
	}
	Movement->DisableMovement();
	// Tilt only the mesh on ramps, leaving the camera and capsule upright.
	const FVector Normal = Floor.HitResult.ImpactNormal;
	if (Floor.IsWalkableFloor() && Normal.Z > UE_SMALL_NUMBER && Normal.Z < .9999)
	{
		const FVector Pivot = GetMesh()->GetComponentLocation();
		const double Clearance = FVector::DotProduct(Pivot - Floor.HitResult.ImpactPoint, Normal);
		const FQuat Tilt = FQuat::FindBetweenNormals(FVector::UpVector, Normal);
		GetMesh()->SetWorldLocationAndRotation(Pivot + FVector::UpVector * ((2. - Clearance) / Normal.Z),
			Tilt * GetMesh()->GetComponentQuat());
	}
	if (auto* Player = Cast<APlayerController>(GetController()))
	{
		DisableInput(Player);
		Player->SetIgnoreLookInput(true);
		Player->SetIgnoreMoveInput(true);
	}
	if (auto* Anim = GetMesh()->GetAnimInstance()) Anim->Montage_Stop(0.f);
	if (DeathMontage) PlayAnimMontage(DeathMontage);
	if (auto* Session = GetWorld()->GetGameState<AMageSessionState>()) Session->FinishSession();
}

AMageVsZombiesCharacter::AMageVsZombiesCharacter()
{
	// Set size for collision capsule
	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.0f);
		
	// BP_ThirdPersonCharacter enables controller yaw for strafing.
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	// Configure character movement
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 500.0f, 0.0f);

	// Note: For faster iteration times these variables, and many more, can be tweaked in the Character Blueprint
	// instead of recompiling to adjust them
	GetCharacterMovement()->JumpZVelocity = 500.f;
	GetCharacterMovement()->AirControl = 0.35f;
	GetCharacterMovement()->MaxWalkSpeed = 500.f;
	GetCharacterMovement()->MinAnalogWalkSpeed = 20.f;
	GetCharacterMovement()->BrakingDecelerationWalking = 2000.f;
	GetCharacterMovement()->BrakingDecelerationFalling = 1500.0f;

	// Create a camera boom (pulls in towards the player if there is a collision)
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 400.0f;
	CameraBoom->bUsePawnControlRotation = true;

	// Create a follow camera
	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	// Note: The skeletal mesh and anim blueprint references on the Mesh component (inherited from Character) 
	// are set in the derived blueprint asset named ThirdPersonCharacter (to avoid direct content references in C++)
}

void AMageVsZombiesCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	// Set up action bindings
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent)) {
		
		// Jumping
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &AMageVsZombiesCharacter::DoJumpStart);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);

		if (SprintAction)
		{
			EnhancedInputComponent->BindAction(SprintAction, ETriggerEvent::Started, this, &AMageVsZombiesCharacter::StartSprint);
			EnhancedInputComponent->BindAction(SprintAction, ETriggerEvent::Completed, this, &AMageVsZombiesCharacter::StopSprint);
			EnhancedInputComponent->BindAction(SprintAction, ETriggerEvent::Canceled, this, &AMageVsZombiesCharacter::StopSprint);
		}

		if (FireballAction)
		{
			CameraBoom->SocketOffset = AimCameraOffset;
			// The release notify needs the animated hand even when the mesh is offscreen.
			GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
			EnhancedInputComponent->BindAction(FireballAction, ETriggerEvent::Started, this, &AMageVsZombiesCharacter::CastFireball);
		}

		if (IceSpellAction)
			EnhancedInputComponent->BindAction(IceSpellAction, ETriggerEvent::Started, this, &AMageVsZombiesCharacter::CastIce);

		// Moving
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AMageVsZombiesCharacter::Move);
		EnhancedInputComponent->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &AMageVsZombiesCharacter::Look);

		// Looking
		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &AMageVsZombiesCharacter::Look);
	}
	else
	{
		UE_LOG(LogMageVsZombies, Error, TEXT("'%s' Failed to find an Enhanced Input component! This template is built to use the Enhanced Input system. If you intend to use the legacy system, then you will need to update this C++ file."), *GetNameSafe(this));
	}
}

void AMageVsZombiesCharacter::StartSpell(UAnimMontage* Montage, float Rate, float Cooldown, double& ReadyTime)
{
	auto* Anim = GetMesh()->GetAnimInstance();
	const double Now = GetWorld()->GetTimeSeconds();
	if (!Anim || !Montage || IsDead() || Now < ReadyTime ||
		CastingMontage.IsValid() || !GetCharacterMovement()->IsMovingOnGround() ||
		(Anim->IsAnyMontagePlaying() && GetCurrentMontage() != HitMontage)) return;
	if (PlayAnimMontage(Montage, Rate) > 0.f)
	{
		CastingMontage = Montage;
		bReleasePending = true;
		FOnMontageEnded Ended;
		Ended.BindUObject(this, &AMageVsZombiesCharacter::OnCastEnded);
		Anim->Montage_SetEndDelegate(Ended, Montage);
		StopJumping();
		ConsumeMovementInputVector();
		GetCharacterMovement()->StopMovementImmediately();
		UpdateMoveSpeed();
		ReadyTime = Now + Cooldown;
	}
}

void AMageVsZombiesCharacter::OnCastEnded(UAnimMontage* Montage, bool bInterrupted)
{
	if (CastingMontage.Get() != Montage) return;
	CastingMontage.Reset();
	bReleasePending = false;
	UpdateMoveSpeed();
}

bool AMageVsZombiesCharacter::ConsumeRelease(UAnimMontage* Montage)
{
	if (!bReleasePending || !Montage || CastingMontage.Get() != Montage) return false;
	bReleasePending = false;
	const auto* Anim = GetMesh()->GetAnimInstance();
	return !IsDead() && GetController() && Anim && Anim->Montage_IsPlaying(Montage) &&
		!Anim->Montage_GetIsStopped(Montage);
}

float AMageVsZombiesCharacter::SpellTimeLeft(bool bIce) const
{
	return FMath::Max(0.f, float((bIce ? NextIceTime : NextFireballTime) - GetWorld()->GetTimeSeconds()));
}

void AMageVsZombiesCharacter::CastIce()
{
	if (IceClass) StartSpell(IceMontage, 2.f, IceCooldown, NextIceTime);
}

void AMageVsZombiesCharacter::ReleaseIce()
{
	if (!ConsumeRelease(IceMontage)) return;
	UMageAudio::Play(this, EMageSound::Ice);
	FActorSpawnParameters Params;
	Params.Owner = this;
	Params.Instigator = this;
	GetWorld()->SpawnActor<AIceCone>(IceClass, GetActorLocation(), FollowCamera->GetComponentRotation(), Params);
}

void AMageVsZombiesCharacter::CastFireball()
{
	if (FireballClass) StartSpell(FireballMontage, 1.95f, FireballCooldown, NextFireballTime);
}

void AMageVsZombiesCharacter::ReleaseFireball()
{
	if (!ConsumeRelease(FireballMontage)) return;
	UMageAudio::Play(this, EMageSound::Fire);

	AFireballProjectile::Launch(this, FireballClass, GetMesh()->GetSocketLocation(TEXT("RightHand")),
		FollowCamera->GetComponentLocation(), FollowCamera->GetForwardVector());
}

void AMageVsZombiesCharacter::StartSprint()
{
	bSprintHeld = true;
	UpdateMoveSpeed();
}

void AMageVsZombiesCharacter::StopSprint()
{
	bSprintHeld = false;
	UpdateMoveSpeed();
}

void AMageVsZombiesCharacter::UpdateMoveSpeed()
{
	if (IsDead()) return;
	const auto* Defaults = GetClass()->GetDefaultObject<AMageVsZombiesCharacter>();
	GetCharacterMovement()->MaxWalkSpeed = CastingMontage.IsValid() ? 0.f :
		(bSprintHeld ? 500.f : Defaults->GetCharacterMovement()->MaxWalkSpeed);
}

void AMageVsZombiesCharacter::Move(const FInputActionValue& Value)
{
	// input is a Vector2D
	FVector2D MovementVector = Value.Get<FVector2D>();

	// route the input
	DoMove(MovementVector.X, MovementVector.Y);
}

void AMageVsZombiesCharacter::Look(const FInputActionValue& Value)
{
	// input is a Vector2D
	FVector2D LookAxisVector = Value.Get<FVector2D>();

	// route the input
	DoLook(LookAxisVector.X, LookAxisVector.Y);
}

void AMageVsZombiesCharacter::DoMove(float Right, float Forward)
{
	if (!IsDead() && !CastingMontage.IsValid() && GetController() != nullptr)
	{
		// find out which way is forward
		const FRotator Rotation = GetController()->GetControlRotation();
		const FRotator YawRotation(0, Rotation.Yaw, 0);

		// get forward vector
		const FVector ForwardDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);

		// get right vector 
		const FVector RightDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

		// add movement 
		AddMovementInput(ForwardDirection, Forward);
		AddMovementInput(RightDirection, Right);
	}
}

void AMageVsZombiesCharacter::DoLook(float Yaw, float Pitch)
{
	if (!IsDead() && GetController() != nullptr)
	{
		// add yaw and pitch input to controller
		AddControllerYawInput(Yaw);
		AddControllerPitchInput(Pitch);
	}
}

void AMageVsZombiesCharacter::DoJumpStart()
{
	// signal the character to jump
	if (!IsDead() && !CastingMontage.IsValid()) Jump();
}

void AMageVsZombiesCharacter::DoJumpEnd()
{
	// signal the character to stop jumping
	StopJumping();
}
