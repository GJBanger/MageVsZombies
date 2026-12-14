#include "FireballProjectile.h"
#include "MageAudio.h"
#include "MageVsZombiesCharacter.h"
#include "ZombieCharacter.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"

namespace
{
	constexpr float BurstDuration = 0.55f;
	constexpr int32 FlameCount = 26;
}

void UAnimNotify_ReleaseFireball::Notify(USkeletalMeshComponent* Mesh, UAnimSequenceBase*, const FAnimNotifyEventReference&)
{
	if (auto* Caster = Cast<AMageVsZombiesCharacter>(Mesh->GetOwner()))
		Caster->ReleaseFireball();
}

AFireballProjectile::AFireballProjectile()
{
	PrimaryActorTick.bCanEverTick = true;
	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("ImpactSphere"));
	SetRootComponent(Collision);
	Collision->InitSphereRadius(12.f);
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Collision->SetCollisionObjectType(ECC_WorldDynamic);
	Collision->SetCollisionResponseToAllChannels(ECR_Block);
	Collision->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Collision->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	Collision->SetGenerateOverlapEvents(false);
	Collision->SetCanEverAffectNavigation(false);

	Movement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Movement"));
	Movement->SetUpdatedComponent(Collision);
	Movement->ProjectileGravityScale = 0.f;
	Movement->bShouldBounce = false;
	Movement->bSweepCollision = true;

	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Firelight"));
	Light->SetupAttachment(Collision);
	Light->SetCastShadows(false);
	Light->SetLightColor(FLinearColor(1.f, .21f, .025f));
	Light->SetAttenuationRadius(260.f);
	Light->SetIntensity(2600.f);
}

void AFireballProjectile::Launch(ACharacter* Caster, TSubclassOf<AFireballProjectile> Class,
	const FVector& Hand, const FVector& Camera, const FVector& Aim)
{
	UWorld* World = Caster->GetWorld();
	const auto* Defaults = Class.GetDefaultObject();
	FCollisionQueryParams Query(SCENE_QUERY_STAT(FireballAim), false, Caster);
	const FVector Origin = Caster->GetActorLocation();
	// Skip targets behind the hero in the third-person camera gap.
	const FVector Start = Camera + Aim * FMath::Max(0., FVector::DotProduct(Origin - Camera, Aim));
	FVector Target = Start + Aim * Defaults->ProjectileSpeed * Defaults->ProjectileLifetime;
	FHitResult Hit;
	if (World->LineTraceSingleByChannel(Hit, Start, Target, ECC_WorldDynamic, Query))
		Target = Hit.ImpactPoint;

	const auto Shape = FCollisionShape::MakeSphere(Defaults->Collision->GetScaledSphereRadius());
	FHitResult Obstacle;
	const bool bBlocked = World->SweepSingleByChannel(Obstacle, Origin, Hand, FQuat::Identity,
		ECC_WorldDynamic, Shape, Query);
	if (Obstacle.bStartPenetrating) return;
	const FVector Spawn = bBlocked ? Obstacle.Location + Obstacle.Normal * 0.5f : Hand;
	if (World->OverlapBlockingTestByChannel(Spawn, FQuat::Identity, ECC_WorldDynamic, Shape, Query)) return;

	FActorSpawnParameters Params;
	Params.Owner = Caster;
	Params.Instigator = Caster;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FVector Direction = (Target - Spawn).GetSafeNormal(UE_SMALL_NUMBER, Aim);
	auto* Ball = World->SpawnActor<AFireballProjectile>(Class, Spawn, Direction.Rotation(), Params);
	if (Ball && bBlocked) Ball->Explode(Obstacle);
}

void AFireballProjectile::BeginPlay()
{
	Super::BeginPlay();
	if (auto* Caster = GetInstigator())
	{
		Collision->IgnoreActorWhenMoving(Caster, true);
		Caster->MoveIgnoreActorAdd(this);
	}
	Movement->Velocity = GetActorForwardVector() * ProjectileSpeed;
	Movement->OnProjectileStop.AddDynamic(this, &AFireballProjectile::Explode);
	SetLifeSpan(ProjectileLifetime);
	if (!FlameShape || !FlameMaterial || GetNetMode() == NM_DedicatedServer) return;

	for (int32 Index = 0; Index < FlameCount; ++Index)
	{
		auto* Part = NewObject<UStaticMeshComponent>(this);
		Part->SetupAttachment(Collision);
		Part->SetStaticMesh(FlameShape);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCollisionResponseToAllChannels(ECR_Ignore);
		Part->SetCanEverAffectNavigation(false);
		Part->SetCastShadow(false);
		Part->SetMaterial(0, UMaterialInstanceDynamic::Create(FlameMaterial, this));
		Part->RegisterComponent();
		Flames.Add(Part);
	}
	UpdateFlames();
}

void AFireballProjectile::EndPlay(const EEndPlayReason::Type Reason)
{
	if (auto* Caster = GetInstigator()) Caster->MoveIgnoreActorRemove(this);
	Super::EndPlay(Reason);
}

