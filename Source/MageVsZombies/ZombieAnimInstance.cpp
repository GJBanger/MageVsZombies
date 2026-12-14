#include "ZombieAnimInstance.h"
#include "ZombieCharacter.h"

void UZombieAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	const APawn* Pawn = TryGetPawnOwner();
	Speed = FMath::FInterpTo(Speed, Pawn ? Pawn->GetVelocity().Size2D() : 0.f, DeltaSeconds, 12.f);
}

void UAnimNotifyState_ZombieStrike::NotifyBegin(USkeletalMeshComponent* Mesh, UAnimSequenceBase*, float, const FAnimNotifyEventReference&)
{
	if (auto* Zombie = Cast<AZombieCharacter>(Mesh->GetOwner())) Zombie->SetHitWindow(true);
}

void UAnimNotifyState_ZombieStrike::NotifyEnd(USkeletalMeshComponent* Mesh, UAnimSequenceBase*, const FAnimNotifyEventReference&)
{
	if (auto* Zombie = Cast<AZombieCharacter>(Mesh->GetOwner())) Zombie->SetHitWindow(false);
}
