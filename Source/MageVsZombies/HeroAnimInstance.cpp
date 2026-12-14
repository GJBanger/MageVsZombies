#include "HeroAnimInstance.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

void UHeroAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	const ACharacter* Character = Cast<ACharacter>(TryGetPawnOwner());
	if (!Character)
	{
		Speed = Direction = 0.f;
		IsInAir = false;
		return;
	}

	const FVector LocalVelocity = Character->GetActorRotation().UnrotateVector(Character->GetVelocity());
	Speed = LocalVelocity.Size2D();
	Direction = Speed > 1.f ? FMath::RadiansToDegrees(FMath::Atan2(LocalVelocity.Y, LocalVelocity.X)) : 0.f;
	IsInAir = Character->GetCharacterMovement()->IsFalling();
}