void AFireballProjectile::Explode(const FHitResult& Hit)
{
	if (bExploded || IsActorBeingDestroyed()) return;
	bExploded = true;
	UMageAudio::Play(this, EMageSound::Blast);
	Collision->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Movement->StopMovementImmediately();
	Movement->Deactivate();
	Age = 0.f;
	SetLifeSpan(BurstDuration);
	Light->SetAttenuationRadius(ExplosionRadius * 1.8f);
	Light->SetIntensity(85000.f);
	UpdateFlames();

	auto* Direct = Cast<AZombieCharacter>(Hit.GetActor());
	if (Direct && Direct->Health > 0) Direct->FireballDirectHit(GetInstigatorController());
	ApplyBlast(Hit.ImpactPoint, GetActorLocation(), Direct);
}

void AFireballProjectile::ApplyBlast(const FVector& Center, const FVector& SightOrigin, AActor* Direct)
{
	FCollisionQueryParams Query(SCENE_QUERY_STAT(FireballBlast), false, this);
	Query.AddIgnoredActor(GetOwner());
	if (Direct) Query.AddIgnoredActor(Direct);
	TArray<FOverlapResult> Overlaps;
	GetWorld()->OverlapMultiByObjectType(Overlaps, Center, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn),
		FCollisionShape::MakeSphere(ExplosionRadius), Query);

	// Other characters do not shield a target. Solid geometry does.
	FCollisionResponseParams Cover;
	Cover.CollisionResponse.SetResponse(ECC_Pawn, ECR_Ignore);
	TSet<AZombieCharacter*> Seen;
	for (const auto& Result : Overlaps)
	{
		auto* Zombie = Cast<AZombieCharacter>(Result.GetActor());
		if (!Zombie || Zombie == Direct || Zombie->Health <= 1.f || Seen.Contains(Zombie)) continue;
		Seen.Add(Zombie);
		const FVector Location = Zombie->GetActorLocation();
		const float Distance = FVector::Distance(Center, Location);
		const float Damage = FMath::Clamp(MaxExplosionDamage * (1.f - Distance / ExplosionRadius),
			0.f, FMath::Min(MaxExplosionDamage, Zombie->Health - 1.f));
		if (Damage > 0 && !GetWorld()->LineTraceTestByChannel(SightOrigin, Location, ECC_Visibility, Query, Cover))
			Zombie->ApplyExplosion(Damage);
	}
}

void AFireballProjectile::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	if (bExploded)
		Light->SetIntensity(85000.f * FMath::Square(FMath::Max(0.f, 1.f - Age / .32f)));
	UpdateFlames();
}

// The same additive meshes form a tapered, twisting wake and then a radial burst.
void AFireballProjectile::UpdateFlames()
{
	const float T = FMath::Clamp(Age / BurstDuration, 0.f, 1.f);
	const float Fade = FMath::Square(1.f - T);
	const float Pulse = 1.f + .08f * FMath::Sin(43.f * Age);
	const FLinearColor Hot(32.f, 13.f, 2.8f);
	const FLinearColor Amber(7.f, 1.1f, .025f);
	const FLinearColor Red(1.45f, .07f, .002f);
	for (int32 I = 0; I < Flames.Num(); ++I)
	{
		auto* Part = Flames[I].Get();
		FVector Offset = FVector::ZeroVector;
		FVector Radius;
		FLinearColor Color;
		FRotator Rotation = FRotator::ZeroRotator;
		if (I < 3)
		{
			const float Size = I == 0 ? 13.f : I == 1 ? 22.f : 39.f;
			Radius = FVector(Size * (bExploded ? 1.f + 7.f * FMath::Sqrt(T) : Pulse));
			Color = I == 0 ? Hot : I == 1 ? Amber : Red;
			if (bExploded) Color *= Fade * (I == 0 ? Fade : 1.f);
		}
		else if (!bExploded)
		{
			const float U = (I - 2.f) / (Flames.Num() - 2.f);
			const float Phase = I * 2.4f + Age * 17.f;
			const float Curl = (10.f + U * 36.f) * (.8f + .2f * FMath::Sin(Phase * 2.f));
			Offset = FVector(-FMath::Min(Age * ProjectileSpeed, 235.f) * U,
				FMath::Sin(Phase) * Curl, FMath::Cos(Phase) * Curl + 48.f * U * U);
			Radius = FVector(30.f, 11.f, 11.f) * (1.07f - .85f * U);
			Rotation = FRotator(14.f * FMath::Cos(Phase), 12.f * FMath::Sin(Phase), 0);
			Color = FMath::Lerp(Amber, Red, U) * (1.f - U * .6f);
			if (I % 3 == 0)
			{
				Radius *= .52f;
				Color = Hot * .65f;
			}
		}
		else
		{
			// Distribute sparks on a sphere with a golden-angle spiral.
			const float Z = 1.f - 2.f * (I - 2.5f) / (Flames.Num() - 3.f);
			const float XY = FMath::Sqrt(1.f - Z * Z);
			const FVector Axis(XY * FMath::Cos(I * 2.4f), XY * FMath::Sin(I * 2.4f), Z);
			Offset = Axis * ExplosionRadius * (1.f - Fade) * (.55f + .4f * FMath::Frac(I * .618f));
			Offset.Z -= 90.f * T * T;
			Rotation = Axis.Rotation();
			Radius = FVector(32.f, 6.f, 6.f) * (1.f - T);
			Color = FMath::Lerp(Hot, Red, T) * (1.f - T);
		}
		Part->SetRelativeTransform(FTransform(Rotation, Offset, Radius / 50.f));
		CastChecked<UMaterialInstanceDynamic>(Part->GetMaterial(0))->SetVectorParameterValue(TEXT("Heat"), Color);
	}
}
