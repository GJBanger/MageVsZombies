#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "IceCone.generated.h"

class UInstancedStaticMeshComponent;
class UPointLightComponent;

UCLASS()
class AIceCone : public AActor
{
	GENERATED_BODY()

public:
	AIceCone();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ice", meta=(ClampMin="1", Units="cm"))
	float IceRange = 600.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ice", meta=(ClampMin="1", ClampMax="89", Units="deg"))
	float IceHalfAngle = 25.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ice", meta=(ClampMin="0"))
	float IceDamage = 20.f;

	UPROPERTY(EditDefaultsOnly, Category="Ice|Visuals")
	TObjectPtr<UMaterialInterface> IceMaterial;

	UPROPERTY(EditDefaultsOnly, Category="Ice|Visuals")
	TObjectPtr<UStaticMesh> GlowShape;

	UPROPERTY(EditDefaultsOnly, Category="Ice|Visuals")
	TObjectPtr<UStaticMesh> CrystalShape;

private:
	UPROPERTY(VisibleAnywhere, Category="Ice|Visuals")
	TObjectPtr<UInstancedStaticMeshComponent> Wave;

	UPROPERTY(VisibleAnywhere, Category="Ice|Visuals")
	TObjectPtr<UInstancedStaticMeshComponent> Shards;

	UPROPERTY(VisibleAnywhere, Category="Ice|Visuals")
	TObjectPtr<UPointLightComponent> Light;

	struct FRay
	{
		FVector Direction;
		float Limit;
	};

	TArray<FRay> Rays;
	float LightLimit = 0.f;
	float Age = 0.f;
	float TraceLimit(const FVector& Direction) const;
	void ApplyCone(UMaterialInterface* Frost);
	void UpdateWave();
};

UCLASS(meta=(DisplayName="Release ice cone"))
class UAnimNotify_ReleaseIce : public UAnimNotify
{
	GENERATED_BODY()
public:
	virtual void Notify(USkeletalMeshComponent* Mesh, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& Event) override;
};
