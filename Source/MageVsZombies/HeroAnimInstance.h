#pragma once
#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "HeroAnimInstance.generated.h"

UCLASS()
class UHeroAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;

	UPROPERTY(BlueprintReadOnly, Category="Locomotion")
	float Speed = 0.f;

	UPROPERTY(BlueprintReadOnly, Category="Locomotion")
	float Direction = 0.f;

	UPROPERTY(BlueprintReadOnly, Category="Locomotion")
	bool IsInAir = false;
};
