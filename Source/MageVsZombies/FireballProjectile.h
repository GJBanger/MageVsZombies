#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "FireballProjectile.generated.h"

class USphereComponent;
class UProjectileMovementComponent;
class UPointLightComponent;

UCLASS()
class AFireballProjectile : public AActor
{
	GENERATED_BODY()

public:
	AFireballProjectile();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;

	// Trace the camera ray, then check the full path from the caster to the hand.
	static void Launch(ACharacter* Caster, TSubclassOf<AFireballProjectile> Class,
		const FVector& Hand, const FVector& Camera, const FVector& Aim);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Fireball", meta=(ClampMin="1"))
	float ProjectileSpeed = 1800.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Fireball", meta=(ClampMin="1"))
	float ExplosionRadius = 350.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Fireball", meta=(ClampMin="0"))
	float MaxExplosionDamage = 60.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Fireball", meta=(ClampMin="0.1"))
	float ProjectileLifetime = 5.f;

	UPROPERTY(EditDefaultsOnly, Category="Fireball|Visuals")
	TObjectPtr<UMaterialInterface> FlameMaterial;

	UPROPERTY(EditDefaultsOnly, Category="Fireball|Visuals")
	TObjectPtr<UStaticMesh> FlameShape;

private:
	UPROPERTY(VisibleAnywhere, Category="Fireball")
	TObjectPtr<USphereComponent> Collision;

	UPROPERTY(VisibleAnywhere, Category="Fireball")
	TObjectPtr<UProjectileMovementComponent> Movement;

	UPROPERTY(VisibleAnywhere, Category="Fireball")
	TObjectPtr<UPointLightComponent> Light;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Flames;

	bool bExploded = false;
	float Age = 0.f;

	UFUNCTION()
	void Explode(const FHitResult& Hit);

	void ApplyBlast(const FVector& Center, const FVector& SightOrigin, AActor* Direct);
	void UpdateFlames();
};

UCLASS(meta=(DisplayName="Release fireball"))
class UAnimNotify_ReleaseFireball : public UAnimNotify
{
	GENERATED_BODY()
public:
	virtual void Notify(USkeletalMeshComponent* Mesh, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& Event) override;
};
